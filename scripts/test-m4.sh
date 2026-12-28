#!/bin/sh
# Test etapu M4 (powtarzalny): pulpit i aplikacje w działającym K1 (obraz produkcyjny) — od 0.10.0 na początku także
# kursor, mysz i klawiatura (dawny test-m2.sh) — oraz start z obrazu ISO przez BIOS (grafika z firmware — simpledrm;
# start z ISO przez UEFI: test-m5f.sh, „0-z-iso”). Sterowanie przez monitor QEMU (mysz,
# klawiatura), dowody: log + zrzuty ekranu sprawdzane automatycznie (build/testy/m4-*.png).
# Wymaga: scripts/zbuduj.sh (z obrazem ISO).
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-240}
ISO=$K1_WYNIK/k1-$K1_WERSJA-test.iso # 0.13.0 step 4 (ADR 0059): k1-test.efi — the log on the serial port
mkdir -p "$TESTY"; rm -f "$TESTY"/m4-*
r=0

# uruchom NAZWA [opcje uruchom-qemu.sh] — QEMU w tle; log i gniazdo: $TESTY/m4-NAZWA.{log,sock}
uruchom() {
    n=$1; shift
    rm -f "$TESTY/m4-$n.log" "$TESTY/m4-$n.sock"
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/m4-$n.log" --monitor "$TESTY/m4-$n.sock" --czas "$CZAS" "$@" &
    QPID=$!
}
sprawdz() { # NAZWA — scenariusz w Pythonie (niżej) na działającej maszynie
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/m4.py" "$TESTY/m4-$1.log" "$TESTY/m4-$1.sock" "$TESTY" "$CZAS" "$1" || r=1
    zamknij_qemu "$TESTY/m4-$1.sock" $QPID
}

cat > "$K1_BUDOWA/m4.py" <<'PY'
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna, ekran, piksele
log, mon, out, limit, tryb = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), sys.argv[5]
q = Maszyna(log, mon, out, limit, "m4")
tekst, czekaj, monitor, zrzut, sprawdz = q.tekst, q.czekaj, q.monitor, q.zrzut, q.sprawdz
kursor_teraz, idz, klik, pisz, kursor, wyniki, przycisk = q.kursor_teraz, q.idz, q.klik, q.pisz, q.kursor, q.wyniki, q.przycisk

jasny = lambda c: min(c) > 200
ciemny = lambda c: max(c) < 70
akcent = lambda c: c[0] > 170 and c[1] < 150 and c[2] < 120 and c[0] > c[1] > c[2]
blisko = lambda c, w, tol=28: all(abs(a - b) <= tol for a, b in zip(c, w))
SESJE_KOLORY = {2: (0x5F, 0x8A, 0x6A), 3: (0x4A, 0x6F, 0xA5), 4: (0x8B, 0x6A, 0xA8)}  # K1_STREFY: Ogólna, Bank, Prywatna

if tryb == "haslo":
    # The vault has a password now — the password screen instead of the desktop
    e = czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", czas=90)
    sprawdz("magazyn z hasłem: zamiast pulpitu ekran hasła (wariant B „Zegar”)", e and "K1-GUI: pulpit gotowy" not in tekst())
    zrzut("haslo-1-ekran")
    pisz("z", "l", "e", "1", "ret")
    sprawdz("złe hasło odrzucone (skarbiec i ekran hasła)",
            czekaj(r"K1-SKARBIEC: złe hasło", czas=90) and czekaj(r"K1-LOGOWANIE: złe hasło", czas=30))
    zrzut("haslo-2-zle")
    pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("dobre hasło: magazyn odblokowany", czekaj(r"K1-SKARBIEC: magazyn odblokowany", czas=120))
    sprawdz("po odblokowaniu pulpit z zapisanymi ustawieniami (tapeta Zmierzch, ciemny motyw)",
            czekaj(r"K1-EKRAN: ustawienia wczytane ze skarbca \(tapeta 1, motyw 1", czas=90) and
            czekaj(r"K1-GUI: pulpit gotowy", czas=90))
    zrzut("haslo-3-pulpit")
    # 0.21.5 (#21): ekran stays from the password screen to the desktop — no restart, no dark screen between them; it
    # reads the saved settings once nadzorca says the vault is open
    t_ = tekst()
    pierwszy = t_.find("K1-GUI: pulpit gotowy")
    sprawdz("(0.21.5) po haśle ekran zostaje (bez ponownego uruchomienia, bez czarnego ekranu)",
            t_[:pierwszy].count("K1-NADZORCA: uruchomiono ekran (") == 1 and
            "K1-EKRAN: magazyn odblokowany — wczytuję zapisane ustawienia (ekran zostaje)" in t_[:pierwszy],
            f"uruchomień ekranu: {t_[:pierwszy].count('K1-NADZORCA: uruchomiono ekran (')}")
    sprawdz("z hasłem: w menu Start jest „Zablokuj” (0.11.5)",
            czekaj(r"K1-GUI: hasło ustawione: Zablokuj dostępne", czas=30))
    u = czekaj(r"K1-EKRAN: ustawienia wczytane ze skarbca \(.*rozdzielczość (\d+)x(\d+), skala \d+, odświeżanie \d+, język 0\)", czas=10)
    t_ = tekst()
    sprawdz("(ADR 0098) po haśle pulpit rysuje się raz, od razu w zapisanej rozdzielczości — ekran wita go, gdy ją ustawi",
            u and 0 < t_.rfind(f"K1-EKRAN: tryb {u.group(1)}x{u.group(2)} ") < t_.find("K1-GUI: pulpit gotowy") and
            q.ile(r"K1-GUI: pulpit gotowy") == 1 and "odrzucono komunikat (powłoka)" not in t_)
    g = czekaj(r"K1-GUI: pulpit gotowy: Start (\d+),(\d+)", czas=10)
    kt = kursor_teraz()
    if kt:
        kursor[:] = list(kt)
    # 0.30.0 (ADR 0114): Start → Zablokuj — the session stays under the password screen, nothing starts again
    procesy = lambda: (q.ile(r"K1-NADZORCA: uruchomiono ekran \("), q.ile(r"K1-GUI: pulpit gotowy: Start"),
                       q.ile(r"K1-SKARBIEC: magazyn odblokowany"))
    przed = procesy()
    if g:
        klik(int(g.group(1)), int(g.group(2)))
        m = czekaj(r"menu Start otwarte \(.*; Zablokuj (\d+),(\d+);", czas=20)
        if m:
            klik(int(m.group(1)), int(m.group(2)))
    sprawdz("NEGATYWNE: Zablokuj nie pokazuje ekranu „Wyłączanie” (0.10.7 krok 6)",
            czekaj(r"K1-NADZORCA: zablokowanie na prośbę", czas=30) and "ekran wyłączania" not in tekst())
    sprawdz("Start → Zablokuj: ekran hasła nad działającą sesją",
            czekaj(r"K1-EKRAN: sesja zablokowana", czas=30) and czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", od=1, czas=90))
    zrzut("haslo-4-zablokowano")
    pisz("z", "l", "e", "2", "ret")
    sprawdz("NEGATYWNE: złe hasło nie otwiera zablokowanej sesji",
            czekaj(r"K1-LOGOWANIE: złe hasło", od=1, czas=120) and "K1-NADZORCA: blokada zdjęta" not in tekst())
    pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("dobre hasło odsłania tę samą sesję: ekran, pulpit i magazyn nie startują od nowa",
            czekaj(r"K1-NADZORCA: blokada zdjęta", czas=120) and czekaj(r"K1-EKRAN: sesja odblokowana", czas=30) and
            procesy() == przed, f"{przed} → {procesy()}")
    # 0.13.0 step 6: Ctrl+Alt+Del → "Wyloguj" (with a password the menu has it): the applications close, the vault
    # forgets its key, the password screen as at the start
    n_m, n_p = q.ile(r"K1-GUI: ekran zabezpieczeń: Zablokuj"), q.ile(r"K1-GUI: pulpit gotowy")
    monitor("sendkey ctrl-alt-delete")
    mz = czekaj(r"K1-GUI: ekran zabezpieczeń: Zablokuj \d+,\d+; Wyloguj (\d+),(\d+); Hasło", od=n_m, czas=30)
    sprawdz("z hasłem: Ctrl+Alt+Del — ekran zabezpieczeń z „Zablokuj” i „Wyloguj”", mz)
    zrzut("haslo-5-zabezpieczenia")
    if mz:
        klik(int(mz.group(1)), int(mz.group(2)))
    sprawdz("ekran zabezpieczeń → Wyloguj: magazyn zamknięty, ekran hasła",
            czekaj(r"K1-NADZORCA: wylogowanie na prośbę", czas=30) and
            czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", od=2, czas=90))
    pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("po wylogowaniu hasło otwiera magazyn i nowy pulpit",
            czekaj(r"K1-SKARBIEC: magazyn odblokowany", od=1, czas=120) and czekaj(r"K1-GUI: pulpit gotowy", od=n_p, czas=90))
    t_ = tekst()
    sprawdz("hasło nie trafia do logu", not any(h in t_ for h in ("tajne1", "zle1", "zle2", "tajne2")))
    sprawdz("brak 'Kernel panic', błędów i zablokowanych wywołań", "Kernel panic" not in t_ and "BŁĄD" not in t_
            and "zabronione wywołanie" not in t_)
    q.koniec(wylacz=False)

g = czekaj(r"K1-GUI: pulpit gotowy: Start (\d+),(\d+), aplikacje od (\d+),(\d+) co (\d+)")
k0 = czekaj(r"K1-EKRAN: kursor (\d+),(\d+) ")
t = czekaj(r"K1-EKRAN: tryb (\d+)x(\d+)")
if not sprawdz(f"{tryb}: pulpit gotowy (pasek, menu Start)", g and k0 and t): sys.exit(1)
# 0.11.5: "Zablokuj" only with a password (0.7.2–0.11.4: "Wyloguj" when K1 was installed on a disk) — none here yet
s_ = czekaj(r"K1-GUI: (hasło ustawione: Zablokuj dostępne|bez hasła: bez Zablokuj)", czas=10)
sprawdz(f"{tryb}: bez hasła w menu Start nie ma „Zablokuj”", s_ and s_.group(1).startswith("bez"),
        s_.group(0) if s_ else "brak")
if tryb == "pulpit" and not sprawdz("wejście: mysz otwarta", czekaj(r"K1-WEJSCIE: urządzenie \d+: mysz")): sys.exit(1)
if tryb == "ponownie":
    # The same data disk after power off — the settings and the note come back from skarbiec
    sprawdz("skarbiec: magazyn z dysku otwarty (obiekty z poprzedniego uruchomienia)",
            czekaj(r"K1-SKARBIEC: magazyn otwarty: [1-9]\d* obiektów", czas=30))
    u = czekaj(r"K1-EKRAN: ustawienia wczytane ze skarbca \(tapeta 1, motyw 1, mysz \d, rozdzielczość (\d+)x(\d+), "
               r"skala 0, odświeżanie (\d+), język 0\)", czas=30)
    sprawdz("ustawienia wróciły: tapeta „Zmierzch”, ciemny motyw, skala automatyczna (0.21.0: zapis K1U5)", u,
            u.group(0) if u else "brak")
    sprawdz("strefa czasowa wróciła ze skarbca: Rio de Janeiro (6)",
            czekaj(r"K1-EKRAN: strefa czasowa ze skarbca: 6\n", czas=30))
    # 0.25.12: the refresh rate chosen in „pulpit” (the slowest one, when the card gives more than one) holds again
    hz_ = lambda: [int(v) for v in re.findall(r"K1-EKRAN: tryb \d+x\d+ @ (\d+) Hz", tekst())]
    sprawdz("odświeżanie ekranu wróciło ze skarbca: nie więcej niż wybrane", u and
            q.czekaj_na(lambda: hz_() and (int(u.group(3)) == 0 or hz_()[-1] <= int(u.group(3))), czas=30),
            f"{u.group(0) if u else 'brak'}; tryby: {hz_()}")
    t_start = re.search(r"K1-EKRAN: tryb (\d+)x(\d+)", tekst())  # the first mode, before the restore
    if u and t_start and (u.group(1), u.group(2)) != (t_start.group(1), t_start.group(2)):
        sprawdz(f"rozdzielczość {u.group(1)}x{u.group(2)} wróciła",
                czekaj(rf"K1-EKRAN: tryb {u.group(1)}x{u.group(2)} @ \d+ Hz \(zmiana", czas=30))
        t_ = tekst()
        sprawdz("(ADR 0098) pulpit narysowany raz, od razu w niej", q.ile(r"K1-GUI: pulpit gotowy") == 1 and
                t_.rfind(f"K1-EKRAN: tryb {u.group(1)}x{u.group(2)} ") < t_.find("K1-GUI: pulpit gotowy") and
                "odrzucono komunikat (powłoka)" not in t_)
    kursor[:] = list(kursor_teraz())
    ax, ay, krok = int(g.group(3)), int(g.group(4)), int(g.group(5))
    sprawdz("plan zasilania wrócił ze skarbca (ADR 0096): „Oszczędzanie energii” od startu",
            czekaj(r"K1-NADZORCA: energia: plan oszczędzanie energii → oszczędzanie energii \(zapisany wybór\)", czas=30) and
            czekaj(r"K1-EKRAN: okna stref: najwyżej 60 klatek na sekundę \(plan zasilania\)", czas=30))
    # 0.7.5: the desktop arrangement from skarbiec — the bar's order and Kalkulator in column 3
    ik = re.findall(r"K1-GUI: ikony na pulpicie \(siatka \d+x\d+, co (\d+),\d+\): (.*)", tekst())
    kal = re.search(r"Kalkulator (\d+),", ik[-1][1]) if ik else None
    zeg = re.search(r"Zegar (\d+),", ik[-1][1]) if ik else None
    sprawdz("rozmieszczenie pulpitu wróciło ze skarbca (pasek z Przeglądarką, Kalkulator w kolumnie 3)",
            czekaj(r"K1-GUI: rozmieszczenie pulpitu wczytane \(na pasku: 7, na pulpicie: 8\)", czas=10) and
            "(pasek: Zegar, Notatki, Ustawienia, Zasoby, Kalkulator, Pliki, Przeglądarka)" in tekst() and kal and zeg and
            int(kal.group(1)) == int(zeg.group(1)) + 2 * int(ik[-1][0]) and "Przeglądarka " in ik[-1][1],
            ik[-1][1] if ik else "brak")
    klik(ax + krok, ay)  # Notatki
    sprawdz("notatki wróciły: 2, na górze ostatnio zmieniona „Druga” (5 B)",
            czekaj(r"K1-NOTATKI: notatki wczytane: 2 \(pierwsza: 5 B\)", czas=40))
    o = czekaj(r"K1-EKRAN: okno (\d+) \(notatki\) (\d+)x(\d+) w (\d+),(\d+)", czas=20)
    u_n = czekaj(r"K1-NOTATKI: układ: nowa (\d+),(\d+); lista od (\d+),(\d+) co (\d+); usuń (\d+),(\d+), potwierdź (\d+)")
    zrzut("ponownie-notatki")
    if o and u_n:
        nx, ny = int(o.group(4)), int(o.group(5))
        lx, ly, lk = int(u_n.group(3)), int(u_n.group(4)), int(u_n.group(5))
        klik(nx + lx, ny + ly + lk)  # the second row: „Zażółć K1”
        sprawdz("Notatki: druga na liście to „Zażółć K1” (13 B)", czekaj(r"K1-NOTATKI: otwarto notatkę \(13 B\)"))
        klik(nx + int(u_n.group(6)), ny + int(u_n.group(7)))   # Usuń notatkę
        klik(nx + int(u_n.group(8)), ny + int(u_n.group(7)))   # Usuń (potwierdzenie)
        sprawdz("Notatki: usunięcie z potwierdzeniem (została 1)", czekaj(r"K1-NOTATKI: usunięto notatkę \(zostało: 1\)"))
    # M5e; 0.13.0 step 6 (ADR 0061, D8: A): the password "tajne1" on the security screen — Ctrl+Alt+Del, "Hasło" (the
    # next boot asks for it). Ustawienia → Hasło only says where: no form there any more.
    klik(ax + 2 * krok, ay)
    uo = czekaj(r"K1-EKRAN: okno (\d+) \(ustawienia\) (\d+)x(\d+) w (\d+),(\d+)", czas=30)
    sk = czekaj(r"K1-USTAWIENIA: układ: sekcje od (\d+),(\d+) co (\d+)", czas=30)
    if uo and sk:
        ux, uy = int(uo.group(4)), int(uo.group(5))
        klik(ux + int(sk.group(1)), uy + int(sk.group(2)) + q.wiersz_sekcji(5) * int(sk.group(3)))  # Hasło
    sprawdz("Ustawienia → Hasło: bez formularza, odsyła do ekranu zabezpieczeń (Ctrl+Alt+Del)",
            czekaj(r"K1-USTAWIENIA: hasło: wyłączone, zmiana na ekranie zabezpieczeń \(Ctrl\+Alt\+Del\)", czas=20))
    zrzut("ponownie-ustawienia-haslo")
    n_otw = q.ile(r"K1-GUI: ekran zabezpieczeń otwarty")
    monitor("sendkey ctrl-alt-delete")
    menu_z = czekaj(r"K1-GUI: ekran zabezpieczeń: Hasło (\d+),(\d+); (?:Uśpij [\d,]+; )?Uruchom ponownie", czas=30)
    sprawdz("Ctrl+Alt+Del przy oknie Ustawień: ekran zabezpieczeń (bez „Zablokuj” — nie ma hasła); okno nie dostaje Delete",
            menu_z and q.ile(r"K1-GUI: ekran zabezpieczeń otwarty") > n_otw and
            czekaj(r"K1-EKRAN: Ctrl\+Alt\+Del: do powłoki", czas=10))
    zrzut("ponownie-zabezpieczenia")
    if menu_z:
        klik(int(menu_z.group(1)), int(menu_z.group(2)))
        pf = czekaj(r"K1-GUI: ekran zabezpieczeń: pola 2 od (\d+),(\d+) co (\d+); Wróć (\d+),(\d+); Zapisz (\d+),(\d+)", czas=30)
        sprawdz("ekran zabezpieczeń → Hasło: formularz „Nowe hasło”, „Powtórz” (magazyn bez hasła)", pf)
        if pf:
            zrzut("ponownie-zabezpieczenia-haslo")
            pisz("t", "a", "j", "n", "e", "1", "tab", "t", "a", "j", "n", "e", "2", "ret")
            sprawdz("NEGATYWNE: różne hasła — skarbiec nic nie dostaje", q.cisza(r"K1-GUI: zmiana hasła wysłana", 5))
            klik(int(pf.group(1)), int(pf.group(2)))
            pisz(*["backspace"] * 6, "t", "a", "j", "n", "e", "1", "tab", *["backspace"] * 6, "t", "a", "j", "n", "e", "1", "ret")
    sprawdz("ekran zabezpieczeń → Hasło: hasło ustawione (skarbiec)", czekaj(r"K1-SKARBIEC: hasło ustawione", czas=90))
    sprawdz("po ustawieniu hasła w menu Start od razu jest „Zablokuj” (0.11.5)",
            czekaj(r"K1-GUI: hasło ustawione: Zablokuj dostępne", czas=30))
    zrzut("ponownie-haslo")
    n_z = q.ile(r"K1-GUI: ekran zabezpieczeń zamknięty")
    pisz("esc")
    sprawdz("Esc zamyka ekran zabezpieczeń", czekaj(r"K1-GUI: ekran zabezpieczeń zamknięty", od=n_z, czas=30))
    sprawdz("brak 'Kernel panic', błędów i zablokowanych wywołań", "Kernel panic" not in tekst() and "BŁĄD" not in tekst()
            and "zabronione wywołanie" not in tekst())
    q.koniec(wylacz=False)
W, H = int(t.group(1)), int(t.group(2))
sx, sy, ax, ay, krok = (int(g.group(i)) for i in range(1, 6))
if tryb == "pulpit":  # 0.10.2 step 2: positions by name from the screen's description (ADR 0045)
    sprawdz("opis ekranu dla testów: program testowy podaje pasek z „Start” (kanał tylko w obrazie testowym)",
            q.czekaj_na_element("Pasek", "Start", czas=60), str(q.ekran())[:300])


def na_pasku(nazwa):
    """The centre of `nazwa` on the bottom bar (the description: the bar is centred and changes)."""
    e = q.czekaj_na_element("Pasek", nazwa, czas=20)
    return q.srodek(e) if e else (0, 0)


def otworz_start():
    """Start clicked, the Start menu in the description."""
    q.klik(*na_pasku("Start"))
    return q.czekaj_na_element("Menu Start", "Wyłącz", czas=20)


kursor[:] = [int(k0.group(1)), int(k0.group(2))]
w, h, px = zrzut(f"{tryb}-1-pulpit", gdy=lambda w, h, px: (w, h) == (W, H) and max(px(W // 2, 6)) < 120
                 and jasny(px(W // 2, ay - 26)))
sprawdz(f"zrzut: rozmiar {w}x{h} = tryb {W}x{H}", (w, h) == (W, H))
sprawdz("zrzut: górny pasek ciemny, dolny pasek jasny (motyw jasny)", max(px(W // 2, 6)) < 120 and jasny(px(W // 2, ay - 26)),
        f"{px(W // 2, 6)} {px(W // 2, ay - 26)}")
sprawdz("zrzut: kolorowa tapeta (nie czarna, nie jednolita)", px(W // 4, H // 2) != px(W - 20, H // 3) and max(px(W // 3, H // 2)) > 80,
        f"{px(W // 4, H // 2)} {px(W - 20, H // 3)}")
if tryb != "pulpit":
    sprawdz("brak 'Kernel panic', błędów i zablokowanych wywołań", "Kernel panic" not in tekst() and "BŁĄD" not in tekst()
            and "zabronione wywołanie" not in tekst())
    q.koniec(wylacz=False)

# M2 (until 0.10.0 its own start, scripts/test-m2.sh): the cursor, the mouse and the keyboard before any window is open.
# Each step: the screen's log + a screenshot checked by colours (m4-kursor-*.png).
krem = lambda c: c[0] > 200 and c[1] > 195 and c[2] > 180
x0, y0 = kursor
sprawdz("zrzut: kursor w miejscu z logu", krem(px(x0 + 3, y0 + 9)), str(px(x0 + 3, y0 + 9)))
px1 = px
monitor(*["mouse_move -60 -30"] * 4)
x1, y1 = x0 - 240, y0 - 120
sprawdz(f"mysz: kursor przesunięty o (-240,-120) → {x1},{y1}", czekaj(rf"K1-EKRAN: kursor {x1},{y1} ") is not None)
w, h, px2 = zrzut("kursor-2-mysz", gdy=lambda w, h, px: krem(px(x1 + 3, y1 + 9)))
sprawdz("zrzut: kursor w nowym miejscu", krem(px2(x1 + 3, y1 + 9)), str(px2(x1 + 3, y1 + 9)))
# arrows move the cursor while no window has the focus; the mouse button changes its colour
monitor(*["sendkey right"] * 3 + ["mouse_button 1"])
x2 = x1 + 60
sprawdz(f"klawiatura: 3 x strzałka w prawo → {x2},{y1}; przycisk myszy wciśnięty",
        czekaj(rf"K1-EKRAN: kursor {x2},{y1} przycisk wciśnięty") is not None)
w, h, px3 = zrzut("kursor-3-klawiatura-przycisk", gdy=lambda w, h, px: akcent(px(x2 + 3, y1 + 9)))
sprawdz("zrzut: kursor w kolorze akcentu (przycisk wciśnięty)", akcent(px3(x2 + 3, y1 + 9)), str(px3(x2 + 3, y1 + 9)))
sprawdz("zrzuty: w starym miejscu kursora znów tapeta (brak śladu)",
        px2(x0 + 3, y0 + 9) == px3(x0 + 3, y0 + 9) != px1(x0 + 3, y0 + 9), f"{px1(x0 + 3, y0 + 9)} {px2(x0 + 3, y0 + 9)}")
monitor("mouse_button 0")
czekaj(rf"K1-EKRAN: kursor {x2},{y1} przycisk puszczony")
kursor[:] = [x2, y1]
sprawdz("brak odrzuconych i zgubionych zdarzeń przy poprawnym wejściu",
        re.findall(r"zdarzenia: .*odrzucone (\d+)\)", tekst())[-1:] == ["0"] and "pominięto" not in tekst())

# 0.7.5: the desktop (owner's sketch A "Kafelki"): icons, double click, the right-click menus, pinning,
# dragging on the bar and on the desktop. At the end the bar is as at the start (the steps below use it).
IKONY = r"K1-GUI: ikony na pulpicie \(siatka (\d+)x(\d+), co (\d+),(\d+)\): (.*)"
ik = czekaj(IKONY)


def ostatni_pasek():
    m = re.findall(r"K1-GUI: (?:pulpit gotowy|pasek zmieniony): .*", tekst())
    return m[-1] if m else "brak"


def ikony_pulpitu():
    """{name: centre of its tile's icon} from the description (the log's point: 8 px under the cell's top + the tile)."""
    p_ = q.element("Pulpit")
    return {e["nazwa"]: (e["x"] + e["w"] // 2, e["y"] + 8 + 26) for e in p_["elementy"]} if p_ else {}  # 26: KAFEL / 2
q.czekaj_na_element("Pulpit", "Pliki", czas=30)
ikony = ikony_pulpitu()
sprawdz("pulpit: Kosz, ikony aplikacji (bez Instalatora) i Przeglądarka przy pierwszym starcie — z opisu ekranu",
        set(ikony) == {"Kosz", "Zegar", "Notatki", "Ustawienia", "Zasoby", "Kalkulator", "Pliki", "Przeglądarka"},
        str(sorted(ikony)))
sprawdz("pasek przy pierwszym starcie: aplikacje i na końcu Przeglądarka (D12)",
        "(pasek: Zegar, Notatki, Ustawienia, Zasoby, Kalkulator, Pliki, Przeglądarka)" in tekst(), ostatni_pasek())
if not ikony: sys.exit(1)
kafel = lambda px, n: jasny(px(ikony[n][0] - 20, ikony[n][1]))  # a light tile left of the line icon
w, h, px = zrzut("1b-ikony", gdy=lambda w, h, px: kafel(px, "Zegar") and kafel(px, "Kalkulator"))
sprawdz("zrzut: jasne kafelki ikon na tapecie (motyw jasny)", kafel(px, "Zegar") and kafel(px, "Kalkulator"),
        str(px(ikony["Zegar"][0] - 20, ikony["Zegar"][1])))
q.dwuklik(*ikony["Zegar"])
zo = czekaj(r"K1-EKRAN: okno (\d+) \(zegar\)", czas=30)
sprawdz("pulpit: podwójne kliknięcie ikony otwiera Zegar", czekaj(r"K1-GUI: pulpit: otwieram Zegar") and zo)
drugi = None  # 0.20.5: the second clock — an arrow of its card changes the city, skarbiec keeps it
if zo:
    nm = q.klik_w("Zegar", "Następne miasto")
    drugi = czekaj(r"K1-ZEGAR: drugi zegar: (\S+) \(zapisano\)", czas=30) if nm else None
    sprawdz("Zegar: strzałka „Następne miasto” zmienia miasto drugiego zegara, skarbiec je zapisuje", drugi,
            "; ".join(re.findall(r"K1-ZEGAR: drugi zegar: .*", tekst())[-2:]) or "brak")


PASEK = r"K1-GUI: (?:pulpit gotowy|pasek zmieniony): Start (\d+),(\d+), aplikacje od (\d+),(\d+) co (\d+)"


def pasek():
    """The bar's positions (it is centred: Start moves when applications are pinned or unpinned) — 0.10.2 step 2: from
    the screen's description, once it shows the bar as gui's newest log line has it: Start, the first application, the
    step."""
    m = list(re.finditer(PASEK + r", dźwięk \d+,\d+ \(pasek: ([^)]*)\)", tekst()))
    chce = m[-1].group(6).replace("| ", "").split(", ") if m else None
    ikony_ = lambda: [e for e in (q.element("Pasek") or {"elementy": []})["elementy"] if e["rodzaj"] == "ikona"]
    q.czekaj_na(lambda: [e["nazwa"] for e in ikony_()][1:] == chce, czas=20)
    el_ = ikony_()
    if len(el_) < 3:
        return tuple(int(m[-1].group(i)) for i in range(1, 6))  # the log's, when the description has no bar
    return q.srodek(el_[0]) + q.srodek(el_[1]) + (el_[2]["x"] - el_[1]["x"],)


def ostatni(wzor):
    """The newest log line matching `wzor` (for the failure description), or "brak"."""
    m = list(re.finditer(wzor, tekst()))
    return m[-1].group(0) if m else "brak"


menu_opis = [""]  # what the last menu_k saw: the failure line of the check says it (CI keeps no artefacts then)


def kadr():
    """The screen now (not saved): px(x, y), or None."""
    e = ekran(mon, f"{out}/.m4-kadr-{os.getpid()}.ppm")
    return piksele(*e) if e else None


def menu_k(prawy, wzor, wiersz, nazwa_zrzutu=None):
    """Right click at `prawy`, wait for the menu `wzor` in gui's log AND on the screen (its row light and the pixels
    around it changed since before the click: with KVM a click can come before ekran shows the panel), click its
    row `wiersz` (its centre from the log)."""
    wz = r"K1-GUI: menu kontekstowe \(" + wzor + r"\): (.*)"
    n = q.ile(wz)
    q.czekaj_na(lambda: q.element("Menu") is None, czas=10)  # the last menu gone: its rows have the same names
    przed = kadr()
    q.prawy_klik(*prawy)
    mk = czekaj(wz, od=n, czas=20)  # which menu opened: gui's log; where its rows are: the screen's description
    e_ = q.czekaj_na_element("Menu", wiersz, "wiersz", czas=20) if mk else None
    pozycje = {wiersz: q.srodek(e_)} if e_ else {}
    widac = False
    if wiersz in pozycje:
        x, y = pozycje[wiersz]
        inne = lambda px: sum(1 for dx in range(-90, 91, 10) if przed is None or px(x + dx, y) != przed(x + dx, y))
        widac = q.czekaj_na(lambda: (lambda px: px is not None and jasny(px(x + 80, y)) and inne(px) >= 12)(kadr()), czas=20)
        if nazwa_zrzutu:
            zrzut(nazwa_zrzutu, gdy=lambda w, h, px: jasny(px(x + 80, y)))
        klik(x, y)
    menu_opis[0] = f"menu: {mk.group(0) if mk else 'brak w logu'}; na ekranie: {'tak' if widac else 'nie'}"
    return mk is not None and wiersz in pozycje


if zo:
    sprawdz("pasek: prawy przycisk → „Zamknij okno” zamyka Zegar (aplikacja zamyka się sama)",
            menu_k((ax, ay), "pasek Zegar", "Zamknij okno", "1c-menu-paska") and
            czekaj(r"K1-ZEGAR: okno zamknięte z dolnego paska") and czekaj(rf"K1-EKRAN: okno {zo.group(1)} zamknięte"), menu_opis[0])
sprawdz("pulpit: prawy przycisk → „Ułóż ikony”", menu_k((W // 2, H // 3), "pulpit", "Ułóż ikony") and
        czekaj(r"K1-GUI: ułożono ikony"), menu_opis[0])
sprawdz("ikona: „Odepnij od paska” — Notatki znikają z paska",
        menu_k(ikony["Notatki"], "ikona Notatki", "Odepnij od paska", "1d-menu-ikony") and
        czekaj(r"K1-GUI: pasek zmieniony: .*\(pasek: Zegar, Ustawienia, Zasoby, Kalkulator, Pliki, Przeglądarka\)"),
        menu_opis[0] + " | " + ostatni(r"K1-GUI: pasek zmieniony: .*"))
sprawdz("ikona: „Usuń z pulpitu” — Zasoby", menu_k(ikony["Zasoby"], "ikona Zasoby", "Usuń z pulpitu") and
        czekaj(r"K1-GUI: usunięto z pulpitu: Zasoby"), menu_opis[0])
sx, sy, ax, ay, krok = pasek()
m = otworz_start()
if m:
    zs = q.przewin_do("Menu Start", "Zasoby")  # 0.17.5: with Muzyka the menu opens below Zasoby too
    sprawdz("menu Start: prawy przycisk → „Dodaj do pulpitu” — Zasoby wracają",
            zs and menu_k(q.srodek(zs), "menu Start Zasoby", "Dodaj do pulpitu") and
            czekaj(r"K1-GUI: dodano do pulpitu: Zasoby"), menu_opis[0])
    q.czekaj_na(lambda: q.element("Menu") is None, czas=10)  # the right-click menu closed: the Start menu again
    # 0.11.8 step 1: Notatki hides above the list when the menu opens — the wheel first; the right button after
    # scrolling opens the menu of the row under the pointer (gui's log names it)
    nt = q.przewin_do("Menu Start", "Notatki")
    sprawdz("menu Start: po przewinięciu prawy przycisk → „Przypnij do paska” — Notatki na końcu paska",
            nt and menu_k(q.srodek(nt), "menu Start Notatki", "Przypnij do paska") and
            czekaj(r"K1-GUI: pasek zmieniony: .*\(pasek: Zegar, Ustawienia, Zasoby, Kalkulator, Pliki, Przeglądarka, "
                   r"Notatki\)"),
            menu_opis[0] + " | " + ostatni(r"K1-GUI: pasek zmieniony: .*"))
klik(W * 3 // 4, H // 3)  # a click on the empty desktop (right of the Start menu, not on its rows) closes it
sx, sy, ax, ay, krok = pasek()
# 0.10.1 step 4 (the owner's D4: sketch B): Start → Przeglądarka asks "Którą sesję otworzyć?"; "Anuluj" starts nothing
m = otworz_start()
if m:
    q.klik_w("Menu Start", "Przeglądarka", "wiersz")  # 0.10.2 step 2: the row by its name
    ok_ = czekaj(r"K1-GUI: okienko \(sesje\): (sesja.*)", czas=20)
    an_ = q.czekaj_na_element("Okienko", "Anuluj", "przycisk", czas=20)
    kaf = {int(e["nazwa"].split()[1]): (e["x"] + e["w"] // 2, e["y"] + e["h"] // 2)
           for e in (q.element("Okienko") or {"elementy": []})["elementy"] if e["rodzaj"] == "kafelek"}
    an = q.srodek(an_) if an_ else None
    kafelki = lambda px: all(jasny(px(x, y - 2)) and blisko(px(x, y - 24), SESJE_KOLORY[n]) for n, (x, y) in kaf.items())
    sprawdz("menu Start → Przeglądarka: okienko „Którą sesję otworzyć?” — Ogólna, Bank, Prywatna",
            sorted(kaf) == [2, 3, 4] and an, ok_.group(0) if ok_ else "brak")
    if sorted(kaf) == [2, 3, 4]:
        w, h, px = zrzut("1f-okienko-sesji", gdy=lambda w, h, px: kafelki(px))
        sprawdz("zrzut: kafelki sesji (jasne) z kropką w kolorze sesji",
                kafelki(px), str([(px(x, y - 2), px(x, y - 24)) for x, y in kaf.values()]))
    if an:
        klik(*an)
        sprawdz("okienko sesji: „Anuluj” zamyka je, żadna strefa nie rusza",
                czekaj(r"K1-GUI: okienko \(sesje\): Anuluj") and "uruchamiam: Przeglądarka" not in tekst())
# 0.10.5 step 6 (the owner's D12: sketch A): Przeglądarka pins and lies on the desktop like an application — one icon
# for all its sessions. Unpinned and pinned again (it goes to the end: Notatki is sixth again for the drag below),
# removed from the desktop and added again; a click on the bar's icon, a double click on the desktop's and "Otwórz" in
# the icon's menu ask "Którą sesję otworzyć?" like the Start menu.
def okienko_sesji(co):
    """The window of the sessions opened by `co` (a click): it is there, and "Anuluj" closes it — nothing starts."""
    n_ = q.ile(r"K1-GUI: okienko \(sesje\): sesja")
    co()
    ok_ = czekaj(r"K1-GUI: okienko \(sesje\): sesja", od=n_, czas=20)
    an_ = q.czekaj_na_element("Okienko", "Anuluj", "przycisk", czas=20) if ok_ else None
    if an_:
        n_ = q.ile(r"K1-GUI: okienko \(sesje\): Anuluj")
        klik(*q.srodek(an_))
        czekaj(r"K1-GUI: okienko \(sesje\): Anuluj", od=n_, czas=20)
        q.czekaj_na(lambda: q.element("Okienko") is None, czas=10)
    return an_ is not None and "uruchamiam: Przeglądarka" not in tekst()


m = otworz_start()
if m:
    sprawdz("menu Start: Przeglądarka → „Odepnij od paska” (jak aplikacja)",
            menu_k(q.srodek(q.czekaj_na_element("Menu Start", "Przeglądarka")), "menu Start Przeglądarka",
                   "Odepnij od paska") and
            czekaj(r"K1-GUI: pasek zmieniony: .*\(pasek: Zegar, Ustawienia, Zasoby, Kalkulator, Pliki, Notatki\)"),
            menu_opis[0] + " | " + ostatni(r"K1-GUI: pasek zmieniony: .*"))
    q.czekaj_na(lambda: q.element("Menu") is None, czas=10)
    sprawdz("menu Start: Przeglądarka → „Przypnij do paska” — wraca na koniec paska",
            menu_k(q.srodek(q.czekaj_na_element("Menu Start", "Przeglądarka")), "menu Start Przeglądarka",
                   "Przypnij do paska") and
            czekaj(r"K1-GUI: pasek zmieniony: .*\(pasek: Zegar, Ustawienia, Zasoby, Kalkulator, Pliki, Notatki, "
                   r"Przeglądarka\)"), menu_opis[0] + " | " + ostatni(r"K1-GUI: pasek zmieniony: .*"))
    q.czekaj_na(lambda: q.element("Menu") is None, czas=10)
    sprawdz("menu Start: Przeglądarka → „Usuń z pulpitu”",
            menu_k(q.srodek(q.czekaj_na_element("Menu Start", "Przeglądarka")), "menu Start Przeglądarka",
                   "Usuń z pulpitu") and czekaj(r"K1-GUI: usunięto z pulpitu: Przeglądarka") and
            q.czekaj_na(lambda: "Przeglądarka" not in ikony_pulpitu(), czas=20), menu_opis[0])
    q.czekaj_na(lambda: q.element("Menu") is None, czas=10)
    sprawdz("menu Start: Przeglądarka → „Dodaj do pulpitu” — ikona wraca",
            menu_k(q.srodek(q.czekaj_na_element("Menu Start", "Przeglądarka")), "menu Start Przeglądarka",
                   "Dodaj do pulpitu") and czekaj(r"K1-GUI: dodano do pulpitu: Przeglądarka") and
            q.czekaj_na(lambda: "Przeglądarka" in ikony_pulpitu(), czas=20), menu_opis[0])
klik(W * 3 // 4, H // 3)  # the Start menu closes
q.czekaj_na(lambda: q.element("Menu Start") is None, czas=10)
pp = na_pasku("Przeglądarka")
pi = ikony_pulpitu().get("Przeglądarka")
if pi:
    kafel_p = lambda px: jasny(px(pi[0] - 20, pi[1])) and jasny(px(pp[0] + 17, pp[1]))
    w, h, px = zrzut("1g-przegladarka", gdy=lambda w, h, px: kafel_p(px))
    sprawdz("zrzut: Przeglądarka na pasku i na pulpicie (jasny kafelek)", kafel_p(px), str(px(pi[0] - 20, pi[1])))
sprawdz("pasek: kliknięcie przypiętej Przeglądarki — okienko „Którą sesję otworzyć?”", pp != (0, 0) and
        okienko_sesji(lambda: klik(*pp)))
sprawdz("pulpit: podwójne kliknięcie ikony Przeglądarki — okienko „Którą sesję otworzyć?”", pi and
        okienko_sesji(lambda: q.dwuklik(*pi)))
sprawdz("ikona Przeglądarki: menu „Otwórz” / „Odepnij od paska” / „Usuń z pulpitu”, „Otwórz” pyta o sesję", pi and
        okienko_sesji(lambda: menu_k(pi, "ikona Przeglądarka", "Otwórz")) and
        re.search(r"menu kontekstowe \(ikona Przeglądarka\): Otwórz \d+,\d+; Odepnij od paska \d+,\d+; "
                  r"Usuń z pulpitu \d+,\d+", tekst()), menu_opis[0])
sx, sy, ax, ay, krok = pasek()
# the bar: Notatki dragged from the end back to the second place
idz(ax + 5 * krok, ay); przycisk(True); idz(ax + krok, ay); przycisk(False)
sprawdz("pasek: przeciągnięcie zmienia kolejność (Notatki z powrotem na drugim miejscu)",
        czekaj(r"K1-GUI: pasek: Notatki na miejscu 2") and
        czekaj(r"K1-GUI: pasek zmieniony: .*\(pasek: Zegar, Notatki, Ustawienia, Zasoby, Kalkulator, Pliki, "
               r"Przeglądarka\)"))
sx, sy, ax, ay, krok = pasek()
# the desktop: Kalkulator dragged to column 3, Zegar's row — row 2 under Kosz (the next start must find it there)
n_ik = q.ile(IKONY)
ik = czekaj(IKONY, od=n_ik - 1)
ikony = {n: (int(x), int(y)) for n, x, y in re.findall(r"(\w+) (\d+),(\d+)", ik.group(5))} if ik else ikony
kk, kw = int(ik.group(3)), int(ik.group(4))
cel = (ikony["Zegar"][0] + 2 * kk, ikony["Zegar"][1])
n_zap = q.ile(r"K1-GUI: rozmieszczenie pulpitu zapisane")
idz(*ikony["Kalkulator"]); przycisk(True); idz(cel[0], cel[1] - 30); idz(*cel); przycisk(False)
sprawdz("pulpit: przeciągnięcie ikony do innej komórki (Kalkulator → kolumna 3, wiersz 2)",
        czekaj(r"K1-GUI: ikona Kalkulator przeniesiona do kolumny 3, wiersza 2") and
        czekaj(r"K1-GUI: rozmieszczenie pulpitu zapisane", od=n_zap))
w, h, px = zrzut("1e-pulpit-po-zmianach", gdy=lambda w, h, px: jasny(px(cel[0] - 20, cel[1])))
sprawdz("zrzut: kafelek Kalkulatora w nowej komórce", jasny(px(cel[0] - 20, cel[1])), str(px(cel[0] - 20, cel[1])))
# 0.21.5 (#22): the selection frame from the empty column 2 over Zegar and the icon under it selects both; the menu of
# the right button is the selected icons' own; dragged by Zegar they move together one column right (all or none), and
# dragged back they are where they were (the next start finds the desktop as above)
pod = next((n for n, p_ in ikony.items() if p_ == (ikony["Zegar"][0], ikony["Zegar"][1] + kw)), None)
zx, zy = ikony["Zegar"]
wolne = all(p_ not in ((zx + kk, zy), (zx + kk, zy + kw)) for p_ in ikony.values())


def ramka():
    n_r = q.ile(r"K1-GUI: pulpit: ramka zaznaczenia")
    q.przeciagnij(zx + kk, zy, zx - 30, zy + kw)
    return czekaj(r"K1-GUI: pulpit: ramka zaznaczenia — zaznaczone ikony: (\d+)", od=n_r)


def grupa(dk):
    wz = rf"K1-GUI: zaznaczone ikony \(2\) przeniesione: kolumny {re.escape(f'{dk:+d}')}, wiersze \+0"
    n_g, n_i = q.ile(wz), q.ile(IKONY)
    q.przeciagnij(zx + (0 if dk > 0 else kk), zy, zx + (kk if dk > 0 else 0), zy)
    g_ = czekaj(wz, od=n_g)
    i_ = czekaj(IKONY, od=n_i) if g_ else None  # the icons as saved after this move
    return {n: (int(x), int(y)) for n, x, y in re.findall(r"(\w+) (\d+),(\d+)", i_.group(5))} if i_ else {}


if sprawdz("(0.21.5) pod Zegarem jest ikona, obok nich wolna kolumna (do ramki zaznaczenia)", pod and wolne, str(ikony)):
    ra = ramka()
    sprawdz(f"(0.21.5) ramka zaznaczenia z pustego miejsca zaznacza dwie ikony (Zegar, {pod})", ra and ra.group(1) == "2",
            ra.group(0) if ra else "brak")
    n_m = q.ile(r"K1-GUI: menu kontekstowe \(zaznaczone\)")
    q.prawy_klik(zx, zy)
    mz = czekaj(r"K1-GUI: menu kontekstowe \(zaznaczone\): (.*)", od=n_m, czas=20)
    sprawdz("(0.21.5) prawy przycisk na zaznaczonych: ich menu („Usuń z pulpitu”, bez „Otwórz”)",
            mz and mz.group(1).startswith("Usuń z pulpitu") and "Otwórz" not in mz.group(1), mz.group(0) if mz else "brak")
    klik(W // 2, H // 3)  # an empty place: the menu closes, nothing selected
    q.czekaj_na(lambda: q.element("Menu") is None, czas=10)
    ramka()
    p1 = grupa(1)
    sprawdz("(0.21.5) zaznaczone ikony przeciągnięte razem o kolumnę w prawo",
            p1.get("Zegar") == (zx + kk, zy) and p1.get(pod) == (zx + kk, zy + kw), ostatni(r"K1-GUI: zaznaczone.*"))
    p2 = grupa(-1)
    sprawdz("(0.21.5) przeciągnięte z powrotem — ikony na swoich miejscach",
            p2.get("Zegar") == (zx, zy) and p2.get(pod) == (zx, zy + kw), ostatni(r"K1-GUI: zaznaczone.*"))
    klik(W // 2, H // 3)  # nothing selected again

# menu Start → Notatki
m = otworz_start()
sprawdz("menu Start otwiera się po kliknięciu (w opisie ekranu: panel „Menu Start” z „Wyłącz”)", m)
if not m: sys.exit(1)
# 0.11.8 step 1 (D1: A — 7 rows; D2: A — the end of the list shows, the rest hides above it): the wheel over the menu
# scrolls it, every opening starts from the end again
lo = czekaj(r"K1-GUI: menu Start otwarte \(.*lista (\d+)–(\d+), widać (\d+) z (\d+), przesunięcie (\d+)\)", czas=10)
sprawdz("(0.11.8) menu Start niższe: widać 7 z 9 aplikacji, od końca listy — Przeglądarka widać, Zegar schowany u góry",
        lo and lo.group(3) == "7" and int(lo.group(5)) == (int(lo.group(4)) - 7) * 56 and
        q.element("Menu Start", "Przeglądarka") and q.element("Menu Start", "Zegar") is None, lo.group(0) if lo else "")
zg = q.przewin_do("Menu Start", "Zegar")
sprawdz("(0.11.8) kółko nad menu Start przewija listę: Zegar widać, Przeglądarka schowała się na dole",
        zg and q.czekaj_na(lambda: q.element("Menu Start", "Przeglądarka") is None, czas=10))
w, h, px = zrzut("2-menu-przewiniete", gdy=lambda w, h, px: True)
klik(W * 3 // 4, H // 3)  # closes it
q.czekaj_na(lambda: q.element("Menu Start") is None, czas=10)
m = otworz_start()
sprawdz("(0.11.8) ponowne otwarcie menu Start znowu od końca listy (Zegar schowany)",
        m and q.czekaj_na(lambda: q.element("Menu Start", "Przeglądarka") is not None, czas=10) and
        q.element("Menu Start", "Zegar") is None)
if not m: sys.exit(1)
rx, ry = q.srodek(q.przewin_do("Menu Start", "Zegar") or q.element("Menu Start", "Wyłącz"))
w, h, px = zrzut("2-menu")
sprawdz("zrzut: menu Start widoczne (jasne tło nad paskiem)", jasny(px(rx, ry - 50)), str(px(rx, ry - 50)))
q.klik_w("Menu Start", "Notatki", "wiersz")
o = czekaj(r"K1-EKRAN: okno (\d+) \(notatki\) (\d+)x(\d+) w (\d+),(\d+)")
sprawdz("Notatki: nadzorca uruchamia aplikację, ekran pokazuje okno", o and czekaj(r"uruchomiono notatki \(pid \d+, uid 201\)"))
if not o: sys.exit(1)
nid, nw, nh, nx, ny = (int(o.group(i)) for i in range(1, 6))
# "Zażółć K1" (AltGr = polski układ programisty)
pisz("shift-z", "a", "alt_r-z", "alt_r-o", "alt_r-l", "alt_r-c", "spc", "shift-k", "1")
sprawdz("Notatki: polskie znaki wpisane i zapisane automatycznie (9 znaków)", czekaj(r"K1-NOTATKI: zapisano notatkę \(9 znaków\)"))
ciemne_w = lambda px: sum(1 for x in range(nx + 256, nx + 372) for y in range(ny + 58, ny + 76) if max(px(x, y)) < 110)
w, h, px = zrzut("3-notatki", gdy=lambda w, h, px: ciemne_w(px) > 40)
ciemne = ciemne_w(px)
sprawdz("zrzut: tekst w oknie Notatek", ciemne > 40, f"ciemnych pikseli: {ciemne}")
# 0.21.5 (#23): the text selected by dragging with the left button held (from before its start to past its end — all
# 13 bytes), and again by a click and a Shift+click; Ctrl+C copies what is selected (the log: only how many bytes)
SKOP = r"K1-NOTATKI: schowek: skopiowano (\d+) B"
n_s = q.ile(SKOP)
q.przeciagnij(nx + 250, ny + 67, nx + 480, ny + 67)
pisz("ctrl-c")
sk = czekaj(SKOP, od=n_s)
sprawdz("(0.21.5) Notatki: przeciągnięcie z wciśniętym przyciskiem zaznacza tekst (Ctrl+C: 13 B)",
        sk and sk.group(1) == "13", sk.group(0) if sk else "brak")
klik(nx + 480, ny + 67)
q.klik_z("shift", nx + 250, ny + 67)
pisz("ctrl-c")
sk = czekaj(SKOP, od=n_s + 1)
sprawdz("(0.21.5) Notatki: kliknięcie i Shift+kliknięcie zaznaczają tekst między nimi (Ctrl+C: 13 B)",
        sk and sk.group(1) == "13", sk.group(0) if sk else "brak")
# 0.5.8: a second note („Druga”) — the list keeps both, the last changed on top
u_n = czekaj(r"K1-NOTATKI: układ: nowa (\d+),(\d+); lista od (\d+),(\d+) co (\d+)")
if u_n:
    klik(nx + int(u_n.group(1)), ny + int(u_n.group(2)))
    sprawdz("Notatki: „Nowa notatka” dodaje drugą", czekaj(r"K1-NOTATKI: nowa notatka \(notatek: 2\)"))
    pisz("shift-d", "r", "u", "g", "a")
    sprawdz("Notatki: druga notatka zapisana (5 znaków)", czekaj(r"K1-NOTATKI: zapisano notatkę \(5 znaków\)"))
    zrzut("3-notatki-dwie")
# przeciąganie okna za pasek tytułu
idz(nx + 200, ny + 20); przycisk(True)
idz(nx + 320, ny + 80); przycisk(False)
sprawdz("okno przeciągnięte za pasek tytułu", czekaj(rf"K1-EKRAN: okno {nid} przesunięte do {nx + 120},{ny + 60}"))

# Zegar z dolnego paska
klik(ax, ay)
z = czekaj(r"K1-EKRAN: okno (\d+) \(zegar\) (\d+)x(\d+) w (\d+),(\d+)")
sprawdz("Zegar: uruchomiony z dolnego paska", z)
if z and drugi:
    sprawdz("Zegar: drugi zegar po ponownym otwarciu pokazuje miasto ze skarbca",
            czekaj(rf"K1-ZEGAR: drugi zegar: {re.escape(drugi.group(1))} \(ze skarbca\)"),
            ostatni(r"K1-ZEGAR: drugi zegar: .*"))
if z:
    zx, zy = int(z.group(4)), int(z.group(5))
    w, h, px = zrzut("4-zegar", gdy=lambda w, h, px: akcent(px(zx + 140, zy + 172)))
    sprawdz("zrzut: tarcza zegara (środek w kolorze akcentu)", akcent(px(zx + 140, zy + 172)), str(px(zx + 140, zy + 172)))

# Ustawienia: ciemny motyw i inna tapeta
klik(ax + 2 * krok, ay)
u = czekaj(r"K1-EKRAN: okno (\d+) \(ustawienia\) (\d+)x(\d+) w (\d+),(\d+)")
l = czekaj(r"przyciski od (\d+),(\d+) \(szer\. (\d+), wys\. (\d+)\); tapety od (\d+),(\d+) co (\d+)")
sprawdz("Ustawienia: uruchomione z dolnego paska", u and l)


def ust_przegladarka(ciemny_):
    """Ustawienia → Przeglądarka (0.31.0): a tab per session, under it the chosen session's settings, a row each — the
    controls one under another, inside the window, none over the next one; then back to Wygląd."""
    n_ = q.ile(r"K1-USTAWIENIA: przeglądarka: sesje")
    q.klik_w("Ustawienia", "Przeglądarka", "zakladka")  # 0.10.2 step 2: the section by its name
    l_ = czekaj(r"K1-USTAWIENIA: przeglądarka: sesje (\d+) \(.*?\): (.*)", od=n_, czas=30)
    motyw_ = "ciemny" if ciemny_ else "jasny"

    def sterowanie(nr):
        """The controls of session nr from top to bottom, or [] when one is missing."""
        e_ = [q.element("Ustawienia", n) for n in ("Zmień nazwę", "Pamięta", f"Szybka grafika {nr}", f"Mikrofon {nr}",
                                                   f"Pobrane {nr}", "Wyczyść dane…")]
        return e_ if all(e_) else []

    okno_ = q.czekaj_na_element("Ustawienia", czas=20)
    zakl = [q.czekaj_na_element("Ustawienia", f"Sesja {nr}", "zakladka", czas=20) for nr in (2, 3, 4)]
    q.czekaj_na(lambda: sterowanie(2), czas=20)
    st_ = sterowanie(2)
    sprawdz(f"Ustawienia → Przeglądarka ({motyw_} motyw): trzy zakładki sesji, wybrana Ogólna, jej ustawienia jedno pod "
            "drugim i w oknie",
            all(zakl) and [z["stan"] & 1 for z in zakl] == [1, 0, 0] and len(st_) == 6 and
            all(st_[i + 1]["y"] >= st_[i]["y"] + st_[i]["h"] + 8 for i in range(5)) and okno_ is not None and
            st_[5]["y"] + st_[5]["h"] <= okno_["y"] + okno_["h"] - 40, f"{zakl} {st_}"[:400])
    zrzut(f"5c-przegladarka-{motyw_}")
    # 0.10.9 step 2 (ADR 0049): QEMU has no Intel card — Ustawienia hear that the computer does not decode films with its
    # card (state 1 = K1_FILMY_KARTA_BRAK; nadzorca knows it at once, without a decoder)
    sprawdz("Ustawienia → Przeglądarka: bez karty Intela stan „nie rozpakowuje filmów kartą graficzną” (w logu)",
            l_ is not None and "karta a filmy: stan 1," in l_.group(0), l_.group(0)[:200] if l_ else "brak linii")
    # 0.10.9 step 5 (ADR 0049 pkt 7): no fast graphics (state 1 = K1_POSR_KARTA_BRAK)
    sprawdz("Ustawienia → Przeglądarka: bez karty Intela „nie obsługuje szybkiej grafiki”",
            l_ is not None and "szybka grafika: stan 1," in l_.group(0), l_.group(0)[:240] if l_ else "brak linii")
    # 0.10.9 step 6 (D5, D9 „A”): the switch „Szybka grafika” of each session — Ogólna (zone 2) on by default, Bank
    # (3) and Prywatna (4) off; muted here (no Intel card), so a click changes nothing
    g_ = dict(re.findall(r"(\d) \w+, grafika (\d)", l_.group(2))) if l_ else {}
    sprawdz("Ustawienia → Przeglądarka: przełącznik „Szybka grafika” każdej sesji — domyślnie tylko Ogólna",
            g_ == {"2": "1", "3": "0", "4": "0"}, str(g_))
    q.klik_w("Ustawienia", "Sesja 3", "zakladka")
    sprawdz("zakładka „Bank” pokazuje ustawienia tej sesji, bez ustawień Ogólnej",
            q.czekaj(r"K1-USTAWIENIA: przeglądarka: zakładka sesji 3", czas=20) and
            q.czekaj_na(lambda: sterowanie(3) and q.element("Ustawienia", "Mikrofon 2") is None, czas=20))
    q.klik_w("Ustawienia", "Szybka grafika 3", "przycisk", wyciszony=True)
    sprawdz("NEGATYWNY: wyciszony przełącznik (karta nie obsługuje szybkiej grafiki) — kliknięcie nic nie zmienia",
            q.cisza(r"K1-USTAWIENIA: przeglądarka: sesja 3 — szybka grafika", 5) and
            q.cisza(r"K1-NADZORCA: strefa 3: szybka grafika", 2))
    q.klik_w("Ustawienia", "Sesja 2", "zakladka")
    q.klik_w("Ustawienia", "Wygląd", "zakladka")


# 0.10.5 step 6 (the owner's D11: sketch A): Alt+Tab — ekran gives Tab with Alt held to the shell, which shows the window
# switcher (the most recently used first) and the window chosen when Alt goes up. Three windows now: Ustawienia (the
# focus), Zegar, Notatki.
def fokus(nazwa):
    """`nazwa`'s window has the focus in the screen's description (waits for it)."""
    return q.czekaj_na(lambda: ((q.element(nazwa) or {}).get("stan", 0) & 4) != 0, czas=30)


def przelacznik(tabow, nazwa_zrzutu=None, shift=False):
    """Alt held, Tab `tabow` times (with Shift: back): the switcher's tiles {name: element}, the one chosen (a screenshot
    `nazwa_zrzutu` with its accent outline); Alt stays held — the caller lets it go (or presses Esc first)."""
    n_ = q.ile(r"K1-GUI: przełącznik okien: ")
    zd = [("alt", 1)] + ([("shift", 1)] if shift else []) + [z for _ in range(tabow) for z in (("tab", 1), ("tab", 0))]
    q.klawisze(*(zd + ([("shift", 0)] if shift else [])))
    czekaj(r"K1-GUI: przełącznik okien: ", od=n_ + tabow - 1, czas=20)
    # the tiles as gui logged them when it opened: the screen's description can still name the tiles of the switcher
    # shown before (the same panel, its next frame not described yet) — wait for one that agrees (CI, PR Kons-OS#204)
    lg = list(re.finditer(r"K1-GUI: przełącznik okien: (.*) \(wybrane: [^)]*\)", tekst()))
    nazwy = [t.strip() for t in re.findall(r"([^;]+?) \d+,\d+", lg[-1].group(1))] if lg else None
    kafelki = lambda: [e["nazwa"] for e in (q.element("Przełącznik okien") or {"elementy": []})["elementy"]
                       if e["rodzaj"] == "kafelek"]
    q.czekaj_na(lambda: nazwy is None or kafelki() == nazwy, czas=20)
    p_ = q.czekaj_na_element("Przełącznik okien", czas=20)
    kaf = {e["nazwa"]: e for e in (p_ or {"elementy": []})["elementy"] if e["rodzaj"] == "kafelek"}
    # the one chosen as gui logged it last: the description can still show the frame before the last Tab (CI, PR #96:
    # description 61 with Zegar, gui already "wybrane Notatki") — wait for the one that agrees, as with the tiles
    wl = list(re.finditer(r"K1-GUI: przełącznik okien: (?:.* \(wybrane: ([^)]*)\)|wybrane (.+))$", tekst(), re.M))
    w_log = (wl[-1].group(1) or wl[-1].group(2)).strip() if wl else None
    wybrane_ = lambda: [e["nazwa"] for e in (q.element("Przełącznik okien") or {"elementy": []})["elementy"]
                        if e["stan"] & 1]
    wyb = q.czekaj_na(lambda: wybrane_() and (w_log is None or wybrane_() == [w_log]), czas=10)
    wybrane = wybrane_()
    if nazwa_zrzutu and wybrane:
        e = kaf[wybrane[0]]
        obrys = lambda px: akcent(px(e["x"] + 1, e["y"] + e["h"] // 2))
        w, h, px = zrzut(nazwa_zrzutu, gdy=lambda w, h, px: obrys(px))
        sprawdz(f"zrzut: przełącznik okien, wybrany kafelek z obwódką w kolorze akcentu ({nazwa_zrzutu})", obrys(px),
                str(px(e["x"] + 1, e["y"] + e["h"] // 2)))
    return kaf, (wybrane[0] if wyb and wybrane else None)


def pusc_alt():
    q.klawisze(("alt", 0))


if u and l:
    sprawdz("Ustawienia mają fokus (trzy okna: Ustawienia, Zegar, Notatki)", fokus("Ustawienia"))
    kaf, wyb = przelacznik(2, "4b-alt-tab")
    sprawdz("Alt+Tab, Tab: przełącznik okien z kafelkami od ostatnio używanego, wybrane trzecie (Notatki)",
            list(kaf) == ["Ustawienia", "Zegar", "Notatki"] and wyb == "Notatki",
            f"{list(kaf)}, wybrane {wyb} | {ostatni(r'K1-GUI: przełącznik okien: .*')}")
    n_ = q.ile(r"K1-GUI: przełącznik okien: wybrane Zegar")  # `od`: earlier matches of the same pattern
    q.klawisze(("shift", 1), ("tab", 1), ("tab", 0), ("shift", 0))
    sprawdz("Shift+Tab: wybór wstecz (Zegar)", czekaj(r"K1-GUI: przełącznik okien: wybrane Zegar", od=n_, czas=20))
    q.klawisze(("esc", 1), ("esc", 0))
    pusc_alt()
    sprawdz("Esc: przełącznik znika, fokus bez zmian (Ustawienia)",
            czekaj(r"K1-GUI: przełącznik okien: Anuluj", czas=20) and
            q.czekaj_na(lambda: q.element("Przełącznik okien") is None, czas=20) and fokus("Ustawienia") and
            "pokazuję" not in ostatni(r"K1-GUI: przełącznik okien: .*"))
    n_ = q.ile(r"K1-GUI: przełącznik okien: pokazuję Zegar")
    pisz("alt-tab")  # a quick Alt+Tab: the window used just before
    sprawdz("szybkie Alt+Tab: okno używane przed chwilą (Zegar) na wierzchu z fokusem",
            czekaj(r"K1-GUI: przełącznik okien: pokazuję Zegar", od=n_, czas=20) and fokus("Zegar"))
    zo_ = re.findall(r"K1-EKRAN: okno (\d+) \(zegar\)", tekst())
    q.klik_w("Pasek", "Zegar", "ikona")  # the active application's icon: minimised
    sprawdz("Zegar zminimalizowany z paska", zo_ and czekaj(rf"K1-EKRAN: okno {zo_[-1]} zminimalizowane", czas=20))
    n_ = q.ile(r"K1-GUI: przełącznik okien: pokazuję Zegar")
    kaf, wyb = przelacznik(1)
    pusc_alt()
    sprawdz("Alt+Tab do zminimalizowanego okna: wraca (Zegar przywrócony, z fokusem)",
            wyb == "Zegar" and czekaj(r"K1-GUI: przełącznik okien: pokazuję Zegar", od=n_, czas=20) and
            zo_ and czekaj(rf"K1-EKRAN: okno {zo_[-1]} przywrócone", czas=20) and fokus("Zegar"), str(list(kaf)))
    n_ = q.ile(r"K1-GUI: przełącznik okien: pokazuję Ustawienia")
    pisz("alt-tab")
    sprawdz("szybkie Alt+Tab z powrotem: Ustawienia z fokusem (ich okno dalej w tym samym miejscu)",
            czekaj(r"K1-GUI: przełącznik okien: pokazuję Ustawienia", od=n_, czas=20) and fokus("Ustawienia"))
    sprawdz("ekran oddaje Tab z Alt powłoce (log ekranu), nic nie odrzucone",
            "K1-EKRAN: Alt+Tab: przełączanie okien w powłoce" in tekst() and "odrzucono" not in tekst())
if u and l:
    uid_, ux, uy = int(u.group(1)), int(u.group(4)), int(u.group(5))
    bx, by, bw, bh, tx, ty, tk = (int(l.group(i)) for i in range(1, 8))
    ust_przegladarka(False)
    q.klik_w("Ustawienia", "Ciemny", "zakladka")  # the theme's segment by its label
    sprawdz("ciemny motyw: ekran przyjmuje ustawienie tylko od Ustawień", czekaj(r"K1-EKRAN: ustawienie 1=1"))
    w, h, px = zrzut("5-ciemny", gdy=lambda w, h, px: ciemny(px(ux + 600, uy + 400)))
    sprawdz("zrzut: okno Ustawień w ciemnym motywie", ciemny(px(ux + 600, uy + 400)), str(px(ux + 600, uy + 400)))
    zx_, zy_ = ikony["Zegar"]  # 0.7.5: the tiles follow the theme too (the owner's wish)
    w, h, px = zrzut("5b-ciemne-ikony", gdy=lambda w, h, px: ciemny(px(zx_ - 20, zy_)))
    sprawdz("zrzut: kafelki ikon w ciemnym motywie", ciemny(px(zx_ - 20, zy_)), str(px(zx_ - 20, zy_)))
    kaf, wyb = przelacznik(1, "5c-alt-tab-ciemny")  # 0.10.5 step 6: the switcher in the dark theme, then Esc
    q.klawisze(("esc", 1), ("esc", 0))
    pusc_alt()
    sprawdz("ciemny motyw: przełącznik okien (Esc — fokus zostaje w Ustawieniach)",
            wyb == "Zegar" and czekaj(r"K1-GUI: przełącznik okien: Anuluj", od=1, czas=20) and fokus("Ustawienia"),
            f"{list(kaf)}, wybrane {wyb}")
    q.klik_w("Ustawienia", "Zmierzch", "kafelek")  # 0.10.7 step 2 (T3): the wallpaper's card by its name
    sprawdz("tapeta „Zmierzch” ustawiona", czekaj(r"K1-EKRAN: tapeta 1 "))
    w, h, px = zrzut("6-tapeta", gdy=lambda w, h, px: px(12, H - 12)[2] > px(12, H - 12)[0])
    c = px(12, H - 12)
    sprawdz("zrzut: nowa tapeta (fiolet/niebieski w rogu)", c[2] > c[0], str(c))
    ust_przegladarka(True)
    # Ustawienia → Zasilanie (ADR 0096, #123): no battery in QEMU — the plan and the graphics cards, no "Stan"
    q.klik_w("Ustawienia", "Zasilanie", "zakladka")
    sprawdz("Ustawienia → Zasilanie: plan automatyczny, bez baterii w mocy „Zrównoważony”, karta graficzna QEMU znana",
            czekaj(r"K1-USTAWIENIA: zasilanie: plan 0, w mocy 2, usypianie drugiej karty 0, kart 1, ", czas=30) and
            q.czekaj_na_element("Ustawienia", "Plan zasilania", "pole", czas=20) and
            q.element("Ustawienia", "Druga karta graficzna", "pole") is None)
    e = q.wybierz_z_listy("Ustawienia", "Plan zasilania", "Oszczędzanie energii")
    sprawdz("plan „Oszczędzanie energii”: nadzorca go ustawia, okna stref dostają najwyżej 60 klatek na sekundę, "
            "Ustawienia pokazują plan w mocy",
            e and czekaj(r"K1-NADZORCA: energia: plan oszczędzanie energii → oszczędzanie energii \(wybór w Ustawieniach\)",
                         czas=30) and
            czekaj(r"K1-EKRAN: okna stref: najwyżej 60 klatek na sekundę \(plan zasilania\)", czas=30) and
            czekaj(r"K1-USTAWIENIA: zasilanie: plan 1, w mocy 1, ", czas=30))
    q.zrzut_okna("zasilanie", "Ustawienia")
    # Ustawienia → Data i czas (0.32.12): choose Rio de Janeiro (6); verified again after reboot in „ponownie”
    q.klik_w("Ustawienia", "Data i czas", "zakladka")
    sprawdz("Ustawienia → Data i czas: domyślna strefa to Warszawa (0)",
            czekaj(r"K1-USTAWIENIA: strefa czasowa: warszawa \(0\)", czas=30) and
            q.czekaj_na_element("Ustawienia", "Strefa czasowa", "pole", czas=20))
    e = q.wybierz_z_listy("Ustawienia", "Strefa czasowa", "Rio de Janeiro", zabkow=20)
    sprawdz("strefa czasowa „Rio de Janeiro”: Ustawienia i ekran przyjmują wybór (6)",
            e and czekaj(r"K1-USTAWIENIA: strefa czasowa: rio \(6\)", czas=30) and
            czekaj(r"K1-EKRAN: ustawienie \d+=6\n", czas=30))
    q.zrzut_okna("czas-strefa", "Ustawienia")
    # Ustawienia → Ekran (0.21.0 step 8): the resolution and the interface scale, each from a dropdown list
    q.klik_w("Ustawienia", "Ekran", "zakladka")
    tr = czekaj(r"tryby ekranu: ([\dx ]+) \(wiersze listy")
    sprawdz("Ustawienia → Ekran: lista rozdzielczości od ekranu", tr and len(tr.group(1).split()) >= 2,
            tr.group(1) if tr else "brak")
    sk = czekaj(r"K1-USTAWIENIA: skala: wybrana 0 \(0 = automatycznie\), automatyczna (\d+) %, obowiązuje (\d+) %")
    sprawdz("skala automatyczna włączona: ekran QEMU ma ok. 100 ppi — 100 %", sk and sk.groups() == ("100", "100"),
            sk.group(0) if sk else "brak")
    q.zrzut_okna("ekran-100", "Ustawienia")
    # 0.25.12: the refresh rate — the largest one by default (also when the monitor prefers a slower one); another chosen
    ho = czekaj(r"K1-USTAWIENIA: odświeżanie: wybrane 0 \(0 = największe\), do wyboru:((?: \d+)+)", czas=30)
    hz = [int(v) for v in ho.group(1).split()] if ho else []
    teraz = re.findall(r"K1-EKRAN: tryb \d+x\d+ @ (\d+) Hz", tekst())
    sprawdz("Ustawienia → Ekran: lista odświeżania od ekranu, domyślnie największe — takie jest teraz",
            hz and hz == sorted(set(hz), reverse=True) and teraz and int(teraz[-1]) == hz[0], f"{hz}, teraz {teraz[-1:]}")
    if len(hz) > 1:
        e = q.wybierz_z_listy("Ustawienia", "Odświeżanie", f"{hz[-1]} Hz")
        sprawdz(f"odświeżanie {hz[-1]} Hz: ekran przełącza tryb w tej samej rozdzielczości",
                e and czekaj(rf"K1-EKRAN: tryb {W}x{H} @ {hz[-1]} Hz \(zmiana", czas=60))
        q.czekaj_na_element("Ustawienia", "Odświeżanie", "pole", czas=30)
        q.zrzut_okna("ekran-odswiezanie", "Ustawienia")
    # 125 %: W x H at 125 % is 1024 x 640 px of the interface or more (k1_skala_miesci) — the desktop again, bigger
    if W * 100 // 125 >= 1024 and H * 100 // 125 >= 640:
        st100 = (q.element("Pasek", "Start") or {}).get("w", 0)  # the description is in screen px
        n_ = q.ile(r"K1-GUI: pulpit gotowy")
        e = q.wybierz_z_listy("Ustawienia", "Skala", "125 %")
        sprawdz("Ustawienia → Ekran → Skala „125 %”: ekran ją ustawia, pulpit układa się od nowa",
                e and czekaj(r"K1-EKRAN: skala interfejsu: 125 %\n", czas=60) and
                czekaj(r"K1-GUI: pulpit gotowy", od=n_, czas=60))
        sprawdz("w 125 % przycisk Start na pasku i okno Ustawień większe o 1/4 (opis ekranu w pikselach ekranu)",
                q.czekaj_na(lambda: abs((q.element("Pasek", "Start") or {}).get("w", 0) - st100 * 125 // 100) <= 2 and
                            (q.element("Ustawienia") or {}).get("w", 0) >= 720 * 125 // 100, czas=60),
                f"Start {st100} → {(q.element('Pasek', 'Start') or {}).get('w')}, {str(q.element('Ustawienia'))[:120]}")
        sprawdz("125 %: ekran przyjął wszystkie panele powłoki (budżet pamięci powierzchni rośnie ze skalą)",
                "odrzucono komunikat (powłoka)" not in tekst())
        zrzut("7-skala-125")
        q.zrzut_okna("ekran-125", "Ustawienia")
    if tr:
        lista = tr.group(1).split(); cel = "1024x768" if "1024x768" in lista and f"{W}x{H}" != "1024x768" else \
            next(t for t in lista if t != f"{W}x{H}")
        cw, ch = (int(v) for v in cel.split("x"))
        n_ = q.ile(r"K1-GUI: pulpit gotowy")
        q.wybierz_z_listy("Ustawienia", "Rozdzielczość", f"{cw} × {ch}")  # the mode by its name
        nowy = czekaj(rf"K1-EKRAN: tryb {cw}x{ch} @ \d+ Hz \(zmiana")
        g2 = czekaj(r"K1-GUI: pulpit gotowy: Start (\d+),(\d+), aplikacje od (\d+),(\d+) co (\d+)", od=n_)
        sprawdz(f"zmiana rozdzielczości {W}x{H} → {cel}: ekran przełącza tryb, pulpit układa się od nowa", nowy and g2)
        if nowy and g2:
            W, H = cw, ch
            sx, sy, ax, ay, krok = (int(g2.group(i)) for i in range(1, 6))
            w, h, px = zrzut("7-rozdzielczosc", gdy=lambda w, h, px: (w, h) == (W, H) and max(px(W - 8, 6)) < 120)
            sprawdz(f"zrzut: obraz {w}x{h} = {cel}, górny pasek na całą szerokość", (w, h) == (W, H)
                    and max(px(W - 8, 6)) < 120, f"{w}x{h} {px(W - 8, 6)}")
        if nowy and W * 100 // 125 < 1024:  # 125 % has no room on 1024 x 768: back to 100 %, the step muted
            sprawdz(f"wybrane 125 % nie mieści się na {W}x{H}: obowiązuje 100 %",
                    czekaj(rf"K1-EKRAN: skala interfejsu: 100 % \(wybrana 125 % nie mieści się na ekranie {W}x{H}\)",
                           czas=30))
            # the window again at 100 % first: the description from before (125 %) would put the field elsewhere
            q.czekaj_na(lambda: (q.element("Ustawienia") or {}).get("w") == 720, czas=60)
            q.klik_w("Ustawienia", "Skala", "pole")
            w125 = q.czekaj_na_element("Ustawienia", "125 %", "wiersz", czas=20)
            sprawdz("lista „Skala”: „125 %” wyszarzona (za duża dla ekranu)", w125 and w125["stan"] & q.NIEDOSTEPNY,
                    str(w125))
            q.zrzut_okna("ekran-lista-skali", "Ustawienia")
            n_ = q.ile(r"K1-EKRAN: ustawienie \d+=0\n")
            q.wybierz_z_listy("Ustawienia", "Skala", "Automatycznie (100 %)")
            sprawdz("z powrotem „Automatycznie” (zapis ze skalą automatyczną: przebieg „ponownie”)",
                    czekaj(r"K1-EKRAN: ustawienie \d+=0\n", od=n_, czas=30))
    klik(ax + 2 * krok, ay)
    sprawdz("kliknięcie aktywnej aplikacji na pasku minimalizuje okno", czekaj(rf"K1-EKRAN: okno {uid_} zminimalizowane"))

# Zasoby: wykresy z danymi od nadzorcy
klik(ax + 3 * krok, ay)
zs = czekaj(r"K1-EKRAN: okno (\d+) \(zasoby\) (\d+)x(\d+) w (\d+),(\d+)")
dane = czekaj(r"K1-ZASOBY: dane od nadzorcy: procesor (\d+)‰, pamięć (\d+) z (\d+) MiB, (\d+) CPU")
sprawdz("Zasoby: uruchomione z dolnego paska, dane od nadzorcy (procesor, pamięć)", zs and dane and int(dane.group(3)) > 100,
        dane.group(0) if dane else "brak danych")
sprawdz("Zasoby: wiersz baterii (QEMU bez baterii: zasilanie z sieci)",
        czekaj(r"K1-ZASOBY: bateria: Brak baterii, zasilanie z sieci", czas=10))
# 0.24.1: which devices — numbers from nadzorca (this machine has no network card, -nic none), names in Zasoby;
# 0.24.2: every graphics card (QEMU: one — its standard VGA, named from K1_MODELE)
ur = czekaj(r"K1-ZASOBY: urządzenia: sieć ([0-9a-f]{4}):([0-9a-f]{4}) \((\d)\)", czas=10)
kz = czekaj(r"K1-ZASOBY: karta 0 z (\d): ([0-9a-f]{4}):([0-9a-f]{4}) rew\. [0-9a-f]{2} — (.+)", czas=10)
sprawdz("Zasoby: urządzenia od nadzorcy (jedna karta graficzna QEMU z nazwą, bez karty sieciowej)",
        ur and ur.group(1) == "0000" and ur.group(2) == "0000" and ur.group(3) == "0" and kz and kz.group(1) == "1"
        and kz.group(2) == "1234" and kz.group(4) == "QEMU Standard VGA",
        f"{ur.group(0) if ur else 'brak sieci'}; {kz.group(0) if kz else 'brak karty'}")
if zs:
    # 0.24.0: a badge per resource — the panel "Pamięć": its chart, a line in the accent colour (the dark theme), a sample a
    # second; about 7 samples are ≈ 50 px at the right edge — every column counts, the line is flat and thin
    n_ = q.ile(r"K1-ZASOBY: plakietka: Pamięć\n")
    q.klik_w("Zasoby", "Pamięć", "zakladka")
    wp = czekaj(r"K1-ZASOBY: plakietka: Pamięć\n", od=n_, czas=20) and q.czekaj_na_element("Zasoby", "Wykres pamięci", czas=20)
    sprawdz("Zasoby → plakietka „Pamięć”: panel z wykresem pamięci", wp, str(wp))
    if wp:
        wx, wy, ww, wh = wp["x"], wp["y"], wp["w"], wp["h"]
        linia_w = lambda px: sum(1 for x in range(wx + 8, wx + ww - 8) for y in range(wy + 2, wy + wh - 2) if akcent(px(x, y)))
        w, h, px = zrzut("8-zasoby", gdy=lambda w, h, px: linia_w(px) >= 30, czas=60)
        linia = linia_w(px)
        sprawdz("zrzut: wykres pamięci w oknie Zasobów", linia >= 30, f"pikseli linii: {linia}")
    # the badge "Sieć": numbers from nadzorca (QEMU's user network: a cable, its speed from the driver or unknown)
    n_ = q.ile(r"K1-ZASOBY: plakietka: Sieć\n")
    q.klik_w("Zasoby", "Sieć", "zakladka")
    sprawdz("Zasoby → plakietka „Sieć”: przełączona, dane od nadzorcy",
            czekaj(r"K1-ZASOBY: plakietka: Sieć\n", od=n_, czas=20)
            and czekaj(r"K1-ZASOBY: sieć: pobieranie \d+ KiB/s, wysyłanie \d+ KiB/s, łącze -?\d+ Mb/s \((kabel|Wi-Fi|brak)\)",
                       czas=10)
            and q.czekaj_na_element("Zasoby", "Wykres sieci", czas=20))
    zrzut("8-zasoby-siec")
    # 0.10.10 step 2: "Karta graficzna" — QEMU has no i915 or amdgpu card (0.14.8 step 3) and no RAPL: everything "unknown";
    # 0.24.2: one card — one badge, its old name, no second
    n_ = q.ile(r"K1-ZASOBY: plakietka: Karta graficzna\n")
    q.klik_w("Zasoby", "Karta graficzna", "zakladka")
    sprawdz("Zasoby → „Karta graficzna”: plakietka przełączona, dane od nadzorcy (QEMU: karta i moc nieznane)",
            czekaj(r"K1-ZASOBY: plakietka: Karta graficzna\n", od=n_, czas=20)
            and czekaj(r"K1-ZASOBY: karta 0: obciążenie -1‰, taktowanie -1 z -1 MHz, moc karty -1 mW, laptop -1 mW", czas=10)
            and czekaj(r"K1-NADZORCA: zasoby: karta graficzna 0 — card\d+ 1234:1111 rew\. [0-9a-f]{2}\n", czas=10)
            and czekaj(r"K1-NADZORCA: zasoby: kart graficznych 1; pobór mocy karty: nieznany", czas=10))
    zrzut("8-zasoby-karta")
    sprawdz("NEGATYWNY: bez baterii w QEMU nie ma plakietki „Bateria”", q.element("Zasoby", "Bateria", "zakladka") is None)
    sprawdz("NEGATYWNY: z jedną kartą graficzną nie ma plakietki „Karta graficzna 2”",
            q.element("Zasoby", "Karta graficzna 2", "zakladka") is None)

# 0.7.1: Kalkulator z dolnego paska (piąta ikona): klawiatura, mysz, dzielenie przez zero
klik(ax + 4 * krok, ay)
ko = czekaj(r"K1-EKRAN: okno (\d+) \(kalkulator\) (\d+)x(\d+) w (\d+),(\d+)", czas=30)
ku = czekaj(r"K1-KALKULATOR: układ: 7 (\d+),(\d+) co (\d+) w poziomie, (\d+) w pionie", czas=30)
sprawdz("Kalkulator: uruchomiony z dolnego paska", ko and ku)
if ko and ku:
    kx, ky = int(ko.group(4)) + int(ku.group(1)), int(ko.group(5)) + int(ku.group(2))
    dx, dy = int(ku.group(3)), int(ku.group(4))
    pisz("1", "2", "kp_add", "7", "kp_multiply", "3", "ret")  # od lewej do prawej: (12 + 7) × 3
    sprawdz("Kalkulator z klawiatury: 12 + 7 × 3 = 57", czekaj(r"K1-KALKULATOR: klawisz = → 57\n", czas=20))
    klik(kx, ky - dy)                            # C
    klik(kx, ky + 2 * dy)                        # 1
    klik(kx + 3 * dx, ky + 2 * dy)               # +
    klik(kx + dx, ky + 3 * dy)                   # 0 (zero: middle of the last row)
    klik(kx + 2 * dx, ky + 3 * dy)               # ,
    klik(kx + dx, ky + 2 * dy)                   # 2
    klik(kx + 3 * dx, ky + 3 * dy)               # =
    sprawdz("Kalkulator myszą: C, 1 + 0,2 = 1,2", czekaj(r"K1-KALKULATOR: klawisz = → 1,2\n", czas=20))
    zrzut("9-kalkulator")
    pisz("5", "kp_divide", "0", "ret")
    sprawdz("Kalkulator: dzielenie przez zero → komunikat, nie awaria",
            czekaj(r"K1-KALKULATOR: klawisz = → Nie można dzielić przez zero", czas=20))

# 0.11.8 step 2 (D3: A "Spokojny"): the network and the sound in one pill on the top bar; the popover "Dźwięk" stands
# under its icon, a second click and the Start menu close it
dz = q.czekaj_na_element("Pasek górny", "Dźwięk", "przycisk", czas=20)
sprawdz("(0.11.8) górny pasek: sieć i dźwięk w opisie ekranu („Sieć”, „Dźwięk”)",
        dz and q.element("Pasek górny", "Sieć") is not None, str(q.element("Pasek górny")))
if dz:
    n_ok = q.ile(r"K1-GUI: okienko paska: ")
    q.klik(*q.srodek(dz))
    ok_ = czekaj(r"K1-GUI: okienko paska: Dźwięk w (\d+),(\d+) \((\d+)x(\d+)\)", od=n_ok, czas=20)
    sz = int(ok_.group(3)) if ok_ else 0
    oczek = min(max(q.srodek(dz)[0] - sz // 2, 8), W - 8 - sz)  # under the icon, inside the screen
    sprawdz("(0.11.8) kliknięcie „Dźwięk” otwiera okienko pod ikoną (przy prawej krawędzi — przesunięte, by się zmieściło)",
            ok_ and abs(int(ok_.group(1)) - oczek) <= 2 and
            q.czekaj_na(lambda: (q.element("Pasek górny", "Dźwięk") or {}).get("stan", 0) & 1, czas=10),
            (ok_.group(0) if ok_ else "") + f"; oczekiwane x {oczek}")
    zrzut("9b-okienko-dzwieku", gdy=lambda w, h, px: True)
    # 0.12.0 step 1 (ADR 0054): this machine has no sound card — the service says so, the popover too (no controls)
    sprawdz("(0.12.0) bez karty dźwiękowej: usługa dźwięku i okienko mówią „brak karty”, bez suwaka i próby",
            czekaj(r"K1-DZWIEK: komputer nie ma karty dźwiękowej", czas=30) and
            czekaj(r"K1-GUI: dźwięk: karta 1,", czas=10) and q.element("Okienko paska", "Odtwórz próbę") is None
            and q.element("Okienko paska", "Głośność") is None)
    q.klik(*q.srodek(dz))
    sprawdz("(0.11.8) drugie kliknięcie zamyka okienko", q.czekaj_na(lambda: q.element("Okienko paska") is None, czas=10))
    q.klik(*q.srodek(dz))
    q.czekaj_na_element("Okienko paska", czas=10)
    otworz_start()
    sprawdz("(0.11.8) menu Start zamyka okienko paska", q.czekaj_na(lambda: q.element("Okienko paska") is None, czas=10))
    q.klik(*na_pasku("Start"))  # closes the menu again
    q.czekaj_na(lambda: q.element("Menu Start") is None, czas=10)

tx_ = tekst()
sprawdz("brak 'Kernel panic', błędów, zablokowanych wywołań i odrzuconych komunikatów",
        "Kernel panic" not in tx_ and "BŁĄD" not in tx_ and "zabronione wywołanie" not in tx_ and "odrzucono" not in tx_)
# Start → Wyłącz: kontrolowane wyłączenie
otworz_start()
q.klik_w("Menu Start", "Wyłącz", "przycisk")
sprawdz("Start → Wyłącz: system się wyłącza", czekaj(r"K1: wyłączanie zasilania") and czekaj(r"reboot: Power down"))
t_ = tekst()  # 0.10.7 step 6: the screen "Wyłączanie" asked for at once — before init
sprawdz("Start → Wyłącz: prośba o ekran „Wyłączanie” przed wyłączeniem zasilania",
        0 <= t_.find("K1-NADZORCA: ekran wyłączania: prośba wysłana do ekranu") < t_.find("K1: wyłączanie zasilania"))
# 0.10.9 (the owner's report of 2026-11-19: no dots on the X230): without a zone nadzorca used to hand over to init at
# once and ekran was stopped before it drew the screen; now ekran shows it, then nadzorca waits one round of the dots
sprawdz("Start → Wyłącz bez strefy: ekran pokazał „Wyłączanie”, dopiero potem reszta K1 się wyłącza",
        0 <= t_.find("K1-EKRAN: ekran wyłączania: wyłączanie") < t_.find("K1-NADZORCA: ekran wyłączania pokazany — wyłączam resztę")
        < t_.find("K1: wyłączanie zasilania"))
q.koniec(wylacz=False)
PY

echo "[k1] test M4: pulpit i aplikacje (obraz testowy z opisem ekranu; ponowny start, hasło, ISO — obraz produkcyjny)"
# A data disk (GPT, empty partition „K1-DANE”) — the desktop run changes settings and writes a
# note, powers off; the second run with the same disk must get them back.
DANE=$TESTY/m4-dane.img
dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
DYSK_DANYCH="-drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0"
CZAS_ZW=$CZAS; CZAS=$((CZAS * 3))  # 0.7.5: the longest scenario (the desktop steps) — 3x the time (0.21.5: 2x)
# 0.10.2 step 2 (ADR 0045): the desktop run on the test image — its test program (disk "k1-test-opis") logs the screen's
# description and the script clicks by names (testy/qemu/k1qemu.py: q.ekran(), q.klik_w()); the other runs: production
ZNAK=$TESTY/m4-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
ZNAK_OPISU="-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e"
uruchom pulpit --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$DYSK_DANYCH $ZNAK_OPISU"
sprawdz pulpit
CZAS=$CZAS_ZW
python3 -I - "$DANE" <<'PY' || r=1
import sys
d = open(sys.argv[1], "rb").read()
jawne = [t for t in ("Zażółć".encode(), b"K1U1", b"K1U2", b"K1U3", b"K1U4", b"K1U5") if t in d]
ok = b"K1SKARB1" in d and not jawne
print(f"  [{'OK' if ok else 'BŁĄD'}]    dysk danych: magazyn K1 zapisany, notatka i ustawienia zaszyfrowane (brak jawnego tekstu)"
      + ("" if ok else f" — jawne: {jawne}, nagłówek: {b'K1SKARB1' in d}"))
sys.exit(0 if ok else 1)
PY
echo "[k1] test M5d: ponowne uruchomienie z tym samym dyskiem danych"
uruchom ponownie --qemu "$DYSK_DANYCH"
sprawdz ponownie
echo "[k1] test M5e: start z hasłem — ekran hasła, złe i dobre hasło, pulpit z ustawieniami"
uruchom haslo --qemu "$DYSK_DANYCH"
sprawdz haslo
if [ -f "$ISO" ]; then
    # the start from the ISO through UEFI (OVMF) is checked by test-m5f ("0-z-iso"): the same image, one start
    echo "[k1] test M4: start z obrazu ISO — BIOS (SeaBIOS, VESA), grafika z firmware (simpledrm)"
    uruchom iso-bios --iso "$ISO" --vga virtio
    sprawdz iso-bios
else
    echo "  [BŁĄD]  brak obrazu ISO $ISO (scripts/zbuduj-iso.sh)"; r=1
fi
if [ $r -eq 0 ]; then info "M4: wszystko zaliczone (zrzuty: $TESTY/m4-*.png)"; else echo "[k1] M4: BŁĄD (logi: $TESTY/m4-*.log)"; fi
exit $r
