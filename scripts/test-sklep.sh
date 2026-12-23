#!/bin/sh
# Test aplikacji ze Sklepu od środka (0.14.0 krok 1b, ADR 0066 pkt 4; krok 2a — katalog i okno Sklepu; powtarzalny): obraz testowy z małym dyskiem
# o numerze seryjnym „k1-test-sklep” (scenariusz programu testowego: testy/system/t_sklep.c), pustą K1-DANE (skarbiec
# zakłada na niej magazyn — obraz aplikacji leży w nim), obrazem bazowym na dysku virtio i kartą w sieci QEMU (router
# 10.0.2.2 = ten komputer). Na „routerze” serwer HTTPS w Pythonie (certyfikat robiony tu, na chwilę) podaje warstwę
# aplikacji próbnej (build/wynik/strefa-aplikacja-probna.img; jej linię zna rdzeń obrazu testowego): za 1. i 5. razem
# dobrą, za 2. obciętą, za 3. ze zmienionym blokiem danych, za 4. ze zmienionym blokiem drzewa skrótów.
#   1. NEGATYWNE: przed instalacją — aplikacja nie rusza („nie jest zainstalowana”, powód 3; od kroku 2a odmawia już nadzorca
#      — zna spis zainstalowanych — VMM nie startuje), pulpit mówi to okienkiem
#   2. instalacja: strefa pobierania (bez okna) pobiera obraz, nadzorca zapisuje go kawałkami w skarbcu, linia na końcu
#   3. start: VMM sprawdza linię i całe drzewo, gość składa warstwę z obrazem bazowym i czyta plik warstwy w całości —
#      suma zgodna z plikiem zbudowanym tutaj; NEGATYWNE: bez zgód z wiersza — połączenie przez Raptor Bridge odrzucone
#      (SOCKS5 „nie wolno”), dźwięk grany „bez usługi” (nadzorca nie dał kanału do usługi dźwięku)
#   4. usunięcie — potem aplikacja znów „nie jest zainstalowana”
#   5. NEGATYWNE: plik obcięty — instalacja nieudana, zapisane kawałki usunięte, aplikacja nie zainstalowana
#   6. NEGATYWNE: zmieniony blok danych — instalacja przechodzi (bajty to bajty), ale gość czytający ten blok kończy
#      strefę z powodem „obraz uszkodzony” (9), nadzorca usuwa obraz, następny start: „nie jest zainstalowana”
#   7. NEGATYWNE: zmieniony blok drzewa — VMM odrzuca drzewo przed startem gościa (9), nadzorca usuwa obraz
#   8. ponowna instalacja dobrego obrazu i start — działa (K1 żyje przez cały czas, bez zabronionych wywołań)
#   9. w logu K1 żadnego adresu serwera (niezmiennik 8)
# 0.14.0 krok 2a (ADR 0066 pkt 5): obraz instaluje się tylko, gdy nazywa go katalog Sklepu (k1-sklep.bin z serwera; wersja
# deweloperska bierze go bez podpisu tylko w tym teście; robi go budowa — w CI podpisany kluczem wydań, jak ogłoszenie). Serwer podaje katalog:
# za 1. razem zepsuty (NEGATYWNE: odrzucony, K1 próbuje znowu), potem dobry — z wpisem aplikacji próbnej i wpisem strefy,
# której ten K1 nie ma (pominięty); obraz z przyjętego katalogu jest od razu gotowy do instalacji (0.14.6, ADR 0074: bez
# zwłoki 20 minut; do przyjęcia katalogu prośba programu testowego jest odrzucana, -2). Pulpit: po instalacji aplikacja
# na pasku, po usunięciu — zdjęta. Na końcu okno Sklepu (opis ekranu):
# kafelek aplikacji, „Usuń” z polem „Usuń też dane aplikacji”, „Zainstaluj” — po nazwach.
# 0.14.0 krok 2b (ADR 0066 pkt 6): aktualizacja obrazu w tle. Serwer podaje drugi katalog (sklep-test-2.bin: obraz 2
# aplikacji próbnej — inne bajty pliku warstwy); K1 od razu pobiera nowy obraz w tle do drugiego
# miejsca w skarbcu, aplikacja dalej startuje ze starego. Serwer daje go najpierw ze zmienionym blokiem drzewa:
# „Otwórz” w oknie Sklepu = pierwszy start nowego obrazu — VMM odrzuca drzewo (9), K1 wraca do starego obrazu (bez
# okienka) i otwiera aplikację znowu ze starym (NEGATYWNE); potem dobry: pierwszy start, pierwszy obraz w oknie — nowy
# zostaje, stary znika ze skarbca. Na końcu Ustawienia → Aplikacje → „Ze Sklepu”: karta aplikacji, „Pamięta”, „Usuń…”
# z „Usuń też dane aplikacji” — po nazwach.
# 0.20.0 (ADR 0087): serwer udaje jedno repozytorium (/k1/) — jedno źródło wydań: katalog i obrazy z niego, nic poza nim.
# 0.25.0 (ADR 0094): aplikacje mają własne wersje — katalog formatu 2 (k1-sklep2.bin, Beta: k1-sklep2-beta.bin) i obrazy
# leżą w jednym wydaniu „k1-sklep”, obraz pod adresem ze skrótem głównym (serwer podaje każdy tylko pod jego adresem).
# Katalog ma też wpis aplikacji próbnej dla innego obrazu bazowego (wersja 9.9.9, obraz 2) — NEGATYWNE: K1 go pomija i
# bierze wpis dla swojej bazy (1.0.0); okno Sklepu pokazuje wersję przy nazwie; drugi katalog — wersja 1.0.1.
# 0.28.0 (ADR 0103): aplikacja w języku systemu — K1 przełączony na angielski w Ustawieniach pyta o katalog angielski
# (k1-sklep2-en.bin, Beta: k1-sklep2-beta-en.bin). Serwer najpierw go nie ma (NEGATYWNE: K1 bierze domyślny, aplikacja
# zostaje), potem daje katalog z innym obrazem — K1 pobiera go w tle jak aktualizację; powrót do polskiego usuwa czekający
# obraz (katalog domyślny ma już ten zainstalowany).
# Bez KVM (emulacja QEMU, kontener) — ten sam scenariusz, wolniej. Dowody: build/testy/sklep.log.
. "$(dirname "$0")/wspolne.sh"
serwer_8443 # the test server's port, one test at a time — before anything of the run is touched (wspolne.sh)
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-3600}
mkdir -p "$TESTY"; rm -f "$TESTY"/sklep*
CMDLINE="$(cat "$K1_REPO/jadro/cmdline")"
OBRAZ=$K1_WYNIK/strefa-aplikacja-probna.img
LINIA=$K1_WYNIK/strefa-aplikacja-probna.img.linia
OBRAZ2=$K1_WYNIK/strefa-aplikacja-probna-2.img # 0.14.0 step 2b: its update
for f in "$OBRAZ" "$LINIA" "$OBRAZ2" "$K1_WYNIK/rdzen-test.squashfs" "$K1_WYNIK/strefa-baza.img"; do
    [ -f "$f" ] || blad "brak $f — najpierw scripts/zbuduj.sh"
done
command -v openssl >/dev/null || blad "brak openssl (certyfikat serwera testowego)"
# 0.14.0 step 2a: the catalog made at the build (zbuduj-obraz.sh) — signed with the release key when the build has it
KATALOG=$K1_WYNIK/sklep-test.bin
KATALOG2=$K1_WYNIK/sklep-test-2.bin
[ -f "$KATALOG" ] && [ -f "$KATALOG2" ] || blad "brak $KATALOG albo $KATALOG2 — najpierw scripts/zbuduj.sh"
EMULACJA=--emulacja
if [ -w /dev/kvm ] && grep -qsE '^(1|Y)$' /sys/module/kvm_intel/parameters/nested /sys/module/kvm_amd/parameters/nested; then
    EMULACJA=
fi
ZNAK=$TESTY/sklep-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
dd if=/dev/zero of="$TESTY/sklep-opis.img" bs=1M count=1 status=none # 0.14.0 step 2a: the screen's description (k1-test-opis)
DANE=$TESTY/sklep-dane.img
rm -f "$DANE"; truncate -s 260M "$DANE"
printf 'label: gpt\nstart=2048, size=524288, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -subj /CN=k1-test -days 2 \
    -keyout "$TESTY/sklep-klucz.pem" -out "$TESTY/sklep-cert.pem" 2>/dev/null || blad "certyfikat testowy"

cat > "$K1_BUDOWA/sklep.py" <<'PY'
import http.server, os, re, ssl, subprocess, sys, threading
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
repo, out, limit, cmdline, znak, dane_img, obraz, linia, katalog, wersja, obraz2, katalog2, galaz = sys.argv[1:14]
limit = float(limit)
emulacja = sys.argv[14:]
KATALOG = open(katalog, "rb").read()
KATALOG2 = open(katalog2, "rb").read()  # 0.14.0 step 2b: image 2 of the test application (an update)
ZLY_KATALOG = KATALOG[:100] + b"\x01" + KATALOG[101:]  # a reserved byte of the header: not a catalog
# 0.25.0 (ADR 0094): the catalog of the branch and the images in the one prerelease "k1-sklep" — an image by its root hash
SCIEZKA_KAT = "/download/k1-sklep/k1-sklep2-beta.bin" if galaz == "beta" else "/download/k1-sklep/k1-sklep2.bin"
SCIEZKA_KAT_EN = SCIEZKA_KAT.replace(".bin", "-en.bin")  # 0.28.0 (ADR 0103): the English catalog
skrot, bloki, bajty, _ = open(linia).read().split()
SCIEZKA_OBR = f"/download/k1-sklep/k1-sklep-aplikacja-probna-{skrot[:16]}.img"
bloki, bajty = int(bloki), int(bajty)
DOBRY = open(obraz, "rb").read()
assert len(DOBRY) == bajty

def zmieniony(od):
    b = bytearray(DOBRY); b[od] ^= 0x5A; return bytes(b)

# the file the guest reads (scripts/zbuduj-obraz.sh: warstwa_aplikacji_probnej) and its FNV-1a sum, as gosc/sklep.c counts
PLIK = bytes((i * 7 + i // 4096) % 251 for i in range(3072 * 1024))
suma = 1469598103934665603
for c in PLIK:
    suma = ((suma ^ c) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
srodek = DOBRY.find(PLIK[2 << 20:(2 << 20) + 4096])  # a data block of the file in the middle of the image
assert srodek > 0 and srodek + 4096 <= bloki * 4096
# 0.14.0 step 2b: image 2 — the file's bytes one more (zbuduj-obraz.sh), the same size; its sum
DRUGI = open(obraz2, "rb").read()
skrot2, bloki2, bajty2, _ = open(obraz2 + ".linia").read().split()
bloki2 = int(bloki2)
SCIEZKA_OBR2 = f"/download/k1-sklep/k1-sklep-aplikacja-probna-{skrot2[:16]}.img"
assert len(DRUGI) == int(bajty2)
suma2 = 1469598103934665603
for c in PLIK:
    suma2 = ((suma2 ^ ((c + 1) % 251)) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
DRUGI_ZLE_DRZEWO = DRUGI[:bloki2 * 4096 + 40] + bytes([DRUGI[bloki2 * 4096 + 40] ^ 0x5A]) + DRUGI[bloki2 * 4096 + 41:]
ODPOWIEDZI = [DOBRY, DOBRY[: bajty // 2], zmieniony(srodek + 100), zmieniony(bloki * 4096 + 40), DOBRY, DOBRY,
              DRUGI_ZLE_DRZEWO, DRUGI, DOBRY]
SCIEZKI = [SCIEZKA_OBR] * 6 + [SCIEZKA_OBR2] * 2 + [SCIEZKA_OBR]  # the last: "the English version" (0.28.0); each answer only at its image's address
dane = {"zapytania": [], "katalogi": 0, "katalog2": 0, "katalogi_en": 0, "angielski": 0, "libreoffice": 0, "poza": 0}

class Serwer(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass
    def do_GET(self):
        # 0.20.0 (ADR 0087): one pretend repository (K1's one source of releases, k1_wydania.h)
        if not self.path.startswith("/k1/"):
            dane["poza"] += 1
            self.send_response(404); self.end_headers(); return
        self.path = self.path[len("/k1"):]
        if self.path == SCIEZKA_KAT:  # 0.14.0 step 2a: the catalog — broken first, then good
            dane["katalogi"] += 1
            b = KATALOG2 if dane["katalog2"] else ZLY_KATALOG if dane["katalogi"] == 1 else KATALOG  # step 2b: the second
        elif self.path == SCIEZKA_KAT_EN:  # 0.28.0: none at first, then the one with image 1 as the English version
            dane["katalogi_en"] += 1
            if not dane["angielski"]:
                self.send_response(404); self.end_headers(); return
            b = KATALOG
        elif "-libreoffice-" in self.path:  # 0.28.7: only its question is tested here
            dane["libreoffice"] += 1
            self.send_response(404); self.end_headers(); return
        else:
            n = len(dane["zapytania"])
            dane["zapytania"].append(self.path)
            if n >= len(ODPOWIEDZI) or self.path != SCIEZKI[n]:
                self.send_response(404); self.end_headers(); return
            b = ODPOWIEDZI[n]
        self.send_response(200)
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

serwer = http.server.ThreadingHTTPServer(("127.0.0.1", 8443), Serwer)
kontekst = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
kontekst.load_cert_chain(f"{out}/sklep-cert.pem", f"{out}/sklep-klucz.pem")
serwer.socket = kontekst.wrap_socket(serwer.socket, server_side=True)
threading.Thread(target=serwer.serve_forever, daemon=True).start()

SIEC = "-netdev user,id=n0 -device e1000e,netdev=n0"
DYSKI = (f"-drive if=none,id=znak,file={znak},format=raw,readonly=on -device virtio-blk-pci,drive=znak,"
         f"serial=k1-test-sklep,addr=0x1e -drive if=none,id=opis,file={znak.replace('-znak', '-opis')},format=raw,readonly=on "
         f"-device virtio-blk-pci,drive=opis,serial=k1-test-opis,addr=0x1d -drive if=none,id=dane,file={dane_img},format=raw -device ide-hd,drive=dane,bus=ide.0")
log, mon = f"{out}/sklep.log", f"{out}/sklep.sock"
qemu = subprocess.Popen([f"{repo}/scripts/uruchom-qemu.sh", "--obraz", f"{repo}/build/wynik/rdzen-test.squashfs",
                         "--obraz-strefy", f"{repo}/build/wynik/strefa-baza.img", "--cmdline", cmdline, "--log", log,
                         "--monitor", mon, "--czas", str(int(limit)), "--pamiec", "1536", "--qemu", SIEC + " " + DYSKI]
                        + emulacja)
q = Maszyna(log, mon, out, limit, "sklep")
czekaj, sprawdz = q.czekaj, q.sprawdz
NIE_MA = r"K1-NADZORCA: strefa 6: aplikacja nie jest zainstalowana"  # 0.14.0 step 2a: nadzorca knows (its list)
KONIEC_3 = r"K1-NADZORCA: strefa 6 zakończyła się sama \(powód 3\)"
KONIEC_9 = r"K1-NADZORCA: strefa 6 zakończyła się sama \(powód 9\)"
INST = r"K1-TEST: sklep: instalacja \({}\): (\S+)"
APL = r"K1-TEST: sklep: aplikacja \({}\) skończyła się"
USUNIETY = r"K1-NADZORCA: sklep: Aplikacja próbna — obraz usunięty ze skarbca"

sprawdz("obraz testowy w trybie testu Sklepu, K1 ma sieć", czekaj(r"K1-TEST: sklep: tryb testu Sklepu, sieć jest", czas=900))
sprawdz("NEGATYWNE: zepsuty katalog Sklepu odrzucony (program zapisujący), K1 sprawdza jeszcze raz",
        czekaj(r"K1-INSTALATOR: katalog Sklepu: zły format", czas=900) and
        czekaj(r"K1-NADZORCA: sklep: katalog nie przyjęty", czas=60))
sprawdz("katalog przyjęty; obraz aplikacji od razu gotowy do instalacji (0.14.6: bez zwłoki) — strefy spoza K1 pominięte",
        czekaj(r"K1-NADZORCA: sklep: katalog przyjęty \(wpisów: 4\)", czas=900) and
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — obraz gotowy do instalacji \(wersja 1\.0\.0\)", czas=10) and
        q.ile(r"K1-NADZORCA: sklep: .*zwłok") == 0)
sprawdz("NEGATYWNE: przed instalacją aplikacja nie rusza („nie jest zainstalowana”), pulpit mówi to okienkiem",
        czekaj(APL.format("przed instalacją"), czas=600) and q.ile(NIE_MA) == 1 and q.ile(KONIEC_3) == 0 and
        czekaj(r"K1-GUI: strefa 6 nie ruszyła \(powód 3\): okienko", czas=30))
m = czekaj(INST.format("dobry obraz"), czas=limit * 0.3)
sprawdz("instalacja: strefa pobierania pobiera obraz, nadzorca zapisuje go w skarbcu (kawałki, na końcu linia)",
        m is not None and m.group(1) == "zainstalowana" and
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — obraz zainstalowany w skarbcu", czas=10))
sprawdz("pulpit: zainstalowana aplikacja w menu Start i na pasku (D2)",
        czekaj(r"K1-GUI: sklep: zainstalowana aplikacja na pasku", czas=60))
sprawdz("start: VMM sprawdza linię obrazu i całe drzewo skrótów ze skarbca",
        czekaj(r"K1-STREFA: warstwa ze skarbca: \d+ kawałków, drzewo sprawdzone \(%d bloków danych, miejsce 0\)" % bloki,
               czas=300))
m = czekaj(r"K1-GOSC: aplikacja próbna: warstwa przeczytana — (\d+) bajtów, suma ([0-9a-f]{16})", czas=600)
sprawdz("gość: warstwa nałożona na obraz bazowy, plik warstwy przeczytany w całości — suma zgodna z plikiem",
        m is not None and int(m.group(1)) == len(PLIK) and int(m.group(2), 16) == suma and
        q.ile(r"K1-GOSC: warstwa aplikacji nałożona na obraz bazowy") >= 1,
        f"gość: {m.group(0) if m else 'brak'}, oczekiwana suma {suma:016x}")
sprawdz("NEGATYWNE: bez zgody na internet — łącznik VMM-a odrzuca połączenie przez Raptor Bridge",
        czekaj(r"K1-GOSC: aplikacja próbna: połączenie przez Raptor Bridge — odmowa \(bez zgody na internet\) \(kod 2\)",
               czas=120))
sprawdz("NEGATYWNE: bez zgody na rozmowy (0.14.0 krok 4) — VMM nie otwiera portu UDP (RST), gość nie ma karty k1udp",
        czekaj(r"K1-GOSC: aplikacja próbna: port UDP — odmowa \(bez zgody na rozmowy\)", czas=120) and
        q.ile(r"K1-GOSC: rozmowy: karta") == 0)
m = czekaj(r"K1-STREFA: dźwięk: zagrane (\d+\.\d) s \(bez usługi (\d+\.\d) s\)", czas=300)
sprawdz("NEGATYWNE: bez zgody na głośniki — dźwięk gościa nie dochodzi do usługi dźwięku (cały „bez usługi”)",
        m is not None and m.group(1) == m.group(2) and float(m.group(1)) > 0, m.group(0) if m else "brak wiersza")
sprawdz("…aplikacja kończy się sama, VMM liczy wczytane i sprawdzone kawałki",
        czekaj(APL.format("zainstalowana"), czas=300) and
        czekaj(r"K1-STREFA: warstwa ze skarbca: kawałki wczytane i sprawdzone [1-9]\d*, błędy odczytu 0", czas=10))
sprawdz("usunięcie: obraz znika ze skarbca, aplikacja znów „nie jest zainstalowana”",
        czekaj(r"K1-TEST: sklep: usunięcie: usunięta", czas=300) and czekaj(APL.format("po usunięciu"), czas=600) and
        q.ile(NIE_MA) == 2 and q.ile(r"K1-GUI: sklep: aplikacji nie ma, zdjęta z paska i pulpitu") >= 1)
m = czekaj(INST.format("plik obcięty"), czas=limit * 0.2)
sprawdz("NEGATYWNE: plik obcięty — instalacja nieudana, zapisane kawałki usunięte, aplikacja nie zainstalowana",
        m is not None and m.group(1) == "nieudana" and
        q.ile(r"K1-NADZORCA: sklep: Aplikacja próbna — pobieranie przerwane albo plik krótszy niż obraz") == 1 and
        czekaj(APL.format("po nieudanej instalacji"), czas=600) and q.ile(NIE_MA) == 3)
m = czekaj(INST.format("zmieniony blok danych"), czas=limit * 0.2)
sprawdz("NEGATYWNE: zmieniony blok danych — instalacja przechodzi, gość czytający ten blok: strefa kończy się (9)",
        m is not None and m.group(1) == "zainstalowana" and czekaj(APL.format("zmieniony blok danych"), czas=900) and
        q.ile(r"K1-STREFA: warstwa ze skarbca: blok obrazu niezgodny z drzewem — obraz do usunięcia") == 1 and
        q.ile(KONIEC_9) == 1 and q.ile(r"K1-GOSC: aplikacja próbna: warstwa przeczytana") == 1)
sprawdz("…nadzorca usuwa zły obraz, następny start: „nie jest zainstalowana”, okienko „uszkodzony”",
        czekaj(USUNIETY, czas=120) and czekaj(APL.format("po usunięciu złego obrazu"), czas=600) and q.ile(NIE_MA) == 4 and
        q.ile(r"K1-GUI: strefa 6 zamknęła się \(powód 9\): okienko") >= 1)
m = czekaj(INST.format("zmienione drzewo"), czas=limit * 0.2)
sprawdz("NEGATYWNE: zmieniony blok drzewa — VMM odrzuca drzewo przed startem gościa (9), nadzorca usuwa obraz",
        m is not None and m.group(1) == "zainstalowana" and czekaj(APL.format("zmienione drzewo"), czas=600) and
        q.ile(r"K1-STREFA: warstwa ze skarbca: drzewo skrótów niezgodne ze skrótem głównym") == 1 and
        q.ile(KONIEC_9) == 2 and czekaj(USUNIETY, od=1, czas=120))
m = czekaj(INST.format("dobry obraz znowu"), czas=limit * 0.2)
sprawdz("ponowna instalacja dobrego obrazu i start — gość czyta warstwę jeszcze raz, ta sama suma",
        m is not None and m.group(1) == "zainstalowana" and czekaj(APL.format("zainstalowana znowu"), czas=900) and
        q.ile(r"K1-GOSC: aplikacja próbna: warstwa przeczytana — %d bajtów, suma %016x" % (len(PLIK), suma)) == 2)
# 0.14.0 step 2a: the Sklep window, by names (the test program logs the screen's description)
sprawdz("okno Sklepu: kafelek zainstalowanej aplikacji", czekaj(r"K1-TEST: sklep: koniec scenariusza", czas=60) and
        q.czekaj_na_element("Sklep", "Aplikacja próbna", czas=300) is not None)
q.klik_w("Sklep", "Aplikacja próbna")
q.klik_w("Sklep", "Usuń")
q.klik_w("Sklep", "Usuń też dane aplikacji")
q.czekaj_na_element("Sklep", "Anuluj", czas=60)
q.zrzut("sklep-usun")
q.klik_w("Sklep", "Usuń")
sprawdz("okno Sklepu: „Usuń” z polem „Usuń też dane aplikacji” — obraz i dane usunięte, aplikacja zdjęta z paska",
        czekaj(USUNIETY, od=3, czas=300) and czekaj(r"K1-NADZORCA: strefa 6: dane sesji usunięte", czas=60) and
        q.ile(r"K1-GUI: sklep: aplikacji nie ma, zdjęta z paska i pulpitu") >= 2)
q.klik_w("Sklep", "Zainstaluj", czas=120)
sprawdz("okno Sklepu: „Zainstaluj” — pobranie, zapis w skarbcu, aplikacja znów na pasku",
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — obraz zainstalowany w skarbcu", od=4, czas=limit * 0.2) and
        czekaj(r"K1-GUI: sklep: zainstalowana aplikacja na pasku", od=4, czas=60) and
        q.czekaj_na_element("Sklep", "Otwórz", czas=60) is not None)
# 0.25.0 (ADR 0094): the application's own version beside its name (only when nadzorca knows it)
sprawdz("okno Sklepu: wersja aplikacji przy nazwie", q.czekaj_na_element("Sklep", "Wersja aplikacji", czas=60) is not None)
q.zrzut("sklep-okno")


# 0.28.7 (the owner, 2026-12-23): before an application that opens files is installed, the Sklep asks what it opens; the
# boxes are ekran's settings. LibreOffice is only in the catalog here — its download fails, the choice stays.
def pytanie():
    q.klik_w("Sklep", "Zainstaluj", czas=120)
    return q.czekaj_na_element("Sklep", "Dokument PDF", czas=60)


def ustawiono(typ, program, od):  # K1_UST_OTWIERANIE + typ - 1 = program
    return czekaj(rf"K1-EKRAN: ustawienie {6 + typ}={program}\n", od=od, czas=60) is not None


PDF, PNG, LIBREOFFICE = 5, 3, 32 + 8
q.klik_w("Sklep", "LibreOffice")
e = pytanie()
q.zrzut("sklep-pytanie")
ustawien = q.ile(r"K1-EKRAN: ustawienie \d+=")
q.klik_w("Sklep", "Dokument PDF")
q.klik_w("Sklep", "Anuluj")
sprawdz("LibreOffice: „Zainstaluj” pyta, co ma otwierać; „Anuluj” niczego nie zmienia i nie instaluje",
        e is not None and not e["stan"] & 1 and
        q.czekaj_na(lambda: q.element("Sklep", "Dokument PDF") is None, 60) and
        q.ile(r"K1-EKRAN: ustawienie \d+=") == ustawien and q.ile(r"K1-SKLEP: zainstaluj aplikację 8") == 0)
pytanie()
q.klik_w("Sklep", "Dokument PDF")
q.klik_w("Sklep", "Obraz PNG")
q.czekaj_na(lambda: (q.element("Sklep", "Obraz PNG") or {"stan": 0})["stan"] & 1, 60)
q.zrzut("sklep-pytanie-wybrane")
q.klik_w("Sklep", "Zainstaluj")
sprawdz("…zaznaczone „Dokument PDF” i „Obrazy”: LibreOffice domyślnym programem tych plików, instalacja rusza",
        ustawiono(PDF, LIBREOFFICE, 0) and ustawiono(PNG, LIBREOFFICE, 0) and
        czekaj(r"K1-SKLEP: zainstaluj aplikację 8", czas=60) and
        q.czekaj_na(lambda: dane["libreoffice"] > 0, 600), str(dane["libreoffice"]))
e = pytanie()
sprawdz("…następnym razem pole pamięta wybór; odznaczone — znów otwiera pierwszy program (przeglądarka)",
        e is not None and e["stan"] & 1 and q.klik_w("Sklep", "Dokument PDF") and q.klik_w("Sklep", "Zainstaluj") and
        ustawiono(PDF, 32 + 2, 0))
q.czekaj_na(lambda: dane["libreoffice"] > 1, 600)
q.czekaj_na_element("Sklep", "Zainstaluj", czas=120, dostepny=True)
q.klik_w("Sklep", "Aplikacja próbna")
q.czekaj_na_element("Sklep", "Otwórz", czas=60)
# 0.14.0 step 2b: the update in the background, the first start of the new image, the way back
OKNO_STREFY = r"K1-EKRAN: okno (\d+) \(strefa\) (\d+)x(\d+) w (\d+),(\d+)"
PASEK = r"K1-EKRAN: strefa: pasek okna {} \(minimalizuj \d+,\d+, maksymalizuj \d+,\d+, zamknij (\d+),(\d+)\)"
KONIEC_6 = r"K1-NADZORCA: strefa 6: pamięć klatki — szczyt"  # every end of its VMM
MIEJSCE = r"K1-STREFA: warstwa ze skarbca: \d+ kawałków, drzewo sprawdzone \({} bloków danych, miejsce {}\)"
PROBA = r"K1-NADZORCA: sklep: Aplikacja próbna — pierwszy start nowego obrazu"


def otworz():  # "Otwórz" in the Sklep window: the application's window line (ekran's number, size, place) or None
    n = q.ile(OKNO_STREFY)
    q.klik_w("Sklep", "Otwórz", czas=120)
    return czekaj(OKNO_STREFY, od=n, czas=600)


def ostatnie_okno():  # the newest window of a zone ekran logged (the log may be ahead of a count taken a moment ago)
    m = list(re.finditer(OKNO_STREFY, q.tekst()))
    return m[-1] if m else None


def na_pasku():  # the states of the bar's items of the application (2026-12-03: its window under its own icon)
    return [e["stan"] for p in q.ekran() if p["nazwa"] == "Pasek" for e in p["elementy"] if e["nazwa"] == "Aplikacja próbna"]


def zamknij(o):  # the pointer into its picture, then onto its bar (ekran logs its buttons): "zamknij"; its VMM ends
    if o is None:
        return False
    nr, w_, x, y = int(o.group(1)), int(o.group(2)), int(o.group(4)), int(o.group(5))
    n, k = q.ile(PASEK.format(nr)), q.ile(KONIEC_6)
    q.idz(x + w_ // 2, y + 60)
    q.idz(x + w_ // 2, y - 20)
    p = czekaj(PASEK.format(nr), od=n, czas=60)
    if p:
        q.klik(int(p.group(1)), int(p.group(2)))
    return p is not None and czekaj(KONIEC_6, od=k, czas=300) is not None


dane["katalog2"] = 1
okienka_9 = q.ile(r"K1-GUI: strefa 6 zamknęła się \(powód 9\): okienko")
m0 = q.ile(MIEJSCE.format(bloki, 0))
sprawdz("aktualizacja: drugi katalog ma nowy obraz — K1 od razu pobiera go w tle do drugiego miejsca",
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — nowa wersja obrazu gotowa \(aktualizacja w tle\) \(wersja 1\.0\.1\)",
                czas=900) and
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — nowa wersja obrazu w katalogu: pobieram ją w tle \(miejsce 1\)",
               czas=300) and
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — nowy obraz pobrany w tle", czas=limit * 0.2))
DZIALA = r"K1-STREFA: strefa 6 \(Aplikacja próbna\): maszyna działa"
n_dziala = q.ile(DZIALA)  # the first start of the new image never gets that far: the next one is the old image's
q.klik_w("Sklep", "Otwórz", czas=120)  # the new image's first start: its VMM refuses the tree before the guest and its window
wraca = czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — pierwszy start nowego obrazu nieudany \(powód 9\) — wracam do "
               r"poprzedniego", czas=600)
sprawdz("NEGATYWNE: pierwszy start nowego obrazu ze zmienionym drzewem — VMM go odrzuca (9), K1 wraca do starego bez okienka",
        q.ile(PROBA + r" \(miejsce 1\)") == 1 and wraca is not None and
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — nowy obraz usunięty, aplikacja zostaje przy poprzednim", czas=120) and
        q.ile(r"K1-GUI: strefa 6 zamknęła się \(powód 9\): okienko") == okienka_9)
sprawdz("…i otwiera aplikację znowu, ze starym obrazem (miejsce 0)",
        czekaj(MIEJSCE.format(bloki, 0), od=m0, czas=600) and
        czekaj(DZIALA, od=n_dziala, czas=120) and zamknij(ostatnie_okno()))
m1 = q.ile(MIEJSCE.format(bloki2, 1))
sprawdz("aktualizacja jeszcze raz (zły obraz nie jest odrzucony na stałe) — dobry obraz pobrany w tle",
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — nowy obraz pobrany w tle", od=1, czas=limit * 0.2))
o = otworz()
sprawdz("pierwszy start nowego obrazu: VMM czyta drugie miejsce, pierwszy obraz w oknie — nowy obraz zostaje, stary znika",
        czekaj(MIEJSCE.format(bloki2, 1), od=m1, czas=600) and
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — nowy obraz uruchomił się \(pierwszy obraz w oknie\) — zostaje",
               czas=600) and
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — nowy obraz został, poprzedni usunięty", czas=300) and zamknij(o))
n_program, n_okno = q.ile(r"K1-GOSC: aplikacja aplikacja-probna uruchomiona"), q.ile(r"K1-OKNO: okno")
o = otworz()
sprawdz("pasek: okno aplikacji pod jej ikoną, jak aplikacje K1 — jeden element, wybrany, bez osobnej ikony okna",
        q.czekaj_na(lambda: na_pasku() == [1], 60), str(na_pasku()))
# 0.26.0 (ADR 0097): the program of the layer (testy/strefa/okno_probne.c) in a whole session: gosc starts it from the
# image, the compositor gives it the window's size, a click reaches it, closing the window ends it by itself
q.zrzut("sklep-okno-aplikacji")
sprawdz("program z warstwy aplikacji (jak z pakietów Debiana): uruchomiony bez pobierania, jego okno ma rozmiar okna strefy",
        czekaj(r"K1-GOSC: aplikacja aplikacja-probna uruchomiona \(program z warstwy\)", od=n_program, czas=600) and
        czekaj(r"K1-OKNO: okno %d.%d" % (int(o.group(2)), int(o.group(3))), od=n_okno, czas=300))
q.klik(int(o.group(4)) + int(o.group(2)) // 2, int(o.group(5)) + int(o.group(3)) // 2)
sprawdz("…kliknięcie w oknie dochodzi do programu", czekaj(r"K1-OKNO: kliknięcie 1", czas=120))
# 0.28.8: the button "Pliki" in the middle of the frame's bar, to the very end — a note, the panel, K1's window "Wybór
# pliku", the file in the zone (the panel took the desktop down until 0.28.7, and only its opening was tested)
q.klik_w("Pasek", "Notatki", "ikona", czas=60)
q.czekaj_na_element("Notatki", czas=120)
q.pisz("k", "1")
q.klik_w("Notatki", "Zamknij", czas=60)
n_w, n_do = q.ile(r"K1-EKRAN: okno \d+ \(wybor\)"), q.ile(r"plik do strefy 6 \(nr \d+\): w strefie")
q.klik_w("Aplikacja próbna", "Pliki", czas=60)
p = czekaj(r"K1-GUI: panel plików: sesja 6, plików 0 \(do zapisania 0\); Dodaj (\d+),(\d+)", czas=60)
sprawdz("przycisk „Pliki” na pasku okna strefy: panel tego okna", p)
q.zrzut("sklep-panel-plikow")
if p:
    q.klik(int(p.group(1)), int(p.group(2)))
w = czekaj(r"K1-EKRAN: okno \d+ \(wybor\) \d+x\d+ w (\d+),(\d+)", od=n_w, czas=120)
u = czekaj(r"K1-WYBOR: układ: .*; wiersze od (\d+),(\d+) co \d+; Otwórz (\d+),(\d+)", czas=60)
if sprawdz("…„Dodaj plik z Plików…”: okno „Wybór pliku” z folderem notatek", w and u and
           czekaj(r"K1-WYBOR: widok: Dokumenty, 1 elementów", czas=60)):
    wx, wy = int(w.group(1)), int(w.group(2))
    q.dwuklik(wx + int(u.group(1)), wy + int(u.group(2)))
    czekaj(r"K1-WYBOR: widok: folder, 1 elementów \(plików do wyboru: 1\)", czas=60)
    q.klik(wx + int(u.group(1)), wy + int(u.group(2)))
    q.zrzut("sklep-wybor-pliku")
    q.klik(wx + int(u.group(3)), wy + int(u.group(4)))
sprawdz("…„Otwórz”: plik dochodzi do strefy, a pulpit działa dalej",
        czekaj(r"K1-WYBOR: wybrano plik", czas=60) and
        czekaj(r"plik do strefy 6 \(nr \d+\): w strefie", od=n_do, czas=300) and
        q.ile(r"K1-GUI: pulpit gotowy") == 1)
n_zamkniete = q.ile(r"K1-OKNO: zamknięte")
sprawdz("następny start już bez próby — nowy obraz z miejsca 1",
        czekaj(MIEJSCE.format(bloki2, 1), od=m1 + 1, czas=600) and q.ile(PROBA) == 3 and zamknij(o))
sprawdz("…zamknięte okno: program kończy się sam", czekaj(r"K1-OKNO: zamknięte", od=n_zamkniete, czas=60))
# 0.14.0 step 2b: Ustawienia → Aplikacje → "Ze Sklepu" (by names)
q.klik_w("Pasek", "Start", czas=60)
q.klik_w("Menu Start", "Ustawienia")
for _ in range(3):  # the list may still change under the click (Bateria goes when nadzorca says there is none)
    q.klik_w("Ustawienia", "Aplikacje", "zakladka", czas=60)
    if q.czekaj_na(lambda: (q.element("Ustawienia", "Aplikacje", "zakladka") or {"stan": 0})["stan"] & 1, 10):
        break
sprawdz("Ustawienia → Aplikacje: zakładki „Ze Sklepu | Otwieranie plików”, karta zainstalowanej aplikacji",
        q.czekaj_na_element("Ustawienia", "Ze Sklepu", czas=60) is not None and
        q.czekaj_na_element("Ustawienia", "Usuń…", czas=60) is not None)
q.klik_w("Ustawienia", "Pamięta")
sprawdz("„Pamięta” — nadzorca zapamiętuje ustawienie aplikacji ze Sklepu (od następnego otwarcia)",
        czekaj(r"K1-NADZORCA: strefa 6: pamięta \(od następnego otwarcia\)", czas=60))
q.zrzut("sklep-ustawienia")
# 0.28.0 (ADR 0103): the application in K1's language
n_dom, n_wt = q.ile(r"K1-NADZORCA: sklep: katalog przyjęty"), q.ile(r"K1-NADZORCA: sklep: Aplikacja próbna — nowy obraz pobrany w tle")
q.klik_w("Ustawienia", "Wygląd")
q.klik_w("Ustawienia", "English")
sprawdz("K1 po angielsku pyta o katalog angielski; NEGATYWNE: nie ma go — bierze domyślny, aplikacja zostaje",
        czekaj(r"K1-NADZORCA: język: angielski", czas=60) and
        czekaj(r"K1-NADZORCA: sklep: sprawdzam katalog Sklepu — angielski", czas=300) and
        czekaj(r"K1-NADZORCA: sklep: katalogu w języku systemu nie ma albo jest zły", czas=300) and
        czekaj(r"K1-NADZORCA: sklep: sprawdzam katalog Sklepu — domyślny", czas=300) and
        czekaj(r"K1-NADZORCA: sklep: katalog przyjęty", od=n_dom, czas=300) and
        q.ile(r"K1-NADZORCA: sklep: Aplikacja próbna — nowy obraz pobrany w tle") == n_wt)
dane["angielski"] = 1
sprawdz("katalog angielski z osobnym obrazem aplikacji — K1 pobiera go w tle do wolnego miejsca",
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — nowy obraz pobrany w tle", od=n_wt, czas=limit * 0.2))
q.klik_w("Ustawienia", "Polski")
sprawdz("K1 znowu po polsku: katalog domyślny ma obraz już zainstalowany — czekający angielski usunięty",
        czekaj(r"K1-NADZORCA: język: polski", czas=60) and
        czekaj(r"K1-NADZORCA: sklep: Aplikacja próbna — katalog ma inny obraz niż czekający: czekający usunięty", czas=400))
q.klik_w("Ustawienia", "Aplikacje", "zakladka", czas=60)
q.czekaj_na_element("Ustawienia", "Usuń…", czas=60)
q.klik_w("Ustawienia", "Usuń…")
q.klik_w("Ustawienia", "Usuń też dane aplikacji")
q.czekaj_na_element("Ustawienia", "Anuluj", czas=60)
q.zrzut("sklep-ustawienia-usun")
q.klik_w("Ustawienia", "Usuń")
sprawdz("Ustawienia: „Usuń…” z „Usuń też dane aplikacji” — oba miejsca obrazu i dane usunięte, zakładki znikają",
        czekaj(USUNIETY, od=4, czas=300) and czekaj(r"K1-NADZORCA: strefa 6: dane sesji usunięte", od=1, czas=60) and
        czekaj(r"K1-USTAWIENIA: aplikacje: Aplikacja próbna usunięta", czas=60) and
        q.czekaj_na(lambda: q.element("Ustawienia", "Ze Sklepu") is None, 60))
# the catalog at least 3 times: the broken one, the good one, the second one (the update). The retry of the update takes
# the accepted catalog (sklep_obrazy.c, aktualizuj — a tree refused at the first start is not "odrzucona"); more only when
# K1's check every minute came between them (CI 2026-12-05: 4, 2026-12-13: 3 — the whole scenario passed both times)
sprawdz("serwer: obraz aplikacji 9 razy, katalog co najmniej 3 razy",
        dane["zapytania"] == SCIEZKI and dane["katalogi"] >= 3, f"{dane['zapytania']} {dane['katalogi']}")
sprawdz("NEGATYWNY: jedno źródło wydań (0.20.0) — żadnego pytania poza nim", dane["poza"] == 0, dane["poza"])
t = q.tekst()
# CI 2026-12-23: on a fast machine a whole start of a zone fits into one second; the line a check waited for was left out
sprawdz("log strefy w całości: nadzorca niczego nie pominął", q.ile(r"pominięto \d+ wierszy logu usługi strefa-6") == 0)
sprawdz("K1 żyje: bez paniki jądra, zabronionych wywołań i awarii usług", "Kernel panic" not in t and
        "zabronione wywołanie" not in t and "K1-TEST: sklep: koniec scenariusza" in t)
# the port as a number of its own: the kernel's timestamps ("[    0.844392]") may hold the same digits
sprawdz("w logu K1 żadnego adresu serwera (niezmiennik 8)", "10.0.2.2" not in t and re.search(r"(?<![\d.])8443(?!\d)", t) is None)
q.monitor("quit")
qemu.wait()
q.koniec(wylacz=False)
PY

echo "[k1] test aplikacji ze Sklepu (0.14.0 krok 1b–2b): obraz w skarbcu, drzewo skrótów w VMM-ie, zgody z wiersza, aktualizacja"
r=0
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/sklep.py" "$K1_REPO" "$TESTY" "$CZAS" "$CMDLINE" "$ZNAK" "$DANE" \
    "$OBRAZ" "$LINIA" "$KATALOG" "$K1_WERSJA" "$OBRAZ2" "$KATALOG2" "$K1_GALAZ" $EMULACJA || r=1
if [ $r -eq 0 ]; then info "sklep: wszystko zaliczone"; else echo "[k1] sklep: BŁĄD (log: $TESTY/sklep.log)"; fi
exit $r
