# K1 — the stand's scenario for 0.32.4 (ADR 0128): a notification of a page in the real Electron (Discord's engine). K1's
# own libnotify.so.4 (src/strefa/powiad/) takes it, found before Debian's in Discord's layer by LD_LIBRARY_PATH as
# gosc/aplikacja.c sets it; this script is the zone's agent and hears what it says on the socket (powiad_gniazdo.h).
# Run: K1_ELECTRON=<Electron> scripts/stanowisko.sh testy/stanowisko/electron_powiad.py
# Run inside stanowisko.py (its functions); sp: the listening socket.
import struct


def tytul():
    log_f.flush()
    t = re.findall(r'set_title\("([^"]*)"', open(f"{praca}/firefox.log", errors="replace").read())
    return t[-1] if t else ""


def czekaj(war, s=20):
    for _ in range(s * 10):
        if war():
            return True
        time.sleep(0.1)
    return False


def slowo(c, s=15):  # the next message: (what, number, title, text); None: none in time
    c.settimeout(s)
    try:
        b = c.recv(4096)
    except TimeoutError:
        return None
    if len(b) < 5:
        return None
    t = b[5:].split(b"\0")
    return chr(b[0]), struct.unpack("=I", b[1:5])[0], t[0].decode(), t[1].decode() if len(t) > 1 else ""


sprawdz("okno Electrona", czekaj(lambda: tytul() != ""))
time.sleep(2)
klik(300, 420)
sp.settimeout(20)
try:
    c, _ = sp.accept()
except TimeoutError:
    c = None
sprawdz("Electron rozmawia z naszą libnotify, nie z tą z Debiana", c is not None)
if c is not None:
    p1 = slowo(c)
    sprawdz("powiadomienie strony: tytuł i treść", p1 is not None and p1[0] == "n" and p1[2] == "Ola 1" and "Gramy" in p1[3])
    sprawdz("strona wie, że je widać", czekaj(lambda: tytul() == "widac 1"))
    c.send(b"k" + struct.pack("=I", p1[1]))
    sprawdz("kliknięcie w K1 dochodzi do strony", czekaj(lambda: "powiad klik 1" in open(f"{praca}/firefox.log", errors="replace").read()))
    klik(300, 420)
    p2 = slowo(c)
    sprawdz("drugie powiadomienie", p2 is not None and p2[0] == "n" and p2[2] == "Ola 2")
    klik(300, 420)  # the same tag: Electron takes the one before back itself
    a, b = slowo(c), slowo(c)
    sprawdz("trzecie z tym samym znakiem: drugie wycofane", {x[0] for x in (a, b) if x} == {"n", "z"})
    print("    ", p1, p2, a, b)
sprawdz("program żyje", ff.poll() is None)
zrzut("electron-powiad")
