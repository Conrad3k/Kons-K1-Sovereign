#!/bin/sh
# Test 0.23.0 (powtarzalny; ADR 0092): JASNOŚĆ EKRANU. QEMU nie ma podświetlenia, więc obraz testowy z dyskiem-znakiem
# „k1-test-opis-jasnosc” dostaje od nadzorcy udawane (memfd, 1000 poziomów, teraz 400) — droga dalej jest ta sama co na
# laptopie: komunikat PODSWIETLENIE do ekranu, ustawienie K1_UST_JASNOSC dla wszystkich. Sprawdza: słońce na górnym pasku,
# okienko „Jasność” z suwakiem (procent od ekranu), suwak zmienia jasność (log ekranu), najniżej 5 % (nigdy ciemny ekran),
# Ustawienia → Ekran — blok „Jasność” z suwakiem; zapis do pliku podświetlenia bez błędu. NEGATYWNY (drugi przebieg, sam dysk
# „k1-test-opis”): ekran bez podświetlenia — nadzorca „brak podświetlenia”, słońca na pasku nie ma, Ustawienia → Ekran
# mówią, że jasności nie zmieni K1. Ten sam przebieg — ODŚWIEŻANIE EKRANU: ekran QEMU 1024×768 podaje dwa (75 i 60 Hz) —
# domyślnie największe, wybór mniejszego z listy i z powrotem przełącza tryb karty bez zmiany rozmiaru. Klawiszy jasności QEMU nie udaje (sprawdza je właściciel na laptopie; krok — test_jasnosc).
# Dowody: build/testy/jasnosc-*.log, zrzuty build/testy/jasnosc-*.png. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-600}
mkdir -p "$TESTY"; rm -f "$TESTY"/jasnosc-*
export LC_ALL=C.UTF-8
r=0

cat > "$K1_BUDOWA/jasnosc.py" <<'PY'
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, przebieg = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), sys.argv[5]
q = Maszyna(log, mon, out, limit, f"jasnosc-{przebieg}")
czekaj, sprawdz = q.czekaj, q.sprawdz
OK = "Okienko paska"

if not sprawdz("pulpit gotowy, opis ekranu", czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.5) and
               q.czekaj_na_element("Pasek górny", "Dźwięk", czas=120)):
    q.koniec()


def ekran_ustawien():
    q.klik_w("Pasek", "Ustawienia", "ikona")
    q.czekaj_na_element("Ustawienia", "Ekran", "zakladka", czas=120)
    q.klik_w("Ustawienia", "Ekran", "zakladka")
    return q.czekaj_na(lambda: (q.element("Ustawienia", "Ekran", "zakladka") or {}).get("stan", 0) & 1, czas=30)


def suwak(okno, ulamek):
    """A click on the slider "Jasność" of the window at `ulamek` of its width; the percent ekran logs then."""
    e = q.element(okno, "Jasność")
    n = q.ile(r"K1-EKRAN: jasność: \d+ %")
    q.klik(e["x"] + round(e["w"] * ulamek), e["y"] + e["h"] // 2)
    m = czekaj(r"K1-EKRAN: jasność: (\d+) %", od=n, czas=30)
    return int(m.group(1)) if m else None


if przebieg == "brak":
    sprawdz("nadzorca: ekran bez podświetlenia", czekaj(r"K1-NADZORCA: jasność: brak podświetlenia ekranu", czas=30))
    sprawdz("ekran nie dostał podświetlenia (brak komunikatu PODSWIETLENIE)",
            q.ile(r"K1-EKRAN: jasność: podświetlenie") == 0)
    sprawdz("górny pasek bez słońca", q.element("Pasek górny", "Jasność") is None)
    sprawdz("Ustawienia → Ekran: bez suwaka jasności", ekran_ustawien() and q.element("Ustawienia", "Jasność") is None)
    q.zrzut_okna("ustawienia-brak", "Ustawienia")

    # 0.25.12: the refresh rate — the largest one from the first picture, a slower one from the list, and back
    m = czekaj(r"K1-USTAWIENIA: odświeżanie: wybrane 0 \(0 = największe\), do wyboru:((?: \d+)+)\n", czas=30)
    hz = [int(v) for v in m.group(1).split()] if m else []
    start = czekaj(r"K1-EKRAN: tryb (\d+x\d+) @ (\d+) Hz\n", czas=10)
    sprawdz(f"ekran podaje kilka odświeżań {hz}, po starcie działa największe", len(hz) > 1 and start and
            hz == sorted(set(hz), reverse=True) and int(start.group(2)) == hz[0], start and start.group(0))
    roz = start.group(1) if start else ""

    def wybierz(wiersz, ile):
        zmiana = rf"K1-EKRAN: tryb {roz} @ {ile} Hz \(zmiana"
        n = q.ile(zmiana)
        e = q.wybierz_z_listy("Ustawienia", "Odświeżanie", wiersz)
        return sprawdz(f"Ustawienia → Ekran → Odświeżanie „{wiersz}”: karta w {ile} Hz, ta sama rozdzielczość",
                       e and czekaj(zmiana, od=n, czas=60))

    if len(hz) > 1:
        wybierz(f"{hz[-1]} Hz", hz[-1])
        q.czekaj_na_element("Ustawienia", "Odświeżanie", "pole", czas=30)
        q.zrzut_okna("odswiezanie", "Ustawienia")
        q.klik_w("Ustawienia", "Odświeżanie", "pole")
        sprawdz(f"lista „Odświeżanie”: „Największe” i każda wartość, zaznaczone {hz[-1]} Hz",
                all(q.czekaj_na_element("Ustawienia", w, "wiersz", czas=20)
                    for w in [f"Największe ({hz[0]} Hz)"] + [f"{v} Hz" for v in hz]) and
                (q.element("Ustawienia", f"{hz[-1]} Hz", "wiersz") or {}).get("stan", 0) & 1)
        q.zrzut_okna("odswiezanie-lista", "Ustawienia")
        wybierz(f"Największe ({hz[0]} Hz)", hz[0])
        sprawdz("karta nie odrzuciła żadnego trybu", q.ile(r"K1-EKRAN: SETCRTC ") == 0)
    q.koniec()

sprawdz("nadzorca daje ekranowi podświetlenie (udawane: 1000 poziomów, teraz 400)",
        czekaj(r"K1-NADZORCA: jasność: podświetlenie test \(1000 poziomów, teraz 400\)", czas=60))
sprawdz("ekran: jasność 40 % (poziom 400 z 1000)",
        czekaj(r"K1-EKRAN: jasność: podświetlenie \(1000 poziomów\), teraz 40 %", czas=30))
sprawdz("górny pasek: słońce „Jasność”", q.czekaj_na_element("Pasek górny", "Jasność", czas=60))
q.klik_w("Pasek górny", "Jasność")
sprawdz("okienko „Jasność”: suwak, 40 %",
        q.czekaj_na_element(OK, "Jasność", czas=30) and czekaj(r"K1-GUI: okienko jasności: 40%", czas=30))
q.zrzut("okienko", gdy=lambda w, h, px: True)
p = suwak(OK, 0.8)
sprawdz(f"suwak okienka przy 80 % szerokości → jasność {p} %", p is not None and 76 <= p <= 84 and
        czekaj(rf"K1-GUI: jasność: {p}% \(suwak\)", czas=30))
p = suwak(OK, 0.0)
sprawdz(f"suwak okienka na lewym końcu → najniżej 5 %, nie 0 (jest {p} %)", p == 5)
q.klik_w("Pasek górny", "Jasność")  # a second click closes the popover

sprawdz("Ustawienia → Ekran: blok „Jasność” z suwakiem", ekran_ustawien() and
        q.czekaj_na_element("Ustawienia", "Jasność", czas=30))
p = suwak("Ustawienia", 0.5)
sprawdz(f"suwak Ustawień przy połowie → jasność {p} %", p is not None and 46 <= p <= 54 and
        czekaj(rf"K1-USTAWIENIA: jasność: {p}% \(suwak\)", czas=30))
q.zrzut_okna("ustawienia", "Ustawienia")
sprawdz("każdy zapis do pliku podświetlenia udany", q.ile(r"K1-EKRAN: jasność: zapis się nie udał") == 0)
q.koniec()
PY

przebieg() { # NAZWA ZNAK [opcje QEMU] — QEMU z dyskiem-znakiem ZNAK i scenariuszem NAZWA
    ZNAK=$TESTY/jasnosc-$1-znak.img
    dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
    rm -f "$TESTY/jasnosc-$1.log" "$TESTY/jasnosc-$1.sock"
    echo "[k1] test jasności: $1"
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/jasnosc-$1.log" --monitor "$TESTY/jasnosc-$1.sock" --czas "$CZAS" \
        --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on \
        -device virtio-blk-pci,drive=znak,serial=$2,addr=0x1e ${3:-}" &
    QPID=$!
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/jasnosc.py" "$TESTY/jasnosc-$1.log" "$TESTY/jasnosc-$1.sock" \
        "$TESTY" "$CZAS" "$1" || r=1
    zamknij_qemu "$TESTY/jasnosc-$1.sock" $QPID
    rm -f "$ZNAK"
}
przebieg laptop k1-test-opis-jasnosc
# the preferred mode of a 1024x768 screen has 75 Hz in QEMU's EDID, and the standard one 60: two refresh rates
przebieg brak k1-test-opis "-global VGA.xres=1024 -global VGA.yres=768"
if [ $r -eq 0 ]; then info "jasność: wszystko zaliczone"; else echo "[k1] jasność: BŁĄD (logi: $TESTY/jasnosc-*.log)"; fi
exit $r
