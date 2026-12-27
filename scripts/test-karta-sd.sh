#!/bin/sh
# Test 0.32.2 (ADR 0129; powtarzalny): KARTA SD w czytniku laptopa (SDHCI na PCI) — nie jest dyskiem komputera, tylko nośnikiem jak
# pendrive. Klikanie po nazwach (dysk „k1-test-opis”).
#   1. karta FAT32 w czytniku od startu: Pliki pokazują jej miejsce i nazwę „Karta SD” (zrzut), czytnik w klatce czyta foldery
#   2. import pliku 3,5 MB do Dokumentów (treść wraca w 3.)
#   3. zapis na kartę: „Nowy folder” i kopia pliku z Dokumentów (pisarz w klatce)
#   4. NEGATYWNY: Instalator widzi jeden dysk (SATA), karty nie proponuje
#   5. „Wysuń”: miejsce znika, czytnik zatrzymany; druga karta w tym samym czytniku (zmiana nośnika) jest nowym nośnikiem
#   6. po teście fsck.fat bez błędów, kopia co do bajtu; brak awarii i odrzuconych komunikatów
# Dowody: build/testy/karta-sd.log, zrzuty build/testy/karta-sd-*.png. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-600}
LOG=$TESTY/karta-sd.log MON=$TESTY/karta-sd.sock OBR=$TESTY/karta-sd-obrazy
mkdir -p "$OBR/pliki"; rm -f "$LOG" "$MON"
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1 PATH="$PATH:/usr/sbin"

echo "[k1] test karta-sd (0.32.2): karta SD w Plikach — odczyt, zapis, „Wysuń”; Instalator jej nie proponuje"
python3 -I - "$OBR/pliki" <<'PY'
import hashlib, sys
b = b"".join(hashlib.sha256(b"k1-karta-sd %d" % i).digest() for i in range(114688))  # 3,5 MiB: four pieces
open(f"{sys.argv[1]}/pomiary.bin", "wb").write(b)
PY
KARTA=$OBR/karta.img DRUGA=$OBR/druga.img DANE=$OBR/dane.img ZNAK=$OBR/znak.img CZESC=$OBR/czesc.img
karta() { # OBRAZ NAZWA [PLIK] — a card's size is a power of two (QEMU asks for it)
    : > "$CZESC"; truncate -s 100M "$CZESC"
    mformat -i "$CZESC" -F ${2:+-v "$2"} :: || blad "mformat"
    [ -z "${3:-}" ] || mcopy -i "$CZESC" "$3" ::/
    rm -f "$1"; truncate -s 128M "$1"
    printf 'label: dos\nstart=2048, size=204800, type=c\n' | sfdisk -q "$1" >/dev/null || blad "sfdisk ($1)"
    dd if="$CZESC" of="$1" bs=512 seek=2048 conv=notrunc,sparse status=none
}
karta "$KARTA" "" "$OBR/pliki/pomiary.bin"
karta "$DRUGA" ""
rm -f "$DANE"; truncate -s 2G "$DANE"
printf 'label: gpt\nstart=2048, size=520192, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none

"$K1_REPO/scripts/uruchom-qemu.sh" --log "$LOG" --monitor "$MON" --czas "$CZAS" \
    --obraz "$K1_WYNIK/rdzen-test.squashfs" \
    --qemu "-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e
            -drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0
            -device sdhci-pci -drive if=none,id=karta,file=$KARTA,format=raw -device sd-card,id=sd,drive=karta" &
QPID=$!
r=0
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$LOG" "$MON" "$TESTY" "$CZAS" "$DRUGA" <<'PY' || r=1
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, druga = sys.argv[1:6]
q = Maszyna(log, mon, out, float(limit), "karta-sd")
czekaj, sprawdz, ile = q.czekaj, q.sprawdz, q.ile
W = r"K1-PLIKI: widok: ([^,]+), (\d+) elementów"
KONIEC = r"K1-PLIKI: zapis na pendrive: koniec \(([^)]+)\) — zrobione (\d+), nieudane (\d+)"


def widok(miejsce, ile_, czas=60):
    """A click on the place `miejsce`, then Pliki show it with `ile_` entries."""
    n = ile(W)
    q.klik_w("Pliki", miejsce)
    for _ in range(6):
        m = czekaj(W, od=n, czas=czas)
        if m and m.group(1) == miejsce and int(m.group(2)) == ile_:
            return True
        n += 1
    return False


def zapis(akcja, co, zrobione):
    n = ile(KONIEC)
    akcja()
    m = czekaj(KONIEC, od=n, czas=90)
    return m is not None and (m.group(1), int(m.group(2)), int(m.group(3))) == (co, zrobione, 0)


def program(nazwa):
    q.klik_w("Pasek", "Start", czas=30)
    q.czekaj_na_element("Menu Start", "Wyłącz", czas=30)
    q.przewin_do("Menu Start", nazwa)
    q.klik_w("Menu Start", nazwa)


if not sprawdz("pulpit gotowy, opis ekranu", czekaj(r"K1-GUI: pulpit gotowy", czas=300) and
               q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
sprawdz("jądro: karta SD w czytniku na PCI", czekaj(r"mmcblk0: mmc0:\S+ \S+ 128 MiB", czas=30))

# 4. first, while only the desktop is up: the card is no disk of this computer
program("Instalator")
sprawdz("NEGATYWNY: Instalator widzi jeden dysk (SATA), karty SD nie", czekaj(r"K1-NADZORCA: instalator: dysków 1,", czas=60))
q.zamknij("Instalator")

# 1. the card in Pliki
program("Pliki")
sprawdz("Pliki: miejsce karty SD, czytnik dla mmcblk0", q.czekaj_na_element("Pliki", "Pendrive", czas=60) and
        czekaj(r"K1-NADZORCA: pendrive 1 \(karta SD\): podłączony", czas=30) and
        czekaj(r"K1-NADZORCA: pendrive 1: czytnik dla mmcblk0 \(tylko odczyt\)", czas=30) and
        czekaj(r"K1-PLIKI: pendrive 1: czytnik gotowy", czas=60))
sprawdz("karta: 1 plik", widok("Pendrive", 1))
q.zrzut("miejsce", gdy=lambda w, h, px: True)

# 2., 3. import, a folder, the copy back
q.klik_w("Pliki", "Importuj wszystkie")
sprawdz("import z karty: 1 plik", czekaj(r"K1-PLIKI: import: koniec — zapisane 1", czas=90))
sprawdz("„Nowy folder” na karcie, pisarz w klatce", zapis(lambda: q.klik_w("Pliki", "Nowy folder"), "nowy folder", 1) and
        czekaj(r"K1-NADZORCA: pendrive 1: pisarz dla mmcblk0 \(zapis\), pid \d+, uid 113", czas=30))
q.pisz("k", "1", "ret")


def kopiuj():
    q.klik_w("Pliki", "wiersz 1")
    q.prawy_klik(*q.srodek(q.czekaj_na_element("Pliki", "wiersz 1")))
    q.klik_w("Pliki", "Kopiuj na Pendrive 1")


sprawdz("Dokumenty: 1 plik", widok("Dokumenty", 1))
sprawdz("plik z Dokumentów skopiowany na kartę", zapis(kopiuj, "kopiowanie", 1))
sprawdz("karta: folder i 2 pliki", widok("Pendrive", 3))

# 5. ejected; another card in the same reader is a new medium
q.klik_w("Pliki", "Wysuń")
sprawdz("„Wysuń”: karta zniknęła z Plików", czekaj(r"K1-NADZORCA: pendrive 1: wysunięty", czas=30) and
        q.czekaj_na(lambda: not q.element("Pliki", "Pendrive"), czas=30))
n = ile(r"K1-NADZORCA: pendrive 1 \(karta SD\): podłączony")
q.monitor("eject -f karta")
czekaj(r"K1-NADZORCA: pendrive 1: odłączony", czas=30)
q.monitor(f"change karta {druga} raw")
sprawdz("druga karta w tym samym czytniku: nowy nośnik, pusty", czekaj(r"K1-NADZORCA: pendrive 1 \(karta SD\): podłączony", od=n, czas=60) and
        q.czekaj_na_element("Pliki", "Pendrive", czas=30) and widok("Pendrive", 0))
q.czysty_log()
q.koniec()
PY
zamknij_qemu "$MON" $QPID

# 6. what other programs say about the card
spr() { # NAZWA POLECENIE…
    n=$1; shift
    if "$@" > "$OBR/wynik.txt" 2>&1; then echo "  [OK]    $n"; else echo "  [BŁĄD]  $n"; tail -5 "$OBR/wynik.txt"; r=1; fi
}
dd if="$KARTA" of="$CZESC" bs=512 skip=2048 count=204800 status=none
spr "fsck.fat: karta bez błędów" fsck.fat -n "$CZESC"
kopia() { mtype -i "$CZESC" "::/pomiary (2).bin" | cmp - "$OBR/pliki/pomiary.bin"; }
spr "kopia pliku 3,5 MB na karcie co do bajtu" kopia
if [ $r -eq 0 ]; then info "karta-sd: OK"; else echo "[k1] karta-sd: BŁĄD (log: $LOG)"; fi
exit $r
