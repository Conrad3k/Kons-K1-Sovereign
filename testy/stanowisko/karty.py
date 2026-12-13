# K1 — the host stand's scenario for 0.21.5 (#42): moving a browser tab along the tab bar. Firefox moves a tab with
# a Wayland drag (wl_data_device.start_drag); before 0.21.5 the compositor cancelled every drag at once, so a tab never
# moved. Here: three tabs (the stand's page, "karta A", "karta B"), the last one dragged with the left button held
# before "karta A"; the screenshots show the selected tab (white) third before and second after; the log — the drag.
# Then a negative one: a tab released over the page (Firefox tears it off) — nothing breaks. Run inside stanowisko.py.
Z_K1 = f"{ROOT}/home/k1/Z K1"
for nazwa, tytul in (("a.html", "karta A"), ("b.html", "karta B")):
    with open(f"{Z_K1}/{nazwa}", "w") as f:
        f.write(f"<!doctype html><meta charset=utf-8><title>{tytul}</title><body>{tytul}</body>")
    os.chown(f"{Z_K1}/{nazwa}", 1000, 1000)


def kolejka(linia):
    fd = os.open(f"{ROOT}/run/k1/otworz", os.O_WRONLY | os.O_NONBLOCK)
    os.write(fd, linia.encode() + b"\n")
    os.close(fd)


def tytuly():
    log_f.flush()
    return re.findall(r'set_title\("([^"]*)', open(f"{praca}/firefox.log", errors="replace").read())


def log_kompozytora():
    log_k.flush()
    return open(f"{praca}/kompozytor.log", errors="replace").read()


def przeciagnij(x0, y0, x1, y1, kroki=12):
    idz(x0, y0)
    time.sleep(0.3)
    ev(EV_KEY, BTN_LEFT, 1)
    syn()
    time.sleep(0.3)
    for i in range(1, kroki + 1):
        idz(x0 + (x1 - x0) * i // kroki, y0 + (y1 - y0) * i // kroki)
        time.sleep(0.08)
    time.sleep(0.5)
    ev(EV_KEY, BTN_LEFT, 0)
    syn()
    time.sleep(1.5)


def wybrana_karta(nazwa, x):
    """The screenshot `nazwa`: is the tab bar white (the selected tab) at x? The other tabs are grey."""
    idz(380, 20)  # over a tab: Firefox draws its hover, and again when zrzut() moves the pointer away (a plain page
    time.sleep(0.8)  # is not drawn again for a pointer moving over it — no frame, no screenshot)
    zrzut(nazwa)
    try:
        d = open(f"{praca}/{nazwa}.ppm", "rb").read()
    except OSError:
        return None
    naglowek = d.split(b"\n", 3)
    szer = int(naglowek[1].split()[0])
    piksele = naglowek[3]
    o = (12 * szer + x) * 3  # y = 12: inside the tabs, above their text
    return min(piksele[o:o + 3]) > 245


kolejka("file:///home/k1/Z%20K1/a.html")
time.sleep(5)
kolejka("file:///home/k1/Z%20K1/b.html")
time.sleep(5)
KARTA_Y = int(os.environ.get("K1_KARTA_Y", "20"))  # the tab bar (client-side title bar) — check karty-przed.ppm
KARTA_B = int(os.environ.get("K1_KARTA_B", "600"))  # the middle of the third tab (1024 px: tabs 225 px from x = 45)
KARTA_A = int(os.environ.get("K1_KARTA_A", "320"))  # the left half of the second tab ("karta A"): B goes before it
# (dropped at the very start of the bar Firefox pins the tab instead)
sprawdz("przed: wybrana (biała) jest trzecia karta — „karta B”",
        wybrana_karta("karty-przed", KARTA_B) is True and wybrana_karta("karty-przed", KARTA_A) is False)
przed = log_kompozytora().count("przeciąganie w strefie: początek")
przeciagnij(KARTA_B, KARTA_Y, KARTA_A, KARTA_Y)
log = log_kompozytora()
sprawdz("kompozytor prowadzi przeciąganie (początek)", log.count("przeciąganie w strefie: początek") > przed)
sprawdz("Firefox żyje", ff.poll() is None and komp.poll() is None)
sprawdz("po przeciągnięciu: „karta B” (wybrana, biała) jest druga, przed „karta A”",
        wybrana_karta("karty-po", KARTA_A) is True and wybrana_karta("karty-po", KARTA_B) is False)
# negative: a tab dragged down onto the page and released there — Firefox tears it off into a window of its own (as on
# any Wayland desktop); Firefox and the compositor must live
przeciagnij(110, KARTA_Y, 110, 300, kroki=6)
time.sleep(1)
sprawdz("Firefox żyje po przeciągnięciu na stronę", ff.poll() is None and komp.poll() is None)
