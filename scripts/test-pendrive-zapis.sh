#!/bin/sh
# Test 0.30.0 (ADR 0116 pkt 7, 8; powtarzalny): ZAPIS NA PENDRIVE i „Wysuń”. Wirtualne pendrive'y USB (xHCI): FAT32 (mtools),
# exFAT (exfatprogs), NTFS (testy/host/obrazy-pendrive), FAT32 z blokadą zapisu. Klikanie po nazwach (dysk
# „k1-test-opis”).
#   1. import dwóch plików z FAT32 (3,5 MB w kawałkach i tekst) do Dokumentów: jest co kopiować
#   2. „Nowy folder” na exFAT: pisarz startuje w klatce dopiero teraz, folder od razu z polem nazwy; nowa nazwa; po pracy
#      pisarz się kończy
#   3. Ctrl+A w Dokumentach i menu „Kopiuj na Pendrive 2”: oba pliki na exFAT; drugi raz — kopie z numerem, nic nie znika
#   4. przeciągnięcie całego folderu Dokumenty na FAT32: folder z zawartością
#   5. „Usuń” na pendrivie pyta; „Anuluj” nic nie zmienia, „Tak, usuń” usuwa na zawsze
#   6. NEGATYWNE: NTFS bez „Nowy folder” i bez „Usuń”, upuszczenie plików — odmowa; pendrive z blokadą zapisu — komunikat,
#      nic poza tym
#   7. „Wysuń”: miejsce znika, czytnik zatrzymany, po wyjęciu i włożeniu pendrive jest znowu
#   8. wyjęcie w trakcie kopiowania: komunikat, Pliki i drugi pendrive działają dalej
#   9. po teście, obcymi programami: fsck.exfat i fsck.fat bez błędów, treść plików co do bajtu, NTFS nietknięty; nazwy nie
#      trafiają do logu, brak awarii i odrzuconych komunikatów
# Dowody: build/testy/pendrive-zapis.log, zrzuty build/testy/pendrive-zapis-*.png. Wymaga: scripts/zbuduj.sh, exfatprogs.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-900}
LOG=$TESTY/pendrive-zapis.log MON=$TESTY/pendrive-zapis.sock OBR=$TESTY/pendrive-zapis-obrazy
mkdir -p "$OBR/pliki"; rm -f "$LOG" "$MON"
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1 PATH="$PATH:/usr/sbin"
for p in mkfs.exfat fsck.exfat fsck.fat mcopy sfdisk; do command -v "$p" >/dev/null || blad "brak programu $p (scripts/przygotuj-srodowisko.sh)"; done

echo "[k1] test pendrive-zapis (0.30.0): kopiowanie na pendrive, nowy folder, usuwanie, „Wysuń”"
python3 -I - "$OBR/pliki" <<'PY'
import hashlib, sys
p = sys.argv[1]
b = b"".join(hashlib.sha256(b"k1-zapis %d" % i).digest() for i in range(114688))  # 3,5 MiB: four pieces
open(f"{p}/Pomiary Łódź.bin", "wb").write(b)
open(f"{p}/Lista zakupów.txt", "w").write("chleb, mleko, jabłka\n" * 40)
PY
FAT=$OBR/fat32.img EXFAT=$OBR/exfat.img NTFS=$OBR/ntfs.img BLOK=$OBR/blokada.img DANE=$OBR/dane.img ZNAK=$OBR/znak.img CZESC=$OBR/czesc.img
fat32() { # OBRAZ NAZWA — tablica MBR i jedna partycja FAT32 z plikami do importu
    : > "$CZESC"; truncate -s 100M "$CZESC"
    mformat -i "$CZESC" -F -v "$2" :: || blad "mformat"
    mcopy -i "$CZESC" "$OBR/pliki/Pomiary Łódź.bin" "$OBR/pliki/Lista zakupów.txt" ::/
    : > "$1"; truncate -s 102M "$1"
    printf 'label: dos\nstart=2048, size=204800, type=c\n' | sfdisk -q "$1" >/dev/null || blad "sfdisk ($1)"
    dd if="$CZESC" of="$1" bs=512 seek=2048 conv=notrunc,sparse status=none
}
fat32 "$FAT" "KOPIE K1"
fat32 "$BLOK" "ZABLOKOWANY"
EXCZ=$OBR/exfat-czesc.img
: > "$EXCZ"; truncate -s 60M "$EXCZ"
mkfs.exfat -c 32K -L "Łódź 2026" "$EXCZ" >/dev/null || blad "mkfs.exfat"
: > "$EXFAT"; truncate -s 62M "$EXFAT"
printf 'label: dos\nstart=2048, size=122880, type=7\n' | sfdisk -q "$EXFAT" >/dev/null || blad "sfdisk (exFAT)"
dd if="$EXCZ" of="$EXFAT" bs=512 seek=2048 conv=notrunc,sparse status=none
xz -dc "$K1_REPO/testy/host/obrazy-pendrive/ntfs.img.xz" > "$NTFS"
(cd "$OBR" && sha256sum ntfs.img blokada.img > przed.sha256)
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
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$LOG" "$MON" "$TESTY" "$CZAS" "$OBR" <<'PY' || r=1
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, obr = sys.argv[1:6]
q = Maszyna(log, mon, out, float(limit), "pendrive-zapis")
czekaj, sprawdz, ile = q.czekaj, q.sprawdz, q.ile
W = r"K1-PLIKI: widok: ([^,]+), (\d+) elementów"
KONIEC = r"K1-PLIKI: zapis na pendrive: koniec \(([^)]+)\) — zrobione (\d+), nieudane (\d+)(, przerwany)?"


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


def zapis(akcja, co, zrobione, nieudane=0, czas=90):
    """`akcja` starts a job on a stick; it ends as said."""
    n = ile(KONIEC)
    akcja()
    m = czekaj(KONIEC, od=n, czas=czas)
    return m is not None and (m.group(1), int(m.group(2)), int(m.group(3))) == (co, zrobione, nieudane)


def dwuklik_w(nr):
    e = q.czekaj_na_element("Pliki", f"wiersz {nr}")
    if e:
        q.dwuklik(*q.srodek(e))


def wloz(nr, plik, reszta=""):
    n = ile(rf"K1-PLIKI: pendrive {nr}: czytnik gotowy")
    q.monitor(f"drive_add 0 if=none,id=d{nr},file={plik},format=raw{reszta}", f"device_add usb-storage,id=pen{nr},drive=d{nr},bus=xhci.0")
    return czekaj(rf"K1-PLIKI: pendrive {nr}: czytnik gotowy", od=n, czas=60)


def upusc(skad, dokad):
    a, b = q.czekaj_na_element("Pliki", skad), q.czekaj_na_element("Pliki", dokad)
    if a and b:
        q.przeciagnij(*q.srodek(a), *q.srodek(b))


if not sprawdz("pulpit gotowy, opis ekranu", czekaj(r"K1-GUI: pulpit gotowy", czas=300) and
               q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
q.klik_w("Pasek", "Start", czas=30)
q.czekaj_na_element("Menu Start", "Wyłącz", czas=30)
q.przewin_do("Menu Start", "Pliki")
q.klik_w("Menu Start", "Pliki")
sprawdz("Pliki otwarte, pendrive z FAT32 na miejscu", q.czekaj_na_element("Pliki", "Pendrive", czas=60) and
        czekaj(r"K1-PLIKI: pendrive 1: czytnik gotowy", czas=60))

# 1. something to copy
sprawdz("FAT32: 2 pliki", widok(lambda: q.klik_w("Pliki", "Pendrive"), "Pendrive", 2))
q.klik_w("Pliki", "Importuj wszystkie")
sprawdz("import: 2 pliki w Dokumentach", czekaj(r"K1-PLIKI: import: koniec — zapisane 2", czas=90))
sprawdz("NEGATYWNY: dotąd nic nie mogło pisać po pendrivie — pisarz nie działał",
        ile(r"K1-NADZORCA: pendrive \d: pisarz") == 0 and ile(r"K1-PISARZ") == 0)

# 2. a new folder on exFAT, named at once
sprawdz("exFAT włożony w trakcie", wloz(2, f"{obr}/exfat.img"))
sprawdz("exFAT: pusty", widok(lambda: q.klik_w("Pliki", "Pendrive 2"), "Pendrive", 0))
sprawdz("„Nowy folder”: zrobiony, pisarz w klatce (UID 113), po pracy się kończy",
        zapis(lambda: q.klik_w("Pliki", "Nowy folder"), "nowy folder", 1) and
        czekaj(r"K1-NADZORCA: pendrive 2: pisarz dla sd[a-z]+ \(zapis\), pid \d+, uid 113", czas=30) and
        czekaj(r"K1-PISARZ: pendrive: exFAT", czas=30) and czekaj(r"K1-PISARZ: koniec: foldery 1, pliki 0, nazwy 0", czas=30))
sprawdz("nazwa nowego folderu czeka na wpisanie", czekaj(r"K1-PLIKI: zmiana nazwy: pole otwarte", czas=30))
q.zrzut("nowy-folder", gdy=lambda w, h, px: True)


def nazwij():
    q.pisz("z", "k", "1", "ret")


sprawdz("nowa nazwa zapisana na pendrivie", zapis(nazwij, "zmiana nazwy", 1) and
        czekaj(r"K1-PISARZ: koniec: foldery 0, pliki 0, nazwy 1", czas=30))

# 3. copies from Dokumenty through the menu, twice
sprawdz("Dokumenty: 2 pliki", widok(lambda: q.klik_w("Pliki", "Dokumenty"), "Dokumenty", 2))


def z_menu():
    q.klik_w("Pliki", "wiersz 1")
    q.klawisze(("ctrl", 1), ("a", 1), ("a", 0), ("ctrl", 0))
    e = q.czekaj_na_element("Pliki", "wiersz 1")
    q.prawy_klik(*q.srodek(e))
    q.czekaj_na_element("Pliki", "Kopiuj na Pendrive 2")
    q.zrzut("menu", gdy=lambda w, h, px: True)
    q.klik_w("Pliki", "Kopiuj na Pendrive 2")


sprawdz("menu zaznaczonych → „Kopiuj na” exFAT: 2 pliki", zapis(z_menu, "kopiowanie", 2) and
        czekaj(r"K1-PISARZ: koniec: foldery 0, pliki 2", czas=30))
sprawdz("drugi raz: jeszcze 2 (nic nie jest zastępowane)", zapis(z_menu, "kopiowanie", 2))
sprawdz("exFAT: 5 elementów", widok(lambda: q.klik_w("Pliki", "Pendrive 2"), "Pendrive", 5))
q.zrzut("skopiowane", gdy=lambda w, h, px: True)

# 4. a whole folder dragged onto FAT32
sprawdz("folder Dokumenty przeciągnięty na FAT32: folder i 2 pliki", zapis(lambda: upusc("Dokumenty", "Pendrive"), "kopiowanie", 3) and
        czekaj(r"K1-PISARZ: pendrive: FAT32", czas=30))
sprawdz("FAT32: folder przybył", widok(lambda: q.klik_w("Pliki", "Pendrive"), "Pendrive", 3))
sprawdz("w nim 2 pliki", widok(lambda: dwuklik_w(1), "Pendrive", 2))

# 5. deleting there: the question
widok(lambda: q.klik_w("Pliki", "Pendrive"), "Pendrive", 3)
q.klik_w("Pliki", "wiersz 2")
q.klik_w("Pliki", "Usuń")
sprawdz("„Usuń” na pendrivie pyta", q.czekaj_na_element("Pliki", "Tak, usuń", czas=30))
q.zrzut("pytanie", gdy=lambda w, h, px: True)
q.klik_w("Pliki", "Anuluj")
sprawdz("NEGATYWNY: „Anuluj” — nic nie usunięte", q.cisza(r"K1-PLIKI: zapis na pendrive: start \(usuwanie\)", 3))


def usun():
    q.klik_w("Pliki", "Usuń")
    q.klik_w("Pliki", "Tak, usuń")


sprawdz("„Tak, usuń”: plik usunięty na zawsze", zapis(usun, "usuwanie", 1) and
        widok(lambda: q.klik_w("Pliki", "Pendrive"), "Pendrive", 2))

# 6. sticks K1 does not write on
sprawdz("NTFS włożony", wloz(3, f"{obr}/ntfs.img"))
sprawdz("NTFS: 10 elementów", widok(lambda: q.klik_w("Pliki", "Pendrive 3"), "Pendrive", 10))
q.klik_w("Pliki", "wiersz 5")
sprawdz("NEGATYWNY: NTFS bez „Nowy folder” i „Usuń”, z „Importuj”", q.czekaj_na_element("Pliki", "Importuj") and
        not q.element("Pliki", "Nowy folder") and not q.element("Pliki", "Usuń"))
n = ile(r"K1-PLIKI: okienko \(odmowa\)")
upusc("Dokumenty", "Pendrive 3")
sprawdz("NEGATYWNY: folder upuszczony na NTFS — odmowa", czekaj(r"K1-PLIKI: okienko \(odmowa\)", od=n, czas=30))
q.zrzut("odmowa", gdy=lambda w, h, px: True)
q.klik_w("Pliki", "OK")
sprawdz("pendrive z blokadą zapisu włożony", wloz(4, f"{obr}/blokada.img", ",readonly=on"))
sprawdz("NEGATYWNY: blokada zapisu — „Nowy folder” się nie udaje, bez awarii",
        widok(lambda: q.klik_w("Pliki", "Pendrive 4"), "Pendrive", 2) and
        zapis(lambda: q.klik_w("Pliki", "Nowy folder"), "nowy folder", 0, 1))
q.zrzut("blokada", gdy=lambda w, h, px: True)

# 7. "Wysuń"
n = ile(r"K1-PLIKI: pendrive 2: brak")
q.klik_w("Pliki", "Wysuń 2")
sprawdz("„Wysuń”: czytnik zatrzymany, miejsce znika, można wyjąć",
        czekaj(r"K1-NADZORCA: pendrive 2: wysunięty — można go wyjąć", czas=30) and czekaj(r"K1-PLIKI: pendrive 2: brak", od=n, czas=30) and
        q.czekaj_na(lambda: not q.element("Pliki", "Pendrive 2"), czas=30))
q.zrzut("wysuniety", gdy=lambda w, h, px: True)
sprawdz("NEGATYWNY: nie wraca sam, dopóki tkwi w porcie", q.cisza(r"K1-PLIKI: pendrive 2: jest", 8))
n = ile(r"K1-PLIKI: pendrive 2: czytnik gotowy")
q.monitor("device_del pen2")
sprawdz("wyjęty i włożony: jest znowu, z tym, co K1 zapisał", czekaj(r"K1-NADZORCA: pendrive 2: odłączony", czas=30) and
        # QEMU lets go of the stick's file a moment after the device: until then it refuses a new one ("already in use")
        q.czekaj_na(lambda: not re.search(r"^d2 ", q.monitor_tekst("info block"), re.M), czas=30) and
        wloz(2, f"{obr}/exfat.img") and widok(lambda: q.klik_w("Pliki", "Pendrive 2"), "Pendrive", 5))
q.klik_w("Pliki", "Wysuń 2")
czekaj(r"K1-PLIKI: pendrive 2: brak", od=n + 1, czas=30)

# 8. pulled out while K1 writes: the first stick
PRZERWANE = r"K1-PLIKI: zapis na pendrive: koniec \(kopiowanie\) — zrobione \d+, nieudane [1-3]"
os.system(f"cp --sparse=always '{obr}/fat32.img' '{obr}/fat32-po.img'")  # nothing writes on it now: every job ends with fdatasync
# As slow as a cheap stick (512 KiB/s): the 3.5 MB take seconds, also with KVM — else the copying can end before the stick is out
q.monitor("block_set_io_throttle fat 0 0 524288 0 0 0")
n, m = ile(PRZERWANE), ile(r"K1-NADZORCA: pendrive 1: pisarz")
upusc("Dokumenty", "Pendrive")
czekaj(r"K1-NADZORCA: pendrive 1: pisarz", od=m, czas=30)
q.monitor("device_del pen1")
sprawdz("wyjęty w trakcie kopiowania: pisarz zatrzymany, Pliki mówią, ile zrobiono", czekaj(PRZERWANE, od=n, czas=60) and
        czekaj(r"K1-PLIKI: pendrive 1: brak", czas=60) and
        q.czekaj_na(lambda: not q.element("Pliki", "Pendrive"), czas=30))
q.zrzut("wyjety", gdy=lambda w, h, px: True)
sprawdz("Pliki i pozostałe pendrive'y działają dalej", widok(lambda: q.klik_w("Pliki", "Pendrive 3"), "Pendrive", 10) and
        widok(lambda: q.klik_w("Pliki", "Dokumenty"), "Dokumenty", 2))
t = q.tekst()
sprawdz("nazwy plików i pendrive'ów nie trafiają do logu",
        not re.search(r"Pomiary|zakupów|KOPIE K1|ZABLOKOWANY|Łódź 2026|Kopia zdjęć|\bzk1\b", t))
q.czysty_log()
q.koniec()
PY
zamknij_qemu "$MON" $QPID

# 9. what other programs say about the sticks
spr() { # NAZWA POLECENIE…
    n=$1; shift
    if "$@" > "$OBR/wynik.txt" 2>&1; then echo "  [OK]    $n"; else echo "  [BŁĄD]  $n"; tail -5 "$OBR/wynik.txt"; r=1; fi
}
exfat_czysty() { fsck.exfat -n "$1" && ! fsck.exfat -n "$1" 2>&1 | grep -qi "error\|corrupt"; }
exfat_ma() { # OBRAZ PLIK RAZY — a new file lies in one stretch: its bytes, that many times
    python3 -I -c 'import sys; a, b = (open(p, "rb").read() for p in sys.argv[1:3]); n = a.count(b); print(n); sys.exit(n != int(sys.argv[3]))' "$1" "$2" "$3"
}
dd if="$OBR/exfat.img" of="$EXCZ" bs=512 skip=2048 status=none
dd if="$OBR/fat32-po.img" of="$CZESC" bs=512 skip=2048 status=none
spr "fsck.exfat: exFAT bez błędów" exfat_czysty "$EXCZ"
spr "exFAT: treść obu kopii pliku 3,5 MB co do bajtu" exfat_ma "$EXCZ" "$OBR/pliki/Pomiary Łódź.bin" 2
spr "fsck.fat: FAT32 bez błędów" fsck.fat -n "$CZESC"
fat_ma() { mtype -i "$CZESC" "$1" | cmp - "$2"; }
spr "FAT32: treść pliku w skopiowanym folderze co do bajtu" fat_ma "::/Dokumenty/Pomiary Łódź.bin" "$OBR/pliki/Pomiary Łódź.bin"
spr "FAT32: tekst w skopiowanym folderze co do bajtu" fat_ma "::/Dokumenty/Lista zakupów.txt" "$OBR/pliki/Lista zakupów.txt"
fat_glowny() { [ "$(mdir -b -i "$CZESC" :: | wc -l)" = 2 ]; }
spr "FAT32: usunięty plik zniknął, drugi został" fat_glowny
bez_zmian() { (cd "$OBR" && sha256sum -c --quiet przed.sha256); }
spr "NTFS i pendrive z blokadą: ani jednego zmienionego bajtu" bez_zmian
if [ $r -eq 0 ]; then info "pendrive-zapis: OK"; else echo "[k1] pendrive-zapis: BŁĄD (log: $LOG)"; fi
exit $r
