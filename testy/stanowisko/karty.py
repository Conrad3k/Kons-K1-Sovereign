# K1 — the host stand's scenario for 0.21.5 (#42): moving a browser tab along the tab bar. Firefox moves a tab with
# a Wayland drag (wl_data_device.start_drag); before 0.21.5 the compositor cancelled every drag at once, so a tab never
# moved. Here: three tabs (the stand's page, "karta A", "karta B"), the last one dragged with the left button held to
# the start of the bar; then Ctrl+1 shows the first tab — it must be "karta B". The compositor's log must show the drag
# (start, drop). Then a negative one: a drag released over the page itself — the tabs stay. Run inside stanowisko.py.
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


def pierwsza_karta():
    klawisz(2, ctrl=True)  # Ctrl+1
    time.sleep(1.5)
    t = tytuly()
    return t[-1] if t else ""


kolejka("file:///home/k1/Z%20K1/a.html")
time.sleep(5)
kolejka("file:///home/k1/Z%20K1/b.html")
time.sleep(5)
zrzut("karty-przed")
KARTA_Y = int(os.environ.get("K1_KARTA_Y", "20"))  # the tab bar (client-side title bar) — check karty-przed.ppm
KARTA_B = int(os.environ.get("K1_KARTA_B", "560"))  # the middle of the third tab
sprawdz("przed: pierwsza karta to strona stanowiska", not pierwsza_karta().startswith("karta B"))
klawisz(4, ctrl=True)  # Ctrl+3: back to "karta B"
time.sleep(1)
przed = log_kompozytora().count("przeciąganie w strefie: początek")
przeciagnij(KARTA_B, KARTA_Y, 20, KARTA_Y)
zrzut("karty-po")
log = log_kompozytora()
sprawdz("kompozytor prowadzi przeciąganie (początek)", log.count("przeciąganie w strefie: początek") > przed)
sprawdz("Firefox żyje", ff.poll() is None and komp.poll() is None)
sprawdz("po przeciągnięciu: pierwsza karta to „karta B”", pierwsza_karta().startswith("karta B"))
# negative: a tab dragged down onto the page and back, released on the bar where it was — the order stays
klawisz(2, ctrl=True)
time.sleep(1)
przeciagnij(110, KARTA_Y, 110, 300, kroki=6)
time.sleep(1)
sprawdz("Firefox żyje po przeciągnięciu na stronę", ff.poll() is None and komp.poll() is None)
