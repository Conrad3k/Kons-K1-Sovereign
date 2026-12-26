#!/bin/sh
# Test plików ze strefy do Plików (0.11.0 krok 2, ADR 0052; powtarzalny, działa też w emulacji bez KVM): obraz testowy
# z małym dyskiem o numerze seryjnym „k1-test-pobranych”. Program testowy w K1 uruchamia strefę próbną w trybach
# pobierania (src/strefa/gosc/pobrane.c), a ona — jak agent przeglądarki — zgłasza pliki na porcie plików VMM:
#   1. uczciwa: 4 pliki naraz — okienka K1 po kolei („Strefa próbna pobrała plik”), ten skrypt klika: „Zapisz
#      w Pobranych” dla trzech, „Zostaw w przeglądarce” dla „zostaw.bin”; zrzut okienka; gość dostaje wyniki. Zostawiony
#      nadal da się zapisać (0.28.5): program testowy prosi o to po chwili, jak „Zapisz w Plikach” w panelu okna strefy
#   2. zapisane w Pliki → Pobrane (program testowy czyta jak Pliki): „raport (test).txt” 3 kawałki, bajt w bajt;
#      „zły/plik\x01.pdf” jako „zły_plik_.pdf” (zasady nazw K1), typ PDF z treści; „pusty.txt” 0 B; „zostaw.bin” zapisany później;
#      pochodzenie strefy próbnej („ze strefy próbnej”), twórca = strefa
#   3. NEGATYWNE (program testowy mówi „Zapisz” każdemu plikowi): bajty bez zgody, więcej bajtów niż rozmiar, ramka bez
#      typu — VMM zamyka tylko port plików, strefa żyje; zalew 20 plików — 4 przyjęte, reszta „odmowa”; plik 5 GB —
#      „za duży”; BRAK w połowie bajtów i koniec strefy w połowie — nic połowicznego w Plikach
#   4. (0.11.0 krok 3) PLIKI DO STREFY: trzy pliki z Dokumentów — „Wyślij do” dwa razy, „Otwórz za pomocą” raz (program
#      testowy jak Pliki po geście) — strefa próbna (tryb 20, gosc/odbior.c) dostaje je bajt w bajt; wracają zmienione (jak po
#      Ctrl+S), bez żadnego pytania (0.28.5, ADR 0104): dwa zapisy jednego — oba w oryginale, w Koszu jedna wersja sprzed
#      otwarcia; zmieniony w międzyczasie w K1 — nowy obok, zmiana z K1 cała; wyrzucony w międzyczasie do Kosza — nowy na jego
#      miejscu; NEGATYWNE: zmiana pliku, którego K1 strefie nie dał — odmowa
#   5. (0.11.0 krok 4) PRZECIĄGANIE NA OKNO STREFY: plik z pulpitu (program testowy kładzie go w Pulpicie) przeciągnięty
#      myszą na okno strefy próbnej — przy kursorze znak K1 „Kopia do sesji…” (zrzut), strefa nic nie dostaje, póki kursor
#      tylko jest nad oknem (NEGATYWNE); po puszczeniu: UPUSC w punkcie puszczenia i kopia bajt w bajt w trybie upuszczenia
#   5b. (0.30.0, ADR 0116) PLIK Z PENDRIVE'A NA OKNO STREFY: z listy Plików, bez importu — bajty idą czytnik → nadzorca →
#      VMM; w Plikach nic nie przybywa
#   6. (0.11.0 krok 5) SCHOWEK: bez Ctrl+V strefa nic nie dostaje; kopia strefy bez gestu — K1 odmawia; Notatki: tekst,
#      Ctrl+A, Ctrl+C → Ctrl+V w oknie strefy: strefa dostaje dokładnie ten tekst (klawisz czeka na jej potwierdzenie);
#      kopia ze strefy → Ctrl+V w Notatkach; NEGATYWNE: zalew 20 kopii, znak sterujący, długość ponad 1 MiB (port zamknięty)
#   7. K1 działa dalej; w logu K1 żadnej nazwy pliku ani tekstu schowka (niezmiennik 8)
# Dowody: build/testy/pobrane.log, build/testy/pobrane-okienko.png. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-1800}
mkdir -p "$TESTY"; rm -f "$TESTY"/pobrane*
CMDLINE="$(cat "$K1_REPO/jadro/cmdline")"
ZNAK=$TESTY/pobrane-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
EMULACJA=--emulacja # without KVM too: one emulated processor (docs/PULAPKI.md: with two, one of them stops now and then)
if [ -w /dev/kvm ] && grep -qsE '^(1|Y)$' /sys/module/kvm_intel/parameters/nested /sys/module/kvm_amd/parameters/nested; then
    EMULACJA=
fi

# 0.30.0: a stick with one file, its bytes as the zone checks them (odbior_wzor in src/strefa/gosc/odbior.c)
PEN=$TESTY/pobrane-pendrive.img
python3 -I - "$TESTY/pobrane-z-pendrive.bin" <<'PY'
import sys
open(sys.argv[1], "wb").write(bytes((i * 13 + 5) & 255 for i in range(1500000)))
PY
truncate -s 16M "$PEN"
MTOOLS_SKIP_CHECK=1 mformat -i "$PEN" -v PENDRIVE :: && mcopy -i "$PEN" "$TESTY/pobrane-z-pendrive.bin" ::/z-pendrive.bin ||
    blad "mtools (pendrive)"

cat > "$K1_BUDOWA/pobrane.py" <<'PY'
import os, re, subprocess, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
repo, out, limit, cmdline, znak, emulacja = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4], sys.argv[5], sys.argv[6:]
ZNAK = (f"-drive if=none,id=znak,file={znak},format=raw,readonly=on -device virtio-blk-pci,drive=znak,"
        f"serial=k1-test-pobranych,addr=0x1e -device qemu-xhci,id=xhci -drive if=none,id=pen,format=raw,readonly=on,"
        f"file={out}/pobrane-pendrive.img -device usb-storage,bus=xhci.0,drive=pen")
log, mon = f"{out}/pobrane.log", f"{out}/pobrane.sock"
for f in (log, mon):
    if os.path.exists(f):
        os.remove(f)
qemu = subprocess.Popen([f"{repo}/scripts/uruchom-qemu.sh", "--obraz", f"{repo}/build/wynik/rdzen-test.squashfs",
                         "--cmdline", cmdline, "--log", log, "--monitor", mon, "--czas", str(int(limit)),
                         "--pamiec", "1024", "--qemu", ZNAK] + emulacja)
q = Maszyna(log, mon, out, limit, "pobrane")
czekaj, sprawdz = q.czekaj, q.sprawdz
OKIENKO = (r"K1-GUI: okienko \(pobranie\): sesja 1, plik (\d+); Zapisz w Pobranych (\d+),(\d+); "
           r"(?:Zapisz i otwórz w… \d+,\d+; )?Zostaw w przeglądarce (\d+),(\d+)")

# 1. the honest zone: four files, the windows one after another
sprawdz("strefa próbna zgłasza 4 pliki na porcie plików VMM",
        czekaj(r"K1-TEST: pobrane: tryb testu pobranych", czas=600) and
        czekaj(r"K1-GOSC: pobrane: zgłoszone 4 pliki", czas=600) and
        czekaj(r"K1-NADZORCA: strefa 1: plik 1 \(2101473 B\) — decyduje pulpit", czas=60))
for i in range(4):
    m = czekaj(OKIENKO, od=i, czas=300)
    if not m:
        sprawdz(f"okienko pobrania nr {i + 1}", False, "brak")
        break
    plik = int(m.group(1))
    if i == 0:
        q.zrzut("pobrane-okienko")
    zostaw = plik == 3  # "zostaw.bin": the third file the zone told of (the VMM's numbers 1..4)
    x, y = (int(m.group(4)), int(m.group(5))) if zostaw else (int(m.group(2)), int(m.group(3)))
    q.klik(x, y)
    sprawdz(f"okienko pliku {plik}: „{'Zostaw w przeglądarce' if zostaw else 'Zapisz w Pobranych'}”",
            czekaj(rf"K1-GUI: okienko \(pobranie\): sesja 1, plik {plik}: "
                   rf"{'Zostaw w przeglądarce' if zostaw else 'Zapisz w Pobranych'}", czas=60))
for nr in (11, 12, 14):
    sprawdz(f"gość: plik {nr} — wynik 0 (zapisany w Plikach)",
            czekaj(rf"K1-GOSC: pobrane: plik {nr} — wynik 0\b", czas=600))
ZAPISANY = r"K1-NADZORCA: strefa 1: plik \d+ — zapisany w Pobranych"
sprawdz("nadzorca: 3 pliki zapisane w Pobranych, 1 zostaje w strefie i nic nie wysyła, póki użytkownik nie zechce",
        czekaj(r"K1-NADZORCA: strefa 1: plik 1 — zapisany w Pobranych \(2101473 B\)", czas=60) and
        czekaj(r"K1-NADZORCA: strefa 1: plik 3 zostaje w strefie", czas=60) and q.ile(ZAPISANY) == 3 and
        q.ile(r"K1-GOSC: pobrane: plik 13 —") == 0)
sprawdz("zostawiony plik zapisany później (jak „Zapisz w Plikach” w panelu okna)",
        czekaj(r"K1-TEST: pobrane: zostawiony plik — jednak zapisz", czas=300) and
        czekaj(r"K1-GOSC: pobrane: plik 13 — wynik 0\b", czas=300) and q.ile(ZAPISANY) == 4)

# 3. hostile
ZLY = r"K1-GOSC: pobrane zły "
for co in ("bajty bez zgody", "więcej niż rozmiar", "zła ramka"):
    sprawdz(f"NEGATYWNY: {co} — VMM zamyka tylko port plików, strefa żyje", czekaj(ZLY + co + ": port zamknięty", czas=600))
z = czekaj(ZLY + r"zalew: wyniki (\d+), odmowy (\d+)", czas=600)
# At most 4 wait at once. On a slow machine the zone gives a place back before the last files come, and K1 rightly takes one
# more (0.28.7: 15 refusals): so the files that wait are counted as they come and go, not the refusals
zalew = q.tekst().split("pobrane zły zła ramka: port zamknięty")[-1].split("pobrane zły zalew:")[0]
czekaly, naraz, najwiecej = 0, 0, 0
for m in re.finditer(r"K1-NADZORCA: strefa 1: plik \d+ (?:\(10 B\) — decyduje pulpit|— (przerwany))", zalew):
    naraz += -1 if m.group(1) else 1
    czekaly += m.group(1) is None
    najwiecej = max(najwiecej, naraz)
sprawdz("NEGATYWNY: zalew 20 plików — najwyżej 4 czekają, reszta dostaje „odmowa”",
        z and z.group(1) == "20" and 1 <= najwiecej <= 4 and int(z.group(2)) == 20 - czekaly > 0,
        f"{z.group(0) if z else 'brak'}; przyjęte {czekaly}, najwięcej naraz {najwiecej}")
sprawdz("NEGATYWNY: plik 5 GB — „za duży dla Plików”", czekaj(ZLY + r"za duży: wynik 3\b", czas=300))
sprawdz("NEGATYWNY: BRAK w połowie bajtów — plik przerwany", czekaj(ZLY + r"brak w trakcie: wynik 1\b", czas=300))
sprawdz("NEGATYWNY: koniec strefy w połowie bajtów — nadzorca porzuca zapis",
        czekaj(ZLY + r"koniec strefy w trakcie: wyłączam", czas=300) and
        czekaj(r"K1-NADZORCA: strefa 1: plik \d+ — przerwany", czas=120))
sprawdz("VMM: 3 złamania zasad portu plików (połączenie zamknięte), maszyna żyła do końca",
        len(re.findall(r"K1-STREFA: pliki: strefa złamała zasady portu plików", q.tekst())) == 3)

# 2. what is in Pobrane
s = czekaj(r"K1-TEST: pobrane: sprawdzenie (\S+)", czas=300)
sprawdz("Pliki → Pobrane: cztery pliki ze strefy (nazwa naprawiona, PDF z treści, pusty, duży bajt w bajt, zapisany później) "
        "i nic od złośliwej strefy", s and s.group(1) == "OK",
        (czekaj(r"K1-TEST: pobrane: w Pobranych .*", czas=5) or s).group(0) if s else "brak")

# 4. step 3: files to the zone and their changed versions back
n_ok = q.ile(r"K1-GUI: okienko \(")  # no more of them from here on
for nr, rozmiar, otworz in ((1, 1572864, ""), (2, 1000, ""), (3, 300, ", otworzyć")):
    sprawdz(f"plik {nr} z Dokumentów w strefie bajt w bajt ({rozmiar} B){' — „Otwórz w”' if otworz else ''}",
            czekaj(rf"K1-GOSC: odbiór: plik {nr} z K1 \({rozmiar} B, zgodny\){otworz}", czas=600))
ZAPIS = r"K1-NADZORCA: strefa 1: plik \d+ — zapisany {} \({} B\)"
sprawdz("zmieniony plik wraca do oryginału bez pytania, dwa razy; pasek okna mówi „Zapisano w Plikach”",
        czekaj(ZAPIS.format("w oryginale", 777), czas=300) and czekaj(ZAPIS.format("w oryginale", 778), czas=120) and
        czekaj(r"K1-EKRAN: strefa 1: przycisk „Pliki” — zapisano, do zapisania 0", czas=30))
sprawdz("zmieniony w międzyczasie w K1 i wyrzucony do Kosza: wersje ze strefy obok, nic nadpisane",
        czekaj(r"K1-TEST: pobrane: w międzyczasie K1 zmienia b: 1, c do Kosza: 1", czas=120) and
        czekaj(ZAPIS.format("obok oryginału", 777), od=1, czas=300) and
        q.ile(r"K1-NADZORCA: strefa 1: plik \d+ — oryginał zmienił się albo go nie ma: obok") == 2)
for co in ("zmiana pliku 1", "druga zmiana pliku 1", "zmiana pliku 2", "zmiana pliku 3"):
    sprawdz(f"gość: {co} — wynik 0", czekaj(rf"K1-GOSC: odbiór: {co} — wynik 0\b", czas=300))
sprawdz("NEGATYWNY: zmiana pliku, którego K1 strefie nie dał — odmowa; żadne okienko o nic nie pytało",
        czekaj(r"K1-GOSC: odbiór zły: zmiana pliku, którego K1 nie dał — wynik 4\b", czas=300) and
        czekaj(r"K1-NADZORCA: strefa 1: plik \d+ odrzucony \(zmiana pliku, którego K1 tej strefie nie dał\)", czas=30) and
        q.ile(r"K1-GUI: okienko \(") == n_ok)
# 5. step 4: a file of the desktop dragged onto the zone's window — a copy at the drop, nothing while only over it
IKONY = r"K1-GUI: ikony na pulpicie \(siatka \d+x\d+, co \d+,\d+\): (.*)"
sprawdz("plik na pulpicie (program testowy) i strefa czeka na upuszczenie",
        czekaj(r"K1-TEST: pobrane: plik na pulpicie do upuszczenia: 1", czas=60) and
        czekaj(r"K1-GOSC: odbiór: czekam na upuszczenie na okno", czas=600))
ikony = {}
for czesc in (re.findall(IKONY, q.tekst()) or [""])[-1].split("; "):
    if czesc.startswith("plik "):
        nazwa, xy = czesc.rsplit(" ", 1)
        ikony[nazwa] = tuple(int(v) for v in xy.split(","))
okna = re.findall(r"K1-EKRAN: okno \d+ \(strefa\) (\d+)x(\d+) w (\d+),(\d+)", q.tekst())
if sprawdz("ikona pliku na pulpicie i okno strefy na ekranie", ikony and okna, f"{ikony} {okna[-1:]}"):
    ow, oh, ox, oy = (int(v) for v in okna[-1])
    # the zone's window covers the desktop's first icons: moved right by its title bar (K1's frame, 40 px above)
    n_p = q.ile(r"K1-EKRAN: okno \d+ przesunięte do")
    q.przeciagnij(ox + 300, oy - 20, ox + 300 + 480, oy - 20)
    p_ = czekaj(r"K1-EKRAN: okno \d+ przesunięte do (-?\d+),(-?\d+)", od=n_p, czas=30)
    if p_:
        ox, oy = int(p_.group(1)), int(p_.group(2))
    cel, start = (ox + 200, oy + 300), next(iter(ikony.values()))
    q.idz(*start)
    q.przycisk(True)
    for i in range(1, 5):
        q.idz(start[0] + (cel[0] - start[0]) * i // 4, start[1] + (cel[1] - start[1]) * i // 4)
    q.zrzut("pobrane-upusc-znak", gdy=lambda w, h, px: True)
    sprawdz("NEGATYWNY: kursor z plikiem nad oknem strefy — strefa nic nie dostaje przed puszczeniem",
            q.cisza(r"K1-GOSC: odbiór: upuszczenie \d", 3) and q.ile(r"K1-STREFA: pliki: upuszczono") == 0)
    q.przycisk(False)
    sprawdz("ekran: upuszczenie na okno strefy — 1 plik do strefy 1",
            czekaj(r"K1-EKRAN: przeciąganie między oknami: 1 plików do strefy 1 ", czas=30))
    u = czekaj(r"K1-GOSC: odbiór: upuszczenie 1 plików w (\d+),(\d+)", czas=300)
    sprawdz("gość: UPUSC w punkcie puszczenia (współrzędne obrazu strefy)",
            u and abs(int(u.group(1)) - 200) <= 2 and abs(int(u.group(2)) - 300) <= 2, u.group(0) if u else "brak")
    sprawdz("gość: kopia pliku z pulpitu bajt w bajt, w trybie upuszczenia",
            czekaj(r"K1-GOSC: odbiór: plik \d+ z K1 \(2500 B, zgodny\), upuszczony", czas=300) and
            czekaj(r"K1-GOSC: odbiór: upuszczone pliki zgodne: 1, z trybem upuszczenia: 1", czas=60))

# 5b. 0.30.0: a file of a USB stick, from the list of Pliki onto the zone's window, without an import
n_w = q.ile(r"K1-PLIKI: widok: Pendrive, 1 elementów")
pl = None
ik = re.search(r"(?:^|; )Pliki (\d+),(\d+)", (re.findall(IKONY, q.tekst()) or [""])[-1])
if ik:
    q.dwuklik(int(ik.group(1)), int(ik.group(2)))
    pl = czekaj(r"K1-EKRAN: okno \d+ \(pliki\) (\d+)x(\d+) w (\d+),(\d+)", czas=60)
uk = czekaj(r"K1-PLIKI: układ: .*wiersze od (\d+),(\d+) co \d+; .*Pendrive (\d+),(\d+)", czas=60)
if sprawdz("Pliki otwarte, pendrive podłączony", pl and uk and czekaj(r"K1-PLIKI: pendrive 1: czytnik gotowy, ma nazwę", czas=60)):
    pw, ph, ox, oy = (int(v) for v in pl.groups())
    rx, ry, dx, dy = (int(v) for v in uk.groups())
    q.klik(ox + dx, oy + dy)
    sprawdz("plik na pendrivie w Plikach", czekaj(r"K1-PLIKI: widok: Pendrive, 1 elementów", od=n_w, czas=60))
    q.przeciagnij(ox + rx, oy + ry, ox + pw + 40, oy + ph // 2, krokow=6)
    sprawdz("plik z pendrive'a upuszczony na okno strefy: nadzorca bierze go od czytnika, bez importu",
            czekaj(r"K1-EKRAN: przeciąganie między oknami: 1 plików do strefy 1 ", od=1, czas=30) and
            czekaj(r"K1-NADZORCA: plik \d+ z pendrive'a do strefy 1", czas=60))
    sprawdz("gość: plik z pendrive'a bajt w bajt (1,5 MB), w trybie upuszczenia",
            czekaj(r"K1-GOSC: odbiór: plik \d+ z K1 \(1500000 B, zgodny\), upuszczony", czas=300) and
            czekaj(r"K1-GOSC: odbiór: upuszczone pliki zgodne: 1, z trybem upuszczenia: 1", od=1, czas=60))
    sprawdz("w Plikach nic nie przybyło: żadnego importu", q.ile(r"K1-PLIKI: import:") == 0)
    q.klik(ox + pw - 8 - 14, oy + 22)  # × of Pliki
    czekaj(r"K1-PLIKI: okno zamknięte przez użytkownika", czas=30)

# 6. step 5: the clipboard — Notatki and the zone
sprawdz("schowek: bez Ctrl+V strefa nic nie dostaje; kopia bez gestu — ekran odmawia",
        czekaj(r"K1-GOSC: schowek: bez Ctrl\+V nic nie przyszło", czas=300) and
        czekaj(r"K1-EKRAN: odrzucono komunikat \(strefa\): schowek: kopia bez gestu", czas=60))
pas = re.findall(r"K1-GUI: (?:pulpit gotowy|pasek zmieniony): Start (\d+),(\d+), aplikacje od (\d+),(\d+) co (\d+)", q.tekst())
n_ok = q.ile(r"K1-EKRAN: okno \d+ \(notatki\)")
if pas:
    q.klik(int(pas[-1][2]) + int(pas[-1][4]), int(pas[-1][3]))  # Notatki: the second on the bar
no = czekaj(r"K1-EKRAN: okno \d+ \(notatki\) (\d+)x(\d+) w (\d+),(\d+)", od=n_ok, czas=60)
if sprawdz("Notatki otwarte z paska", no):
    nw, nh, nx, ny = (int(v) for v in no.groups())
    un = czekaj(r"K1-NOTATKI: układ: nowa (\d+),(\d+)", czas=30)
    czekaj(r"K1-NOTATKI: notatki wczytane", czas=60)
    if un:
        q.klik(nx + int(un.group(1)), ny + int(un.group(2)))  # a new note: b of step 4 is one, too (Notatki made it)
    q.klik(nx + nw * 2 // 3, ny + nh // 2)  # its text
    q.pisz("k", "1", "spc", "t", "e", "s", "t", "ctrl-a", "ctrl-c")
    sprawdz("Notatki: Ctrl+A, Ctrl+C — ekran ma 7 B z K1",
            czekaj(r"K1-NOTATKI: schowek: skopiowano 7 B", czas=60) and czekaj(r"K1-EKRAN: schowek: skopiowano 7 B \(z K1 0\)", czas=30))
    st = re.findall(r"K1-EKRAN: okno \d+ \(strefa\) (\d+)x(\d+) w (-?\d+),(-?\d+)", q.tekst())
    pz = re.findall(r"K1-EKRAN: okno \d+ przesunięte do (-?\d+),(-?\d+)", q.tekst())
    sx, sy = (int(pz[-1][0]), int(pz[-1][1])) if pz else (int(st[-1][2]), int(st[-1][3]))
    # the zone's window, right of Notatki (they cover its left part): the focus and a gesture
    q.klik(max(nx + nw + 50, sx + 50), ny + nh // 2)
    q.pisz("ctrl-v")
    sprawdz("Ctrl+V w oknie strefy: ekran daje tekst przed klawiszem, VMM czeka na gościa, gość ma dokładnie ten tekst",
            czekaj(r"K1-EKRAN: schowek: Ctrl\+V w oknie strefy 1 — tekst dany \(7 B", czas=60) and
            czekaj(r"K1-STREFA: schowek: tekst z K1 dla Ctrl\+V \(7 B\)", czas=60) and
            czekaj(r"K1-GOSC: schowek: tekst z K1 7 B, zgodny", czas=120))
    sprawdz("kopia ze strefy po geście: ekran ją bierze",
            czekaj(r"K1-EKRAN: schowek: skopiowano 18 B \(ze strefy 1\)", czas=60))
    q.klik(min(nx + 300, sx - 40), ny + nh // 2)  # Notatki, left of the zone's window (on top of them now)
    q.pisz("ctrl-v")
    sprawdz("Ctrl+V w Notatkach: tekst ze strefy", czekaj(r"K1-NOTATKI: schowek: wklejono 18 B", czas=60))
    ZLAMANIE = r"K1-STREFA: pliki: strefa złamała zasady portu plików \((schowek|zła ramka)\)"
    n_zl = q.ile(ZLAMANIE)
    sprawdz("NEGATYWNE: zalew kopii i znak sterujący — VMM odrzuca; długość ponad 1 MiB — port plików zamknięty",
            czekaj(r"K1-GOSC: schowek zły: zalew 20, znak sterujący, za długi — wysłane", czas=180) and
            czekaj(ZLAMANIE, od=n_zl, czas=60) and
            q.ile(r"K1-EKRAN: schowek: skopiowano 5 B") <= 2)

d = czekaj(r"K1-TEST: pobrane: do strefy (\S+)", czas=600)
sprawdz("w Plikach: oryginał z ostatnią wersją, jedna sprzed otwarcia w Koszu; konflikt i usunięty — nowe pliki obok",
        d and d.group(1) == "OK", (czekaj(r"K1-TEST: pobrane: zmiany z powrotem .*", czas=5) or d).group(0) if d else "brak")

t_ = q.tekst()
sprawdz("K1 działa dalej: nadzorca, ekran i pulpit bez awarii; bez zabronionych wywołań i paniki",
        czekaj(r"K1-TEST: pobrane: koniec scenariusza", czas=120) and
        not re.search(r"K1-NADZORCA: (ekran|gui|skarbiec|nadzorca).*zakończon", t_) and "zabronione wywołanie" not in t_ and
        "Kernel panic" not in t_)
k1 = "\n".join(l for l in t_.splitlines() if re.match(r"\s*K1-(NADZORCA|STREFA|GUI|SKARBIEC|EKRAN)", l))
sprawdz("w logu K1 żadnej nazwy pliku ze strefy (niezmiennik 8)",
        not re.search(r"raport|zostaw\.bin|pusty\.txt|plik_\.pdf|zalew\.bin|duzy\.iso|przerwany\.bin|do-strefy|obcy\.bin|upusc\.bin|z-pendrive|k1 test|tekst-ze-strefy", k1))
q.monitor("quit")
qemu.wait()
q.koniec(wylacz=False)
PY

echo "[k1] test plików ze strefy (0.11.0 krok 2): okienko K1, zapis w Pobranych, pochodzenie, złośliwa strefa"
r=0
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/pobrane.py" "$K1_REPO" "$TESTY" "$CZAS" "$CMDLINE" "$ZNAK" $EMULACJA || r=1
if [ $r -eq 0 ]; then info "pobrane: wszystko zaliczone"; else echo "[k1] pobrane: BŁĄD (log: $TESTY/pobrane.log)"; fi
exit $r
