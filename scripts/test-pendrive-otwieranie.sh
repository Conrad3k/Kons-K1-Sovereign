#!/bin/sh
# Test 0.30.0 (ADR 0116; powtarzalny): KILKA PENDRIVE'ÓW NARAZ i pliki otwierane WPROST z pendrive'a, bez importu. Trzy
# wirtualne pendrive'y USB (xHCI): FAT32 zrobiony mtools (zdjęcia, muzyka, notatka), exFAT i NTFS zrobione obcymi
# programami (testy/host/obrazy-pendrive). Opis ekranu (dysk „k1-test-opis”) — klikanie po nazwach.
#   1. pendrive z FAT32 przy starcie, dwa następne włożone w trakcie: trzy miejsca w Plikach, każde ze swoim czytnikiem
#      w klatce, każde pokazuje nazwę z pendrive'a (zrzut), czytniki rozpoznają FAT32, exFAT i NTFS
#   2. exFAT: foldery i plik tekstowy → Notatki; zapisuje się dopiero zmiana — jako nowa notatka, pendrive nietknięty
#   3. NTFS: tak samo czytany (tekst w Notatkach)
#   4. FAT32: zdjęcie dwuklikiem → Podgląd; „następne” zostaje w folderze pendrive'a (2 zdjęcia), „do Kosza” wyszarzone;
#      NEGATYWNY: film bez aplikacji zostaje w Plikach
#   5. muzyka z FAT32 → Muzyka gra ją z pendrive'a; „Moja biblioteka” wraca do Plików
#   6. wyjęcie pendrive'a w trakcie: Podgląd mówi „Pendrive odłączony.”, pozostałe dwa działają dalej
#   7. w skarbcu nie przybyło nic poza zmienioną notatką; obrazy pendrive'ów co do bajtu takie same jak przed testem;
#      nazwy plików i pendrive'ów nie trafiają do logu; brak awarii i odrzuconych komunikatów
# Dowody: build/testy/pendrive-otwieranie.log, zrzuty build/testy/pendrive-otwieranie-*.png. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-900}
LOG=$TESTY/pendrive-otwieranie.log MON=$TESTY/pendrive-otwieranie.sock OBR=$TESTY/pendrive-otwieranie-obrazy
mkdir -p "$OBR/pliki"; rm -f "$LOG" "$MON"
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1

echo "[k1] test pendrive-otwieranie (0.30.0): trzy pendrive'y naraz (FAT32, exFAT, NTFS), pliki otwierane bez importu"
python3 -I - "$OBR/pliki" <<'PY' || blad "zdjęcia do testu (python3-pil)"
import sys
from PIL import Image
p = sys.argv[1]
Image.new("RGB", (80, 60), (60, 120, 180)).save(f"{p}/Morze.jpg", "JPEG", quality=90)
Image.new("RGB", (64, 64), (90, 160, 90)).save(f"{p}/Zielone.png", "PNG")
open(f"{p}/Film.avi", "wb").write(b"RIFF\0\0\x10\x01AVI LIST" + bytes(4096))
PY
FAT=$OBR/fat32.img EXFAT=$OBR/exfat.img NTFS=$OBR/ntfs.img DANE=$OBR/dane.img ZNAK=$OBR/znak.img CZESC=$OBR/czesc.img
: > "$CZESC"; truncate -s 260M "$CZESC"
mformat -i "$CZESC" -F -v "ZDJECIA K1" :: || blad "mformat"
mmd -i "$CZESC" ::/Album ::/Nagrania
mcopy -i "$CZESC" "$OBR/pliki/Morze.jpg" "$OBR/pliki/Zielone.png" "$OBR/pliki/Film.avi" ::/Album/
mcopy -i "$CZESC" "$K1_REPO/testy/host/korpus-muzyka/proba.flac" "$K1_REPO/testy/host/korpus-muzyka/proba.mp3" ::/Nagrania/
: > "$FAT"; truncate -s 262M "$FAT"
printf 'label: dos\nstart=2048, size=532480, type=c\n' | sfdisk -q "$FAT" >/dev/null || blad "sfdisk (FAT32)"
dd if="$CZESC" of="$FAT" bs=512 seek=2048 conv=notrunc,sparse status=none
xz -dc "$K1_REPO/testy/host/obrazy-pendrive/exfat.img.xz" > "$EXFAT"
xz -dc "$K1_REPO/testy/host/obrazy-pendrive/ntfs.img.xz" > "$NTFS"
(cd "$OBR" && sha256sum fat32.img exfat.img ntfs.img > przed.sha256)
: > "$DANE"; truncate -s 256M "$DANE"
printf 'label: gpt\nstart=2048, size=520192, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none

"$K1_REPO/scripts/uruchom-qemu.sh" --log "$LOG" --monitor "$MON" --czas "$CZAS" \
    --obraz "$K1_WYNIK/rdzen-test.squashfs" \
    --qemu "-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e
            -drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0
            -device qemu-xhci,id=xhci -drive if=none,id=fat,file=$FAT,format=raw
            -device usb-storage,id=pen1,bus=xhci.0,drive=fat" &
QPID=$!
r=0
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$LOG" "$MON" "$TESTY" "$CZAS" "$EXFAT" "$NTFS" <<'PY' || r=1
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, exfat, ntfs = sys.argv[1:7]
q = Maszyna(log, mon, out, float(limit), "pendrive-otwieranie")
czekaj, sprawdz, ile = q.czekaj, q.sprawdz, q.ile
W = r"K1-PLIKI: widok: ([^,]+), (\d+) elementów"


def widok(akcja, miejsce, ile_, czas=60):
    """`akcja`, then Pliki show `miejsce` with `ile_` entries."""
    n = ile(W)
    akcja()
    for _ in range(6):
        m = czekaj(W, od=n, czas=czas)
        if m and m.group(1) == miejsce and int(m.group(2)) == ile_:
            return True
        n += 1
    return False


def dwuklik_w(nr):
    e = q.czekaj_na_element("Pliki", f"wiersz {nr}")
    if e:
        q.dwuklik(*q.srodek(e))


def z_menu(nazwa):
    q.klik_w("Pasek", "Start", czas=30)
    q.czekaj_na_element("Menu Start", "Wyłącz", czas=30)
    q.przewin_do("Menu Start", nazwa)
    q.klik_w("Menu Start", nazwa)


def na_wierzch(okno):
    """The window under others: a click on the bar brings it to the top."""
    q.klik_w("Pasek", okno)


if not sprawdz("pulpit gotowy, opis ekranu", czekaj(r"K1-GUI: pulpit gotowy", czas=300) and
               q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
z_menu("Pliki")
sprawdz("Pliki otwarte, pierwszy pendrive widoczny", q.czekaj_na_element("Pliki", "Pendrive", czas=60) and
        czekaj(r"K1-PLIKI: pliki wczytane", czas=60))
for nr, plik in ((2, exfat), (3, ntfs)):
    q.monitor(f"drive_add 0 if=none,id=d{nr},file={plik},format=raw", f"device_add usb-storage,id=pen{nr},drive=d{nr},bus=xhci.0")
    sprawdz(f"pendrive {nr} włożony w trakcie: osobne miejsce „Pendrive {nr}”, własny czytnik (UID 106)",
            czekaj(rf"K1-PLIKI: pendrive {nr}: jest", czas=60) and q.czekaj_na_element("Pliki", f"Pendrive {nr}", czas=60) and
            czekaj(rf"K1-NADZORCA: pendrive {nr}: czytnik dla sd[a-z]+ \(tylko odczyt\), pid \d+, uid 106", czas=60))
sprawdz("czytniki rozpoznają FAT32, exFAT i NTFS",
        all(czekaj(rf"K1-CZYTNIK: pendrive: {s}, klaster", czas=60) for s in ("FAT32", "exFAT", "NTFS")))
sprawdz("trzy pendrive'y mają nazwy", all(czekaj(rf"K1-PLIKI: pendrive {i}: czytnik gotowy, ma nazwę", czas=60) for i in (1, 2, 3)))
q.zrzut("nazwy", gdy=lambda w, h, px: True)

# 2. exFAT: rows — Duzo, Wakacje, duzy.bin, kawalki.bin, pusty.txt, Zdjęcie Łódź.txt (folders first, then by name)
sprawdz("exFAT: 6 elementów (bez ukrytego)", widok(lambda: q.klik_w("Pliki", "Pendrive 2"), "Pendrive", 6))
q.zrzut("exfat", gdy=lambda w, h, px: True)
sprawdz("exFAT: folder z 1100 plikami — wszystkie", widok(lambda: dwuklik_w(1), "Pendrive", 1100, czas=120))
widok(lambda: q.klik_w("Pliki", "Pendrive 2"), "Pendrive", 6)
OTW = r"K1-NOTATKI: otwarto plik z pendrive'a \((\d+) B\)"
dwuklik_w(6)
sprawdz("tekst z exFAT → Notatki: nadzorca przynosi kanał, Notatki czytają plik (4 B)",
        czekaj(r"K1-NADZORCA: pendrive 2: aplikacja \d+ otwiera plik bez importu", czas=60) and
        (m := czekaj(OTW, czas=60)) and m.group(1) == "4")
q.zrzut("notatki", gdy=lambda w, h, px: True)
ZAP = r"K1-NOTATKI: zapisano"
sprawdz("NEGATYWNY: samo obejrzenie pliku niczego nie zapisuje", q.cisza(ZAP, 4))
n = ile(ZAP)
q.pisz("x")
sprawdz("zmiana zapisuje się jako nowa notatka w K1", czekaj(ZAP, od=n, czas=60))
q.zamknij("Notatki")

# 3. NTFS: Duzo, Skompresowane, Wakacje, druga nazwa.bin, duzy.bin, dziurawy.bin, kawalki.bin, pusty.txt, w rekordzie.txt,
# Zdjęcie Łódź.txt
sprawdz("NTFS: 10 elementów (bez ukrytych i dowiązań)", widok(lambda: q.klik_w("Pliki", "Pendrive 3"), "Pendrive", 10))
q.zrzut("ntfs", gdy=lambda w, h, px: True)
n = ile(OTW)
dwuklik_w(9)
sprawdz("tekst z NTFS → Notatki (7 B, treść w samym rekordzie pliku)", (m := czekaj(OTW, od=n, czas=60)) and m.group(1) == "7")
q.zamknij("Notatki")

# 4. FAT32: a picture
sprawdz("FAT32: 2 foldery", widok(lambda: q.klik_w("Pliki", "Pendrive"), "Pendrive", 2))
sprawdz("Album: 3 pliki", widok(lambda: dwuklik_w(1), "Pendrive", 3))
n = ile(r"K1-NADZORCA: pendrive 1: aplikacja")
dwuklik_w(1)
sprawdz("NEGATYWNY: film bez aplikacji zostaje w Plikach", czekaj(r"K1-PLIKI: plik bez aplikacji \(typ \d+\)", czas=60) and
        q.cisza(r"K1-NADZORCA: pendrive 1: aplikacja", 3))
dwuklik_w(2)
sprawdz("zdjęcie z pendrive'a → Podgląd, bez importu: zdjęcie 1 z 2, dekoder w klatce",
        czekaj(r"K1-NADZORCA: pendrive 1: aplikacja \d+ otwiera plik bez importu", od=n, czas=60) and
        czekaj(r"K1-PODGLAD: zdjęcie 1 z 2", czas=60) and czekaj(r"K1-PODGLAD: obraz: 80x60", czas=90))
q.zrzut("podglad", gdy=lambda w, h, px: True)
kosz = q.czekaj_na_element("Podgląd", "Do Kosza", czas=30)
sprawdz("NEGATYWNY: „Do Kosza” wyszarzone — pendrive jest tylko czytany", kosz and not q.element("Podgląd", "Do Kosza", dostepny=True))
q.klik_w("Podgląd", "Następne zdjęcie")
sprawdz("„następne”: drugie zdjęcie z folderu pendrive'a", czekaj(r"K1-PODGLAD: zdjęcie 2 z 2", czas=60) and
        czekaj(r"K1-PODGLAD: obraz: 64x64", czas=90))

# 5. music
na_wierzch("Pliki")
sprawdz("Nagrania: 2 pliki", widok(lambda: q.klik_w("Pliki", "Pendrive"), "Pendrive", 2) and
        widok(lambda: dwuklik_w(2), "Pendrive", 2))
dwuklik_w(1)
sprawdz("utwór z pendrive'a → Muzyka: gra go z pendrive'a, na liście utwory z tego folderu (2)",
        czekaj(r"K1-MUZYKA: plik do otwarcia z pendrive'a", czas=60) and czekaj(r"K1-MUZYKA: gra: utwór \d z 2", czas=90) and
        q.czekaj_na_element("Muzyka", "Moja biblioteka", czas=30))
q.zrzut("muzyka", gdy=lambda w, h, px: True)
q.klik_w("Muzyka", "Moja biblioteka")
sprawdz("„Moja biblioteka”: z powrotem muzyka z Plików (pusto)", czekaj(r"K1-MUZYKA: z pendrive'a do biblioteki", czas=30) and
        q.czekaj_na(lambda: not q.element("Muzyka", "Moja biblioteka"), czas=30))
q.zamknij("Muzyka")

# 6. pulled out while Podgląd shows its picture
n = ile(r"K1-PLIKI: pendrive 1: brak")
q.monitor("device_del pen1")
sprawdz("wyjęty w trakcie: czytnik zatrzymany, miejsce znika, Podgląd mówi o tym i żyje",
        czekaj(r"K1-NADZORCA: pendrive 1: odłączony — zatrzymuję czytnik", czas=60) and
        czekaj(r"K1-PLIKI: pendrive 1: brak", od=n, czas=60) and czekaj(r"K1-PODGLAD: pendrive odłączony", czas=60) and
        q.czekaj_na(lambda: not q.element("Pliki", "Pendrive"), czas=30) and q.element("Podgląd", "Zamknij"))
na_wierzch("Podgląd")
q.zrzut("wyjety", gdy=lambda w, h, px: True)
q.zamknij("Podgląd")
sprawdz("pozostałe pendrive'y działają dalej", widok(lambda: q.klik_w("Pliki", "Pendrive 3"), "Pendrive", 10) and
        widok(lambda: q.klik_w("Pliki", "Pendrive 2"), "Pendrive", 6))

# 7. nothing taken over
sprawdz("w Plikach: Obrazy i Muzyka puste — nic nie zostało zaimportowane",
        widok(lambda: q.klik_w("Pliki", "Obrazy"), "Obrazy", 0) and widok(lambda: q.klik_w("Pliki", "Muzyka"), "Muzyka", 0))
t = q.tekst()
sprawdz("nazwy plików i pendrive'ów nie trafiają do logu",
        not re.search(r"Morze|Zielone|proba\.|Zdjęcie Łódź|rekordzie\.txt|Łódź 2026|Kopia zdjęć|ZDJECIA|Album|Nagrania", t))
q.czysty_log()
q.koniec()
PY
zamknij_qemu "$MON" $QPID
if (cd "$OBR" && sha256sum -c --quiet przed.sha256); then
    echo "  [OK]    obrazy trzech pendrive'ów bez jednego zmienionego bajtu"
else
    echo "  [BŁĄD]  K1 zmienił obraz pendrive'a"; r=1
fi
if [ $r -eq 0 ]; then info "pendrive-otwieranie: OK"; else echo "[k1] pendrive-otwieranie: BŁĄD (log: $LOG)"; fi
exit $r
