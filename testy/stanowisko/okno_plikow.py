# K1 — the stand's scenario (0.28.5, ADR 0105): "Zapisz jako" and "Otwórz" of the real programs of a zone show K1's
# window — here the module of GTK from the zone's image (src/strefa/modul/), LibreOffice or Firefox, and this script in
# place of the agent: it hears what the program asks and answers a path, "a" (the user changed their mind) or "g" (the
# program's own window). LibreOffice: a new text saved with Ctrl+S under the name "K1 gave", Ctrl+S again into the same
# file, "Zapisz jako" of another kind (.docx), Ctrl+O, Anuluj, and its own window when K1 shows none. Firefox: "Zapisz
# stronę jako" (Ctrl+S) and Ctrl+O.
# Run: K1_LIBREOFFICE=1 scripts/stanowisko.sh testy/stanowisko/okno_plikow.py, and without K1_LIBREOFFICE for Firefox.
import socket
import zipfile

GNIAZDO = f"{ROOT}/run/k1/okno-plikow"
LO = bool(os.environ.get("K1_LIBREOFFICE"))
Z_K1 = f"{ROOT}/home/k1/Z K1"


def czekaj(war, s=30):
    for _ in range(s * 10):
        if war():
            return True
        time.sleep(0.1)
    return False


def tytuly():
    log_f.flush()
    return re.findall(r'set_title\("([^"]*)"', open(f"{praca}/firefox.log", errors="replace").read())


def okna():  # windows the program has made so far (its own window of files is one more)
    log_f.flush()
    return len(re.findall(r"get_toplevel\(", open(f"{praca}/firefox.log", errors="replace").read()))


def prosba(s=20):  # what the program asks: (the connection, the message); None when it does not
    sl.settimeout(s)
    try:
        c, _ = sl.accept()
    except TimeoutError:
        return None, b""
    c.settimeout(5)
    return c, c.recv(300)


def miejsce(nr, nazwa):  # a place as the agent makes it: a folder of its own, the path of the file to be
    os.makedirs(f"{Z_K1}/.k1-m{nr}")
    sh("chown", "1000:1000", f"{Z_K1}/.k1-m{nr}")
    return f"{Z_K1}/.k1-m{nr}/{nazwa}", b"p" + f"/home/k1/Z K1/.k1-m{nr}/{nazwa}".encode()


def jest(p):
    return os.path.exists(p) and os.path.getsize(p) > 0


time.sleep(3)
sprawdz("moduł K1 w programie", czekaj(lambda: "libk1-pliki.so" in open(f"/proc/{ff.pid}/maps").read(), 10))
if LO:
    klawisz(KLAWISZE["n"], ctrl=True)  # Ctrl+N: a new text
    czekaj(lambda: any("LibreOffice Writer" in t for t in tytuly()))
    time.sleep(4)
    pisz("pierwsze")
n = okna()
klawisz(KLAWISZE["s"], ctrl=True)
c, b = prosba()
print("  prośba zapisu:", b)
sprawdz("Ctrl+S nowego dokumentu: program pyta K1 o miejsce, z nazwą", c is not None and b[:1] == b"z" and len(b) > 1)
time.sleep(1.5)
zrzut("okno-1-czeka")
sprawdz("własne okno programu się nie otwiera", okna() == n)
plik, odp = miejsce(1, "Praca zaliczeniowa.odt" if LO else "strona.html")
c.send(odp)
sprawdz("plik zapisany w miejscu od K1", czekaj(lambda: jest(plik)))
time.sleep(2)
zrzut("okno-2-zapisany")
if LO:
    sprawdz("nazwa pliku od K1 w tytule okna", any(t.startswith("Praca zaliczeniowa.odt") for t in tytuly()))
    przed = os.stat(plik).st_mtime_ns
    pisz("drugie")
    klawisz(KLAWISZE["s"], ctrl=True)
    sprawdz("kolejny Ctrl+S: ten sam plik, bez pytania", czekaj(lambda: os.stat(plik).st_mtime_ns != przed, 15))
    time.sleep(1)
    with zipfile.ZipFile(plik) as z:
        tresc = z.read("content.xml").decode().lower()
        sprawdz("…z oboma słowami", "pierwsze" in tresc and "drugie" in tresc)
        print("  treść:", re.sub("<[^>]*>", " ", tresc[tresc.find("<office:text"):]).split())
    klawisz(KLAWISZE["s"], ctrl=True, shift=True)  # Zapisz jako…
    c, b = prosba()
    print("  prośba „Zapisz jako”:", b)
    sprawdz("„Zapisz jako” pyta K1", c is not None and b[:1] == b"z")
    plik2, odp = miejsce(2, "Praca.docx")
    c.send(odp)
    sprawdz("zapis pod nową nazwą", czekaj(lambda: jest(plik2)))
    time.sleep(2)
    zrzut("okno-3-docx")
    sprawdz("rozszerzenie .docx z nazwy: plik Worda",
            zipfile.is_zipfile(plik2) and "word/document.xml" in zipfile.ZipFile(plik2).namelist())
    klawisz(KLAWISZE["s"], ctrl=True, shift=True)
    c, b = prosba()
    plik3, odp = miejsce(3, "Bez końcówki")
    c.send(odp)
    sprawdz("nazwa bez końcówki: program dodaje swoją", czekaj(lambda: any(
        f.startswith("Bez końcówki.") for f in os.listdir(os.path.dirname(plik3)))))
    print("  pliki:", os.listdir(os.path.dirname(plik3)))
    time.sleep(2)
klawisz(KLAWISZE["o"], ctrl=True)
c, b = prosba()
sprawdz("Ctrl+O: program pyta K1 o plik", c is not None and b == b"o")
c.send(b"a")
time.sleep(2)
sprawdz("„Anuluj”: nic się nie otwiera, program żyje", okna() == n and ff.poll() is None)
klawisz(KLAWISZE["o"], ctrl=True)
c, b = prosba()
sprawdz("Ctrl+O jeszcze raz: znów pyta", c is not None and b == b"o")
if LO:
    c.send(b"p" + "/home/k1/Z K1/.k1-m1/Praca zaliczeniowa.odt".encode())
    sprawdz("wybrany plik się otwiera", czekaj(lambda: tytuly()[-1].startswith("Praca zaliczeniowa.odt")))
else:
    shutil_strona = f"{Z_K1}/wybrana.html"
    open(shutil_strona, "w").write("<title>wybrana z Plikow</title>")
    c.send(b"p" + "/home/k1/Z K1/wybrana.html".encode())
    sprawdz("wybrany plik się otwiera", czekaj(lambda: any("wybrana z Plikow" in t for t in tytuly())))
time.sleep(2)
zrzut("okno-4-otwarty")
n = okna()
klawisz(KLAWISZE["o"], ctrl=True)
c, b = prosba()
c.send(b"g")
sprawdz("„g”: program pokazuje swoje okno", c is not None and czekaj(lambda: okna() > n, 15))
time.sleep(2)
zrzut("okno-5-wlasne")
klawisz(1)  # Esc: it closes
time.sleep(2)
klawisz(KLAWISZE["o"], ctrl=True)
c, b = prosba()
sprawdz("po własnym oknie następne „Otwórz” znów pyta K1", c is not None and b == b"o")
c.close()  # the agent went: the program's own window
sprawdz("koniec agenta: program pokazuje swoje okno", czekaj(lambda: okna() > n + 1, 15))
time.sleep(1)
klawisz(1)
time.sleep(1)
sprawdz("program żyje", ff.poll() is None)
log_f.flush()
print("  ostrzeżenia GTK:", [l.strip()[:200] for l in open(f"{praca}/firefox.log", errors="replace")
                             if "Gtk-" in l or "GLib-" in l][-8:])
