#!/bin/sh
# Test 0.21.0 (powtarzalny; ADR 0089): SKALA INTERFEJSU — okna K1 w 150 %, 125 % i 75 % na ekranie QEMU. Obraz testowy
# z opisem ekranu; dysk-znak „k1-test-opis-s<procent>” każe programowi testowemu poprosić ekran o skalę, gdy na ekranie
# jest okno Kalkulatora (tak, jak poprosi Ustawienia → Ekran, krok 8). Sprawdza: otwarte okno przychodzi na nowo
# w nowym rozmiarze, następne otwierają się od razu w skali (rozmiar w pikselach ekranu = rozmiar okna × skala),
# klikanie po nazwach (opis ekranu w pikselach ekranu), każda aplikacja i każda sekcja Ustawień; pulpit w skali (krok 5):
# panele od nowa w pikselach ekranu — górny i dolny pasek, ikony, menu Start, menu pod prawym przyciskiem, okienko paska,
# ekran zabezpieczeń; w 150 % także Alt+Tab, hasło z formularza ekranu zabezpieczeń, Start → Zablokuj (ekran hasła
# w skali) i pulpit po odblokowaniu oraz zdjęcie z pendrive'a: miniatura w Plikach i Podgląd w pikselach ekranu (ostre,
# większe niż okno w pikselach interfejsu), powiększenie, Wybór pliku przyciskiem „Otwórz…”; ekran w skali (krok 6):
# strefa próbna (program testowy uruchamia ją, gdy Kalkulator wraca na ekran) — pierwsze okno VMM w skali, ramka K1 (pasek
# tytułu 60 px, obwódka 5 px), przyciski na pasku, zmiana rozmiaru za róg z zarysem i rozmiarem, maksymalizacja do
# obszaru roboczego pasków w skali, podwójne kliknięcie, „zamknij”; strefy w skali (krok 7): gość dostaje skalę przy
# starcie (k1.skala w linii jądra strefy — Firefox i Discord biorą ją z niej). Mały ekran (0.30.2): 1280×800 w 125 %
# i 800×600 — każde okno K1 się otwiera, mieści się na ekranie, a jego elementy w nim. Dowody: build/testy/skala-*.log, zrzuty okien build/testy/skala-<skala>-*.png (do obejrzenia
# — wzorców w skali nie ma; okna w 100 % pilnuje test-wzorce.sh). Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-1500}
mkdir -p "$TESTY"; rm -f "$TESTY"/skala-*
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1
r=0

# uruchom PRZEBIEG [opcje QEMU] — QEMU w tle; log i gniazdo: $TESTY/skala-PRZEBIEG.{log,sock}
uruchom() {
    n=$1; shift
    rm -f "$TESTY/skala-$n.log" "$TESTY/skala-$n.sock"
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/skala-$n.log" --monitor "$TESTY/skala-$n.sock" --czas "$CZAS" \
        --obraz "$K1_WYNIK/rdzen-test.squashfs" $OPCJE --qemu "$*" &
    QPID=$!
}
sprawdz() { # PRZEBIEG SKALA — scenariusz w Pythonie (niżej) na działającej maszynie
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/skala.py" "$TESTY/skala-$1.log" "$TESTY/skala-$1.sock" "$TESTY" \
        "$CZAS" "$2" "$1" || r=1
    zamknij_qemu "$TESTY/skala-$1.sock" $QPID
}

cat > "$K1_BUDOWA/skala.py" <<'PY'
import os, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, S, PRZEBIEG = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), int(sys.argv[5]), sys.argv[6]
MALY = "x" in PRZEBIEG  # a small screen (0.30.2): the run is named after its size
q = Maszyna(log, mon, out, limit, f"skala-{PRZEBIEG}")
czekaj, sprawdz, pisz = q.czekaj, q.sprawdz, q.pisz
na_ekran = lambda v: (2 * v * S + 100) // 200  # k1_na_ekran: round(v · S / 100), halves up
# QEMU has no battery: S_BATERIA is shown as "Zasilanie" with power plans (test-wzorce)
SEKCJE = {"Wygląd": "wyglad", "Ekran": "ekran", "Zasilanie": "zasilanie", "Mysz": "mysz", "Data i czas": "czas",
          "Hasło": "haslo", "Powiadomienia": "powiadomienia", "Aplikacje": "aplikacje", "Miejsce": "miejsce", "Sieć": "siec",
          "Przeglądarka": "przegladarka", "Aktualizacje": "aktualizacje", "Dźwięk": "dzwiek", "Informacje": "informacje"}
# K1_APLIKACJE: title, program, on the bottom bar (else from the Start menu)
APLIKACJE = [("Zegar", "zegar", True), ("Zasoby", "zasoby", True), ("Instalator", "instalacja", False),
             ("Sklep", "sklep", False), ("Muzyka", "muzyka", False)]

if not sprawdz("pulpit gotowy, opis ekranu: pasek z „Start”",
               czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.4) and q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
W, H = q.tryb_ekranu()


def okno_w_skali(tytul, program, n_okien):
    """Its window ready at the scale, ekran's surface = its size × S, inside the screen; (x, y, w, h) on the screen."""
    g = czekaj(rf"K1-{program.upper()}: okno gotowe \((\d+)x(\d+), skala {S} %\)", czas=60)
    o = czekaj(rf"K1-EKRAN: okno \d+ \({program}\) (\d+)x(\d+) w (-?\d+),(-?\d+)", od=n_okien, czas=30)
    oczek = (na_ekran(int(g.group(1))), na_ekran(int(g.group(2)))) if g else None
    jest = tuple(int(o.group(i)) for i in (3, 4, 1, 2)) if o else None
    sprawdz(f"{tytul}: okno w {S} % — {g and g.group(1)}×{g and g.group(2)} px interfejsu → {oczek} px ekranu, "
            f"na ekranie {W}×{H}", g and o and jest[2:] == oczek and jest[0] >= 0 and jest[1] >= 0 and
            jest[0] + jest[2] <= W and jest[1] + jest[3] <= H and q.czekaj_na_element(tytul, "Zamknij", "przycisk"),
            f"{g and g.group(0)}; {o and o.group(0)}")
    return jest


def otworz(tytul, program, z_paska=True):
    n = q.ile(rf"K1-EKRAN: okno \d+ \({program}\) ")
    if z_paska:
        q.klik_w("Pasek", tytul, "ikona")
    else:
        q.klik_w("Pasek", "Start", "ikona")
        q.klik_w("Menu Start", tytul)
    return okno_w_skali(tytul, program, n)


def zamknij(tytul, z_paska=True):
    q.klik_w(tytul, "Zamknij", "przycisk")
    ok = q.czekaj_na(lambda: q.element(tytul) is None, czas=60)
    if not z_paska:  # not pinned: its icon leaves the bar, which centres again (Start moves) — wait for it
        ok = ok and q.czekaj_na(lambda: q.element("Pasek", tytul) is None, czas=30)
    return ok


def kalkulator():
    """At 100 % first; the test program asks for S once its window is there: it comes again in its new size."""
    q.klik_w("Pasek", "Kalkulator", "ikona")
    k1 = czekaj(r"K1-EKRAN: okno (\d+) \(kalkulator\) 360x(\d+) w", czas=60)
    sprawdz("Kalkulator otwarty w 100 % (360 px)", k1 and czekaj(r"K1-KALKULATOR: okno gotowe \(360x\d+, skala 100 %\)"))
    sprawdz(f"program testowy prosi o {S} %, ekran ją ustawia i wysyła klientom",
            czekaj(rf"K1-TEST: skala {S} %: prośba do ekranu wysłana", czas=60) and
            czekaj(rf"K1-EKRAN: skala interfejsu: {S} %", czas=30))
    h = na_ekran(int(k1.group(2))) if k1 else 0
    sprawdz(f"otwarte okno Kalkulatora wymienione na {S} % ({na_ekran(360)}x{h})",
            czekaj(rf"K1-KALKULATOR: okno w skali {S} % \({na_ekran(360)}x{h} px\)", czas=30) and
            czekaj(rf"K1-EKRAN: okno {k1.group(1) if k1 else 0}: powierzchnia {na_ekran(360)}x{h} w", czas=30))
    sprawdz("opis ekranu w pikselach ekranu: okno Kalkulatora w nowej szerokości",
            q.czekaj_na(lambda: (q.element("Kalkulator") or {}).get("w") == na_ekran(360), czas=30),
            str(q.element("Kalkulator"))[:200])
    for n_ in ("1", "+", "2", "="):
        q.klik_w("Kalkulator", n_, "przycisk")
    sprawdz(f"Kalkulator klikany po nazwach w {S} %: 1 + 2 = 3", czekaj(r"K1-KALKULATOR: klawisz = → 3\n", czas=20))
    q.zrzut_okna("kalkulator", "Kalkulator")
    sprawdz(f"„Zamknij” ramki trafiony w {S} %", zamknij("Kalkulator"))


def notatki():
    o = otworz("Notatki", "notatki")
    pisz("shift-s", "k", "a", "l", "a")
    sprawdz("Notatki: tekst wpisany i zapisany", czekaj(r"K1-NOTATKI: zapisano notatkę \(5 znaków\)", czas=30))
    if o:
        q.zrzut_okna("notatki", "Notatki")
    zamknij("Notatki")


def ustawienia():
    """Every section on the list, clicked by name."""
    if not otworz("Ustawienia", "ustawienia"):
        return
    for sekcja, krotko in SEKCJE.items():
        q.klik_w("Ustawienia", sekcja, "zakladka")
        ok = q.czekaj_na(lambda: (q.element("Ustawienia", sekcja, "zakladka") or {}).get("stan", 0) & 1, czas=30)
        sprawdz(f"Ustawienia → {sekcja}: wybrana po nazwie w {S} %", ok)
        q.zrzut_okna(f"ustawienia-{krotko}", "Ustawienia")
    sprawdz("Ustawienia zamknięte", zamknij("Ustawienia"))


def pozostale():
    for tytul, program, z_paska in APLIKACJE:
        if otworz(tytul, program, z_paska):
            q.zrzut_okna(program, tytul)
        zamknij(tytul, z_paska)


def pliki_i_podglad():
    """150 %: the photo from the stick (2400×1600) imported into Obrazy — Pliki' thumbnail and Podgląd in screen px,
    Wybór pliku."""
    if not otworz("Pliki", "pliki"):
        return
    q.klik_w("Pliki", "Pendrive", "zakladka")
    sprawdz("Pliki → Pendrive: jedno zdjęcie", czekaj(r"K1-PLIKI: widok: Pendrive, 1 elementów", czas=90))
    q.klik_w("Pliki", "wiersz 1", "wiersz")
    q.klik_w("Pliki", "Importuj", "przycisk")
    sprawdz("Pliki: zdjęcie zaimportowane do Obrazów",
            czekaj(r"K1-PLIKI: import: koniec — zapisane 1 \(do Obrazów 1\)", czas=120))
    q.zrzut_okna("pliki-pendrive", "Pliki")
    q.klik_w("Pliki", "Obrazy", "zakladka")
    czekaj(r"K1-PLIKI: widok: Obrazy, 1 elementów", czas=60)
    n = q.ile(r"K1-PLIKI: miniatura: ")
    e = q.klik_w("Pliki", "wiersz 1", "wiersz")
    m = czekaj(r"K1-PLIKI: miniatura: (\d+)x(\d+)", od=n, czas=120)
    sprawdz("Pliki: miniatura zdjęcia w pikselach ekranu (wyższa niż 150 px pola w 100 %)", m and int(m.group(2)) > 150,
            m and m.group(0))
    q.zrzut_okna("pliki-zdjecie", "Pliki")
    n = q.ile(r"K1-EKRAN: okno \d+ \(podglad\) ")
    if e:
        q.dwuklik(*q.srodek(e))
    p = okno_w_skali("Podgląd", "podglad", n)
    z = czekaj(r"K1-PODGLAD: obraz: (\d+)x(\d+) \(zdjęcie 2400x1600\)", czas=120)
    sprawdz("Podgląd: zdjęcie dopasowane w pikselach ekranu — szersze niż całe okno w pikselach interfejsu (960)",
            p and z and 960 < int(z.group(1)) <= p[2] and int(z.group(2)) < p[3], z and z.group(0))
    q.zrzut_okna("podglad", "Podgląd")
    pisz("kp_add")
    m = czekaj(r"K1-PODGLAD: powiększenie 150%: widok (\d+)x(\d+)", czas=60)
    sprawdz("Podgląd: + — przybliżenie 150 % w oknie", m and z and int(m.group(1)) >= int(z.group(1)), m and m.group(0))
    q.zrzut_okna("podglad-plus", "Podgląd")
    pisz("0")
    n = q.ile(r"K1-EKRAN: okno \d+ \(wybor\) ")
    q.klik_w("Podgląd", "Otwórz…", "przycisk")  # step 6: the window in the work area of the bars at the scale
    if okno_w_skali("Wybór pliku", "wybor", n):
        q.zrzut_okna("wybor", "Wybór pliku")
    zamknij("Wybór pliku")
    zamknij("Podgląd", z_paska=False)
    zamknij("Pliki")


TLO_GOSCIA = (0x20, 0x30, 0x4A)  # the test guest's background: K1's frame takes the colour of its top edge (ADR 0086)
PIASEK = (0xA8, 0x83, 0x4A)  # K1_STREFY: the test zone's colour — the outline while resizing
STREFA = r"K1-EKRAN: okno (\d+) \(strefa\) (\d+)x(\d+) w (\d+),(\d+)"


def blisko(c, w, tol=12):
    return c is not None and all(abs(a - b) <= tol for a, b in zip(c[:3], w))


def strefa_ramka(x, y, w_, h_, T, B):
    """K1's frame around the picture (x, y, w_, h_): the outline B px wide on each side, the title bar T px above —
    in the guest's colour inside, something else just outside (the desktop). The frame's hairline (1 px of interface)
    covers its outer L px of screen: 2 px at 125 and 150 %."""
    L = -(-S // 100)

    def ok(w, h, px):
        wew = [(x - B + L, y + h_ // 2), (x + w_ + B - 1 - L, y + h_ // 2), (x + w_ // 2, y + h_ + B - 1 - L),
               (x + w_ // 2, y - T - B + L), (x + w_ // 2, y - T // 2 - 12)]
        zew = [(x - B - 2, y + h_ // 2), (x + w_ + B + 1, y + h_ // 2), (x + w_ // 2, y + h_ + B + 1),
               (x + w_ // 2, y - T - B - 2)]
        return (all(blisko(px(a, b), TLO_GOSCIA) for a, b in wew) and
                all(not blisko(px(a, b), TLO_GOSCIA) for a, b in zew if 0 <= a < w and 0 <= b < h))
    return ok


def strefa_w_skali():
    """Step 6: the test zone at 150 % — the VMM's first window, K1's frame in screen px, the buttons on its bar, the resize
    by the corner (the outline and its size while dragging), the maximization into the work area, back, the close."""
    T, B = na_ekran(40), na_ekran(3)
    n = q.ile(STREFA)
    otworz("Kalkulator", "kalkulator")  # the cue for the test program (t_opis.c)
    sprawdz("program testowy uruchamia strefę próbną", czekaj(r"K1-TEST: skala: strefa próbna — uruchomiona", czas=60))
    zamknij("Kalkulator")
    o = czekaj(STREFA, od=n, czas=600)
    if not sprawdz("okno strefy próbnej i pierwszy obraz gościa",
                   o and czekaj(r"K1-STREFA: pierwszy obraz gościa", czas=300), o and o.group(0)):
        return
    sprawdz(f"gość dostaje skalę K1 przy starcie (krok 7: k1.skala): {S} %",
            czekaj(rf"K1-GOSC: start \(tryb \d+, skala {S} %, ", czas=30))
    nr, w_, h_, x, y = (int(o.group(i)) for i in range(1, 6))
    oczek = (min(W - na_ekran(160), na_ekran(1024)), min(H - na_ekran(32 + 40 + 120), na_ekran(720)))
    sprawdz(f"pierwsze okno strefy w {S} %: marginesy i największy rozmiar VMM w skali {oczek}", (w_, h_) == oczek,
            o.group(0))
    w, h, px = q.zrzut("strefa", gdy=strefa_ramka(x, y, w_, h_, T, B))
    sprawdz(f"ramka K1 w {S} %: pasek tytułu {T} px nad obrazem, obwódka {B} px (zrzut skala-{S}-strefa)",
            strefa_ramka(x, y, w_, h_, T, B)(w, h, px))
    pasek = (rf"K1-EKRAN: strefa: pasek okna {nr} \(minimalizuj (\d+),(\d+), maksymalizuj (\d+),(\d+), "
             r"zamknij (\d+),(\d+)\)")

    def na_pasek(x, y, w_):
        k = q.ile(pasek)
        q.idz(x + w_ // 2, y + 60)
        q.idz(x + w_ // 3, y - T // 2)
        return czekaj(pasek, od=k, czas=30)

    p = na_pasek(x, y, w_)
    b = [int(v) for v in p.groups()] if p else [0] * 6
    sprawdz(f"przyciski na pasku w {S} %: w pasku nad obrazem, co {na_ekran(32)} px, „zamknij” przy prawej krawędzi",
            p and all(abs(b[i] - (y - T // 2)) <= 2 for i in (1, 3, 5)) and
            all(abs(b[i + 2] - b[i] - na_ekran(32)) <= 1 for i in (0, 2)) and x + w_ - na_ekran(40) < b[4] < x + w_,
            p and p.group(0))
    roz = rf"K1-EKRAN: okno {nr}: nowy rozmiar (\d+)x(\d+)( \(zmaksymalizowane\))?"
    gosc = r"K1-GOSC: ekran gościa: nowy rozmiar (\d+)x(\d+)"
    k = (q.ile(roz), q.ile(gosc))
    q.idz(x + w_ + 1, y + h_ + 1)  # the corner: K1's grips are na_ekran(3) px on each side of the frame's edge
    q.przycisk(True)
    q.idz(x + w_ + 34, y + h_ + 14)
    fr, fb = x + w_ + 33 + B, y + h_ + 13 + B  # the outline's frame: right and bottom edges

    def zarys(w, h, px):  # the outline in the zone's colour, the size in its dark pill at the bottom right
        return blisko(px(fr - 3, y + h_ // 2), PIASEK, 30) and blisko(px(fr - na_ekran(28), fb - na_ekran(32)),
                                                                      (0x2B, 0x25, 0x20), 24)
    w, h, px = q.zrzut("strefa-zarys", gdy=zarys)
    sprawdz(f"ciągnięcie rogu: zarys w kolorze sesji i rozmiar w pigułce, w {S} % (zrzut skala-{S}-strefa-zarys)",
            zarys(w, h, px), str((px(fr - 3, y + h_ // 2), px(fr - na_ekran(28), fb - na_ekran(32)))))
    q.przycisk(False)
    r_, g_ = czekaj(roz, od=k[0], czas=30), czekaj(gosc, od=k[1], czas=180)
    sprawdz("puszczenie: strefa dostaje dokładnie ten rozmiar (+33×13 px ekranu), gość taki wyświetlacz",
            r_ and g_ and (int(r_.group(1)), int(r_.group(2))) == (w_ + 33, h_ + 13) ==
            (int(g_.group(1)), int(g_.group(2))), f"{r_ and r_.group(0)} / {g_ and g_.group(0)}")
    w_, h_ = w_ + 33, h_ + 13
    p = na_pasek(x, y, w_)
    ob = r"K1-EKRAN: obszar roboczy (\d+),(\d+) (\d+)x(\d+)"
    k = (q.ile(roz), q.ile(ob), q.ile(gosc))
    if p:
        q.klik(int(p.group(3)), int(p.group(4)))
    r_, a_, g_ = czekaj(roz, od=k[0], czas=30), czekaj(ob, od=k[1], czas=30), czekaj(gosc, od=k[2], czas=180)
    a = tuple(int(v) for v in a_.groups()) if a_ else (0, 0, 0, 0)
    d = q.element("Pasek")
    sprawdz(f"„maksymalizuj”: obszar roboczy pasków w {S} % — pod górnym paskiem ({na_ekran(32)} px), do dolnego paska",
            a[:3] == (0, na_ekran(32), W) and d and abs(a[1] + a[3] - d["y"] - na_ekran(16)) <= 1, f"{a}; {krotko(d)}")
    sprawdz(f"okno zmaksymalizowane: cała szerokość, wysokość obszaru bez paska tytułu ({T} px), gość taki wyświetlacz",
            r_ and r_.group(3) and (int(r_.group(1)), int(r_.group(2))) == (a[2], a[3] - T) and g_ and
            (int(g_.group(1)), int(g_.group(2))) == (a[2], a[3] - T), f"{r_ and r_.group(0)} / {g_ and g_.group(0)}")

    def maks(w, h, px):  # its bar right under the top bar, no outline at the sides
        return blisko(px(W // 2, a[1] + T - 1), TLO_GOSCIA) and not blisko(px(W // 2, a[1] - 2), TLO_GOSCIA)
    w, h, px = q.zrzut("strefa-maks", gdy=maks)
    sprawdz(f"zmaksymalizowane: pasek tytułu strefy tuż pod górnym paskiem (zrzut skala-{S}-strefa-maks)", maks(w, h, px))
    k = (q.ile(roz), q.ile(gosc))
    q.dwuklik(W // 3, a[1] + T // 2)
    r_, g_ = czekaj(roz, od=k[0], czas=30), czekaj(gosc, od=k[1], czas=180)
    sprawdz("podwójne kliknięcie paska: poprzedni rozmiar, gość taki wyświetlacz", r_ and not r_.group(3) and g_ and
            (int(r_.group(1)), int(r_.group(2))) == (w_, h_) == (int(g_.group(1)), int(g_.group(2))),
            f"{r_ and r_.group(0)} / {g_ and g_.group(0)}")
    p = na_pasek(x, y, w_)
    if p:
        q.klik(int(p.group(5)), int(p.group(6)))
    sprawdz("„zamknij” na pasku: okno strefy znika, maszyna kończy się",
            p and czekaj(rf"K1-EKRAN: okno {nr} zamknięte", czas=60) and
            czekaj(r"K1-STREFA: strefa 1: koniec — gość zakończył pracę", czas=240))


def na_ekranie(e):
    return e and e["x"] >= 0 and e["y"] >= 0 and e["x"] + e["w"] <= W and e["y"] + e["h"] <= H


def krotko(e):
    return e and f"{e['nazwa']} {e['x']},{e['y']} {e['w']}x{e['h']}"


def powloka():
    """Step 5: the shell at the scale — its panels made again in screen px: the top bar, the bottom bar, the desktop and
    its icons, the Start menu, the right-click menu, the top bar's popover and the security screen (Ctrl+Alt+Del)."""
    sprawdz(f"pulpit: panele utworzone od nowa w {S} %", czekaj(rf"K1-GUI: panele w skali {S} %", czas=60))
    q.czekaj_na(lambda: (q.element("Pasek górny") or {}).get("h") == na_ekran(32), czas=30)
    g = q.element("Pasek górny")
    sprawdz(f"górny pasek: cała szerokość, {na_ekran(32)} px wysokości", g and (g["x"], g["y"], g["w"], g["h"]) ==
            (0, 0, W, na_ekran(32)), krotko(g))
    p = q.element("Pulpit")
    sprawdz(f"warstwa pulpitu: cały ekran {W}×{H}", p and (p["x"], p["y"], p["w"], p["h"]) == (0, 0, W, H), krotko(p))
    ik = [e for e in (p or {"elementy": []})["elementy"] if e["rodzaj"] == "ikona"]
    sprawdz(f"ikony pulpitu: komórki {na_ekran(84)}×{na_ekran(92)} px, pod górnym paskiem, całe na ekranie",
            ik and all((e["w"], e["h"]) == (na_ekran(84), na_ekran(92)) and na_ekranie(e) and e["y"] >= na_ekran(32)
                       for e in ik), "; ".join(krotko(e) for e in ik[:4]))
    d, st = q.element("Pasek"), q.element("Pasek", "Start", "ikona")
    sprawdz("dolny pasek: wyśrodkowany, „Start” cały na ekranie", d and st and abs(2 * d["x"] + d["w"] - W) <= 2 and
            na_ekranie(st), f"{krotko(d)}; {krotko(st)}")
    q.zrzut("pulpit")
    q.klik_w("Pasek", "Start", "ikona")
    m = q.czekaj_na_element("Menu Start", "Wyłącz", "przycisk", czas=30)
    ms = q.element("Menu Start")
    sprawdz(f"menu Start w {S} %: całe na ekranie, nad „Start”", na_ekranie(ms) and m and st and
            ms["y"] + ms["h"] <= st["y"] + na_ekran(16), f"{krotko(ms)}; {krotko(m)}")
    q.zrzut_okna("menu-start", "Menu Start")
    q.klik_w("Pasek", "Start", "ikona")
    sprawdz("„Start” drugi raz zamyka menu", q.czekaj_na(lambda: q.element("Menu Start") is None, czas=30))
    n = q.ile(r"K1-GUI: menu kontekstowe \(")
    q.prawy_klik(W * 3 // 4, H // 2)
    k_ = czekaj(r"K1-GUI: menu kontekstowe \(pulpit", od=n, czas=30)
    mk = q.czekaj_na_element("Menu", czas=30)
    sprawdz(f"prawy przycisk na pulpicie: menu w {S} %, całe na ekranie, przy kursorze",
            k_ and na_ekranie(mk) and mk["x"] - na_ekran(24) <= W * 3 // 4 <= mk["x"] + mk["w"] + na_ekran(24), krotko(mk))
    q.zrzut_okna("menu-pulpit", "Menu")
    q.klik(W // 3, H // 2)
    sprawdz("kliknięcie obok zamyka menu", q.czekaj_na(lambda: q.element("Menu") is None, czas=30))
    przyciski = [e for e in (g or {"elementy": []})["elementy"] if e["rodzaj"] == "przycisk"]
    if przyciski:
        q.klik(*q.srodek(przyciski[-1]))
        o = q.czekaj_na_element("Okienko paska", czas=30)
        sprawdz(f"górny pasek → {przyciski[-1]['nazwa']}: okienko paska w {S} %, całe na ekranie, pod paskiem",
                na_ekranie(o) and o["y"] >= na_ekran(32) - na_ekran(16), krotko(o))
        q.zrzut_okna("okienko-paska", "Okienko paska")
        q.klik(W // 3, H // 2)
        q.czekaj_na(lambda: q.element("Okienko paska") is None, czas=30)
    q.monitor("sendkey ctrl-alt-delete")
    z = q.czekaj_na_element("Ekran zabezpieczeń", "Hasło", "przycisk", czas=30)
    e = q.element("Ekran zabezpieczeń")
    sprawdz(f"Ctrl+Alt+Del: ekran zabezpieczeń w {S} %, na środku ekranu", z and na_ekranie(e) and
            abs(2 * e["x"] + e["w"] - W) <= 2, krotko(e))
    q.zrzut("zabezpieczenia", gdy=lambda w_, h_, px: q.element("Ekran zabezpieczeń") is not None)


def zamknij_zabezpieczenia():
    n = q.ile(r"K1-GUI: ekran zabezpieczeń zamknięty")
    pisz("esc")
    sprawdz("Esc zamyka ekran zabezpieczeń", czekaj(r"K1-GUI: ekran zabezpieczeń zamknięty", od=n, czas=30))


def przelacznik_okien():
    """150 %: Alt+Tab with two windows — the switcher's tiles in screen px."""
    otworz("Zegar", "zegar")
    otworz("Notatki", "notatki")
    n = q.ile(r"K1-GUI: przełącznik okien: ")
    q.klawisze(("alt", 1), ("tab", 1), ("tab", 0))
    czekaj(r"K1-GUI: przełącznik okien: ", od=n, czas=30)
    q.czekaj_na(lambda: len([e for e in (q.element("Przełącznik okien") or {"elementy": []})["elementy"]
                             if e["rodzaj"] == "kafelek"]) == 2, czas=30)
    p = q.element("Przełącznik okien")
    kaf = [e for e in (p or {"elementy": []})["elementy"] if e["rodzaj"] == "kafelek"]
    sprawdz(f"Alt+Tab: przełącznik okien w {S} % — dwa kafelki po ok. {na_ekran(120)}×{na_ekran(104)} px, całe na ekranie",
            len(kaf) == 2 and na_ekranie(p) and all(abs(e["w"] - na_ekran(120)) <= 1 and
                                                   abs(e["h"] - na_ekran(104)) <= 1 for e in kaf),
            "; ".join(krotko(e) for e in kaf))
    q.zrzut_okna("przelacznik", "Przełącznik okien")
    q.klawisze(("esc", 1), ("esc", 0), ("alt", 0))
    sprawdz("Esc: przełącznik znika", q.czekaj_na(lambda: q.element("Przełącznik okien") is None, czas=30))
    zamknij("Notatki")
    zamknij("Zegar")


def haslo_i_zablokuj():
    """150 %: a password through the security screen's form, Start → Zablokuj — the password screen at the scale over the
    session — and back to it; then "Wyloguj" and the desktop made at the scale from its start."""
    q.monitor("sendkey ctrl-alt-delete")
    q.klik_w("Ekran zabezpieczeń", "Hasło", "przycisk")
    f = q.czekaj_na_element("Ekran zabezpieczeń", "Powtórz nowe hasło", "pole", czas=30)
    sprawdz(f"ekran zabezpieczeń → Hasło: formularz w {S} %", f and na_ekranie(f), krotko(f))
    q.zrzut("zabezpieczenia-haslo", gdy=lambda w_, h_, px: q.element("Ekran zabezpieczeń", "Zapisz") is not None)
    pisz("t", "a", "j", "n", "e", "1", "tab", "t", "a", "j", "n", "e", "1", "ret")
    sprawdz("hasło ustawione (skarbiec), w menu Start „Zablokuj”", czekaj(r"K1-SKARBIEC: hasło ustawione", czas=90) and
            czekaj(r"K1-GUI: hasło ustawione: Zablokuj dostępne", czas=30))
    zamknij_zabezpieczenia()
    n_l, n_o, n_p = (q.ile(w) for w in (r"K1-LOGOWANIE: ekran hasła gotowy", r"K1-SKARBIEC: magazyn odblokowany",
                                        r"K1-GUI: pulpit gotowy"))
    q.klik_w("Pasek", "Start", "ikona")
    q.klik_w("Menu Start", "Zablokuj", "przycisk")
    sprawdz(f"Start → Zablokuj: ekran hasła w {S} %", czekaj(r"K1-NADZORCA: zablokowanie na prośbę", czas=30) and
            czekaj(rf"K1-LOGOWANIE: ekran hasła gotowy \(skala {S} %", od=n_l, czas=90))
    q.zrzut("haslo")
    pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("hasło odsłania tę samą sesję", czekaj(r"K1-NADZORCA: blokada zdjęta", czas=120) and
            q.ile(r"K1-GUI: pulpit gotowy") == n_p and q.czekaj_na(lambda: q.element("Pasek górny") is not None, czas=30))
    q.monitor("sendkey ctrl-alt-delete")
    q.klik_w("Ekran zabezpieczeń", "Wyloguj", "przycisk")
    # ekran starts again: the test program asks for its scale again at once — the password screen comes at the scale or
    # draws itself again at it
    sprawdz(f"ekran zabezpieczeń → Wyloguj: ekran hasła w {S} %", czekaj(r"K1-NADZORCA: wylogowanie na prośbę", czas=30) and
            czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", od=n_l + 1, czas=90) and
            czekaj(rf"K1-LOGOWANIE: ekran hasła (gotowy|w nowym rozmiarze) \(skala {S} %", od=n_l + 1, czas=60))
    pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("hasło otwiera pulpit", czekaj(r"K1-SKARBIEC: magazyn odblokowany", od=n_o, czas=120) and
            czekaj(r"K1-GUI: pulpit gotowy", od=n_p, czas=90))
    sprawdz(f"pulpit po odblokowaniu w {S} %: górny pasek {na_ekran(32)} px",
            q.czekaj_na(lambda: (q.element("Pasek górny") or {}).get("h") == na_ekran(32) and
                        (q.element("Pulpit") or {}).get("w") == W, czas=60), krotko(q.element("Pasek górny")))
    q.zrzut("pulpit-odblokowany")
    sprawdz("hasło nie trafia do logu", "tajne1" not in q.tekst())


def maly_ekran():
    """0.30.2: a screen smaller than the windows want — each opens, whole on the screen, with every element of it inside;
    those laid out from their size (Pliki, Podgląd, Muzyka) stand between the bars."""
    for tytul, program, z_paska in [("Pliki", "pliki", True), ("Podgląd", "podglad", False), ("Notatki", "notatki", True),
                                    ("Ustawienia", "ustawienia", True)] + APLIKACJE:
        g = otworz(tytul, program, z_paska)
        if g:
            x, y, w, h = g
            e = q.element(tytul) or {"elementy": []}
            poza = [i["nazwa"] for i in e["elementy"] if i["x"] < x or i["y"] < y or i["x"] + i["w"] > x + w or i["y"] + i["h"] > y + h]
            sprawdz(f"{tytul}: wszystkie elementy ({len(e['elementy'])}) w oknie", e["elementy"] and not poza, str(poza))
            if tytul in ("Pliki", "Podgląd", "Muzyka"):
                sprawdz(f"{tytul}: okno między paskami", y >= na_ekran(32) and y + h <= H - na_ekran(64), str(g))
            q.zrzut_okna(program, tytul)
        zamknij(tytul, z_paska)


if S != 100:
    kalkulator()
if MALY:
    maly_ekran()
else:
    powloka()
    zamknij_zabezpieczenia()
    notatki()
    ustawienia()
if MALY:
    pass
elif S == 150:
    przelacznik_okien()
    pozostale()
    pliki_i_podglad()
    strefa_w_skali()
    haslo_i_zablokuj()
else:
    if otworz("Pliki", "pliki"):
        q.zrzut_okna("pliki", "Pliki")
    zamknij("Pliki")
t_ = q.tekst()
sprawdz("brak 'Kernel panic', błędów, zablokowanych wywołań i odrzuconych komunikatów",
        "Kernel panic" not in t_ and "BŁĄD" not in t_ and "zabronione wywołanie" not in t_ and "odrzucono" not in t_)
q.koniec()
PY

# the photo for 150 %: 2400×1600 — more than the Podgląd window in interface px, less than in screen px
Z=$TESTY/skala-zrodla PEN=$TESTY/skala-pendrive.img
rm -rf "$Z" "$PEN" "$TESTY/skala-czesc.img"; mkdir -p "$Z"
python3 -I - "$Z/ZDJECIE.JPG" <<'PY' || blad "zdjęcie do testu (python3-pil)"
import sys
from PIL import Image, ImageDraw
im = Image.new("RGB", (2400, 1600))
d = ImageDraw.Draw(im)
for y in range(1600):  # the evening sky: terracotta to blue
    t = y / 1599
    d.line([(0, y), (2399, y)], fill=(int(204 - 140 * t), int(120 - 40 * t), int(92 + 90 * t)))
for x in range(0, 2400, 100):  # a grid: one pixel lines show whether the picture is sharp
    d.line([(x, 0), (x, 1599)], fill=(250, 245, 235))
for y in range(0, 1600, 100):
    d.line([(0, y), (2399, y)], fill=(250, 245, 235))
d.ellipse([900, 500, 1500, 1100], fill=(245, 200, 120), outline=(40, 30, 30), width=6)
im.save(sys.argv[1], "JPEG", quality=92)
PY
mformat -C -i "$TESTY/skala-czesc.img" -F -c 8 -T 253952 :: || blad "mformat"
mcopy -i "$TESTY/skala-czesc.img" "$Z/ZDJECIE.JPG" ::
truncate -s 128M "$PEN"
printf 'label: dos\nstart=2048, size=253952, type=c\n' | sfdisk -q "$PEN" >/dev/null || blad "sfdisk (pendrive)"
dd if="$TESTY/skala-czesc.img" of="$PEN" bs=512 seek=2048 conv=notrunc status=none
rm -rf "$Z" "$TESTY/skala-czesc.img"

# skala PRZEBIEG SKALA SZERxWYS [dysk dodatkowy] — a run: its own empty data disk (GPT, „K1-DANE”) and the disk-mark of
# the scale (100: only of the screen's description)
skala() {
    p=$1 s=$2 tryb=$3; shift 3
    DANE=$TESTY/skala-$p-dane.img ZNAK=$TESTY/skala-$p-znak.img znak=k1-test-opis
    [ "$s" = 100 ] || znak=k1-test-opis-s$s
    dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
    printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
    dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
    echo "[k1] test skali: $s % na ekranie $tryb"
    uruchom "$p" -drive if=none,id=dane,file="$DANE",format=raw -device ide-hd,drive=dane,bus=ide.0 \
        -drive if=none,id=znak,file="$ZNAK",format=raw,readonly=on \
        -device virtio-blk-pci,drive=znak,serial="$znak",addr=0x1e \
        -global VGA.xres="${tryb%x*}" -global VGA.yres="${tryb#*x}" -global VGA.vgamem_mb=64 "$@"
    sprawdz "$p" "$s"
    rm -f "$DANE" "$ZNAK"
}
# 150 %: 1920×1200 (QEMU's VGA: its preferred mode, memory for two buffers), every application and the stick; the test
# zone (0.21.0 step 6) wants K1's memory of test-strefa and, on a runner with KVM but without nested virtualization,
# the emulated one
OPCJE="--pamiec 1128"
if [ -w /dev/kvm ]; then
    grep -qsE '^(1|Y)$' /sys/module/kvm_intel/parameters/nested /sys/module/kvm_amd/parameters/nested ||
        OPCJE="$OPCJE --emulacja"
fi
skala 150 150 1920x1200 -device qemu-xhci,id=xhci -drive if=none,id=pendrive,file="$PEN",format=raw \
    -device usb-storage,id=pen,bus=xhci.0,drive=pendrive
# 125 % (the 4 px grid on 5 screen px) and 75 % (on 3): Ustawienia, Notatki, Pliki
OPCJE=
skala 125 125 1920x1080
skala 75 75 1280x800
# small screens: 1024 × 640 px of interface (the smallest at 125 %) and 800 × 600
skala 1280x800 125 1280x800
skala 800x600 100 800x600
rm -f "$PEN"
if [ $r -eq 0 ]; then info "skala: wszystko zaliczone (zrzuty: $TESTY/skala-*.png)"; else echo "[k1] skala: BŁĄD (logi: $TESTY/skala-*.log)"; fi
exit $r
