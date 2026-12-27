# Komponent: wejscie (`/rdzen/system/wejscie`)

| | |
|---|---|
| **Status** | PRZETESTOWANE (0.2, 0.3) — `scripts/test-m4.sh` (mysz i klawiatura przez monitor QEMU), `scripts/test-m5.sh` (USB), klatka: testy w systemie. Kółko (0.10.0 krok 4): PRZETESTOWANE w QEMU (`test-pendrive.sh`, `test-strefa.sh`); touchpad: ZAIMPLEMENTOWANE, test na hoście (`test_touchpad`) — QEMU nie udaje touchpada, sprawdza właściciel na X230 i IdeaPadzie; gładziki I2C i dłoń (0.14.8 krok 4): ZAIMPLEMENTOWANE, `test_touchpad` z zapisem zdarzeń jak z hid-multitouch — sprawdza właściciel na Zephyrusie |
| **Kod** | `src/wejscie/main.c` (urządzenia, klawiatura, mysz, kółko), `src/wejscie/touchpad.c` i `gesty.c` (touchpad: palce; dwa i trzy palce naraz — czyste, bez wywołań systemu), protokół `src/wspolne/k1_zdarzenie.h` |
| **Decyzje** | ADR 0006, ADR 0007 (klatka, kanał), ADR 0115 (szczypanie, rozpęd, trzy palce) |

## Cel
Czyta klawiatury, myszy i touchpady (evdev) i przekazuje zdarzenia do `ekran`. Nie wie nic o obrazie.

## Przewijanie (0.10.0 krok 4)
- **Kółko myszy:** `REL_WHEEL` / `REL_HWHEEL`, a gdy urządzenie je ma — dokładniejsze `REL_WHEEL_HI_RES` /
  `REL_HWHEEL_HI_RES` (wtedy zwykłe się pomija). Jednostka K1: 1/120 ząbka (`K1_ZD_ZABEK`), jak w jądrze. Kierunek K1:
  `dy` > 0 = dalej w dół (kółko do siebie), `dx` > 0 = w prawo. Zdarzenie `K1_ZD_PRZEWIJANIE`, źródło `K1_ZD_KOLKO`.
- **Touchpad** (jądro z protokołami Synaptics, Elantech, ALPS; od 0.13.5 gładzik wbudowany starszych MacBooków —
  `bcm5974` — i Magic Trackpad na kablu — `hid-magicmouse`; `docs/komponenty/jadro.md`): urządzenie z `ABS_X`,
  `ABS_Y`, `BTN_TOUCH` i `BTN_TOOL_FINGER`, nie ekran dotykowy (`INPUT_PROP_DIRECT`). `touchpad.c` zamienia palce na
  zdarzenia K1, tak jak robią to inne systemy:
  - **jeden palec** — ruch kursora (wolny palec: 4 px/mm — dokładnie, szybki: do 16 px/mm; dalej działa szybkość z
    Ustawienia → Mysz → Gładzik);
  - **dwa palce** — przewijanie, po 1,5 mm ruchu (żeby stuknięcie dwoma palcami nie przewijało); kierunek
    **naturalny** (decyzja właściciela D8, 2026-11-16): treść jedzie za palcami, jak w telefonie; 8 mm = jeden ząbek;
    ruch głównie w pionie nie przewija w bok (i odwrotnie); źródło `K1_ZD_TOUCHPAD`;
  - **stuknięcie** (palce w dół i w górę w 180 ms, ruch ≤ 2 mm) — kliknięcie: jeden palec lewy, dwa prawy, trzy
    środkowy; nie przez 400 ms po klawiszu (dłoń na touchpadzie przy pisaniu);
  - **przycisk touchpada** — touchpad, który cały jest przyciskiem (`INPUT_PROP_BUTTONPAD`, np. X230): wciśnięcie
    w prawym dolnym rogu (dolne 20 %, prawa połowa) albo dwoma palcami = prawy przycisk, gdzie indziej lewy; puszczenie
    puszcza ten sam. Touchpad z osobnymi przyciskami — przyciski jak są. Z wciśniętym przyciskiem palec przesuwa kursor
    (przeciąganie).
  - **puszczenie w trakcie przewijania** — `K1_ZD_PALCE` z wartością 0 i prędkością z ostatnich 100 ms (1/120 ząbka na sekundę); każdy
    palec, który dotknie płyty, to `K1_ZD_PALCE` z liczbą palców. Rozpęd liczy z tego ekran (ADR 0115);
  - **szczypanie** i **trzy palce** — tylko gładzik, który rozróżnia palce (sloty `ABS_MT_*`; log „rozróżnia palce”). Dwa palce, które
    zmieniają odległość bardziej niż jadą razem, to `K1_ZD_SZCZYPANIE` (początek, skala od początku × 1000, koniec) i już nie
    przewijanie — do ich podniesienia. Trzy palce przesunięte razem o ok. 12 mm to jeden `K1_ZD_GEST` (góra, dół, lewo, prawo).
  Rozpoznanie po cechach, nie po modelu (0.13.5, T7): gładzik MacBooka (bcm5974) ma te same cechy, cały jest
  przyciskiem i nie podaje rozdzielczości — wtedy K1 bierze płytę za 100 mm szeroką, z tą samą skalą w pionie (gładziki
  MacBooków mają ok. 100–130 mm; test na hoście z zakresami „Wellspring 8” z `bcm5974.c`). Jest na USB, ale w środku:
  przy starcie jest przed pulpitem, więc nie pyta o zgodę (ADR 0060); po ponownym wykryciu przez jądro pyta jak każde
  urządzenie USB, chyba że nie ma innej klawiatury ani myszy (wtedy wchodzi od razu — ADR 0060 bez zmian).
  **Gładziki na I2C** (0.14.8 krok 4, ADR 0078: i2c-hid + hid-multitouch — prawie każdy laptop od ok. 2016 r., Intel
  i AMD) mają te same cechy i idą tą samą drogą; nie są na USB, więc nie pytają o zgodę. Gładzik „precision” oznacza
  **dłoń** leżącą na płycie jako osobny kontakt (`ABS_MT_TOOL_TYPE` = `MT_TOOL_PALM`), a jądro liczy ją w `BTN_TOOL_*`
  i podaje `ABS_X/ABS_Y` najstarszego kontaktu. Dla takiego gładzika (sloty `ABS_MT_*` w zakresach `ABS_X/Y`, typ
  narzędzia do `MT_TOOL_PALM`, nie „semi-MT”) `touchpad.c` czyta kontakty slot po slocie (`tp_sloty`, do 10): palce =
  kontakty bez dłoni, położenie = jednego palca (tego samego, póki leży; inny palec = nowy początek ruchu, bez skoku).
  Dłoń nie rusza wskaźnikiem, nie przewija, nie stuka i nie robi prawego przycisku w rogu płyty. Log: „touchpad (cały
  jest przyciskiem, rozpoznaje dłoń)”.
- Log: każde urządzenie z rodzajem, nazwą i identyfikatorami (`urządzenie 2: touchpad (cały jest przyciskiem)
  „SynPS/2 Synaptics TouchPad” (0011:0002:0007)`) — po nim widać, jaki touchpad ma laptop (S29); nazwa tylko z
  drukowalnych znaków ASCII (urządzenie USB nazywa się samo).

## Klawisze zasilania i uśpienia
Klawisz uśpienia (`KEY_SLEEP`, `KEY_SUSPEND`) i zasilania na klawiaturze idzie zwykłą drogą do ekranu, a ten oddaje go nadzorcy
(`SEN_EKRAN`) — nigdy oknu. Przycisk zasilania i pokrywę laptopa (urządzenia ACPI, które mają tylko te klawisze i przełączniki) czyta
nadzorca, nie `wejscie` (`przyciski.c`, ADR 0109); nie ma w nich żadnej litery.

## Granica zaufania
Dane z urządzeń (jądro) są tłumaczone na komunikaty K1 z ograniczonymi zakresami (ruch dzielony na
porcje ≤ 1024 px, akumulator ograniczony do ±100 000). Odbiorca i tak sprawdza każdy komunikat.

## Uprawnienia
**0.3 (ADR 0007):** UID/GID 100, bez capabilities, `NO_NEW_PRIVS`, seccomp (baza + `ioctl` tylko typu
`'E'`), Landlock bez żadnej ścieżki, cgroup `wejscie` (8 MiB, 1 proces). Urządzenia `event*` otwiera
nadzorca i przekazuje jako fd 4, 5, … — wejscie samo niczego nie otwiera.

## Wejścia i wyjścia
- Wejście: deskryptory 4… od nadzorcy (`event0..31`) — zostają urządzenia z klawiszami liter
  (klawiatura), osiami REL_X/REL_Y (mysz), touchpady albo tablety maszyn wirtualnych, przejmowane na wyłączność (`EVIOCGRAB`); inne są zamykane.
  Od 0.12.0 krok 2 zostaje też urządzenie z samymi **klawiszami głośności** (`KEY_VOLUMEUP` i `KEY_VOLUMEDOWN`, np.
  „extra buttons” laptopa albo „Consumer Control” klawiatury USB) — z niego idą dalej tylko klawisze głośności i wyciszenia.
  Log mówi, które urządzenie je ma („klawiatura (z klawiszami głośności)”, „klawisze głośności”) — nigdy wciśnięcia.
  Ekran daje te klawisze tylko powłoce (`ekran.md`, „Pigułka głośności”). Od 0.14.8 krok 4 także **wyciszenie
  mikrofonu** (`KEY_MICMUTE`): przechodzi z takiego urządzenia, a urządzenie z samym tym klawiszem też zostaje (hid-asus
  podaje klawisze producenta klawiatury ASUS jako osobne urządzenie). X230 i IdeaPad: klawisze głośności idą
  przez klawiaturę (atkbd).
  Od 0.23.0 (ADR 0092) tak samo **klawisze jasności** (`KEY_BRIGHTNESSUP` i `KEY_BRIGHTNESSDOWN` — np. „Video Bus”
  sterownika ACPI video): urządzenie z samymi klawiszami głośności i jasności zostaje, przechodzą z niego tylko te klawisze
  (log: „klawisze jasności”, „klawisze głośności i jasności”); ekran daje je tylko sobie (`ekran.md`, „Jasność ekranu”).
  I tak samo **klawisze uśpienia i zasilania** (`KEY_SLEEP`, `KEY_SUSPEND`, `KEY_POWER`; ADR 0129) ze sterownika laptopa — Fn+F4 ThinkPada przychodzi
  z „ThinkPad Extra Buttons”, w innych laptopach z „Intel HID events” albo „Dell WMI hotkeys” (log: „klawisze głośności i uśpienia”). Ekran zamienia je na
  prośbę o sen. Przycisk zasilania z ACPI czyta tylko nadzorca (ADR 0109).
- Wyjście: fd 3 — kanał `SOCK_SEQPACKET` do ekranu (ekran sprawdza, że nadawca ma UID 100):
  `K1_ZD_KLAWISZ`, `K1_ZD_RUCH`, `K1_ZD_PRZYCISK`, `K1_ZD_PRZEWIJANIE` (0.10.0: `kod` = źródło, `dx`, `dy` w 1/120
  ząbka, |d| ≤ `K1_ZD_PRZEWIN_MAX`, nie oba 0), `K1_ZD_PALCE`, `K1_ZD_SZCZYPANIE`, `K1_ZD_GEST` (ADR 0115). Ruch z gładzika ma
  `kod` = `K1_ZD_TOUCHPAD` i jednostkę 1/`K1_ZD_CZESC` piksela, a stuknięcie jest zaznaczone (`K1_ZD_STUKNIECIE`): szybkość i to, czy
  stuknięcie klika, wybiera ekran. Gdy ekran nie nadąża — zdarzenia są pomijane
  i liczone (nie blokuje się). Zamknięcie kanału przez ekran → koniec (nadzorca uruchomi ponownie).
  **Tablet maszyny wirtualnej** (0.30.2; „USB tablet” w QEMU, virt-manager i VirtualBoxie) zamiast ruchu podaje miejsce na ekranie:
  osie ABS_X/ABS_Y i przycisk myszy, bez palca, pióra i ekranu dotykowego. `K1_ZD_POLOZENIE` niesie je jako część szerokości i wysokości
  ekranu (0..`K1_ZD_POLOZENIE_MAX`), więc kursor K1 stoi pod kursorem komputera, na którym działa maszyna, niezależnie od szybkości myszy.
  Nadzorca rozpoznaje tablet tak samo (`k1_urz_wejscia.c`): podłączony po pulpicie czeka na zgodę jak mysz.
- Log: wykryte urządzenia, liczba pominiętych zdarzeń. **Nigdy kody klawiszy.**

## Zależności
musl (statycznie); jądro: evdev, i8042, atkbd, psmouse (od 0.10.0 z protokołami Synaptics, Elantech, ALPS).

## Wywołania systemowe
`ioctl` (EVIOCGBIT, EVIOCGRAB; od 0.10.0 też EVIOCGPROP, EVIOCGABS, EVIOCGNAME, EVIOCGID — wszystkie typu `'E'`), `poll`, `read`, `sendmsg`, `write` (log), `fcntl`, `close` — w ramach
filtra seccomp (ADR 0007).

## Obsługa błędów
Brak urządzeń → komunikat, działa dalej (bez zdarzeń). Odłączone urządzenie → pomijane. Błąd zapisu
do ekranu inny niż „pełny kanał” → `k1_koniec()`.

## Powierzchnia ataku
Struktury `input_event` od jądra (stały rozmiar), ioctl evdev. Brak parsowania danych użytkownika. Położenia palców
spoza zakresu urządzenia są przycinane, akumulatory ruchu i kółka ograniczone; każde wysłane zdarzenie mieści się
w granicach protokołu (`test_touchpad`: także wartości wrogie).

## Ograniczenia
Hotplug przez nadzorcę: nowe urządzenie = ponowne uruchomienie `wejscie` z pełnym zestawem (od 0.6.0 od razu po
zdarzeniu jądra); od 0.13.0 krok 5 (ADR 0060) urządzenie z USB podłączone po pierwszym pulpicie dostaje dopiero po
„Pozwól” w okienku pulpitu — do tego czasu nadzorca go nie otwiera, więc `wejscie` nic od niego nie czyta (zgoda:
`docs/komponenty/nadzorca.md`);
odłączone urządzenie `wejscie` przestaje czytać (log „urządzenie odłączone”). Od 0.5.2 klawiatury
i myszy USB (HID generic) — te same zdarzenia evdev co PS/2. Brak: tabletów graficznych z piórem i ekranów dotykowych, gładzików SPI (nowsze MacBooki) i na I2C starszych Inteli (Haswell,
Broadwell, Atom — ADR 0078), przewijania trackpointem (środkowy przycisk + ruch);
układ klawiatury liczy przybornik (0.4).
