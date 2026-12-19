# Komponent: Sklep — katalog, instalacja i usuwanie aplikacji ze Sklepu

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE (0.14.0 krok 2a; krok 2b — aktualizacje obrazów w tle, Ustawienia → Aplikacje, robot; 0.25.0 — własne wersje aplikacji, katalog w wydaniu `k1-sklep`, robot aplikacji); PRZETESTOWANE: `scripts/test-sklep.sh`, `test_sklep`, `fuzz_sklep`, `test_katalog_sklepu`, `test_komunikat`, `test_sesje` |
| **Kod** | nadzorca `src/nadzorca/sklep_katalog.c` (katalog, stan), `sklep.c` (prace na obrazie w skarbcu — kroki), `sklep_spis.c` (spis zainstalowanych, sprzątanie po przerwanej pracy), `sklep_obrazy.c` (z którym obrazem startuje aplikacja: instalacja, usunięcie, aktualizacja w tle, pierwszy start nowego obrazu), `sklep_okno.c` (kanał okna Sklepu, gui i Ustawień); czyste `k1_sklep_miejsca` (`k1_sklep.c`); Ustawienia `src/aplikacje/ustawienia/aplikacje_sklep.c`; robot K1 `scripts/robot.sh` (część b2), robot aplikacji `scripts/robot-aplikacje.sh` + `.github/workflows/robot-aplikacje.yml`; wersje aplikacji `strefy/sklep.txt` (`scripts/wersje-aplikacji.py`); katalog i obrazy — `.github/workflows/sklep.yml`, `scripts/katalog-sklepu.py`, `scripts/zbuduj-aplikacje.sh`; program zapisujący `src/instalator/siec.c` (tryb `SKLEP`); format `src/wspolne/k1_sklep.{h,c}`, `k1_sklep_podpis.c`; okno `src/aplikacje/sklep/`; pulpit `src/gui/sklep.c`; narzędzie `narzedzia/wydanie.c` (`sklep`, `odswiez-sklep`) |
| **Decyzje** | ADR 0064 (aplikacje ze Sklepu), ADR 0066 pkt 4 (obraz w skarbcu, drzewo w VMM-ie), pkt 5 (katalog, T5, T6; D1–D3) i pkt 6 (aktualizacje obrazów w tle, Ustawienia → Aplikacje, robot), ADR 0056 (łańcuch wydań: podpis, 7 dni, zwłoka 20 minut), ADR 0046 („Sprawdzaj sam”), ADR 0094 (własne wersje aplikacji, katalog format 2 w wydaniu `k1-sklep`) |

## Cel
Jedyna droga obcej aplikacji do K1 (ADR 0064 pkt 2). Aplikacja ze Sklepu to wiersz `K1_STREFY` z kolumną `zrodlo` =
`SKLEP` — numer, zgody, pamięć, ikona, kolor są w kodzie K1. Z sieci przychodzi tylko **obraz** (warstwa na obrazie
bazowym), a to, który obraz jest właściwy, mówi **katalog Sklepu** — podpisany kluczem wydań plik w wydaniu na GitHubie.

## Katalog Sklepu (format 2 od 0.25.0, `k1_sklep.h`; ADR 0094)
- **Wersja aplikacji:** każda aplikacja ze Sklepu ma własną wersję X.Y.Z w `strefy/sklep.txt` (obraz, wersja, najstarsza
  wersja K1 — `0` każda —, suma wierszy pakietów `strefy/<obraz>.txt`; tabela nie zmieni się bez nowej wersji —
  `sprawdz-czytelnosc` punkt 15). Nową podnosi `scripts/wersje-aplikacji.py --nowa OBRAZ [WERSJA]` (robot: PATCH + 1).
- **Gdzie:** stałe wydanie wstępne **`k1-sklep`** (nigdy „latest”): `k1-sklep2.bin` — katalog Głównej, `k1-sklep2-beta.bin`
  — katalog Bety (flaga `K1_SKLEP_BETA`, ADR 0090 pkt 8), obrazy `k1-sklep-<obraz>-<16 cyfr skrótu głównego>.img`.
  Adresu obrazu w katalogu nie ma: K1 składa go z nazwy obrazu w wierszu `K1_STREFY` i linii z katalogu
  (`k1_sklep_cel_obrazu`; żaden tekst z sieci nie trafia do adresu). Obraz o danej nazwie ma zawsze te same bajty.
- **Format 2:** nagłówek 128 B (format, liczba wpisów do 32, czas podpisu, id klucza, flagi), po 192 B na wpis: numer
  strefy (rosnąco), **wersja aplikacji**, najstarsza wersja K1, **zgodność bazy** (ADR 0073), linia obrazu
  (`k1_obraz_strefy.h`: skrót główny drzewa, bloki, bajty — to samo, co sprawdza VMM); na końcu podpis EdDSA. Jedna
  strefa najwyżej raz na zgodność bazy — w czasie zmiany obrazu bazowego katalog ma wpisy obecnej zgodności i dwóch
  wcześniejszych (K1, który się jeszcze nie zaktualizował). K1 bierze wpis swojej zgodności, gdy sam jest co najmniej tak
  nowy jak „od K1” (`k1_sklep_dla`).
- **Format 1** (`k1-sklep.bin` wydania K1, 0.14.0–0.24.x: jedna zgodność i wersja wydania w nagłówku, obrazy
  `download/k1-v<wersja>/k1-sklep-<obraz>.img`): K1 0.25 go nie czyta. Dla K1 do 0.24.x wydanie Główne przenosi zamrożony
  plik z poprzedniego wydania (`k1.yml`), „Ogłoszenie dnia” podpisuje go co dzień od nowa (`wydanie odswiez-sklep`),
  `k1-galaz-beta` zostawia swój; jego zamrożony czytnik — `testy/host/zgodnosc/`.
- **Kto go robi:** workflow „Sklep — aplikacje” (`.github/workflows/sklep.yml`) przy każdym wypchnięciu na `main`
  i `beta`, na prośbę robotów i raz dziennie (Główna, potem Beta):
  1. `scripts/katalog-sklepu.py plan` — aplikacje, które nie mają w katalogu gałęzi wpisu swojej wersji dla zgodności bazy
     tego drzewa; Beta najpierw bierze nowsze wpisy Głównej tej samej zgodności (`odbij`, wersja Bety się nie cofa);
  2. budowa tylko ich warstw: `scripts/zbuduj-aplikacje.sh` (programy strefy, Mesa, FFmpeg, `zbuduj-strefe.sh`, zgodność
     bazy w `build/wynik/strefa-baza.zgodnosc`);
  3. `zloz` — katalog gałęzi od nowa (nowe wpisy, najwyżej dwie stare zgodności, aplikacje spoza `K1_STREFY` wypadają,
     świeży podpis kluczem wydań; bez klucza — odmowa); najpierw obrazy, potem katalog;
  4. Główna: jej wpisy trafiają też do katalogu Bety, gdy Beta ma tę samą zgodność bazy i ten sam `zbuduj-strefe.sh`
     (Główna ma pierwszeństwo);
  5. `sprzataj` — obraz, którego żaden katalog nie wymienia od ponad 8 dni, znika z wydania (stan:
     `k1-sklep-odstawione.txt`; katalog jest ważny 7 dni).
  Inna gałąź (robot aplikacji przed scaleniem) — tylko budowa warstw, bez klucza i bez wydania. Błąd na `main` albo `beta`
  → Issue „robot”. Do przeniesienia Bety do Głównej przebiegu dziennego nie ma (harmonogram działa tylko z `main`).

## Sprawdzanie katalogu (nadzorca `sklep_katalog.c`)
1. **Kiedy:** 60 s po tym, jak K1 ma sieć, potem co 6 godzin; gdy otwiera się okno Sklepu, a ostatnie sprawdzenie było
   ponad 10 minut temu; po zwłoce nowego obrazu; po nieudanym — za 10 minut. Nigdy razem z inną pracą strefy pobierania
   albo programu zapisującego (aktualizacje, obraz aplikacji).
2. **Jak:** strefa pobierania pobiera katalog gałęzi (`download/k1-sklep/k1-sklep2.bin`, Beta: `…/k1-sklep2-beta.bin`;
   `K1_SKLEP_CEL`) z pierwszego źródła wydań, które go ma (od 0.20.0 jedno — `Kons-K1-Sovereign`, `K1_WYDANIA`, ADR 0087),
   do pary gniazd, program zapisujący w trybie
   `SKLEP` (`K1_INST_SIEC_SKLEP`) czyta ją: stopka strefy (czas serwera HTTPS), format, **podpis kluczem wydań** (wersja
   deweloperska — bez podpisu, tylko w teście Sklepu), świeżość (podpisany najwyżej 7 dni przed czasem serwera). Przyjęty
   katalog i czas serwera trafiają do memfd; nadzorca czyta go tym samym parserem.
3. **Zwłoka (ADR 0056, D1: A):** obraz, który K1 widzi pierwszy raz, czeka 20 minut (czas serwera); dopiero następny
   katalog, który wciąż go ma, potwierdza go — wtedy „Zainstaluj”. Obraz, którego katalog już nie ma, jest zapominany.
   Co K1 widział, trzyma w pamięci: po restarcie niezainstalowany obraz czeka od nowa.
4. **Niezgodny obraz bazowy (T6, ADR 0073):** katalog nie ma wpisu dla **zgodności bazy** tego K1
   (`/rdzen/strefy/baza.zgodnosc`) albo wpis chce nowszego K1 („od K1”) — aplikacja czeka na aktualizację K1 („Potrzebna nowsza wersja K1”, „Zainstaluj” wyszarzony). Zgodność liczy
   `scripts/zgodnosc-bazy.py` z wydania Debiana i nazw pakietów `strefy/baza.txt` (bez wersji): wydania robota jej nie
   zmieniają, więc starszy K1 instaluje aplikacje z najnowszego katalogu. Do 0.14.3 było tu skrótem obrazu bazowego,
   który zmieniał się przy każdym wydaniu.
5. Wpis strefy, która nie jest wierszem `SKLEP` w tym K1 — pominięty (nowa aplikacja przychodzi z wydaniem K1).

## Instalacja i usuwanie (nadzorca `sklep.c`)
- **Zainstaluj** (okno Sklepu albo program testowy): tylko obraz potwierdzony w katalogu przyjętym w ostatniej dobie.
  Linia z katalogu → strefa pobierania pobiera obraz → nadzorca tnie bajty na kawałki po 1 MiB w skarbcu (kanał obrazu,
  ADR 0066 pkt 4) → na końcu linia (`K1_OB_OBRAZ_SKROT`): zainstalowana. Postęp (procent) idzie do okna. Brak miejsca w
  skarbcu, przerwane pobieranie — zapisane kawałki usunięte, okno mówi dlaczego.
- **Usuń** (D3: A): najpierw linia, potem kawałki; z polem „Usuń też dane aplikacji” — także dysk strefy w skarbcu
  (`strefa_dane_usun`, jak „Wyczyść dane sesji”).
- **Spis:** raz po starcie nadzorca czyta ze skarbca linię każdej aplikacji ze Sklepu — wie, co jest zainstalowane.
  Czyta dopiero z otwartego skarbca (na dysku albo w pamięci — `k1_sklep_spis_mozna`), nigdy w czasie, gdy skarbiec czeka
  na hasło; nowy skarbiec (późna K1-DANE, „Zablokuj”) — spis od nowa. Odczyt, który skarbiec kończy błędem innym niż
  „nie ma takiego obiektu”, przerywa pracę (spis spróbuje znowu) — nigdy nie znaczy „nie zainstalowana” (0.19.0: do niej
  sprzątanie po spisie z zablokowanego skarbca usuwało obraz Discorda po każdym starcie z hasłem). Tę
  linię daje VMM-owi (fd 12) przy starcie aplikacji: przyszła z podpisanego katalogu przy instalacji i pisze ją tylko
  nadzorca, więc aplikacja startuje także bez sieci. Zanim spis jest gotowy, nadzorca nie mówi gui ani oknu nic o stanie.
- **Otwórz:** okno Sklepu prosi `URUCHOM_STREFE` c = 0 — tylko dla zainstalowanej aplikacji ze Sklepu.
- **Prace** (od kroku 2b): każda praca to lista kroków na obiektach obrazu (`sklep_wew.h`): usuń obiekt, usuń kawałki
  miejsca (od ostatniego w dół — przerwa zostawia kawałki 0..k, nigdy dziurę), zapisz znacznik, pobierz do miejsca
  (linia na końcu), przeczytaj obiekt. Jedna naraz, nigdy razem ze strefą pobierania ani programem zapisującym.
  „Zainstaluj” i „Usuń” z okna albo z Ustawień, gdy trwa inna praca (np. aktualizacja w tle), czekają na jej koniec.

## Aktualizacje obrazów w tle (krok 2b, ADR 0066 pkt 6)
- **Dwa miejsca** w skarbcu (`k1_ob_obrazu(m, i)`, m = 0, 1): obraz, z którym aplikacja startuje, i **nowy obraz**.
  Znacznik `K1_OB_OBRAZ_NOWY` (1 bajt: miejsce nowego) jest tylko w czasie pobierania i próby.
- **Kiedy:** przyjęty katalog ma dla zainstalowanej aplikacji inną linię obrazu (dla tego obrazu bazowego; od 0.14.6 od razu,
  bez zwłoki 20 minut — ADR 0074) i włączone jest „Sprawdzaj sam” (to samo ustawienie co aktualizacje K1,
  ADR 0046). Nadzorca zapisuje znacznik, potem pobiera obraz do drugiego miejsca (linia na końcu); aplikacja w tym czasie
  działa ze starego. Nieudane pobranie — kawałki i znacznik usunięte, następna próba za 10 minut.
- **Pierwszy start nowego obrazu:** przy następnym otwarciu nadzorca daje VMM-owi linię nowego obrazu (VMM sam znajduje
  miejsce po linii). Pierwszy obraz gościa w oknie (`STREFA_OBRAZ_W_OKNIE`) = dobry: **zamiana** — linia starego,
  znacznik, kawałki starego usunięte. Zły obraz (kod 9 albo 3) albo awaria maszyny (6, 7) przed pierwszym obrazem —
  **powrót**: nowy obraz usunięty, aplikacja otwiera się od razu ze starym, bez okienka. Obraz po awarii nie jest
  pobierany znowu, póki katalog nie poda innego (w pamięci: po restarcie K1 próbuje raz jeszcze); zły obraz — znowu za
  10 minut. Zamknięcie przed pierwszym obrazem albo brak pamięci — próba przy następnym otwarciu.
- **Katalog ma jeszcze inny obraz** niż czekający (albo wrócił do zainstalowanego): czekający jest usuwany, potem
  pobierany ten z katalogu.
- **Po starcie** (`sklep_spis.c`, czysta reguła `k1_sklep_miejsca`): nadzorca czyta linie obu miejsc i znacznik; z nich
  wie, z którym obrazem aplikacja startuje i czy nowy czeka na próbę. Co zostało po przerwanej pracy (wyłączony prąd), usuwa
  (`P_SPRZATAJ`; kawałki miejsca bez linii tylko, gdy jest kawałek 0).
- Okno Sklepu i pulpit tego nie pokazują (aplikacja jest „zainstalowana” przez cały czas); log nadzorcy — tak.

## Ustawienia → Aplikacje (krok 2b)
Gdy jest zainstalowana choć jedna aplikacja ze Sklepu, sekcja Aplikacje ma zakładki „Ze Sklepu | Otwieranie plików”
(bez niej wygląda jak dotąd). Karta każdej aplikacji (`aplikacje_sklep.c`): kolor i nazwa, „Zajmuje ok. N MB. Ma dostęp do:
…” (zgody z wiersza, tylko do odczytu), „Pamięta | Zapomina” (dysk aplikacji w skarbcu — te same ustawienia co sesje
przeglądarki: `STREFA_TRWALOSC`, `sesja_jest` w `sesje.h`; aplikacja ze Sklepu nie ma nazwy sesji), „Szybka grafika i
filmy” (tylko gdzie karta może), od 0.14.0 krok 4 „Mikrofon” (tylko wiersz ze zgodą `MIKROFON` — Discord;
`STREFA_GRAFIKA` b = `K1_PRZEL_MIKROFON` jak w sesjach przeglądarki; **włączony po każdej instalacji** — D5,
`sesja_zainstalowana`; opis karty w dwóch wierszach: „Zajmuje ok. N MB.” i „Ma dostęp do: …”), „Usuń…” (na karcie: „Usuń też dane aplikacji”, domyślnie odznaczone — D3: A;
`URUCHOM_STREFE` c = `USUN` na fd 4, przyjmuje `wifi.c` → `sklep_prosba`). Stan aplikacji (`SKLEP_STAN`) nadzorca wysyła
też do Ustawień. Zmiana działa od następnego otwarcia aplikacji.

## Roboci (ADR 0064 pkt 6, od 0.25.0 — ADR 0094)
- **Robot aplikacji** (`.github/workflows/robot-aplikacje.yml`, `scripts/robot-aplikacje.sh`, raz dziennie): tabele
  pakietów aplikacji (`strefy/<aplikacja>.txt`, korzenie — `APLIKACJE` w `scripts/odswiez-strefe.py`) na obrazie bazowym,
  który K1 już ma (`--tylko-aplikacje`; zależność od pakietu bazy z warunkiem wersji sprawdzana na wersji z bazy — czego
  baza nie spełnia, czeka na nowy obraz bazowy); zmieniona tabela → nowa wersja aplikacji (PATCH + 1) → PR z etykietą
  „robot”, sprawdzenie „Sklep — aplikacje” na gałęzi robota (warstwa się buduje), scalenie do `main`, „Sklep — aplikacje”
  na `main` (obraz i wpis w katalogu). Bez nowej wersji K1: `VERSION` i `CHANGELOG.md` się nie zmieniają. Błąd jednej
  aplikacji (np. pakiet zniknął z Debiana) — jej tabela zostaje, Issue „robot” z nazwą aplikacji, reszta idzie dalej.
- **Robot K1** (ADR 0047) zmienia tabele aplikacji tylko razem z nowym obrazem bazowym (nowa zgodność): każda aplikacja
  dostaje wtedy nową wersję dla nowej bazy, a po scaleniu robot woła „Sklep — aplikacje” obok budowy wydania; katalog
  zostawia wpisy starej zgodności dla K1, który się jeszcze nie zaktualizował.
- Obaj roboci są w jednej kolejce (concurrency „robot”) i robią najwyżej jeden PR naraz.

## Stan aplikacji (`SKLEP_STAN`)
Do okna Sklepu (fd 4) i do gui (fd 5), gdy się zmienia: `BRAK` (nie ma w katalogu i nie jest zainstalowana — okno jej nie
pokazuje), `DO_INSTALACJI` (od 0.14.6 od razu po przyjęciu katalogu — ADR 0074; numer 1, dawne `CZEKA`, odrzucany), `INNA_BAZA`, `POBIERA` (d = procent), `ZAINSTALOWANA`, `USUWA`;
c = MiB obrazu; e = co poszło źle ostatnio (`MIEJSCE`, `POBIERANIE`, `OBRAZ`). Stan katalogu (`SKLEP_KATALOG`,
tylko do okna): `NIE_MA`, `SPRAWDZA`, `DOBRY`, `STARY`, `BLAD`; b = 1 — K1 ma sieć.
**`SKLEP_WERSJA`** (0.25.0, ADR 0094; do okna Sklepu — fd 4 — i Ustawień, gdy się zmienia): a = strefa ze Sklepu, b = wersja
zainstalowanego obrazu (0 — nie zainstalowana albo katalog jej już nie wymienia), c = wersja w katalogu dla tego K1 (0 —
brak); wersja to a<<16 | b<<8 | c jak w katalogu. Okno Sklepu pokazuje „wersja X.Y.Z” obok nazwy i „Wersja X.Y.Z pobiera się
sama w tle.”, Ustawienia → Aplikacje — wersję zainstalowaną.
Pierwsze typy komunikatów ponad 255 (od wersji 2 komunikatu typ ma 16 bitów — zmiana zaraz po kroku 2a); `URUCHOM_STREFE`
z polem d (z danymi) zostaje.

## Granica zaufania
- Katalog i obraz to bajty z sieci. Katalog sprawdza program zapisujący w swojej klatce (podpis, format, świeżość), obraz —
  VMM aplikacji blok po bloku przy każdym odczycie (ADR 0066 pkt 4). Nadzorca (root bez klatki) czyta tylko katalog
  przyjęty przez program zapisujący, tym samym parserem z fuzzingiem; obrazu nie czyta wcale.
- Katalog nie daje aplikacji niczego: zgody, pamięć, numer i UID są w wierszu w kodzie K1 (ADR 0064 pkt 3).
- Okno Sklepu nie widzi katalogu ani obrazu; może prosić tylko o instalację, usunięcie i otwarcie aplikacji ze Sklepu.

## Testy
- Host: `test_sklep` (katalog zbudowany i przeczytany, NEGATYWNE: zmieniony bajt, inny klucz, bez podpisu, długości, format,
  kolejność i powtórzenie stref, strefa 0 i ponad 255, zła linia, linia miejsca A/B, NUL w linii, bajty za linią, za dużo
  wpisów; świeżość; skrót bazy), `fuzz_sklep`, `test_komunikat` (pola d `URUCHOM_STREFE`, `STREFA_STAN` Sklepu i katalogu).
- Host (0.19.0): `test_sklep` — `k1_sklep_spis_mozna` (NEGATYWNE: skarbiec zablokowany hasłem, jeszcze bez stanu).
- Host (krok 2b): `test_sklep` — `k1_sklep_miejsca` (każdy stan, który zostawia przerwana praca; NEGATYWNE: znacznik bez
  miejsca, dwie linie bez znacznika), `test_sesje` (ustawienia aplikacji ze Sklepu), `test_komunikat`
  (`STREFA_OBRAZ_W_OKNIE`, obiekty drugiego miejsca i znacznika).
- QEMU: `scripts/test-sklep.sh` — katalog z serwera testowego (NEGATYWNE: zepsuty — odrzucony; wpis strefy spoza K1 —
  pominięty), obraz gotowy od razu po przyjęciu katalogu (0.14.6, bez zwłoki), instalacja, start, usunięcie, NEGATYWNE obrazy z kroku 1b,
  aplikacja na pasku po instalacji i zdjęta po usunięciu, okno Sklepu po nazwach („Usuń” z danymi, „Zainstaluj”); od kroku 2b
  aktualizacja w tle (drugi katalog, od razu pobranie do miejsca 1), NEGATYWNE: nowy obraz ze złym drzewem — powrót do
  starego i otwarcie ze starym (bez okienka), potem dobry: pierwszy obraz w oknie, stary usunięty, następny start bez próby;
  Ustawienia → Aplikacje po nazwach („Ze Sklepu”, „Pamięta”, „Usuń…” z danymi).
- Host (0.25.0, ADR 0094): `test_sklep` i `fuzz_sklep` — format 2 (wersja aplikacji, „od K1”, zgodność we wpisie, wybór wpisu
  `k1_sklep_dla`, adres obrazu `k1_sklep_cel_obrazu`; NEGATYWNE: wersja 0, strefa dwa razy dla jednej bazy, zła nazwa
  obrazu) i format 1 tylko do odczytu; `test_katalog_sklepu` — `scripts/katalog-sklepu.py` na prawdziwym narzędziu
  `wydanie` (pierwszy katalog, nowa wersja aplikacji, nowa zgodność bazy — najwyżej dwie stare, NEGATYWNE: inna zgodność
  w wyniku budowy, brak obrazu, Beta nie cofa wersji; odbicie Głównej w Becie, sprzątanie po 8 dniach) i
  `scripts/robot-aplikacje.sh` (sama migawka — bez nowej wersji, nowe pakiety — PATCH + 1, błąd aplikacji — tabela bez
  zmian i Issue); `test_wydania` — wydanie K1 bez obrazów aplikacji, przeniesiony katalog formatu 1 tylko w Głównej;
  `test_synchronizacja` — robot K1 zmienia wersje aplikacji tylko przy nowej zgodności bazy.
