#!/bin/sh
# Test 0.28.0 (#114, ADR 0100–0102; powtarzalny): EKRAN POWITALNY przy starcie z pendrive'a, z Instalatorem w środku.
# Kopia testowa pokazuje go tylko z dyskiem-znakiem „k1-test-powitanie” (inne testy klikają pulpit od razu).
#   1. „ekran” (obraz testowy, magazyn na dysku): pierwszy start — sam ekran powitalny: bez pasków, klawisz Windows nic nie
#      otwiera; myszą „English”, klawiaturą ciemny motyw (strzałka, Enter); „Twój komputer”; „Zainstaluj K1” → okno Instalatora dokładnie
#      w miejscu karty, bez „Minimalizuj”, tytuł go nie przesuwa; „Wróć” → znów wybór; „Używaj z pendrive'a” → komunikat
#      o Instalatorze → pulpit z paskami, po angielsku i ciemny.
#   2. „drugi” (ten sam magazyn): NEGATYWNY — pendrive już używany: od razu pulpit, w zapisanym języku.
#   3. „instaluj” (obraz USB przez UEFI, pusty dysk SATA 4 GiB): po angielsku cała instalacja w ekranie powitalnym —
#      „DELETE” zamiast „USUŃ”, w trakcie zapisu okna nie da się zamknąć; na hoście: język i motyw w grubenv dysku.
#   4. „z-dysku”: start z tego dysku — bez ekranu powitalnego, od pierwszej klatki po angielsku i ciemny.
#   5. „na-k1” (0.28.5, ADR 0106; świeży pendrive, K1 z przebiegu 3 na dysku, ta sama wersja): powitanie mimo K1 na dysku
#      — skarbiec dostaje partycję pendrive'a; „Na tym komputerze jest już K1”, zaznaczone „Użyj K1 z tego komputera”;
#      „Zainstaluj od nowa” otwiera Instalator, „Anuluj” wraca; „Otwórz K1” → sesja z magazynem na dysku, z jego językiem
#      i motywem, bez drugiego powitania.
#   6. „na-k1-drugi” (ten sam pendrive): NEGATYWNY — nie jest już świeży: od razu K1 z dysku.
#   7. „plyta” (0.31.0; obraz ISO przez UEFI, pusty dysk, jak w maszynie wirtualnej): powitanie „płyta”, dane tylko w pamięci,
#      „Zainstaluj K1” wybrane z góry (0.33.6, ADR 0136; sama instalacja z płyty: test-m5f); „Wypróbuj bez instalowania” →
#      pulpit. Karty jak w VirtualBoksie dla typu „Other” (sieć PCnet, dźwięk AC'97, bez wirtualizacji): adres z DHCP, próba
#      dźwięku w pliku WAV, a przeglądarka mówi o wyłączonej wirtualizacji.
#   8. „bez-uefi” (0.33.8; ta sama płyta przez zwykły BIOS, 512 MB — domyślna maszyna VirtualBoksa): „Twój komputer” mówi, że
#      brakuje UEFI, a Instalator zamiast listy dysków — co włączyć; NEGATYWNY: przycisku instalacji nie ma, dysk nietknięty
#      (zainstalowany tak K1 by nie wystartował: z dysku uruchamia się tylko przez UEFI, ADR 0018).
#   9. „plyta-k1” (0.33.8; płyta została w napędzie, a K1 jest już na dysku i nikt go jeszcze nie używał): „Na tym komputerze jest
#      już K1”, zaznaczone „Użyj K1 z tego komputera” → ponowne uruchomienie; „plyta-k1-po” (te same zmienne UEFI, płyta dalej
#      w napędzie, choć przedtem startowała pierwsza): K1 startuje z dysku.
# Same wybrane przebiegi przy pracy nad ekranem: K1_PRZEBIEGI="ekran drugi" scripts/test-powitanie.sh (CI — zawsze wszystkie).
# Dowody: build/testy/powitanie-*.log, zrzuty build/testy/powitanie-*.png. Wymaga: scripts/zbuduj.sh, sfdisk, mtools.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-700}
USBIMG=$K1_WYNIK/k1-$K1_WERSJA-test-usb.img
DANE=$TESTY/powitanie-dane.img ZNAK=$TESTY/powitanie-znak.img PEN=$TESTY/powitanie-pendrive.img DYSK=$TESTY/powitanie-dysk.img
export LC_ALL=C.UTF-8 MTOOLS_SKIP_CHECK=1
mkdir -p "$TESTY"; rm -f "$TESTY"/powitanie-*
[ -f "$USBIMG" ] || blad "brak obrazu USB $USBIMG (scripts/zbuduj-usb.sh)"
r=0

dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
cp --sparse=always "$USBIMG" "$PEN"
truncate -s 4G "$DYSK"

cat > "$K1_BUDOWA/powitanie.py" <<'PY'
import array, os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
tryb, log, mon, out, limit = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], float(sys.argv[5])
q = Maszyna(log, mon, out, limit, f"powitanie-{tryb}")
czekaj, sprawdz, pisz = q.czekaj, q.sprawdz, q.pisz
KARTA_W, KARTA_H = 640, 520  # PW_KARTA_W, PW_KARTA_H (src/gui/powitanie.h) = okno Instalatora
PROBA_OD_DOLU = 30  # the middle of „Odtwórz próbę” above the bottom of the window „Dźwięk” (src/gui/dzwiek.c)


def krok(nazwa, wybrane=None, od=0, czas=60):
    """The step the welcome screen says it is on (K1-GUI: powitanie: …)."""
    w = "" if wybrane is None else rf" \(wybrane {wybrane}\)"
    return czekaj(rf"K1-GUI: powitanie: {nazwa}{w}", od=od, czas=czas)


def miejsce(m, co):
    """Where the log says a card or a button is ("karta 1", "karta 2", "dalej", "wstecz")."""
    return tuple(int(v) for v in re.search(co + r" (\d+),(\d+)", m.string[m.start():].split("\n", 1)[0]).groups())


def wybrany(nazwa):
    return q.czekaj_na(lambda: ((q.element("Powitanie", nazwa) or {}).get("stan", 0) & 1) == 1, czas=20)


def instalator(miejsce_karty=True):
    """The Instalator's window: where ekran put it; with `miejsce_karty` exactly over the card."""
    o = czekaj(r"K1-EKRAN: okno (\d+) \(instalacja\) (\d+)x(\d+) w (\d+),(\d+)", czas=60)
    W, H = q.tryb_ekranu()
    ok = o and tuple(int(o.group(i)) for i in (2, 3, 4, 5)) == (KARTA_W, KARTA_H, (W - KARTA_W) // 2, (H - KARTA_H) // 2)
    return o, ok


if tryb in ("ekran", "instaluj"):
    p = czekaj(r"K1-GUI: ekran powitalny \((pendrive|płyta), dane (zostają|tylko w pamięci)\)", czas=limit * 0.5)
    sprawdz("start z pendrive'a: ekran powitalny zamiast pulpitu, dane zostają",
            p and p.groups() == ("pendrive", "zostają"), p and p.group(0) or "brak")
    if not p:
        q.koniec()
    czekaj(r"K1-WEJSCIE: gotowe", czas=60)
    m = krok("język", 1)
    sprawdz("karta na miejscu (koniec animacji): wybór języka, wybrany polski", m)
    if not m:
        q.koniec()
    q.klik(*miejsce(m, "karta 2"))
    sprawdz("„English” działa od razu: ekran i nadzorca mają nowy język",
            krok("język", 2) and czekaj(r"K1-NADZORCA: język: angielski", czas=20))
    q.zrzut("1-jezyk")

if tryb == "ekran":
    sprawdz("bez pasków i ikon pulpitu", q.element("Pasek", "Start") is None and q.element("Pulpit") is None)
    pisz("meta_l")
    sprawdz("NEGATYWNY: klawisz Windows nie otwiera menu Start", q.cisza(r"menu Start otwarte", 3))
    pisz("ret")
    sprawdz("Enter: dalej, do motywu", krok("motyw", 1) and wybrany("Jasny"))
    q.zrzut("2-motyw")
    pisz("right")
    sprawdz("strzałka: ciemny motyw działa od razu", krok("motyw", 2) and wybrany("Ciemny") and
            czekaj(r"K1-NADZORCA: język: angielski, motyw: ciemny", czas=20))
    pisz("ret")
    m = czekaj(r"K1-GUI: powitanie: ten komputer: werdykt [23], szybka grafika [1-4], karty 1, pamięć (\d+) MiB, dyski (\d+)",
               czas=90)
    # the test's computer: QEMU's card, which fast graphics does not know (1), or no virtualization (without KVM); no disk
    # inside (the only one is K1's own medium)
    sprawdz("„Twój komputer” (ADR 0111): karta i pamięć maszyny, żadnego dysku poza K1, bez szybkiej grafiki",
            krok("komputer") and m and 100 < int(m.group(1)) <= 320 and int(m.group(2)) == 0 and
            q.czekaj_na(lambda: any(q.element("Powitanie", n) for n in ("Bez szybkiej grafiki", "Bez wirtualizacji")), czas=20),
            m and m.group(0) or "brak")
    q.zrzut("3-komputer")
    pisz("ret")
    sprawdz("sposób: domyślnie „Zainstaluj K1”", krok("sposób", 1) and wybrany("Zainstaluj K1"))
    q.zrzut("4-sposob")
    q.klik_w("Powitanie", "Dalej", "przycisk")
    o, ok = instalator()
    sprawdz("Instalator dokładnie w miejscu karty", ok, o and o.group(0) or "brak okna")
    d = czekaj(r"K1-INSTALACJA: w ekranie powitalnym; powrót (\d+),(\d+)", czas=60)
    sprawdz("okno Instalatora bez „Minimalizuj”, z „Zamknij”",
            d and q.czekaj_na_element("Instalator", "Zamknij", "przycisk") and
            q.element("Instalator", "Minimalizuj") is None)
    if not (o and d):
        q.koniec()
    q.zrzut("5-instalator")
    ox, oy = int(o.group(4)), int(o.group(5))
    q.przeciagnij(ox + 200, oy + 20, ox + 320, oy + 120)
    sprawdz("NEGATYWNY: tytuł nie przesuwa okna", (q.element("Instalator") or {}).get("x") == ox and
            "przeciąganie bez wciśniętego" not in q.tekst(), str(q.element("Instalator"))[:120])
    n = q.ile(r"K1-GUI: powitanie: sposób")
    q.klik(ox + int(d.group(1)), oy + int(d.group(2)))
    sprawdz("„Wróć” zamyka Instalator, karta wraca do wyboru",
            czekaj(r"K1-INSTALACJA: okno zamknięte przyciskiem", czas=30) and krok("sposób", od=n))
    q.klik_w("Powitanie", "Używaj z pendrive'a", "kafelek")
    sprawdz("„Używaj z pendrive'a” wybrane", krok("sposób", 2) and wybrany("Używaj z pendrive'a"))
    q.klik_w("Powitanie", "Dalej", "przycisk")
    sprawdz("ostatni krok: K1 można zainstalować w każdej chwili", krok("koniec"))
    q.czekaj_na(lambda: q.element("Powitanie", "Zainstaluj K1") is None and q.element("Powitanie", "Dalej"), czas=20)
    q.zrzut("6-koniec")
    q.klik_w("Powitanie", "Dalej", "przycisk")
    sprawdz("koniec: pulpit z paskami", czekaj(r"K1-GUI: ekran powitalny zakończony — pulpit", czas=30) and
            q.czekaj_na_element("Pasek", "Start", "ikona", czas=60) and q.element("Powitanie") is None)
    sprawdz("okienko „Ustaw hasło” dopiero teraz, po angielsku",
            q.czekaj_na_element("Okienko", "Later", czas=60) and
            q.tekst().find("okienko (bez hasła)") > q.tekst().find("ekran powitalny zakończony"))
    pisz("esc")
    q.klik_w("Pasek", "Start", "ikona")
    sprawdz("menu Start po angielsku", q.czekaj_na_element("Menu Start", "Files", czas=30),
            str([e["nazwa"] for e in (q.element("Menu Start") or {"elementy": []})["elementy"]]))
    q.zrzut("7-pulpit")
    n = q.ile(r"K1-EKRAN: okno \d+ \(instalacja\)")
    q.klik_w("Menu Start", "Installer")
    czekaj(r"K1-EKRAN: okno \d+ \(instalacja\)", od=n, czas=60)
    sprawdz("Instalator z menu Start: zwykłe okno (jest „Minimalizuj”)",
            q.czekaj_na_element("Instalator", "Minimalizuj", "przycisk", czas=30))

if tryb == "plyta":
    p = czekaj(r"K1-GUI: ekran powitalny \((pendrive|płyta), dane (zostają|tylko w pamięci)\)", czas=limit * 0.5)
    sprawdz("start z ISO: ekran powitalny „płyta”, dane tylko w pamięci", p and p.groups() == ("płyta", "tylko w pamięci"),
            p and p.group(0) or "brak")
    sprawdz("nadzorca wie, że K1 wystartował z płyty", czekaj(r"K1-NADZORCA: K1 wystartował z: płyty", czas=10))
    if not p:
        q.koniec()
    czekaj(r"K1-WEJSCIE: gotowe", czas=60)
    krok("język", 1)
    pisz("ret")
    krok("motyw")
    pisz("ret")
    krok("komputer")
    sprawdz("(0.33.6) „Twój komputer”: płyta ma wszystko, brakuje tylko wirtualizacji tej maszyny",
            czekaj(r"K1-GUI: powitanie: ten komputer: werdykt 3,", czas=20))  # PW_W_WIRTUALIZACJA (src/gui/powitanie.h)
    q.zrzut("0-komputer")
    pisz("ret")
    m = krok("sposób", 1)
    sprawdz("(0.33.6, ADR 0136) z płyty: wybrane „Zainstaluj K1”", m)
    q.zrzut("1-sposob")
    pisz("right")
    sprawdz("z płyty: „Wypróbuj bez instalowania” też do wyboru", krok("sposób", 2))
    pisz("ret")
    krok("koniec")
    pisz("ret")
    sprawdz("po powitaniu pulpit", czekaj(r"K1-GUI: ekran powitalny zakończony", czas=60))
    sprawdz("sieć VirtualBoksa („Other”): karta PCnet działa",
            czekaj(r"K1-NADZORCA: sieć: karta przewodowa eth0 \(sterownik pcnet32, PCI 1022:2000\) włączona", czas=30))
    sprawdz("…i ma adres od routera", czekaj(r"K1-NADZORCA: sieć: połączono \(eth0, adres od routera", czas=60))
    sprawdz("dźwięk VirtualBoksa: karta AC'97, wyjścia włączone",
            czekaj(r"K1-DZWIEK: karta \d+, urządzenie \d+: odtwarzanie „Intel 82801AA", czas=30) and
            czekaj(r"K1-DZWIEK: kontrolki karty: [1-9]\d* z \d+ ustawione", czas=30))
    # a release's image: no description of the screen — the places from the log
    n = q.ile(r"K1-GUI: próba: zagrana")
    g = czekaj(r"K1-GUI: pulpit gotowy: .*dźwięk (\d+),(\d+) ", czas=30)
    q.klik(int(g.group(1)), int(g.group(2)))
    o = czekaj(r"K1-GUI: okienko paska: Dźwięk w (\d+),(\d+) \((\d+)x(\d+)\)", czas=30)
    x, y, w, h = (int(v) for v in o.groups())
    q.klik(x + w // 2, y + h - PROBA_OD_DOLU)  # „Odtwórz próbę”: the last row
    sprawdz("próba dźwięku zagrana", czekaj(r"K1-GUI: próba: zagrana", od=n, czas=60))
    q.zrzut("2-dzwiek")

    def glosno():  # QEMU writes the samples as they are played (its header only at the end)
        with open(f"{out}/powitanie-plyta.wav", "rb") as f:
            d = f.read()[44:]
        return max(array.array("h", d[:len(d) // 2 * 2]), default=0)
    # K1_DZW_PROBA_SZCZYT = 11000 at 100 %, 50 % is an eighth: 1375; QEMU's AC'97 takes some off (its PCM control at 0 dB
    # is not its loudest) — at least half of it
    sprawdz("…i słychać ją w pliku WAV", q.czekaj_na(lambda: glosno() > 1375 // 2, czas=30), f"szczyt {glosno()}")
    pisz("esc")
    ik = czekaj(r"K1-GUI: ikony na pulpicie .*Przeglądarka (\d+),(\d+)", czas=10)
    q.dwuklik(int(ik.group(1)), int(ik.group(2)))
    kaf = czekaj(r"K1-GUI: okienko \(sesje\): sesja 2 (\d+),(\d+)", czas=30)
    if kaf:
        q.klik(int(kaf.group(1)), int(kaf.group(2)))
    sprawdz("NEGATYWNY: przeglądarka bez wirtualizacji — okienko mówi o niej (powód 1), a nie że przeglądarki tu nie ma",
            kaf and czekaj(r"K1-GUI: strefa 2 nie ruszyła \(powód 1\): okienko", czas=30))
    q.zrzut("3-bez-przegladarki")

if tryb == "bez-uefi":
    p = czekaj(r"K1-GUI: ekran powitalny \(płyta, ", czas=limit * 0.5)
    sprawdz("start z ISO przez BIOS, 512 MB: ekran powitalny", p)
    if not p:
        q.koniec()
    czekaj(r"K1-WEJSCIE: gotowe", czas=60)
    krok("język", 1)
    pisz("ret")
    krok("motyw")
    pisz("ret")
    krok("komputer")
    w = czekaj(r"K1-GUI: powitanie: ten komputer: werdykt 5, .*pamięć (\d+) MiB", czas=60)  # PW_W_BEZ_UEFI (src/gui/powitanie.h)
    sprawdz("„Twój komputer”: K1 wystartował bez UEFI, pamięci za mało", w and int(w.group(1)) < 512, w and w.group(0) or "brak")
    q.zrzut("1-komputer")
    pisz("ret")
    krok("sposób", 1)
    q.zrzut("2-sposob")
    pisz("ret")
    o, ok = instalator()
    d = czekaj(r"K1-INSTALACJA: dyski: 1 \(system do skopiowania: start bez UEFI\); dysk 1 (\d+),(\d+) co \d+; przycisk (\d+),(\d+)", czas=60)
    sprawdz("Instalator zamiast listy dysków mówi, co włączyć", ok and d, d and d.group(0) or "brak")
    if o and d:
        q.zrzut("3-instalator")
        q.klik(int(o.group(4)) + int(d.group(1)), int(o.group(5)) + int(d.group(2)))
        pisz("ret")
        sprawdz("NEGATYWNY: ani kliknięcie w miejscu dysku, ani Enter nie zaczynają instalacji",
                q.cisza(r"K1-INSTALACJA: (potwierdz|gdzie)|K1-INSTALATOR: ", 4))

if tryb == "plyta-k1":
    p = czekaj(r"K1-GUI: ekran powitalny \(płyta, dane zostają\); K1 jest już na tym komputerze", czas=limit * 0.5)
    sprawdz("płyta i nieużywany jeszcze K1 na dysku: ekran powitalny wie o nim", p)
    if not p:
        q.koniec()
    czekaj(r"K1-WEJSCIE: gotowe", czas=60)
    for k_ in ("język", "motyw", "komputer"):
        krok(k_)
        pisz("ret")
    sprawdz("krok „Na tym komputerze jest już K1”: zaznaczone „Użyj K1 z tego komputera”", krok("sposób", 2))
    q.zrzut("1-sposob")
    pisz("ret")
    sprawdz("„Użyj K1 z tego komputera”: następny start z dysku, na stałe przed płytą",
            czekaj(r"K1-NADZORCA: wpis startowy: następny start z Boot\w{4} „Kons K1” \(sda1\), pierwszy w kolejności", czas=20))
    sprawdz("…i ponowne uruchomienie", czekaj(r"K1: ponowne uruchamianie|reboot: Restarting system", czas=60))
    q.czysty_log()
    q.koniec(wylacz=False)

if tryb == "plyta-k1-po":
    sprawdz("płyta dalej w napędzie, a K1 startuje z dysku, bez ekranu powitalnego",
            czekaj(r"K1-NADZORCA: K1 wystartował z: dysku", czas=limit * 0.6) and
            czekaj(r"K1-GUI: pulpit gotowy", czas=60) and "ekran powitalny" not in q.tekst())
    sprawdz("…i na stałe: jego wpis jest pierwszy, nie tylko raz",
            czekaj(r"K1-NADZORCA: wpis startowy: Boot\w{4} „Kons K1” jest", czas=60))

if tryb == "drugi":
    sprawdz("pulpit gotowy", czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.5) and
            q.czekaj_na_element("Pasek", "Start", "ikona", czas=60))
    sprawdz("NEGATYWNY: drugi start tego samego nośnika — bez ekranu powitalnego", "ekran powitalny" not in q.tekst())
    q.klik_w("Pasek", "Start", "ikona")
    sprawdz("język zapisany w magazynie: menu Start po angielsku", q.czekaj_na_element("Menu Start", "Files", czas=30))

if tryb == "instaluj":
    sprawdz("nadzorca wie, że K1 wystartował z pendrive'a", czekaj(r"K1-NADZORCA: K1 wystartował z: pendrive'a", czas=10))
    # a release's image: no description of the screen — the places from the log
    pisz("ret")
    krok("motyw", 1)
    pisz("right")
    krok("motyw", 2)
    pisz("ret")
    krok("komputer")
    m = czekaj(r"K1-GUI: powitanie: ten komputer: werdykt \d, szybka grafika \d, karty 1, pamięć (\d+) MiB, dyski (\d+)", czas=90)
    sprawdz("„Twój komputer”: pamięć i jeden dysk, na którym można zainstalować K1 (pendrive się nie liczy)",
            m and 500 < int(m.group(1)) <= 1024 and int(m.group(2)) == 1, m and m.group(0) or "brak")
    q.zrzut("1-komputer")
    pisz("ret")
    m = krok("sposób", 1)
    q.klik(*miejsce(m, "dalej"))
    o, ok = instalator()
    d = czekaj(r"K1-INSTALACJA: dyski: (\d+) \(system do skopiowania: jest(?:, na płycie)?\); dysk 1 (\d+),(\d+) co (\d+); przycisk (\d+),(\d+)", czas=60)
    sprawdz("Instalator w ekranie powitalnym: pusty dysk, system z pendrive'a", ok and d and d.group(1) == "1",
            f"{o and o.group(0)}; {d and d.group(0)}")
    if not (o and d):
        q.koniec()
    ox, oy = int(o.group(4)), int(o.group(5))
    px, py = ox + int(d.group(5)), oy + int(d.group(6))
    q.zrzut("2-lista")
    q.klik(px, py)
    p = czekaj(r"K1-INSTALACJA: potwierdzenie: dysk \d+; usuń i zainstaluj (\d+),(\d+)", czas=30)
    pisz("d", "e", "l", "e", "t", "e")
    q.zrzut("3-potwierdzenie")
    if p:
        q.klik(ox + int(p.group(1)), oy + int(p.group(2)))
    sprawdz("po angielsku potwierdza „DELETE”", czekaj(r"K1-INSTALACJA: potwierdzono: instalacja na dysku 1", czas=20))
    pisz("esc")
    sprawdz("NEGATYWNY: w trakcie zapisu okna nie da się zamknąć", q.cisza(r"K1-INSTALACJA: okno zamknięte", 3))
    sprawdz("zainstalowano", czekaj(r"K1-INSTALACJA: zainstalowano", czas=limit * 0.6))
    q.zrzut("4-gotowe")
    q.klik(px, py)  # Turn off the computer
    sprawdz("„Wyłącz komputer” wyłącza system", czekaj(r"K1: wyłączanie zasilania|reboot: Power down", czas=60))
    q.czysty_log()
    q.koniec(wylacz=False)

if tryb == "na-k1":
    sprawdz("świeży pendrive na komputerze z K1: magazyn na dysku zostaje zamknięty, skarbiec dostaje partycję pendrive'a",
            czekaj(r"K1-NADZORCA: powitanie: pierwszy start tego pendrive'a, a K1 jest też na dysku", czas=limit * 0.5) and
            czekaj(r"K1-DANE z pendrive'a \((\w+)\)", czas=10))
    p = czekaj(r"K1-GUI: ekran powitalny \(pendrive, dane zostają\); K1 jest już na tym komputerze", czas=limit * 0.3)
    sprawdz("ekran powitalny mimo K1 na dysku", p)
    if not p:
        q.koniec()
    czekaj(r"K1-WEJSCIE: gotowe", czas=60)
    krok("język")
    pisz("left")  # Polish and light here: the disk's K1 has English and dark (run 3)
    krok("język", 1)
    pisz("ret")
    krok("motyw")
    pisz("left")
    krok("motyw", 1)
    pisz("ret")
    krok("komputer")
    pisz("ret")
    m = krok("sposób", 2)
    sprawdz("krok „Na tym komputerze jest już K1”: zaznaczone „Użyj K1 z tego komputera”", m)
    if not m:
        q.koniec()
    q.zrzut("1-jest-k1")
    pisz("left")
    m = krok("sposób", 1)
    q.klik(*miejsce(m, "dalej"))
    o, ok = instalator()
    d = czekaj(r"K1-INSTALACJA: w ekranie powitalnym; powrót (\d+),(\d+)", czas=60)
    sprawdz("„Zainstaluj od nowa” otwiera Instalator w miejscu karty", ok and d, o and o.group(0) or "brak okna")
    czekaj(r"K1-INSTALACJA: dyski: 1 ", czas=60)
    q.zrzut("2-instalator")
    n = q.ile(r"K1-GUI: powitanie: sposób")
    if o and d:
        q.klik(int(o.group(4)) + int(d.group(1)), int(o.group(5)) + int(d.group(2)))
    sprawdz("„Anuluj” wraca do wyboru", krok("sposób", od=n))
    pisz("right")
    krok("sposób", 2)
    n, n_p = q.ile(r"otwarta dla skarbca"), q.ile(r"K1-GUI: pulpit gotowy")
    pisz("ret")
    sprawdz("„Otwórz K1”: sesja zamyka się i otwiera z magazynem na dysku",
            czekaj(r"K1-NADZORCA: powitanie: K1 z tego komputera", czas=30) and
            czekaj(r"K1-DANE na dysku wewnętrznym \(\w+\) — partycja na pendrivie pominięta", czas=60) and
            czekaj(r"otwarta dla skarbca", od=n, czas=60))
    sprawdz("…pulpit K1 z dysku, z jego językiem i motywem, bez drugiego powitania",
            czekaj(r"K1-GUI: pulpit gotowy", od=n_p, czas=120) and
            czekaj(r"K1-NADZORCA: język: angielski, motyw: ciemny", czas=60) and
            q.ile(r"K1-GUI: ekran powitalny \(") == 1)
    q.zrzut("3-pulpit")

if tryb == "na-k1-drugi":
    sprawdz("NEGATYWNY: drugi start tego pendrive'a — od razu K1 z dysku, bez ekranu powitalnego",
            czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.6) and "ekran powitalny" not in q.tekst() and
            q.ile(r"K1-DANE na dysku wewnętrznym \(\w+\) — partycja na pendrivie pominięta") >= 1 and
            q.ile(r"K1-NADZORCA: K1 wystartował z: pendrive'a") == 1)

if tryb == "z-dysku":
    sprawdz("start z dysku: język i motyw z partycji startowej, zanim jest pulpit",
            czekaj(r"K1-NADZORCA: język i motyw z partycji startowej: angielski, ciemny", czas=limit * 0.4))
    sprawdz("pulpit gotowy, bez ekranu powitalnego", czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.4) and
            czekaj(r"K1-NADZORCA: K1 wystartował z: dysku", czas=10) and "ekran powitalny" not in q.tekst())
    q.zrzut("1-pulpit")

q.czysty_log()
q.koniec()
PY

PRZEBIEGI=${K1_PRZEBIEGI:-ekran drugi instaluj z-dysku na-k1 na-k1-drugi plyta bez-uefi plyta-k1 plyta-k1-po}
przebieg() { # NAZWA [opcje uruchom-qemu.sh]
    n=$1; shift
    case " $PRZEBIEGI " in *" $n "*) ;; *) return 0 ;; esac
    echo "[k1] test ekranu powitalnego: $n"
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/powitanie-$n.log" --monitor "$TESTY/powitanie-$n.sock" --czas "$CZAS" "$@" &
    QPID=$!
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/powitanie.py" "$n" "$TESTY/powitanie-$n.log" \
        "$TESTY/powitanie-$n.sock" "$TESTY" "$CZAS" || r=1
    zamknij_qemu "$TESTY/powitanie-$n.sock" $QPID
}
ZNAKI="-drive if=none,id=z1,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=z1,serial=k1-test-opis,addr=0x1e
 -drive if=none,id=z2,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=z2,serial=k1-test-powitanie,addr=0x1d"
MAGAZYN="-drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0"
SATA="-drive if=none,id=dysk,file=$DYSK,format=raw -device ide-hd,bus=ide.0,drive=dysk"
HASLO="-drive if=none,id=z3,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=z3,serial=k1-test-haslo,addr=0x19"
przebieg ekran --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$ZNAKI $HASLO $MAGAZYN"
przebieg drugi --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$ZNAKI $MAGAZYN"
przebieg instaluj --pendrive "$PEN" --qemu "$ZNAKI $SATA"
case " $PRZEBIEGI " in *" instaluj "*)
# grubenv of the disk's K1-EFI: the language and the theme chosen in the welcome screen
od=$(sfdisk -d "$DYSK" | sed -n 's/.*start= *\([0-9]*\),.*name="K1-EFI".*/\1/p')
ENV=$(mtype -i "$DYSK@@$((${od:-0} * 512))" ::/boot/grub/grubenv 2>/dev/null | tr -d '\000#')
if printf '%s\n' "$ENV" | grep -qx 'k1_jezyk=a' && printf '%s\n' "$ENV" | grep -qx 'k1_motyw=c'; then
    echo "  [OK]    grubenv dysku: język angielski, ciemny motyw"
else
    echo "  [BŁĄD]    grubenv dysku: $(printf '%s' "$ENV" | tr '\n' ' ')"; r=1
fi ;;
esac
case " $PRZEBIEGI " in *" plyta-k1 "*) # the same K1, before anybody used it
    cp --sparse=always "$DYSK" "$TESTY/powitanie-dysk2.img"; cp /usr/share/OVMF/OVMF_VARS_4M.fd "$TESTY/powitanie-zmienne.fd" ;;
esac
przebieg z-dysku --dysk-uefi "$DYSK" # without the mark disk: it would ask for the welcome screen
case " $PRZEBIEGI " in *" na-k1 "*) cp --sparse=always "$USBIMG" "$PEN" ;; esac # a stick that was never used
przebieg na-k1 --pendrive "$PEN" --qemu "$ZNAKI $SATA"
przebieg na-k1-drugi --pendrive "$PEN" --qemu "$ZNAKI $SATA"
truncate -s 0 "$DYSK"; truncate -s 4G "$DYSK" # a new virtual machine: an empty disk and the ISO
przebieg plyta --iso "$K1_WYNIK/k1-$K1_WERSJA-test.iso" --uefi --bez-wirtualizacji --qemu "$SATA
 -drive if=none,id=z4,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=z4,serial=k1-test-plyta,addr=0x1d
 -netdev user,id=siec -device pcnet,netdev=siec -audiodev wav,id=a,path=$TESTY/powitanie-plyta.wav -device AC97,audiodev=a"
truncate -s 0 "$DYSK"; truncate -s 4G "$DYSK"
przebieg bez-uefi --iso "$K1_WYNIK/k1-$K1_WERSJA-test.iso" --pamiec 512 --qemu "$SATA
 -drive if=none,id=z4,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=z4,serial=k1-test-plyta,addr=0x1d"
case " $PRZEBIEGI " in *" bez-uefi "*)
if sfdisk -d "$DYSK" >/dev/null 2>&1; then echo "  [BŁĄD]    start bez UEFI: na dysku jest tablica partycji"; r=1
else echo "  [OK]    start bez UEFI: dysk nietknięty"; fi ;;
esac
# The disc first in the firmware's order, as in VirtualBox; then the same variables again
plyta_k1() {
    przebieg "$1" --iso "$K1_WYNIK/k1-$K1_WERSJA-test.iso" --zmienne-uefi "$TESTY/powitanie-zmienne.fd" --vga virtio --qemu "
 -drive if=none,id=dysk,file=$TESTY/powitanie-dysk2.img,format=raw -device ide-hd,bus=ide.0,drive=dysk
 -drive if=none,id=z4,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=z4,serial=k1-test-plyta,addr=0x1d"
}
plyta_k1 plyta-k1
plyta_k1 plyta-k1-po
rm -f "$DANE" "$ZNAK" "$PEN" "$DYSK" "$TESTY/powitanie-dysk2.img" "$TESTY/powitanie-zmienne.fd"
if [ $r -eq 0 ]; then info "ekran powitalny: wszystko zaliczone (zrzuty: $TESTY/powitanie-*.png)"; else echo "[k1] ekran powitalny: BŁĄD (logi: $TESTY/powitanie-*.log)"; fi
exit $r
