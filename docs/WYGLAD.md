# Wygląd K1

Decyzje o wyglądzie podejmuje Conrad3k, opiekun repozytorium i jego właściciel; ten plik zapisuje ustalenia i ich realizację.
Zrzuty z testów: `build/testy/m4-*.png`, `build/testy/<część>-*.png` (artefakt CI `k1-<wersja>-logi`).
Podgląd tapety bez QEMU: `make build/obj/podglad_grafiki && build/obj/podglad_grafiki 1920 1080 -1 -1 0 WARIANT > tlo.ppm`
(PPM → PNG: `python3 -I scripts/ppm-na-png.py tlo.ppm tlo.png`).

## Zasady
- **Styl:** minimalistyczno-ciepły, jak Claude Code i Anthropic; pulpit jak w Windows 11 (pasek na dole, wyśrodkowany). Znak
  „Warstwy” nawiązuje do niezależności i bezpieczeństwa.
- **Zmianę wyglądu zatwierdza właściciel** na obrazach „przed / po”; zatwierdzony wygląd pilnują zrzuty wzorcowe (`testy/wzorce/`,
  `docs/TESTY.md`).
- **Napisy bez opisów i bez półpauz.** Okno nie tłumaczy tego, co użytkownik widzi: sekcje Ustawień mają sam tytuł (Plex Serif
  24), a treść zaczyna się 32 px pod nim (`seg_y()`). Zostają opisy w menu Start i informacje, od których zależą dane albo działanie
  (ostrzeżenie przy haśle, Instalator, Secure Boot, Aktualizacje). Zamiast półpauzy: dwa zdania, przecinek albo dwukropek — pilnuje
  `scripts/sprawdz-czytelnosc.py`. Pełne zdania mają kropkę, nagłówki, przyciski i etykiety nie.
- **Lista sekcji w Ustawieniach** jest prosta: bez grup i nagłówków.
- **Kolor sesji w jednym miejscu,** dyskretnie: nigdy na całym oknie przeglądarki.

## Kierunek
- **Charakter:** spokojny, rzeczowy, lekko ciepły.
- **Świat:** papier i glina — kremowy papier okien, terakota, ciemny brąz wieczoru.
- **Bogate miejsca:** tapeta (warstwy papieru) i tarcza Zegara; reszta interfejsu cicha: neutralne
  tła, włoskowate linie, jeden akcent.
- **Znak rozpoznawczy:** znak „Warstwy” — przycisk Start i nagłówek menu.

## Ekran startowy
Od GRUB-a do pierwszej klatki pulpitu tylko znak K1 i „Kons K1” (Plex Serif, kremowy `#EEEBE5`) na **czarnym** tle — czerń jak ekran
firmware'u przed nim, więc przejście jest gładkie. `narzedzia/ekran_startowy.c` rysuje przy budowie osobny obraz dla każdego z 19 trybów
tabeli `TRYBY` (od 1024×768 do 3840×2400, też 3:2 i 21:9), więc jest ostry na każdym ekranie; znak i napis zajmują zawsze tę samą część
wysokości (88 i 24 px przy 780 liniach). GRUB próbuje trybów po kolei (`grub_poczatek` w `scripts/wspolne.sh`): na komputerze od
największego, w maszynie wirtualnej od 1280×800. Tryb spoza tabeli dostaje obraz 1320×780, rozciągnięty. Jądro zostawia obraz na ekranie
(simpledrm, bez konsoli tekstowej), komunikaty „EFI stub” są wyciszone, kursor GRUB-a jest czarny.

## Znak K1 (od 0.4.2): „Warstwy”
Trzy arkusze papieru leżące jeden na drugim — ta sama myśl co tapeta: warstwy ochrony, każda
osobno. Ćwiartki koła wychodzące z prawego dolnego rogu zaokrąglonego kwadratu, w trzech odcieniach
terakoty (`#B55C3E`, `#D97757`, `#E9A88B`), płasko, bez obrysu i poświaty. Rysowany w kodzie
(`k1_rysuj_znak` w `src/grafika/k1_grafika.c`) w każdym rozmiarze; czytelny od 20 px.

## Tapety
Warstwy długich, pochylonych arkuszy papieru: krawędź każdego schodzi z góry, zakręca i wychodzi
w prawym dolnym rogu; tam, gdzie krawędź jest zwrócona do patrzącego, widać ciepło oświetloną
ściankę i miękki cień na arkuszu niżej; powierzchnie odbijają „niebo” z delikatnymi chmurami. Krawędź jest matowa,
bez jasnej linii.
Liczone w kodzie (`k1_rysuj_tlo`), w połowie rozdzielczości i powiększane, z ditheringiem.
Wybór: **Ustawienia → Wygląd → Tapeta** (miniatury z tego samego kodu).

| Nr | Nazwa | Kolory |
|---|---|---|
| 0 | **Glina** (domyślna) | kolory systemu: terakota i krem na ciemnym brązie |
| 1 | Zmierzch | jak zdjęcie właściciela: fiolet, błękit, róż, złoto |
| 2 | Noc | indygo i morski |
| 3 | Świt | jasna: brzoskwinia i lawenda |
| 4 | Las (0.7.6) | mech i szałwia na ciemnej sośnie, złote krawędzie |

## Pulpit
- **Górny pasek** (32 px, cała szerokość; od 0.11.8 krok 2 szkic A „Spokojny” — decyzja właściciela D3 z 2026-11-25):
  przyciemnienie tapety (czarny 59%) jak dotąd, kremowy tekst IBM Plex Sans 13. Z lewej znak K1 16 px (środek 24 px od
  krawędzi), za nim nazwa aktywnej aplikacji (Medium, od 40 px; albo „Kons K1”). Z prawej: godzina (Medium, krem) i 8 px
  przed nią data lżej („śr. 25 lis”, krem 75%; sekundy — w Ustawieniach); 12 px przed datą **pigułka** (24 px, 4 px od góry,
  zaokrąglenie 12, krem 10%) z ikonami stanu w komórkach — sieć (32 px), bateria tylko na laptopie ([błyskawica przy
  ładowaniu] „73%” + kontur baterii 22×12, zaokrąglenie 3, linia 1,25, kremowe wypełnienie; ≤ 15 % przy rozładowywaniu
  `#D97757`; 8 px z boków), od 0.23.0 słońce jasności (32 px; tylko gdy ekran ma podświetlenie), dźwięk (32 px). Komórka, która coś otwiera, podświetla się pod kursorem i gdy jej okienko jest
  otwarte (krem 16%, pełne zaokrąglenie): dźwięk, jasność i bateria. **Okienka paska** (np. „Dźwięk”, 300×158)
  w stylu paneli (tło motywu, zaokrąglenie 16, cień) stoją 4 px pod paskiem, wyśrodkowane pod swoją ikoną (przy prawej
  krawędzi przesunięte, by zostało 8 px).
- **Okienko „Dźwięk”** (300×158, okienko paska): u góry „Dźwięk” (Medium 15) i z prawej nazwa wyjścia („Głośniki”, drugi kolor tekstu); pod
  spodem okrągły przycisk wyciszenia 36 px (pole motywu z cienką obwódką; wyciszony — wypełniony akcentem, ikona w kolorze
  „na akcencie”), suwak (tor 4 px, część do głośności w akcencie — przy wyciszeniu szara, gałka 16 px biała z cieniem)
  i procenty z prawej (Medium 13); kreska oddzielająca; przycisk „Odtwórz próbę” (cichy, cała szerokość). Bez karty — ikona,
  „Dźwięk” i dwa wiersze tekstu. Niżej „Grają teraz”
  (sesje z kropką koloru i suwakiem). **Ikona głośnika** na pasku: dwie fale od 50 %, jedna poniżej, × przy wyciszeniu
  i 0 %, blada (krem 27%) i przekreślona bez karty (jak sieć bez karty) — `K1_IK_GLOSNIK`, `_CICHO`, `_WYCISZONY`.
  Od 0.12.0 krok 2 w prawym górnym rogu nazwa wyjścia, które gra („Głośniki” / „Słuchawki”); suwak to wspólny `k1_suwak`
  przybornika (okienko, Ustawienia → Dźwięk, pigułka głośności).
- **Grają teraz**: pod kreską okienka „Dźwięk” napis „Grają teraz”
  (Sans 13, tekst drugi), potem wiersz 36 px na sesję: kropka 10 px w kolorze sesji, nazwa (Medium 13), okrągły przycisk
  wyciszenia 24 px (wyciszona — akcent), suwak sesji (`k1_suwak`) i procenty z prawej; „Odtwórz próbę” pod listą. Bez sesji,
  które grają, okienko wygląda jak w kroku 1 (wzorce bez zmian).
- **Głośnik na pasku sesji**: zaraz po nazwie sesji (i znaku
  szybkiej grafiki) 6 px odstępu, pole 30 × 24 z ikoną głośnika 16 px w kolorze ikony paska; pod kursorem tło
  „najechanie”; wyciszona — pole w akcencie (pełne zaokrąglenie), głośnik z × w kolorze „na akcencie”.
- **Pigułka głośności**: rysuje ekran na 1,5 s po klawiszu
  głośności, 300 × 44, zaokrąglenie 22 (pełne), tło motywu (alfa 245), cienka obwódka (tekst 9%), cień; wyśrodkowana,
  16 px pod górnym paskiem (przy pełnym ekranie 16 px od krawędzi). Z lewej głośnik stanu 18 px (16 px od brzegu), od 48 px
  suwak 180 px, z prawej procenty (Medium 13, 18 px od brzegu); wyciszona — suwak szary, procenty bledsze; bez karty —
  głośnik blady, przekreślony, „Brak karty dźwiękowej”.
- **Ustawienia → Dźwięk** (sekcja przed Informacjami, ikona głośnika): pod tytułem „Wyjście” (Sans 13, tekst
  drugi) i nazwa wyjścia (Medium 15) z podpowiedzią obok (tekst trzeci): „Słuchawki przejmują dźwięk same po podłączeniu.”; gdy K1 nie
  używa urządzenia USB, które nie gra jego dźwięku — zdanie o nim (tekst drugi). Niżej okrągły przycisk „Wycisz” 36 px jak
  w okienku, suwak 280 px i procenty (Medium 15); przycisk „Odtwórz próbę” (zwykły, 180 × 36), pod nim mikrofon. Pod tytułem trzy
  zakładki „Głośność | Korektor | Kons Spatial Audio” (450 × 32, jak w Sieci).
- **Korektor**: pod zakładkami przełącznik „Głośniki | Słuchawki” (230 × 32) z „Gra teraz: …” obok (tekst trzeci)
  i „Zeruj” z prawej (zwykły, 84 × 32); niżej gotowe ustawienia jako kafelki 28 px (pełne zaokrąglenie, Medium 13, pole
  z cienką obwódką; wybrane — akcent i tekst „na akcencie”; przy innym położeniu suwaków dodatkowy kafelek „Własne”
  w akcencie), w rzędach co 36 px; pod nimi skala „+12 / 0 dB / −12” (tekst trzeci, linia 0 dB mocniejsza) i dziesięć
  pionowych suwaków (tor 150 px, 4 px; część od 0 dB do gałki w akcencie; gałka jak w `k1_suwak`), nad każdym wartość
  („+6”, „−1,5”; różna od zera — kolor akcentu jako tekst), pod nim pasmo („31” … „16k”).
- **Kons Spatial Audio**: zakładki „Głośność | Korektor | Kons Spatial Audio” (450 × 32); pod nimi
  przełącznik „Głośniki | Słuchawki” (230 × 32) z „Gra teraz: …”; niżej `k1_przelacznik` (36 × 20) i obok „Kons Spatial
  Audio” (Medium 15), pod nim „dźwięk przestrzenny” (Sans 13, tekst drugi); zdanie o wyjściu (Sans 13, tekst trzeci); gotowe
  sceny jako wiersze 32 px co 36 px przez całą szerokość treści (pole, zaokrąglenie 9, cienka obwódka; pod kursorem
  „najechanie”): kółko 6 px (wybrana i włączona — kółko i kropka w akcencie, obwódka wiersza w akcencie), nazwa (Medium 13),
  opis od 128 px (Sans 13, tekst drugi); przy wyłączonym — nazwy i opisy bledsze, wybrana tylko z bladą obwódką akcentu.
- **Scena Kons Spatial Audio** („Własna” — D6: A): zakładka jak wyżej, u góry przełącznik „Głośniki | Słuchawki” (230 × 32)
  i obok (od +252 px) `k1_przelacznik` z „Kons Spatial Audio” (Medium 15) i „dźwięk przestrzenny” (Sans 13, tekst drugi).
  Z lewej scena: koło 124 px (pole, cienka obwódka), trzy bledsze pierścienie odległości, krzyż kierunków, „przód” u góry
  i „tył” u dołu (Sans 13, tekst trzeci); głowa — koło 19 px w kolorze tła z obwódką 1,5 px (tekst drugi), nos „^” do przodu,
  uszy 7 × 14; pasmo z kierunkiem — łuk szerokości 3 px (wybrane 4 px) w kolorze pasma (alfa 140, wybrane 220), na końcach
  uchwyty 4 px (pole z obwódką koloru), punkt 7 px w kolorze pasma; wybrane — obwódka 2 px w kolorze tekstu, pod kursorem —
  bladą obwódką koloru, grające („Posłuchaj”) — poświata 15 px; pasma w tym samym miejscu na osobnych torach co 12 px. Bas —
  pierścień 3 px wokół głowy. Wyłączona — wszystko w 40 % krycia; na głośnikach tylna połowa przykryta tłem (alfa 150)
  z napisem „na głośnikach tył gra z przodu”. **Kolory pasm** (nowe, kolumna `K1_PRZ_PASMA`): Bas — brąz `#9A5B3F`,
  Niski środek — miód `#C7923A`, Środek — morska zieleń `#4F8C78`, Góra — łupek jasny `#5A78B0`. Z prawej (od +266 px,
  214 px): kafelki scen 103 × 30 w dwóch kolumnach (pełne zaokrąglenie, Medium 13; wybrana i włączona — akcent, wyłączona —
  obwódka akcentu 1,5 px, „Własna” bez Własnej — tekst trzeci), „Pasma” (Sans 13, tekst drugi) i cztery wiersze 24 px
  (kropka 5 px, nazwa, kierunek z prawej; wybrany na tle „zaznaczenie”), przycisk „Posłuchaj” 214 × 36 (zwykły). Pod sceną
  wybrane pasmo: kropka, nazwa (Medium 13) i zakres (tekst trzeci), niżej miejsce słowami (tekst drugi).
- **Wiersz „Kons Spatial Audio” okienka „Dźwięk”**: pod
  wierszem „Korektor” drugi wiersz 36 px: z lewej `k1_przelacznik`, obok „Kons Spatial Audio” (Sans 13, tekst drugi),
  z prawej nazwa sceny (Medium 13; wyłączona — „Wyłączony”) i strzałka „›”; okienko ma 300 × 238.
- **Wiersz „Korektor” okienka „Dźwięk”**:
  pod kreską wiersz 36 px (zaokrąglenie 9; pod kursorem tło „najechanie”): z lewej „Korektor” (Sans 13, tekst drugi),
  z prawej nazwa ustawienia wyjścia, które gra (Medium 13) i strzałka „›” (kreski 1,5 px, tekst drugi); okienko ma
  300 × 202.
- **Okienko jasności** (0.23.0, ADR 0092; 300×100, okienko paska): w wierszu tytułu „Jasność” (Medium) i z prawej „Ekran”
  (mała, tekst drugi); pod nim słońce 22 px w kolorze tekstu (`K1_IK_JASNOSC`: krążek r 3,8 i 8 promieni, linia ikon), suwak
  jak w okienku „Dźwięk” i procent „60 %” (mała, Medium) przy prawej krawędzi. Ten sam układ ma blok „Jasność” w Ustawieniach
  → Ekran (pod „Skalą”) z podpowiedzią „Także klawiszami jasności i z ikony słońca na górnym pasku.”. **Pigułka jasności** —
  pigułka głośności ze słońcem zamiast głośnika.
- **Okienko baterii** (272×202, okienko paska): z lewej u góry
  procent IBM Plex Serif 24 („73 %”), z prawej symbol baterii 30×16 (zaokrąglenie 4, linia 1,5) w kolorze tekstu motywu,
  wypełnienie jak procent (≤ 15 % przy rozładowywaniu — terakota); pod procentem stan (Sans 13, tekst drugi: „Ładowanie”,
  „Na baterii”…); kreska; dwa wiersze — etykieta z lewej (Sans 13, tekst drugi), wartość z prawej (Medium 13): „Zostało” /
  „Do pełna” „ok. 3 h 20 min” (bez ładowania i rozładowywania: „Zasilacz” „podłączony”), „Pobór mocy” „9,4 W”; kreska;
  przycisk „Ustawienia baterii” (cichy, przez całą szerokość, 36 px).
- **Ekran hasła (0.5.7)** — wybrany szkic B „Zegar” (2026-11-07): tapeta (w szkicu Zmierzch) lekko
  przyciemniona (czarny 27%), w lewym górnym rogu znak K1 22 px + „Kons K1”, z lewej na wysokości
  połowy ekranu zegar Plex Serif Light 64 i data (Serif 24), na dole pośrodku przezroczyste pole hasła
  w kształcie pigułki 340×48 (krem 18% + obrys krem 47%) z kropkami i okrągłym przyciskiem ze strzałką
  w kolorze akcentu, nad nim „Hasło”, pod nim „Enter: odblokuj · zapomniane hasło = nowe konto”;
  w prawym dolnym rogu bateria, „Uśpij” (półksiężyc) i wyłączanie. Tło i ruch — „Kurtyna” niżej.
- **Kurtyna ekranu hasła** (ADR 0110): tapeta losowa z pięciu wbudowanych, za każdym
  razem inna, pod nocnym cieniem (jaśniejsze tapety pod głębszym). Start wychodzi z czerni w 0,4 s, a panel z zegarem i hasłem
  podnosi się o 14 px w 0,35 s. Po haśle panel znika w 0,2 s, a kurtyna odsłania pulpit w 0,45 s — dopiero gdy ten jest cały. Ruch
  szybki na początku, miękki na końcu; nic nie skacze ani nie odbija.
- **Uśpienie:** obraz ściemnia się w 0,25 s, po pobudce wraca z ciemności w 0,4 s.
- **Ustawienia → Bateria** (0.5.5): „73 %” (Plex Serif 24) + stan; wykres jak w Zasobach (pole 8 px,
  linia akcentu 2 px, wypełnienie akcentu 14 %, linia 50 %), pod nim pasek 3 px (tekst2) = zasilacz,
  oś: godzina startu … „teraz”. To zakładka „Stan”; obok „Zasilanie” (`k1_segment` 260 × 32, jak w Sieci).
- **Ustawienia → Bateria → Zasilanie** (0.25.12, #123: „taki sam sposób, jak Skalę w zakładce Ekran”; bez baterii cała
  sekcja „Zasilanie” z ikoną wyłącznika): bloki jak w Ekranie — podpis (Sans 13, tekst drugi), lista rozwijana 340 px,
  pod nią dwie linie podpowiedzi (tekst trzeci). Pod blokami karty graficzne, dwie linie na kartę co 40 px: nazwa (Sans 15)
  i co robi (Sans 13, tekst drugi): „Działa: pokazuje ekran”, „Śpi i nie bierze prądu”.
- **Dolny pasek** (unosi się 4 px nad krawędzią — decyzja właściciela 2026-12-20, #116, zaokrąglenie 16, tło okien 94%, włoskowaty obrys,
  miękki cień rzucany 4 px w dół, tylko poza panelem — od 0.5.0 bez „podstawy” pod paskiem): Start (znak K1 „Warstwy”), separator, ikony aplikacji 24 px w polach 44 px. Uruchomiona —
  kropka pod ikoną, aktywna — kreska 16×3 w kolorze akcentu.
- **Menu Start** (496 px — tyle, ile potrzebują cztery przyciski stopki po polsku i po angielsku; decyzje właściciela D1: A, D2: A
  z 2026-11-25 i prośba z 2026-12-23): znak + „Kons K1” (Plex
  Serif 24) i wersja; lista aplikacji o stałej wysokości — 7 wierszy po 56 px (ikona, nazwa, opis; na niskim ekranie
  mniej, najmniej 3: menu zawsze mieści się między paskami z odstępem 8 px); aplikacje, które się nie mieszczą, chowają się
  za górną krawędzią listy — po otwarciu widać koniec listy (najbliżej przycisku Start), kółko „od siebie” albo dwa palce
  przewijają w górę (ząbek kółka = jeden wiersz, palce płynnie); przy krawędzi, za którą coś jest, wiersze miękko
  zanikają do tła panelu (pas 32 px); z prawej cienki pasek przewijania (3 px, kolor `tekst3`, mocniejszy pod kursorem
  i przy przeciąganiu — można go chwycić). Stopka, od prawej: „Wyłącz”, „Uruchom ponownie”, „Uśpij” (gdy
  komputer umie spać), „Zablokuj” (tylko z hasłem).
- **Ekran zabezpieczeń:** wiersze co 64 px; gdy są wszystkie sześć („Zablokuj — okna zostają”, „Wyloguj — zamyka okna”,
  „Hasło”, „Uśpij”, „Uruchom ponownie”, „Wyłącz”), co 56 px i o tyle niższe.
- **Okna w ruchu** (ADR 0113): okno wchodzi z 14 px niżej i nabiera krycia w 0,22 s, zamykane i minimalizowane znika
  w 0,15 s, ekran startu przechodzi w okno programu w 0,3 s. Zawsze „szybko na początku, potem osiada”.
- **Okna:** zaokrąglenie 12, pasek tytułu 44 px w kolorze okna (tytuł Plex Sans Medium 15,
  przyciski minimalizuj i zamknij po prawej), włoskowaty obrys, miękki cień rzucany przez ekran
  (mocniejszy dla aktywnego okna).

## Pulpit z ikonami
- **Siatka:** komórki 84×92 od (16, 48), kolumnami z góry na dół; dół ekranu (100 px) zostaje dla paska.
- **Ikona:** kafelek 52×52 (zaokrąglenie 14) w kolorze tła okien (motyw: `#FAF9F6` / `#262523`, krycie
  96%), włoskowaty obrys, miękki cień 3 px w dół; ikona liniowa 28 px w kolorze tekstu. Pod kafelkiem
  nazwa — Plex Sans Medium 13, kremowa, na miękkiej ciemnej pigułce (czarny ok. 35 %, zaokrąglenie 6, 19 px wysokości,
  6 px z boków, zawsze w komórce) — czytelna na każdej tapecie w obu motywach.
- **Zaznaczenie i najechanie:** prostokąt komórki z zaokrągleniem 10 — jasny motyw: krem 18% (zaznaczona)
  / 9% (najechana), ciemny motyw: noc 43% / 24%; zaznaczona ma kremowy obrys 1,25 px.
- **Menu kontekstowe:** 232 px, zaokrąglenie 12, tło okien 98%, włoskowaty obrys, cień 6 px w dół;
  wiersze 36 px, tekst Plex Sans 15 (pierwszy — „Otwórz” albo nazwa aplikacji — Medium), kreska między
  grupami; najechanie jak w menu Start; „Zamknij okno” w kolorze akcentu. Na pulpicie i w menu Start
  otwiera się przy wskaźniku, na pasku — nad paskiem.
- **Menu pliku:** ten sam wygląd na pulpicie i w Plikach
  (w Plikach rysowane w oknie) — `k1_menu` w przyborniku. „Otwórz” Medium; „Otwórz za pomocą” z „›” (dwie kreski
  1,5 px) przy prawej krawędzi — podmenu 280 px obok (po prawej, bez miejsca — po lewej, nachodzi 4 px), rozwija się
  po najechaniu albo kliknięciu, wiersz-rodzic zostaje podświetlony; aplikacja, która otwiera typ teraz — ✓ w kolorze
  akcentu przed nazwą; „Zawsze otwieraj tą aplikacją” z polem 16 px (zaznaczone: wypełnione akcentem z ✓). Wiersz
  wyszarzony (`tekst3`) z powodem pod spodem (Plex Sans 13, zawijany). Komunikat przy ikonie (typ bez aplikacji):
  panel 280 px — typ (Medium 15), zdanie (Plex Sans 13, `tekst2`, zawijane), kreska, „Pokaż w Plikach”.
- **Przeciąganie:** w Plikach przy kursorze **karteczka** — tło `pole`
  z kryciem 84 %, zaokrąglenie 10, włoskowaty obrys, cień 4 px w dół; ikona 18 px na kwadracie 26 px (`najechanie`),
  nazwa Plex Sans Medium 13 (najwyżej 240 px), przy więcej niż jednym elemencie **liczba** w kółku 22 px w kolorze
  akcentu na prawym górnym rogu. Pod nią **znak** — pigułka 24 px: białe kółko z symbolem i tekst Medium 13 na tle
  ciemnym `#1F1E1C` (przenieś: →), zielonym `#2F6B4F` (kopiuj — import: +) albo ciemnoczerwonym `#7A2E1C` (nie można: ⦸) —
  te trzy kolory poza motywem, te same w obu motywach (znak leży na liście albo na tapecie). Cel: obrys 1,5 px i tło
  w kolorze akcentu (krycie 13 %) na wierszu albo miejscu z lewej; przeciągane wiersze przygaszone (krycie 43 %).
  Zaznaczenie wielu: tło `zaznaczenie` i pionowa kreska 3 px w kolorze akcentu. Na pulpicie: komórka celu z kremowym
  obrysem 2 px i kremowym tłem 27 %, przy kursorze kafelek pliku z kryciem 70 % i ten sam znak. **Między oknami:** ten sam znak — nad pulpitem (pliki z Plików) rysuje go pulpit, nad Plikami (plik z pulpitu) Pliki z karteczką,
  nad oknem sesji przeglądarki ekran: zielony „Kopia do sesji „Ogólna”” (albo czerwony z powodem), nad oknem aplikacji K1 ciemny „Otwórz w oknie „Podgląd””, 16 px w prawo i 24 px
  w dół od czubka kursora; z Ctrl „Kopiuj do „…”” (zielony).
- **Schowek:** zaznaczenie w Notatkach — tło `zaznaczenie` pod zaznaczonym tekstem (wiersz po wierszu,
  przy końcu wiersza 6 px na znak nowego wiersza); tekst wklejony w oknie sesji z innej sesji — na pasku tytułu ramki
  przez 3 s dopisek „· Wklejono z: Bank” (ten sam krój i kolor co tytuł).
- **Okienko pytania:** panel menu (`k1_menu`) 300 px przy miejscu upuszczenia: pytanie Plex Sans Medium 15
  (zawijane, wiersz 21 px), pod nim zdanie Plex Sans 13 (`tekst2`), kreska, wiersze odpowiedzi — pierwszy Medium
  („Przenieś do Kosza”, „Zachowaj oba”, „OK”), „Anuluj” zwykły.
- **„Jeszcze n”:** kafelek jak ikona, ale z kryciem 55 %, w środku „+12” Plex Sans Medium 15.
- **Dolny pasek:** szerokość według liczby aplikacji, wyśrodkowany; przypięte, kreska, uruchomione spoza
  paska.

## Pliki i Kosz (0.8.0, ADR 0029)
- Okno Plików jak Eksplorator w Windows 11, w stylu K1: z lewej miejsca (stałe
  foldery z ikonami liniowymi, kreska, Kosz), nad listą przycisk „w górę” i ścieżka „Dokumenty › Projekt”, pod nią
  przyciski miejsca (zwykłe, z obrysem; „Tak, usuń” w kolorze akcentu), lista wierszami po 32 px (ikona folderu
  w kolorze akcentu, plików — szara), z prawej szczegóły na polu w kolorze `pole` motywu. Zmiana nazwy: pole z obrysem
  w kolorze akcentu, zaznaczona nazwa podświetlona akcentem.
- **Tylko to, czego można teraz użyć**: stale widać tylko „Nowy folder”
  (w Koszu „Opróżnij Kosz”, na pendrivie „Importuj wszystkie”); „Otwórz”, „Zmień nazwę”, „Usuń” („Przywróć”, „Usuń na
  zawsze”; „Importuj”) pojawiają się po zaznaczeniu, za stałymi, więc stałe się nie przesuwają (tabela `PRZYCISKI`
  w `przyciski.c`, kolumna „zawsze”). Szczegóły z prawej tylko przy zaznaczeniu; bez niego lista zajmuje całą szerokość.
  Napisy w szczegółach zawijane, nigdy ucięte (`k1_zawin` z przybornika; nazwa pod miniaturą zdjęcia — jedna linia, bo
  tuż pod nią jest „Ustaw jako tapetę”). Pusty folder: znak „Warstwy” w odcieniach szarości (64 px, `tekst3` i jego dwa
  rozjaśnienia ku tłu), pod nim „Ten folder jest pusty” (`tekst2`) i przycisk „Nowy folder”, na środku listy; pusty Kosz
  i pusty folder na pendrivie — to samo bez przycisku.
- Pendrive'y pod Koszem: ikona nośnika, nazwa z pendrive'a, z prawej ikona „Wysuń” (trójkąt nad kreską, 16 px, `tekst2`; w trakcie zapisu
  przygaszona). NTFS i FAT12 mają przy ścieżce dopisek „NTFS, tylko do odczytu”.
- Kosz na pulpicie: kafelek jak aplikacje; pusty — kosz z dwoma żebrami, pełny — z kulką papieru w środku.
- Pliki na pulpicie: kafelek z ikoną typu (folder, tekst, obraz, inny plik), nazwa ucięta „…”, gdy za długa.

## Podgląd (ADR 0037)
- Okno 960 × 640, ramka (pasek tytułu) w kolorach motywu; pod nią całe okno to ciemny obszar zdjęcia (`#1c1b19`,
  dolne rogi zaokrąglone jak okno), zdjęcie wyśrodkowane, dopasowane do okna, nigdy powiększone ponad 100 %.
- Pływający pasek na dole, wyśrodkowany, 16 px nad krawędzią: „pigułka” 44 px (promień 22, `#1f1e1c`, krycie 215):
  ‹ w kółku, „3 z 27”, › w kółku, cienka kreska, − i + w kółkach (przybliżenie, animacja 0,18 s: najpierw szybko,
  potem wolniej), cienka kreska, potem przyciski-napisy „Otwórz…”, „Obróć”, „Ustaw jako tapetę”
  (białe, Plex Sans Medium 13) i „Do Kosza” (jasna terakota). Najechany — jaśniejsze tło; niedostępny — przygaszony.
- Etykieta w lewym górnym rogu zdjęcia (pigułka 26 px, krycie 200): „nazwa · 4000 × 2667 · 2,4 MB · data ·
  pochodzenie”, ucięta „…”, gdy za długa. Komunikat (np. „Tapeta ustawiona.”) — taka sama etykieta nad paskiem.
- Bez zdjęcia / błąd / wczytywanie: ikona obrazu 48 px i jedno zdanie na środku ciemnego obszaru.

## Muzyka (0.17.5, ADR 0084)
- Okno 960 × 640 w kolorach motywu. Na górze „Biblioteka” (Plex Serif, tytuł) i obok podsumowanie („12 utworów ·
  3 albumy · 54 min”, tekst drugi), z prawej przycisk „Otwórz…”. Pod nim nazwy kolumn (#, Tytuł, Wykonawca, Jakość,
  Czas — małe, mocne, tekst trzeci).
- Lista: nagłówek albumu 52 px (album mocno, pod nim „wykonawca · rok” w tekście drugim), utwór 36 px (numer, tytuł,
  wykonawca, plakietka, czas). Utwór, który gra — tytuł mocny w kolorze tekstu akcentu, zamiast numeru znak grania.
  Utwór, którego nie da się odczytać — przygaszony, „–” zamiast czasu, bez plakietki. Przewijanie jak w Plikach.
- **Plakietki**: zaokrąglona pigułka (promień — połowa wysokości), Plex Sans mała mocna; „Hi-Res Lossless” —
  wypełniona akcentem (terakota), napis w kolorze „na akcencie”; „Lossless” — sam obrys i napis w tekście drugim. W liście
  mała, w odtwarzaczu większa.
- Odtwarzacz na dole (104 px, tło pola, cienka kreska nad nim): z lewej tytuł (mocno) i „wykonawca · album”; w środku ⏮ ⏯ ⏭ (⏯ — koło
  akcentu 44 px, odstęp 60 px), pod nimi pasek postępu 360 px (część zagrana — akcent z kropką 12 px, część zdekodowana
  — jaśniej), czasy po obu stronach; z prawej plakietka i „FLAC · 24 bity · 96 kHz”. Bez utworu: „Nic nie gra”.
- Komunikat (np. „Ten plik jest uszkodzony albo niepełny.”) — pigułka nad odtwarzaczem, tekst akcentu.
- Pusta biblioteka: ikona nuty na środku, „Tu będzie Twoja muzyka” i dwa zdania, jak ją dodać. Ikona aplikacji
  `K1_IK_MUZYKA` — nuta, liniowa jak inne.

## Zasoby
Okno 788 × 500: z lewej kolumna plakietek 208 × 60 (Procesor, Pamięć, Sieć, Karta graficzna, Bateria) — nazwa i procent
(Plex Sans Medium 15) w jednym wierszu, pod nimi wiersz więcej (Sans 13) na każdej plakietce; wybrana ma pole, obrys
i kreskę akcentu z lewej, jej wiersz w `tekst2`, pozostałe w `tekst3`. Z prawej panel wybranej: nazwa, liczba po prawej,
pod spodem wykres z ostatniej minuty na karcie (`pole`, zaokrąglenie 8, włoskowaty obrys): jedna seria w kolorze
akcentu (linia 2 px, delikatne wypełnienie pod nią), linia pomocnicza na 50%, najnowsza próbka przy
prawej krawędzi. Niżej tabela usług (procesor, pamięć) tekstem drugorzędnym. Bez drugiej osi
i bez kolorów spoza motywu.

## Ustawienia → Miejsce
Na górze „Wolne: 41,2 GB z 57,6 GB” (Plex Sans Medium 15), pod nim pasek 440 × 18 px
z zaokrąglonymi końcami: tor `tekst` przy 22/255, części od lewej, 2 px przerwy w kolorze tła; największy folder —
akcent (terakota), kolejne według wielkości: szałwia `#8a9a7b`, łupek `#7d8fa3`, piasek `#c9a27e`, wrzos `#a67f8e`,
glina `#b7a99a`; Kosz `#9c9790`, System — `tekst3`. Legenda w dwóch kolumnach (co 228 px, wiersz 24 px): kwadracik
10 px z zaokrągleniem 3, nazwa (Plex Sans 13), rozmiar do prawej (`tekst2`). Pod legendą zapas systemu i liczba plików
(`tekst3`, 13 px); przycisk „Użyj całego pendrive'a na dane” na dole sekcji. Ikona sekcji: dysk (`K1_IK_DYSK`).

## Strefy
Okno strefy ma ramkę jak każde okno K1 (ADR 0048, 0082):
- **Pasek tytułu:** 40 px (`K1_STREFA_TYTUL`) nad obrazem strefy, tło okna motywu na całej wysokości, włoskowaty obrys (`tekst` 26/255),
  cień ekranu; ikona strefy 18 px (`tekst2`), napis Plex Sans Medium 15 w kolorze `tekst` (bez fokusu `tekst3`), po prawej minimalizuj
  i zamknij (ikony 16 px w polach 28 px, co 32 px, 8 px od krawędzi; najechanie — pole `najechanie`). Pasek nie wjedzie pod górny pasek K1.
- **Kolor strefy** tylko w **kropce 10 px** przed nazwą sesji; bez fokusu przygaszony (115/255 z tłem).
- **Zmiana 0.15.0.** Napis „osobna maszyna” psuł jednolitość wyglądu — znika z ramki,
  menu Start, pulpitu i Sklepu. Pasek tytułu: „<tytuł> · ● <sesja>” (strefa jednorazowa: „· zapomina”); bez sesji
  (Discord) kropka stoi zaraz po tytule. Że przeglądarka i aplikacje ze Sklepu działają w osobnych maszynach, mówi tylko
  wiersz „Strefy” w Ustawieniach → Informacje i dokumentacja. Wiersze w menu Start: „Strony internetowe” (Przeglądarka),
  „Czat i serwery” (Discord), „Aplikacje do zainstalowania” (Sklep).
- **Zmiana 0.20.0 (ADR 0086, prośba właściciela z 2026-12-06): pasek w kolorze aplikacji.** Tło paska tytułu (i obwódki)
  okna strefy bierze kolor z górnej krawędzi tego, co pokazuje aplikacja — jak pasek kart Firefoksa albo ciemne tło
  Discorda; okno wygląda jak jedna całość. Kolor większości 64 próbek z dwóch górnych wierszy obrazu (kubełki 4 bity na
  kanał), liczony najwyżej co 250 ms i tylko po nowej klatce; zmiana płynna — przejście 200 ms (wygładzone). Napis, ikona
  i przyciski w kolorach jasnego albo ciemnego motywu — według jasności paska (próg WCAG 0,18); najechanie przycisku —
  kolor paska zmieszany z tekstem. Okno bez fokusu — kolor paska zmieszany w 60/255 z tłem motywu. Przed pierwszą klatką
  (ekran startu S1) — tło okna motywu, z którego pasek przechodzi w kolor aplikacji. Kropka sesji zostaje, z pierścieniem
  w kolorze tekstu, żeby było ją widać na pasku w podobnym kolorze.
- **Przeglądarka bez własnych przycisków okna** (S28): Firefox w strefie nie rysuje minimalizuj / powiększ / zamknij
  (ustawienie GTK w obrazie strefy) — robi to tylko pasek K1.
- **Ekran startu** (0.30.0, ADR 0113): okno w ramce od razu, w rozmiarze, w jakim sesja je zostawiła; tło motywu. Na środku
  koło 68 px w kolorze strefy z białym znakiem aplikacji, wokół pierścień (promień 46 px, 3 px): tor `tekst` 22/255
  i łuk w kolorze strefy, ćwierć obwodu, jeden obrót w 1,4 s; przy pobieraniu łuk od góry pokazuje, ile już jest. Pod nim
  nazwa (Plex Serif 24) i opis (Plex Sans 15, `tekst2`): „Uruchamianie · <sesja>”, „Pobieranie: N %” albo „Pierwsze
  uruchomienie potrzebuje internetu” (wtedy sam tor). Do okna programu strefy.
- **Kolory:** strefa próbna — piasek `#A8834A`; sesje przeglądarki (krok 2, ze szkicu): Ogólna — szałwia `#5F8A6A`, Bank —
  łupek `#4A6FA5`, Prywatna — wrzos `#8B6AA8`.
- **„Nie może ruszyć”** (brak wirtualizacji, pamięci, obrazu): okienko odmowy pulpitu (to samo co przy przeciąganiu
  plików, nie osobne okno ze szkicu): pogrubione „<tytuł> nie może ruszyć”, wyjaśnienie, kreska, „Rozumiem”.
- **„Zamknęła się”** (krok 3, S26): to samo okienko, gdy strefa skończyła się bez zamknięcia przez użytkownika —
  „<tytuł> zamknęła się” i powód (brak pamięci w strefie, brak pamięci w komputerze, awaria programu, błąd strefy).
- **Dolny pasek:** okno strefy wśród działających (po kresce), ikona strefy; okna sesji się nie przypina — przypina się
  **Przeglądarkę**: jedna ikona przeglądarki (znak Firefoksa)
  na wszystkie sesje (kliknięcie — okienko „Którą sesję otworzyć?”, kropka „uruchomiona”, gdy któraś sesja ma okno, kreska
  akcentu, gdy aktywna); okna otwartych sesji zostają po kresce, każde z kropką w kolorze sesji na ikonie (koło 4 px na
  krążku 5,5 px w kolorze tła paska, prawy dolny róg ikony). **Aplikacja ze Sklepu** (bez sesji, jedno okno; prośba
  właściciela 2026-12-03: „nikt nie będzie odpalać dwóch discordów naraz”) — jak aplikacja K1: jej okno to kropka albo
  kreska akcentu pod jej ikoną, bez osobnej ikony okna i bez kropki koloru; nieprzypięta — jej ikona po kresce. Na pulpicie ikona „Przeglądarka” jak aplikacja. Przy
  pierwszym starcie (nowa instalacja) przypięta na końcu paska i na pulpicie za aplikacjami; po aktualizacji zapisane
  rozmieszczenie zostaje — K1 nie dodaje jej sam.
- **Przełącznik okien — Alt+Tab:**
  panel na środku ekranu (tło paneli `tlo` z przezroczystością paneli, zaokrąglenie 16, włoskowaty obrys, cień jak panele),
  margines 16; kafelki 120 × 104 co 8 px, najwyżej 6 w rzędzie i 3 rzędy: ikona 40 px (`tekst`), nazwa pod nią (Plex Sans
  Medium 13, `tekst`), w oknie sesji pod nazwą nazwa sesji (Plex Sans 11, `tekst2`) i kropka w kolorze sesji przy ikonie
  (koło 5 px na krążku 7 px w kolorze tła kafelka). Wybrany kafelek: tło `najechanie`, obwódka 2 px w kolorze akcentu,
  zaokrąglenie 12. Bez podglądu treści okien. Kolejność: ostatnio używane najpierw; pierwsze Tab wybiera poprzednie okno.
- **Sesje — Ustawienia → Przeglądarka** (0.31.0, prośba właściciela o więcej miejsca): na górze zakładki sesji (480 × 36, jak przełącznik
  segmentowy; kropka 5 px w kolorze sesji i nazwa), pod nimi jedna karta `pole` (zaokrąglenie 10, włoskowaty obrys) z ustawieniami wybranej
  sesji. Wiersz 50 px: tytuł Plex Sans 15, pod nim jedno zdanie Plex Sans 13 `tekst2`, sterowanie po prawej, między wierszami kreska `linia`.
  Kolejno: „Nazwa sesji” (ciche „Zmień nazwę”; w trakcie pole 224 × 32 z ramką w kolorze akcentu, „Zapisz” i „Anuluj”), „Po zamknięciu”
  („Pamięta | Zapomina”, 196 × 28), przełączniki „Szybka grafika i filmy”, „Mikrofon”, „Pobrane od razu w Plikach” (klika się cały wiersz)
  i „Dane sesji” (ciche „Wyczyść dane…”). Zdanie w wierszu mówi też, dlaczego przełącznik jest wyciszony. „Wyczyść dane…” pyta
  w okienku przybornika: pogrubione „Wyczyścić dane sesji <nazwa>?”, zdanie wyjaśnienia, kreska, „Wyczyść dane” (pogrubione), „Anuluj” — bez
  czerwieni. Pod kartą najwyżej dwie ciche linie z ikoną info: wyłączona wirtualizacja albo otwarta sesja, i wynik czyszczenia.
- **Okienko sesji:** kliknięcie
  „Przeglądarki” (menu Start, „Otwórz” w jej menu; w przyszłości też pulpit) pokazuje panel (jak menu: tło motywu
  z przezroczystością panelu, zaokrąglenie 16, cień) na środku ekranu, w 1/3 wysokości: znak przeglądarki 20 px `tekst2`
  i „Którą sesję otworzyć?” (Plex Sans Medium 15); kafelki 120 × 104 co 132 px (`pole`, zaokrąglenie 10, włoskowaty
  obrys; pod kursorem tło `najechanie` i obrys 1,5 px w kolorze sesji): kropka 11 px w kolorze sesji, nazwa (Medium 15),
  „pamięta” / „zapomina” / „otwarta” (Plex Sans 13 `tekst2`); kreska i „Anuluj” (Plex Sans 15 `tekst2`) po prawej na dole.
- **Mało pamięci:** panel 380 px
  (jak okienko sesji) na środku ekranu, w 1/3 wysokości: „Mało pamięci” (Plex Sans Medium 15), dwie linie Plex Sans 13
  `tekst2` „Komputerowi kończy się pamięć. Zamknij kartę albo / całą sesję, której nie potrzebujesz.”; wiersz co 44 px na
  sesję: kropka 5 px w kolorze sesji, nazwa (Medium 15), pamięć (Plex Sans 13 `tekst2`, x 150), „w oknie” (`tekst3`, x 214)
  przy sesji z fokusem, po prawej przycisk obrysowany „Zamknij” 92 × 28; kreska i ciche „Później” na dole.
- **Zasoby → „Kto zajmuje pamięć”** (gdy działa sesja): część nad „Usługi i aplikacje”. Tytuł Medium 15; jeden pasek 12 px na całą pamięć
  komputera: K1 `tekst` 120/255, sesje w swoich kolorach, ich pliki do odzyskania tym samym kolorem 105/255, wolne — tor `tekst` 22/255. Pod nim
  wiersze co 24 px: kropka 4 px, nazwa (Medium 13), „w tym 120 MB do odzyskania” (13, `tekst3`), po prawej pamięć (13, `tekst2`); na końcu „K1 i jego
  aplikacje” i „Wolne”.
- **Menu sesji (zostaje obok okienka sesji):** prawy przycisk na „Przeglądarce” w menu Start — „Otwórz”
  (pogrubione; od 0.10.1 otwiera okienko sesji), kreska, napis „Sesje” i wiersz na sesję (jej nazwa), potem jak u aplikacji
  („Dodaj do pulpitu”). Okienka i menu paska: „Przeglądarka · <sesja>”.
- **Sesja, która zapomina:** dopisek „· zapomina” na pasku tytułu (według tego, jak strefa ruszyła). Ustawienia → Miejsce: część „Strefy” w szałwii `#5F8A6A`.

- **Rozmiar okna strefy:** na pasku tytułu
  trzy przyciski: minimalizuj, **maksymalizuj** (kwadrat 11 px, linia jak inne ikony; okno zmaksymalizowane — „przywróć”,
  dwa nachodzące kwadraty), zamknij. Kursor nad chwytem brzegu albo rogu — podwójna strzałka w stylu kursora K1 (kremowa,
  ciemny obrys, cień): ↔, ↕, ↖↘, ↗↙. W trakcie ciągnięcia — zarys nowego rozmiaru: obwódka 3 px w kolorze sesji i cienka
  biała w środku, w prawym dolnym rogu plakietka „W × H” (ciemna, biały tekst); strona dostaje rozmiar po puszczeniu.
  Najmniejszy obraz 640 × 480. Zmaksymalizowane — od dolnej krawędzi górnego paska do górnej krawędzi dolnego, bez
  bocznej obwódki i zaokrągleń, pasek tytułu tuż pod górnym paskiem. Rozmiar i maksymalizacja zapamiętane dla każdej sesji.
  Od 0.11.0 krok 1:
  zmaksymalizowane co do piksela od lewej do prawej krawędzi (1366 na X230 i IdeaPadzie, nie 1360) i do **widocznej** górnej
  krawędzi dolnego paska (bez 16 px marginesu cienia jego powierzchni).
- **Pełny ekran przeglądarki:** cały
  ekran, bez górnego i dolnego paska i bez paska tytułu K1. Przez 4 s u góry na środku **pigułka** K1: tło okna (alfa 245),
  obwódka 2 px i kropka 10 px w kolorze sesji, tekst „Przeglądarka · Ogólna · pełny ekran: Esc, aby wyjść” (IBM Plex Sans 15;
  w szkicu była półpauza — zasada Z3: dwukropek). Kursor przy górnej krawędzi wysuwa **pasek K1** 40 px jak pasek tytułu okna
  strefy: tło okna (od 0.17.0 bez linii w kolorze sesji na dole), kropka i „<tytuł> · <sesja>”, po prawej przycisk „Zakończ pełny
  ekran” (zaokrąglony 8 px, tło „najechanie”, przy kursorze „zaznaczenie”); chowa się, gdy kursor zjedzie niżej niż 64 px.

## Sieć
- **Ikona na górnym pasku:** wtyczka RJ45 (`K1_IK_SIEC`: obudowa 14×11 z zaokrągleniem 2, cztery styki, zatrzask,
  kabel w dół; `K1_IK_SIEC_BEZ_KABLA` — bez kabla), 16 px, 10 px na lewo od baterii (bez baterii — od dźwięku).
  Połączono: krem. Łączę: krem 110/255 i kropka 1,8 px w `#e9a88b` (terakota jasna) w ciemnej obwódce, prawy dolny róg.
  Kabel odłączony: wtyczka bez kabla 110/255 i krzyżyk 4 × 4 px w ciemnym kółku. Brak karty: 70/255 i ukośna kreska.
- **Ustawienia → Sieć:** w bocznej liście przed „Informacje”, ikona wtyczki. Kafelek na kartę: `pole`, 64 px wysokości,
  zaokrąglenie 10, włoskowaty obrys, co 76 px; ikona 24 px (wtyczka albo Wi-Fi — trzy łuki nad kropką), nazwa Plex Sans
  Medium 15, opis Plex Sans 13 `tekst2`; plakietka po prawej: zaokrąglenie 12, tło `najechanie`, kropka 4 px — szałwia
  `#8a9a7b` (połączono), akcent (łączę, brak sterownika), `tekst3` (pozostałe). Najwyżej 3 kafelki (2, gdy są szczegóły),
  reszta „…i jeszcze n”. Pod kafelkami „Szczegóły karty przewodowej” (Plex Sans Medium 13) i wiersze co 22 px: etykieta
  `tekst2`, wartość `tekst` od 140 px.

## Wi-Fi
- **Ikona na górnym pasku** (bez kabla, z kartą Wi-Fi; kabel ma pierwszeństwo — wtyczka): pełny wachlarz 90° (16 px,
  promień 12, wierzchołek u dołu) — `k1_wachlarz.c`. Nie połączono: wachlarz krem 90/255 i krzyżyk 4 × 4 px w ciemnym
  kółku w prawym dolnym rogu (jak „kabel odłączony”). Wyłączone: krem 46/255, ukośna kreska. Łączę — przygaszony
  z kropką w terakocie; połączono — wypełniona część według kresek 1–4 (promień 0,1 + 0,225·kreski), reszta przygaszona.
- **Ustawienia → Sieć:** pod tytułem „Sieć” (od 0.10.7 tam, gdzie inne sekcje mają przyciski) zakładki „Wi-Fi | Karty sieciowe” (`k1_segment`, 260 × 32);
  zakładka Wi-Fi jest pierwsza, gdy komputer ma kartę Wi-Fi (także nieobsługiwaną). Na prawo od zakładek „Wi-Fi”
  (`tekst2`, 13 px) i przełącznik (36 × 20; nieaktywny, gdy radio wyłączone przełącznikiem w obudowie). Lista w karcie
  (`pole`, zaokrąglenie 10, włoskowaty obrys): wiersz 40 px, wachlarz 18 px (`tekst2`, tło 60/255), nazwa Plex Sans 15,
  kłódka 14 px (`tekst3`) przy sieci z hasłem, po prawej uwaga `tekst3` 13 px („niezabezpieczona”, „logowanie loginem”,
  „stare zabezpieczenie”); kreska między wierszami od 42 px; najwyżej 6 wierszy, reszta „…i jeszcze n”. Bez listy: dwie
  linijki (Plex Sans 15 i 13): „Szukam sieci…”, „Nie znaleziono sieci w pobliżu.”, „Wi-Fi wyłączone.”, „Wi-Fi wyłączone
  przełącznikiem w komputerze.”, „Nie znaleziono karty Wi-Fi.”, „<karta>: K1 nie potrafi jej jeszcze uruchomić.”
  Karta, która nie odpowiada (#123): tytuł (Sans 15), linie pomocy co 20 px (Sans 13, tekst drugi) i zwykły przycisk
  „Uruchom kartę ponownie” (36 px).
  W kroku 2 kliknięcie sieci rozwija jej wiersz (tło `zaznaczenie`): „Hasło sieci”, pole 230 px, „Połącz” (przycisk
  główny), pod spodem „Hasło wpisujesz raz. K1 je zapamięta.” albo „Złe hasło. Spróbuj jeszcze raz.” (`akcent_tekst`);
  połączona sieć — plakietka „Połączono” z kropką w szałwii.
  **Wykonanie w kroku 2 (0.9.1):** rozwinięty wiersz 96 px na tle `zaznaczenie`; pole hasła 230 × 36 (tło `tlo`, obrys
  akcentem, gdy aktywne albo po złym haśle), kropki zamiast znaków; „Połącz” (`k1_przycisk`, główny, 104 px; nieaktywny,
  dopóki hasło ma < 8 znaków) na prawo od pola; pod nimi jedna linijka 13 px: „Hasło wpisujesz raz. K1 je zapamięta.”,
  „Złe hasło. Spróbuj jeszcze raz.” (pogrubiona, `akcent_tekst`), „Nie udało się połączyć. Spróbuj jeszcze raz.”. Sieć
  otwarta: sam „Połącz” i „Sieć niezabezpieczona: inni w pobliżu mogą widzieć, co przesyłasz.”; zapamiętana: „Połącz”
  i „Zapomnij tę sieć” (zwykły, 160 px); połączona: „Zapomnij tę sieć”. Przy wierszu po prawej: „Połączono” (pogrubiony
  `tekst2` z kropką w szałwii `#8A9A7B`), „Łączę…” albo „zapamiętana” (`tekst3`). Z otwartym wierszem widać 4 wiersze
  listy. Ikona: łączę — przygaszony wachlarz z kropką w terakocie (jak „łączę” wtyczki); połączono — wypełnienie 70/255 tła
  i kreski krem.
- Zakładka „Karty sieciowe”: kafelki z 0.9.0 bez zmian; kafelek karty Wi-Fi, której K1 używa: „Wi-Fi · radio włączone”,
  plakietka „Włączone” (kropka w akcencie) albo „Wyłączone”.

## Bluetooth (0.31.5, ADR 0127)
Wygląd idzie za ustalonym wyglądem Sieci i Wi-Fi; bez karty Bluetooth nie ma ani znaku, ani sekcji.
- **Znak na górnym pasku:** runa Bluetooth obok ikony Sieci. Pełny kolor, gdy coś jest połączone; przygaszony, gdy nic; przekreślony, gdy
  radio jest wyłączone; z terakotową kropką, gdy K1 paruje albo łączy.
- **Okienko „Bluetooth”:** tytuł z przełącznikiem radia, pod kreską zapamiętane urządzenia (ikona rodzaju, nazwa, stan i bateria; kliknięcie
  łączy albo rozłącza), na dole „Ustawienia Bluetooth”.
- **Ustawienia → Bluetooth:** przełącznik, „Twoje urządzenia” z „Połącz”, „Rozłącz” i „Zapomnij”, „W pobliżu” z „Sparuj”. Pytanie parowania
  to okienko nad sekcją: numer dużymi cyframi i „Tak, sparuj” / „Nie”, a przy klawiaturze numer do wpisania z kreską pod każdą cyfrą i „Przerwij”.

## Aktualizacje
- **Ustawienia → Aktualizacje:** w bocznej liście przed „Informacje”, ikona strzałki w kółku (`K1_IK_AKTUALIZACJE`)
  — **w dół**, tak samo w kafelku, okienkach i przy pobieraniu.
  Pod tytułem kafel wersji: `pole`, zaokrąglenie 10, obrys `tekst` 24, wysokość 72; po lewej kwadrat 40 × 40 w kolorze akcentu
  z ikoną (`na_akcencie`); obok **sam numer wersji** (Plex Sans Medium 15, bez
  „Kons K1”), pod nim mała linia „Zweryfikowano · działa z miejsca A na dysku” (bez
  podpisu „wersja deweloperska”). Pod kafelkiem jedno zdanie (Medium 15; nieudana próba —
  `akcent_tekst`), jedna–dwie małe linie (`tekst2`) i najwyżej jeden przycisk: główny (terakota) dla „Zaktualizuj K1 na
  dysku do X” i „Uruchom ponownie”, zwykły dla „Rozumiem” i „Sprawdź jeszcze raz”. Postęp: pasek 8 px jak w Instalatorze.
- **Okno Ustawień 720 × 520**: sekcje w bocznej liście od y = 52, co 36 px, a gdy jest ich 14 albo 15 — co 32 albo 30 px.
- **Okienko „Nowa wersja K1 nie uruchomiła się”** (pulpit, S5) —
  440 × 196 na panelu menu kontekstowego, ikona aktualizacji w `akcent_tekst`, tytuł Medium 15, zdanie, dwie małe linie,
  kreska, „Pokaż w Ustawieniach” (cichy) i „Rozumiem” (główny).
- **Instalator, gdy coś się nie uda** (ADR 0135): zdanie, co się stało, i co teraz zrobić (Medium 15 i 13), pod nim małym drukiem „Szczegóły dla
  pomocy: kod …, dysk, … MB od początku” i zwykły przycisk „Zapisz raport na pendrive”. Dysk, który milczy: pod paskiem postępu „Dysk długo nie
  odpowiada (30 s). K1 próbuje dalej…”. Ekran ratunkowy po instalacji ma „Uruchom zapasową kopię (wersja)”.
- **Ustawienia → Informacje, „Bez sterownika”:** wiersz jak inne, z rodzajami urządzeń („kamera, czytnik kart”); nie ma go, gdy nic nie brakuje.
- **Karta z USB, która nie zagra:** okienko ochrony z jednym przyciskiem „Rozumiem” (główny); w Ustawieniach → Dźwięk powód zamiast zdania
  o słuchawkach, `tekst2`.
- **Instalator:** przy dysku z K1 karta `pole` 92 px — ikona aktualizacji, „Aktualizacja jest teraz w Ustawieniach.”, mała
  linia i link „Otwórz Ustawienia → Aktualizacje” (Medium 13, `akcent_tekst`); „Zainstaluj od nowa” zwykłym przyciskiem.
- „Jest nowa wersja K1” to powiadomienie (niżej); do tego kropka w kolorze akcentu przy przycisku Start, dopóki wersja czeka, i
  wiersz w menu Start.

## Powiadomienia (ADR 0128; szkic C „z pigułką”)
- **Pigułka:** prawy górny róg, 12 px od krawędzi, 8 px pod górnym paskiem; wysokość 34, zaokrąglenie do końca, tło panelu z cieniem. W środku
  ikona 16 px (źródło), kropka w kolorze sesji, tytuł (mała, pogrubiona) — najdłuższa ma 360 px i kończy się „…”. Odstęp 10 px, najwyżej
  trzy, najnowsza najniżej.
- **Karta** (pod kursorem, 360 px, w miejscu pigułki): wiersz „ikona · kropka · Przeglądarka · Ogólna”, po prawej czas i ×; tytuł Medium 15; do
  dwóch wierszy treści w drugim kolorze tekstu. Nowa wersja K1: numer z opisem, „Komputer uruchomi się ponownie (ok. 30 s).”, „Później”
  (cichy) i „Zainstaluj” (terakota).
- **Czas:** 8 s na ekranie, 4 s po zejściu kursora; pod kursorem stoi. Bez animacji.
- **Dzwonek** na górnym pasku, ostatni z ikon przed datą: terakotowa kropka, gdy jest coś nowego; przygaszony i przekreślony przy „Nie przeszkadzać”.
  Okienko: tytuł szeryfowy, „Wyczyść” w kolorze akcentu, karty 76 px od najnowszej (× pod kursorem w miejscu czasu), pusto — „Brak
  powiadomień”, na dole „Nie przeszkadzać” z przełącznikiem.
- **Ustawienia → Powiadomienia:** przełącznik wszystkich przy tytule, „Nie przeszkadzać”, pod nagłówkiem „Co może je pokazywać” wiersze 46 px z
  ikoną, kropką sesji, jednym zdaniem i przełącznikiem; aplikacja ze Sklepu — własny znak i nazwa, tylko gdy jest zainstalowana.
- „Zapisano w Pobranych” zostaje na dole po prawej: to odpowiedź na to, co użytkownik właśnie zrobił.

## Okienko pobranego pliku
- Pobranie, o które użytkownik sam prosił (kliknięcie albo klawisz w tym oknie w ostatnich 10 minutach), zapisuje się od razu — mówi
  o nim krótka wiadomość („Pliki w oknie strefy” niżej). Okienko pyta tylko o pozostałe i mówi, gdy pliku nie da się zapisać.
- Na środku ekranu, panel od 440 × 212 (szerszy, gdy tego chcą przyciski), cień, obrys: kropka w kolorze sesji i
  „Przeglądarka · Ogólna pobrała plik” (pogrubione), nazwa pliku, rozmiar (mała, drugi kolor tekstu), „Zapisać go
  w Plikach → Pobrane?”, linia, przyciski od prawej: „Zapisz w Pobranych” (główny, terakota), „Zapisz i otwórz w…” (zwykły),
  „Zostaw w przeglądarce” (cichy; w aplikacji ze Sklepu „Zostaw w programie”).
  Plik za duży (> 4 GB): „Jest za duży dla Plików (najwyżej 4 GB).” / „Plik zostaje tylko w programie.”, tylko „OK”.
  Nie zapisano: „… · nie zapisano pliku”, powód („Za mało miejsca na dysku.”, „Zapis się nie udał.”), „OK”.
- D3 „A”: w Plikach pochodzenie tylko w szczegółach pliku („z przeglądarki · Ogólna”), bez znaku na ikonie.
- Zmieniona wersja pliku otwartego z Plików trafia od razu do oryginału, bez pytania (ADR 0104); gdy oryginał zmienił się tymczasem w K1
  albo go nie ma — krótka wiadomość „Zapisano jako osobny plik”. Menu pliku: „Wyślij do” ze strzałką podmenu (sesje „Przeglądarka · Ogólna”…), w „Otwórz za pomocą” sesje
  pod kreską po aplikacjach K1.

## Ustawienia → Ekran
Trzy **listy rozwijane**: „Rozdzielczość” i „Odświeżanie” obok siebie (pola 232 × 36, odstęp 12 px),
pod nimi „Skala” (232 × 36) i suwak jasności; bloki co 132 px. Podpis nad polem — Plex Sans 13, `tekst2`; pod polem dwa
wiersze podpowiedzi — Plex Sans 13, `tekst3`.
- **Lista rozwijana** (`k1_lista`, przybornik): pole zaokrąglone 8 px w kolorze `pole` (najechane — `najechanie`),
  włoskowaty obrys (`tekst` 24/255; otwarta — obrys 1,5 px w akcencie), wybrany wiersz (Plex Sans 15) z dopiskiem (Plex
  Sans 13, `tekst2`), szewron 10 × 5 po prawej (otwarta — w górę). Panel jak menu pod prawym przyciskiem: zaokrąglony
  12 px, cień, tło okna, wiersze po 36 px z odstępem 6 px od krawędzi; najechany — zaokrąglone tło `najechanie`, wybrany —
  znaczek w `akcent_tekst` i tekst Medium; wyszarzony — `tekst3`, powód przy prawej krawędzi. Panel stoi 4 px pod polem,
  nad nim, gdy pod spodem nie zmieszczą się 3 wiersze; gdy wierszy jest więcej niż miejsca — przewija się kółkiem,
  a krawędź z dalszymi wierszami zanika (`k1_zanik`); otwarty pokazuje wybrany wiersz w środku. Kliknięcie obok zamyka
  (nie trafia dalej — jak menu), Esc też.
- **Rozdzielczość:** tryby od największego, zalecany (preferowany przez monitor) z dopiskiem „zalecana”; podpowiedź
  „Zalecana rozdzielczość to ta, którą podaje sam ekran.”; przy jednym trybie (obraz z firmware) — wyjaśnienie i wskazówka dla
  VirtualBoxa (jak od 0.10.7).
- **Odświeżanie:** „Największe (N Hz)” (domyślne), potem każde odświeżanie obecnej rozdzielczości od największego („120 Hz”,
  „60 Hz”). Wybrane wcześniej, którego przy tej rozdzielczości nie ma, stoi wyszarzone z dopiskiem „nie tutaj”, a podpowiedź
  mówi, ile jest teraz: „Przy tej rozdzielczości nie ma N Hz, teraz jest M Hz.”. Gdy jest z czego wybierać — „Większe
  odświeżanie to płynniejszy obraz, mniejsze oszczędza baterię.”, przy jednym — „Przy tej rozdzielczości ekran ma tylko jedno odświeżanie.”.
- **Skala:** „Automatycznie (N %)” (skala automatyczna tego ekranu w obecnym trybie), potem 75, 100, 125 i 150 %; krok za
  duży dla ekranu w obecnym trybie (`k1_skala_miesci`: ekran w pikselach interfejsu mniejszy niż 1024 × 640) wyszarzony
  z dopiskiem „za duża dla ekranu”. Podpowiedź „Wielkość tekstu, okien i ikon K1.” — albo, gdy wybrana skala przestała
  się mieścić po zmianie rozdzielczości, „Przy tej rozdzielczości N % się nie mieści, teraz jest M %.”; pod nią „Sesje
  przeglądarki przyjmą nową skalę po ponownym otwarciu.”.
- Zrzuty wzorcowe: `ustawienia-ekran-jasny`/`-ciemny` (100 %), `ustawienia-ekran-150-jasny`, `ustawienia-ekran-125-jasny`.

## Skala interfejsu (0.21.0, ADR 0089)
Cały wygląd K1 jest opisany w **pikselach interfejsu** — przy 100 % obraz co do piksela taki jak przed 0.21.0; przy 75,
125 i 150 % ten sam układ w innej wielkości, bez rozmycia (nic nie jest powiększaną bitmapą).
- **Kroki co 25 %**: siatka 4 px to w pikselach ekranu 3, 4, 5 albo 6 px — krawędzie sąsiednich elementów się nie
  rozjeżdżają. Kształty (prostokąty, zaokrąglenia, ikony liniowe) liczone w skali ekranu; linie mają zawsze co najmniej
  1 px ekranu.
- **Tekst:** IBM Plex wypalony przy budowie w każdej skali osobno (`narzedzia/czcionki.c`, cztery komplety); odstępy
  liter to odstępy 100 % razy skala — tekst ma w każdej skali tę samą szerokość w pikselach interfejsu (z odstępami
  zaokrąglanymi osobno „Przeglądarka” nie mieściła się pod ikoną przy 150 %). Znaki, których IBM Plex nie ma (pismo chińskie,
  japońskie, koreańskie, emoji), biorą się z zapasowych znaków: Noto Sans CJK Regular w kolorze tekstu, Noto Color Emoji w swoich kolorach,
  w wielkości stylu (ADR 0123).
- **Zdjęcia i obrazy** liczone piksel po pikselu (Podgląd, miniatury, tapety, zdjęcie na tapetę) są w pikselach ekranu —
  ostre w każdej skali.
- **Własne elementy ekranu** (ramka okna sesji, pigułka głośności, pasek pełnego ekranu, znak przeciągania, zarys i pigułka
  rozmiaru, „Wyłączanie”, kursor) rysują się w skali tak samo jak okna K1.
- **Sesje przeglądarki:** Firefox dostaje skalę K1 przy otwarciu sesji (`layout.css.devPixelsPerPx`) — strona, menu
  i karty w tej samej wielkości co K1; okna wyboru pliku GTK zostają w wielkości GTK, a Discord w 100 % (krok 7 —
  ułamkowa skala w kompozytorze strefy jest w „Później” planu).
- Zrzuty wzorcowe w 150 % i 125 %: Ustawienia → Ekran, menu Start, Kalkulator (`test-wzorce.sh`, trzeci przebieg —
  ekran 1920 × 1200); wszystkie okna i aplikacje w skali — `test-skala.sh` (zrzuty do obejrzenia).

## Ustawienia: sekcje w środku
- **Lista sekcji:** bez zmian (Z1), ale komputer bez baterii nie ma „Baterii” (wiersz znika, gdy nadzorca powie
  „brak baterii”, wraca z baterią). Ikona Sieci: łuki Wi-Fi z kropką (`K1_IK_WIFI`; wtyczka
  RJ45 `K1_IK_SIEC` zostaje tam, gdzie chodzi o kabel: górny pasek, kafelek karty przewodowej).
- **Aplikacje:** wiersz 41 px na rodzaj plików; z lewej nazwa (Plex Sans 15), pod nią najczęstsze formaty (`K1_CZ_MALA`), z prawej
  program: lista rozwijana, gdy jest z czego wybrać, nazwa (`tekst2`), gdy jest jeden, „LibreOffice ze Sklepu” (`tekst3`), gdy trzeba go
  zainstalować. Wiersze przewijają się pod tytułem.
- **Informacje — wizytówka:** znak „Warstwy” 72 px, pod nim „Kons K1” (Plex Serif 24) i „Wersja …” (`tekst2`); niżej
  Ekran, Jądro, Dane: etykiety w kolumnie 96 px (`tekst2`), wartości za nią (`tekst`). Jądro z `jadro/wersja.env`.
  Od 0.13.0 krok 4 (ADR 0059, D4: A) pod nimi przycisk „Zapisz raport na pendrive” (zwykły, 36 px, 8 px pod ostatnim
  wierszem; w trakcie zapisu wyszarzony), 24 px pod nim jedno zdanie `K1_CZ_MALA`: co jest w raporcie (`tekst2`) albo
  co raport zrobił — te same zdania co ekran ratunkowy (`k1_raport_opis`); brak pendrive'a i błąd — `akcent_tekst`.
- **Hasło:** od 0.13.0 krok 6 (ADR 0061) karta stanu (`pole`, obrys `tekst` 24, zaokrąglenie 10): kłódka, „Hasło przy
  włączaniu: włączone / wyłączone” (`K1_CZ_TEKST_MOCNA`), pod nim co to znaczy i „Zapomniane hasło…” (`tekst2`); 24 px pod
  kartą „Hasło ustawisz, zmienisz albo wyłączysz na ekranie zabezpieczeń:” i w następnej linii „naciśnij Ctrl+Alt+Del
  i wybierz „Hasło”.” (`akcent_tekst`, mocna); na dole małym `tekst2`: „Okno, także to, nigdy nie prosi o hasło K1…”.
- **Ekran zabezpieczeń**: cały ekran przyciemniony (ćwierć obrazu na `#1C1714`), na środku
  panel 480 × 560 bez tła — zawsze wygląd ciemny: znak K1 40 px, tytuł „Ekran zabezpieczeń” (`K1_CZ_TYTUL`), dwie linie
  `K1_CZ_MALA` (krem 200), wiersze 360 × 52 co 64 (krem 20/255, obrys krem 40, wybrany: obrys terakota 2 px): nazwa
  z lewej, opis małym z prawej („ustaw, zmień, wyłącz”); na dole „Esc: wróć do pulpitu”. „Hasło”: pola 40 px co 64
  (kropki), „Wróć” (cichy) i „Zapisz” (główny), komunikat pod nimi (błąd — terakota jasna). Wzorce `ekran-zabezpieczen`,
  `ekran-zabezpieczen-haslo` (jeden przebieg — wygląd ten sam w obu motywach).
- **Aktualizacje:** ikona w kafelku bez terakotowego kwadratu — `tekst` na polu `zaznaczenie` 40 × 40 (zaokrąglenie 10;
  plan mówił `najechanie`, ale w ciemnym motywie nie odróżnia się od `pole`).
- **Przeglądarka:** „Zmień nazwę”, „Wyczyść dane…” — odmiana przycisku `K1_PRZ_NA_KARCIE` (przycisk na karcie:
  lekkie tło `tekst` 12/255, pod wskaźnikiem 26/255, bez obrysu).

## Znak „mikrofon włączony” (ADR 0065)
Póki cokolwiek słucha
mikrofonu, na górnym pasku po lewej od pigułki sieci, baterii i dźwięku (8 px odstępu) stoi osobna pigułka 32 × 24
w terakocie (`K1_TERAKOTA`) z kremowym mikrofonem 16 px (`K1_IK_MIKROFON`: główka, uchwyt, nóżka); wyciszony — pigułka
kremowa półprzezroczysta (jak najechanie), mikrofon przekreślony (`K1_IK_MIKROFON_WYCISZONY`). Nikt nie słucha — znaku nie
ma (pasek jak dotąd). Ten sam znak stoi na pasku okna sesji, obok głośnika. Ustawienia → Dźwięk → Głośność: pod
„Odtwórz próbę” kreska i część „Mikrofon” (źródło, okrągły przycisk z mikrofonem, suwak poziomu, „Powiedz coś” i pasek
poziomu 264 × 6 w kolorze akcentu).

## Sklep (ADR 0066)
Zainstalowana aplikacja pojawia się **w menu Start i na dolnym pasku** (da się ją odpiąć jak każdą); usuwanie **pyta o dane, domyślnie
„zostaw”**. Ikona Sklepu (`K1_IK_SKLEP`): witryna z markizą.
- **„Usunąć aplikację …?”**: okno przyciemnione (czarny 25 %), panel 340 × 204 (`pole`, zaokrąglenie 12, cień), tytuł
  Medium 15, dwa wiersze Sans 13, pole 16 px „Usuń też dane aplikacji” (zaznaczone: wypełnione akcentem z ✓) z dopiskiem
  „(logowanie i ustawienia)”, „Anuluj” i „Usuń” (akcent) 88 × 32 w prawym dolnym rogu.
- **Ustawienia → Miejsce**: część „Aplikacje” (obrazy aplikacji ze Sklepu) w kolorze `#6a8d8a` (szary turkus).
- **Okno** 760 × 520. Z lewej (x = 24) „Sklep” (Serif 24) i „Każda aplikacja w swojej strefie” (Sans 13 `tekst3`), od 68 px pod
  nimi **lista**: wiersze 220 × 60 co 66 px — ikona w kole 36 px, nazwa Medium 15, stan Sans 13 (`tekst3`;
  „Zainstalowana” w `akcent_tekst`); wybrany wiersz jak wybrana plakietka Zasobów (tło `pole`, obwódka, kreska akcentu
  z lewej), pod kursorem — `najechanie`. Pod listą stan katalogu (bez internetu — z ikoną sieci), a na samym dole trzy
  wiersze Sans 13 `tekst3`: skąd są aplikacje („…z publicznego repozytorium K1 na GitHubie. K1 i Sklep są open source.”). Z prawej **karta**
  (od x = 264 do 24 px od prawej, zaokrąglenie 14, tło `pole`, obwódka): ikona 60 px, nazwa Serif 24, obok „wersja X.Y.Z · open source” (albo „· zamknięty kod”; Sans 13 `tekst3`), wiersz z menu Start;
  przycisk 140 × 36 zawsze w tym samym miejscu (pasek pobierania 200 px z „Pobieram… N %”), zdanie pod nim; trzy pola
  faktów (tło `tlo`, zaokrąglenie 10, wys. 48: nazwa Sans 13 `tekst3`, wartość Medium 13); opis zawijany; dwie kolumny
  „Może używać” (✓ akcent) i „Nigdy nie dostanie” (✕ `tekst3`). Pusty Sklep: znak Sklepu w kole `tlo` 72 px, tytuł i dwa
  zdania wyśrodkowane w karcie.

## Discord (ADR 0070)
- **Ikona (D4 — decyzja właściciela 2026-12-02: „dostarczamy po prostu ich aplikację, więc ich logo”):** logo Discorda,
  `K1_IK_DISCORD`. Kształt 1:1 z oficjalnego logo: trzy
  wielokąty (obrys i oczy, 70 + 32 + 32 punkty na siatce 24 × 24) wypełniane regułą parzystości. **Każda aplikacja ze
  Sklepu jest kolorowa wszędzie**: biały znak 75 % na kole w kolorze strefy
  (`k1_ikona_w_kole`; znak 0,115 średnicy od góry — optycznie na środku) — w Sklepie, menu Start, na pasku, na pulpicie,
  w przełączniku okien i w Ustawieniach → Aplikacje (koło 22 px zamiast kropki). Gdzie ikona K1 ma N px, koło ma 7/6 N
  na tym samym środku (`ikona_pozycji` w gui). Ramka okna strefy bez zmian.
- **Kolor strefy:** #5865F2 (niebieski Discorda) — kropka na ramce, kafelek w Sklepie.
- **Bez własnego paska Discorda:** przyciski okna (minimalizuj, maksymalizuj,
  zamknij) są tylko na ramce K1 — pasek, który Discord rysuje u góry swojej strony (tytuł, skrzynka, pomoc, trzy przyciski),
  K1 chowa nad górną krawędzią okna (32 px); skrzynka i pomoc Discorda znikają razem z nim. W pełnym ekranie okno całe.
- **Ekran startu** przy pobieraniu paczki producenta: „Pobieranie: N %”, a pierścień wokół znaku wypełnia się pobraną częścią w kolorze
  strefy (zamiast krążyć); pierwszy start bez sieci: „Pierwsze uruchomienie potrzebuje internetu”, sam pusty pierścień.
- **Ustawienia → Aplikacje, karta aplikacji (ADR 0071):** karta 128 px wysokości (co 134 px; było 108 / 114):
  opis w dwóch wierszach Sans 13 `tekst2` — „Zajmuje ok. N MB.” (linia 50) i „Ma dostęp do: …” (linia 72; z czterema zgodami
  Discorda nie mieścił się w jednym wierszu); „Mikrofon” z przełącznikiem pod „Szybka grafika i filmy” (y + 40, jak na
  kartach sesji przeglądarki) — tylko aplikacja ze zgodą na mikrofon; przyciski i „Pamięta | Zapomina” na y + 94.

## Spotify (ADR 0132)
- **Ikona:** logo Spotify — koło z trzema falami, `K1_IK_SPOTIFY`, trzy wielokąty (`k1_ikony.c`, tabela `znaki`). W logo fale leżą na zielonym
  kole, więc na kole w kolorze strefy K1 rysuje same białe fale, dokładnie tam, gdzie ma je logo.
- **Kolor strefy:** #1DB954 (zielony Spotify).
- **Bez ukrytego paska:** Spotify nie rysuje własnych przycisków okna; ma je ramka K1.
- **Logowanie w przeglądarce** (ADR 0133): Firefox zasłania całe okno Spotify, z kartą i paskiem adresu, żeby było widać, komu podaje się hasło. Motyw, język
  i skala jak w K1.

## LibreOffice (ADR 0104)
- **Ikona:** znak LibreOffice — kartka z zagiętym rogiem z Simple Icons („libreoffice”, licencja CC0), trzy wielokąty wypełniane
  regułą parzystości (`k1_ikony.c`, tabela `znaki`), `K1_IK_LIBREOFFICE`; biały na kole w kolorze strefy, jak każda aplikacja ze Sklepu.
- **Kolor strefy:** #18A303 (zielony LibreOffice).
- **Pytanie w Sklepie** („Co ma otwierać LibreOffice?”): panel 460 px nad przygaszonym oknem Sklepu, jak „Usunąć aplikację…?”. Tytuł, co aplikacja
  otworzy od razu, wiersze po 40 px (pole wyboru, rodzaj plików, „teraz: …” w `tekst3`), zdanie o Ustawieniach, „Anuluj” i „Zainstaluj”.
- **Okno w motywie K1:** kolory i zaokrąglenia okienek, menu i pól z motywu GTK „K1” (`strefy/libreoffice/motyw/`), ikony na paskach
  jasne albo ciemne jak motyw K1. Kartka dokumentu zostaje biała w obu motywach. Motyw i język zmieniają się od następnego otwarcia.

## Pliki w oknie strefy (ADR 0104, 0105)
- **Przycisk „Pliki”**: na środku paska okna strefy, której program bierze pliki. Pastylka 28 px,
  12 px od brzegu do ikony, ikona 16 px, 8 px do tekstu (Medium 13); biel na jasnym pasku, lekkie rozjaśnienie na ciemnym, cienka obwódka.
  Trzy napisy: „Pliki” (folder), „Zapisano w Plikach” (zielony znak ✓, 3 s), „2 pliki do zapisania” (folder w kolorze akcentu).
  Tytuł okna kończy się 8 px przed przyciskiem. W pełnym ekranie paska nie ma, więc przycisku też nie.
- **Panel pod przyciskiem:** 420 px, wygląd menu pod prawym przyciskiem. Tytuł, najwyżej pięć wierszy po 46 px (ikona typu, nazwa,
  „tylko w tym oknie” albo miejsce i czas), przy niezapisanych „Zapisz w Plikach”; na dole linia i „Otwórz plik z Plików…”
  (w programie bez swoich typów, jak Discord: „Dodaj plik z Plików…”).
- **Krótka wiadomość** w prawym dolnym rogu pulpitu zamiast okienka z pytaniem: „Zapisano w Pobranych”, nazwa pliku, „Otwórz w…”
  i „Pokaż w Plikach”. Znika sama po 8 s.
- **„Zapisz jako” i „Otwórz” programu** to okno K1 „Wybór pliku” z tytułem „Zapisz z LibreOffice w Plikach”: miejsca z lewej,
  foldery i pliki z prawej, na dole pole nazwy (zaznaczona część przed końcówką) i „Zapisz”; zajęta nazwa — pytanie w miejscu pola.
- **Ikony plików:** dokument (kartka z tekstem), arkusz (kartka z tabelą), prezentacja (tablica), rysunek (kartka z figurami), film, archiwum (pudełko).

## Ikona przeglądarki: znak Firefoksa (0.25.5)
- **Prośba właściciela (2026-12-20):** „ikonkę przeglądarki należałoby podmienić na logo Firefoxa, ale również białe. Takie,
  żeby było spójne z systemem… żeby użytkownik od razu wiedział, jaka przeglądarka jest zainstalowana”.
- **Kształt:** sylwetka znaku Firefoksa z Simple Icons („firefoxbrowser”, licencja CC0 — jak znak Discorda, ADR 0070 D4):
  jeden wielokąt 127 punktów na siatce 24 × 24 (znak 20 jednostek na środku), wypełniany regułą parzystości
  (`k1_ikony.c`, tabela `znaki`; Discord i Firefox to dwa wiersze tej tabeli). `K1_IK_PRZEGLADARKA`.
- **Kolor — bez tła:** sam znak w kolorze
  tekstu, jak każda ikona K1 — w ciemnym motywie biały, w jasnym ciemny; wszędzie: menu Start, pasek, pulpit, przełącznik
  okien, ramka okna, ekran „Uruchamiam…”, okienko „Którą sesję otworzyć?”, lista sekcji Ustawień (Ustawienia →
  Przeglądarka; decyzja właściciela 2026-12-20, #115).

## Motywy okien

| Rola | Jasny (domyślny) | Ciemny |
|---|---|---|
| tło okna | `#FAF9F6` | `#262523` |
| pole / karta | `#FFFFFF` | `#302F2C` |
| linia (włoskowata) | tekst 9–10% | tekst 9–10% |
| najechanie / zaznaczenie | `#F0EEE9` / `#EBE8E1` | `#32312E` / `#3A3834` |
| tekst: główny / drugorzędny / wyciszony | `#1F1E1C` / `#5E5C57` / `#8D8A84` | `#EEEBE5` / `#ABA79F` / `#7D7A73` |
| akcent (wypełnienie) / tekst na nim | `#BC5A37` / biały (kontrast 4,5:1) | `#D97757` / `#1F1E1C` |

## Typografia
IBM Plex Sans (13, 13 Medium, 15, 15 Medium) i IBM Plex Serif (24 — nagłówki; Light 64 — cyfry
zegara). Hierarchia rozmiarem i kolorem, nie grubością. ADR 0009.

## Ikony
Liniowe, jedna grubość (1,6 przy 24 px), kolor roli tekstu, rysowane w kodzie (`k1_ikona`):
zegar, notatki, ustawienia (suwaki), głośnik, zasilanie, restart, zamknij, minimalizuj, kłódka,
informacja, mysz, wygląd (obrazek), zasoby (ramka z pulsem), ekran (monitor).

## Karta klucza K1 przy starcie (0.29.0, ADR 0108)
Rysowana na hoście (`narzedzia/ekran_klucza.c`), pokazuje ją GRUB na czarnym ekranie: karta 920 × 648 px w ciemnym motywie, w czterech
wielkościach (100–300 %, największa, która się mieści), po polsku albo po angielsku. Znak K1 i „Jeszcze jeden krok: klucz K1” (Plex
Serif), dwa zdania, siedem kroków: numer w terakotowym kole, wiersz MokManagera w jego własnych kolorach (czarny pasek w niebieskiej
ramce, Plex Mono) i klawisze jako klawisze. Pod kreską to, co działa na karcie: Enter, L, B, W.

## „Twój komputer” (0.29.0, ADR 0111)
Krok karty powitalnej (640 × 520, jak reszta): u góry ramka z ikoną i jednym zdaniem — „Szybka grafika: tak / nie”, „Wirtualizacja
jest wyłączona”, „K1 wystartował bez UEFI” — pod nią tabelka: etykieta (`tekst3`) i wartość (Sans 15). Gdy K1 jeszcze pyta kartę: „Sprawdzam…”.

## Ekran ratunkowy (ADR 0058)
Pełny ekran w tle `K1_NOC` (bez tapety — tryb ratunkowy nie czyta ustawień ze skarbca): znak K1 i „Kons K1” w lewym górnym
rogu jak na ekranie hasła; kolumna 460 px na środku: „Tryb ratunkowy” (`K1_CZ_TYTUL`), zdanie o wersji, mniejsze „Twoje dane
są bezpieczne: ten tryb ich nie otwiera.”, cztery przyciski 44 px co 12 px (pierwszy — główny, terakota; reszta
obrysowane), wybrany klawiaturą ma obwódkę terakoty; pod nimi zdanie o raporcie (błąd — terakota); u dołu „Strzałki
wybierają, Enter zatwierdza.”. Po angielsku, gdy K1 jest po angielsku (język z grubenv). Zrzut: `build/testy/ratunek-ekran.png` (`test-ratunek.sh`). Menu GRUB-a — tekst konsoli firmware, biały na czarnym, bez polskich liter (GRUB z
Ubuntu nie ma czcionki dla trybu graficznego).

## Ekran awarii (ADR 0059)
Gdy K1 nie może wystartować (błąd krytyczny w initramfs albo init) albo jądro panikuje: rysuje jądro (`DRM_PANIC`,
„kmsg”) na obrazie, który karta już pokazuje — ciemne tło motywu (`0x262523`), tekst kremowy (`0xeeebe5`), czcionka jądra
8×16 bez polskich liter, wiersze od dołu ekranu, z czasem jądra na początku. K1 zostawia tylko swój opis: ramka z „=”,
„Kons K1 <wersja> nie moze wystartowac (blad krytyczny).”, „Powod (<program>): …”, dwa wiersze „co zrobić” (ponowne
uruchomienie samo, menu po dwóch nieudanych startach, Esc), „Zrob zdjecie tego ekranu”; pod nimi to samo krótko po angielsku
(tak wczesny ekran nie zna wybranego języka, ADR 0100) i wiersz paniki jądra.
Minuta, potem ponowne uruchomienie. Zrzut: `build/testy/wydanie-awaria.png` (`test-wydanie.sh`). Układu i czcionki nie zmienimy bez łatki jądra, tekst i kolory tak.

## Ekran „Wyłączanie”
Po „Wyłącz” albo „Uruchom ponownie” od razu, do końca: tło okna motywu (papier / noc) na cały ekran, na środku trzy kropki
(promień 5 px, co 20 px, 36 px nad środkiem) w kolorze akcentu, rozjaśniane po kolei (od 25 % do 100 % akcentu, obieg
1,5 s), pod nimi „Wyłączanie” albo „Ponowne uruchamianie” (Plex Serif 24, kolor tekstu, linia bazowa 40 px pod środkiem).
Bez kursora, bez innych zdań (Z2), bez paska postępu (czasu i tak nie znamy). Zablokowanie („Zablokuj”) go nie pokazuje. Rysuje ekran (`k1_wylaczanie`), wzorce `wylaczanie-jasny`, `wylaczanie-ciemny`.

## Kursor
Klasyczna strzałka: kremowe wypełnienie, ciemny obrys, lekki cień; przy wciśniętym przycisku —
wypełnienie w kolorze akcentu. Od 0.10.5 krok 4 nad chwytami ramki okna strefy — podwójna strzałka tego samego stylu
(↔, ↕, ↖↘, ↗↙).
Od 0.10.11 krok 2 (ADR 0051, decyzja D4 właściciela: A): gdy okno strefy jest na warstwie karty, kursor rysuje płaszczyzna
kursora karty — ten sam obraz kursora (strzałka, wciśnięta, podwójne strzałki), w tym samym miejscu; nie ma być widać
różnicy poza płynnością. Okno częściowo zasłonięte — K1 sam wraca do składania obrazu.

## Ekran powitalny (ADR 0101)
- **Karta 640 × 520** na środku ekranu, na tapecie, z cieniem okna; bez pasków i ikon. Od góry: znak K1 (44 px), tytuł (Plex Serif),
  jedno zdanie pod nim, dwa duże wybory 276 × 212 obok siebie, uwaga, na dole „Wstecz” z lewej i „Dalej” (akcent) z prawej.
- **Kroki:** „Witaj w K1” (karta „Polski” i karta „English”, każda we własnym języku), „Jasny czy ciemny?” (małe pulpity w obu
  motywach, narysowane tym samym kodem co prawdziwy), „Jak chcesz używać K1?” („Zainstaluj K1”, „Używaj z pendrive'a”), „Wszystko
  gotowe”. Wybrany ma obwódkę akcentu, jak miniatura tapety. Wybór działa od razu na całym ekranie.
- **Animacje:** przy starcie znak stoi tam, gdzie na ekranie startowym, i przesuwa się na kartę, która wchodzi pod nim (ok. sekundy);
  krok wsuwa się z boku, po którym leży, w 0,28 s; motyw zmienia się przez mieszanie obu kolorów. W spoczynku nic się nie rusza.
- **Instalator** ma tę samą wielkość co karta i staje dokładnie na jej miejscu — zmienia się tylko środek. Nie ma „Minimalizuj”,
  ma „Wróć”.
- **Na komputerze z K1** (ADR 0106): w kroku „Jak chcesz używać K1?” tytuł „Na tym komputerze jest już K1”, zdanie „Używasz go dalej czy
  zaczynasz od zera?” i karty „Zainstaluj od nowa” oraz „Użyj K1 z tego komputera” (wybrana); w ostatnim kroku „Otwórz K1”.
- Zrzuty: `build/testy/powitanie-*.png` (`test-powitanie.sh`).

## Język
- **Ustawienia → Wygląd**, pod tapetami: nagłówek „Język / Language” w obu językach naraz, segment „Polski | English” tej samej
  wielkości co „Jasny | Ciemny”, pod nim jedno małe zdanie o przeglądarce i aplikacjach.
- Po angielsku układ okien jest ten sam: tekst skraca się do miejsca, nie miejsce do tekstu. Zrzuty wszystkich okien:
  `build/testy/jezyk-*.png` (`test-jezyk.sh`).

## Instalator z mapą dysku
- Okno **640 × 520**. Nagłówek: „Zainstaluj Kons K1”, pod nim w dwóch liniach „Wybierz dysk. Na
  dysku z innym systemem K1 może zająć samo wolne miejsce, / a tamten system zostanie nietknięty (najmniej 16 GB wolnego
  miejsca).” (Sans 13, tekst drugi).
- **Karta dysku** (jak Ustawienia → Miejsce): ikona dysku, „Dysk NVMe · 512 GB” (Medium 15; od 999,5 GB — TB);
  pod nim **cienki pasek 10 px** na szerokość karty bez ikony: każda partycja tam, gdzie leży na dysku (najmniej 3 px),
  2 px przerwy, zaokrąglone końce; wolne miejsce — tor z kreskowaną górą i dołem (`tekst2`, krycie 120). Pod paskiem
  **legenda w dwóch kolumnach** (co 250 px, wiersz 22 px): kwadrat 10 px (zaokrąglenie 3) w kolorze grupy, „Windows 472 GB
  · BitLocker” (Sans 13, `tekst2`). Grupy i kolory — jedna tabela (`mapa_dysku.c`): Windows `#6F8FB3`, Odzyskiwanie
  Windows `#A9B8C8`, partycja z danymi `#C9A27E`, Linux `#8A9A7B`, macOS `#A67F8E`, nieznana `#9C9790`, Kons K1 — akcent,
  partycje startowe (EFI, zastrzeżona Microsoft) — `tekst3`, wolne miejsce — sam obrys. Rozmiary dziesiętne jak opis dysku
  („786 MB”, „3,4 GB”, „472 GB”). Dysk z K1 — linia „Jest na nim Kons K1 …” nad paskiem; dysk bez paska (pusty, MBR,
  tablica uszkodzona, brak mapy) — jedna linia, karta 60 px.
- **Ostatnia linia karty** (Sans 13): co K1 może zrobić na tym dysku („K1 zmieści się obok: 86 GB wolnego miejsca.”, „Obok się nie
  zmieści…”, ADR 0102). Kart jest tyle, ile dysków — lista przewija się z paskiem i zanikiem brzegów.
- **„Na pewno?”** (co zniknie): „Dysk NVMe · 512 GB. Zniknie wszystko, co na nim jest:”, pasek na całą szerokość, lista grup
  bez wolnego miejsca: kwadrat 12 px, „Windows (472 GB, zaszyfrowany BitLockerem)” (Medium 15), pod nim mała linia, co
  w niej jest; ostrzeżenie w `akcent_tekst`; pole „Wpisz USUŃ”. **„Anuluj” jest głównym przyciskiem**, „Usuń wszystko
  i zainstaluj” — zwykłym, z lewej, aktywny po wpisaniu „USUŃ”; Enter go nie naciska. Zrzuty wzorcowe: `instalator-lista-*`,
  `instalator-potwierdz-*` (rysowane na hoście, `podglad_instalatora`).

## Instalator obok innego systemu (ADR 0076)
- **„Gdzie zainstalować K1?”** (po „Zainstaluj” na dysku z innym systemem): tytuł, opis dysku (Sans 13, `tekst2`), pasek mapy
  na całą szerokość, pod nim **opcje jedna pod drugą** — karta 76 px co 84 px, zaokrąglenie 10, obrys 1 px (`tekst`, krycie
  36); kółko wyboru 16 px z lewej (wybrane: obrys i kropka 8 px w kolorze akcentu, tło `zaznaczenie`, obrys akcentu 1,5 px;
  najechanie — `najechanie`), tytuł Medium 15, pod nim opis Sans 13 w jednej albo dwóch liniach (`tekst2`). Opcja
  niedostępna (za mało miejsca) — tytuł `tekst3`, opis w `akcent_tekst`, nie da się jej wybrać. Przyciski: „Dalej” (główny,
  aktywny po wyborze) i „Wróć”. Dysk z K1 obok innego systemu: „Od nowa w miejscu K1”, „Usuń K1 z tego dysku”, „Cały dysk”.
- **„K1 obok innych systemów”**: dwie linie (Sans 15) „K1 zajmie wolne miejsce na dysku (X GB). / Windows i inne partycje
  zostaną nietknięte.”, pasek mapy; przy BitLockerze karta `pole` 92 px: „Najpierw zapisz klucz odzyskiwania
  BitLockera.” (Medium 15, `akcent_tekst`) i trzy małe linie, gdzie go znaleźć; potem **przełącznik** (jak w Ustawieniach)
  „Uruchamiaj K1 domyślnie” (Medium 15, wyłączony) z jedną małą linią, co to znaczy — zmienia się z przełącznikiem.
  Przyciski: „Zainstaluj” (główny — bez wpisywania, nic cudzego nie znika) i „Wróć”.
- **„Usuń K1 z tego dysku”**: ekran „Usunąć K1 z tego dysku?” z wpisaniem USUŃ (jak cały dysk): „Partycje K1 znikną, a ich
  miejsce (X GB) wróci jako wolne.”, „Windows i inne partycje zostają nietknięte.” (`tekst`), „Twoje pliki w K1, hasło
  i sesje przeglądarki znikną.” i „Tego nie da się cofnąć.” (`akcent_tekst`), przycisk „Usuń K1”; „Od nowa w miejscu K1” —
  ten sam ekran z „Na pewno?”; postęp „Usuwam K1”; „Gotowe”: „Kons K1 został usunięty
  z dysku. Jego miejsce jest wolne.” i podpowiedź „Rozszerz wolumin”.
- Zrzuty wzorcowe: `instalator-lista-*` (nowy nagłówek), `instalator-gdzie-*`, `instalator-obok-*`, `instalator-usun-*`
  (rysowane na hoście, `podglad_instalatora`).

## Gałąź aktualizacji (ADR 0090)
- **Ustawienia → Aktualizacje** (na dysku z zainstalowanym K1, `aktualizacje_galaz.c`): pod stanem aktualizacji i jego
  przyciskami włoskowata linia oddzielająca, etykieta „Gałąź aktualizacji” (Sans 13, `tekst2`) i lista rozwijana
  `k1_lista` na całą szerokość treści (jak listy w Ustawieniach → Ekran): „Główna” z dopiskiem „zalecana” oraz „Beta”
  z dopiskiem „nowości wcześniej, mogą mieć błędy”. Pod nią na dole sekcji zostaje przełącznik „Sprawdzaj sam”.
- **Pytanie przy wyborze Bety:** okienko w oknie Ustawień (420 × 196, wyśrodkowane poniżej paska tytułu, przyciemnienie
  tła okna jak w Sklepie): „Przełączyć na gałąź Beta?” (Medium 15), krótkie wyjaśnienie (Sans 13, `tekst2`) oraz
  przyciski „Anuluj” (zwykły) i „Przełącz na Betę” (główny, akcent). Esc albo kliknięcie poza okienkiem anuluje.
- **Powrót z Bety na Główną (D3):** bez pytania; gdy działa budowa Beta, a K1 słucha Głównej, pod polem listy pojawia
  się spokojne zdanie (Sans 13, `tekst2`): „Zostajesz przy <wersja> BETA. Następną wersję dostaniesz z gałęzi Głównej,
  gdy będzie nowsza.”.
- **Oznaczenie „BETA”:** budowa Beta (`K1_GALAZ=beta`, `K1_WERSJA_PELNA`) pokazuje dopisek „BETA” (np. „0.22.3 BETA”)
  w kafelku Ustawień → Aktualizacje, w Ustawieniach → Informacje, w menu Start (pole zmienne „Wersja” poszerzone do
  168 px), na ekranie ratunkowym i w raporcie na pendrive (dodatkowy wiersz „Gałąź: Główna / Beta”); okienko pulpitu
  i Ustawienia dopisują „BETA” przy pobieranej, pobranej i gotowej wersji z gałęzi Beta.
- Zrzuty wzorcowe (`scripts/test-aktualizacja-siec.sh`, przebieg 5 — jasny, ciemny i 150 %):
  `ustawienia-aktualizacje-dysk-*`, `ustawienia-aktualizacje-lista-*`, `ustawienia-aktualizacje-beta-pytanie-*`.
