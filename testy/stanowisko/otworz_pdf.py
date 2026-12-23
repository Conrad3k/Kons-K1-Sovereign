# K1 — the host stand's scenario for 0.28.7: a PDF from Pliki in the real Firefox when the browser was closed. gosc starts it
# with the file's address as an argument (gosc/aplikacja_pliki.c); a file that comes later goes to the compositor 5 s after
# the first window (its address bar takes no keys before), and several at once wait there for their turn — each gets its
# own tab (kompozytor/wpis.c). Before 0.28.7 the browser started and the file was gone. Run: scripts/stanowisko.sh testy/stanowisko/otworz_pdf.py
Z_K1 = f"{ROOT}/home/k1/Z K1"


def pdf(nazwa):  # one page with a line of text
    ob = [b"<</Type/Catalog/Pages 2 0 R>>", b"<</Type/Pages/Kids[3 0 R]/Count 1>>",
          b"<</Type/Page/Parent 2 0 R/MediaBox[0 0 300 200]/Contents 4 0 R/Resources<</Font<</F 5 0 R>>>>>>",
          b"<</Length 44>>stream\nBT /F 24 Tf 40 100 Td (Umowa najmu) Tj ET   \nendstream",
          b"<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>"]
    t, gdzie = b"%PDF-1.4\n", []
    for i, o in enumerate(ob):
        gdzie.append(len(t))
        t += b"%d 0 obj" % (i + 1) + o + b"endobj\n"
    x = len(t)
    t += b"xref\n0 6\n0000000000 65535 f \n" + b"".join(b"%010d 00000 n \n" % g for g in gdzie)
    t += b"trailer<</Size 6/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n" % x
    with open(f"{Z_K1}/{nazwa}", "wb") as f:
        f.write(t)
    os.chown(f"{Z_K1}/{nazwa}", 1000, 1000)
    return "file:///home/k1/Z%20K1/" + nazwa


def kolejka(*linie):
    fd = os.open(f"{ROOT}/run/k1/otworz", os.O_WRONLY | os.O_NONBLOCK)
    os.write(fd, "".join(l + "\n" for l in linie).encode())
    os.close(fd)


def tytuly():
    log_f.flush()
    return re.findall(r'set_title\("([^"]*)', open(f"{praca}/firefox.log", errors="replace").read())


def czekaj(war, s=60):
    for _ in range(s * 5):
        if war():
            return True
        time.sleep(0.2)
    return False


def od_nowa(*pliki):  # the browser closed and started again, as gosc does it
    global ff
    ff.terminate()
    ff.wait(20)
    time.sleep(1)
    return len(tytuly()), lambda: subprocess.Popen(
        ["/usr/sbin/chroot", "--userspec=1000:1000", ROOT, "/usr/bin/firefox-esr", "--no-remote", "--profile", "/home/k1/profil",
         *pliki], stdout=log_f, stderr=log_f, env=env_p)


adresy = [pdf(n) for n in ("umowa.pdf", "druga.pdf", "trzecia.pdf", "czwarta.pdf", "piata.pdf")]
przed, start = od_nowa(adresy[0])
ff = start()
sprawdz("przeglądarka zamknięta: start z plikiem — PDF jest w oknie", czekaj(lambda: any("umowa.pdf" in t for t in tytuly()[przed:])))
time.sleep(5)
zrzut("pdf-start")

przed = len(tytuly())
kolejka(*adresy[1:4])
sprawdz("trzy pliki naraz: trzy karty, żaden nie zginął",
        czekaj(lambda: all(any(n in t for t in tytuly()[przed:]) for n in ("druga.pdf", "trzecia.pdf", "czwarta.pdf")), 30))

przed, start = od_nowa()
ff = start()
czekaj(lambda: len(tytuly()) > przed)
time.sleep(5)  # as gosc: PRZEGLADARKA_MS
kolejka(adresy[4])
ok = czekaj(lambda: any("piata.pdf" in t for t in tytuly()[przed:]))
print("  tytuły:", tytuly()[przed:], flush=True)
sprawdz("plik przyszedł, gdy przeglądarka już ruszyła: otwiera się w nowej karcie", ok)
time.sleep(2)
zrzut("pdf-potem")
