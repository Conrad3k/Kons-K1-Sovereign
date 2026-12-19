# 0094. Własne wersje aplikacji ze Sklepu i katalog poza wydaniami K1

- Status: Przyjęty; wdrażany w 0.25.0
- Data: 2026-12-19
- Dotyczy: ADR 0066 pkt 5 i 6 (katalog Sklepu, aktualizacje obrazów w tle, robot — korekta: katalog i obrazy nie są już
  częścią wydania K1), ADR 0073 (zgodność bazy), ADR 0047 (robot aktualizacji — korekta: aplikacje mają własnego robota),
  ADR 0090 (gałąź Beta — katalog Bety w nowym miejscu)
- Prośba właściciela (2026-12-19): aplikacje ze Sklepu nie aktualizują się razem z K1, mają własne wersje i osobnego
  robota; nowa wersja aplikacji działa na wydanym już K1, bez nowej wersji K1.

## Kontekst
Do 0.24.x obraz każdej aplikacji ze Sklepu (Discord) budowało wydanie K1, a katalog Sklepu `k1-sklep.bin` (format 1) był
plikiem tego wydania: jedna zgodność bazy w nagłówku, wersja wydania, w którym leżą obrazy, adres obrazu
`download/k1-v<wersja>/k1-sklep-<obraz>.img`. Każda poprawka bibliotek Discorda w Debianie dawała więc wydanie robota
K1 (PATCH): nowy `k1.efi` do pobrania na każdym laptopie i ponowne uruchomienie — tylko po to, żeby zmienić warstwę jednej
aplikacji. Aplikacja nie miała własnej wersji; użytkownik widział tylko wersję K1.

## Decyzja
1. **Wersja aplikacji.** Każda aplikacja ze Sklepu ma własną wersję X.Y.Z w tabeli `strefy/sklep.txt` (wiersz: obraz,
   wersja, najstarsza wersja K1, na której działa — `0` każda —, suma SHA-256 wierszy pakietów `strefy/<obraz>.txt`).
   Tabela pakietów nie zmieni się bez nowej wersji (suma; `scripts/sprawdz-czytelnosc.py` punkt 15). Wersję podnosi
   `scripts/wersje-aplikacji.py --nowa` (robot: PATCH + 1; większą — człowiek). Lista aplikacji dalej tylko w `K1_STREFY`
   (kolumna `zrodlo` = `SKLEP`) — nowa aplikacja przychodzi z wydaniem K1, jej nowe wersje już nie.
2. **Stałe wydanie wstępne `k1-sklep`** (nigdy „latest”): katalogi gałęzi `k1-sklep2.bin` (Główna) i `k1-sklep2-beta.bin`
   (Beta, flaga `K1_SKLEP_BETA` w podpisanej części) i obrazy `k1-sklep-<obraz>-<pierwsze 16 cyfr skrótu głównego>.img`.
   K1 składa adres obrazu sam z nazwy obrazu w wierszu i linii z katalogu (`k1_sklep_cel_obrazu`) — żaden tekst z sieci
   nie trafia do adresu. Obraz o tej samej nazwie ma zawsze tę samą treść (nazwa z jego skrótu): stary K1 i nowy pobierają
   bez wyścigu, a podmiana wpisu nie podmienia bajtów pod obrazem, który ktoś właśnie pobiera.
3. **Katalog format 2** (`k1_sklep.h`): wpis 192 B — numer strefy, wersja aplikacji, najstarsza wersja K1, zgodność
   bazy (ADR 0073), linia obrazu; do 32 wpisów; jedna strefa najwyżej raz na zgodność bazy. Katalog trzyma wpisy obecnej
   zgodności i dwóch wcześniejszych (K1, który się jeszcze nie zaktualizował, dalej dostaje poprawki aplikacji dla swojej
   bazy). K1 bierze wpis swojej zgodności, gdy jest co najmniej tak nowy jak „od K1” (`k1_sklep_dla`); inaczej — „Potrzebna
   nowsza wersja K1”, jak dotąd. Podpis, 7 dni świeżości, czas serwera, zwłoka i aktualizacja w tle — bez zmian (ADR 0056,
   0066 pkt 6, 0074). K1 0.25 czyta tylko format 2.
4. **Workflow „Sklep — aplikacje”** (`.github/workflows/sklep.yml`) przy każdym wypchnięciu na `main` i `beta`, na prośbę
   robotów i raz dziennie: **plan** (`scripts/katalog-sklepu.py plan`: aplikacje bez wpisu swojej wersji dla zgodności
   bazy tego drzewa) → budowa tylko ich warstw (`scripts/zbuduj-aplikacje.sh`) → **złożenie** katalogu gałęzi od nowa
   (`zloz`: nowe wpisy, stare zgodności najwyżej dwie, aplikacje spoza `K1_STREFY` wypadają, zawsze świeży podpis) →
   najpierw obrazy, potem katalog → **sprzątanie** obrazów, których żaden katalog nie wymienia od ponad 8 dni (`sprzataj`,
   stan w `k1-sklep-odstawione.txt` wydania). Wszystko, co pisze do `k1-sklep`, idzie po kolei (jedna kolejka).
5. **Główna ma pierwszeństwo** (decyzja właściciela 2026-12-18): wersje aplikacji z katalogu Głównej trafiają do katalogu
   Bety (`odbij`), gdy Beta ma tę samą zgodność bazy i ten sam `scripts/zbuduj-strefe.sh`; wersja Bety nigdy się przy tym
   nie cofa (nowsza wersja Bety zostaje). Inaczej katalog Bety robi budowa Bety z jej drzewa.
6. **Robot aplikacji** (`.github/workflows/robot-aplikacje.yml`, `scripts/robot-aplikacje.sh`) raz dziennie odświeża tabele
   aplikacji na obrazie bazowym, który K1 już ma (`odswiez-strefe.py --tylko-aplikacje`; zależność od pakietu bazy
   z warunkiem wersji sprawdzana na wersji z bazy — `dpkg --compare-versions`; czego baza nie spełnia — „czeka na nowy obraz
   bazowy”, Issue); zmieniona tabela → nowa wersja aplikacji → gałąź `robot/aplikacje-…`, PR z etykietą „robot”,
   sprawdzenie „Sklep — aplikacje” na gałęzi (warstwa się buduje), scalenie do `main`, katalog. Zmienia tylko
   `strefy/<aplikacja>.txt` i `strefy/sklep.txt` — nigdy `VERSION` ani `CHANGELOG.md`. Obaj roboci są w jednej kolejce
   („robot”) i robią najwyżej jeden PR naraz.
7. **Robot K1** (ADR 0047) zmienia tabele aplikacji tylko razem z nowym obrazem bazowym (nowa zgodność): wtedy każda
   aplikacja dostaje nową wersję dla nowej bazy, a po scaleniu robot woła „Sklep — aplikacje” obok budowy wydania.
8. **Wydanie K1 nie niesie obrazów aplikacji ani katalogu formatu 2.** Dla K1 do 0.24.x wydanie Główne przenosi
   zamrożony `k1-sklep.bin` (format 1) z poprzedniego wydania — jego obrazy zostają w starych wydaniach, „Ogłoszenie
   dnia” podpisuje go dalej; `k1-galaz-beta` zostawia swój. Format 1 tylko czytamy i podpisujemy (`wydanie
   odswiez-sklep`, `na-bete`), nigdy go nie zmieniamy.
9. **Wersja w oknie:** nadzorca mówi oknu Sklepu i Ustawieniom → Aplikacje, która wersja aplikacji jest zainstalowana,
   a która jest w katalogu dla tego K1 (`SKLEP_WERSJA`, typ 278); okno Sklepu pokazuje „wersja X.Y.Z” obok nazwy
   aplikacji i „Wersja X.Y.Z pobiera się sama w tle.”, gdy w katalogu jest nowsza; Ustawienia → Aplikacje — wersję
   zainstalowaną.

## Konsekwencje
- Poprawka bibliotek aplikacji nie jest już wydaniem K1: laptopy pobierają tylko nową warstwę (kilka MB) w tle, bez
  ponownego uruchomienia K1; robot K1 wydaje tylko za jądro, przeglądarkę i obraz bazowy.
- Wersje aplikacji i K1 to dwa niezależne liczniki; CHANGELOG K1 nie wymienia wersji aplikacji (są w PR-ach robota
  aplikacji i w katalogu).
- Katalog ma limit 32 wpisów — przy trzech zgodnościach to ok. 10 aplikacji; więcej — nowy format (ADR).
- Do przeniesienia Bety do Głównej przebieg dzienny workflow nie istnieje (GitHub uruchamia harmonogram tylko z gałęzi
  domyślnej): katalog Bety odświeża każde wypchnięcie na `beta` i ręczne uruchomienie. Katalog starszy niż 7 dni nie
  zabiera zainstalowanych aplikacji — wstrzymuje tylko nowe instalacje i wersje.
- Test na hoście `test_katalog_sklepu` (plan, złożenie, nowe wersje, nowa zgodność, odbicie Głównej w Becie, sprzątanie,
  robot aplikacji), `test_sklep` i `fuzz_sklep` (format 2), `test_wydania` (wydanie K1 bez obrazów), `test_synchronizacja`
  (robot K1 i wersje aplikacji przy nowej bazie).

## Drzwi w jedną stronę
Brak. Skarbiec trzyma obraz aplikacji jak dotąd (te same obiekty i linia); Główna do 0.24.x dalej czyta swój katalog
formatu 1, który wydanie Główne przenosi dalej.

## Odrzucone
- **Katalog w każdym wydaniu K1, obrazy w osobnym wydaniu:** nowa wersja aplikacji dalej wymagałaby nowego wydania K1.
- **Wersja aplikacji = wersja K1, w której ją zbudowano:** nie mówi nic użytkownikowi i rośnie przy każdym wydaniu robota.
- **Adres obrazu w katalogu:** tekst z sieci w adresie (ADR 0066 pkt 5 go zabrania) — K1 składa adres sam.
- **Jedno stałe miejsce na obraz (`k1-sklep-<obraz>.img` podmieniany):** K1 pobierający w trakcie podmiany dostałby
  bajty innej wersji, niż mówi linia (zły blok → kod 9 i ponowne pobranie); nazwa ze skrótu tego nie ma.
