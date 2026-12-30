#!/bin/sh
# Test 0.33.3 (ADR 0134): ładowanie podpisanych modułów jądra przez ladowacz (UID 116) przy gorącym podłączeniu
# i wstrzymywanie ładowania na ekranie hasła oraz przy zablokowanej sesji (odblokowanie doskanowuje urządzenia):
#   1. „pulpit” (obraz testowy): gorące podłączenie karty sieciowej USB (usb-net → usbnet + cdc_ether) na odblokowanym
#      pulpicie ładuje moduły od razu i oddaje kartę nadzorcy; ustawienie hasła w magazynie na kolejne scenariusze
#   2. „haslo” (obraz wydania): na ekranie hasła po starcie (etap != E_PULPIT) gorące podłączenie usb-net NIE ładuje
#      modułów; dopiero wpisanie hasła doskanowuje urządzenia i ładuje usbnet + cdc_ether
#   3. „blokada” (obraz testowy): po zablokowaniu sesji (Start → Zablokuj) gorące podłączenie usb-net NIE ładuje
#      modułów; dopiero odblokowanie sesji doskanowuje urządzenia i ładuje usbnet + cdc_ether
# scripts/test-moduly.sh [scenariusz…] — tylko wybrane.
# Dowody: build/testy/moduly-*.log. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-240}
mkdir -p "$TESTY"; rm -f "$TESTY"/moduly-*
r=0
DANE=$TESTY/moduly-dane.img ZNAK=$TESTY/moduly-znak.img
dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
DYSK_DANYCH="-drive if=none,id=dane,file=$DANE,format=raw -device virtio-blk-pci,drive=dane,addr=0x1a"
ZNAK_OPISU="-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e"
XHCI="-device qemu-xhci,id=xhci"

WYBRANE=$*
scenariusz() { # $1 = its name, the rest: options of uruchom-qemu.sh
    n=$1; shift
    case " ${WYBRANE:-$n} " in *" $n "*) ;; *) return 0 ;; esac
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/moduly-$n.log" --monitor "$TESTY/moduly-$n.sock" --czas "$CZAS" "$@" &
    QPID=$!
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/moduly.py" "$TESTY/moduly-$n.log" "$TESTY/moduly-$n.sock" \
        "$TESTY" "$CZAS" "$n" || r=1
    zamknij_qemu "$TESTY/moduly-$n.sock" $QPID
}

cat > "$K1_BUDOWA/moduly.py" <<'PY'
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, tryb = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), sys.argv[5]
q = Maszyna(log, mon, out, limit, "moduly")
czekaj, sprawdz, tekst = q.czekaj, q.sprawdz, q.tekst
N = r"K1-NADZORCA: "
USB_NOWE = re.compile(rb"usb \d+-\d+: new .*USB device number \d+ using xhci_hcd")
KARTA_USB = N + r"sieć: (?:nowa karta sieciowa USB|karta przewodowa \w+ \(sterownik cdc_ether,)"


def ile_usb():
    try:
        return len(USB_NOWE.findall(open(log, "rb").read()))
    except OSError:
        return 0


def podlacz_usb_net(ident, mac):
    przed = ile_usb()
    q.monitor(f"device_add usb-net,id={ident},bus=xhci.0,mac={mac}")
    return q.czekaj_na(lambda: ile_usb() > przed, czas=20)


if tryb == "pulpit":
    m = czekaj(N + r"sterowniki: załadowano (\d+) modułów", czas=limit * 0.5)
    sprawdz("start z sterowniki-test.img: moduły załadowane", m and int(m.group(1)) > 0, m.group(0) if m else "brak")
    sprawdz("pulpit gotowy", czekaj(r"K1-GUI: pulpit gotowy: Start", czas=limit * 0.5))
    q.czekaj_na_element("Pasek", "Start", czas=60)
    # Set password for the subsequent password-screen and lock-screen scenarios
    q.monitor("sendkey ctrl-alt-delete")
    q.klik_w("Ekran zabezpieczeń", "Hasło", "przycisk")
    q.czekaj_na_element("Ekran zabezpieczeń", "Zapisz", czas=30)
    q.pisz("t", "a", "j", "n", "e", "1", "tab", "t", "a", "j", "n", "e", "1", "ret")
    sprawdz("hasło ustawione w magazynie", czekaj(r"K1-SKARBIEC: hasło ustawione", czas=120))
    q.pisz("esc")
    q.pisz("esc")
    q.czekaj_na(lambda: q.element("Ekran zabezpieczeń") is None, czas=10)
    # Hotplug usb-net on unlocked desktop: usbnet + cdc_ether load immediately
    sprawdz("gorące podłączenie usb-net wykryte przez jądro", podlacz_usb_net("siec1", "52:54:00:33:00:01"))
    m = czekaj(N + r"sterowniki: gorące podłączenie — załadowano (\d+) modułów \(razem (\d+)\)", czas=40)
    sprawdz("odblokowany pulpit: gorące podłączenie ładuje moduły (usbnet + cdc_ether)",
            m and int(m.group(1)) >= 2, m.group(0) if m else "brak")
    sprawdz("karta sieciowa USB pojawiła się po załadowaniu sterownika", czekaj(KARTA_USB, czas=30))
elif tryb == "haslo":
    m = czekaj(N + r"sterowniki: załadowano (\d+) modułów", czas=limit * 0.5)
    sprawdz("start z sterowniki.img: moduły załadowane", m and int(m.group(1)) > 0, m.group(0) if m else "brak")
    sprawdz("ekran hasła przy starcie (pulpit jeszcze nie działa)",
            czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", czas=90) and "K1-GUI: pulpit gotowy" not in tekst())
    sprawdz("gorące podłączenie usb-net wykryte przez jądro na ekranie hasła",
            podlacz_usb_net("siec2", "52:54:00:33:00:02"))
    sprawdz("NEGATYWNE: na ekranie hasła gorące podłączenie nie ładuje modułów",
            q.cisza(N + r"sterowniki: (?:gorące podłączenie|po odblokowaniu)|" + KARTA_USB, 6))
    q.pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("po haśle magazyn odblokowany", czekaj(r"K1-SKARBIEC: magazyn odblokowany", czas=120))
    m = czekaj(N + r"sterowniki: po odblokowaniu — załadowano (\d+) modułów \(razem (\d+)\)", czas=40)
    sprawdz("po haśle doskanowanie ładuje zaległe moduły (usbnet + cdc_ether)",
            m and int(m.group(1)) >= 2, m.group(0) if m else "brak")
    sprawdz("pulpit gotowy i karta USB widoczna po odblokowaniu",
            czekaj(r"K1-GUI: pulpit gotowy", czas=60) and czekaj(KARTA_USB, czas=30))
elif tryb == "blokada":
    m = czekaj(N + r"sterowniki: załadowano (\d+) modułów", czas=limit * 0.5)
    sprawdz("start z sterowniki-test.img: moduły załadowane", m and int(m.group(1)) > 0, m.group(0) if m else "brak")
    sprawdz("ekran hasła gotowy", czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", czas=90))
    q.pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("pulpit gotowy po haśle", czekaj(r"K1-GUI: pulpit gotowy: Start", czas=120) and
            czekaj(r"K1-GUI: hasło ustawione: Zablokuj dostępne", czas=30))
    q.czekaj_na_element("Pasek", "Start", czas=60)
    q.klik_w("Pasek", "Start", "ikona")
    q.klik_w("Menu Start", "Zablokuj", "przycisk")
    sprawdz("sesja zablokowana (ekran hasła nad pulpitem)",
            czekaj(N + r"zablokowanie na prośbę", czas=30) and czekaj(r"K1-EKRAN: sesja zablokowana", czas=30) and
            czekaj(r"K1-LOGOWANIE: ekran hasła gotowy", od=1, czas=90))
    sprawdz("gorące podłączenie usb-net wykryte przez jądro przy zablokowanej sesji",
            podlacz_usb_net("siec3", "52:54:00:33:00:03"))
    sprawdz("NEGATYWNE: przy zablokowanej sesji gorące podłączenie nie ładuje modułów",
            q.cisza(N + r"sterowniki: (?:gorące podłączenie|po odblokowaniu)|" + KARTA_USB, 6))
    q.pisz("t", "a", "j", "n", "e", "1", "ret")
    sprawdz("blokada zdjęta po haśle", czekaj(N + r"blokada zdjęta", czas=120))
    m = czekaj(N + r"sterowniki: po odblokowaniu — załadowano (\d+) modułów \(razem (\d+)\)", czas=40)
    sprawdz("po odblokowaniu sesji doskanowanie ładuje zaległe moduły (usbnet + cdc_ether)",
            m and int(m.group(1)) >= 2, m.group(0) if m else "brak")
    sprawdz("karta sieciowa USB pojawiła się po odblokowaniu sesji", czekaj(KARTA_USB, czas=30))

t_ = tekst()
sprawdz("hasło nie trafia do logu", "tajne1" not in t_)
sprawdz("bez błędów", "Kernel panic" not in t_ and "BŁĄD" not in t_ and "zabronione wywołanie" not in t_ and
        "odrzucono" not in t_, "; ".join(re.findall(r".*(?:BŁĄD|zabronione wywołanie|odrzucono).*", t_)[:3]))
q.koniec()
PY

echo "[k1] test 0.33.3: moduły jądra (gorące podłączenie i wstrzymywanie przy blokadzie)"
scenariusz pulpit --obraz "$K1_WYNIK/rdzen-test.squashfs" --obraz-strefy - --qemu "$DYSK_DANYCH $ZNAK_OPISU $XHCI"
scenariusz haslo --obraz-strefy - --qemu "$DYSK_DANYCH $XHCI"
scenariusz blokada --obraz "$K1_WYNIK/rdzen-test.squashfs" --obraz-strefy - --qemu "$DYSK_DANYCH $ZNAK_OPISU $XHCI"
if [ "$r" -ne 0 ]; then blad "test modułów"; fi
echo "[k1] test modułów: OK"
