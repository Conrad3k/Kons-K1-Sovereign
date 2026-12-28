#!/bin/sh
# Test Spotify ze Sklepu (0.32.6, ADR 0132; powtarzalny): to samo stanowisko co test-discord.sh — obraz testowy z dyskami
# „k1-test-sklep” i „k1-test-spotify” (scenariusz programu testowego: testy/system/t_paczka.c), pusta K1-DANE i karta w sieci
# QEMU. Serwer HTTPS na „routerze” udaje Sklep (katalog z warstwą Spotify, jak ją buduje wydanie) i repozytorium Spotify dla
# Debiana: spis „Packages” z wersją, rozmiarem i SHA-256 oraz pakiety .deb. W pakiecie zamiast Spotify jest mały program
# (testy/strefa/spotify_probny.c), który mówi kodem wyjścia, czy dostał argumenty, język, proxy, dźwięk, szynę sesji
# (bez niej okno prawdziwego Spotify nie powstaje), kartę sieciową i ustawienia K1. Prawdziwego Spotify CI nie uruchamia (konto, internet —
# ADR 0064); sprawdza go stanowisko (testy/stanowisko/spotify.py) i właściciel na laptopie.
#   0. instalacja Spotify ze Sklepu
#   1. NEGATYWNE: pierwszy start bez odpowiedzi producenta; potem spis z dwiema wersjami — pobrana nowsza, 1.0.1 (kod 51);
#      linki jak przy logowaniu (ADR 0133): Firefox z warstwy przeglądarki otwiera adres jako inny użytkownik, a po odpowiedzi
#      na 127.0.0.1 sam się zamyka; NEGATYWNE: adres, który nie jest https, odrzucony
#   2. ta sama wersja — bez pobierania (kod 51), przywrócone stałe ustawienia proxy po ich zmianie w starcie 1
#   3. NEGATYWNE: pakiet 1.0.3 z inną sumą niż w spisie — odrzucony, zostaje 1.0.1
#   4. NEGATYWNE: pakiet 1.0.3 z „..” w nazwie — odrzucony, zostaje 1.0.1
#   5. NEGATYWNE: spis, który wskazuje plik poza repozytorium — odrzucony, zostaje 1.0.1
#   6. pakiet 1.0.2 — program zajmuje cały dysk sesji, a dysk rośnie do końca, do 4 GiB (kod 52)
#   7. NEGATYWNE: na pełnym dysku zły pakiet 1.0.3 — stara wersja zostaje, bo znika dopiero po sprawdzeniu nowej (kod 52)
#   8. na pełnym dysku dobry pakiet 1.0.4 — mimo braku miejsca na dwie wersje aktualizacja się udaje (kod 51)
#   9. bez odpowiedzi producenta — wersja z dysku 1.0.4 (kod 51)
#  10. Menu Start i Ustawienia → Aplikacje: Spotify z ikoną, bez przełącznika „Mikrofon”; Sklep po polsku i angielsku (zrzuty)
#   + w logu K1 żadnego adresu serwera (niezmiennik 8), K1 żyje.
# Poza pełnym kompletem (scripts/testy.sh, CI): uruchamia go czat, który pracuje nad tą aplikacją (decyzja właściciela
# 2026-12-02). Bez KVM ok. 15 min. Dowody: build/testy/spotify.log i spotify-*.png.
. "$(dirname "$0")/wspolne.sh"
serwer_8443 # the test server's port, one test at a time (wspolne.sh)
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-3600}
mkdir -p "$TESTY"; rm -f "$TESTY"/spotify*
CMDLINE="$(cat "$K1_REPO/jadro/cmdline")"
OBRAZ=$K1_WYNIK/k1-sklep-spotify.img
KATALOG=$K1_WYNIK/sklep-test-spotify.bin
for f in "$OBRAZ" "$OBRAZ.linia" "$KATALOG" "$K1_WYNIK/rdzen-test.squashfs" "$K1_WYNIK/strefa-baza.img" "$K1_WYNIK/strefa-przegladarka.img" \
    "$K1_BUDOWA/obj/spotify-probny-1" "$K1_BUDOWA/obj/spotify-probny-2"; do
    [ -f "$f" ] || blad "brak $f — najpierw scripts/zbuduj.sh"
done
command -v openssl >/dev/null || blad "brak openssl (certyfikat serwera testowego)"
EMULACJA=--emulacja
if [ -w /dev/kvm ] && grep -qsE '^(1|Y)$' /sys/module/kvm_intel/parameters/nested /sys/module/kvm_amd/parameters/nested; then
    EMULACJA=
fi
ZNAK=$TESTY/spotify-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
DANE=$TESTY/spotify-dane.img
truncate -s 260M "$DANE"
printf 'label: gpt\nstart=2048, size=524288, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -subj /CN=k1-test -days 2 \
    -keyout "$TESTY/spotify-klucz.pem" -out "$TESTY/spotify-cert.pem" 2>/dev/null || blad "certyfikat testowy"

cat > "$K1_BUDOWA/spotify.py" <<'PY'
import hashlib, http.server, io, os, re, ssl, subprocess, sys, tarfile, threading
sys.path.insert(0, os.environ["K1_TESTY_PY"])
import k1jezyk
from k1qemu import Maszyna
repo, out, limit, cmdline, znak, dane_img, obraz, katalog, probny, galaz = sys.argv[1:11]
limit = float(limit)
emulacja = sys.argv[11:]
KATALOG = open(katalog, "rb").read()
OBRAZ = open(obraz, "rb").read()
SCIEZKA_KAT = "/download/k1-sklep/k1-sklep2-beta.bin" if galaz == "beta" else "/download/k1-sklep/k1-sklep2.bin"
SCIEZKA_OBR = f"/download/k1-sklep/k1-sklep-spotify-{open(obraz + '.linia').read()[:16]}.img"
REPO = "/spotify/"  # gosc/aplikacja_zrodlo.c: ADRES_TESTU + <obraz>/, then as in the maker's repository
SPIS = REPO + "dists/stable/non-free/binary-amd64/Packages"


def paczka(program, zla=False):  # a .deb as Spotify makes it: the program's folder among other files, a link in usr/bin
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode="w:gz", format=tarfile.GNU_FORMAT) as t:
        def dodaj(nazwa, dane=None, tryb=0o644, link=None):
            i = tarfile.TarInfo(nazwa)
            i.type = tarfile.SYMTYPE if link else tarfile.DIRTYPE if dane is None else tarfile.REGTYPE
            i.size, i.mode, i.mtime, i.linkname = len(dane or b""), tryb, 1764000000, link or ""
            t.addfile(i, io.BytesIO(dane or b""))
        for k in ("./", "./usr/", "./usr/bin/", "./usr/share/", "./usr/share/spotify/", "./usr/share/spotify/Apps/"):
            dodaj(k, tryb=0o755)
        dodaj("./usr/bin/spotify", link="../share/spotify/spotify")
        dodaj("./usr/share/spotify/Apps/login.spa", b"PK" * 5000)
        dodaj("./usr/share/spotify/spotify", open(program, "rb").read(), 0o755)
        if zla:
            dodaj("./usr/share/spotify/../../../poza", b"x")
    pliki = [("debian-binary", b"2.0\n"), ("control.tar.gz", b"\x1f\x8b" + b"0" * 21), ("data.tar.gz", b.getvalue())]
    return b"!<arch>\n" + b"".join(f"{n:<16}{1764000000:<12}{0:<6}{0:<6}{'100644':<8}{len(d):<10}`\n".encode() + d +
                                   (b"\n" if len(d) % 2 else b"") for n, d in pliki)


def wpis(w, dane, suma=None, plik=None):
    plik = plik or f"pool/non-free/s/spotify-client/spotify-client_{w}_amd64.deb"
    return (f"Package: spotify-client\nArchitecture: amd64\nVersion: 1:{w}\nInstalled-Size: 400000\n"
            f"Filename: {plik}\nSize: {len(dane)}\nSHA256: {suma or hashlib.sha256(dane).hexdigest()}\n"
            "Description: a program\n")


W = {n: f"1.0.{n}.100.gabcdef0" for n in range(5)}
DOBRE = {1: paczka(probny + "1"), 2: paczka(probny + "2"), 4: paczka(probny + "1")}
ZLA = paczka(probny + "1", zla=True)
STARY = wpis(W[0], b"stary")
INNA_SUMA = (STARY + "\n" + wpis(W[3], DOBRE[1], "0" * 64), DOBRE[1])
# what the maker answers each time: None (404), or its list and the newest package
ODP = [None, (STARY + "\n" + wpis(W[1], DOBRE[1]), DOBRE[1]),  # start 1: no answer; 10 s later the list of two versions
       (wpis(W[1], DOBRE[1]) + "\n" + STARY, DOBRE[1]),        # start 2: the same, in the other order
       INNA_SUMA,                                              # start 3: a package other than its list says
       (wpis(W[3], ZLA), ZLA),                                 # start 4: a package that breaks the rules
       (wpis(W[3], DOBRE[1], plik="pool/../../poza.deb"), b""),  # start 5: a list that leads out of the repository
       (wpis(W[2], DOBRE[2]), DOBRE[2]),                       # start 6: a good one, which fills the disk
       INNA_SUMA,                                              # start 7: a bad one, on the full disk
       (wpis(W[4], DOBRE[4]), DOBRE[4]),                       # start 8: a good one, on the full disk
       None]                                                   # start 9: no answer
dane = {"pytania": 0, "paczki": [], "obrazy": 0}


class Serwer(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def odpowiedz(self, kod, b=b""):
        self.send_response(kod)
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        if self.path.startswith("/k1/"):  # 0.20.0 (ADR 0087): K1's one source of releases — this server is it
            self.path = self.path[len("/k1"):]
        if self.path == SCIEZKA_KAT:
            return self.odpowiedz(200, KATALOG)
        if self.path == SCIEZKA_OBR:
            dane["obrazy"] += 1
            return self.odpowiedz(200, OBRAZ)
        if self.path == SPIS:
            o = ODP[dane["pytania"]] if dane["pytania"] < len(ODP) else None
            dane["pytania"] += 1
            return self.odpowiedz(404) if o is None else self.odpowiedz(200, o[0].encode())
        m = re.fullmatch(REPO + r"pool/non-free/s/spotify-client/spotify-client_([0-9a-z.]+)_amd64\.deb", self.path)
        if m and dane["pytania"] and ODP[dane["pytania"] - 1]:
            dane["paczki"].append(m.group(1))
            return self.odpowiedz(200, ODP[dane["pytania"] - 1][1])
        self.odpowiedz(404)


serwer = http.server.ThreadingHTTPServer(("127.0.0.1", 8443), Serwer)
kontekst = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
kontekst.load_cert_chain(f"{out}/spotify-cert.pem", f"{out}/spotify-klucz.pem")
serwer.socket = kontekst.wrap_socket(serwer.socket, server_side=True)
threading.Thread(target=serwer.serve_forever, daemon=True).start()


def dysk(nr, serial):  # 0x1b and 0x1c are the zones' images (uruchom-qemu.sh)
    return (f"-drive if=none,id=znak{nr},file={znak},format=raw,readonly=on "
            f"-device virtio-blk-pci,drive=znak{nr},serial={serial},addr={(0x1a, 0x1d, 0x1e)[nr]:#x} ")


SPRZET = ("-netdev user,id=n0 -device e1000e,netdev=n0 " + dysk(0, "k1-test-opis") + dysk(1, "k1-test-spotify") +
          dysk(2, "k1-test-sklep") + f"-drive if=none,id=dane,file={dane_img},format=raw -device ide-hd,drive=dane,bus=ide.0")
log, mon = f"{out}/spotify.log", f"{out}/spotify.sock"
qemu = subprocess.Popen([f"{repo}/scripts/uruchom-qemu.sh", "--obraz", f"{repo}/build/wynik/rdzen-test.squashfs",
                         "--obraz-strefy", f"{repo}/build/wynik/strefa-baza.img,{repo}/build/wynik/strefa-przegladarka.img",
                         "--cmdline", cmdline, "--log", log, "--monitor", mon, "--czas", str(int(limit)), "--pamiec", "2048", "--qemu", SPRZET] + emulacja)
q = Maszyna(log, mon, out, limit, "spotify")
czekaj, sprawdz = q.czekaj, q.sprawdz
APL = r"K1-GOSC: aplikacja: "


def start(n, kod, *wzory):  # start n ended with `kod`, and each of the patterns is in the log
    s = czekaj(rf"K1-TEST: spotify: start {n} skończony", czas=limit * 0.15)
    od = re.search(rf"K1-TEST: spotify: start {n}$", q.tekst(), re.M)
    if s is None or od is None:
        return False
    t = q.tekst()[od.start():]
    return all(re.search(w, t) for w in (rf"program strefy zakończony \(kod {kod}\)",) + wzory)


sprawdz("obraz testowy w trybie testu Spotify, K1 ma sieć", czekaj(r"K1-TEST: spotify: test paczki producenta, sieć jest", czas=900))
sprawdz("instalacja Spotify ze Sklepu: katalog, warstwa w skarbcu",
        czekaj(r"K1-TEST: spotify: instalacja: zainstalowana", czas=limit * 0.3) and
        czekaj(r"K1-NADZORCA: sklep: Spotify — obraz zainstalowany w skarbcu", czas=10))
sprawdz("NEGATYWNE: pierwszy start bez odpowiedzi producenta — czeka na internet i pyta znowu",
        czekaj(APL + "pierwszy start bez sieci — czekam", czas=900))
sprawdz("start 1: ze spisu dwóch wersji nowsza, 1.0.1; dźwięk, szyna sesji, język, proxy i ustawienia K1 jak dla Spotify",
        start(1, 51, APL + r"wersja 1\.0\.1\.100\.gabcdef0 gotowa", r"K1-GOSC: szyna sesji gotowa",
              r"serwer PulseAudio gotowy", APL + r"ustawienia K1 zapisane \(pierwszy start\)",
              APL + r"stałe ustawienia K1 zapisane"))
sprawdz("karta sieciowa bez drogi na zewnątrz (bez niej Spotify mówi „accounts:4”)",
        q.ile(r"K1-GOSC: karta k1siec gotowa \(bez drogi na zewnątrz\)") >= 1)
LINKI = (r"warstwa aplikacji nałożona na obraz bazowy, pod nią przeglądarka", r"linki: adres odrzucony",
         r"linki: przeglądarka uruchomiona \(logowanie — aplikacja czeka na odpowiedź\)",
         r"linki: aplikacja ma odpowiedź — przeglądarka zaraz się zamknie", r"linki: przeglądarka zamknięta")
sprawdz("linki: adres logowania otwarty w przeglądarce tej strefy, po odpowiedzi zamknięta; NEGATYWNE: plik zamiast https",
        all(q.ile("K1-GOSC: " + w) == (1 if w.startswith("linki") else q.ile("K1-GOSC: warstwa aplikacji")) for w in LINKI),
        str([q.ile("K1-GOSC: " + w) for w in LINKI]))
sprawdz("start 2: ta sama wersja — bez pobierania; przywrócone stałe ustawienia proxy",
        start(2, 51, APL + r"wersja 1\.0\.1\.100\.gabcdef0 na dysku jest najnowsza — bez pobierania",
              APL + r"stałe ustawienia K1 zapisane"))
ZOSTAJE = APL + r"zostaje wersja z dysku 1\.0\.{}\.100\.gabcdef0"
sprawdz("NEGATYWNE: start 3 — pakiet z inną sumą niż w spisie odrzucony, zostaje 1.0.1",
        start(3, 51, APL + r"paczka wersji 1\.0\.3\.100\.gabcdef0 odrzucona \(błąd 4\)", ZOSTAJE.format(1)))
sprawdz("NEGATYWNE: start 4 — pakiet z „..” w nazwie odrzucony, zostaje 1.0.1",
        start(4, 51, APL + r"paczka wersji 1\.0\.3\.100\.gabcdef0 odrzucona \(błąd 6\)", ZOSTAJE.format(1)))
sprawdz("NEGATYWNE: start 5 — spis, który wskazuje plik poza repozytorium, odrzucony, zostaje 1.0.1",
        start(5, 51, APL + "spis repozytorium producenta bez dobrej paczki",
              APL + r"bez odpowiedzi producenta — wersja z dysku 1\.0\.1"))
sprawdz("start 6: nowa wersja 1.0.2; program zajmuje cały dysk sesji, a dysk rośnie do 4 GiB",
        start(6, 52, APL + r"wersja 1\.0\.2\.100\.gabcdef0 gotowa",
              r"EXT4-fs \(vdb\): resized filesystem to 1048576"))  # the program ends at once: no line of gosc's own then
sprawdz("NEGATYWNE: start 7 — zły pakiet na pełnym dysku: działająca wersja 1.0.2 zostaje",
        start(7, 52, r"odrzucona \(błąd 4\)", ZOSTAJE.format(2)) and q.ile("stara usunięta przed zapisem nowej") == 0)
sprawdz("start 8: dobry pakiet na pełnym dysku — aktualizacja do 1.0.4 mimo braku miejsca na dwie wersje",
        start(8, 51, r"za mało miejsca na dwie wersje \(wolne \d+ MiB\) — stara usunięta przed zapisem nowej",
              APL + r"wersja 1\.0\.4\.100\.gabcdef0 gotowa"))
sprawdz("start 9: bez odpowiedzi producenta — wersja z dysku 1.0.4",
        start(9, 51, APL + r"bez odpowiedzi producenta — wersja z dysku 1\.0\.4"))
sprawdz("stałe ustawienia K1 zapisane tylko przy pierwszym starcie i po zmianie (nie przy każdym otwarciu)",
        q.ile(APL + r"stałe ustawienia K1 zapisane") == 2, str(q.ile(APL + r"stałe ustawienia K1 zapisane")))
sprawdz("machine-id sesji: zapisany przy pierwszym starcie, wczytany z dysku przy kolejnych 8 uruchomieniach",
        q.ile(r"K1-GOSC: machine-id: nowy, zapisany na dysku sesji") == 1 and
        q.ile(r"K1-GOSC: machine-id: wczytany z dysku sesji") == 8,
        f"nowy={q.ile(r'K1-GOSC: machine-id: nowy, zapisany na dysku sesji')} wczytany={q.ile(r'K1-GOSC: machine-id: wczytany z dysku sesji')}")
sprawdz("serwer: warstwa raz, pakiety tylko wtedy, gdy trzeba", dane["obrazy"] == 1 and
        dane["paczki"] == [W[n] for n in (1, 3, 3, 2, 3, 4)], f"{dane}")
czekaj(r"K1-TEST: spotify: koniec scenariusza", czas=600)
q.klik_w("Pasek", "Start", "ikona", czas=60)
sprawdz("Menu Start: wiersz Spotify", q.czekaj_na_element("Menu Start", "Wyłącz", czas=60) and
        q.przewin_do("Menu Start", "Spotify") is not None)
q.zrzut("spotify-menu")
q.klik_w("Pasek", "Ustawienia", czas=60)
for _ in range(3):
    q.klik_w("Ustawienia", "Aplikacje", "zakladka", czas=60)
    if q.czekaj_na(lambda: (q.element("Ustawienia", "Aplikacje", "zakladka") or {"stan": 0})["stan"] & 1, 10):
        break
def nazwy():
    return [e["nazwa"] for e in (q.element("Ustawienia") or {"elementy": []})["elementy"]]


sprawdz("Ustawienia → Aplikacje: karta Spotify, bez przełącznika „Mikrofon”",
        q.czekaj_na(lambda: any(n.endswith(" 9") for n in nazwy()), 60) and "Mikrofon 9" not in nazwy(), str(nazwy()))
q.zrzut("spotify-ustawienia")


def okno_sklepu(jezyk):  # the card of Spotify in the Sklep
    q.klik_w("Pasek", "Start", "ikona", czas=60)
    q.czekaj_na_element("Menu Start", "Wyłącz", czas=60)
    q.przewin_do("Menu Start", "Sklep")
    q.klik_w("Menu Start", "Sklep", "wiersz")
    ok = q.czekaj_na_element("Sklep", "Spotify", czas=120) and q.klik_w("Sklep", "Spotify") and \
        q.czekaj_na_element("Sklep", "Otwórz", czas=60)
    q.zrzut(f"spotify-sklep-{jezyk}")
    return ok


sprawdz("Sklep: Spotify na liście i jego karta, po polsku", okno_sklepu("pl"))
n = q.ile(r"K1-NADZORCA: język: angielski")
q.klik_w("Pasek", "Ustawienia", czas=60)
q.klik_w("Ustawienia", "Wygląd", "zakladka", czas=60)
q.klik_w("Ustawienia", "English", czas=60)
q.angielski = k1jezyk.tabela()
sprawdz("…i po angielsku", czekaj(r"K1-NADZORCA: język: angielski", od=n, czas=60) and okno_sklepu("en"))
t = q.tekst()
sprawdz("K1 żyje: bez paniki jądra, zabronionych wywołań i awarii usług", "Kernel panic" not in t and
        "zabronione wywołanie" not in t and "K1-TEST: spotify: koniec scenariusza" in t)
sprawdz("w logu K1 żadnego adresu serwera ani linku (niezmiennik 8)", "10.0.2.2" not in t and "spotify.com" not in t and "k1.test" not in t and
        re.search(r"(?<![\d.])8443(?!\d)", t) is None)
q.monitor("quit")
qemu.wait()
q.koniec(wylacz=False)
PY

echo "[k1] test Spotify ze Sklepu (0.32.6): repozytorium producenta, wersje, złe pakiety, pełny dysk, linki"
r=0
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/spotify.py" "$K1_REPO" "$TESTY" "$CZAS" "$CMDLINE" "$ZNAK" "$DANE" \
    "$OBRAZ" "$KATALOG" "$K1_BUDOWA/obj/spotify-probny-" "$K1_GALAZ" $EMULACJA || r=1
if [ $r -eq 0 ]; then info "spotify: wszystko zaliczone"; else echo "[k1] spotify: BŁĄD (log: $TESTY/spotify.log)"; fi
exit $r
