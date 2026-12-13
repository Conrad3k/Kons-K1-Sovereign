# 0089. Skalowanie interfejsu: skala automatyczna z gęstości ekranu i wybór 75–150 %

- Status: Przyjęty; wdrożony w 0.21.0 (plan 0.21.0 — w historii git)
- Data: 2026-12-11
- Dotyczy: ADR 0008 (przybornik i protokół okien), ADR 0009 (czcionki wypalane przy budowie), ADR 0045 (opis
  ekranu dla testów), ADR 0042 (strefy), `docs/WYGLAD.md` (siatka 4 px)

## Kontekst
Interfejs K1 rysuje się zawsze 1:1: przycisk 36 px, tekst 15 px, pasek górny 32 px — na każdym ekranie tyle samo
pikseli. Na IdeaPadzie 110 (15,6″, 1366 × 768, ok. 100 pikseli na cal) wygląda to dobrze, a proporcje są duże, bo
pikseli jest mało. Na Zephyrusie G14 (14″, 2560 × 1600, ok. 216 pikseli na cal) ten sam interfejs ma ponad dwa razy
mniejsze litery, na ekranie 4K jest bardzo drobny (przegląd 0.20.7).

Prośba właściciela (2026-12-11, temat wersji 0.21.0): K1 ma się skalować tam, gdzie interfejs jest za mały, ale nie
do proporcji IdeaPada — większa rozdzielczość ma dalej dawać „mniejszy” interfejs i więcej miejsca. Domyślnie
automatycznie, w Ustawieniach → Ekran wybór w zakresie 75–150 %.

Jak dziś powstaje obraz: każdy klient ekranu (gui, aplikacje, logowanie, ekran zabezpieczeń) rysuje swoje powierzchnie
w przyborniku (`k1_rysuj.c`, `k1_ikony.c`, `k1_okno.c`) — prostokąty i kształty z funkcji odległości (gładkie krawędzie
w każdym położeniu), ikony liniowe w siatce 24 × 24 skalowane do rozmiaru, tekst z czcionek wypalonych przy budowie
w sześciu stylach (13, 15, 24 i 64 px; ok. 73 KB bitmap). Ekran składa powierzchnie w pikselach karty i sam rysuje
kilka rzeczy (ramka okna strefy, pigułka głośności, pasek pełnego ekranu, kursor, „Wyłączanie”). Strefy rysują własnym
oprogramowaniem (Firefox, Discord) w buforze o rozmiarze okna w pikselach karty.

## Decyzja
1. **Dwie jednostki.** **Piksel ekranu** — piksel karty, jak dziś. **Piksel interfejsu** — jednostka, w której
   aplikacje K1, gui i ekran opisują swój układ (wszystkie dzisiejsze stałe: 36 px przycisku, 32 px paska, siatka
   4 px). Przy skali 100 % oba są równe — obraz co do piksela taki sam jak przed 0.21.0 (pilnują tego zrzuty wzorcowe).
2. **Skala to jedna liczba dla całego ekranu:** 75, 100, 125 albo 150 (%). Kroki co 25 % — siatka 4 px przechodzi
   wtedy w całe piksele ekranu (3, 4, 5, 6 px), krawędzie sąsiednich elementów się nie rozjeżdżają, a czcionek
   jest tylko cztery komplety. Inne kroki (co 5 %, 175–200 %) — osobna decyzja, gdy właściciel ich zechce.
3. **Skala automatyczna** (domyślna) liczona przez ekran z rozmiaru ekranu w milimetrach (EDID, `mm_width`/`mm_height`
   złącza DRM) i jego rozdzielczości — czysta funkcja `k1_skala_auto` w `src/wspolne/` z testem na hoście:
   - gęstość = piksele na cal w poziomie; wzorzec 100 % = 100 pikseli na cal (IdeaPad 110);
   - skala surowa = **pierwiastek kwadratowy** ze stosunku gęstości do wzorca: interfejs rośnie, ale tylko o połowę
     różnicy gęstości (w skali logarytmicznej) — wyższa rozdzielczość dalej daje mniejszy interfejs i więcej miejsca;
   - zaokrąglenie do najbliższego kroku 100 / 125 / 150 (automat nigdy nie daje 75 % ani ponad 150 %);
   - **ekran w pikselach interfejsu nie mniejszy niż 1280 × 720** — inaczej krok niżej (niskie rozdzielczości zostają
     przy 100 %);
   - bez wiarygodnego rozmiaru w EDID (0, ponad 2 m, proporcje sprzeczne z rozdzielczością — rzutniki, część maszyn
     wirtualnych) gęstość zastępuje wysokość ekranu: skala surowa = pierwiastek z (wysokość / 768).
   Co wychodzi: IdeaPad 110 (100 ppi) 100 %; X230 (12,5″ 1366 × 768, 125 ppi) 100 % (surowa 1,12; przy 125 % nie
   zmieściłoby się też 1280 × 720); 15,6″ 1920 × 1080 (141 ppi) 125 %; Zephyrus G14 (216 ppi) 150 % — interfejs na nim fizycznie ok. 0,7
   wielkości z IdeaPada; 27″ 2560 × 1440 (109 ppi) 100 %; 27″ 4K (163 ppi) 125 %; 15,6″ 4K (282 ppi) 150 %; QEMU
   (EDID 100 ppi) 100 % — testy dalej w 100 %.
4. **Wybór użytkownika:** „Automatycznie (N %)”, 75, 100, 125, 150 % w Ustawieniach → Ekran (nowy klucz
   `K1_UST_SKALA`: 0 = automatycznie albo procent). Krok, przy którym ekran w pikselach interfejsu byłby mniejszy niż
   **1024 × 640** (najmniej, przy czym mieszczą się okno Ustawień i paski), jest nieaktywny z krótkim wyjaśnieniem. Wybór
   zapisuje ekran w skarbcu razem z innymi ustawieniami ekranu. Przed odblokowaniem skarbca (ekran hasła, tryb
   ratunkowy, instalacja z pendrive'a) obowiązuje skala automatyczna.
5. **Ekran jest właścicielem skali:** liczy skalę obowiązującą (wybór albo automat), wysyła ją klientom jako
   ustawienie (`K1_UST_SKALA_EKRANU`, nadaje tylko ekran — jak `K1_UST_ZDJECIE`), a po zmianie wysyła ponownie `WITAJ`
   — klienci układają się od nowa, jak po zmianie rozdzielczości.
6. **Protokół okien zostaje w pikselach ekranu.** Przeliczenie robi przybornik na brzegu klienta (`k1_klient.c`): rozmiar
   ekranu z `WITAJ`, położenia `WSKAZNIK`, `PRZEWIN`, `UPUSZCZANIE` → piksele interfejsu; rozmiary powierzchni,
   `ZATWIERDZ`, `PRZESUN`, elementy opisu ekranu → piksele ekranu. VMM strefy i ekran dalej mówią jednym językiem
   pikseli karty, a testy klikają po nazwach jak dziś (opis ekranu jest w pikselach ekranu).
7. **Rysowanie w przyborniku przelicza samo.** Proces ma jedną skalę (`k1_skala`, ustawia ją `k1_klient` — w ekranie
   sam ekran); funkcje rysowania biorą piksele interfejsu i rysują w pikselach ekranu. Krawędzie liczone osobno
   (`round(x·s)`, `round((x+w)·s)`) — bez szczelin między sąsiednimi prostokątami; linie 1 px zostają co najmniej
   1 px. `k1_tekst_szer` zwraca szerokość w pikselach interfejsu. Zdjęcia, miniatury i wykresy (Podgląd, Pliki,
   Ustawienia → Wygląd, Zasoby) rysują się w pikselach ekranu — przy 150 % ostrzej, nie rozciągnięte. Składanie
   powierzchni (`k1_skladaj`) i tapety (`k1_rysuj_tlo`) pracują w pikselach ekranu jak dziś.
8. **Czcionki: cztery komplety wypalone przy budowie** (ADR 0009 bez zmian — nic nie czyta plików czcionek w czasie
   pracy): tabela stylów `K1_STYLE` (`k1_czcionka.h`, czyta ją `narzedzia/czcionki.c`) × skale 75/100/125/150 (litery w dokładnym rozmiarze, np. 13 px przy 150 % to 19,5 px; odstępy
   między literami — z kompletu 100 % razy skala, więc tekst ma w każdej skali tę samą szerokość w pikselach interfejsu
   co przy 100 % — inaczej zaokrąglanie odstępów do pełnych pikseli poszerzało go do 7 % i „Przeglądarka” nie mieściła
   się pod ikoną pulpitu; od kroku 5); razem ok.
   400 KB bitmap w każdym programie z oknem. Gdy rozmiar obrazu zacznie przeszkadzać — jeden plik czcionek w rdzeniu
   dawany przez nadzorcę jako deskryptor (osobny ADR).
9. **Strefy:** obraz strefy zostaje w pikselach ekranu (ostry). Ramkę okna strefy rysuje ekran w skali. Aplikacja
   w strefie dostaje skalę przy starcie sesji — Firefox `layout.css.devPixelsPerPx`, Discord (Electron)
   `--force-device-scale-factor` — przez VMM i `gosc`; zmiana skali obejmuje sesję po jej ponownym otwarciu (K1 o tym
   mówi). Zmiana bez ponownego otwarcia (`wp_fractional_scale_v1` w kompozytorze strefy) — „Później”.
10. **Bez zmian widocznych przed wydaniem:** kroki planu wchodzą do `main` ze skalą 100 % (robot wydaje z `main`
    codziennie); skala automatyczna i wybór włączają się w jednym kroku na końcu, gdy każda część K1 rysuje w skali.
    Do tego czasu ekran tylko liczy skalę automatyczną i zapisuje ją w logu (raport K1) — właściciel sprawdza na swoich
    laptopach, co by wyszło.

## Odrzucone
- **Powiększanie gotowego obrazu w ekranie** (klient rysuje w 100 %, ekran rozciąga): rozmyte litery przy 125 %
  i 150 %, a przy 75 % nieczytelne. Najprostsze, ale nie „fajne”.
- **Protokół okien w pikselach interfejsu** (ekran przelicza): ekran musiałby osobno traktować klientów K1 i strefy
  (te zostają w pikselach karty), a każdy komunikat z położeniem miałby dwa znaczenia.
- **Rasteryzacja czcionek w czasie pracy** (dowolna skala): obca biblioteka czytająca pliki czcionek w każdym procesie
  z oknem — wbrew ADR 0009.
- **Pełne wyrównanie gęstości** (skala = gęstość / 100, jak „ten sam rozmiar fizyczny wszędzie”): Zephyrus dostałby
  ok. 215 % i proporcje IdeaPada — wbrew prośbie właściciela.

## Skutki
- Zmiana dotyka każdego programu z oknem, ale w jednym miejscu (przybornik) — aplikacje dalej piszą układ w stałych
  jak dziś; ręcznie poprawiane są tylko miejsca, które piszą piksele wprost (zdjęcia, miniatury, wykresy) albo
  wymiarują okno względem ekranu.
- Obraz rdzenia rośnie o czcionki (ok. 0,3 MB bitmap na program z oknem, dobrze się kompresują).
- Zrzuty wzorcowe 100 % zostają bez zmian i pilnują kroków; nowe wzorce 125 % i 150 % zatwierdza właściciel.
- Pulpit: liczba kolumn i wierszy ikon zależy od ekranu w pikselach interfejsu; ikony poza siatką przechodzą na
  najbliższe wolne pola (rozmieszczenie w skarbcu zostaje w polach, nie w pikselach).
