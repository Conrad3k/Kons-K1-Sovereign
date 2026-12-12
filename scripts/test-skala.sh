#!/bin/sh
# Test 0.21.0 (powtarzalny; ADR 0089): SKALA INTERFEJSU — okna K1 w 150 %, 125 % i 75 % na ekranie QEMU. Obraz testowy
# z opisem ekranu; dysk-znak „k1-test-opis-s<procent>” każe programowi testowemu poprosić ekran o skalę, gdy na ekranie
# jest okno Kalkulatora (tak, jak poprosi Ustawienia → Ekran, krok 8). Sprawdza: otwarte okno przychodzi na nowo
# w nowym rozmiarze, następne otwierają się od razu w skali (rozmiar w pikselach ekranu = rozmiar okna × skala),
# klikanie po nazwach (opis ekranu w pikselach ekranu), każda aplikacja i każda sekcja Ustawień; pulpit w skali (krok 5):
# panele od nowa w pikselach ekranu — górny i dolny pasek, ikony, menu Start, menu pod prawym przyciskiem, okienko paska,
# ekran zabezpieczeń; w 150 % także Alt+Tab, hasło z formularza ekranu zabezpieczeń, Start → Zablokuj (ekran hasła
# w skali) i pulpit po odblokowaniu oraz zdjęcie z pendrive'a: miniatura w Plikach i Podgląd w pikselach ekranu (ostre,
# większe niż okno w pikselach interfejsu), powiększenie, Wybór pliku. Dowody: build/testy/skala-*.log, zrzuty okien build/testy/skala-<skala>-*.png (do obejrzenia
# — wzorców w skali nie ma; okna w 100 % pilnuje test-wzorce.sh). Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-900}
mkdir -p "$TESTY"; rm -f "$TESTY"/skala-*
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1
r=0

# uruchom SKALA [opcje QEMU] — QEMU w tle; log i gniazdo: $TESTY/skala-SKALA.{log,sock}
uruchom() {
    n=$1; shift
    rm -f "$TESTY/skala-$n.log" "$TESTY/skala-$n.sock"
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/skala-$n.log" --monitor "$TESTY/skala-$n.sock" --czas "$CZAS" \
        --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$*" &
    QPID=$!
}
sprawdz() { # SKALA — scenariusz w Pythonie (niżej) na działającej maszynie
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/skala.py" "$TESTY/skala-$1.log" "$TESTY/skala-$1.sock" "$TESTY" \
        "$CZAS" "$1" || r=1
    zamknij_qemu "$TESTY/skala-$1.sock" $QPID
}

cat > "$K1_BUDOWA/skala.py" <<'PY'
import os, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, S = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), int(sys.argv[5])
q = Maszyna(log, mon, out, limit, f"skala-{S}")
czekaj, sprawdz, pisz = q.czekaj, q.sprawdz, q.pisz
na_ekran = lambda v: (2 * v * S + 100) // 200  # k1_na_ekran: round(v · S / 100), halves up
# QEMU has no battery: Bateria is not on the list (test-wzorce)
SEKCJE = {"Wygląd": "wyglad", "Ekran": "ekran", "Mysz": "mysz", "Data i czas": "czas", "Hasło": "haslo",
          "Aplikacje": "aplikacje", "Miejsce": "miejsce", "Sieć": "siec", "Przeglądarka": "przegladarka",
          "Aktualizacje": "aktualizacje", "Dźwięk": "dzwiek", "Informacje": "informacje"}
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
    # Ctrl+O, not a click on „Otwórz…” — until step 6 ekran places windows by the bars at 100 %, so the bottom bar at
    # 150 % covers the bottom of Podgląd's window (its floating bar)
    pisz("ctrl-o")
    if okno_w_skali("Wybór pliku", "wybor", n):
        q.zrzut_okna("wybor", "Wybór pliku")
    zamknij("Wybór pliku")
    zamknij("Podgląd", z_paska=False)
    zamknij("Pliki")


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
    """150 %: a password through the security screen's form, Start → Zablokuj — the password screen at the scale —
    and back to the desktop, made at the scale from its start."""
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
    # ekran starts again (its scale is not saved before step 8): the test program asks for it again at once — the
    # password screen comes at the scale or draws itself again at it
    sprawdz(f"Start → Zablokuj: ekran hasła w {S} %", czekaj(r"K1-NADZORCA: zablokowanie na prośbę", czas=30) and
            czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", od=n_l, czas=90) and
            czekaj(rf"K1-LOGOWANIE: ekran hasła (gotowy|w nowym rozmiarze) \(skala {S} %", czas=60))
    q.zrzut("haslo")
    pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("hasło otwiera pulpit", czekaj(r"K1-SKARBIEC: magazyn odblokowany", od=n_o, czas=120) and
            czekaj(r"K1-GUI: pulpit gotowy", od=n_p, czas=90))
    sprawdz(f"pulpit po odblokowaniu w {S} %: górny pasek {na_ekran(32)} px",
            q.czekaj_na(lambda: (q.element("Pasek górny") or {}).get("h") == na_ekran(32) and
                        (q.element("Pulpit") or {}).get("w") == W, czas=60), krotko(q.element("Pasek górny")))
    q.zrzut("pulpit-odblokowany")
    sprawdz("hasło nie trafia do logu", "tajne1" not in q.tekst())


kalkulator()
powloka()
zamknij_zabezpieczenia()
notatki()
ustawienia()
if S == 150:
    przelacznik_okien()
    pozostale()
    pliki_i_podglad()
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

# skala SZERxWYS [dysk dodatkowy] — a run: its own empty data disk (GPT, „K1-DANE”) and the disk-mark of the scale
skala() {
    s=$1 tryb=$2; shift 2
    DANE=$TESTY/skala-$s-dane.img ZNAK=$TESTY/skala-$s-znak.img
    dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
    printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
    dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
    echo "[k1] test skali: $s % na ekranie $tryb"
    uruchom "$s" -drive if=none,id=dane,file="$DANE",format=raw -device ide-hd,drive=dane,bus=ide.0 \
        -drive if=none,id=znak,file="$ZNAK",format=raw,readonly=on \
        -device virtio-blk-pci,drive=znak,serial=k1-test-opis-s"$s",addr=0x1e \
        -global VGA.xres="${tryb%x*}" -global VGA.yres="${tryb#*x}" -global VGA.vgamem_mb=64 "$@"
    sprawdz "$s"
    rm -f "$DANE" "$ZNAK"
}
# 150 %: 1920×1200 (QEMU's VGA: its preferred mode, memory for two buffers), every application and the stick
skala 150 1920x1200 -device qemu-xhci,id=xhci -drive if=none,id=pendrive,file="$PEN",format=raw \
    -device usb-storage,id=pen,bus=xhci.0,drive=pendrive
# 125 % (the 4 px grid on 5 screen px) and 75 % (on 3): Ustawienia, Notatki, Pliki
skala 125 1920x1080
skala 75 1280x800
rm -f "$PEN"
if [ $r -eq 0 ]; then info "skala: wszystko zaliczone (zrzuty: $TESTY/skala-*.png)"; else echo "[k1] skala: BŁĄD (logi: $TESTY/skala-*.log)"; fi
exit $r
