# K1 — the stand's scenario (0.31.0): Discord's welcome window ("Discord Updater", one size: 300 × 350) — the compositor
# leaves it its size and stands it in the middle of the display. Installed Discord kept from an earlier run (discord.py)
# and no proxy: without the network it stays on that window. Run: K1_DISCORD=<rozpakowany folder Discord/ z paczki>
# K1_STANOWISKO_WYNIK=<folder obok stanowisko-discord-config> scripts/stanowisko.sh testy/stanowisko/okno_stale.py
def log():
    log_f.flush()
    return open(f"{praca}/firefox.log", errors="replace").read()


for _ in range(500):
    if 'set_title("Discord Updater"' in log():
        break
    time.sleep(0.1)
time.sleep(8)
zrzut("okno-stale")
okno = re.findall(r"(xdg_toplevel#\d+)\.set_title\(\"Discord Updater\"", log())
sprawdz("okno powitalne Discorda ma jeden rozmiar", okno and re.search(re.escape(okno[0]) + r"\.set_max_size\(300, 350\)", log()))
konf = re.findall(re.escape(okno[0]) + r"\.configure\((\d+), (\d+)", log()) if okno else []
sprawdz("kompozytor zostawia mu jego rozmiar (configure 0 × 0)", bool(konf) and all(k == ("0", "0") for k in konf))
