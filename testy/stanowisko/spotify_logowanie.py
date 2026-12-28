# K1 — the stand's scenario (0.32.7, ADR 0133): signing in to the real Spotify in the browser of its links. The button
# "Zaloguj się" hands an address over (GLib → otworz-link → the FIFO of gosc), Firefox opens it as gosc/linki.c does, and an
# answer as the page gives it — here with a made-up code — reaches Spotify's own server on 127.0.0.1. The rest (an account)
# is checked by the owner. Needs K1_PROXY; run: as spotify.py. Pictures: logowanie-strona.ppm, logowanie-po.ppm.
import select


def obraz(nazwa):  # a still window draws nothing new: the pointer over things that change under it, until the picture is there
    for i in range(12):
        zrzut(nazwa)
        if os.path.exists(f"{praca}/{nazwa}.ppm"):
            return True
        idz(40 + (i * 370) % 900, 15 + (i % 3) * 30 if i % 2 else 370)
        time.sleep(0.3)
    return False


def polaczenia(port):  # the connections to 127.0.0.1:port in Spotify's network, open and just ended
    t = open(f"/proc/{ff.pid}/net/tcp").read()
    return len(re.findall(r"0100007F:%04X 0100007F:\w+ (?!0A)" % port, t))


kolejka = os.open(f"{ROOT}/run/k1/link", os.O_RDWR | os.O_NONBLOCK)
adres = ""
for _ in range(8):  # the login screen comes a moment after the window
    time.sleep(3)
    klik(312, 370)
    if select.select([kolejka], [], [], 2)[0]:
        adres = os.read(kolejka, 4096).decode().split("\n")[0]
        break
sprawdz("„Zaloguj się” oddaje adres przeglądarce linków", adres.startswith("https://accounts.spotify.com/"))
if adres:
    port = int((re.search(r"127\.0\.0\.1%3A(\d+)", adres) or [0, 0])[1])
    p = link(adres)
    time.sleep(14)
    sprawdz("strona logowania w Firefoksie", obraz("logowanie-strona") and p.poll() is None)
    p.terminate()
    p.wait(10)
    przed = polaczenia(port)
    p = link(f"http://127.0.0.1:{port}/login?code=k1-proba&state=k1-proba", "linki2")
    for _ in range(100):
        if polaczenia(port) > przed:
            break
        time.sleep(0.2)
    sprawdz("odpowiedź strony dochodzi do Spotify (127.0.0.1, bez przekaźnika)", port > 0 and polaczenia(port) > przed)
    p.terminate()
    p.wait(10)
    sprawdz("okno Spotify wraca po zamknięciu przeglądarki", obraz("logowanie-po") and ff.poll() is None)
