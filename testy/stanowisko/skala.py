# K1 — the host stand's scenario for 0.21.0 step 7: the zone at K1's interface scale. Run with
#   K1_EKRAN=2048x1100 K1_SKALA=150 scripts/stanowisko.sh testy/stanowisko/skala.py
# Firefox draws its window, the page and its menus at the scale gosc gives it (layout.css.devPixelsPerPx); the compositor
# knows nothing of it (one output at scale 1, the session's display in screen pixels): a menu and GTK's file chooser
# open and stay on the display. GTK's own windows (the file chooser) keep GTK's size: GDK_DPI_SCALE made them larger,
# but Firefox then took GTK's larger font for its own menus once more (text at 2.25×; tried here 2026-12-13).
# Pictures for a look: skala-strona.ppm, skala-menu.ppm, skala-okno.ppm. Run inside stanowisko.py (its functions).


def ile(wzor):  # how many times Firefox said it (WAYLAND_DEBUG=client)
    log_f.flush()
    return len(re.findall(wzor, open(f"{praca}/firefox.log", errors="replace").read()))


def prawy(x, y):
    idz(x, y)
    time.sleep(0.2)
    ev(EV_KEY, 0x111, 1)  # BTN_RIGHT
    syn()
    time.sleep(0.1)
    ev(EV_KEY, 0x111, 0)
    syn()


def zrzut_po(nazwa, zmiana=None):  # a picture of what is shown now: the compositor draws on a change — wait (up to 5 s)
    open(f"{praca}/zrzut.prosba", "w").close()
    for i in range(50):
        zmiana() if zmiana and i == 0 else idz(SRODEK[0] + i % 2, SRODEK[1])
        time.sleep(0.1)
        if os.path.exists(f"{praca}/zrzut.ppm"):
            os.replace(f"{praca}/zrzut.ppm", f"{praca}/{nazwa}.ppm")
            return


ESC = 1
print(f"  skala strefy: {SKALA} %, ekran sesji {W}×{H}", flush=True)
zrzut_po("skala-strona")
menu = ile(r"get_popup\(")
prawy(W // 2, H // 2)
time.sleep(2)
zrzut_po("skala-menu")
sprawdz("prawy przycisk na stronie: menu (xdg_popup)", ile(r"get_popup\(") > menu)
klawisz(ESC)
time.sleep(1)
okna = ile(r"set_parent\(xdg_toplevel")
klawisz(KLAWISZE["s"], ctrl=True)  # "Zapisz stronę jako…": GTK's file chooser
time.sleep(8)
zrzut_po("skala-okno", lambda: klawisz(KLAWISZE["k"]))  # a letter in the name field: GTK draws the chooser again
log_k.flush()
za_duze = re.findall(r"okno dialogowe (\d+)×(\d+) większe niż ekran", open(f"{praca}/kompozytor.log", errors="replace").read())
print(f"  kompozytor: {za_duze or 'okno dialogowe mieści się na ekranie'}", flush=True)
sprawdz("Ctrl+S: okno wyboru pliku (okno dialogowe Firefoksa)", ile(r"set_parent\(xdg_toplevel") > okna)
klawisz(ESC)
time.sleep(1)
sprawdz("Firefox i kompozytor żyją", ff.poll() is None and komp.poll() is None)
