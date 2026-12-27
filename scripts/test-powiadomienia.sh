#!/bin/sh
# Test powiadomień (0.32.0, ADR 0128; powtarzalny, działa też w emulacji bez KVM): strefa próbna mówi jak przeglądarka
# (tryb 29, src/strefa/gosc/powiad_proba.c — na porcie plików VMM), a skrypt klika po nazwach (opis ekranu; dyski
# „k1-test-opis” i „k1-test-powiad”). Powiadomienie o nowej wersji K1 — test-aktualizacja-siec.sh.
#   1. pigułka w prawym górnym rogu; pod kursorem rozwija się w kartę, bez kursora wraca; klik — strefa słyszy „kliknięte”
#   2. cztery naraz: na ekranie najwyżej trzy, same znikają, wszystkie są pod dzwonkiem; klik na liście
#   3. × na liście zamyka jedno; wycofane przez stronę znika z listy
#   4. „Nie przeszkadzać” (okienko dzwonka): następne tylko pod dzwonkiem; „Wyczyść” zamyka wszystkie
#   5. Ustawienia → Powiadomienia: wyłącznik — lista pusta, następne K1 pomija; włączone z powrotem
#   6. NEGATYWNE: znak sterujący, za długi tekst, numer 0, ramka, której strefa nie może wysłać — VMM zamyka port, strefa
#      żyje; zalew 40 — K1 bierze kilka, resztę pomija; po końcu strefy jej powiadomień nie ma
#   7. w logu K1 nie ma treści żadnego powiadomienia (niezmiennik 8)
# Wygląd (pigułki, karta, okienko dzwonka, sekcja Ustawień) pilnują zrzuty wzorcowe testy/wzorce/powiadomienia-*.png (D3).
# Dowody: build/testy/powiadomienia.log, zrzuty build/testy/powiadomienia-*.png. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-1500}
mkdir -p "$TESTY"; rm -f "$TESTY"/powiadomienia*
dd if=/dev/zero of="$TESTY/powiadomienia-znak.img" bs=1M count=1 status=none
cp "$TESTY/powiadomienia-znak.img" "$TESTY/powiadomienia-opis.img"
EMULACJA=--emulacja # without KVM too: one emulated processor (docs/PULAPKI.md: with two, one of them stops now and then)
if [ -w /dev/kvm ] && grep -qsE '^(1|Y)$' /sys/module/kvm_intel/parameters/nested /sys/module/kvm_amd/parameters/nested; then
    EMULACJA=
fi

cat > "$K1_BUDOWA/powiadomienia.py" <<'PY'
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
q = Maszyna(log, mon, out, limit, "powiadomienia")
czekaj, sprawdz, ile = q.czekaj, q.sprawdz, q.ile
OK, US, POW = "Okienko paska", "Ustawienia", "Powiadomienia"
GOSC = r"K1-GOSC: powiadomienia: "
NOWE = r"K1-GUI: powiadomienie: sesja 1 — {}, na liście {}\b"


def na_ekranie(n):
    """Exactly n notifications stand on the screen."""
    return (q.element(POW) is None) if n == 0 else \
        (q.element(POW, f"Powiadomienie {n}") is not None and q.element(POW, f"Powiadomienie {n + 1}") is None)


def dzwonek(otwarte):
    q.klik_w("Pasek górny", "Powiadomienia")
    return q.czekaj_na(lambda: (q.element(OK, "Nie przeszkadzać") is not None) == otwarte, czas=30)


def na_liscie(n):
    return q.czekaj_na(lambda: (n == 0 or q.element(OK, f"Na liście {n}") is not None) and
                       q.element(OK, f"Na liście {n + 1}") is None, czas=30)


def wzorzec_listy(motyw):
    """The popover with one notification: without the top bar's clock over it and what its surface keeps under it."""
    a, b = q.element(OK, "Na liście 1"), q.element(OK, "Nie przeszkadzać")
    y = a["y"] - 62
    q.wzorzec(f"powiadomienia-lista-{motyw}", OK, prostokat=(a["x"] - 16, y, a["w"] + 32, b["y"] + b["h"] + 21 - y))


def wlaczone(okno, nazwa, tak):
    return q.czekaj_na(lambda: bool((q.element(okno, nazwa) or {}).get("stan", 0) & 1) == tak, czas=60)


# 1. the pill, the card, the click
if not sprawdz("strefa próbna z oknem mówi pierwsze powiadomienie", czekaj(GOSC + "1 wysłane", czas=limit * 0.6) and
               czekaj(NOWE.format("pigułka", 1), czas=60)):
    q.koniec()
p = q.czekaj_na_element(POW, "Powiadomienie 1", czas=30)
sprawdz("pigułka w prawym górnym rogu, pod górnym paskiem", p and p["x"] > 640 and 32 <= p["y"] < 60 and p["h"] < 40, str(p))
if p:
    q.idz(*q.srodek(p))
karta = q.czekaj_na(lambda: (q.element(POW, "Powiadomienie 1") or {}).get("stan", 0) & 1, czas=20)
sprawdz("pod kursorem karta: szersza, z ×", karta and q.element(POW, "Powiadomienie 1")["w"] >= 350 and
        q.element(POW, "Zamknij") is not None)
q.zrzut("karta", gdy=lambda w, h, px: True)  # whole: a cut-out would take the pointer away, and the card with it
sprawdz("póki kursor na niej stoi, karta nie znika", q.cisza(r"K1-GOSC: powiadomienia: 1 ", 10) and na_ekranie(1))
q.idz(300, 600)
sprawdz("bez kursora znów pigułka", q.czekaj_na(lambda: (e := q.element(POW, "Powiadomienie 1")) and not e["stan"] & 1, czas=20))
sprawdz("nic nie robione — znika z ekranu, zostaje pod dzwonkiem", q.czekaj_na(lambda: na_ekranie(0), czas=30) and
        czekaj(r"K1-GUI: dzwonek: nowych 1\b", czas=10))
dzwonek(True)
sprawdz("lista pod dzwonkiem: jedno", na_liscie(1))
wzorzec_listy("jasny")
q.klik_w(OK, "Na liście 1")
sprawdz("klik na liście: strona słyszy „kliknięte”, lista się zamyka", czekaj(GOSC + "1 kliknięte", czas=60) and
        q.czekaj_na(lambda: q.element(OK) is None, czas=30))

# 2. four at once
sprawdz("cztery naraz: na ekranie najwyżej trzy", czekaj(GOSC + "2–5 wysłane", czas=60) and
        czekaj(NOWE.format(r"[^,]+", 4), czas=60) and q.czekaj_na(lambda: na_ekranie(3), czas=20))
q.wzorzec("powiadomienia-pigulki-jasny", POW, elementy=True)
e = q.element(POW, "Powiadomienie 3")
if e:
    q.idz(*q.srodek(e))
    q.czekaj_na(lambda: (q.element(POW, "Powiadomienie 3") or {}).get("stan", 0) & 1, czas=20)
q.klik_w(POW, "Powiadomienie 3")
sprawdz("klik w najnowszą pigułkę", czekaj(GOSC + "5 kliknięte", czas=60))

# 3. taken back
sprawdz("szóste: pod dzwonkiem cztery", czekaj(GOSC + "6 wysłane", czas=60) and dzwonek(True) and na_liscie(4))
q.idz(*q.srodek(q.element(OK, "Na liście 2")))
q.klik_w(OK, "Zamknij")
sprawdz("× na liście: strona słyszy „zamknięte”", czekaj(GOSC + "4 zamknięte", czas=60))
sprawdz("wycofane przez stronę: znika z listy i z ekranu", czekaj(GOSC + "6 wycofane", czas=60) and na_liscie(2) and
        q.czekaj_na(lambda: na_ekranie(0), czas=10))

# 4. quiet, then "Wyczyść"
q.klik_w(OK, "Nie przeszkadzać")
sprawdz("„Nie przeszkadzać” włączone w okienku dzwonka", wlaczone(OK, "Nie przeszkadzać", True))
q.klik_w(OK, "Wyczyść")
sprawdz("„Wyczyść”: strona słyszy „zamknięte”", czekaj(GOSC + "2 zamknięte", czas=60) and
        czekaj(r"K1-GUI: powiadomienia: lista wyczyszczona", czas=10))
sprawdz("po cichu: następne tylko pod dzwonkiem", czekaj(NOWE.format("tylko dzwonek", 1), czas=60) and na_liscie(1) and
        dzwonek(False) and na_ekranie(0))

# 5. Ustawienia → Powiadomienia, both themes
q.klik_w("Pasek", "Ustawienia", "ikona")
q.czekaj_na_element(US, "Powiadomienia", czas=120)
q.klik_w(US, "Powiadomienia")
sprawdz("Ustawienia → Powiadomienia: włączone, „Nie przeszkadzać” widać i tu", q.czekaj_na_element(US, "Włącz powiadomienia", czas=60)
        and wlaczone(US, "Włącz powiadomienia", True) and wlaczone(US, "Nie przeszkadzać", True))
sesje = [q.element(US, f"Sesja {n}") for n in (2, 3, 4)]  # the zones' numbers
sprawdz("sesje przeglądarki na liście: Ogólna włączona, Bank i Prywatna wyłączone",
        all(sesje) and [bool(e["stan"] & 1) for e in sesje] == [True, False, False], str(sesje))
q.wzorzec("powiadomienia-ustawienia-jasny", US)
q.klik_w(US, "Wygląd")
q.klik_w(US, "Ciemny", "zakladka")
sprawdz("ciemny motyw", czekaj(r"K1-EKRAN: ustawienie 1=1", czas=60))
q.klik_w(US, "Powiadomienia")
q.czekaj_na_element(US, "Włącz powiadomienia", czas=60)
q.wzorzec("powiadomienia-ustawienia-ciemny", US)
dzwonek(True)
wzorzec_listy("ciemny")
dzwonek(False)
q.klik_w(US, "Nie przeszkadzać")
sprawdz("„Nie przeszkadzać” wyłączone", wlaczone(US, "Nie przeszkadzać", False))
q.klik_w(US, "Włącz powiadomienia")
sprawdz("wyłączone: lista pusta, strona słyszy „zamknięte”, a następne K1 pomija", wlaczone(US, "Włącz powiadomienia", False) and
        czekaj(GOSC + "7 zamknięte", czas=60) and czekaj(r"K1-GUI: powiadomienie: sesja 1 — pominięte", czas=60) and
        czekaj(GOSC + "8 zamknięte", czas=60) and czekaj(GOSC + "rozmowa skończona", czas=10))
q.klik_w(US, "Włącz powiadomienia")
sprawdz("włączone z powrotem", wlaczone(US, "Włącz powiadomienia", True))

# 6. hostile
for co in ("znak sterujący", "za długi tekst", "numer zero", "ramka K1 od strefy"):
    sprawdz(f"NEGATYWNY: {co} — VMM zamyka tylko port, strefa żyje",
            czekaj(rf"K1-GOSC: powiadomienia złe, {co}: port zamknięty", czas=60))
q.zamknij(US)
NOWA = r"K1-GUI: powiadomienie: sesja 1 — "
od, przed = len(q.tekst()), ile(NOWA)
q.klik(570, 390)  # in the zone's window: the flood
sprawdz("NEGATYWNY: zalew 40 — K1 go czyta i żyje dalej", czekaj(r"K1-GOSC: powiadomienia złe, zalew: port zamknięty", czas=60) and
        czekaj(NOWA, od=przed, czas=30) and q.czekaj_na(lambda: na_ekranie(3), czas=20))
wziete = len(re.findall(NOWA + r"(?!pominięte)", q.tekst()[od:]))
sprawdz("na liście najwyżej kilkanaście, reszta pominięta", 3 <= wziete <= 12, str(wziete))
q.wzorzec("powiadomienia-pigulki-ciemny", POW, elementy=True)
q.klik(570, 390)  # … and its end
for i in range(40):  # the pointer wakes the zone, should emulation lose its timer (docs/PULAPKI.md)
    if czekaj(r"K1-STREFA: strefa 1: koniec", czas=3):
        break
    q.idz(560 + i % 2 * 40, 390)
sprawdz("po końcu strefy jej powiadomień nie ma na ekranie ani na liście", ile(r"K1-STREFA: strefa 1: koniec") == 1 and
        q.czekaj_na(lambda: na_ekranie(0), czas=30) and dzwonek(True) and na_liscie(0))
q.zrzut_okna("pusta", OK)
t = q.tekst()
sprawdz("w logu nie ma treści powiadomień", not any(x in t for x in ("Ola:", "zajęciach", "Drugie", "Czwarte", "Siódme", "Zalew")))
sprawdz("brak zablokowanych wywołań, odrzuconych komunikatów i awarii", not re.search(
    r"zabronione wywołanie|w złym formacie|gui zakończył|ustawienia zakończył\S* pracę, kod [1-9]|Kernel panic", t))
q.koniec()
PY

SPRZET="-drive if=none,id=opis,file=$TESTY/powiadomienia-opis.img,format=raw,readonly=on -device virtio-blk-pci,drive=opis,serial=k1-test-opis,addr=0x1e"
SPRZET="$SPRZET -drive if=none,id=znak,file=$TESTY/powiadomienia-znak.img,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-powiad,addr=0x1d"
info "test powiadomień: strefa próbna, pigułki, dzwonek, Ustawienia"
r=0
# shellcheck disable=SC2086 # EMULACJA: one word or none
"$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/powiadomienia.log" --monitor "$TESTY/powiadomienia.sock" --czas "$CZAS" \
    --pamiec 1024 --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$SPRZET" $EMULACJA &
QPID=$!
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/powiadomienia.py" "$TESTY/powiadomienia.log" "$TESTY/powiadomienia.sock" "$TESTY" "$CZAS" || r=1
zamknij_qemu "$TESTY/powiadomienia.sock" $QPID
if [ $r -eq 0 ]; then info "powiadomienia: wszystko zaliczone"; else echo "[k1] powiadomienia: BŁĄD (log: $TESTY/powiadomienia.log)"; fi
exit $r
