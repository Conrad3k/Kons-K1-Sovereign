#!/bin/sh
# Test 0.29.0 (ADR 0109, 0110): uśpienie i ekran hasła. Maszyna z dyskiem danych i snem S3:
#   1. „nazwy” (obraz testowy z opisem ekranu): bez hasła — Start → „Uśpij”, ekran zabezpieczeń → „Uśpij”, przycisk
#      zasilania i klawisz uśpienia usypiają komputer (QEMU: „suspended”), po pobudce od razu pulpit z tymi samymi oknami;
#      z hasłem — po pobudce ekran hasła nad zachowaną sesją: okien nie ma w opisie ekranu, klawisze i Ctrl+Alt+Del do nich
#      nie trafiają, złe hasło nie otwiera, dobre oddaje tę samą sesję (aplikacje nie startują od nowa)
#   2. „hasło” (obraz wydania, z animacjami): ekran hasła wychodzi z ciemności, po haśle kurtyna czeka na pulpit i go
#      odsłania; uśpienie z ekranu hasła i z pulpitu
#   3. „s2idle”: komputer bez S3 (jądro z mem_sleep_default=s2idle) — sen i pobudka klawiaturą
#   4. „pokrywa” (0.29.8): laptop bez S3 z pokrywą (testy/acpi/pokrywa.asl) — obudzony przy zamkniętej nie włącza ekranu
#      i śpi dalej, po otwarciu obraz wraca; przycisk zasilania budzi zawsze, a tuż po pobudce włącza obraz od nowa
# Baterii i pracy karty po śnie QEMU nie ma: reguły sprawdzają test_sen_zasady i test_sen_obraz, resztę właściciel na laptopach.
# scripts/test-sen.sh [scenariusz…] — tylko wybrane.
# Dowody: build/testy/sen-*.log, zrzuty build/testy/sen-*.png. Wymaga: scripts/zbuduj.sh.
#      0.31.0 (ADR 0121): w pamięci uśpionego komputera (zrzut całej, QEMU pmemsave) nie ma klucza danych, w działającym jest
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-300}
mkdir -p "$TESTY"; rm -f "$TESTY"/sen-*
make -C "$K1_REPO" -s BUDOWA="$K1_BUDOWA" "$K1_BUDOWA/obj/klucz_magazynu" >/dev/null || blad "make klucz_magazynu"
export K1_KLUCZ_MAGAZYNU=$K1_BUDOWA/obj/klucz_magazynu
r=0
DANE=$TESTY/sen-dane.img ZNAK=$TESTY/sen-znak.img
dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
# Maszyna „pc” (i440FX, PIIX4), nie q35: po śnie BIOS QEMU przywraca tylko jej rejestry zasilania (docs/PULAPKI.md).
S3="-machine pc -global PIIX4_PM.disable_s3=0"
DYSK_DANYCH="$S3 -drive if=none,id=dane,file=$DANE,format=raw -device virtio-blk-pci,drive=dane,addr=0x1a"
ZNAK_OPISU="-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e"

WYBRANE=$*
scenariusz() { # $1 = its name, the rest: options of uruchom-qemu.sh
    n=$1; shift
    case " ${WYBRANE:-$n} " in *" $n "*) ;; *) return 0 ;; esac
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/sen-$n.log" --monitor "$TESTY/sen-$n.sock" --czas "$CZAS" "$@" &
    QPID=$!
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/sen.py" "$TESTY/sen-$n.log" "$TESTY/sen-$n.sock" "$TESTY" \
        "$CZAS" "$n" || r=1
    zamknij_qemu "$TESTY/sen-$n.sock" $QPID
}

cat > "$K1_BUDOWA/sen.py" <<'PY'
import mmap, os, re, subprocess, sys, time
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, tryb = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), sys.argv[5]
q = Maszyna(log, mon, out, limit, "sen")
czekaj, sprawdz, ile, tekst = q.czekaj, q.sprawdz, q.ile, q.tekst
N, E = r"K1-NADZORCA: ", r"K1-EKRAN: "
spi = lambda: "suspended" in q.monitor_tekst("info status")
czarny = lambda w, h, px: all(max(px(x, y)) < 8 for x in range(5, w, w // 9) for y in range(5, h, h // 7))
jasno = lambda w, h, px: max(max(px(x, y)) for x in range(5, w, w // 9) for y in range(5, h, h // 7)) > 90


obudzony = [0.0]


def klucz_danych(haslo):
    """The master key of the vault on the disk image, taken with its password (testy/host/klucz_magazynu.c)."""
    with open(f"{out}/sen-dane.img", "rb") as d, open(f"{out}/sen-magazyn.bin", "wb") as c:
        d.seek(2048 * 512)
        c.write(d.read(30000 * 512))
    r_ = subprocess.run([os.environ["K1_KLUCZ_MAGAZYNU"], f"{out}/sen-magazyn.bin", haslo], capture_output=True, text=True)
    return bytes.fromhex(r_.stdout.strip()) if r_.returncode == 0 else b""


def w_pamieci(igla):
    """How many times the bytes are in the machine's memory now (all of it, as a thief with the frozen chips would read it)."""
    plik = f"{out}/sen-pamiec.bin"
    mib = int(re.search(r"size: (\d+)", q.monitor_tekst("info memory_size_summary").replace("base memory:", "size:")).group(1)) >> 20
    q.monitor(f'pmemsave 0 {mib << 20} "{plik}"')
    q.czekaj_na(lambda: os.path.exists(plik) and os.path.getsize(plik) == mib << 20, czas=60)
    with open(plik, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
        n, i = 0, m.find(igla)
        while i >= 0:
            n, i = n + 1, m.find(igla, i + 1)
    os.unlink(plik)
    return n


def sen(jak, powod, zasnij, s3=True, we_snie=None):
    """`zasnij` puts the computer to sleep; it sleeps 3 s, then it is woken up. How many sleeps nadzorca logged."""
    # PO_POBUDCE_S: the button that woke it up is not a new wish to sleep; NIE_WIDAC_S: the power button asks for the picture
    time.sleep(max(0, obudzony[0] + (10.5 if powod == "przycisk zasilania" else 1.8) - time.time()))
    n, p_, g = ile(N + r"usypiam"), ile(N + r"pobudka"), ile(E + r"ekran zgaszony")
    pr, w_ = ile(N + r"uśpienie: " + powod), ile(E + r"ekran włączony")
    zasnij()
    sprawdz(f"{jak}: nadzorca usypia ({powod})", czekaj(N + r"uśpienie: " + powod, od=pr, czas=20))
    sprawdz(f"{jak}: najpierw ciemny ekran, potem sen", czekaj(E + r"ekran zgaszony", od=g, czas=20) and
            czekaj(N + rf"usypiam \({'S3' if s3 else 's2idle'}, bez budzika\)", od=n, czas=20))
    if s3:
        sprawdz(f"{jak}: komputer śpi (QEMU: suspended)", q.czekaj_na(spi, czas=60))
        if we_snie:
            we_snie()
        time.sleep(3)  # the length of the sleep itself
        q.monitor("system_wakeup")
    else:
        time.sleep(3)
        q.pisz("shift")  # the keyboard wakes a computer in S0ix
    m = czekaj(N + r"pobudka \(użytkownik\): sen (\d+) s, bez pomiaru baterii, najgłębszy stan", od=p_, czas=60) if s3 else \
        czekaj(N + r"pobudka \(użytkownik\): sen (\d+) s", od=p_, czas=60)
    sprawdz(f"{jak}: obudzony, sen policzony", m and 1 <= int(m.group(1)) <= 60, m.group(0) if m else "brak")
    obudzony[0] = time.time()
    sprawdz(f"{jak}: ekran wrócił, karta pokazała klatkę", czekaj(E + r"ekran włączony", od=w_, czas=30) and
            czekaj(E + r"obraz wrócił po [\d.]+ s \(próba 1\)", od=w_, czas=20))


def widac(nazwa, co):
    """Screenshot `nazwa` once the picture is bright, and the check that it became so (not a black screen)."""
    w, h, px = q.zrzut(nazwa, gdy=jasno)
    sprawdz(co, w > 0 and jasno(w, h, px))


def otworz_start():
    q.klik_w("Pasek", "Start", "ikona")
    return q.czekaj_na_element("Menu Start", czas=20)


if tryb == "nazwy":
    sprawdz("pulpit gotowy, komputer umie spać", czekaj(r"K1-GUI: pulpit gotowy: Start", czas=limit * 0.6) and
            czekaj(r"K1-GUI: komputer umie spać: Uśpij dostępne", czas=20))
    q.czekaj_na_element("Pasek", "Start", czas=60)
    q.klik_w("Pasek", "Notatki", "ikona")
    sprawdz("Notatki otwarte", q.czekaj_na_element("Notatki", czas=40))
    m = otworz_start()
    sprawdz("menu Start: Uśpij, Uruchom ponownie, Wyłącz — wszystkie w panelu, bez „Zablokuj”",
            m and [e["nazwa"] for e in m["elementy"] if e["rodzaj"] == "przycisk"][::-1] == ["Uśpij", "Uruchom ponownie", "Wyłącz"]
            and all(m["x"] <= e["x"] and e["x"] + e["w"] <= m["x"] + m["w"] for e in m["elementy"]),
            str([(e["nazwa"], e["x"], e["w"]) for e in m["elementy"]]) if m else "brak menu")
    sen("Start → Uśpij", "menu Start", lambda: q.klik_w("Menu Start", "Uśpij", "przycisk"))
    sprawdz("bez hasła: po pobudce od razu pulpit z Notatkami, bez ekranu hasła",
            q.czekaj_na_element("Notatki", czas=20) and q.element("Ekran hasła") is None and ile(N + "blokada:") == 0)
    widac("po-snie", "po pobudce widać pulpit")
    q.monitor("sendkey ctrl-alt-delete")
    sprawdz("ekran zabezpieczeń ma „Uśpij”", q.czekaj_na_element("Ekran zabezpieczeń", "Uśpij", czas=20))
    q.zrzut("ekran-zabezpieczen")
    sen("Ctrl+Alt+Del → Uśpij", "menu Start", lambda: q.klik_w("Ekran zabezpieczeń", "Uśpij", "przycisk"))
    sprawdz("ekran zabezpieczeń zamknięty po pobudce",
            q.czekaj_na(lambda: q.element("Ekran zabezpieczeń") is None, czas=20))
    sen("przycisk zasilania", "przycisk zasilania", lambda: q.monitor("system_powerdown"))
    sen("klawisz uśpienia", "klawisz uśpienia", lambda: q.monitor("sendkey sleep"))
    # the password: the security screen's form, then the same with a lock
    q.monitor("sendkey ctrl-alt-delete")
    q.klik_w("Ekran zabezpieczeń", "Hasło", "przycisk")
    q.czekaj_na_element("Ekran zabezpieczeń", "Zapisz", czas=30)
    q.pisz("t", "a", "j", "n", "e", "1", "tab", "t", "a", "j", "n", "e", "1", "ret")
    sprawdz("hasło ustawione", czekaj(r"K1-SKARBIEC: hasło ustawione", czas=120))
    q.pisz("esc")
    q.pisz("esc")
    q.czekaj_na(lambda: q.element("Ekran zabezpieczeń") is None, czas=10)
    m = otworz_start()
    p_ = [e["nazwa"] for e in m["elementy"] if e["rodzaj"] == "przycisk"][::-1] if m else []
    sprawdz("z hasłem: cztery przyciski w menu Start", p_ == ["Zablokuj", "Uśpij", "Uruchom ponownie", "Wyłącz"], str(p_))
    q.zrzut("menu-start")
    # 0.31.0 (ADR 0121): the key of the data is in the memory of a working computer, not of a sleeping one
    klucz = klucz_danych("tajne1")
    jest = w_pamieci(klucz) if klucz else -1
    sprawdz("klucz danych K1 da się znaleźć w pamięci działającego komputera (sprawdzenie szukania)", jest >= 1, str(jest))
    q.klik_w("Pasek", "Notatki", "ikona")  # the window has the focus again
    q.klik_w("Pasek", "Notatki", "ikona")
    q.czekaj_na_element("Notatki", czas=20)
    otworz_start()
    znaki = ile(r"K1-NOTATKI: ")
    wynik = []
    sen("z hasłem: Start → Uśpij", "menu Start", lambda: q.klik_w("Menu Start", "Uśpij", "przycisk"),
        we_snie=lambda: wynik.append(w_pamieci(klucz) if klucz else -1))
    sprawdz("przed snem skarbiec kończy pracę i wymazuje klucz danych",
            czekaj(r"K1-SKARBIEC: klucz danych wymazany z pamięci na czas snu", czas=5) and
            0 < tekst().find("K1-NADZORCA: sen: klucz danych wymazany") < tekst().rfind("K1-NADZORCA: usypiam"))
    sprawdz("NEGATYWNE: w całej pamięci uśpionego komputera nie ma klucza danych", wynik == [0], str(wynik))
    sprawdz("z hasłem: po pobudce ekran hasła, sesja zablokowana", czekaj(E + r"sesja zablokowana", czas=5) and
            q.czekaj_na_element("Ekran hasła", czas=60))
    sprawdz("NEGATYWNE: opis ekranu nie zna okien pod ekranem hasła", q.element("Notatki") is None and
            q.element("Pasek") is None, ", ".join(x["nazwa"] for x in q.ekran()))
    widac("blokada", "widać ekran hasła nad zablokowaną sesją")
    przed = ile(E + r"Ctrl\+Alt\+Del"), ile(r"menu Start otwarte")
    q.monitor("sendkey ctrl-alt-delete")
    q.monitor("sendkey meta_l")
    sprawdz("NEGATYWNE: Ctrl+Alt+Del i klawisz Start nie sięgają pod ekran hasła",
            q.cisza(r"K1-GUI: ekran zabezpieczeń otwarty", 3) and
            (ile(E + r"Ctrl\+Alt\+Del"), ile(r"menu Start otwarte")) == przed)
    q.pisz("z", "l", "e", "1", "ret")
    sprawdz("NEGATYWNE: złe hasło nie otwiera sesji i nie oddaje klucza", czekaj(r"K1-LOGOWANIE: złe hasło", czas=120) and
            ile(r"K1-SKARBIEC: klucz danych wrócił") == 0 and ile(N + r"blokada zdjęta") == 0 and q.element("Notatki") is None)
    q.pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("dobre hasło: ta sama sesja wraca", czekaj(N + r"blokada zdjęta", czas=120) and
            q.czekaj_na_element("Notatki", czas=30) and q.czekaj_na(lambda: q.element("Ekran hasła") is None, czas=20))
    sprawdz("po haśle klucz danych wrócił", ile(r"K1-SKARBIEC: klucz danych wrócił po haśle") == 1)
    sprawdz("sesja nie zaczęła się od nowa: jeden pulpit, jedne Notatki, żaden znak hasła w nich",
            ile(r"K1-GUI: pulpit gotowy: Start") == 1 and ile(N + r"uruchomiono notatki") == 1 and
            ile(r"K1-NOTATKI: ") == znaki, f"wiersze Notatek: {znaki} → {ile(r'K1-NOTATKI: ')}")
    widac("odblokowana", "widać pulpit po odblokowaniu")
if tryb == "haslo":
    sprawdz("ekran hasła: kurtyna z ciemności", czekaj(E + r"kurtyna: magazyn czeka na hasło \(tapeta [0-4]\)", czas=limit * 0.6) and
            czekaj(E + r"pierwsza klatka: ciemność przed ekranem hasła", czas=5) and
            czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", czas=60))
    widac("haslo", "widać ekran hasła przy starcie")
    m = czekaj(r"K1-LOGOWANIE: ekran hasła gotowy \(.*wyłączanie (\d+),(\d+)\)", czas=5)
    if m:
        q.kursor[:] = list(q.kursor_teraz() or (960, 400))  # where ekran puts it at the start, until the mouse moves
        sen("ekran hasła → Uśpij", "ekran hasła", lambda: q.klik(int(m.group(1)) - 40, int(m.group(2))))
    sprawdz("przed hasłem nie ma czego blokować", ile(N + r"blokada:") == 0)
    q.pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("po haśle kurtyna czeka na pulpit, potem go odsłania", czekaj(r"K1-GUI: pulpit gotowy", czas=120) and
            czekaj(E + r"kurtyna: pulpit gotowy po [\d.]+ s — odsłaniam", czas=30))
    t_ = tekst()
    sprawdz("odsłania dopiero gotowy", 0 < t_.find("K1-GUI: pulpit gotowy") < t_.find("K1-EKRAN: kurtyna: pulpit gotowy"))
    widac("pulpit", "widać odsłonięty pulpit")
    sen("obraz wydania: przycisk zasilania", "przycisk zasilania", lambda: q.monitor("system_powerdown"))
    sprawdz("po pobudce ekran hasła", czekaj(E + r"sesja zablokowana", czas=5) and
            czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", od=1, czas=60))
    widac("haslo-po-snie", "widać ekran hasła po pobudce")
    q.pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("dobre hasło: sesja wraca", czekaj(E + r"sesja odblokowana", czas=120))
if tryb == "s2idle":
    sprawdz("pulpit gotowy", czekaj(r"K1-GUI: pulpit gotowy: Start", czas=limit * 0.6) and
            czekaj(r"K1-GUI: komputer umie spać", czas=20))
    sen("s2idle: przycisk zasilania", "przycisk zasilania", lambda: q.monitor("system_powerdown"), s3=False)
    widac("po-s2idle", "po pobudce z s2idle widać pulpit")
if tryb == "pokrywa":
    sprawdz("pulpit gotowy, pokrywa znaleziona", czekaj(r"K1-GUI: pulpit gotowy: Start", czas=limit * 0.6) and
            czekaj(r"K1-GUI: komputer umie spać", czas=20) and czekaj(N + r"pokrywa: event\d+", czas=5))
    pokrywa = lambda zamknieta: q.monitor(f"o /b 0x82 {int(zamknieta)}")
    przycisk = lambda: q.monitor("system_powerdown")
    sny, wlaczony = lambda: ile(N + r"usypiam"), lambda: ile(E + r"ekran włączony")
    sen("otwarta pokrywa", "przycisk zasilania", przycisk, s3=False)
    sprawdz("NEGATYWNE: sama pobudka (KEY_WAKEUP jądra) nie jest prośbą o sen", q.cisza(N + r"uśpienie:", 2.5))
    n, w = sny(), wlaczony()
    przycisk()
    sprawdz("przycisk zasilania tuż po pobudce: obraz od nowa, bez snu",
            czekaj(N + r"obraz od nowa: przycisk zasilania tuż po pobudce", czas=10) and czekaj(E + r"ekran włączony", od=w, czas=10)
            and czekaj(E + r"obraz wrócił", od=w, czas=20) and sny() == n)
    pokrywa(True)
    przycisk()
    sprawdz("drugie naciśnięcie usypia", czekaj(N + r"usypiam", od=n, czas=20))
    time.sleep(2)
    w = wlaczony()
    q.pisz("shift")
    sprawdz("obudzony przy zamkniętej pokrywie śpi dalej", czekaj(N + r"pobudka \(pokrywa zamknięta\) — śpię dalej; obudziło: \S", czas=20)
            and czekaj(N + r"usypiam", od=n + 1, czas=20))
    sprawdz("NEGATYWNE: ekran przy zamkniętej pokrywie zostaje zgaszony", wlaczony() == w)
    time.sleep(2)
    pokrywa(False)
    q.pisz("shift")
    sprawdz("pokrywa otwarta: obraz wraca", czekaj(N + r"pobudka \((użytkownik|klawisz)\)", od=1, czas=20) and
            czekaj(E + r"ekran włączony", od=w, czas=20) and czekaj(E + r"obraz wrócił", od=w, czas=20))
    time.sleep(1.8)
    n, w, p_ = sny(), wlaczony(), ile(N + r"uśpienie: pokrywa zamknięta")
    pokrywa(True)
    q.monitor("sendkey sleep")
    sprawdz("zamknięta: usypia klawiszem", czekaj(N + r"usypiam", od=n, czas=20))
    time.sleep(2)
    przycisk()  # the kernel reports the closed lid only now, after this very sleep
    sprawdz("przycisk zasilania budzi także, gdy firmware mówi „zamknięta”",
            czekaj(N + r"pobudka \(użytkownik\): sen .*; obudziło: .*(PNP0C0C|LNXPWRBN)", czas=20) and
            czekaj(E + r"ekran włączony", od=w, czas=20))
    sprawdz("NEGATYWNE: nie zasypia od razu — jest czas nacisnąć klawisz", q.cisza(N + r"uśpienie: pokrywa zamknięta", 10))
    sprawdz("nikt niczego nie dotknął: po pół minuty przy zamkniętej pokrywie śpi dalej",
            czekaj(N + r"uśpienie: pokrywa zamknięta", od=p_, czas=45) and czekaj(N + r"usypiam", od=n + 1, czas=20))
    time.sleep(2)
    przycisk()
    czekaj(E + r"ekran włączony", od=w + 1, czas=20)
    time.sleep(1)
    q.pisz("shift")
    sprawdz("ktoś nacisnął klawisz: przy „zamkniętej” pokrywie nie zasypia", q.cisza(N + r"uśpienie: pokrywa zamknięta", 33))
    widac("pokrywa-otwarta", "na koniec widać pulpit")
t_ = tekst()
sprawdz("hasło nie trafia do logu", "tajne1" not in t_ and "zle1" not in t_)
sprawdz("bez błędów", "Kernel panic" not in t_ and "BŁĄD" not in t_ and "zabronione wywołanie" not in t_ and "odrzucono" not in t_,
        "; ".join(re.findall(r".*(?:BŁĄD|zabronione wywołanie|odrzucono).*", t_)[:3]))
q.koniec()
PY

echo "[k1] test 0.29.0: uśpienie i ekran hasła"
scenariusz nazwy --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$DYSK_DANYCH $ZNAK_OPISU"
scenariusz haslo --qemu "$DYSK_DANYCH"
iasl -p "$TESTY/sen-pokrywa" "$K1_REPO/testy/acpi/pokrywa.asl" >/dev/null 2>&1 || blad "iasl: testy/acpi/pokrywa.asl"
scenariusz pokrywa --cmdline "$(cat "$K1_REPO/jadro/cmdline") mem_sleep_default=s2idle" \
    --qemu "$S3 -acpitable file=$TESTY/sen-pokrywa.aml"
scenariusz s2idle --cmdline "$(cat "$K1_REPO/jadro/cmdline") mem_sleep_default=s2idle" --qemu "$S3"
if [ "$r" -ne 0 ]; then blad "test uśpienia"; fi
echo "[k1] test uśpienia: OK"
