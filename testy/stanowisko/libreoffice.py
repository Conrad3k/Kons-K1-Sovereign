# K1 — the stand's scenario (0.28.5, ADR 0104): the real LibreOffice in the zone's compositor, as gosc starts it — its
# start window in K1's language with none of its own first-start windows, a .docx from Pliki opened in it (the program
# started again with the file), Ctrl+S that keeps the format and asks nothing, the question about what is not saved when
# K1 asks its window to close. Run: K1_LIBREOFFICE=1 scripts/stanowisko.sh testy/stanowisko/libreoffice.py
import signal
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


with zipfile.ZipFile(f"{Z_K1}/umowa.docx", "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("[Content_Types].xml", TYPY)
    z.writestr("_rels/.rels", LACZA)
    z.writestr("word/document.xml", TRESC)
sh("chown", "1000:1000", f"{Z_K1}/umowa.docx")
sprawdz("okno startowe LibreOffice", czekaj(lambda: len(tytuly()) > 0))
time.sleep(3)
zrzut("lo-1-start")
p = libreoffice("file:///home/k1/Z%20K1/umowa.docx")
sprawdz("umowa.docx otwarta w tym samym programie", czekaj(lambda: any("umowa.docx" in t for t in tytuly())))
time.sleep(4)
zrzut("lo-2-dokument")
sprawdz("drugi proces oddał plik i skończył się", czekaj(lambda: p.poll() is not None, 10))
przed = os.stat(f"{Z_K1}/umowa.docx")
klik(500, 420)
pisz("podpis")
klawisz(31, ctrl=True)
sprawdz("Ctrl+S zapisuje plik bez pytania",
        czekaj(lambda: os.stat(f"{Z_K1}/umowa.docx").st_mtime_ns != przed.st_mtime_ns, 15))
time.sleep(1)
with zipfile.ZipFile(f"{Z_K1}/umowa.docx") as z:
    sprawdz("dalej .docx, z dopisanym słowem", b"podpis" in z.read("word/document.xml"))
print("  pliki w Z K1:", sorted(os.listdir(Z_K1)), "ten sam i-węzeł:", os.stat(f"{Z_K1}/umowa.docx").st_ino == przed.st_ino)
zrzut("lo-3-zapisany")
pisz("drugi")
komp.send_signal(signal.SIGUSR1)
time.sleep(3)
zrzut("lo-4-pytanie")
sprawdz("niezapisany dokument: LibreOffice pyta, zamiast się zamknąć", ff.poll() is None)
klawisz(1)
time.sleep(1)
zrzut("lo-5-po-anuluj")
klawisz(31, ctrl=True)
time.sleep(3)
komp.send_signal(signal.SIGUSR1)
sprawdz("zapisany dokument: LibreOffice zamyka się sam", czekaj(lambda: ff.poll() is not None, 20))
print("  kod wyjścia:", ff.poll(), "tytuły:", tytuly()[-6:])
