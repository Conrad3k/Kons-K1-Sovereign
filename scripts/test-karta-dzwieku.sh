#!/bin/sh
# Test 0.26.0 (powtarzalny; ADR 0098): KARTA DŹWIĘKOWA, KTÓRA PRZYCHODZI PÓŹNIEJ, ZNIKA I WRACA. Jądro włącza każdy kodek
# wyciszony, a kontrolki karty dodaje na końcu — usługa dźwięku, która dostała kartę o chwilę za wcześnie, grała w wyciszoną
# kartę aż do następnego startu (Zephyrus właściciela: „czasem po starcie nie ma dźwięku”). Start ma tę chwilę raz, więc
# program testowy (testy/system/t_karta_dzwieku.c) odłącza i podłącza sterownik karty dziesięć razy i za każdym razem czyta
# z karty, czy jej wyjście jest włączone; na końcu zostawia kartę bez sterownika — nadzorca ma ją przywrócić sam
# (karta_ratunek.c). Drugi przebieg, NEGATYWNY: kontroler HD Audio bez kodeków — K1 próbuje dwa razy, mówi „brak karty
# dźwiękowej” i działa dalej.
# Dowody: build/testy/karta-dzwieku-*.log. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-600}
mkdir -p "$TESTY"; rm -f "$TESTY"/karta-dzwieku-*
export LC_ALL=C.UTF-8
r=0

cat > "$K1_BUDOWA/karta_dzwieku.py" <<'PY'
import os, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, przebieg = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), sys.argv[5]
q = Maszyna(log, mon, out, limit, f"karta-dzwieku-{przebieg}")
czekaj, sprawdz = q.czekaj, q.sprawdz

if przebieg == "powroty":
    m = czekaj(r"K1-TEST: WYNIK: (\S+) \((\d+)/(\d+)\)", czas=limit)
    sprawdz("program testowy: karta gra po starcie i po każdym powrocie", m and m.group(1) == "OK", m and m.group(0))
    sprawdz("nadzorca przywrócił kartę bez sterownika", q.ile(r"K1-NADZORCA: dźwięk: ratunek karty 8086:\w+ — sterownik") > 0)
else:
    sprawdz("pulpit działa", czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.5))
    sprawdz("nadzorca próbuje dwa razy", czekaj(r"dźwięk: ratunek karty 8086:\w+ — sterownik uruchamia", czas=120) and
            czekaj(r"dźwięk: ratunek karty 8086:\w+ — karta schodzi z magistrali", czas=120))
    sprawdz("…i mówi, że karta nie odpowiada, a dźwięku nie ma", czekaj(r"dźwięk: karta 8086:\w+ nadal nie odpowiada", czas=120)
            and czekaj(r"K1-NADZORCA: dźwięk: brak karty dźwiękowej", czas=60) and
            czekaj(r"K1-DZWIEK: komputer nie ma karty dźwiękowej", czas=60))
    sprawdz("po próbach żadna usługa nie padła", q.ile(r"ponowne uruchomienie \w+ za") == 0)
q.czysty_log()
q.koniec()
PY

przebieg() { # NAZWA ZNAK KODEKI
    ZNAK=$TESTY/karta-dzwieku-$1-znak.img
    dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
    info "test karty dźwiękowej: $1"
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/karta-dzwieku-$1.log" --monitor "$TESTY/karta-dzwieku-$1.sock" \
        --czas "$CZAS" --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on \
        -device virtio-blk-pci,drive=znak,serial=$2,addr=0x1e -audiodev none,id=dz -device ich9-intel-hda,id=hda $3" &
    QPID=$!
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/karta_dzwieku.py" "$TESTY/karta-dzwieku-$1.log" \
        "$TESTY/karta-dzwieku-$1.sock" "$TESTY" "$CZAS" "$1" || r=1
    zamknij_qemu "$TESTY/karta-dzwieku-$1.sock" $QPID
    rm -f "$ZNAK"
}
przebieg powroty k1-test-karta "-device hda-duplex,audiodev=dz,bus=hda.0"
przebieg bez k1-test-karta-bez ""
if [ $r -eq 0 ]; then info "karta dźwiękowa: OK"; else echo "[k1] karta dźwiękowa: BŁĄD (logi: $TESTY/karta-dzwieku-*.log)"; fi
exit $r
