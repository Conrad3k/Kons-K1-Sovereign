# K1 — the stand's scenario (0.32.6, ADR 0132): the real Spotify from its maker's .deb in the zone's compositor, started as
# gosc/aplikacja.c starts it. Without a proxy it shows that it cannot reach Spotify; with K1_PROXY (an HTTP CONNECT proxy
# in place of the zone's relay) its login screen comes, with the code for the phone. What is checked: the window comes on
# Wayland, the program lives, its window closed by the frame ends it (no tray in the zone).
# Run: K1_SPOTIFY=<rozpakowany usr/share/spotify> [K1_PROXY=http://… K1_CA=<certyfikat>] [K1_PULSE=1] [K1_JEZYK=en]
# scripts/stanowisko.sh testy/stanowisko/spotify.py — the memory of its processes: spotify-pamiec.txt.
def log():
    log_f.flush()
    return open(f"{praca}/firefox.log", errors="replace").read()


def pamiec():  # MiB of its processes (PSS: shared pages counted once)
    razem = 0
    for pid in os.listdir("/proc"):
        try:
            if os.stat(f"/proc/{pid}").st_uid != 1000:
                continue
            for l in open(f"/proc/{pid}/smaps_rollup"):
                if l.startswith("Pss:"):
                    razem += int(l.split()[1])
        except (OSError, ValueError):
            pass
    return razem // 1024


for _ in range(300):
    if "get_toplevel" in log() or ff.poll() is not None:
        break
    time.sleep(0.1)
sprawdz("okno Spotify na Waylandzie", "get_toplevel" in log())
pomiary = open(f"{praca}/spotify-pamiec.txt", "w")
for i in range(int(os.environ.get("K1_SPOTIFY_CZEKAJ", "40")) // 10):
    time.sleep(10)
    print(f"{i * 10 + 10} s: {pamiec()} MiB, tytuły {re.findall(r'set_title.\"([^\"]*)\"', log())[-3:]}", file=pomiary, flush=True)
for _ in range(5):  # a still window draws nothing new: the pointer over its button and away until the picture is there
    zrzut("spotify-okno")
    if os.path.exists(f"{praca}/spotify-okno.ppm"):
        break
    idz(312, 370)
    time.sleep(0.3)
sprawdz("Spotify działa", ff.poll() is None)
os.kill(komp.pid, 10)  # SIGUSR1, as gosc sends it when K1 closes the window
for _ in range(50):  # K1_APL_STREFY gives it 5 s
    if ff.poll() is not None:
        break
    time.sleep(0.1)
sprawdz("zamknięte okno kończy Spotify", ff.poll() == 0)
