#!/bin/sh
# Test K1 po angielsku (0.28.0, ADR 0100; powtarzalny): obraz testowy z opisem ekranu (dysk „k1-test-opis”) i pustym
# dyskiem danych. K1 startuje po polsku.
#   1. przy otwartych oknach (Zegar, Kalkulator, Podgląd) właściciel wybiera English w Ustawieniach → Wygląd: każde okno
#      i paski od razu po angielsku, nadzorca zapisuje język na partycji startowej (gdy jest);
#   2. przegląd po angielsku: paski, menu Start, menu pulpitu, okienka, każda aplikacja K1 i każda jej zakładka (też
#      zakładki w środku sekcji Ustawień; Bluetooth z udawaną kartą), okno wyboru pliku, menu w Plikach, ekran zabezpieczeń — zrzut każdego widoku
#      (build/testy/jezyk-*.png) do obejrzenia;
#   3. w trybie testowym każdy program zapisuje do logu tekst narysowany po polsku na angielskim ekranie (K1-JEZYK) — nie
#      może być żadnego poza wierszem „Język / Language” (jest w obu językach naraz; że w ogóle się pojawia, dowodzi, że
#      sprawdzanie działa);
#   4. powrót do polskiego: menu Start znowu po polsku.
# Zrzuty nie są porównywane ze wzorcami: angielskie okna mają ten sam układ, a teksty zmieniają się razem z tabelą.
# Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-1500}
mkdir -p "$TESTY"; rm -f "$TESTY"/jezyk-* "$TESTY"/jezyk.*
r=0

cat > "$K1_BUDOWA/jezyk.py" <<'PY'
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
import k1jezyk
from k1qemu import Maszyna
log, mon, out, limit = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
q = Maszyna(log, mon, out, limit, "jezyk")
W_OBU = "Język / Language"  # wyglad.c: the caption of the choice itself


def otworz_z_menu(nazwa):
    q.klik_w("Pasek", "Start", "ikona")
    if not q.czekaj_na_element("Menu Start", "Wyłącz", czas=30):
        return False
    q.klik_w("Menu Start", nazwa, "wiersz")
    jest = q.czekaj_na_element(nazwa, czas=120) is not None
    # its icon is on the bar as open: until then the bar may still centre again under the next click
    q.czekaj_na(lambda: (q.element("Pasek", nazwa) or {"stan": 0})["stan"], czas=30)
    return jest


def zamknij(nazwa):
    q.klik_w(nazwa, "Zamknij", "przycisk")
    q.czekaj_na(lambda: q.element(nazwa) is None, czas=60)


def puste():
    W, H = q.tryb_ekranu()
    return W * 2 // 3, H // 3


def zakladki(okno):
    o = q.element(okno)
    return [e["nazwa"] for e in (o or {"elementy": []})["elementy"] if e["rodzaj"] == "zakladka"]


def widok(nazwa, okno):
    q.zrzut_okna(nazwa, okno)


# The places inside a section (every other "zakladka" there is a choice — the speed of the mouse, the theme — left alone)
W_SRODKU = {"Dźwięk": ("Korektor", "Kons Spatial Audio", "Głośność")}


def przejdz(okno, krotko):
    """Every tab of the window (Ustawienia: the list on the left), and the places inside some of them."""
    glowne = zakladki(okno)
    if okno == "Ustawienia":  # its sections stand at the left edge
        x0 = q.element(okno)["x"]
        glowne = [e["nazwa"] for e in q.element(okno)["elementy"] if e["rodzaj"] == "zakladka" and e["x"] == x0 + 8]
    widok(krotko, okno)
    for nr, z in enumerate(glowne):
        q.klik_w(okno, z, "zakladka")
        q.czekaj_na(lambda: (q.element(okno, z, "zakladka") or {}).get("stan", 0) & 1, czas=20)
        widok(f"{krotko}-{nr}", okno)
        for nr2, w in enumerate(W_SRODKU.get(z, ())):
            q.klik_w(okno, w, "zakladka")
            widok(f"{krotko}-{nr}-{nr2}", okno)


def bluetooth():
    """0.31.5: devices nearby (the pretend adapter), the question of a pairing, the popover under the sign."""
    q.klik_w("Ustawienia", "Bluetooth", "zakladka")
    sprawdz("Bluetooth: urządzenia w pobliżu", q.czekaj_na_element("Ustawienia", "Urządzenie 3", czas=120))
    widok("bluetooth", "Ustawienia")
    q.klik_w("Ustawienia", "Urządzenie 3")
    if sprawdz("Bluetooth: pytanie parowania", q.czekaj_na_element("Ustawienia", "Nie paruj", czas=60)):
        widok("bluetooth-pytanie", "Ustawienia")
        q.klik_w("Ustawienia", "Tak, sparuj")
        sprawdz("Bluetooth: sparowane", czekaj(r"K1-GUI: bluetooth: włączony, połączone 1 ", czas=90))
        widok("bluetooth-sparowane", "Ustawienia")
    q.klik_w("Pasek górny", "Bluetooth")
    if sprawdz("okienko „Bluetooth”", q.czekaj_na_element("Okienko paska", "Ustawienia Bluetooth", czas=30)):
        widok("okienko-bluetooth", "Okienko paska")
    q.klik_w("Pasek górny", "Bluetooth")
    q.czekaj_na(lambda: q.element("Okienko paska") is None, czas=30)


if not q.sprawdz("pulpit gotowy (po polsku)", q.czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.5)
                 and q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
czekaj, sprawdz = q.czekaj, q.sprawdz
sprawdz("okna otwarte przed zmianą języka", otworz_z_menu("Kalkulator") and otworz_z_menu("Podgląd")
        and otworz_z_menu("Ustawienia"))
q.klik_w("Ustawienia", "Wygląd", "zakladka")
q.klik_w("Ustawienia", "English", "zakladka")
q.angielski = k1jezyk.tabela()
sprawdz("„English” w Ustawieniach: język zmieniony od razu", czekaj(r"K1-NADZORCA: język: angielski", czas=30))
sprawdz("okno otwarte wcześniej mówi po angielsku od razu (Podgląd: „Open…”)",
        q.czekaj_na(lambda: any(e["nazwa"] == "Open…" for e in (q.element("Podgląd") or {"elementy": []})["elementy"]), czas=30))
sprawdz("sprawdzanie działa: wiersz „Język / Language” zapisany w logu",
        czekaj(r"K1-JEZYK: polski tekst na ekranie po angielsku: " + re.escape(W_OBU), czas=30))
widok("okno-podglad", "Podgląd")
widok("okno-kalkulator", "Kalkulator")
przejdz("Ustawienia", "ustawienia")
bluetooth()
zamknij("Ustawienia")
zamknij("Kalkulator")

# Podgląd → "Otwórz…": the window that chooses a file
q.klik_w("Podgląd", "Otwórz…", "przycisk")
if sprawdz("okno wyboru pliku", q.czekaj_na_element("Wybór pliku", czas=120)):
    widok("okno-wybor", "Wybór pliku")
    q.klawisze(("esc", 1), ("esc", 0))
    q.czekaj_na(lambda: q.element("Wybór pliku") is None, czas=30)
zamknij("Podgląd")

# the shell: the bars, the desktop's menu, the popover of sound, the sessions, the power menu, the switcher
q.zrzut("pulpit")
q.prawy_klik(*puste())
q.czekaj_na(lambda: any(o["rodzaj"] == "panel" and "enu" in o["nazwa"] and o["nazwa"] != "Menu Start" for o in q.ekran()), czas=20)
q.zrzut("menu-pulpitu")
q.klawisze(("esc", 1), ("esc", 0))
q.klik_w("Pasek górny", "Dźwięk", "przycisk")
if sprawdz("okienko „Dźwięk”", q.czekaj_na_element("Okienko paska", czas=30)):
    widok("okienko-dzwieku", "Okienko paska")
q.klik_w("Pasek górny", "Dźwięk", "przycisk")
q.czekaj_na(lambda: q.element("Okienko paska") is None, czas=30)
q.klik_w("Pasek górny", "Powiadomienia", "przycisk")
if sprawdz("okienko „Powiadomienia”", q.czekaj_na_element("Okienko paska", "Nie przeszkadzać", czas=30)):
    widok("okienko-powiadomien", "Okienko paska")
q.klik_w("Pasek górny", "Powiadomienia", "przycisk")
q.czekaj_na(lambda: q.element("Okienko paska") is None, czas=30)
q.klik_w("Pasek", "Start", "ikona")
if sprawdz("menu Start", q.czekaj_na_element("Menu Start", "Wyłącz", czas=30)):
    widok("menu-start", "Menu Start")
    q.klik_w("Menu Start", "Przeglądarka", "wiersz")
    if sprawdz("okienko „Którą sesję otworzyć?”", q.czekaj_na_element("Okienko", "Anuluj", "przycisk", czas=30)):
        widok("okienko-sesji", "Okienko")
        q.klik_w("Okienko", "Anuluj", "przycisk")
        q.czekaj_na(lambda: q.element("Okienko") is None, czas=30)
q.monitor("sendkey ctrl-alt-delete")
if sprawdz("ekran zabezpieczeń", q.czekaj_na_element("Ekran zabezpieczeń", "Hasło", "przycisk", czas=30)):
    q.zrzut("ekran-zabezpieczen")
    q.klik_w("Ekran zabezpieczeń", "Hasło", "przycisk")
    q.czekaj_na_element("Ekran zabezpieczeń", "Powtórz nowe hasło", "pole", czas=30)
    q.zrzut("ekran-zabezpieczen-haslo")
    for _ in range(2):
        q.klawisze(("esc", 1), ("esc", 0))
    q.czekaj_na(lambda: q.element("Ekran zabezpieczeń") is None, czas=30)
if q.element("Menu Start"):
    q.klik(*puste())

# 0.33.6: the question about a sound card from USB (more than 30 s after the start: a card there from the start is not asked about)
q.monitor("device_add usb-audio,id=sluchawki,bus=xhci.0,audiodev=dz")
if sprawdz("okienko „Podłączono nową kartę dźwiękową”", czekaj(r"K1-GUI: okienko \(nowa karta dźwiękowa\)", czas=60)):
    widok("okienko-karta-dzwiekowa", "Okienko")
    q.klik_w("Okienko", "Nie pozwalaj", "przycisk")
    q.czekaj_na(lambda: q.element("Okienko") is None, czas=30)

# every other application, each tab of it
for apl in ("Zegar", "Notatki", "Zasoby", "Kalkulator", "Pliki", "Muzyka", "Sklep", "Instalator"):
    if not sprawdz(f"{apl}: okno otwarte z menu Start", otworz_z_menu(apl)):
        continue
    if apl == "Pliki":
        n = q.ile(r"K1-PLIKI: zmiana nazwy: pole otwarte")
        q.klik_w("Pliki", "Nowy folder", "przycisk")
        czekaj(r"K1-PLIKI: zmiana nazwy: pole otwarte", od=n, czas=30)
        q.pisz("ret")
        e = q.czekaj_na_element("Pliki", "wiersz 1", "wiersz", czas=30)
        if e:
            q.prawy_klik(*q.srodek(e))
            czekaj(r"menu kontekstowe", czas=20)
            q.zrzut("pliki-menu")
            q.klawisze(("esc", 1), ("esc", 0))
    przejdz(apl, apl.lower())
    zamknij(apl)

t = q.tekst()
# An English text of the table may hold Polish on purpose: the names of the system's parts ("Sieć (router address, Wi-Fi)")
angielskie = {a for w in k1jezyk.tabela().values() for a in w}
zle = sorted({m.group(1).strip() for m in re.finditer(r"K1-JEZYK: polski tekst na ekranie po angielsku: (.*)", t)} - {W_OBU} - angielskie)
sprawdz("NEGATYWNY: żadnego polskiego tekstu na angielskim ekranie", not zle, " | ".join(zle)[:1500])
uciete = sorted({m.group(1).strip() for m in re.finditer(r"K1-JEZYK: angielski tekst się nie mieści: (.*)", t)})
sprawdz("NEGATYWNY: żaden angielski tekst K1 nie jest ucięty („…”)", not uciete, " | ".join(uciete)[:1500])
if otworz_z_menu("Ustawienia"):
    q.klik_w("Ustawienia", "Wygląd", "zakladka")
    q.klik_w("Ustawienia", "Polski", "zakladka")
    czekaj(r"K1-NADZORCA: język: polski", czas=30)
    q.angielski = None
    q.klik_w("Pasek", "Start", "ikona")
    sprawdz("powrót do polskiego: menu Start po polsku", q.czekaj_na_element("Menu Start", "Pliki", czas=30))
q.czysty_log()
q.koniec()
PY

info "test K1 po angielsku: przegląd okien, żadnego polskiego tekstu"
DANE=$TESTY/jezyk-dane.img
dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
ZNAK=$TESTY/jezyk-znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
DYSKI="-drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0"
DYSKI="$DYSKI -drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e"
ZNAK_BT=$TESTY/jezyk-znak-bt.img # the pretend Bluetooth adapter (testy/system/t_bt_karta.c)
cp "$ZNAK" "$ZNAK_BT"
DYSKI="$DYSKI -drive if=none,id=bt,file=$ZNAK_BT,format=raw,readonly=on -device virtio-blk-pci,drive=bt,serial=k1-test-bluetooth,addr=0x1d"
KARTA="-audiodev none,id=dz -device ich9-intel-hda,id=hda -device hda-output,audiodev=dz,bus=hda.0 -device hda-micro,audiodev=dz,bus=hda.0 -device qemu-xhci,id=xhci"
"$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/jezyk.log" --monitor "$TESTY/jezyk.sock" --czas "$CZAS" \
    --obraz "$K1_WYNIK/rdzen-test.squashfs" --qemu "$DYSKI $KARTA" &
QPID=$!
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/jezyk.py" "$TESTY/jezyk.log" "$TESTY/jezyk.sock" "$TESTY" "$CZAS" || r=1
zamknij_qemu "$TESTY/jezyk.sock" $QPID
rm -f "$DANE" "$ZNAK"
if [ $r -eq 0 ]; then info "język: wszystko zaliczone"; else echo "[k1] język: BŁĄD (log i zrzuty: $TESTY/jezyk*)"; fi
exit $r
