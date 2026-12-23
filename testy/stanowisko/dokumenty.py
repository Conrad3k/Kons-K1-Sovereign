# K1 — the stand's scenario (0.28.5): two documents open at once in the real LibreOffice. The zone shows one of them on its
# whole display, so LibreOffice's menu "Okno" and a second opening of a file must bring its window up (xdg_activation_v1,
# kompozytor/aktywacja.c), and no window may stay taller than the display after the start window became a document
# (kompozytor/xdg.c, przypomnij_rozmiar). Run: K1_LIBREOFFICE=1 scripts/stanowisko.sh testy/stanowisko/dokumenty.py
import zipfile

Z_K1 = f"{ROOT}/home/k1/Z K1"
TYPY = """<?xml version="1.0"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>"""
LACZA = """<?xml version="1.0"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>"""
TRESC = """<?xml version="1.0"?><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>Umowa najmu</w:t></w:r></w:p></w:body></w:document>"""


def tytuly():
    log_f.flush()
    return re.findall(r'set_title\("([^"]*)"', open(f"{praca}/firefox.log", errors="replace").read())


def czekaj(war, s=30):
    for _ in range(s * 10):
        if war():
            return True
        time.sleep(0.1)
    return False


def docx(nazwa, tekst):
    with zipfile.ZipFile(f"{Z_K1}/{nazwa}", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("[Content_Types].xml", TYPY)
        z.writestr("_rels/.rels", LACZA)
        z.writestr("word/document.xml", TRESC.replace("Umowa najmu", tekst))
    sh("chown", "1000:1000", f"{Z_K1}/{nazwa}")


def ma(nazwa, tekst):
    try:
        with zipfile.ZipFile(f"{Z_K1}/{nazwa}") as z:
            return tekst.encode() in z.read("word/document.xml")
    except (OSError, KeyError, zipfile.BadZipFile):  # LibreOffice is writing it
        return False


def otworz(nazwa):
    libreoffice(f"file:///home/k1/Z%20K1/{nazwa}")
    ok = czekaj(lambda: any(nazwa in t for t in tytuly()))
    time.sleep(4)
    return ok


def wpisz(tekst):  # into the document on top, and saved
    pisz(tekst)
    klawisz(31, ctrl=True)


docx("pierwszy.docx", "PIERWSZY DOKUMENT")
docx("drugi.docx", "DRUGI DOKUMENT")
czekaj(lambda: len(tytuly()) > 0)
time.sleep(3)
sprawdz("pierwszy dokument otwarty", otworz("pierwszy.docx"))
sprawdz("drugi dokument otwarty", otworz("drugi.docx"))
log_f.flush()
wys = [int(h) for h in re.findall(r"set_window_geometry\(0, 0, 1024, (\d+)\)",
                                  open(f"{praca}/firefox.log", errors="replace").read())]
sprawdz("okna dokumentów nie wyższe niż ekran strefy", len(wys) > 0 and wys[-1] <= 700 and wys[-2] <= 700)
klik(572, 12)
time.sleep(2)
zrzut("dokumenty-menu-okno")
klik(600, 88)
time.sleep(3)
zrzut("dokumenty-pierwszy")
wpisz("aaa")
sprawdz("menu „Okno” → pierwszy dokument: na wierzchu, klawisze idą do niego",
        czekaj(lambda: ma("pierwszy.docx", "aaa")) and not ma("drugi.docx", "aaa"))
libreoffice("file:///home/k1/Z%20K1/drugi.docx")
time.sleep(6)
zrzut("dokumenty-drugi")
wpisz("bbb")
sprawdz("drugi dokument otwarty jeszcze raz: jego okno wraca na wierzch",
        czekaj(lambda: ma("drugi.docx", "bbb")) and not ma("pierwszy.docx", "bbb"))
