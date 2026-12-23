#!/bin/sh
# Test LibreOffice ze Sklepu przez cały system (0.28.5, ADR 0104, 0105; powtarzalny): obraz testowy z dyskami
# „k1-test-sklep” (serwer testowy w nadzorcy), „k1-test-okna-sklepu” (skrypt klika od początku) i „k1-test-opis” (opis
# ekranu), pustą K1-DANE i kartą w sieci QEMU. Serwer HTTPS na „routerze” udaje Sklep: katalog i prawdziwa warstwa
# LibreOffice z budowy (build/wynik/k1-sklep-libreoffice.img).
#   1. Sklep: „Zainstaluj” → warstwa w skarbcu, ikona na pasku; „Otwórz” → okno LibreOffice (okno startowe programu)
#   2. Ctrl+N, tekst, Ctrl+S → okno K1 „Zapisz z LibreOffice w Plikach” (nie okno programu): nazwa, Dokumenty → plik jest
#      w Plikach bez pytania; na środku paska okna przycisk „Pliki”
#   3. jeszcze zmiana, Ctrl+S → ten sam plik w Plikach (bez okna i bez pytania)
#   4. po zamknięciu programu: Pliki → Dokumenty → dwuklik → LibreOffice otwiera ten dokument; zmiana, Ctrl+S → zapis
#      w oryginale, a w Koszu jedna wersja sprzed otwarcia; drugi Ctrl+S — w Koszu dalej jedna
#   5. Ctrl+O → okno K1 z plikami: Esc (program nic nie dostaje), potem wybrany plik; przycisk „Pliki” na pasku → panel
#   + w logu K1 żadnej nazwy pliku (niezmiennik 8), K1 żyje.
# Poza pełnym kompletem (scripts/testy.sh, CI): test aplikacji ze Sklepu uruchamia czat, który nad nią pracuje (decyzja
# właściciela 2026-12-02 — AGENTS.md, „Środowisko i testy”). Bez KVM (emulacja QEMU, kontener) — ten sam scenariusz,
# dużo wolniej. K1_LIBREOFFICE_DYSK=<plik> — dysk danych z LibreOffice już zainstalowanym: gdy pliku nie ma, test go zapisuje
# po instalacji, gdy jest — zaczyna od pulpitu (kolejne przebiegi przy pracy nad aplikacją). Dowody: build/testy/libreoffice.log, zrzuty build/testy/libreoffice-*.png.
. "$(dirname "$0")/wspolne.sh"
serwer_8443 # the test server's port, one test at a time (wspolne.sh)
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-7200}
mkdir -p "$TESTY"; rm -f "$TESTY"/libreoffice*
CMDLINE="$(cat "$K1_REPO/jadro/cmdline")"
OBRAZ=$K1_WYNIK/k1-sklep-libreoffice.img
KATALOG=$K1_WYNIK/sklep-test-libreoffice.bin
for f in "$OBRAZ" "$OBRAZ.linia" "$KATALOG" "$K1_WYNIK/rdzen-test.squashfs" "$K1_WYNIK/strefa-baza.img"; do
    [ -f "$f" ] || blad "brak $f — najpierw scripts/zbuduj.sh"
done
command -v openssl >/dev/null || blad "brak openssl (certyfikat serwera testowego)"
EMULACJA=--emulacja
if [ -w /dev/kvm ] && grep -qsE '^(1|Y)$' /sys/module/kvm_intel/parameters/nested /sys/module/kvm_amd/parameters/nested; then
    EMULACJA=
fi
ZNAK=$TESTY/libreoffice-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
DANE=$TESTY/libreoffice-dane.img
rm -f "$DANE"
if [ -f "${K1_LIBREOFFICE_DYSK:-}" ]; then
    cp --sparse=always "$K1_LIBREOFFICE_DYSK" "$DANE"
else
    truncate -s 1100M "$DANE"
    printf 'label: gpt\nstart=2048, size=2248704, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
fi
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -subj /CN=k1-test -days 2 \
    -keyout "$TESTY/libreoffice-klucz.pem" -out "$TESTY/libreoffice-cert.pem" 2>/dev/null || blad "certyfikat testowy"

cat > "$K1_BUDOWA/libreoffice.py" <<'PY'
import http.server, os, re, ssl, subprocess, sys, threading, time
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
repo, out, limit, cmdline, znak, dane_img, obraz, katalog, galaz = sys.argv[1:10]
limit, emulacja = float(limit), sys.argv[10:]
OBRAZ, KATALOG = open(obraz, "rb").read(), open(katalog, "rb").read()
SCIEZKA_KAT = "/download/k1-sklep/k1-sklep2-beta.bin" if galaz == "beta" else "/download/k1-sklep/k1-sklep2.bin"
SCIEZKA_OBR = f"/download/k1-sklep/k1-sklep-libreoffice-{open(obraz + '.linia').read()[:16]}.img"


class Serwer(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        p = self.path[len("/k1"):] if self.path.startswith("/k1/") else self.path  # ADR 0087: K1's source of releases
        b = {SCIEZKA_KAT: KATALOG, SCIEZKA_OBR: OBRAZ}.get(p)
        self.send_response(200 if b is not None else 404)
        self.send_header("Content-Length", str(len(b or b"")))
        self.end_headers()
        for i in range(0, len(b or b""), 1 << 18):
            self.wfile.write(b[i:i + (1 << 18)])
            if emulacja:  # ~8 MB/s: at full speed the emulated processor sometimes gave up (docs/PULAPKI.md)
                time.sleep(0.03)


serwer = http.server.ThreadingHTTPServer(("127.0.0.1", 8443), Serwer)
kontekst = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
kontekst.load_cert_chain(f"{out}/libreoffice-cert.pem", f"{out}/libreoffice-klucz.pem")
serwer.socket = kontekst.wrap_socket(serwer.socket, server_side=True)
threading.Thread(target=serwer.serve_forever, daemon=True).start()

DYSKI = "-netdev user,id=n0 -device e1000e,netdev=n0"
for i, s in enumerate(("k1-test-sklep", "k1-test-okna-sklepu", "k1-test-opis")):
    DYSKI += (f" -drive if=none,id=znak{i},file={znak},format=raw,readonly=on "
              f"-device virtio-blk-pci,drive=znak{i},serial={s},addr={0x1c + i:#x}")
DYSKI += f" -drive if=none,id=dane,file={dane_img},format=raw -device ide-hd,drive=dane,bus=ide.0"
log, mon = f"{out}/libreoffice.log", f"{out}/libreoffice.sock"
qemu = subprocess.Popen([f"{repo}/scripts/uruchom-qemu.sh", "--obraz", f"{repo}/build/wynik/rdzen-test.squashfs",
                         "--obraz-strefy", f"{repo}/build/wynik/strefa-baza.img", "--cmdline", cmdline, "--log", log,
                         "--monitor", mon, "--czas", str(int(limit)), "--pamiec", "4096", "--qemu", DYSKI] + emulacja)
q = Maszyna(log, mon, out, limit, "libreoffice")
czekaj, sprawdz, pisz = q.czekaj, q.sprawdz, q.pisz
POWOLI = 1800 if emulacja else 300  # LibreOffice's start; every step that waits for the program in its zone
OKNO_STREFY = r"K1-EKRAN: okno (\d+) \(strefa\) (\d+)x(\d+) w (\d+),(\d+)"
OKNO_WYBOR = r"K1-EKRAN: okno (\d+) \(wybor\) (\d+)x(\d+) w (\d+),(\d+)"
GOTOWE = r"K1-STREFA: gość: okno przeglądarki po [\d.]+ s"  # the program's first window with a picture (sterowanie.c)
KONIEC = r"K1-NADZORCA: strefa-8 zakończył pracę, kod (\d+)"
ZAPISANY = r"K1-NADZORCA: strefa 8: plik \d+ — zapisany"


def okno_programu(co, n):
    """LibreOffice's window number n+1 is there and draws; the zone's window of ekran or None."""
    o = czekaj(OKNO_STREFY, od=n, czas=POWOLI)
    ok = o is not None and czekaj(GOTOWE, od=n, czas=POWOLI) is not None and \
        q.czekaj_na_element("LibreOffice", "Pliki", czas=60) is not None
    sprawdz(co, ok, o and o.group(0) or "brak okna")
    return o


def w_programie(tekst):
    pisz(*(("spc" if z == " " else z) for z in tekst))


DYSK = os.environ.get("K1_LIBREOFFICE_DYSK", "")


def instalacja():
    q.klik_w("Pasek", "Start", "ikona", czas=120)
    q.klik_w("Menu Start", "Sklep", czas=60)
    sprawdz("Sklep: LibreOffice w katalogu",
            czekaj(r"K1-NADZORCA: sklep: LibreOffice — obraz gotowy do instalacji", czas=600) and
            q.czekaj_na_element("Sklep", "LibreOffice", czas=300))
    q.zrzut("1-sklep")
    q.klik_w("Sklep", "LibreOffice")
    q.zrzut("2-karta")
    q.klik_w("Sklep", "Zainstaluj", czas=300)
    q.klik_w("Sklep", "Dokument PDF", czas=120)  # 0.28.7: "Co ma otwierać LibreOffice?" (its checks: test-sklep.sh)
    q.zrzut("3-pytanie")
    q.klik_w("Sklep", "Zainstaluj")
    if not sprawdz("„Zainstaluj”: warstwa w skarbcu, ikona na pasku",
                   czekaj(r"K1-NADZORCA: sklep: LibreOffice — obraz zainstalowany w skarbcu", czas=limit * 0.1) and
                   czekaj(r"K1-GUI: sklep: zainstalowana aplikacja na pasku", czas=60)):
        q.koniec()
    if DYSK:  # the vault survives a cut at any moment: a copy of its disk now is one
        subprocess.run(["cp", "--sparse=always", dane_img, DYSK], check=True)


czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.2)
if not os.path.exists(DYSK):
    instalacja()
    n_okien = q.ile(OKNO_STREFY)
    q.klik_w("Sklep", "Otwórz", czas=300)
else:
    n_okien = q.ile(OKNO_STREFY)
    q.klik_w("Pasek", "LibreOffice", "ikona", czas=300)
o = okno_programu("„Otwórz”: okno LibreOffice, na środku paska przycisk „Pliki”", n_okien)
if o is None:
    q.koniec()
q.cisza(KONIEC, 20)
q.zrzut("3-start")
sx, sy = int(o.group(4)) + int(o.group(2)) // 2, int(o.group(5)) + int(o.group(3)) // 2
q.klik(sx, int(o.group(5)) + int(o.group(3)) - 60)  # an empty place of the start window: the keyboard is its
n = q.ile(OKNO_WYBOR)
for proba in range(6):  # until the program takes the keys (its start window comes long after the zone's)
    pisz("ctrl-n")
    q.cisza(r"$^", 40 if emulacja else 5)
    w_programie("pierwszy")
    pisz("ctrl-s")
    if czekaj(OKNO_WYBOR, od=n, czas=120 if emulacja else 20):
        break
w = czekaj(OKNO_WYBOR, od=n, czas=5)
sprawdz("Ctrl+S w nowym dokumencie: okno K1 „Zapisz z LibreOffice w Plikach”, nie okno programu",
        w and czekaj(r"K1-WYBOR: prośba: .*zapis", czas=60) and czekaj(r"K1-WYBOR: widok: Dokumenty", czas=60))
q.zrzut("4-okno-zapisu")
if w is None:
    q.koniec()
pisz("shift-t", "e", "s", "t")  # over the program's name, up to its ending
pisz("ret")
sprawdz("…nazwa i Enter: miejsce wybrane, plik zapisany w Plikach bez pytania",
        czekaj(r"K1-WYBOR: wybrano miejsce", czas=60) and czekaj(ZAPISANY + " w wybranym miejscu", czas=POWOLI) and
        q.ile(r"K1-GUI: okienko \(") == 0)
q.zrzut("5-zapisany")
n_w = q.ile(OKNO_WYBOR)
w_programie(" drugi")
pisz("ctrl-s")
sprawdz("następny Ctrl+S: ten sam plik, bez okna i bez pytania", czekaj(ZAPISANY + " w oryginale", czas=POWOLI) and
        q.ile(OKNO_WYBOR) == n_w and q.ile(r"K1-GUI: okienko \(") == 0)
q.idz(sx - 200, int(o.group(5)) - 20)  # over the frame's bar: ekran logs its buttons
ramka = czekaj(r"K1-EKRAN: strefa: pasek okna \d+ \(.*zamknij (\d+),(\d+)\)", czas=30)
q.klik(int(ramka.group(1)), int(ramka.group(2)))
sprawdz("„Zamknij” kończy LibreOffice i strefę", czekaj(KONIEC, czas=POWOLI))
if q.element("Sklep") is not None:
    q.klik_w("Sklep", "Zamknij", czas=30)
q.klik_w("Pasek", "Start", "ikona")
q.klik_w("Menu Start", "Pliki", czas=60)
p = czekaj(r"K1-EKRAN: okno (\d+) \(pliki\) (\d+)x(\d+) w (\d+),(\d+)", czas=120)
q.klik_w("Pliki", "Dokumenty", czas=60)
sprawdz("Pliki → Dokumenty: jeden plik", czekaj(r"K1-PLIKI: widok: Dokumenty, 1 element", czas=60))
q.zrzut("6-pliki")
e = q.czekaj_na_element("Pliki", "wiersz 1", czas=60)
n_okien = q.ile(OKNO_STREFY)
if e:
    q.dwuklik(*q.srodek(e))
o = okno_programu("dwuklik w dokument: otwiera go LibreOffice", n_okien) if e else None
sprawdz("…plik dochodzi do strefy", czekaj(r"K1-NADZORCA: plik do strefy 8 \(nr \d+\): ", czas=POWOLI))
q.cisza(r"$^", 240 if emulacja else 15)  # no line says that the document is drawn
q.zrzut("7-dokument")
n = q.ile(ZAPISANY)
for proba in range(4):
    w_programie("trzeci ")
    pisz("ctrl-s")
    if czekaj(ZAPISANY, od=n, czas=240 if emulacja else 20):
        break
sprawdz("Ctrl+S: zapis w oryginale bez pytania", q.ile(ZAPISANY) > n and q.ile(ZAPISANY) == q.ile(ZAPISANY + " w (oryginale|wybranym miejscu)") and q.ile(r"K1-GUI: okienko \(") == 0)
q.zrzut("8-zapisany")
m = czekaj(r"K1-GUI: pliki na pulpicie: \d+, w Koszu: 1", czas=120)
sprawdz("…w Koszu jedna wersja sprzed otwarcia", m is not None)
n = q.ile(ZAPISANY)
w_programie("czwarty ")
pisz("ctrl-s")
sprawdz("drugi Ctrl+S: w Koszu dalej jedna", czekaj(ZAPISANY, od=n, czas=POWOLI) and
        q.cisza(r"K1-GUI: pliki na pulpicie: \d+, w Koszu: [2-9]", 10))
# the program's own "Otwórz" and the button of the frame (ADR 0104, 0105)
n_w = q.ile(OKNO_WYBOR)
pisz("ctrl-o")
sprawdz("Ctrl+O: okno K1 z plikami, nie okno programu", czekaj(OKNO_WYBOR, od=n_w, czas=POWOLI) and
        czekaj(r"K1-WYBOR: prośba: aplikacja 0, typ 0, rodzina 0(?!, zapis)", czas=60))
pisz("esc")
sprawdz("NEGATYWNE: Esc — program dowiaduje się, że nic nie wybrano, i nie dostaje pliku",
        czekaj(r"K1-NADZORCA: strefa 8: okno plików \d+ — anulowane", czas=60) and q.ile(r"K1-SKARBIEC: pliki: plik \d+ do strefy 8") == 1)
n_w = q.ile(OKNO_WYBOR)
pisz("ctrl-o")
w = czekaj(OKNO_WYBOR, od=n_w, czas=POWOLI)
uklad = czekaj(r"K1-WYBOR: układ: .*; wiersze od (\d+),(\d+) co \d+; Otwórz (\d+),(\d+)", od=n_w, czas=60)
if w and uklad:
    q.klik(int(w.group(4)) + int(uklad.group(1)), int(w.group(5)) + int(uklad.group(2)))
    q.klik(int(w.group(4)) + int(uklad.group(3)), int(w.group(5)) + int(uklad.group(4)))
sprawdz("Ctrl+O i wybrany plik: K1 daje go programowi", czekaj(r"K1-NADZORCA: plik do strefy 8 \(nr \d+\): ", od=1, czas=POWOLI))
q.cisza(r"$^", 60 if emulacja else 5)
q.klik_w("LibreOffice", "Pliki")
p = czekaj(r"K1-GUI: panel plików: sesja 8, plików \d+ \(do zapisania 0\); Dodaj (\d+),(\d+)", czas=60)
sprawdz("przycisk „Pliki” na pasku okna: panel z plikami tego okna", p)
q.zrzut("9-panel")
n_w = q.ile(OKNO_WYBOR)
if p:
    q.klik(int(p.group(1)), int(p.group(2)))
sprawdz("…„Otwórz plik z Plików…” otwiera okno wyboru K1", czekaj(OKNO_WYBOR, od=n_w, czas=120))
pisz("esc")
t = q.tekst()
sprawdz("NEGATYWNE: nazwy pliku nie ma w logu K1 (niezmiennik 8)", "Test.odt" not in t and ".odt" not in t)
q.czysty_log()
q.koniec()
PY

echo "[k1] test LibreOffice ze Sklepu: instalacja, okno zapisu K1, oryginał w Plikach"
r=0
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/libreoffice.py" "$K1_REPO" "$TESTY" "$CZAS" "$CMDLINE" "$ZNAK" \
    "$DANE" "$OBRAZ" "$KATALOG" "$K1_GALAZ" $EMULACJA || r=1
rm -f "$DANE"
if [ $r -eq 0 ]; then info "libreoffice: wszystko zaliczone"; else echo "[k1] libreoffice: BŁĄD (log: $TESTY/libreoffice.log)"; fi
exit $r
