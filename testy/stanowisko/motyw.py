# K1 — the host stand's scenario for 0.28.0: Firefox takes K1's theme and language. Run with
#   scripts/stanowisko.sh testy/stanowisko/motyw.py               — Polish, light at the start
#   K1_JEZYK=en K1_MOTYW=ciemny scripts/stanowisko.sh …/motyw.py  — English, dark at the start
# A page tells in its title what Firefox says to pages (prefers-color-scheme, the first language, "Zapisz stronę" of the
# browser itself is in the pictures); then K1 changes the theme twice, with the window open: the page hears of it at
# once. Pictures for a look: motyw-start.ppm, motyw-zmiana.ppm. Run inside stanowisko.py (its functions).
with open(f"{ROOT}/tmp/motyw.html", "w") as f:
    f.write("<!doctype html><html><head><meta charset=utf-8><meta name=color-scheme content='light dark'></head><body>"
            "<h1>K1</h1><script>const m = matchMedia('(prefers-color-scheme: dark)');"
            "const t = () => { document.title = (m.matches ? 'ciemny' : 'jasny') + ' ' + navigator.language; };"
            "m.addEventListener('change', t); t();</script></body></html>")


def tytuly():
    log_f.flush()
    return re.findall(r'set_title\("((?:ciemny|jasny) [^ "]*)', open(f"{praca}/firefox.log", errors="replace").read())


def czekaj_na_tytul(t, s=20):
    for _ in range(s * 10):
        if tytuly()[-1:] == [t]:
            return True
        idz(SRODEK[0] + _ % 2, SRODEK[1])
        time.sleep(0.1)
    return False


def zrzut_po(nazwa):
    open(f"{praca}/zrzut.prosba", "w").close()
    for i in range(50):
        idz(SRODEK[0] + i % 2, SRODEK[1])
        time.sleep(0.1)
        if os.path.exists(f"{praca}/zrzut.ppm"):
            os.replace(f"{praca}/zrzut.ppm", f"{praca}/{nazwa}.ppm")
            return


CIEMNY = os.environ.get("K1_MOTYW") == "ciemny"
J = "en-US" if JEZYK == "en" else "pl"
N = ["jasny", "ciemny"]
klawisz(KLAWISZE["l"], ctrl=True)
pisz("file:///tmp/motyw.html\n")
sprawdz(f"start: strona widzi motyw K1 ({N[CIEMNY]}) i język K1 ({J}) — {tytuly()[-1:]}", czekaj_na_tytul(f"{N[CIEMNY]} {J}"))
zrzut_po("motyw-start")
motyw(not CIEMNY)
sprawdz(f"K1 zmienia motyw przy otwartym oknie: Firefox od razu ({N[not CIEMNY]})", czekaj_na_tytul(f"{N[not CIEMNY]} {J}"))
zrzut_po("motyw-zmiana")
motyw(CIEMNY)
sprawdz("i z powrotem", czekaj_na_tytul(f"{N[CIEMNY]} {J}"))
okna = len(re.findall(r"set_parent\(xdg_toplevel", open(f"{praca}/firefox.log", errors="replace").read()))
klawisz(KLAWISZE["s"], ctrl=True)  # "Zapisz stronę jako…": GTK's file chooser reads the same schema
time.sleep(6)
zrzut_po("motyw-okno")
log_f.flush()
sprawdz("Ctrl+S: okno wyboru pliku GTK", len(re.findall(r"set_parent\(xdg_toplevel", open(f"{praca}/firefox.log",
                                                                                 errors="replace").read())) > okna)
sprawdz("Firefox i kompozytor żyją", ff.poll() is None and komp.poll() is None)
