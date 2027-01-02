#!/bin/sh
# Test 0.32.3 (ADR 0130; powtarzalny): ZGODNOŚĆ — sprzęt, który da się udać w QEMU. Klikanie po nazwach (dysk „k1-test-opis”).
#   przebieg „usb” (karty sieciowe na USB):
#     1. telefon z Androidem (RNDIS, testy/qemu/k1usb.py; router z k1siec.py): czeka na zgodę, „Pozwól” → adres od routera; w Ustawieniach „Telefon: internet przez USB”
#     2. karta Wi-Fi, która udaje płytę ze sterownikami (0bda:1a2b, testy/qemu/k1usb.py): K1 wysyła dwie komendy „wysuń płytę”
#        (co do bajtu) i nic więcej, karta wraca pod innym numerem
#     3. karta Wi-Fi bez sterownika: na liście kart „Brak sterownika” z identyfikatorem; wyjęta znika
#        (0.33.6, ADR 0138: Ustawienia → Informacje też o niej mówią, „Bez sterownika”)
#     4. NEGATYWNY: urządzenie o innym numerze nie dostaje od K1 żadnej komendy
#   przebieg „sluchawki” (0.33.6, ADR 0138; karta dźwiękowa na USB obok wbudowanej, każda nagrywa do swojego pliku WAV): czeka na
#     zgodę; NEGATYWNY: „Nie pozwalaj” — wyłączona; inne słuchawki, „Pozwól” — próba gra w nich, w karcie komputera cisza; wyjęte —
#     gra znowu karta komputera. Słuchawki bez mikrofonu: K1 słucha dalej mikrofonu komputera (0.33.7)
#     NEGATYWNY (0.33.7): głośnik USB, który gra tylko mono w 44,1 kHz — K1 mówi o tym w okienku i gra dalej kartą komputera
#   przebieg „starszy” (komputer sprzed ok. 2010 r.): dysk za kontrolerem IDE (ata_piix) z danymi K1, mysz i klawiatura na USB 1.1
#     (uhci_hcd), bez PS/2: pulpit, otwarcie okna myszą i pisanie na klawiaturze
# Same wybrane przebiegi: K1_PRZEBIEGI="sluchawki" scripts/test-zgodnosc.sh (CI — zawsze wszystkie).
# Dowody: build/testy/zgodnosc-*.log, zrzuty build/testy/zgodnosc-*.png. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-600}
OBR=$TESTY/zgodnosc-obrazy
mkdir -p "$OBR"
export LC_ALL=C.UTF-8 PATH="$PATH:/usr/sbin"
ZNAK=$OBR/znak.img
dd if=/dev/zero of="$ZNAK" bs=1M count=1 status=none
r=0

chce() { case " ${K1_PRZEBIEGI:-usb sluchawki starszy} " in *" $1 "*) return 0 ;; esac; return 1; }
maszyna() { # NAZWA DODATKI [OPCJE uruchom-qemu.sh] — in the background; QPID, LOG, MON
    LOG=$TESTY/zgodnosc-$1.log MON=$TESTY/zgodnosc-$1.sock
    d=$2; shift 2
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$LOG" --monitor "$MON" --czas "$CZAS" --obraz "$K1_WYNIK/rdzen-test.squashfs" "$@" \
        --qemu "-drive if=none,id=znak,file=$ZNAK,format=raw,readonly=on
                -device virtio-blk-pci,drive=znak,serial=k1-test-opis,addr=0x1e $d" &
    QPID=$!
}

if chce usb; then
echo "[k1] test zgodność (0.32.3): karty sieciowe na USB — telefon, „płyta ze sterownikami”, brak sterownika"
UDAWANE=$TESTY/zgodnosc-u.sock TELEFON=$TESTY/zgodnosc-t.sock
rm -f "$UDAWANE" "$TELEFON"
maszyna usb "-device qemu-xhci,id=xhci
             -chardev socket,id=telefon,path=$TELEFON,server=on,wait=off -device usb-redir,chardev=telefon,bus=xhci.0
             -chardev socket,id=udawane,path=$UDAWANE,server=on,wait=off -device usb-redir,chardev=udawane,bus=xhci.0"
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$LOG" "$MON" "$TESTY" "$CZAS" "$UDAWANE" "$TELEFON" <<'PY' || r=1
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
from k1siec import Router
from k1usb import Telefon, Usb
log, mon, out, limit, udawane, gn_telefon = sys.argv[1:7]
q = Maszyna(log, mon, out, float(limit), "zgodnosc-usb")
czekaj, sprawdz = q.czekaj, q.sprawdz
UDAJE = r"K1-NADZORCA: sieć: karta Wi-Fi USB udaje płytę ze sterownikami — przełączona"

if not sprawdz("pulpit gotowy, opis ekranu", czekaj(r"K1-GUI: pulpit gotowy", czas=300) and
               q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
q.klik_w("Pasek", "Start", czas=30)
q.czekaj_na_element("Menu Start", "Wyłącz", czas=30)
q.przewin_do("Menu Start", "Ustawienia")
q.klik_w("Menu Start", "Ustawienia")
q.klik_w("Ustawienia", "Sieć")
q.klik_w("Ustawienia", "Karty sieciowe")

# 1. a phone
q.cisza(r"K1-NADZORCA: sieć: (nowa karta|karta przewodowa)", 32)  # a card of K1's first 30 s was in the computer: no question
tel = Telefon(gn_telefon)
router = Router(tel, dzierzawa=600)
router.wlaczony = True
o = czekaj(r"K1-GUI: okienko \(nowa karta sieciowa\): Pozwól (\d+),(\d+);", czas=60)
sprawdz("telefon (RNDIS): nowa karta czeka na zgodę", o and "sieć: karta przewodowa" not in q.tekst() and not router.dhcp)
if o:
    q.cisza(r"K1-NADZORCA: sieć: nowe karty USB", 1)
    q.klik(int(o.group(1)), int(o.group(2)))
sprawdz("„Pozwól”: internet z telefonu — sterownik rndis_host, adres od routera",
        czekaj(r"K1-NADZORCA: sieć: karta przewodowa \w+ \(sterownik rndis_host, USB 18d1:4ee3\) włączona", czas=60) and
        czekaj(r"K1-GUI: sieć: połączono", czas=120))
sprawdz("Ustawienia: „Telefon: internet przez USB”, „Połączono”",
        czekaj(r"K1-USTAWIENIA: sieć: Telefon: internet przez USB 18d1:4ee3: Połączono", czas=30))
q.zrzut("telefon", gdy=lambda w, h, px: True)

# 2. the "driver CD": what K1 sends, byte by byte; after the eject the card is another device
WYSUN = [bytes([0x55, 0x53, 0x42, 0x43, nr] + [0] * 9 + [6] + p + [0] * (16 - len(p)))
         for nr, p in ((1, [0x1e]), (2, [0x1b, 0, 0, 0, 2]))]


def plyta(dane):
    """The answer to the first command; None to the eject: the "CD" is gone."""
    return None if dane[15:16] == b"\x1b" else b"USBS" + dane[4:8] + bytes(5)


u = Usb(udawane, 0x0bda, 0x1a2b, "DISK", (8, 6, 0x50), plyta)
sprawdz("karta udająca płytę: przełączona dwiema komendami „wysuń”, co do bajtu", czekaj(UDAJE, czas=60) and u.wypiete.wait(20) and
        u.odebrane == WYSUN, str([d.hex() for d in u.odebrane]))

# 3., 4. … a Wi-Fi card K1 has no driver for; it gets no command
u = Usb(udawane, 0x0bda, 0xffe1, "802.11ax NIC", (0xff, 0xff, 0xff))
sprawdz("karta Wi-Fi bez sterownika na liście: „Brak sterownika” i identyfikator",
        czekaj(r"K1-USTAWIENIA: sieć: .*Karta Wi-Fi USB 0bda:ffe1: Brak sterownika", czas=60))
q.zrzut("bez-sterownika", gdy=lambda w, h, px: True)
sprawdz("(0.33.6) Ustawienia → Informacje: „Bez sterownika” z kartą sieciową", q.czekaj_na(lambda: any(
    int(m) & 8 for m in re.findall(r"K1-USTAWIENIA: informacje: \d+ urządzeń bez sterownika \(rodzaje (\d+)\)", q.tekst())), czas=30))
BEZ_NIEJ = r"K1-USTAWIENIA: sieć: Telefon: internet przez USB 18d1:4ee3: Połączono; szczegóły"
n = q.ile(BEZ_NIEJ)
u.wypnij()
sprawdz("wyjęta: znika z listy", czekaj(BEZ_NIEJ, od=n, czas=60))
sprawdz("NEGATYWNY: urządzenie o innym numerze nie dostało żadnej komendy", u.odebrane == [], str(u.odebrane))
q.czysty_log()
q.koniec()
PY
zamknij_qemu "$MON" $QPID
fi

if chce sluchawki; then
echo "[k1] test zgodność (0.33.6): słuchawki na USB — zgoda, granie przez nie, wyjęcie"
WAV=$TESTY/zgodnosc-sluchawki UDAWANE=$TESTY/zgodnosc-g.sock
rm -f "$UDAWANE"
maszyna sluchawki "-device qemu-xhci,id=xhci -audiodev wav,id=wbud,path=$WAV-wbudowana.wav,out.frequency=48000,out.channels=2,out.format=s16
                   -device ich9-intel-hda,id=hda -device hda-duplex,audiodev=wbud,bus=hda.0
                   -audiodev wav,id=usb,path=$WAV-usb.wav,out.frequency=48000,out.channels=2,out.format=s16
                   -chardev socket,id=udawane,path=$UDAWANE,server=on,wait=off -device usb-redir,chardev=udawane,bus=xhci.0"
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$LOG" "$MON" "$TESTY" "$CZAS" "$WAV" "$UDAWANE" <<'PY' || r=1
import array, os, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
from k1usb import Glosnik
log, mon, out, limit, wav, udawane = sys.argv[1:7]
q = Maszyna(log, mon, out, float(limit), "zgodnosc-sluchawki")
czekaj, sprawdz = q.czekaj, q.sprawdz
OK, DLA_USLUGI = "Okienko paska", r"K1-NADZORCA: dźwięk: karta (\d+), urządzenie \d+ dla usługi dźwięku"


def szczyt(ktora):
    """The loudest sample of a card's file (QEMU writes it as it plays)."""
    with open(f"{wav}-{ktora}.wav", "rb") as f:
        d = f.read()[44:]
    return max(array.array("h", d[:len(d) // 2 * 2]), default=0)


if not sprawdz("pulpit gotowy, opis ekranu", czekaj(r"K1-GUI: pulpit gotowy", czas=300) and
               q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
sprawdz("karta wbudowana w komputer", czekaj(DLA_USLUGI + r"(?! \(USB\))", czas=60))
q.cisza(r"K1-NADZORCA: dźwięk: nowa karta", 32)  # a card of K1's first 30 s was in the computer: no question


def okienko(n):
    o = czekaj(r"K1-GUI: okienko \(nowa karta dźwiękowa\): Pozwól (\d+),(\d+); Nie pozwalaj (\d+),(\d+)", od=n, czas=60)
    q.cisza(r"K1-NADZORCA: dźwięk: nowe karty USB", 1)  # a click in the window's first moments does not count (gui)
    return o


q.monitor("device_add usb-audio,id=obca,bus=xhci.0,audiodev=usb,serial=k1-obca")
o = okienko(0)
sprawdz("słuchawki na USB: nowa karta dźwiękowa czeka na zgodę", o and " (USB)" not in q.tekst())
q.zrzut("zgoda", gdy=lambda w, h, px: True)
if o:
    q.klik(int(o.group(3)), int(o.group(4)))
sprawdz("NEGATYWNY: „Nie pozwalaj” — karta zostaje wyłączona", czekaj(r"K1-NADZORCA: dźwięk: nowe karty USB \(1\): Nie pozwalaj", czas=20) and
        q.cisza(DLA_USLUGI + r" \(USB\)", 5))
q.monitor("device_del obca")
czekaj(r"usb \d-\d: USB disconnect", czas=20)
n = q.ile(r"K1-GUI: okienko \(nowa karta dźwiękowa\): Pozwól \d")
q.monitor("device_add usb-audio,id=moje,bus=xhci.0,audiodev=usb,serial=k1-moje")
o = okienko(n)
sprawdz("inne słuchawki: pytanie jeszcze raz", o)
if o:
    q.klik(int(o.group(1)), int(o.group(2)))
sprawdz("„Pozwól”: K1 gra przez słuchawki", czekaj(DLA_USLUGI + r" \(USB\)", czas=60) and
        czekaj(r"K1-DZWIEK: karta \d+, urządzenie \d+: odtwarzanie „USB Audio", czas=30))
sprawdz("(0.33.7) słuchawki bez mikrofonu: K1 słucha dalej mikrofonu komputera, jego nagrywanie włączone",
        (m := czekaj(r"K1-NADZORCA: dźwięk: karta (\d+), urządzenie \d+ dla usługi dźwięku \(USB\)\n(?:.*\n)*?"
                     r".*K1-NADZORCA: dźwięk: mikrofon — karta (\d+), urządzenie \d+\n", czas=30)) and m.group(1) != m.group(2) and
        czekaj(r"K1-DZWIEK: karta \d+ \(mikrofon\): „", czas=30) and czekaj(r"K1-DZWIEK: kontrolka „Capture Switch”: włączona", czas=10))
q.klik_w("Pasek górny", "Dźwięk")
q.czekaj_na_element(OK, "Odtwórz próbę", czas=30)
q.klik_w(OK, "Odtwórz próbę")
sprawdz("próba zagrana w słuchawkach (plik WAV), w karcie komputera cisza", czekaj(r"K1-GUI: próba: zagrana", czas=60) and
        q.czekaj_na(lambda: szczyt("usb") > 300, czas=30) and szczyt("wbudowana") == 0, f"{szczyt('usb')}, {szczyt('wbudowana')}")
n = q.ile(DLA_USLUGI + r"(?! \(USB\))")
q.monitor("device_del moje")
sprawdz("słuchawki wyjęte: gra znowu karta komputera", czekaj(DLA_USLUGI + r"(?! \(USB\))", od=n, czas=60))
# 0.33.7: a speaker that does not take the sound of K1
n, zgody = q.ile(DLA_USLUGI + r"(?! \(USB\))"), q.ile(r"K1-GUI: okienko \(nowa karta dźwiękowa\): Pozwól \d")
mono = Glosnik(udawane)
o = okienko(zgody)
if o:
    q.klik(int(o.group(1)), int(o.group(2)))
sprawdz("NEGATYWNY: głośnik USB gra tylko mono w 44,1 kHz — usługa dźwięku mówi to nadzorcy, K1 gra dalej kartą komputera",
        czekaj(r"K1-DZWIEK: karta z USB nie gra w 48 kHz, stereo — mówię nadzorcy", czas=60) and
        czekaj(r"K1-NADZORCA: dźwięk: karta \d+ \(USB\) nie gra w 48 kHz, stereo — zostaje ta, co przedtem", czas=30) and
        czekaj(DLA_USLUGI + r"(?! \(USB\))", od=n, czas=60))
o = czekaj(r"K1-GUI: okienko \(nie zagra\): Rozumiem (\d+),(\d+)", czas=30)
q.zrzut("nie-zagra", gdy=lambda w, h, px: True)
q.cisza(DLA_USLUGI + r" \(USB\)", 2)
if o:
    q.klik(int(o.group(1)), int(o.group(2)))
sprawdz("…i mówi to w okienku", o and czekaj(r"K1-GUI: okienko \(nie zagra\): Rozumiem\n", czas=20))
if not q.element(OK, "Odtwórz próbę"):  # still open from the headphones: a click on the bar would close it
    q.klik_w("Pasek górny", "Dźwięk")
q.czekaj_na_element(OK, "Odtwórz próbę", czas=30)
proby = q.ile(r"K1-GUI: próba: zagrana")
q.klik_w(OK, "Odtwórz próbę")
sprawdz("próba słychać z karty komputera", czekaj(r"K1-GUI: próba: zagrana", od=proby, czas=60) and
        q.czekaj_na(lambda: szczyt("wbudowana") > 300, czas=30), str(szczyt("wbudowana")))
mono.wypnij()
q.czysty_log()
q.koniec()
PY
zamknij_qemu "$MON" $QPID
fi

if chce starszy; then
echo "[k1] test zgodność (0.32.3): starszy komputer — dysk IDE, mysz i klawiatura na USB 1.1, bez PS/2"
DANE=$OBR/dane.img
rm -f "$DANE"; truncate -s 2G "$DANE"
printf 'label: gpt\nstart=2048, size=520192, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
maszyna starszy "-device piix3-ide,id=stare -drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=stare.0
                 -device piix3-usb-uhci,id=uhci -device usb-kbd,bus=uhci.0 -device usb-mouse,bus=uhci.0" --maszyna ",i8042=off"
K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I - "$LOG" "$MON" "$TESTY" "$CZAS" <<'PY' || r=1
import os, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit = sys.argv[1:5]
q = Maszyna(log, mon, out, float(limit), "zgodnosc-starszy")
czekaj, sprawdz = q.czekaj, q.sprawdz
if not sprawdz("pulpit gotowy, opis ekranu", czekaj(r"K1-GUI: pulpit gotowy", czas=300) and
               q.czekaj_na_element("Pasek", "Start", czas=120)):
    q.koniec()
sprawdz("dysk za kontrolerem IDE (ata_piix): skarbiec na nim", czekaj(r"scsi host\d+: ata_piix", czas=10) and
        czekaj(r"K1-NADZORCA: partycja danych K1-DANE otwarta dla skarbca", czas=30) and czekaj(r"K1-SKARBIEC: gotowy \(", czas=60))
sprawdz("mysz i klawiatura na USB 1.1 (uhci_hcd)", czekaj(r"usb \d-\d: new (?:full|low)-speed USB device number \d+ using uhci_hcd", czas=10))
q.klik_w("Pasek", "Start", czas=30)
q.czekaj_na_element("Menu Start", "Wyłącz", czas=30)
q.przewin_do("Menu Start", "Kalkulator")
q.klik_w("Menu Start", "Kalkulator")
sprawdz("mysz: okno otwarte z menu Start", q.czekaj_na_element("Kalkulator", "7", czas=60))
q.pisz("7", "kp_multiply", "6", "ret")
sprawdz("klawiatura: 7 × 6 = 42", czekaj(r"K1-KALKULATOR: klawisz = → 42\n", czas=30))
q.zrzut("pulpit", gdy=lambda w, h, px: True)
q.czysty_log()
q.koniec()
PY
zamknij_qemu "$MON" $QPID
fi
if [ $r -eq 0 ]; then info "zgodność: OK"; else echo "[k1] zgodność: BŁĄD (logi: $TESTY/zgodnosc-*.log)"; fi
exit $r
