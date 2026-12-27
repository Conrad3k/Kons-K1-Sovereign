# K1 — the host stand's scenario for 0.32.0 (ADR 0128): a page's notification in the real Firefox of the zone. K1's own
# libnotify.so.4 (src/strefa/powiad/) takes it from Firefox; this script is the zone's agent and hears what it says on the
# socket (powiad_gniazdo.h). A page on http://localhost asks for the permission after a click (Firefox asks the user), shows
# one, then one more under the same tag, and hears the click and the end.
#   scripts/stanowisko.sh testy/stanowisko/powiadomienia.py
# Run inside stanowisko.py (its functions); sp: the listening socket.
import http.server
import socketserver
import struct
import threading

STRONA = """<!doctype html><html lang=pl><meta charset=utf-8><title>zgoda=nie pytana</title>
<body style='margin:0'><div id=d style='width:100vw;height:100vh;background:#5a8'></div><script>
let n = 0, slowa = '';
const powiedz = s => { slowa += ' ' + s; document.title = 'zgoda=' + Notification.permission + slowa; };
const pokaz = (tytul, tresc, tag) => { const p = new Notification(tytul, {body: tresc, tag: tag, icon: '/ikona.png'}), i = ++n;
    p.onshow = () => powiedz('widac' + i); p.onclick = () => powiedz('klik' + i);
    p.onclose = () => powiedz('koniec' + i); p.onerror = () => powiedz('blad' + i); return p; };
let jedno = null;
document.getElementById('d').onclick = async () => {
    if (Notification.permission !== 'granted') { await Notification.requestPermission(); powiedz('odpowiedz'); return; }
    if (n === 0) pokaz('Ola: Hej!', 'Będziesz jutro?\\nWeź notatki. \\u{1F600}', 'a');
    else if (n === 1) pokaz('Ola: Drugie', 'to samo okno rozmowy', 'a');
    else if (n === 2) jedno = pokaz('Trzecie', '');
    else jedno.close();
};
</script></body></html>""".replace("\\\\", "\\")


class Http(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200 if self.path == "/" else 404)
        self.send_header("Content-Type", "text/html")
        self.end_headers()
        if self.path == "/":
            self.wfile.write(STRONA.encode())

    def log_message(self, *a):
        pass


serwer = socketserver.ThreadingTCPServer(("127.0.0.1", 0), Http)
threading.Thread(target=serwer.serve_forever, daemon=True).start()


def tytul():
    log_f.flush()
    t = re.findall(r'set_title\("(zgoda=[^"]*)', open(f"{praca}/firefox.log", errors="replace").read())
    return t[-1] if t else ""


def czekaj(war, s=15):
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


klawisz(KLAWISZE["l"], ctrl=True)
time.sleep(0.5)
pisz(f"http://localhost:{serwer.server_address[1]}/\n")
sprawdz("strona otwarta", czekaj(lambda: "zgoda=" in tytul()))
klik(*SRODEK)
time.sleep(3)  # Firefox asks the user; its button takes clicks a moment after it shows
klik(605, 180)  # "Odbieraj"
sprawdz("zgoda użytkownika w oknie Firefoksa", czekaj(lambda: "zgoda=granted odpowiedz" in tytul()))
klik(*SRODEK)
sp.settimeout(15)
try:
    c, _ = sp.accept()
except TimeoutError:
    c = None
sprawdz("Firefox łączy się przez libnotify K1", c is not None)
if c:
    p1 = slowo(c)
    print(f"  od Firefoksa: {p1}", flush=True)
    sprawdz("pierwsze powiadomienie: tytuł i treść strony", p1 and p1[0] == "n" and p1[2] == "Ola: Hej!" and
            p1[3].startswith("Będziesz jutro?") and "Weź notatki." in p1[3])
    sprawdz("strona wie, że je widać", czekaj(lambda: "widac1" in tytul()))
    c.send(struct.pack("=cI", b"k", p1[1]))
    sprawdz("kliknięcie dochodzi do strony, potem koniec", czekaj(lambda: "klik1 koniec1" in tytul()))
    klik(*SRODEK)
    p2 = slowo(c)
    print(f"  od Firefoksa: {p2}", flush=True)
    sprawdz("drugie powiadomienie, ten sam program", p2 and p2[0] == "n" and p2[2] == "Ola: Drugie")
    c.send(struct.pack("=cI", b"z", p2[1]))
    sprawdz("zamknięte: strona słyszy koniec bez kliknięcia", czekaj(lambda: "koniec2" in tytul()) and "klik2" not in tytul())
    klik(*SRODEK)
    p3 = slowo(c)
    print(f"  od Firefoksa: {p3}", flush=True)
    klik(*SRODEK)
    k3 = slowo(c)
    print(f"  od Firefoksa: {k3}", flush=True)
    sprawdz("strona zamyka swoje: K1 słyszy, że je wycofała", p3 and k3 and k3[:2] == ("z", p3[1]))
    c.close()  # the agent went: Firefox lives on, its next notification ends at once
    klik(*SRODEK)
    time.sleep(2)
sprawdz("Firefox działa dalej", ff.poll() is None)
print(f"  tytuł strony: {tytul()}", flush=True)
