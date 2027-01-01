#!/bin/sh
# Test 0.33.6 (ADR 0135): instalacja K1 na dysk, który się psuje (QEMU: blkdebug i ograniczona prędkość). Pendrive K1 (obraz USB, UEFI).
#   1. „proba”: dysk odmawia każdego zapisu — próba dysku kończy pracę przed czyszczeniem, kod -17, na hoście dysk bajt w bajt
#      jak przedtem;
#   2. „staly”: jedno miejsce dysku nie przyjmuje zapisu nigdy — okno mówi, gdzie i dlaczego (kod -4, dysk, MiB, błąd jądra 5), tablicy
#      partycji nie ma;
#   3. „prad”: komputer wyłączony w połowie kopiowania;
#   4. „dalej”: ten sam dysk, a do tego kilka błędów zapisu z rzędu i bardzo wolny początek — okno mówi, że dysk milczy; instalacja
#      idzie dalej od miejsca przerwania, powtarza nieudane zapisy i się udaje;
#   5. „zapas”: miejsce A tego dysku zniszczone — GRUB uruchamia kopię z miejsca B, K1 ją potwierdza;
#   6. „bez-env”: do tego zniszczony grubenv — K1 też wstaje.
# Same wybrane przebiegi: K1_PRZEBIEGI="proba staly" scripts/test-awaria-zapisu.sh (CI — zawsze wszystkie; „dalej” wymaga „prad”,
# „zapas” i „bez-env” — „dalej”). Dowody: build/testy/awaria-*.log, zrzuty build/testy/awaria-*.png. Wymaga: scripts/zbuduj.sh, sfdisk.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-500}
USBIMG=$K1_WYNIK/k1-$K1_WERSJA-test-usb.img
PEN=$TESTY/awaria-pendrive.img DYSK=$TESTY/awaria-dysk.img DYSK2=$TESTY/awaria-dysk2.img
mkdir -p "$TESTY"; rm -f "$TESTY"/awaria-*
[ -f "$USBIMG" ] || blad "brak obrazu USB $USBIMG (scripts/zbuduj-usb.sh)"
r=0

# $1 = run; the rest: arguments of uruchom-qemu.sh
uruchom() {
    tryb=$1; shift
    LOG=$TESTY/awaria-$tryb.log MON=$TESTY/awaria-$tryb.sock
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$LOG" --monitor "$MON" --czas "$CZAS" "$@" &
    QPID=$!
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$tryb" "$LOG" "$MON" "$TESTY" "$CZAS" "$DYSK" <<'PY' || r=1
import os, sys, time
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
tryb, dysk = sys.argv[1], sys.argv[6]
q = Maszyna(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5], "awaria")
czekaj, sprawdz = q.czekaj, q.sprawdz
def koniec():
    q.czysty_log()
    q.koniec()

g = czekaj(r"K1-GUI: pulpit gotowy: Start (\d+),(\d+), aplikacje od (\d+),(\d+) co (\d+)", czas=200)
sprawdz(f"{tryb}: pulpit gotowy", g)
if not g: koniec()
if tryb == "zapas":
    sprawdz("zapas: K1 wystartował z kopii w miejscu B i ją potwierdził",
            czekaj(r"K1-NADZORCA: A/B: nowa wersja [0-9.]+ wystartowała — potwierdzona \(sda1, miejsce b\)", czas=90))
if tryb in ("zapas", "bez-env"):  # slot A has no file system any more: a desktop is K1 from slot B
    koniec()
czekaj(r"K1-WEJSCIE: gotowe", czas=60)
q.klik(int(g.group(1)), int(g.group(2)))
m = czekaj(r"menu Start otwarte \(pierwszy wiersz (\d+),(\d+) co (\d+)", czas=20)
if not m: sprawdz(f"{tryb}: menu Start", False); koniec()
q.klik(int(m.group(1)), int(m.group(2)) + 4 * int(m.group(3)))
o = czekaj(r"K1-EKRAN: okno (\d+) \(instalacja\) (\d+)x(\d+) w (\d+),(\d+)", czas=30)
d = czekaj(r"K1-INSTALACJA: dyski: 1 \(system do skopiowania: jest\); dysk 1 (\d+),(\d+) co (\d+); przycisk (\d+),(\d+)", czas=40)
if not (o and d): sprawdz(f"{tryb}: Instalator z jednym dyskiem", False); koniec()
ox, oy = int(o.group(4)), int(o.group(5))
q.klik(ox + int(d.group(1)), oy + int(d.group(2)))
q.klik(ox + int(d.group(4)), oy + int(d.group(5)))
p = czekaj(r"K1-INSTALACJA: potwierdzenie: dysk \d+; usuń i zainstaluj (\d+),(\d+), anuluj (\d+),(\d+)", czas=15)
if not p: sprawdz(f"{tryb}: ekran „Na pewno?”", False); koniec()
q.monitor("sendkey u", "sendkey s", "sendkey u", "sendkey n")
q.klik(ox + int(p.group(1)), oy + int(p.group(2)))
sprawdz(f"{tryb}: zapis zaczęty", czekaj(r"K1-NADZORCA: instalator: instalacja na dysku — sda", czas=20))

if tryb == "proba":
    sprawdz("proba: dysk bez zapisu odpada przed czyszczeniem (kod -17, dysk, błąd jądra 5)",
            czekaj(r"K1-INSTALACJA: kod -17, nośnik 2, \d+ MiB, błąd jądra 5", czas=300))
    q.zrzut("proba")
    koniec()
if tryb == "staly":
    w = czekaj(r"K1-INSTALACJA: kod (-\d+), nośnik (\d), (\d+) MiB, błąd jądra (\d+)", czas=400)
    sprawdz("staly: okno zna miejsce i powód (zapis, dysk, 150 MiB, błąd jądra 5)",
            w and w.groups() == ("-4", "2", "150", "5"), w.group(0) if w else "brak")
    sprawdz("staly: program zapisujący próbował więcej niż raz", q.ile(r"K1-INSTALATOR: nośnik nie wykonał polecenia \([^)]*\) — próba 4 z 4") > 0)
    q.zrzut("staly")
    koniec()
if tryb == "prad":
    sprawdz("prad: próba dysku udana, kopiowanie trwa", czekaj(r"K1-INSTALATOR: próba dysku przed kasowaniem: zapis i odczyt w 4 miejscach zgodne", czas=120))
    od = time.monotonic()
    while os.stat(dysk).st_blocks * 512 < 120 << 20 and time.monotonic() - od < 200:
        q.cisza(r"K1-INSTALATOR: gotowe", 0.2)
    sprawdz("prad: wyłączony w połowie kopiowania", q.ile(r"K1-INSTALATOR: gotowe") == 0, f"{os.stat(dysk).st_blocks >> 11} MiB na dysku")
    q.monitor("quit")
    sys.exit(0 if all(q.wyniki) else 1)
# dalej
sprawdz("dalej: okno mówi, że dysk milczy", czekaj(r"K1-INSTALACJA: zapis: nośnik nie odpowiada od \d+ s", czas=200))
q.zrzut("dalej-milczy")
q.monitor("block_set_io_throttle dysk 0 0 0 0 0 0")
sprawdz("dalej: instalacja się udaje", czekaj(r"K1-INSTALATOR: gotowe: K1 zainstalowany", czas=400)
        and czekaj(r"K1-INSTALACJA: zainstalowano", czas=20))
b = czekaj(r"K1-INSTALATOR: na dysku było już (\d+) MiB tego systemu \(przerwany zapis\)", czas=1)
sprawdz("dalej: co było na dysku, nie zapisane drugi raz", b and int(b.group(1)) >= 20, b.group(0) if b else "brak")
sprawdz("dalej: błędy zapisu powtórzone i udane",
        czekaj(r"nośnik zgłaszał błędy, zapis się powiódł \(ponowień [1-9]", czas=1))
koniec()
PY
    zamknij_qemu "$MON" $QPID
}
chce() { case " ${K1_PRZEBIEGI:-proba staly prad dalej zapas bez-env} " in *" $1 "*) return 0 ;; esac; return 1; }
# a SATA disk in front of which blkdebug breaks writes: $1 = image, $2 = rules of blkdebug; $3 = more of -drive
dysk_zly() {
    echo "-drive if=none,id=dysk,format=raw,werror=report,rerror=report,file.driver=blkdebug,file.image.driver=file,file.image.filename=$1$2$3 -device ide-hd,bus=ide.0,drive=dysk"
}
regula() { # $1 = number, $2 = the rest: a write fails with EIO
    echo ",file.inject-error.$1.event=none,file.inject-error.$1.iotype=write,file.inject-error.$1.errno=5$2"
}

echo "[k1] test awarii zapisu: instalacja na psujący się dysk"
cp --sparse=always "$USBIMG" "$PEN"
if chce proba; then
    truncate -s 4G "$DYSK2"
    python3 -I -c 'import sys; f=open(sys.argv[1],"r+b"); [(f.seek(m<<20), f.write(bytes([m % 251]) * 4096)) for m in (0, 1, 700, 2048, 4095)]; f.close()' "$DYSK2"
    przed=$(sha256sum <"$DYSK2")
    uruchom proba --pendrive "$PEN" --qemu "$(dysk_zly "$DYSK2" "$(regula 0 '')" '')"
    if [ "$(sha256sum <"$DYSK2")" = "$przed" ]; then echo "  [OK]    proba: dysk bajt w bajt jak przedtem"
    else echo "  [BŁĄD]  proba: dysk się zmienił"; r=1; fi
fi
if chce staly; then
    rm -f "$DYSK2"; truncate -s 4G "$DYSK2"
    uruchom staly --pendrive "$PEN" --qemu "$(dysk_zly "$DYSK2" "$(regula 0 ,file.inject-error.0.sector=$((150 * 2048 + 1000)))" '')"
    if sfdisk -d "$DYSK2" >/dev/null 2>&1; then echo "  [BŁĄD]  staly: po nieudanym zapisie jest tablica partycji"; r=1
    else echo "  [OK]    staly: bez tablicy partycji (dysk nie udaje działającego K1)"; fi
fi
rm -f "$DYSK2"
if chce prad; then
    truncate -s 4G "$DYSK"
    uruchom prad --pendrive "$PEN" --qemu "-drive if=none,id=dysk,file=$DYSK,format=raw,throttling.bps-write=8388608 -device ide-hd,bus=ide.0,drive=dysk"
fi
if chce dalej; then
    # The kernel tries one command six times itself: fourteen errors in a row reach the writing program twice
    reguly=
    for i in 0 1 2 3 4 5 6 7 8 9 10 11 12 13; do
        reguly=$reguly$(regula $i ",file.inject-error.$i.once=on,file.inject-error.$i.sector=$((200 * 2048 + 1000))")
    done
    uruchom dalej --pendrive "$PEN" --qemu "$(dysk_zly "$DYSK" "$reguly" ,throttling.bps-read=40960)"
    if sfdisk --verify "$DYSK" >/dev/null 2>&1; then echo "  [OK]    dalej: poprawna tablica partycji"
    else echo "  [BŁĄD]  dalej: brak poprawnej tablicy partycji"; r=1; fi
fi
zniszcz() { # $1 = where its offset stands in K1-EFI's layout block (16: grubenv, 32: slot A), $2 = bytes zeroed from there
    python3 -I -c 'import sys
f = open(sys.argv[1], "r+b"); f.seek(1048576 + 1024 + int(sys.argv[2])); od = int.from_bytes(f.read(8), "little")
f.seek(1048576 + od); f.write(bytes(int(sys.argv[3]))); f.close()' "$DYSK" "$1" "$2"
}
if chce zapas; then
    zniszcz 32 65536
    uruchom zapas --dysk-uefi "$DYSK"
fi
if chce bez-env; then
    zniszcz 32 65536
    zniszcz 16 1024
    uruchom bez-env --dysk-uefi "$DYSK"
fi
rm -f "$DYSK" "$PEN"
if [ $r -eq 0 ]; then info "awaria zapisu: wszystko zaliczone (zrzuty: $TESTY/awaria-*.png)"; else echo "[k1] awaria zapisu: BŁĄD (logi: $TESTY/awaria-*.log)"; fi
exit $r
