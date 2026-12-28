# Komponent: ekran — obraz i okna (`/rdzen/system/ekran`)

| | |
|---|---|
| **Status** | PRZETESTOWANE (0.2–0.4) — `scripts/test-m4.sh` (zrzuty), testy w systemie (klatka, złośliwe IPC, restart) |
| **Kod** | `src/ekran/main.c` (start, kanał sterujący, pętla, zmiana trybu), `scena.c` (składanie — od najwyższego nieprzezroczystego okna, które zakrywa rysowany prostokąt, bez tapety i okien pod nim; wyjście), `kurtyna.c` (tapeta nad pulpitem, póki nie ma hasła, i jej ruch), `sen_ekran.c` (obraz przed snem i po nim), `klatki_stref.c` (klatki, których strefy nie muszą rysować: okno zasłonięte i limit z planu zasilania, ADR 0096), `okna.c` (klienci, okna, fokus, komunikaty), `pelny.c` (pełny ekran okna strefy, 0.11.0), `powierzchnie.c` (pamięć, nowa powierzchnia, zatwierdzanie; 0.9.0; od 0.10.5 krok 4 zamiana powierzchni okna strefy w nowym rozmiarze), `rozmiar.c` (0.10.5 krok 4: zmiana rozmiaru i maksymalizacja okna strefy, obszar roboczy, zapamiętany rozmiar sesji), `wskaznik.c` (mysz, klawiatura), `jasnosc.c` (jasność ekranu, 0.23.0), `zabezpieczenia.c` (Ctrl+Alt+Del i ekran zabezpieczeń, 0.13.0 krok 6), `drm.c` (KMS, lista trybów), `tryby.c` (czysty wybór trybu: odświeżania rozmiaru, największe albo wybrane), renderer `src/grafika/k1_grafika.c`, protokoły `src/wspolne/k1_zdarzenie.c`, `k1_komunikat.c` |
| **Decyzje** | ADR 0006, ADR 0007 (klatka, kanały), ADR 0008 (okna), ADR 0010 (simpledrm), ADR 0012 (przegląd, tryby); wygląd: `docs/WYGLAD.md` |

## Cel
Jedyny proces z dostępem do karty graficznej (DRM/KMS) i kompozytor okien: ustawia tryb, rysuje
tapetę (jeden z 5 wariantów), składa okna aplikacji i panele powłoki z ich pamięci współdzielonej,
dodaje cienie okien i kursor, robi page flip. Kieruje wejście (mysz do powierzchni pod kursorem,
klawiatura do okna z fokusem, Super i Alt+Tab do powłoki), zarządza fokusem, kolejnością, przeciąganiem
i minimalizacją okien, przechowuje ustawienia i rozsyła je klientom.

## Granica zaufania
Ufa jądru (DRM) i nadzorcy (kanał sterujący, UID 0 sprawdzany). **Nie ufa** klientom: każdy
komunikat sprawdzany pole po polu, UID nadawcy każdego pakietu porównywany z tożsamością od
nadzorcy, role egzekwowane (panele i cudze okna — tylko powłoka; ustawienia — tylko Ustawienia, a program dla typu pliku także Sklep),
powierzchnia przyjmowana tylko jako memfd z pieczęciami SHRINK/GROW/SEAL i dokładnym rozmiarem,
mapowana tylko do odczytu, łącznie najwyżej 2 pełne ekrany na klienta (aplikacja i powłoka — od 0.7.5 z warstwą pulpitu; ekran hasła: 1); obszar
zatwierdzenia przycinany do własnej powierzchni; po 50 błędach klient jest rozłączany. Treść pikseli klientów jest
tylko kopiowana i mieszana (bez interpretacji).

## Uprawnienia
UID/GID 101, bez capabilities, `NO_NEW_PRIVS`, seccomp (baza + 23 numery `ioctl` karty z `src/nadzorca/ioctle_karty.h` + `memfd_create` —
ustawienia i zdjęcie tapety dla skarbca),
Landlock bez żadnej ścieżki, cgroup `ekran` (256 MiB — z miejscem na zdjęcie na tapetę, obraz kurtyny i ślad okna; 1 proces). Kartę otwiera nadzorca (to
otwarcie jest DRM masterem) i przekazuje jako fd 4. Od 0.14.8 krok 3 (ADR 0077) to **karta ekranu** — przy dwóch kartach
(zintegrowana i Radeon) ta, do której podłączony jest ekran laptopa (złącze eDP / LVDS / DSI „connected”), nie pierwsza
z brzegu (`k1_karta_ekranu`, `src/wspolne/k1_karty.c`).

## Wejścia i wyjścia
- fd 3: kanał sterujący od nadzorcy — `KLIENT(rola, aplikacja, uid)` + koniec kanału klienta. Od 0.21.5 (#21) także
  `SKARB_STAN` (a ≠ „zablokowany”): magazyn otwarty po haśle — ekran prosi skarbiec o zapisane ustawienia jeszcze raz
  i stosuje je jak spóźnione (tapeta, motyw, skala, rozdzielczość), bez nowego startu. Dopóki magazyn jest zablokowany
  (odpowiedź skarbca „zablokowany”), nad wszystkim wisi kurtyna (niżej).
- **Powitanie** (`powitaj_nowych`, ADR 0098): nowy klient dostaje `WITAJ`, ustawienia i (powłoka) spis otwartych okien dopiero,
  gdy ekran zna rozmiar obrazu — zapisane ustawienia przyszły, a ich rozdzielczość jest ustawiona; najdalej po 2 s. Do tego
  czasu ekran nic mu nie wysyła. Dlatego pulpit po haśle rysuje się raz, w zapisanej rozdzielczości.
- Rola `LOGOWANIE` (0.5.7, ADR 0017): panele jak powłoka; dopóki taki klient jest połączony, dostaje
  każdy klawisz (także Super i Alt+Tab).
- **Alt+Tab** (0.10.5 krok 6, T16; `wskaznik.c`): od pierwszego Tab przy wciśniętym lewym Alt aż do puszczenia Alt
  (`s.przelaczanie`) Tab (z Shift — wstecz), Esc i puszczenie Alt idą do powłoki — nigdy do okna z fokusem; Shift w tym
  czasie nie idzie do strefy. Strefa z fokusem dostaje najpierw puszczenie Alt (jej gość nie zostaje z „wciśniętym” Alt —
  S43; przy zmianie fokusu VMM i tak puszcza wszystkie klawisze gościa: `FOKUS` 0 → `wejscie_pusc`). Strefa nie ma
  komunikatu, którym przełączyłaby okna, i nie zablokuje skrótu (klawiatura idzie przez ekran). Log „Alt+Tab: przełączanie
  okien w powłoce” (przy strefie z fokusem: „(strefa z fokusem: puszczony Alt)”) — raz na przytrzymanie Alt.
- fd 5 (0.5.6, opcjonalny): kanał do skarbca — przy starcie odczyt `K1_OB_USTAWIENIA` (≤ 1,5 s; tapeta,
  motyw, mysz, sekundy, rozdzielczość jako szer.×wys.; każda wartość sprawdzana jak `USTAW`, zła →
  domyślna), po każdej zmianie zapis nowej wersji (`src/ekran/zapis.c`). Rozdzielczość przywracana po
  pierwszej klatce, jeśli karta ją ma. Format zapisu: `K1U3` (0.8.2: miejsce na domyślne aplikacje 32 typów plików —
  GIF, BMP i WebP dały 9 typów, a `K1U2` mieścił 8); ekran czyta też `K1U2` (0.8.0–0.8.1) i `K1U1` (0.5.6–0.7.6) —
  typy, których stary zapis nie ma, zostają domyślne. Od 0.8.2 krok 4 zapis `K1U4`: w `K1U1`–`K1U3` aplikacją zdjęć
  mogły być tylko Pliki (nie wybór użytkownika), więc dla typów rodziny „obrazy” ekran bierze wtedy domyślną —
  Podgląd (ADR 0037). Od 0.21.0 krok 8 zapis `K1U5` = `K1U4` i za nim wybór skali (`K1_UST_SKALA`); `K1U4` czytany dalej
  (skala „automatycznie”), zapisany jako `K1U5` przy następnej zmianie. Wybrane odświeżanie (`K1_UST_ODSWIEZANIE`) stoi
  w ostatnim z 32 miejsc na typy plików, więc rozmiar `K1U5` jest ten sam: wersja K1 bez wyboru odświeżania to miejsce pomija.
  Język (`K1_UST_JEZYK`) stoi tak samo w przedostatnim. Wybór programu dla typów ponad 30 to osobny obiekt
  `K1_OB_USTAWIENIA_TYPY` („K1T1”), którego starsza wersja K1 nie czyta (ADR 0107). Gładzik i powiadomienia (`K1_UST_POWIADOMIENIA`,
  `K1_UST_POWIAD_STREFY`) stoją w obiekcie „reszta ustawień” z miejscem na 15 wartości (`zapis.c`); puste miejsce znaczy „domyślnie”.
- Język i motyw przed otwarciem skarbca (ADR 0100): nadzorca mówi w `JEZYK`, co jest w grubenv nośnika startu — tak ekran hasła jest
  od razu we właściwym języku. Gdy skarbiec odda ustawienia, liczą się one, a ekran zgłasza nadzorcy każdą zmianę (`zglos_jezyk`).
- Zdjęcie na tapetę (0.8.0, ADR 0032, `src/ekran/zdjecie.c`): przyjmuje je tylko od aplikacji z tabeli nadawców —
  Plików i (od 0.8.2, ADR 0037) Podglądu (`TAPETA_ZDJECIE`:
  piksele z dekodera, do 2560×1600, zapieczętowany memfd dokładnie tego rozmiaru — pliku zdjęcia ekran nie widzi).
  Rysuje je „wypełniając” ekran (wyśrodkowane, przycięte po bokach albo u góry i dołu; `k1_skaluj`) przy każdej
  rozdzielczości. W skarbcu jako własne obiekty: `K1_OB_ZDJECIE` („K1Z1”, szerokość, wysokość — zapisywany na końcu)
  i do 12 kawałków po 1 MiB (3 bajty na piksel); przy starcie wczytane tylko w całości. `K1_UST_ZDJECIE` (0/1) mówi
  klientom, czy zdjęcie jest — ustawia go tylko ekran; `USTAW` tapety = zdjęcie bez zdjęcia jest odrzucany.
- Kanały klientów: wejście (`k1_zdarzenie` 16 B, do 4 źródeł), powłoka i aplikacje (`k1_komunikat`
  32 B, ADR 0008), razem do 12.
- Karta: dwa bufory „dumb” XRGB8888 w rozmiarze preferowanym przez monitor (QEMU `bochs` 1280×800; laptopy właściciela od 0.10.9
  krok 2 — `i915`, page flip jak bochs; simpledrm — tryb z firmware; vmwgfx — VirtualBox VMSVGA/VMware), scena i tapeta w RAM. Przy `simpledrm` (0.5.4,
  rozpoznany przez `DRM_IOCTL_VERSION`): jeden bufor i `DIRTYFB` tylko ze zmienionymi prostokątami
  (≤ 17) — page flip w simpledrm kopiuje cały ekran do pamięci firmware, co na prawdziwym sprzęcie
  (ThinkPad X230) zacinało pulpit. Lista trybów (różne
  rozmiary 800×600…1920×1200 + preferowany, do 18) → Ustawienia (`K1_KOM_TRYB`); `K1_UST_ROZDZIELCZOSC` przełącza
  tryb między klatkami (nowe bufory → `SETCRTC` → zwolnienie starych; błąd = poprzedni tryb), po
  czym klienci dostają `WITAJ` z nowym rozmiarem.
- Odświeżanie: przy każdym rozmiarze ekran bierze **największe**, jakie podaje karta (nie to z trybu preferowanego — panel
  120 Hz potrafi zalecać 60 Hz), chyba że użytkownik wybrał inne (`K1_UST_ODSWIEZANIE`: 0 = największe, inaczej Hz). Wybór
  czysty, w `tryby.c`: z przeplotem tylko wtedy, gdy rozmiar nie ma innych trybów; brak wybranego → najbliższe wolniejsze; tryby poniżej 48 Hz (filmowe 24 i 30 Hz) tylko
  z wyboru albo gdy karta nie ma szybszych; przy tej samej częstotliwości — tryb preferowany. Tryb, którego karta nie przyjmie
  (`SETCRTC` z błędem — za mało pasma), ekran pomija i próbuje wolniejszego (`pokaz_tryb` w `drm.c`); do Ustawień idzie
  lista tych, które zostały (`ODSWIEZANIE`), przy połączeniu i po każdej zmianie trybu. Zmiana odświeżania to zmiana trybu
  bez zmiany rozmiaru: klienci dostają nowe `WITAJ` (e = Hz), a strefy — nowe odświeżanie w EDID (ADR 0088).
- Skala interfejsu (0.21.0, ADR 0089): `drm.c` czyta przy wyborze złącza jego wymiary w milimetrach (`mm_width`,
  `mm_height` z EDID) i po każdym „tryb …” loguje „skala automatyczna: N % (P ppi, S × W mm)” — czysta reguła
  `src/wspolne/k1_skala_auto.c` (`test_skala_auto`). Od kroku 8 planu 0.21.0 to **skala automatyczna** tego ekranu
  i trybu: `K1_UST_SKALA_AUTO` (100/125/150; wysyła go tylko ekran, przy połączeniu i po każdej zmianie trybu, nigdy nie
  zapisywany) — Ustawienia pokazują „Automatycznie (N %)”.
  **Skala obowiązująca** (0.21.0 krok 3, `skala.c`): jedna dla całego ekranu, `K1_UST_SKALA_EKRANU` (75/100/125/150).
  Ekran wysyła ją każdemu klientowi w `USTAWIENIE` **zawsze tuż przed `WITAJ`** (przy połączeniu, po zmianie trybu i po
  zmianie skali — `witaj()` w `main.c`); nikt jej nie ustawia (`USTAW` odrzucone). Wybór użytkownika to `K1_UST_SKALA`
  (0 = automatycznie albo 75…150 %, tylko od Ustawień; od kroku 8 zapisany w skarbcu). Obowiązuje wybór albo — przy 0 —
  skala automatyczna, ale krok, przy którym ekran w pikselach interfejsu ma mniej niż 1024 × 640 (`k1_skala_miesci`,
  `src/wspolne/k1_skala_auto.h`), schodzi o 25 % niżej, aż się zmieści (log „skala interfejsu: 100 % (wybrana 125 % nie mieści się na
  ekranie 1024x768)”); po zmianie trybu ekran liczy ją od nowa (`przestaw_tryb`, jeden `WITAJ` na tryb i skalę). Nowy
  wybór → `skala_przestaw()`: nowa skala obowiązująca, okna aplikacji K1 oznaczone `po_skali` (jedna zamiana powierzchni
  w dowolnym rozmiarze, `powierzchnie.c`) i `WITAJ` od nowa dla wszystkich klientów poza `wejscie`. Okna, rysunek
  ramek i powierzchnie zostają w pikselach ekranu; piksele interfejsu przelicza przybornik po stronie klienta (ADR 0089).
  W kroku 3 skalę stosują aplikacje (rola `APLIKACJA`), od kroku 5 też powłoka (`POWLOKA`) i ekran hasła
  (`LOGOWANIE`) — gui tworzy wtedy wszystkie panele od nowa; aplikacje w strefach — krok 7. Pamięć powierzchni powłoki
  (`budzet_klienta`, `powierzchnie.c`; od kroku 8): ekran (warstwa pulpitu) i panele — tyle, ile na ekranie co najmniej
  1280 × 800 z trzema powiadomieniami, razy kwadrat skali (dwa ekrany jak u aplikacji nie mieściły paneli przy 125 % na 1280 × 800 ani przy
  zmianie na 1024 × 768 razem ze skalą — ostatni panel był odrzucany). Powierzchnia klienta w skali
  nigdy nie jest większa niż ekran (przybornik przycina ją do trybu).
  **Własne elementy ekranu w skali** (0.21.0 krok 6, `skala.c`): ramka okna strefy (pasek tytułu, obwódka, przyciski,
  głośnik i mikrofon na pasku), pigułka głośności, pasek i pigułka pełnego ekranu, znak przeciągania nad oknem sesji, zarys
  i pigułka rozmiaru przy zmianie rozmiaru, „Wyłączanie” i kursor. Składanie okien zostaje w pikselach ekranu (skala
  procesu ekranu 100); każdy element ma funkcję rysującą w pikselach interfejsu (jak przy 100 %) i rysuje się przez
  `element_rysuj(prostokąt, x, y, funkcja, dane)`: przy 100 % prosto w scenę (bajt w bajt jak przed 0.21), w innej skali
  pasami po 64 wiersze — kopia pikseli sceny, rysunek w skali ekranu, kopia z powrotem; `element_pasy` rysuje tylko cztery
  pasy wokół wnętrza (obwódka, zarys — bez kopiowania obrazu okna). Położenia poza elementami są w pikselach ekranu:
  `na_ekran(v)`, `na_ekranie(…)`, `strefa_nad()` (pasek tytułu z obwódką), `strefa_obszar()`; obszar roboczy liczy
  `K1_PASEK_GORNY` i `K1_PANEL_MARGINES` w skali (`rozmiar.c`). Kursor powstaje w skali przy starcie i przy każdej nowej
  skali (`kursor_przygotuj`, `s.kursor_wym`). Nowe okno i okno aplikacji K1 po zmianie
  skali stają w obszarze roboczym (`rozmiar_dopasuj`: dół nad dolnym paskiem, prawa krawędź na ekranie, góra pod górnym — gdy okno
  jest wyższe, wygrywa góra; okno, które się mieści, stoi w kaskadzie na środku); okna sesji —
  przy następnym sprawdzeniu obszaru (zmaksymalizowane od nowa na cały obszar). Zapamiętany rozmiar okna sesji jest w pikselach interfejsu (tę samą sesję otwartą przy innej skali
  ekran przelicza na piksele ekranu; najmniejszy rozmiar — `K1_OKNO_MIN_*` w najmniejszej skali, żeby żaden zapis nie
  wypadł poza zakres). Pierwszy rozmiar okna strefy (VMM, `okno.c`) też bierze skalę: odstęp od brzegów ekranu i górna
  granica 1024 × 720 w pikselach interfejsu.
- Log: tryb, pierwsza klatka, okna (powstanie, przesunięcie, minimalizacja, zamknięcie), ustawienia,
  odrzucone komunikaty (z powodem, ≤ 8 na klienta), stan kursora ≤ 2×/s. **Bez kodów klawiszy.**

## Komunikaty (kanały klientów, `k1_komunikat` 32 B, ADR 0008)
Pola: `obiekt` = numer powierzchni klienta 1…`K1_POW_MAKS` (o ile nie podano inaczej), `a`…`e` jak w `k1_komunikat.h`.

| Komunikat | Kierunek | Kto może | Znaczenie |
|---|---|---|---|
| `POWIERZCHNIA` | klient → ekran | okno: aplikacja; panel: powłoka i logowanie; pulpit: tylko powłoka, jeden; ekran zabezpieczeń (0.13.0 krok 6, `K1_POW_ZABEZPIECZENIA`): tylko powłoka, jeden | nowe okno, panel, warstwa pulpitu (0.7.5) albo ekran zabezpieczeń (jak panel, z położeniem; poza limitem pamięci): szerokość, wysokość, rodzaj, położenie panelu; + memfd z pieczęciami. Okno z `d` = 1 (`K1_POW_SRODEK`, tylko Instalator; ADR 0101) stoi na środku ekranu i nie da się go przesunąć. Okno z `e` = 1 (0.10.5 krok 4): zamienia powierzchnię okna `obiekt` — tylko w rozmiarze z ostatniego `ROZMIAR` |
| `ZATWIERDZ` | klient → ekran | właściciel powierzchni | gotowa połowa bufora i zmieniony prostokąt; okno strefy wraca nim do własnych pikseli (0.10.11) |
| `STREFA_BUFOR` (0.10.11 krok 2, ADR 0051) | strefa (VMM) → ekran | rola `STREFA`, jej okno | bufor karty przeglądarki: `a` = numer 1…`K1_STREFA_BUFORY` (4), `b`, `c` = szerokość, wysokość, `d` = bajty wiersza (≥ 4·`b`, wielokrotność 4), `e` = początek obrazu w buforze (wielokrotność 4); + dma-buf (w teście memfd silnika testowego pośrednika). Ekran sprawdza rozmiar bufora (`lseek`), mapuje tylko do odczytu część z obrazem; numer zastępuje wcześniejszy bufor o tym numerze |
| `STREFA_OBRAZ` (0.10.11 krok 2) | strefa (VMM) → ekran | rola `STREFA`, jej okno | okno pokazuje bufor `a` (wysłany wcześniej, nie większy niż okno), `b`…`e` = zmieniony prostokąt (`d` = `e` = 0: całość); `RAMKA` jak po `ZATWIERDZ` |
| `PELNY_EKRAN` (0.11.0 krok 1, D1) | strefa (VMM) → ekran | rola `STREFA`, jej okno | `a` = 1: gość prosi o **pełny ekran** (F11, film „na cały ekran”), `a` = 0: wyszedł z niego sam (Esc); reszta 0. Ekran zgadza się tylko dla okna z fokusem i tylko w `GEST_S` (10 s) po geście użytkownika w tym oknie (wciśnięcie przycisku albo klawisz, które ekran temu oknu dał); po wejściu gest się zużywa. Odmowa — tylko wpis w logu (strefa nie dostaje odpowiedzi); zgoda — `ROZMIAR` z `c` = `K1_ROZMIAR_PELNY` |
| `OKNO_ZMIANA` | strefa (VMM) → ekran | rola `STREFA`, jej okno | następne zatwierdzenie pokaże inny obraz (gościa zamiast ekranu startu): ekran zostawia obecny jako ślad, który znika (ADR 0113); `a`…`e` = 0 |
| `PRZECIAGANIE` (0.11.0 krok 4, ADR 0052) | klient → ekran | Pliki (okno), powłoka (pulpit); tylko powierzchnia, która trzyma wskaźnik z wciśniętym lewym przyciskiem | co jest przeciągane: `a` = źródło `K1_PZ_*`, `b` = ile (1…16 384), `c` = ile z nich folderów, `d` = pierwszy element (numer skarbca; plik z pulpitu), `e` = folder, w którym leżą — żadnych nazw. Ważne do puszczenia przycisku |
| `PRZECIAGANIE_APL` (ADR 0117) | klient → ekran | źródło, zaraz po `PRZECIAGANIE` | `a` = które aplikacje K1 otwierają przeciągany plik: bit numeru aplikacji − 1 (0: żadna albo więcej niż jeden plik), reszta 0 |
| `UPUSZCZANIE_CO` (0.11.0 krok 4) | ekran → cel | Pliki, pulpit | to samo co `PRZECIAGANIE` (a…e) — zanim kursor z cudzym przeciąganiem pierwszy raz przyjdzie nad tę powierzchnię |
| `UPUSZCZANIE` (0.11.0 krok 4) | ekran → cel | Pliki, pulpit | kursor z cudzym przeciąganiem nad powierzchnią: `a`, `b` = x, y, `c` = `K1_UP_RUCH` / `WYJSCIE` / `UPUSC` (puszczony), `d` = klawisze `K1_MOD_*` (Ctrl: kopia, D6) |
| `PRZECIAGANIE_CEL` (0.11.0 krok 4) | pulpit → ekran | powłoka; tylko odpowiedź na `UPUSZCZANIE UPUSC`, raz, w ciągu 2 s | gdzie trafia upuszczenie z Plików: `a` = `K1_PC_FOLDER` (`b` = folder: Pulpit albo folder na pulpicie) / `K1_PC_KOSZ` / 0 (nic). Ekran przekazuje to Plikom (`PRZECIAGANIE_KONIEC`) |
| `PRZECIAGANIE_GDZIE` (0.11.0 krok 4) | ekran → źródło | Pliki, pulpit | `a` = 1: kursor jest nad innym oknem albo pulpitem (tam rysuje się znak — źródło chowa swoją kartę), 0: wrócił nad źródło |
| `PRZECIAGANIE_KONIEC` (0.11.0 krok 4) | ekran → źródło | Pliki, pulpit | upuszczone gdzie indziej: `a` = `K1_PC_FOLDER` / `K1_PC_KOSZ` (`b` = folder) albo `K1_PC_STREFA` (`b` = numer strefy), albo `K1_PC_APLIKACJA` (`b` = numer aplikacji, w której plik ma się otworzyć), `c` = klawisze przy puszczeniu; robi to źródło (Pliki pytają, przenoszą, kopiują; do strefy — `DOK_DO_STREFY` „upuść”) |
| `UPUSC_STREFA` (0.11.0 krok 4) | ekran → strefa (VMM) | ekran | upuszczono pliki na okno strefy: `a`, `b` = punkt w obrazie strefy, `c` = ile plików (1…8); kopie przychodzą potem przez nadzorcę. Póki kursor tylko jest nad oknem, strefa nic nie dostaje |
| `SCHOWEK_USTAW` (0.11.0 krok 5, ADR 0052, D5: A) | klient → ekran | klient okna z fokusem, tylko do 2 s (strefa: 10 s) po klawiszu albo wciśnięciu użytkownika w tym oknie | skopiowano: `a` = bajty 1…1 MiB, reszta 0; + memfd z pieczęciami z tekstem (UTF-8 bez NUL i znaków sterujących — `k1_schowek_dobry`). Ekran trzyma tekst w pamięci (nigdy w skarbcu ani w logu) i skąd jest (K1 albo numer strefy); kopia bez gestu albo zły tekst — odrzucone |
| `SCHOWEK_DAJ` (0.11.0 krok 5) | aplikacja → ekran | aplikacja okna z fokusem, do 2 s po geście (Ctrl+V, „Wklej”) | prośba o tekst schowka; odpowiedź `SCHOWEK` (pusty schowek: nic). Strefa nigdy nie pyta |
| `SCHOWEK` (0.11.0 krok 5) | ekran → klient | aplikacja (odpowiedź na `SCHOWEK_DAJ`); VMM strefy — tuż przed Ctrl+V do jej okna | `a` = bajty, `b` = skąd (0 K1, numer strefy); + memfd z tekstem. Tekst z innej sesji: na ramce okna na 3 s „Wklejono z: <sesja>” |
| `POKAZ` | klient → ekran | powłoka, logowanie | pokaż / ukryj panel |
| `PRZESUN` | klient → ekran | powłoka, logowanie | nowe położenie panelu |
| `PRZECIAGNIJ` | klient → ekran | właściciel okna | zacznij przesuwać okno wciśniętym przyciskiem myszy |
| `MINIMALIZUJ` | klient → ekran | właściciel okna | schowaj okno (wraca przez powłokę) |
| `USUN` | klient → ekran | właściciel powierzchni | usuń powierzchnię |
| `AKTYWUJ_OKNO` | powłoka → ekran | tylko powłoka | `obiekt` = numer okna: pokaż, na wierzch, fokus |
| `MINIMALIZUJ_OKNO` | powłoka → ekran | tylko powłoka | `obiekt` = numer okna: schowaj |
| `ZAMKNIJ_OKNO` | powłoka → ekran | tylko powłoka | `obiekt` = numer okna: ekran prosi aplikację o zamknięcie (0.7.5, „Zamknij okno” na dolnym pasku) |
| `STREFA_DZWIEK` (0.12.0 krok 3, D6: A) | powłoka → ekran | tylko powłoka | `obiekt` = 0, `a` = strefa 1…`K1_STREFY_MAKS`, `b` = 1 jej sesja gra, `c` = 1 wyciszona, `d` = 1 słucha mikrofonu, `e` = 1 jej mikrofon wyciszony (0.13.5 krok 2); ekran rysuje głośnik na pasku okna tej strefy, póki `b` = 1, i znak mikrofonu, póki `d` = 1 (`strefy_dzwiek.c`) |
| `STREFA_WYCISZ` (0.12.0 krok 3) | ekran → powłoka | ekran | `obiekt` = 0, `a` = strefa, `b` = 0 — użytkownik kliknął głośnik na pasku okna sesji: powłoka wycisza sesję albo pozwala jej znów grać (usługa dźwięku, `DZWIEK_GLOSNOSC` d = strefa); `b` = 1 (0.13.5 krok 2) — znak mikrofonu: powłoka wycisza mikrofon tej sesji albo go przywraca (`DZWIEK_MIKROFON` SESJA) |
| `STREFA_PLIKI_KLIK` (ADR 0104) | ekran → powłoka | ekran | kliknięty przycisk „Pliki” na pasku okna strefy: `obiekt` = 0, `a` = strefa, `b`, `c` = środek dolnej krawędzi przycisku na ekranie; powłoka otwiera tam panel |
| `STREFA_PLIKI_STAN` (ADR 0104) | powłoka → ekran | tylko powłoka | co mówi przycisk: `a` = strefa, `b` = ile plików jest tylko w programie (0…`K1_PS_CZEKA` + `K1_PS_ZOSTAWIONYCH`), `c` = 1 plik właśnie zapisany („Zapisano w Plikach” przez 3 s), `d` = 1 panel otwarty |
| `STREFA_GEST` (ADR 0104) | powłoka → ekran i z powrotem | tylko powłoka | kiedy użytkownik ostatnio kliknął albo nacisnął klawisz w oknie strefy `a`; odpowiedź: `b` = ile sekund temu (0…`K1_GEST_MAKS_S`, -1: nigdy albo nie ma okna), `c` = 1 okno ma fokus. Gest liczy ekran, nigdy strefa |
| `STREFA_UPUSC` (ADR 0104) | powłoka → ekran | tylko powłoka | plik wybrany w oknie „Wybór pliku” dla programu strefy `a` liczy się jak upuszczony na środek jej okna (`UPUSC_STREFA` do VMM) |
| `PODSWIETLENIE` (0.23.0, ADR 0092) | nadzorca → ekran (kanał sterujący) | tylko nadzorca | podświetlenie ekranu: `obiekt` = 0, `a` = najwyższy poziom 1…`K1_PODSW_MAKS`, `b` = poziom teraz 0…`a`, reszta 0; + plik `brightness` podświetlenia otwarty tylko do zapisu. Ekran pisze tam poziom tekstem dziesiętnym (`jasnosc.c`); bez podświetlenia (monitor, maszyna wirtualna) komunikatu nie ma — `K1_UST_JASNOSC` = 0 |
| `KLATKI_STREF` (ADR 0096) | nadzorca → ekran (kanał sterujący) | tylko nadzorca | ile klatek na sekundę najwyżej pokazują okna stref według planu zasilania: `obiekt` = 0, `a` = `K1_KLATKI_MIN` (30)…`K1_HZ_MAKS` albo 0 (tyle, ile ekran), reszta 0. Ekran nie pomija klatek sam — wysyła strefom nowe `WITAJ` z niższym odświeżaniem (`klatki_stref.c`) |
| `GLOSNOSC_POKAZ` (0.12.0 krok 2, D4: A) | powłoka → ekran | tylko powłoka | po klawiszu głośności: `obiekt` = 0, `a` = głośność 0…100, `b` = 1 wyciszone, `c` = wyjście `K1_DZW_WYJSCIE_*` (BRAK: komputer bez karty — wtedy `a` = `b` = 0). Ekran pokazuje na 1,5 s **pigułkę głośności** (`glosnosc.c`) |
| `JEZYK` (ADR 0100) | nadzorca → ekran i ekran → nadzorca (kanał sterujący) | nadzorca; ekran | `obiekt` = 0, `a` = język `K1_JEZYK_*`, `b` = motyw (0 jasny, 1 ciemny), reszta 0. Od nadzorcy: co mówi grubenv, liczy się do wczytania ustawień ze skarbca. Do nadzorcy: co obowiązuje — on zapisuje to w grubenv i uruchamia strefy w tym języku |
| `ZNAKI` (ADR 0123) | nadzorca → ekran (kanał sterujący) i ekran → klient z oknem K1 | nadzorca; ekran | wszystkie pola 0; + plik zapasowych znaków `/rdzen/czcionki/znaki`, otwarty tylko do odczytu. Klient dostaje go tuż przed pierwszym `WITAJ`, mapuje tylko do odczytu i sprawdza (`k1_znaki_z_fd`); VMM strefy i wejście go nie dostają |
| `KLAWISZE_PULPITU` (ADR 0101) | powłoka → ekran | tylko powłoka, jej warstwa pulpitu | `a` = 1: gdy żadne okno nie ma fokusu, klawisze idą do warstwy pulpitu (`KLAWISZ`) zamiast ruszać wskaźnikiem strzałkami; 0: koniec. Tak działa klawiatura na ekranie powitalnym |
| `USTAW` | Ustawienia → ekran | Ustawienia; język, motyw, jasność i „Nie przeszkadzać” także powłoka (ekran powitalny, okienka „Jasność” i „Powiadomienia”); klucze `K1_UST_OTWIERANIE` + typ także Pliki i powłoka (0.8.2, „Zawsze otwieraj tą aplikacją”; `ustawia()` w `okna.c`) | klucz `K1_UST_*` i wartość (sprawdzana); nie `K1_UST_ZDJECIE`, `K1_UST_OPIS`, `K1_UST_SKALA_EKRANU` ani `K1_UST_SKALA_AUTO` (o sobie mówi tylko ekran); `K1_UST_SKALA` — 0 (automatycznie) albo 75/100/125/150; `K1_UST_ODSWIEZANIE` — 0 (największe) albo Hz do `K1_HZ_MAKS`; `K1_UST_GLADZIK` — szybkość 1–3 i wyłączniki `K1_GLADZIK_*`; `K1_UST_JASNOSC` (0.23.0) — 5…100 %, także od powłoki (okienko „Jasność”), odrzucone bez podświetlenia; ekran pisze ją do podświetlenia i nie zapisuje w skarbcu |
| `TAPETA_ZDJECIE` | Pliki, Podgląd → ekran | tabela nadawców (`zdjecie.c`) | zdjęcie na tapetę (0.8.0): szerokość, wysokość; + memfd z pikselami od dekodera |
| `WITAJ` | ekran → klient | — | rozmiar ekranu w pikselach ekranu, rola, aplikacja, odświeżanie trybu w Hz (e — EDID strefy, ADR 0088; 0 nieznane; dla strefy najwyżej tyle, ile pozwala plan zasilania — `KLATKI_STREF`, wtedy ponownie po zmianie planu); ponownie po zmianie rozdzielczości i po zmianie skali (0.21.0); zawsze tuż po `USTAWIENIE` `K1_UST_SKALA_EKRANU` |
| `WSKAZNIK` | ekran → klient | — | mysz nad powierzchnią klienta (0 = poza nią): x, y, ruch / przycisk, który przycisk, e = wciśnięte Shift / Ctrl / Alt / AltGr (`K1_MOD_*`, 0.8.2 krok 6: Ctrl+klik i Shift+klik w Plikach) |
| `PRZEWIN` | ekran → klient | — | **przewijanie** (0.10.0 krok 4): kółko myszy albo dwa palce na touchpadzie nad powierzchnią — `a`, `b` = x, y; `c`, `d` = w bok i w dół w 1/120 ząbka kółka (`K1_PRZEWIN_ZABEK`; `d` > 0 = dalej w dół, treść jedzie w górę; `c` > 0 = w prawo; najwyżej `K1_PRZEWIN_MAKS`, nie oba 0); `e` = skąd (`K1_PRZEWIN_KOLKO` / `K1_PRZEWIN_TOUCHPAD`). Idzie do okna **pod kursorem**, także bez fokusu (jak w innych systemach); przy wciśniętym przycisku — do okna, które trzyma wskaźnik; nigdy do strefy przez ramkę K1 |
| `SZCZYPANIE` (ADR 0115) | ekran → klient | — | dwa palce na gładziku rozsuwają się albo zbliżają nad oknem: `a`, `b` = x, y; `c` = `K1_SZCZYP_START`, `ZMIANA` albo `KONIEC`; `d` = skala od początku × `K1_SZCZYP_JEDEN` (`K1_SZCZYP_MIN`…`K1_SZCZYP_MAKS`, na początku dokładnie `JEDEN`); `e` = 0. Od początku do końca dostaje je to samo okno. Okno, które nie powiększa, pomija je |
| `GEST` (ADR 0115) | ekran → powłoka | — | trzy palce na gładziku: `obiekt` = 0, `a` = `K1_GEST_GORA`, `DOL`, `LEWO` albo `PRAWO`, reszta 0. Tylko do powłoki; nie na ekranie hasła, zabezpieczeń ani w trakcie przeciągania. Pełny ekran strefy najpierw się kończy |
| `KLAWISZ` | ekran → klient | — | klawisz dla okna z fokusem (kod, w dół / w górę / powtórzenie, modyfikatory); nigdy w logu. Same klawisze Shift, Ctrl, Alt i AltGr idą jako `KLAWISZ` tylko do okna strefy (gość ma własną klawiaturę) — aplikacje K1 czytają je z pola modyfikatorów |
| `FOKUS` | ekran → klient | — | okno dostało / straciło klawiaturę |
| `RAMKA` | ekran → klient | — | ostatnie zatwierdzenie jest na ekranie, można rysować drugą połowę |
| `WIDOCZNOSC` | ekran → strefa (VMM) | — | okno sesji zminimalizowane (`a` = 0), pokazane (1) albo **zasłonięte** (2: cały obraz okna od sekundy leży pod jednym nieprzezroczystym oknem; widać choć kawałek — od razu 1), `obiekt` = jego powierzchnia, reszta 0. VMM mówi gościowi „widoczne 0/1” (vsock, port 1), program startowy strefy daje znać kompozytorowi strefy; ten, póki okna nie widać, nie rysuje i wstrzymuje wywołania ramek (`wl_callback`) — program w strefie (przeglądarka, Discord) nie rysuje klatek, których nikt nie zobaczy. Dźwięk, sieć i reszta pracy programu idą dalej |
| `ZAMKNIJ` | ekran → aplikacja | — | zamknij to okno — jak przycisk × (0.7.5; Notatki najpierw zapisują) |
| `ROZMIAR` (0.10.5 krok 4) | ekran → strefa (VMM) | — | nowy rozmiar obrazu okna strefy po geście użytkownika na ramce K1: `a` = szerokość `K1_OKNO_MIN_SZER`…`K1_POW_MAKS_BOK` (do 0.11.0 wielokrotność 8; od 0.11.0 dowolna — tryb gościa z EDID od VMM), `b` = wysokość `K1_OKNO_MIN_WYS`…`K1_POW_MAKS_BOK`, `c` = `K1_ROZMIAR_*`: 0 zwykłe, 1 zmaksymalizowane, 2 pełny ekran (0.11.0: cały ekran, bez ramki K1), reszta 0; strefa odpowiada `POWIERZCHNIA` z `e` = 1 dokładnie w tym rozmiarze. VMM, którego gość jest w pełnym ekranie, a dostaje `c` ≠ 2, mówi gościowi „pelny 0” (K1 zakończył pełny ekran) |
| `OKNO_SESJI` | ekran → strefa (VMM) | — | zaraz po pierwszym `WITAJ`: `a`, `b` — rozmiar obrazu, jaki miało okno tej sesji (zmaksymalizowane: dzisiejszy obszar roboczy), w pikselach ekranu; oba 0 — nie ma zapisanego albo się nie mieści i VMM wybiera sam; reszta 0 (ADR 0113) |
| `OKNO` | ekran → powłoka | — | okno aplikacji powstało / zmieniło stan / zniknęło (dolny pasek); okno strefy (0.10.0): `a` = 0, `c` = numer strefy |
| `USTAWIENIE` | ekran → wszyscy | — | nowa wartość ustawienia (motyw, tapeta, mysz, sekundy, rozdzielczość, czy jest zdjęcie na tapetę, domyślne aplikacje; od 0.21.0 wybór skali `K1_UST_SKALA`, skala obowiązująca `K1_UST_SKALA_EKRANU` — ta tylko od ekranu, tuż przed `WITAJ` — i skala automatyczna `K1_UST_SKALA_AUTO`; od 0.23.0 jasność `K1_UST_JASNOSC` — 0 = ekran bez podświetlenia) |
| `TRYB` | ekran → Ustawienia | — | jeden z trybów ekranu (rozmiar, Hz, czy zalecany) |
| `ODSWIEZANIE` | ekran → Ustawienia | — | jedno z odświeżań obecnego rozmiaru, od największego: `obiekt` = który 1…`b`, `a` = `K1_ODSW_MIN` (10)…`K1_HZ_MAKS` Hz, `b` = ile ich jest 1…`K1_ODSW_MAKS` (12), reszta 0; cała lista od nowa po każdej zmianie trybu |
| `OPIS` (0.10.2 krok 2, ADR 0045) | klient → ekran, tylko gdy `K1_UST_OPIS` = 1 | memfd (`k1_opis.h`) | elementy jednej powierzchni (obiekt), `a` = liczba rekordów 0…`K1_OPIS_MAKS`, w pikselach ekranu (0.21.0: przybornik przelicza); sprawdzane pole po polu (rodzaj, stan, prostokąt w powierzchni — w nowym rozmiarze, gdy zamiana powierzchni czeka na zatwierdzenie, nazwa UTF-8 bez znaków sterujących); bez włączonego opisu — odrzucone |
| `OPIS_PYTANIE` | klient roli `TEST` → ekran | — | co jest na ekranie? Od innej roli — odrzucone |
| `OPIS_EKRANU` | ekran → klient roli `TEST` | memfd | widoczne powierzchnie od dołu (okno albo panel, potem jego elementy) we współrzędnych ekranu; `a` = rekordy, `b`, `c` = rozmiar ekranu |

**Opis ekranu dla testów (0.10.2 krok 2, ADR 0045; `opis.c`).** Rola `TEST` (`K1_ROLA_TEST`) — tylko program testowy
obrazu testowego (nadzorca daje ją przez `TEST_POLACZ`): bez powierzchni, wolno jej tylko pytać. Gdy taki klient jest
połączony, ekran wysyła wszystkim `USTAWIENIE` `K1_UST_OPIS` = 1 (nie zapisywane; nikt go nie ustawia) i trzyma tabele
elementów od klientów; gdy odejdzie — 0 i tabele znikają. W obrazie produkcyjnym nikt tej roli nie dostanie: opis jest
wyłączony, klienci nic nie wysyłają. Pełny kanał klienta testowego przy odpowiedzi nie jest błędem — klient zapyta znowu.

**Rola `STREFA` (0.10.0, ADR 0042; `strefy.c`).** VMM strefy jest klientem z jednym oknem (bez paneli, ustawień,
tapety). Ekran rysuje mu **ramkę** (0.10.0 krok 3, zmiana D1: szkic A — `docs/WYGLAD.md`): **pasek tytułu** 40 px
(`K1_STREFA_TYTUL`, `k1_okno.h`) nad obrazem strefy — ikona, „<tytuł> · ● <sesja>” (do 0.14 z dopiskiem „· osobna maszyna”), minimalizuj,
maksymalizuj, zamknij — i obwódkę 3 px wokół paska i obrazu. Od 0.10.7 (krok 4, ADR 0048, D1: szkic A) ramka jest
w kolorach okna K1 (tło, obrys, napis w kolorze tekstu), a kolor strefy z `K1_STREFY` jest tylko w kropce przed nazwą
sesji (od 0.17.0 bez linii pod paskiem — ADR 0082). Od 0.20.0 (ADR 0086, `strefy_kolor.c`) tło paska ma **kolor aplikacji**:
ekran próbkuje 64 piksele z dwóch górnych wierszy obrazu strefy (bufor karty albo własne piksele okna) najwyżej co 250 ms,
tylko po nowej klatce (`strefy_kolor_klatka`), wybiera kolor większości (`k1_ramka_kolor`, czyste `k1_ramka.c`, `test_ramka`)
i przechodzi do niego w 200 ms; pętla budzi się wtedy co 16 ms (`strefy_kolor_czas_ms`), inaczej nie. Napis i przyciski
w kolorach motywu dobranego do jasności paska (`k1_ramka_jasna`). Cała ramka leży **na zewnątrz** prostokąta
strefy i jest rysowana przed jej obrazem, więc strefa nie może jej zasłonić ani narysować (R26, R80); cień obejmuje okno
z ramką. Wskaźnik na ramce nie trafia do strefy: chwycenie paska przesuwa okno (pasek nie wyżej niż górny pasek K1),
minimalizuj chowa okno, zamknij wysyła VMM `ZAMKNIJ`; kursor nad przyciskiem go podświetla. VMM odejmuje wysokość paska
od wysokości obrazu (`src/strefa/okno.c`). Log, gdy kursor wchodzi na pasek okna: `strefa: pasek okna N (minimalizuj X,Y,
maksymalizuj X,Y, zamknij X,Y)` (testy klikają według niego). Do 0.10.0 krok 2 ramką była obwódka ze znaczkiem i plakietką (szkic B2).

**Rozmiar okna strefy (0.10.5 krok 4, T12–T14, D8 — `rozmiar.c`).** Zmienia go tylko ekran, na gest użytkownika na
ramce K1: **chwyty** brzegów (6 px: 3 w obwódce, 3 na zewnątrz) i rogów (16 px wzdłuż brzegu od rogu) — kursor zmienia się
w podwójną strzałkę (↔, ↕, dwie ukośne; `k1_rysuj_kursor_rozmiar`, gorący punkt na środku); w trakcie ciągnięcia **zarys**
w kolorze strefy z wymiarami „W × H” (rysowany na wierzchu sceny), okno się nie zmienia; po puszczeniu ekran wysyła strefie
**`ROZMIAR`** (obraz od `K1_OKNO_MIN_SZER` × `K1_OKNO_MIN_WYS` = 640 × 480 do obszaru roboczego; do 0.11.0 szerokość co 8 —
jądro strefy liczyło tryb CVT po 8 pikseli; od 0.11.0 krok 1 VMM daje gościowi EDID z dokładnym rozmiarem, T9), okno od razu staje w nowym miejscu (ciągnięcie lewego / górnego brzegu), a strefa
odpowiada `POWIERZCHNIA` z `e` = 1 — **zamianą** powierzchni okna dokładnie w tym rozmiarze (numer, fokus, kolejność
zostają; nowa pokazana od pierwszego zatwierdzenia, do tego czasu stara). Powierzchnia innego rozmiaru albo bez prośby
ekranu — odrzucona („rozmiar inny niż ten, o który prosił ekran”), okno zostaje. Strefa nie ma komunikatu „zmień mój
rozmiar” ani „przesuń mnie”. **Maksymalizacja:** przycisk między „minimalizuj” a „zamknij” (kwadrat; zmaksymalizowane —
dwa kwadraty „przywróć”) albo podwójne kliknięcie paska (< 0,45 s): okno na cały **obszar roboczy** — ekran bez górnego
i dolnego paska, liczony z paneli powłoki, które ekran składa (T13: górny pasek — panel na całą szerokość od góry; dolny —
panel, który sięga dołu ekranu; nie z liczb od gui; od 0.11.0 krok 1 do **widocznej** krawędzi dolnego paska — powierzchnia
panelu ma margines cienia `K1_PANEL_MARGINES` = 16 px, wspólny z gui; szerokość co do piksela, np. 1366), bez obwódki, pasek tytułu tuż pod górnym paskiem; nie da się go
przesunąć ani ciągnąć za brzegi. „Przywróć” i podwójne kliknięcie — poprzedni prostokąt. Zmiana obszaru roboczego
(rozdzielczość, paski) — zmaksymalizowane okna idą za nią. **Pamięć:** rozmiar i maksymalizacja każdej sesji w skarbcu
(obiekt ekranu `K1_OB_OKNA_STREF`, „K1O1”, wiersz na strefę, każdy sprawdzany przy odczycie); nowe okno strefy dostaje
rozmiar swojej sesji (log `okno N: rozmiar sesji W×H`). Log: `okno N: nowy rozmiar W×H[ (zmaksymalizowane)]`,
`obszar roboczy X,Y W×H`, `okno N: powierzchnia W×H w X,Y` (zamiana pokazana).

**Pełny ekran okna strefy (0.11.0 krok 1, D1 właściciela: szkic A — `pelny.c`).** Przeglądarka w strefie prosi o pełny
ekran (F11, film „na cały ekran”): kompozytor strefy → `gosc` → VMM (linia „pelny 1” kanału sterującego) → ekran
(`PELNY_EKRAN` a = 1). Ekran zgadza się tylko dla okna z fokusem, niezminimalizowanego, i tylko w `GEST_S` = 10 s po
**geście użytkownika** w tym oknie (wciśnięcie przycisku albo klawisz, które ekran temu oknu dał — `pelny_gest`); gest się
zużywa przy wejściu, więc strefa sama, bez nowego gestu, nie wróci do pełnego ekranu, gdy K1 go zakończył (odmowa: log
`pełny ekran: okno N — odmowa (bez gestu użytkownika)`, strefa nie dostaje odpowiedzi). Po zgodzie: okno w (0, 0),
`ROZMIAR` z `c` = `K1_ROZMIAR_PELNY` i rozmiarem ekranu, okno w warstwie **nad panelami** (`scena.c`: górny i dolny pasek
schowane pod nim), bez ramki K1, cienia i chwytów; ekran przyjmuje wtedy zamianę powierzchni na cały ekran (zwykle okno
najwyżej do górnego paska). Co rysuje K1 nad nim (strefa tego nie zasłoni — rysowane w scenie po oknie; warstwa karty
wyłączona, póki to widać): **pigułka** u góry na środku przez `PIGULKA_S` = 4 s — kropka w kolorze sesji, „<tytuł> · <sesja>
· pełny ekran: Esc, aby wyjść”, obwódka 2 px w kolorze sesji; **pasek K1** (40 px, tło okna, kropka w kolorze sesji, przycisk
„Zakończ pełny ekran”), gdy kursor dotknie górnej krawędzi (chowa się, gdy zejdzie niżej niż 64 px); kursor na nim nic nie
daje strefie. **Koniec:** ten przycisk, strefa sama (Esc w przeglądarce — `PELNY_EKRAN` a = 0), Alt+Tab i klawisz Start
(przełącznik i menu to panele — pod pełnym ekranem byłyby niewidoczne), fokus w innym oknie, panel powłoki pokazany
(`POKAZ` — np. „Mało pamięci”), minimalizacja, zamknięcie okna. Potem okno wraca do prostokąta sprzed (zwykłe albo
zmaksymalizowane); pełny ekran nigdy nie trafia do skarbca. Zmiana rozdzielczości w pełnym ekranie — nowy `ROZMIAR`
ekranu. Log: `pełny ekran: okno N — wejście (W×H)`, `… — koniec (powód)`, `pigułka schowana po S s`, `pasek K1 (zakończ
X,Y)` (testy klikają według niego).
Od 0.10.0 krok 5 nazwa sesji na pasku to nazwa od nadzorcy (`STREFA_NAZWA` — użytkownik może ją zmienić; do pierwszej
wiadomości — z `K1_STREFY`), a „· zapomina po zamknięciu” i jasny pasek — według tego, czy strefa dostała dysk, gdy
ruszyła (`STREFY_STAN` a w chwili `KLIENT`; zmiana w Ustawieniach działa od następnego otwarcia, więc otwarte okno jej nie
pokazuje). Od 0.10.9 krok 6 (D7 właściciela: szkic „układ scalony”) tuż za nazwą sesji mały znak — ikona `K1_IK_KARTA`,
16 px, w kolorze drugiego tekstu — póki strefa działa ze swoim pośrednikiem grafiki (`STREFY_GRAFIKA` b: szybka grafika,
słabsza izolacja — ADR 0020 p. 3); gdy pośrednik się skończy (zawieszenie karty), znak znika.

Kanał sterujący (fd 3) od nadzorcy: `KLIENT` (rola `STREFA`: `b` = numer strefy); od 0.10.0 krok 5 także `STREFY_STAN` i
`STREFA_NAZWA` (bez deskryptora; sesje — `komponenty/strefa.md`), od 0.10.9 krok 6 `STREFY_GRAFIKA`; od 0.10.7 krok 6 `WYLACZANIE` (a = 0 wyłączanie,
1 ponowne uruchamianie; reszta pól 0) — niżej „Ekran wyłączania”. Złe pole, zła rola albo obcy UID → komunikat odrzucony
z wpisem w logu (≤ 8 na klienta), po 50 — klient rozłączony.

**Przeciąganie plików między oknami (0.11.0 krok 4, ADR 0052 T6, D6 właściciela: A — `przeciaganie.c`).** Ekran wie, gdzie są
okna, więc prowadzi przeciąganie, które wychodzi poza okno, w którym się zaczęło. Źródło (Pliki albo pulpit) mówi, co
przeciąga (`PRZECIAGANIE` — rodzaj, liczba, foldery, pierwszy element; nigdy nazwy). Gdy kursor jest nad czymś innym,
źródło słyszy `PRZECIAGANIE_GDZIE` 1 (chowa kartę, ikona pulpitu wraca na swoje miejsce), a cel — `UPUSZCZANIE_CO`
i `UPUSZCZANIE`. **Nad Plikami** (z pulpitu): Pliki rysują kartę i znak i same to robią (widzą każdy plik). **Nad pulpitem**
(z Plików): pulpit rysuje znak i obwódkę celu, a po puszczeniu mówi, gdzie (`PRZECIAGANIE_CEL`: Pulpit, folder na pulpicie,
Kosz) — ekran przekazuje to Plikom (`PRZECIAGANIE_KONIEC`), które przenoszą albo kopiują (pulpit widzi tylko Pulpit). **Nad
oknem sesji przeglądarki:** znak przy kursorze rysuje ekran — z tabeli przeciągania (`K1_PC_STREFA`: „Kopia do sesji
„Ogólna””, albo dlaczego nie: foldery, Kosz, pendrive, więcej niż 8 plików); warstwa karty jest wtedy wyłączona, strefa
nic nie dostaje. Po puszczeniu VMM dostaje `UPUSC_STREFA` (punkt w obrazie, liczba plików), a źródło `PRZECIAGANIE_KONIEC`
z numerem strefy — kopie idą drogą z kroku 3 (`DOK_DO_STREFY` z trybem „upuść”). Ctrl przy puszczeniu: kopia zamiast
przeniesienia (D6) — klawisze idą w każdym komunikacie. **Nad oknem aplikacji K1** (ADR 0117) znak też rysuje ekran: „Otwórz w oknie
„Podgląd””, gdy źródło powiedziało, że ta aplikacja otwiera plik (`PRZECIAGANIE_APL`), albo powód odmowy; po puszczeniu źródło dostaje
`PRZECIAGANIE_KONIEC` z numerem aplikacji i samo otwiera w niej plik. Źródło i cel nigdy nie rozmawiają ze sobą. Log: `przeciąganie między
oknami: N elementów (rodzaj R)`, `upuszczono na pulpit (folder|Kosz)`, `upuszczono na Pliki`, `N plików do strefy S (okno W)`.

**Schowek (0.11.0 krok 5, ADR 0052 T8, D5 właściciela: A — `schowek.c`).** Jeden tekst (UTF-8, do 1 MiB), tylko w pamięci
ekranu, czyszczony przy wyłączaniu; w logu tylko liczba bajtów i skąd. Ekran widzi klawisze i wie, które okno ma fokus,
więc kopię (`SCHOWEK_USTAW`) bierze tylko od klienta okna z fokusem i tylko tuż po geście użytkownika w tym oknie
(aplikacja 2 s, strefa 10 s — przycisk „Kopiuj” na stronie po kliknięciu). Aplikacja prosi o tekst `SCHOWEK_DAJ`
(Ctrl+V — robi to szkielet aplikacji). **Strefa nigdy nie pyta:** gdy Ctrl+V idzie do okna sesji, ekran najpierw daje VMM-owi
tekst (`SCHOWEK`), potem klawisz — VMM wstrzymuje klawisze, aż gość potwierdzi, że tekst jest jego zaznaczeniem (najwyżej
0,5 s). Strona nie przeczyta schowka sama. Tekst z innej sesji — na ramce na 3 s „Wklejono z: Bank”. Log: `schowek:
skopiowano N B (z K1 0 | ze strefy S)`, `schowek: Ctrl+V w oknie strefy S — tekst dany (N B, …)`, `schowek: wklejone w oknie W`.

## Ctrl+Alt+Del i ekran zabezpieczeń (0.13.0 krok 6, ADR 0061, decyzja właściciela D8: A)
Delete (i kropkę klawiatury numerycznej) z wciśniętymi Ctrl i Alt rozpoznaje ekran (`zabezpieczenia.c`, przed resztą
`klawisz()` w `wskaznik.c`): nie dostaje go żadne okno — ani aplikacja, ani strefa — tylko powłoka (`KLAWISZ` z Delete do
jej ekranu zabezpieczeń albo pierwszej powierzchni); puszczenie tego Delete nie idzie nigdzie. Pełny ekran strefy się
kończy; strefa z fokusem dostaje puszczenie Ctrl i Alt. Na ekranie hasła przy starcie skrót jest zwykłym klawiszem.
Powłoka pokazuje wtedy powierzchnię `K1_POW_ZABEZPIECZENIA` (tylko powłoka, jedna, poza limitem pamięci klienta): ekran
składa ją nad wszystkim (warstwa 4 — nad pełnym ekranem strefy), resztę ekranu przyciemnia (`zab_zaslona`: ćwierć obrazu
na `#1C1714`), okno strefy nie idzie wtedy na warstwę karty (`warstwa.c`). Póki jest widoczna, dostaje każdy klawisz
(także modyfikatory nie idą do strefy) i każde kliknięcie (`pod_kursorem`), Alt+Tab nie przełącza. Log: „Ctrl+Alt+Del: do
powłoki — ekran zabezpieczeń[ (strefa z fokusem: puszczone Ctrl i Alt)]”.

## Okna w ruchu (ADR 0113)
`animacje.c` rysuje dwa krótkie ruchy nad sceną, którą ekran i tak składa:

| Ruch | Kiedy | Jak |
|---|---|---|
| wejście | nowe okno, okno przywrócone z paska | podnosi się o 14 px i nabiera krycia w 0,22 s; rysowane pasami po 64 wiersze nad kopią tego, co pod nim |
| ślad | okno zamknięte albo zminimalizowane (0,15 s), ekran startu strefy przed jej programem (`OKNO_ZMIANA`, 0,3 s) | ostatni obraz ze sceny znika nad tym, co jest teraz |

Okno stoi od pierwszej chwili na swoim miejscu: kliknięcia i opis ekranu nie znają ruchu. Dopóki coś się rusza, żadne okno nie jest na
warstwie karty. Bez ruchu: gdy test czyta ekran, pod kurtyną, w ciemności, przy wyłączaniu i gdy użytkownik chwyci okno.

## Gładzik (ADR 0115)
`wejscie` mówi, co robią palce, a `gladzik.c` zamienia to na skutek według ustawienia `K1_UST_GLADZIK`: szybkość wskaźnika (osobna od
myszy; `predkosc.h`), czy stuknięcie klika, czy treść idzie za palcami, czy przewijanie ma rozpęd i czy działają trzy palce.

- **Rozpęd** (`rozped.c`, czysty): po puszczeniu palców okno dostaje co ok. 8 ms coraz mniejsze `PRZEWIN`, aż do zatrzymania (prędkość
  spada do 1/e w 0,35 s). Kończy go dotknięcie płyty, klawisz, przycisk, kółko i to, że pod kursorem jest już inne okno.
- **Szczypanie** idzie do okna, nad którym się zaczęło; ramka okna strefy go nie dostaje.
- **Trzy palce** — tylko do powłoki (`GEST`).

Ustawienie stoi w obiekcie `K1_OB_USTAWIENIA_RESZTA` („K1R1”: po jednym miejscu na ustawienie, 0 = domyślne — w tym `K1_UST_POWIADOMIENIA`, `K1_UST_POWIAD_STREFY` i `K1_UST_STREFA_CZASU`, gdzie 0 oznacza Warszawę), którego starsza K1 nie czyta.
Magazyn bez tego obiektu pochodzi z K1 sprzed 0.30.0, gdzie jedna szybkość była dla myszy i gładzika. Gładzik bierze z niego szybkość myszy.

## Kurtyna (ADR 0110)
`kurtyna.c` trzyma nad pulpitem tapetę pod nocnym cieniem, dopóki nikt nie podał hasła: przy starcie, gdy magazyn jest zablokowany, i nad
działającą sesją po śnie (`BLOKADA`). Tapeta jest losowa z pięciu wbudowanych i za każdym razem inna niż poprzednia; jaśniejsze mają głębszy
cień (`k1_tlo_hasla`). Trzy warstwy mają własną siłę 0…256, zmienianą w czasie:

| Warstwa | Ruch |
|---|---|
| kurtyna | po haśle przy starcie czeka na pulpit (warstwa ikon i oba paski, najdalej 8 s) i odsłania go w 0,45 s; po blokadzie odchodzi od razu |
| panel ekranu hasła (powierzchnia roli `LOGOWANIE`) | podnosi się o 14 px w 0,35 s; po haśle jego ostatni obraz gaśnie w 0,2 s |
| ciemność (nad wszystkim) | start z hasłem wychodzi z czerni; sen w nią wchodzi |

- **Zasłonięte znaczy niedostępne:** póki sesja jest zablokowana, ekran nie składa pulpitu, opis ekranu nie zna okien, a klawisze i kliknięcia dostaje tylko
  ekran hasła — bez niego nikt. Strefy mają wtedy `WIDOCZNOSC` „zasłonięte” i nie rysują klatek.
- W spoczynku nic się nie rysuje. Z opisem ekranu (`K1_UST_OPIS`) każda zmiana jest natychmiastowa, więc zrzuty testów są powtarzalne.
- Log: „kurtyna: magazyn czeka na hasło (tapeta N)”, „kurtyna: pulpit gotowy po X s — odsłaniam”, „sesja zablokowana (tapeta N)”, „sesja odblokowana”.

## Uśpienie (ADR 0109)
`sen_ekran.c`: po `SEN` a = 1 obraz ciemnieje w 0,25 s, potem ekran wyłącza wyświetlacz (`SETCRTC` bez bufora) i odpowiada `SEN_EKRAN` a = 1. Dopóki
jest zgaszony, nic się nie składa, a klawisze nie idą do nikogo: ten, którym obudzono komputer, nie wpisze się w hasło. `SEN` a = 0 przywraca ten sam tryb
i rozjaśnia obraz w 0,4 s. Klawisze uśpienia i zasilania z klawiatury ekran oddaje nadzorcy (`SEN_EKRAN` a = 2), nigdy oknu.

**Obraz jest dopiero wtedy, gdy karta pokazała klatkę** (`sen_obraz.c`, czyste reguły). Karta po śnie potrafi odmówić trybu albo przyjąć go i zgubić
zdarzenie pierwszej klatki; ekran czekałby na nie bez końca, z czernią na wyświetlaczu. Odmowa → ponownie po 0,5 s (od trzeciej próby także z niższym
odświeżaniem), brak klatki przez 3 s → wyświetlacz wyłączony i włączony od początku, po 15 s → ekran kończy pracę i nadzorca uruchamia nowy. Zdarzenie klatki
sprzed włączenia nie liczy się (`flip_dane`). Log: „ekran włączony (tryb …)”, „obraz wrócił po X s (próba N)”.
`SEN` a = 0, b = 1 włącza od początku także wyświetlacz, który już świeci — tylko własny ekran laptopa (eDP, LVDS, DSI): włączony pod zamkniętą pokrywą
może po jej otwarciu zostać ciemny.

| Komunikat | Kierunek | Znaczenie |
|---|---|---|
| `SEN` | nadzorca → ekran (kanał sterujący) | a = 1 zgaś obraz i wyświetlacz, 0 włącz znowu; przy a = 0: b = 1 własny ekran laptopa od początku, nawet gdy świeci |
| `SEN_EKRAN` | ekran → nadzorca (kanał sterujący) | a = `K1_SEN_EKRAN_ZGASZONY` (odpowiedź na a = 1), `K1_SEN_EKRAN_OBRAZ` (odpowiedź na a = 0: karta pokazała klatkę), `K1_SEN_EKRAN_KLAWISZ` (ktoś nacisnął klawisz uśpienia), `K1_SEN_EKRAN_DOTYK` (klawisz albo przycisk myszy przy zgaszonym ekranie, najwyżej 2 na sekundę, i pierwszy po pobudce — nigdy który) |
| `BLOKADA` | nadzorca → ekran (kanał sterujący) | a = 1 sesja zablokowana: tylko ekran hasła, 0 otwarta; ta sama wiadomość od skarbca do nadzorcy (a = 0): hasło dobre |

## Pigułka głośności (0.12.0 krok 2, decyzja właściciela D4: A)
Klawisze głośności (`KEY_VOLUMEUP`, `KEY_VOLUMEDOWN`, `KEY_MUTE`) i klawisz mikrofonu (`KEY_MICMUTE`, X230 — bez skutku,
póki K1 nie ma mikrofonu) ekran daje **tylko powłoce** (`wskaznik.c`, jak Alt+Tab) — nigdy oknu z fokusem, także oknu
strefy. Powłoka zmienia głośność K1 (usługa dźwięku) i wysyła `GLOSNOSC_POKAZ`; ekran rysuje wtedy na 1,5 s pigułkę
300 × 44 u góry, na środku (16 px pod górnym paskiem; przy pełnym ekranie — 16 px od krawędzi): głośnik stanu, suwak
(`k1_suwak`, ten sam co w okienku „Dźwięk”), procenty; bez karty — „Brak karty dźwiękowej”. Rysuje ją ekran, nie gui: jest
nad każdym oknem i panelem, także nad pełnym ekranem przeglądarki (pod nim są panele gui), i strefa jej nie zasłoni (przy
pigułce okno strefy nie idzie na warstwę karty — `warstwa.c`). Opis ekranu: panel „Pigułka głośności” z elementem
„Głośność” (`K1_EL_ZMIENNE`, wybrany = wyciszone). Log: „pigułka głośności: P%[, wyciszone | (brak karty)]”.

## Jasność ekranu (0.23.0, ADR 0092)
Podświetlenie ekranu należy do ekranu, jak obraz. Nadzorca przy starcie ekranu wybiera podświetlenie (`class/backlight`:
najpierw „firmware” — ACPI, potem „platform”, potem „raw” — karta; przy remisie mniejsza nazwa; czysta reguła
`k1_podsw_lepszy`, `src/wspolne/k1_jasnosc.c`), otwiera jego plik `brightness` do zapisu (sysfs jest dla wszystkich tylko do
odczytu — nadzorca ma zapisywalną kopię samego montowania, bez katalogu; `src/nadzorca/jasnosc.c`) i daje
go ekranowi komunikatem `PODSWIETLENIE`. Ekran (`jasnosc.c`) trzyma jasność jako ustawienie `K1_UST_JASNOSC` (5…100 %;
najniżej 5 % — nigdy ciemny ekran) i rozsyła je wszystkim; nie zapisuje jej (ekran startuje z jasnością od firmware). Zmieniają
ją: Ustawienia → Ekran (suwak), okienko „Jasność” powłoki (słońce na górnym pasku) — oba `USTAW` — i **klawisze jasności**
(`KEY_BRIGHTNESSUP`/`DOWN`, `wskaznik.c`): krok do następnych 10 %, nigdy do okna z fokusem; po klawiszu ekran pokazuje na
1,5 s pigułkę jak przy głośności, ze słońcem (`glosnosc.c`; opis ekranu: „Pigułka jasności” z elementem „Jasność”). Jądro przy
klawiszach samo jasności nie zmienia (`video.brightness_switch_enabled=0`, `docs/komponenty/jadro.md`). Logi: „jasność:
podświetlenie (N poziomów), teraz P %”, „jasność: P %”, „pigułka jasności: P%”. Test: `scripts/test-jasnosc.sh` (dysk-znak
„k1-test-opis-jasnosc” — nadzorca daje wtedy ekranowi memfd zamiast podświetlenia, którego QEMU nie ma).

## Głośnik na pasku sesji (0.12.0 krok 3, decyzja właściciela D6: A)
Póki sesja przeglądarki gra (powłoka mówi `STREFA_DZWIEK` — wie od usługi dźwięku, nigdy od strefy), na pasku jej okna
zaraz po nazwie sesji (i znaku szybkiej grafiki) stoi mały głośnik 30 × 24; wyciszona — głośnik z × na akcencie
(`strefy_dzwiek.c`). Kliknięcie → `STREFA_WYCISZ` do powłoki: sesję wycisza usługa dźwięku, nie strefa. Pasek rysuje
ekran poza obrazem strefy — strona go nie zasłoni ani nie podrobi (RYZYKA R26, R108). Opis ekranu: przycisk „Wycisz
sesję” okna strefy (wybrany = wyciszona). Log: „strefa N: gra / gra, wyciszona / nie gra”, „strefa N: głośnik na pasku —
wycisz / znów gra”.

**Znak mikrofonu na pasku sesji** (0.13.5 krok 2, ADR 0065, D2: A): póki sesja słucha mikrofonu (`STREFA_DZWIEK` d — powłoka
wie od usługi dźwięku), za głośnikiem stoi terakotowa pigułka 30 × 24 z mikrofonem (biały); jej mikrofon wyciszony —
pigułka w kolorze pola okna, mikrofon przekreślony. Kliknięcie → `STREFA_WYCISZ` b = 1: mikrofon tej sesji wycisza usługa
dźwięku (gość dostaje ciszę). Strona go nie ukryje ani nie podrobi (pasek K1). Opis ekranu: „Wycisz mikrofon sesji”
(wybrany = wyciszony). Log: „strefa N: mikrofon słucha / słucha, wyciszony / nie słucha”, „strefa N: mikrofon na pasku —
wycisz / znów słychać”.

## Przycisk „Pliki” na pasku okna strefy (ADR 0104 pkt 6, szkic A)
Na środku paska każdego okna strefy, która może zapisywać pliki (`k1_strefa_z_plikami`), stoi pigułka 28 px z ikoną folderu
(`strefy_pliki.c`). Mówi jedno z trzech: „Pliki”; „Zapisano w Plikach” z zielonym ptaszkiem przez 3 s po zapisie; „1 plik do
zapisania”, gdy coś jest tylko w programie. Rysuje ją ekran poza obrazem strefy: strona ani program jej nie zasłonią ani nie podrobią,
a jedyne, na co mają wpływ, to liczba plików. Kliknięcie → `STREFA_PLIKI_KLIK`, panel otwiera powłoka (`gui.md`). Tytuł okna kończy
się przed przyciskiem; w oknie za wąskim na oba przycisk zostaje, a skraca się tytuł. W pełnym ekranie paska nie ma.
Opis ekranu: przycisk „Pliki” okna strefy (wybrany = panel otwarty albo coś do zapisania), przez 3 s po zapisie „Zapisano
w Plikach”.

## Ekran wyłączania (0.10.7 krok 6, T7; decyzja właściciela D7: szkic B „Kropki”)
Nadzorca, gdy przyjmie `WYLACZ` (wyłączanie albo ponowne uruchamianie; zablokowanie nie), wysyła ekranowi `WYLACZANIE`
na kanale sterującym — tylko on może (sprawdzane pole po polu, kierunek „sterowanie”, UID 0; od klienta ekranu odrzucone:
test w systemie „NEGATYWNY 0.10.7”). Od tej chwili do końca `wylaczanie.c` rysuje nad wszystkim — nad oknami, także oknem
strefy, i bez kursora — `k1_wylaczanie` (`src/przybornik/k1_wylaczanie.c`): tło okna K1 na cały ekran, trzy kropki w
kolorze akcentu po kolei rozjaśniane (obieg 1,5 s, 15 klatek na sekundę z zegara ekranu) i „Wyłączanie” albo „Ponowne
uruchamianie” (Plex Serif 24). Wejście nie trafia już do okien. Log „ekran wyłączania: …”. W opisie ekranu dla testów —
panel o tej nazwie; przy kliencie testowym kropki stoją (T8). Nadzorca oddaje sprawę do init dopiero, gdy strefy się
zamkną i ekran był widoczny co najmniej jeden obieg kropek (1,5 s; 0.10.9 — zgłoszenie właściciela z 2026-11-19: na X230
bez otwartej strefy K1 wyłączał się, zanim ekran go narysował; `test-m4`). Ekran kończy się razem z nadzorcą (init); ostatnią klatkę
do wyłączenia zasilania zostawia albo czyści sterownik grafiki (do sprawdzenia na sprzęcie). Wygląd pilnuje
`test-wzorce` na hoście (`podglad_wylaczania`: ta sama funkcja, wzorce `wylaczanie-jasny`, `wylaczanie-ciemny`).

## Doręczanie (0.8.5 krok 1)
Ekran nigdy nie czeka na klienta. Gdy kanał aplikacji jest pełny (aplikacja akurat długo liczy), to, co ekran
do niej wysyła, czeka w ekranie (`zalegle.c`, do 64 komunikatów na klienta) i idzie, gdy kanał znów przyjmuje
(`poll` z `POLLOUT` tylko dla klientów z zaległymi), w tej samej kolejności. Zasady:
- `RAMKA` czeka najwyżej raz na powierzchnię (druga mówiłaby to samo) i **nigdy nie przepada** — bez niej okno
  już nigdy by się nie odświeżyło;
- ruch wskaźnika zastępuje ruch tuż przed nim (liczy się ostatnie położenie), `USTAWIENIE` — wcześniejsze o tym
  samym kluczu; `PRZEWIN` tuż po `PRZEWIN` tej samej powierzchni i z tego samego źródła **dodaje się** (0.10.0 krok 4:
  ostatnie położenie, suma do `K1_PRZEWIN_MAKS`), a przy pełnej kolejce przepada jak wciśnięcie; ze zmian skali szczypania
  czeka tylko ostatnia, jego początek i koniec idą zawsze;
- wciśnięcia i puszczenia przycisków, klawisze, `FOKUS`, `ZAMKNIJ` — w kolejności nadania;
- klient, który w ogóle nie odbiera (kolejka pełna): najpierw przepadają najstarsze ruchy i powtórzenia klawisza,
  potem wciśnięcia; `PUSZCZENIE` i puszczony klawisz — dopiero gdy nic innego nie zostało. Log: „klient … nie
  odbiera: porzucono n ruchów i klawiszy, m innych” (liczby, bez kodów klawiszy, ≤ 2 wiersze/s).

Ile mieści sam kanał: kanały to pary gniazd `SOCK_SEQPACKET` (`socketpair`). Limit
`net.unix.max_dgram_qlen` (domyślnie 10) **nie dotyczy** pary połączonych gniazd — `unix_dgram_sendmsg`
w `net/unix/af_unix.c` (jądro 6.18) sprawdza pełną kolejkę odbiorcy tylko wtedy, gdy odbiorca nie jest połączony
z nadawcą (`unix_peer(other) != sk`). Granicą jest bufor nadawcy (`SO_SNDBUF`, domyślnie `net.core.wmem_default`
= 212 992 B): komunikat 32 B zajmuje w nim ok. 760 B, więc kanał mieści ok. 278 komunikatów (zmierzone:
`socketpair` + `send(MSG_DONTWAIT)` do `EAGAIN`). Przy myszy 125–1000 zdarzeń/s to 0,3–2 s ruchów — dopiero
potem działa kolejka w ekranie.

## Zachowanie
- Scena składana tylko w uszkodzonych prostokątach (do 16, potem prostokąt obejmujący), osobno
  dla każdego z dwóch buforów; kursor programowy odtwarzany ze sceny.
- Nowe okno: na środku z przesunięciem kaskadowym. Fokus (ochrona klawiatury, ADR 0012) dostaje,
  gdy żadne okno nie ma fokusu, okno z fokusem należy do tej samej aplikacji albo to pierwsze okno
  aplikacji połączonej ≤ 10 s temu; inaczej otwiera się tuż pod oknem z fokusem. Kliknięcie okna — fokus
  i wierzch; okno nie wchodzi pod górny pasek, pasek tytułu zostaje w zasięgu.
- Prędkość myszy: 0,5× / 1× / 2× (ustawienie). Bez okna z fokusem strzałki przesuwają kursor o 20 px.
- Zmiana tapety: ponowne liczenie (ok. 2 s w emulacji TCG) i przerysowanie.
- **Obraz bez kopii** (ADR 0051; `strefa_bufor.c`, `warstwa.c`, `strefy_kolor.c`): okno strefy z szybką grafiką pokazuje bufor
  karty przeglądarki (`STREFA_BUFOR`, `STREFA_OBRAZ`). Gdy co najmniej połowę wierszy obrazu widać w jednym kawałku (**pas
  warstwy**, `pas_warstwy.c`: nad pasem nic — okno z cieniem, panel poza marginesem cienia dolnego paska `K1_PANEL_MARGINES`,
  menu, obrys zmiany rozmiaru, „Wyłączanie”; obraz w poziomie cały na ekranie; wiersze poza pasem składa procesor) i karta ma
  nakładkę (kolumna w `K1_RODZINY_KART`, ADR 0080, 0126) — **warstwa karty**: nakładka pokazuje bufor bez kopii,
  kursor na płaszczyźnie kursora, jedno zatwierdzenie atomowe na klatkę ze zdarzeniem wymiany; zmaksymalizowane okno zajmuje
  100 % pasa warstwy, a gdy płaszczyzna główna pulpitu się nie zmieniła, zatwierdzenie wymienia wyłącznie płaszczyznę nakładki
  bez kopiowania bufora głównego (`warstwa_moze_bez_glownej`). Nowy bufor najpierw próbą `TEST_ONLY`, odmowa = składanie.
  Inaczej ekran składa okno z bufora sam, nieprzezroczyście, z `DMA_BUF_IOCTL_SYNC` przed odczytem i po nim. Karta amdgpu — bez
  `DMA_BUF_IOCTL_SYNC`: ekran czeka tylko na koniec rysowania (`poll` na dma-bufie, najwyżej 50 ms) i czyta wiersze oraz próbki
  koloru paska okna ładowaniem strumieniowym (SSE4.1 `MOVNTDQA`, `odczyt.c`). Log: „warstwa karty (<sterownik>): płaszczyzna …”
  przy starcie (albo „niedostępna”), „okno N: obraz strefy z bufora karty …”, „okno N na warstwie karty …”.
  Odmowa zatwierdzenia wyłącza warstwę tylko dla tego bufora (poza `EBUSY`), a całkiem — dopiero po 8 odmowach
  z rzędu (udane zatwierdzenie zeruje licznik); przesunięcie okna sprawdza położenie nakładki od nowa (`TEST_ONLY`).
- Pomiar (0.10.11 krok 1, `pomiar.c`): czas składania sceny, zapisu do bufora karty i wymiany na karcie (od `PAGE_FLIP`
  do `FLIP_COMPLETE`); co 10 s, gdy jest otwarte okno strefy: `pomiar ekranu (10 s, średnio/95%): klatki N, składanie
  A/B ms, zapis do karty …, wymiana na karcie …` (same liczby); od 0.18.1 druga linia — jak okna stref trafiły na ekran:
  `pomiar okien stref (10 s): klatki na warstwie karty N; bufor karty procesorem M razy, czekanie A/B ms, odczyt C/D ms`.

## Zależności
musl (statycznie, w tym libm), jądro: DRM + `bochs` (QEMU), `i915` (karty Intela — od 0.10.9 krok 2, ADR 0049; page flip
jak bochs), `amdgpu` (karty AMD — od 0.14.8 krok 3, ADR 0077; ta sama droga KMS, niesprawdzone na sprzęcie), `vmwgfx` albo
`simpledrm` (firmware). Bez libdrm.

Od 0.10.9 krok 2 (S3) ekran mówi nadzorcy na kanale sterującym (fd 3), że jego obraz jest na ekranie: `EKRAN_OBRAZ`
(a = 1) raz po każdym starcie — po pierwszym zakończonym page flipie (silnik obrazu pokazuje nasze klatki), przy
simpledrm po ustawieniu trybu. Nadzorca dopiero od tej chwili liczy 15 s do potwierdzenia nowej wersji (A/B). Log
„obraz na ekranie — zgłoszony nadzorcy”.

## Wywołania systemowe
`ioctl` (DRM: GET_CAP, MODE_GETRESOURCES/GETCONNECTOR/GETENCODER, CREATE_DUMB, ADDFB, MAP_DUMB,
SETCRTC, PAGE_FLIP, DIRTYFB, RMFB, DESTROY_DUMB, VERSION; od 0.10.11 krok 2: SET_CLIENT_CAP, GETPLANERESOURCES, GETPLANE,
OBJ_GETPROPERTIES, GETPROPERTY, PRIME_FD_TO_HANDLE, ADDFB2, ATOMIC, GEM_CLOSE — i jako jedyne spoza DRM `DMA_BUF_IOCTL_SYNC`; pełna lista, porównywana
z programem przy każdej budowie: `src/nadzorca/ioctle_karty.h`;
`lseek` — rozmiar bufora strefy), `memfd_create` (zapis ustawień, 0.5.6), `mmap` (bufory, powierzchnie — bez `PROT_EXEC`), `munmap`, `fcntl`
(`F_GET_SEALS`), `fstat`, `recvmsg`/`sendmsg`, `read`, `poll`, `close`, `clock_gettime`, `write` (log).

## Obsługa błędów
Brak karty/monitora/trybu → `k1_koniec()` (nadzorca uruchomi ponownie). Zamknięty kanał klienta →
usunięcie jego powierzchni (powłoka dostaje „okno zamknięte”). Zamknięty kanał sterujący → koniec.

## Powierzchnia ataku
Parsery komunikatów 16 B i 32 B (testy + fuzzing), zdarzenia DRM (sprawdzana długość), deskryptory
od klientów (tylko memfd z pieczęciami), piksele klientów (kopiowanie z przycinaniem). Sterownik DRM
w jądrze (ioctl).

## Testy
| Test | Rodzaj |
|---|---|
| `test-m4.sh` (początek): tryb, pierwsza klatka, mysz, strzałki, przycisk — log + zrzuty | funkcjonalny |
| `test-m4.sh`, `test-strefa.sh` (0.13.0 krok 6): Ctrl+Alt+Del — ekran zabezpieczeń nad oknem Ustawień i nad strefą (zrzut przyciemnienia), okno nie dostaje Delete, strefa tylko puszczenie Ctrl i Alt, kliknięcie nie trafia do strefy; Esc — klawisze znów do strefy | funkcjonalny, negatywny |
| `test-strefa.sh` (0.10.11 krok 2): okno strefy z bufora karty (strefa próbna, silnik testowy pośrednika) — kolor na zrzucie, powrót do własnych pikseli; na hoście `test_komunikat` (`STREFA_BUFOR`, `STREFA_OBRAZ` — każde pole poza zakresem) | funkcjonalny, negatywny (IPC) |
| `test-m4.sh`: okna, przeciąganie, fokus, minimalizacja, motyw, tapeta — log + zrzuty | funkcjonalny |
| w systemie: drugi proces nie przejmie ekranu (`SET_MASTER` → EBUSY) | negatywny |
| w systemie: złośliwe zdarzenia wejścia i obcy nadawca (`odrzucone 5`) | negatywny (IPC) |
| w systemie: powierzchnia bez memfd / bez pieczęci / zły rozmiar, panel od aplikacji, ekran zabezpieczeń od aplikacji (0.13.0 krok 6), ustawienia od aplikacji, sterowanie cudzym oknem, okno od obcego UID — odrzucone; poprawne przyjęte (RAMKA) | negatywny (IPC) |
| w systemie: klatka, próba w klatce; awaria ekranu → wraca z klientami | negatywny |
| w systemie (0.5.0): późniejsze okno innej aplikacji nie dostaje fokusu; trzecie pełnoekranowe okno klienta odrzucone (limit pamięci) | negatywny |
| host `test_zalegle`: RAMKA raz na powierzchnię, scalanie ruchów i ustawień, kolejność ważnych, przepełnienie (ruchy i powtórzenia najpierw, RAMKA nigdy) | jednostkowy (ASan/UBSan) |
| w systemie (0.8.5): klient, który nie odbiera, gdy mysz wysyła 1500 ruchów, dostaje potem RAMKA i PUSZCZENIE; inny klient w tym czasie rysuje normalnie | negatywny |
| `test-m4.sh` (0.5.0): zmiana rozdzielczości z Ustawień — nowy tryb, zrzut w nowym rozmiarze, panele na nowych miejscach; od 0.21.0 krok 8 z list rozwijanych: skala automatyczna 100 % (QEMU ok. 100 ppi), „125 %” — pulpit i okno Ustawień od nowa o 1/4 większe (opis ekranu), potem 1024 × 768, na którym 125 % się nie mieści: obowiązuje 100 %, wiersz „125 %” wyszarzony, powrót do „Automatycznie”; przebieg „ponownie” — zapis `K1U5` ze skalą | funkcjonalny, negatywny |
| `test-skala.sh` (0.21.0): ekran 1920×1200 (też 1920×1080 i 1280×800), program testowy prosi o 150 % (125 %, 75 %) — otwarte okno Kalkulatora wymienione w nowym rozmiarze, opis ekranu w pikselach ekranu, klik po nazwach (1 + 2 = 3, „Zamknij”), każda następna aplikacja od razu w skali (zrzuty okien); od kroku 6 też okno strefy próbnej przy 150 % — pierwszy rozmiar, ramka i przyciski paska w skali (piksele zrzutu, położenia z logu), zmiana rozmiaru za róg (zarys i pigułka rozmiaru na zrzucie, gość dostaje nowy rozmiar), maksymalizacja do obszaru roboczego w skali i powrót, zamknięcie; host `test_komunikat` (`skala`: wartości spoza kroków, `K1_UST_SKALA_EKRANU` od klienta), `test_przybornik` (przeliczanie w obie strony przy każdej skali) | funkcjonalny, negatywny (IPC) |
| host `test_pasek_strefy`: pasek okna każdej strefy narysowany kodem ekranu (`strefy.c`, `strefy_pliki.c`, `strefy_dzwiek.c`, `skala.c`) w 75, 100, 125 i 150 %, okno zwykłe i zmaksymalizowane — jeden kolor od brzegu do brzegu, nic ze sceny pod spodem, rysowany kawałkami = całość | jednostkowy (ASan/UBSan) |
| host: `test_komunikat`, `fuzz_komunikat`, `test_zdarzenie`, `fuzz_zdarzenie`, renderer z ASan/UBSan | jednostkowy / fuzzing |
| `test-pobrane.sh` (0.11.0 krok 5): schowek — Notatki → Ctrl+V w oknie strefy (dokładnie ten tekst, klawisz po potwierdzeniu gościa), kopia strefy → Notatki; NEGATYWNE: bez Ctrl+V strefa nic nie dostaje, kopia bez gestu odrzucona; host `test_komunikat` (`SCHOWEK*`), `test_schowek`, `fuzz_schowek` | funkcjonalny, negatywny (IPC) |
| `test-pliki.sh` (0.11.0 krok 4): folder z Plików na pulpit i z pulpitu na listę Plików (przeniesiony), Ctrl + folder na pulpit — odmowa w Plikach; `test-pobrane.sh`: plik z pulpitu na okno strefy próbnej — znak K1, nic do strefy przed puszczeniem, potem `UPUSC_STREFA` w punkcie i kopia bajt w bajt; host `test_komunikat` (`przeciaganie`: każde pole poza zakresem, zły kierunek), `test_przeciaganie` (`K1_PC_STREFA`, Ctrl) | funkcjonalny, negatywny (IPC) |
