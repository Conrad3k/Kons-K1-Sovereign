#!/bin/sh
# Test Bluetooth (0.31.5, ADR 0127; powtarzalny): QEMU nie ma karty Bluetooth, więc udaje ją program testowy przez sterownik
# hci_vhci jądra testów (k1.efi go nie ma): testy/system/t_bt_karta.c, a wokół niej klawiatura i słuchawki klasycznego
# Bluetooth, mysz Low Energy i obcy telefon. Wszystko inne jest prawdziwe: stos Bluetooth jądra, nadzorca, usługa bluetooth
# w klatce, usługa dźwięku, pasek i Ustawienia, w które skrypt klika po nazwach (opis ekranu).
#   1. pigułka na górnym pasku (rysuje się tylko, gdy komputer ma kartę), okienko „Bluetooth”, „Ustawienia Bluetooth”
#   2. Ustawienia → Bluetooth: w pobliżu klawiatura, słuchawki i mysz; telefonu, którego K1 nie obsługuje, nie ma
#   3. mysz: parowanie bez pytania, wskaźnik się rusza; klawiatura: numer do wpisania na niej, klawisz Windows otwiera
#      menu Start; słuchawki: porównanie numerów, „Odtwórz próbę” gra w nich (ramki SBC liczy udawane urządzenie)
#   4. okienko rozłącza i łączy słuchawki; przełącznik wyłącza i włącza radio
#   5. ponowny start z tym samym dyskiem danych: klawiatura łączy się sama, mysz i słuchawki łączy K1 — zapamiętanymi
#      kluczami, bez parowania; „Zapomnij”
#   6. nazw urządzeń i numerów parowania nie ma w żadnym logu
# Wygląd okienka i sekcji (jasny i ciemny) pilnują zrzuty wzorcowe testy/wzorce/bluetooth-*.png (D3).
# Dowody: build/testy/bluetooth.log i bluetooth-2.log, zrzuty build/testy/bluetooth-*.png. Wymaga: scripts/zbuduj.sh.
. "$(dirname "$0")/wspolne.sh"
TESTY=$K1_BUDOWA/testy
CZAS=${K1_TEST_CZAS:-1500}
mkdir -p "$TESTY"; rm -f "$TESTY"/bluetooth*
DANE=$TESTY/bluetooth-dane.img
dd if=/dev/zero of="$DANE" bs=1M count=16 status=none
printf 'label: gpt\nstart=2048, size=30000, name="K1-DANE"\n' | sfdisk -q "$DANE" >/dev/null
dd if=/dev/zero of="$TESTY/bluetooth-opis.img" bs=1M count=1 status=none
r=0

cat > "$K1_BUDOWA/bluetooth.py" <<'PY'
import os, re, sys
sys.path.insert(0, os.environ["K1_TESTY_PY"])
from k1qemu import Maszyna
log, mon, out, limit, start = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4]), int(sys.argv[5])
q = Maszyna(log, mon, out, limit, "bluetooth" if start == 1 else "bluetooth-2")
czekaj, sprawdz, ile = q.czekaj, q.sprawdz, q.ile
OK, US = "Okienko paska", "Ustawienia"
PASEK = [(0, 0, 332, 12)]  # the top of a popover's picture: the bar (the clock)
KLAWIATURA, SLUCHAWKI, TELEFON, MYSZ = 0, 1, 2, 3  # testy/system/t_bt.h
MA = r"K1-USTAWIENIA: bluetooth: włączony; urządzeń {} \(sparowane {}, połączone {}\)"
SUMA = r"K1-TEST: bluetooth: słuchawki próbne: \w+: pakietów (\d+), ramek (\d+), głośnych (\d+), zgubionych (\d+), złych (\d+), w (\d+) ms"


def pasek(polaczone, od=0, czas=60):
    """The rune on the bar with this many connected devices."""
    return czekaj(rf"K1-GUI: bluetooth: włączony, połączone {polaczone} ", od=od, czas=czas)


KONIEC_RUCHU = r"K1-TEST: bluetooth: mysz próbna: koniec ruchu"


def przelaczony(okno, tak):
    return q.czekaj_na(lambda: bool((q.element(okno, "Włącz Bluetooth") or {}).get("stan", 0) & 1) == tak, czas=60)


def okienko():
    q.klik_w("Pasek górny", "Bluetooth")
    return q.czekaj_na_element(OK, "Ustawienia Bluetooth", czas=30)


def zamknij_okienko():
    q.klik_w("Pasek górny", "Bluetooth")
    q.czekaj_na(lambda: q.element(OK) is None, czas=30)


def proba(opis):
    """K1's sound to the headphones: the pretend ones count its frames when it falls silent."""
    n, ns = ile(r"K1-GUI: próba: zagrana"), ile(SUMA)
    q.klik_w("Pasek górny", "Dźwięk")
    q.klik_w(OK, "Odtwórz próbę")
    sprawdz(f"„Odtwórz próbę” gra w słuchawkach ({opis})", czekaj(r"K1-GUI: próba: zagrana", od=n, czas=120) and
            czekaj(r"K1-TEST: bluetooth: słuchawki próbne: słychać K1", czas=60))
    s = czekaj(SUMA, od=ns, czas=120)
    v = [int(x) for x in s.groups()] if s else [0] * 6
    # 128 samples a frame at 48 kHz: as much sound as time went by (a slow machine: not less than it took is not asked)
    sprawdz("słuchawki dostały cały dźwięk: nic nie zginęło, ramki SBC całe, nie szybciej niż gra",
            s and v[0] > 20 and v[2] > 100 and v[3] == 0 and v[4] == 0 and v[1] * 128 / 48 < v[5] + 600, str(v))
    q.zrzut_okna("okienko-dzwiek", OK)
    q.klik_w("Pasek górny", "Dźwięk")
    q.czekaj_na(lambda: q.element(OK) is None, czas=30)


def czysto():
    t = q.tekst()
    sprawdz("w logu nie ma nazw urządzeń, ich adresów ani numeru parowania",
            not any(x in t for x in ("Orion", "Zenit Phone", "428317",
                                     "00:22:33", "C4:22:33", "c4:22:33")))
    sprawdz("brak zablokowanych wywołań, odrzuconych komunikatów i restartu usługi",
            not re.search(r"zabronione wywołanie|odrzucono|w złym formacie|bluetooth zakończył|dzwiek zakończył|Kernel panic", t))


if not sprawdz("pulpit gotowy, a na górnym pasku znak Bluetooth (komputer ma kartę)",
               czekaj(r"K1-TEST: bluetooth: udawana karta gotowa", czas=limit * 0.5) and
               czekaj(r"K1-GUI: pulpit gotowy", czas=limit * 0.3) and
               q.czekaj_na_element("Pasek górny", "Bluetooth", czas=120)):
    q.koniec()
sprawdz("usługa znajduje kartę i włącza ją (klasyczny Bluetooth i Low Energy)",
        czekaj(r"K1-BLUETOOTH: karta gotowa \(Bluetooth klasyczny.*LE", czas=60))

if start == 1:
    sprawdz("nikt niepołączony", pasek(0))
    q.zrzut("1-pasek", gdy=lambda w, h, px: True)
    sprawdz("okienko pod znakiem: włączony, bez urządzeń, przycisk do Ustawień", okienko() and przelaczony(OK, True) and
            q.element(OK, "Urządzenie 1") is None)
    q.zrzut_okna("2-okienko-puste", OK)
    q.klik_w(OK, "Ustawienia Bluetooth")
    sprawdz("„Ustawienia Bluetooth” otwiera Ustawienia na tej sekcji", q.czekaj_na_element(US, "Włącz Bluetooth", czas=120))
    sprawdz("w pobliżu: mysz, klawiatura i słuchawki — bez obcego telefonu", czekaj(MA.format(3, 0, 0), czas=120) and
            q.cisza(r"K1-USTAWIENIA: bluetooth: włączony; urządzeń [4-9]", 3))
    q.zrzut_okna("3-w-poblizu", US)

    # Low Energy is looked through first: the mouse is the first on the list; a paired device goes to its front
    q.klik_w(US, "Urządzenie 1")
    sprawdz("mysz: sparowana bez pytania, klucz zapamiętany", czekaj(r"K1-TEST: bluetooth: mysz próbna: sparowana", czas=60) and
            czekaj(r"K1-BLUETOOTH: sparowane \(razem 1\)", czas=60) and czekaj(MA.format(r"\d", 1, 1), czas=60) and pasek(1))
    k0 = q.kursor_teraz()
    n = len(re.findall(r"K1-EKRAN: kursor", q.tekst()))
    sprawdz("ruch myszy Bluetooth przesuwa wskaźnik", czekaj(r"K1-TEST: bluetooth: mysz próbna: ruch", czas=60) and
            q.czekaj_na(lambda: q.kursor_teraz() not in (None, k0), czas=20), f"{k0} → {q.kursor_teraz()}")
    czekaj(KONIEC_RUCHU, czas=60)
    q.czekaj_na(lambda: q.kursor_teraz() == k0, czas=20)
    q.kursor[:] = q.kursor_teraz() or q.kursor
    q.zrzut_okna("4-mysz", US)

    n = ile(r"K1-USTAWIENIA: bluetooth: pytanie parowania: wpisz numer")
    q.klik_w(US, "Urządzenie 2")
    sprawdz("klawiatura: K1 pokazuje numer, który trzeba na niej wpisać",
            czekaj(r"K1-USTAWIENIA: bluetooth: pytanie parowania: wpisz numer", od=n, czas=60) and
            q.czekaj_na_element(US, "Przerwij parowanie", czas=30))
    q.zrzut("5-kod-klawiatury", gdy=lambda w, h, px: True)
    sprawdz("numer wpisany: klawiatura sparowana i połączona", czekaj(r"K1-BLUETOOTH: sparowane \(razem 2\)", czas=90) and
            czekaj(r"K1-TEST: bluetooth: klawiatura próbna gotowa do pisania", czas=60) and czekaj(MA.format(r"\d", 2, 2), czas=60))
    sprawdz("klawisz Windows na klawiaturze Bluetooth otwiera menu Start",
            czekaj(r"K1-TEST: bluetooth: klawiatura próbna: klawisz Windows", czas=60) and
            q.czekaj_na_element("Menu Start", czas=30))
    sprawdz("drugi raz — zamyka", q.czekaj_na(lambda: q.element("Menu Start") is None, czas=60))

    n = ile(r"K1-USTAWIENIA: bluetooth: pytanie parowania: porównaj")
    q.klik_w(US, "Urządzenie 3")
    sprawdz("słuchawki: pytanie, czy numery są te same", czekaj(r"K1-USTAWIENIA: bluetooth: pytanie parowania: porównaj", od=n, czas=60)
            and q.czekaj_na_element(US, "Nie paruj", czas=30))
    q.zrzut_okna("6-porownaj", US)
    q.klik_w(US, "Nie paruj")
    sprawdz("NEGATYWNY: „Nie paruj” — bez klucza i bez połączenia",
            czekaj(r"K1-TEST: bluetooth: parowanie urządzenia próbnego 1: nie", czas=60) and
            czekaj(r"K1-TEST: bluetooth: rozłączone urządzenie próbne 1 ", czas=60) and ile(r"K1-BLUETOOTH: sparowane \(razem 3\)") == 0)
    q.klik_w(US, "Urządzenie 3")
    sprawdz("drugi raz: „Tak, sparuj”", czekaj(r"K1-USTAWIENIA: bluetooth: pytanie parowania: porównaj", od=n + 1, czas=60) and
            q.klik_w(US, "Tak, sparuj"))
    sprawdz("słuchawki sparowane, K1 łączy się z nimi i kieruje do nich dźwięk", czekaj(r"K1-BLUETOOTH: sparowane \(razem 3\)", czas=60) and
            czekaj(r"K1-BLUETOOTH: słuchawki gotowe \(SBC", czas=60) and
            czekaj(r"K1-DZWIEK: wyjście: słuchawki bezprzewodowe", czas=60) and pasek(3))
    q.wzorzec("bluetooth-ustawienia-jasny", US)
    proba("po parowaniu")

    n = ile(r"K1-DZWIEK: wyjście: karta"), ile(r"K1-DZWIEK: wyjście: słuchawki bezprzewodowe"), ile(r"K1-GUI: bluetooth: włączony, połączone 3 ")
    sprawdz("okienko pod znakiem: trzy urządzenia", okienko() and q.czekaj_na_element(OK, "Urządzenie 3", czas=30))
    q.wzorzec("bluetooth-okienko-jasny", OK, pomin=PASEK)
    q.klik_w(OK, "Urządzenie 3")
    sprawdz("kliknięcie rozłącza słuchawki, dźwięk wraca do komputera", czekaj(r"K1-DZWIEK: wyjście: karta", od=n[0], czas=60) and
            czekaj(r"K1-TEST: bluetooth: rozłączone urządzenie próbne 1", czas=60) and pasek(2))
    q.klik_w(OK, "Urządzenie 3")
    sprawdz("kliknięcie łączy je z powrotem — zapamiętanym kluczem, bez pytania",
            czekaj(r"K1-TEST: bluetooth: urządzenie próbne 1: klucz zapamiętany", czas=60) and
            czekaj(r"K1-DZWIEK: wyjście: słuchawki bezprzewodowe", od=n[1], czas=60) and pasek(3, od=n[2]))

    q.klik_w(OK, "Włącz Bluetooth")
    sprawdz("przełącznik w okienku wyłącza radio: wszystko rozłączone, znak przekreślony", przelaczony(OK, False) and
            czekaj(r"K1-GUI: bluetooth: wyłączony, połączone 0 ", czas=60) and czekaj(r"K1-BLUETOOTH: Bluetooth wyłączony", czas=30))
    q.zrzut("9-wylaczony", gdy=lambda w, h, px: True)
    q.klik_w(OK, "Włącz Bluetooth")
    sprawdz("i włącza", przelaczony(OK, True) and czekaj(r"K1-BLUETOOTH: Bluetooth włączony", czas=60))
    czekaj(KONIEC_RUCHU, od=1, czas=60)  # the mouse is back too and moves the pointer: no click before it stops
    zamknij_okienko()
    q.klik_w(US, "Wygląd", "zakladka")
    q.klik_w(US, "Ciemny", "zakladka")
    q.klik_w(US, "Bluetooth", "zakladka")
    q.czekaj_na_element(US, "Urządzenie 3", czas=60)
    q.zrzut_okna("10-ciemny", US)
    okienko()
    q.wzorzec("bluetooth-okienko-ciemny", OK, pomin=PASEK)
    zamknij_okienko()
else:
    sprawdz("zapamiętane urządzenia wczytane ze skarbca", czekaj(r"K1-BLUETOOTH: zapamiętane urządzenia: 3", czas=60))
    sprawdz("klawiatura łączy się sama, z zapamiętanym kluczem, i pisze", czekaj(r"K1-TEST: bluetooth: klawiatura próbna łączy się sama", czas=120)
            and czekaj(r"K1-TEST: bluetooth: urządzenie próbne 0: klucz zapamiętany", czas=60) and
            czekaj(r"K1-TEST: bluetooth: klawiatura próbna: klawisz Windows", czas=60) and q.czekaj_na_element("Menu Start", czas=30))
    sprawdz("mysz: K1 łączy się z nią, gdy się odezwie", czekaj(r"K1-TEST: bluetooth: mysz próbna: klucz zapamiętany", czas=60) and
            czekaj(r"K1-TEST: bluetooth: mysz próbna: ruch", czas=60))
    sprawdz("słuchawki: K1 łączy je sam", czekaj(r"K1-DZWIEK: wyjście: słuchawki bezprzewodowe", czas=90) and pasek(3))
    sprawdz("żadnego parowania od nowa", ile(r"K1-BLUETOOTH: parowanie") == 0 and ile(r"klucz ZŁY") == 0)
    q.czekaj_na(lambda: ile(r"klawiatura próbna: klawisz Windows") >= 2 and q.element("Menu Start") is None, czas=60)
    czekaj(KONIEC_RUCHU, czas=60)
    proba("po ponownym starcie")
    okienko()
    q.klik_w(OK, "Ustawienia Bluetooth")
    q.czekaj_na_element(US, "Zapomnij 1", czas=120)
    n = ile(r"K1-BLUETOOTH: urządzenie zapomniane \(zostało 2\)")
    q.klik_w(US, "Zapomnij 1")
    sprawdz("„Zapomnij”: rozłączone i zapomniane", czekaj(r"K1-BLUETOOTH: urządzenie zapomniane \(zostało 2\)", od=n, czas=60) and
            czekaj(r"K1-TEST: bluetooth: rozłączone urządzenie próbne", czas=30) and czekaj(MA.format(r"\d", 2, 2), czas=60))
czysto()
q.koniec()
PY

SPRZET="-drive if=none,id=dane,file=$DANE,format=raw -device ide-hd,drive=dane,bus=ide.0"
SPRZET="$SPRZET -drive if=none,id=opis,file=$TESTY/bluetooth-opis.img,format=raw,readonly=on -device virtio-blk-pci,drive=opis,serial=k1-test-opis,addr=0x1e"
SPRZET="$SPRZET -audiodev none,id=dz -device ich9-intel-hda,id=hda -device hda-output,audiodev=dz,bus=hda.0"
# One date (as in test-wzorce.sh): the bar's date moves its icons, and the popover with the wallpaper behind it moves along
SPRZET="$SPRZET -rtc base=2026-12-26T10:00:00"
przebieg() { # $1 — the log's name, $2 — the marker disk of the test program, $3 — which start
    cp "$TESTY/bluetooth-opis.img" "$TESTY/$1-znak.img"
    "$K1_REPO/scripts/uruchom-qemu.sh" --log "$TESTY/$1.log" --monitor "$TESTY/$1.sock" --czas "$CZAS" --obraz "$K1_WYNIK/rdzen-test.squashfs" \
        --qemu "$SPRZET -drive if=none,id=bt,file=$TESTY/$1-znak.img,format=raw,readonly=on -device virtio-blk-pci,drive=bt,serial=$2,addr=0x1d" &
    QPID=$!
    K1_TESTY_PY="$K1_REPO/testy/qemu" python3 -I "$K1_BUDOWA/bluetooth.py" "$TESTY/$1.log" "$TESTY/$1.sock" "$TESTY" "$CZAS" "$3" || r=1
    zamknij_qemu "$TESTY/$1.sock" $QPID
}
info "test Bluetooth: pigułka, parowanie myszy, klawiatury i słuchawek, dźwięk"
przebieg bluetooth k1-test-bluetooth 1
info "test Bluetooth: ponowny start z tym samym dyskiem danych"
przebieg bluetooth-2 k1-test-bluetooth-2 2
if [ $r -eq 0 ]; then info "Bluetooth: wszystko zaliczone"; else echo "[k1] Bluetooth: BŁĄD (logi: $TESTY/bluetooth*.log)"; fi
exit $r
