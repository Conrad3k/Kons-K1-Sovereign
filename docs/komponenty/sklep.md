# Komponent: Sklep — katalog, instalacja i usuwanie aplikacji

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE; PRZETESTOWANE: `scripts/test-sklep.sh`, `test_sklep`, `fuzz_sklep`, `test_katalog_sklepu`, `test_aplikacje_sklepu`, `test_komunikat`, `test_sesje` |
| **Decyzje** | ADR 0064 (aplikacje ze Sklepu), 0066 (obraz w skarbcu, katalog, aktualizacje w tle), 0070 (Discord), 0073 (zgodność bazy), 0074 (bez zwłoki), 0094 (własne wersje aplikacji), 0097 (gotowość na nowe aplikacje), 0103 (wersje językowe), 0132 (Spotify), 0133 (linki aplikacji) |

| Kod | Co robi |
|---|---|
| `src/wspolne/k1_uslugi.h` (`K1_STREFY`), `src/strefa/gosc/aplikacja.h` (`K1_APL_STREFY`) | aplikacja: strefa, zgody, pamięć; jej program |
| `src/nadzorca/sklep_katalog.c` | katalog: kiedy pobrać, co przyjąć, stan aplikacji |
| `src/nadzorca/sklep.c`, `sklep_spis.c`, `sklep_obrazy.c` | prace na obrazie w skarbcu; spis po starcie; z którym obrazem startuje aplikacja |
| `src/nadzorca/sklep_okno.c` | kanał okna Sklepu, pulpitu i Ustawień |
| `src/wspolne/k1_sklep.{h,c}`, `k1_sklep_podpis.c` | format katalogu, podpis, `k1_sklep_miejsca` (czyste) |
| `src/instalator/siec.c` (tryb `SKLEP`) | program zapisujący: sprawdza podpis katalogu w swojej klatce |
| `src/aplikacje/sklep/`, `src/aplikacje/ustawienia/aplikacje_sklep.c`, `src/gui/sklep.c` | okno Sklepu, karta w Ustawieniach, ikony na pulpicie |
| `strefy/sklep.txt`, `strefy/<obraz>.txt`, `scripts/wersje-aplikacji.py`, `scripts/sprawdz-aplikacje.py` | wersje, pakiety, komplet aplikacji |
| `.github/workflows/sklep.yml`, `robot-aplikacje.yml`, `scripts/katalog-sklepu.py`, `zbuduj-aplikacje.sh`, `robot-aplikacje.sh` | katalog i obrazy w wydaniu `k1-sklep`, robot aplikacji |

## Cel
Jedyna droga obcej aplikacji do K1. **Aplikacja ze Sklepu to wiersz `K1_STREFY` z kolumną `zrodlo` = `SKLEP`** — numer,
zgody, pamięć, ikona i kolor są w kodzie K1. Z sieci przychodzi tylko **obraz** (warstwa na obrazie bazowym), a który
obraz jest właściwy, mówi **katalog Sklepu** — plik podpisany kluczem wydań, w wydaniu na GitHubie.

## Z czego składa się aplikacja
Przepis krok po kroku: `AGENTS.md`, §6 „Nowa aplikacja ze Sklepu”. Każda część to wiersz w tabeli:

| Część | Gdzie |
|---|---|
| strefa: numer, profil, UID, obraz, tytuł, pamięć, procesory, kolor, zgody, opis | `K1_STREFY` |
| ikona | `znaki` w `src/przybornik/k1_ikony.c` |
| pakiety jej warstwy | `APLIKACJE` w `scripts/odswiez-strefe.py`, `strefy/<obraz>.txt` |
| wersja i najstarszy K1, na którym działa | `strefy/sklep.txt` |
| program | `K1_APL_STREFY` |
| test i opis | `scripts/test-<obraz>.sh`, ten dokument, `docs/WYGLAD.md` |

**Skąd jest program** (`K1_APL_STREFY`):
- `WARSTWA` — z pakietów Debiana w warstwie aplikacji: podana jest jego cała ścieżka w obrazie, w strefie nic się nie
  pobiera, a katalog domowy jest `noexec`. Wzór: aplikacja próbna (`testy/strefa/okno_probne.c`).
- `PACZKA` — od producenta, gdy Debian programu nie ma, a jego plików nie wolno nam rozpowszechniać: strefa pobiera paczkę
  sama z adresu w `K1_APL_PACZKI` (tylko HTTPS, tylko hosty producenta): z przekierowania na najnowszą paczkę (wzór: Discord)
  albo ze spisu jego repozytorium dla Debiana (wzór: Spotify).

**Silnik**: `CHROMIUM` — start z argumentami Chromium (Wayland, karta) i próbą szybkiej grafiki; `DOKUMENTY` — program, który
otwiera pliki z Plików (LibreOffice, niżej); `ZWYKLY` — bez argumentów.

**Komplet** sprawdza `scripts/sprawdz-aplikacje.py` (przy każdym `sprawdz-czytelnosc.py`): czego brakuje i gdzie to
dopisać. Bez niego aplikacja bez tabeli pakietów po cichu nie miałaby warstwy, a bez wiersza programu jej okno pokazałoby
wzór testowy. Cały przepis przechodzi `testy/host/test_aplikacje_sklepu.sh`. Miejsca jest na 30 stref; budowa zatrzymuje
się, gdy numer albo UID się powtórzy.

## LibreOffice (strefa 8, `DOKUMENTY`)
Teksty, arkusze i prezentacje; pliki trzyma K1 (ADR 0104, 0105). Zgoda tylko na pliki — bez internetu, dźwięku i mikrofonu.
- **Warstwa:** `strefy/libreoffice.txt` — Writer, Calc i Impress z okienkami GTK 3, po polsku i po angielsku w jednym obrazie (ok. 160 MB
  do pobrania, z tego większość to sam program). Bez Javy, bazy danych, Pythona i makr systemu. Po rozpakowaniu
  `strefy/libreoffice/warstwa.sh` kładzie na miejsce pliki, które w Debianie układa instalator pakietu, i usuwa to, czego K1 nie czyta.
- **Ustawienia K1:** `strefy/libreoffice/k1.xcd` (bez porad na start, próśb o datki, plików blokady i listy ostatnich dokumentów; Ctrl+S
  w `.docx` zostaje przy `.docx`; kopia ratunkowa co 2 minuty), ikony i motyw GTK w obu motywach K1 (`jasny/`, `ciemny/`, `motyw/`).
  Zmiany użytkownika są w jego profilu na dysku strefy i mają pierwszeństwo.
- **Start:** `gosc` uruchamia `soffice.bin` **pełną ścieżką** (szuka po niej swoich plików); kod 79 i 81 to „uruchom mnie jeszcze raz”
  (pierwszy start zakłada profil). Plik z Plików — drugie wywołanie z adresem, które oddaje go działającemu programowi.
- **Zamykanie:** × na ramce tylko prosi (`pyta`): LibreOffice pyta o niezapisany dokument i dopiero on kończy strefę.
- **Co otwiera** (`K1_OTWIERANIE_STREF`; każdy format sprawdzony na stanowisku): ODF i formaty Microsoftu, nowe i stare, RTF, szablony,
  WordPerfect, CSV, SYLK i DIF, rysunki (ODG, SVG, EMF, WMF, EPS, Visio, TIFF), PDF, zdjęcia, HTML i zwykły tekst. Dokumenty, arkusze, prezentacje
  i rysunki otwiera od instalacji (dwuklik; gdy go nie ma, K1 proponuje Sklep). PDF, zdjęcia, SVG, HTML i tekst — gdy użytkownik tak
  wybierze. Przy CSV i DIF pokazuje własne okno importu (kodowanie, separator). EPUB-a nie otwiera.
- **Suma w `sklep.txt`** liczy się z tabeli pakietów. Zmiana samych plików w `strefy/libreoffice/` jej nie zmienia, więc trzeba
  podnieść wersję ręcznie (`scripts/wersje-aplikacji.py --nowa libreoffice X.Y.Z`).

## Spotify (strefa 9, `PACZKA`)
Muzyka i podcasty (ADR 0132). Zgody: internet i głośniki — bez mikrofonu, plików i powiadomień.
- **Warstwa:** `strefy/spotify.txt` — biblioteki z Debiana, serwer dźwięku i szyna sesji (`dbus-daemon`), bez której okno Spotify się nie otwiera.
- **Program** pobiera strefa z `repository.spotify.com`: spis pakietów podaje najnowszą wersję, rozmiar i SHA-256, a K1 bierze z pakietu `.deb`
  tylko folder `usr/share/spotify`. Pierwsze pobranie to ok. 180 MB, na dysku ok. 390 MB. O nową wersję strefa pyta przy każdym otwarciu.
- **Logowanie:** kodem QR z telefonu albo przyciskiem „Zaloguj się” (ADR 0133). Przycisk otwiera stronę Spotify w Firefoksie, w tym samym oknie, a po
  zalogowaniu Firefox sam się zamyka. To warstwa przeglądarki z K1, więc niczego się nie pobiera; hasła nie zapamiętuje. Tak samo otwierają się
  inne linki `https`. Powrót bez logowania — zamknięcie karty; krzyżyk w ramce zamyka całe Spotify.
- **Ustawienia K1:** raz, przy pierwszym starcie — zamknięcie okna kończy program, muzyka w pamięci podręcznej zajmuje do 1 GiB; przy każdym starcie — przekaźnik strefy (`network.proxy.*`), bo połączenie z serwerami Spotify po logowaniu czyta go tylko z pliku ustawień.
- **Miejsce:** dysk sesji rośnie od 2 do 4 GiB, a 1 GiB czeka na następną wersję (ADR 0131).
- **Test:** `scripts/test-spotify.sh` z programem próbnym; prawdziwy Spotify — `testy/stanowisko/spotify.py` i `spotify_logowanie.py` (`docs/TESTY.md`).

## Pytanie przed instalacją (ADR 0107)
Aplikacja, która otwiera pliki otwierane dziś przez inny program, po „Zainstaluj” pyta: „Co ma otwierać LibreOffice?”
(`src/aplikacje/sklep/pytania.c`). Wiersz to rodzaj plików z polem wyboru i dopiskiem „teraz: Przeglądarka · Ogólna”; zaznaczone jest tylko to,
co użytkownik wybrał wcześniej. „Zainstaluj” zapisuje wybór w ustawieniach otwierania i zaczyna pobieranie, „Anuluj” nie zmienia nic.
Aplikacja bez takich plików (Discord, Spotify) instaluje się od razu.

## Katalog Sklepu (format 2, `k1_sklep.h`)
- **Gdzie:** stałe wydanie wstępne `k1-sklep`: `k1-sklep2.bin` (Główna), `k1-sklep2-beta.bin` (Beta, flaga
  `K1_SKLEP_BETA`), obrazy `k1-sklep-<obraz>-<16 cyfr skrótu głównego>.img`. Adres obrazu K1 składa sam z nazwy w wierszu
  `K1_STREFY` i linii z katalogu (`k1_sklep_cel_obrazu`) — żaden tekst z sieci nie trafia do adresu.
- **Układ:** nagłówek 128 B (format, liczba wpisów do 32, czas podpisu, id klucza, flagi), po 192 B na wpis — numer strefy
  (rosnąco), wersja aplikacji, najstarsza wersja K1, **zgodność bazy**, linia obrazu (skrót główny drzewa, bloki, bajty:
  to samo, co sprawdza VMM) — i podpis EdDSA. Jedna strefa najwyżej raz na zgodność bazy; katalog trzyma wpisy obecnej
  zgodności i dwóch wcześniejszych. K1 bierze wpis swojej zgodności, gdy sam jest co najmniej tak nowy jak „od K1”.
- **Wersja aplikacji** X.Y.Z jest w `strefy/sklep.txt` razem z sumą jej tabeli pakietów — tabela nie zmieni się bez nowej
  wersji. Podnosi ją `scripts/wersje-aplikacji.py --nowa OBRAZ [WERSJA]` (nowy wiersz też), robot aplikacji — PATCH + 1.
- **Zgodność bazy** (`/rdzen/strefy/baza.zgodnosc`, `scripts/zgodnosc-bazy.py`): skrót z wydania Debiana i nazw pakietów
  obrazu bazowego, bez wersji. Wydania robota jej nie zmieniają, więc starszy K1 instaluje aplikacje z najnowszego katalogu.
- **Format 1** (`k1-sklep.bin`, K1 0.14–0.24): ten K1 go nie czyta. Wydanie Główne przenosi zamrożony plik, a „Ogłoszenie
  dnia” podpisuje go od nowa, żeby starsze K1 dalej działały; ich czytnik pilnuje `testy/host/zgodnosc/`.

## Wersje językowe (ADR 0103)
- **Aplikacja, która sama zna oba języki** (Discord, każda aplikacja GTK albo Chromium z tłumaczeniami w pakiecie), ma jedną warstwę.
  Język dostaje przy starcie (`strefa-srodek.md`).
- **Aplikacja z osobną wersją angielską** (inne pakiety, np. słowniki albo sam program) ma drugą tabelę: `strefy/<obraz>-en.txt`
  z listą korzeni w `APLIKACJE_EN` (`scripts/odswiez-strefe.py`). Numer wersji jest jeden dla obu (suma w `strefy/sklep.txt` liczy obie
  tabele), warstwy są dwie. Komplet sprawdza `sprawdz-aplikacje.py`.
- **Katalog na język:** obok domyślnego (polskiego) `k1-sklep2.bin` jest `k1-sklep2-en.bin`, a w Becie `k1-sklep2-beta-en.bin`. Ten sam
  format, podpis i strefy; tylko linia obrazu aplikacji z wersją angielską jest inna. Zawsze jest kompletny: aplikacja bez
  angielskiej wersji ma w nim ten sam obraz co w domyślnym.
- **K1 pyta o katalog swojego języka.** Gdy go nie ma albo nie przechodzi sprawdzenia, bierze domyślny — od razu, w tym samym
  sprawdzeniu. Przyjęty katalog języka trzyma do 24 godzin mimo nieudanych pytań, żeby aplikacja nie zmieniała wersji tam
  i z powrotem, gdy serwer raz nie odpowie.
- **Po zmianie języka** nadzorca pyta o katalog od razu, a aplikację, której obraz jest teraz inny, pobiera w tle jak aktualizację
  (raz także bez „Sprawdzaj sam” — użytkownik właśnie o to poprosił). Dalej idzie zwykła droga: próba przy następnym otwarciu
  i powrót, gdyby nowy obraz się nie uruchomił. Ustawienia i dane aplikacji zostają.

**Kto go robi** — workflow „Store apps” (`sklep.yml`) po każdym wypchnięciu na `main` i `beta`, na prośbę robotów
i raz dziennie:
1. `scripts/katalog-sklepu.py plan` — które aplikacje nie mają w katalogu gałęzi wpisu swojej wersji; Beta najpierw bierze
   nowsze wpisy Głównej (`odbij`; jej wersja się nie cofa);
2. `scripts/zbuduj-aplikacje.sh` — budowa tylko ich warstw;
3. `zloz` — katalog od nowa, podpisany kluczem wydań (bez klucza — odmowa), po nim angielski na jego podstawie; najpierw obrazy,
   potem katalogi;
4. wpisy Głównej trafiają też do katalogu Bety, gdy obie mają tę samą zgodność bazy i ten sam `zbuduj-strefe.sh`;
5. `sprzataj` — obraz, którego żaden katalog nie wymienia od ponad 8 dni, znika z wydania.

Inna gałąź — tylko budowa warstw, bez klucza i wydania. Błąd na `main` albo `beta` zakłada Issue „robot”.

## Sprawdzanie katalogu (`sklep_katalog.c`)
1. **Kiedy:** 60 s po tym, jak K1 ma sieć, potem co 6 godzin; przy otwarciu okna Sklepu, gdy ostatnie sprawdzenie było
   ponad 10 minut temu; po nieudanym — za 10 minut. Nigdy razem z inną pracą strefy pobierania albo programu zapisującego.
2. **Jak:** strefa pobierania pobiera katalog gałęzi do pary gniazd, program zapisujący czyta ją w swojej klatce: czas
   serwera HTTPS, format, podpis kluczem wydań, świeżość (podpisany najwyżej 7 dni przed czasem serwera). Przyjęty katalog
   trafia do memfd; nadzorca czyta go tym samym parserem.
3. **Obraz z przyjętego katalogu jest gotowy od razu** — bez zwłoki, którą mają aktualizacje K1 (ADR 0074).
4. **Brak wpisu dla zgodności bazy tego K1** albo „od K1” nowsze — „Potrzebna nowsza wersja K1”, bez instalacji.
5. Wpis strefy, która nie jest wierszem `SKLEP` w tym K1 — pominięty: nowa aplikacja przychodzi z wydaniem K1.

## Instalacja i usuwanie (`sklep.c`)
Każda praca to lista kroków na obiektach obrazu (`sklep_wew.h`): usuń, zapisz znacznik, pobierz do miejsca, przeczytaj.
Jedna naraz; prośba w trakcie innej pracy czeka na jej koniec.
- **Zainstaluj:** strefa pobierania pobiera obraz, nadzorca tnie bajty na kawałki po 1 MiB w skarbcu (kanał obrazu), a na
  końcu zapisuje **linię obrazu** — dopiero wtedy aplikacja jest zainstalowana. Brak miejsca albo przerwane pobieranie:
  kawałki usunięte, okno mówi dlaczego.
- **Usuń:** najpierw linia, potem kawałki od ostatniego; z polem „Usuń też dane aplikacji” — także dysk strefy.
- **Spis po starcie:** nadzorca czyta ze skarbca linie wszystkich aplikacji i dopiero wtedy mówi pulpitowi, co jest
  zainstalowane. Tylko z otwartego skarbca: błąd inny niż „nie ma takiego obiektu” przerywa spis i nigdy nie znaczy „nie
  zainstalowana” (`k1_sklep_spis_mozna`). Linię dostaje VMM przy starcie, więc aplikacja otwiera się także bez sieci.
- **Otwórz:** `URUCHOM_STREFE` c = 0, tylko dla zainstalowanej aplikacji.

## Aktualizacje w tle (`sklep_obrazy.c`)
- **Dwa miejsca** w skarbcu (`k1_ob_obrazu`): obraz, z którym aplikacja startuje, i nowy obraz. Znacznik
  `K1_OB_OBRAZ_NOWY` mówi, które miejsce jest nowe; istnieje tylko w czasie pobierania i próby.
- **Kiedy:** katalog ma dla zainstalowanej aplikacji inną linię obrazu, a „Sprawdzaj sam” jest włączone. Aplikacja w tym
  czasie działa ze starego obrazu. Nieudane pobranie — następna próba za 10 minut.
- **Próba przy następnym otwarciu:** pierwszy obraz gościa w oknie (`STREFA_OBRAZ_W_OKNIE`) znaczy „dobry” — stary jest
  usuwany. Zły obraz albo awaria przed pierwszym obrazem — powrót: nowy usunięty, aplikacja otwiera się od razu ze starym,
  bez okienka; ten sam obraz nie jest pobierany znowu, póki katalog nie poda innego.
- **Po przerwanej pracy** (wyłączony prąd) nadzorca z linii obu miejsc i znacznika wie, z którym obrazem startować i co
  posprzątać (`k1_sklep_miejsca`, czyste).

## Okno Sklepu i Ustawienia → Aplikacje
- **Okno Sklepu:** karta każdej aplikacji (znak, nazwa, „wersja X.Y.Z”, „open source” albo „zamknięty kod”, opis, zgody, stan i przycisk). Lista przewija się
  kółkiem i dwoma palcami, gdy się nie mieści (`src/przybornik/k1_przewijane.h`).
- **Skąd są aplikacje:** na dole okna stoi „Aplikacje pochodzą z publicznego repozytorium K1 na GitHubie. K1 i Sklep są open source.”
  Tak jest z każdą warstwą: to plik wydania `k1-sklep`. O kodzie samej aplikacji mówi słowo przy jej wersji: pakiety Debiana
  (dział `main`) to „open source”, a paczka producenta (`paczka_mib` ≠ 0: Discord, Spotify) to „zamknięty kod”.
- **Ustawienia → Aplikacje → „Ze Sklepu”** (gdy jest choć jedna): „Zajmuje ok. N MB”, „Ma dostęp do: …” (zgody z wiersza,
  tylko do odczytu), „Pamięta | Zapomina” (dysk aplikacji), „Szybka grafika i filmy” (tylko gdy karta to umie), „Mikrofon”
  (tylko wiersz ze zgodą; włączony po instalacji), „Pobrane od razu w Plikach”
  (tylko wiersz ze zgodą na pliki; ADR 0104), „Usuń…”. Zmiana działa od następnego otwarcia. Ta lista też się przewija.

| Komunikat | Pola |
|---|---|
| `SKLEP_STAN` (do okna Sklepu, pulpitu, Ustawień; gdy się zmienia) | obiekt = strefa, a = `BRAK`, `DO_INSTALACJI`, `INNA_BAZA`, `POBIERA` (d = procent), `ZAINSTALOWANA`, `USUWA`; c = MiB obrazu, e = co poszło źle (`MIEJSCE`, `POBIERANIE`, `OBRAZ`) |
| `SKLEP_KATALOG` (do okna) | `NIE_MA`, `SPRAWDZA`, `DOBRY`, `STARY`, `BLAD`; b = 1 — K1 ma sieć |
| `SKLEP_WERSJA` (do okna i Ustawień) | a = strefa, b = wersja zainstalowana (0 — nieznana), c = wersja w katalogu dla tego K1 (0 — brak); wersja to a<<16 \| b<<8 \| c |

## Roboci (`docs/komponenty/robot.md`)
- **Robot aplikacji** (`robot-aplikacje.yml`, raz dziennie): nowe pakiety Debiana dla każdej aplikacji na obrazie bazowym,
  który K1 już ma → nowa wersja (PATCH + 1) → PR „robot” → budowa warstwy na gałęzi → scalenie → obraz i wpis w katalogu.
  Bez nowej wersji K1. Błąd jednej aplikacji nie zatrzymuje reszty: jej tabela zostaje, powstaje Issue „robot”.
- **Robot K1** zmienia tabele aplikacji tylko razem z nowym obrazem bazowym — każda dostaje wtedy nową wersję dla nowej bazy.
- Program `PACZKA` aktualizuje się sam w swojej strefie; robot zmienia tylko pakiety, których potrzebuje.

## Granica zaufania
- Katalog i obraz to bajty z sieci. Katalog sprawdza program zapisujący w swojej klatce, obraz — VMM aplikacji blok po bloku
  przy każdym odczycie. Nadzorca (root) czyta tylko przyjęty katalog, parserem z fuzzingiem; obrazu nie czyta.
- Katalog nie daje aplikacji niczego: zgody, pamięć, numer i UID są w kodzie K1.
- Okno Sklepu nie widzi katalogu ani obrazu; prosi tylko o instalację, usunięcie i otwarcie.
- Program `PACZKA` jest w katalogu domowym strefy, poza obrazem ze skrótem — chroni przed nim granica maszyny, nie podpis
  (`docs/RYZYKA.md`).

## Testy
| Gdzie | Co |
|---|---|
| host `test_sklep`, `fuzz_sklep` | format 2 i odczyt formatu 1, wybór wpisu, adres obrazu, miejsca po przerwanej pracy, spis z zablokowanego skarbca; NEGATYWNE: zmieniony bajt, inny klucz, bez podpisu, zła kolejność i powtórzenia stref, zła linia, wersja 0, za dużo wpisów, bajty za końcem |
| host `test_katalog_sklepu` | `katalog-sklepu.py` na prawdziwym narzędziu `wydanie`: nowa wersja, nowa zgodność, odbicie Głównej w Becie, katalog angielski, sprzątanie; `robot-aplikacje.sh`: sama migawka, nowe pakiety, błąd aplikacji |
| host `test_aplikacje_sklepu` | przepis z `AGENTS.md` na kopii repozytorium: każdy brak ma swój komunikat; na końcu komplet |
| host `test_rozpakuj`, `fuzz_rozpakuj` | czytnik paczki producenta: tar, gzip i `.deb`, ścieżki poza katalogiem, dowiązania, urwane archiwum |
| host `test_aplikacja_spis`, `fuzz_aplikacja_spis` | spis repozytorium producenta: najnowsza wersja w porządku Debiana, adres pakietu; NEGATYWNE: zła suma, ścieżka z `..`, ucięty wpis |
| przy budowie | numery i UID-y stref, dekoderów i pośredników bez powtórzeń (`k1_uslugi.c`) |
| QEMU `scripts/test-sklep.sh` | katalog z serwera testowego (NEGATYWNE: zepsuty, wpis nieznanej strefy, brak katalogu angielskiego), instalacja, okno programu z warstwy i kliknięcie w nie, aktualizacja w tle, zmiana języka K1 — katalog i obraz angielski, powrót do polskiego; NEGATYWNE: nowy obraz ze złym drzewem — powrót do starego; usunięcie z danymi, Ustawienia po nazwach |
| QEMU `scripts/test-discord.sh` (poza kompletem) | droga `PACZKA` z serwera testowego; prawdziwy Discord — stanowisko (`docs/TESTY.md`) |
| QEMU `scripts/test-spotify.sh` (poza kompletem) | ta sama droga ze spisu repozytorium: wersje, zła suma i zły pakiet, pełny dysk sesji i nowa wersja na nim, szyna sesji, karta sieciowa, stałe ustawienia proxy i link logowania w Firefoksie |
| QEMU `scripts/test-libreoffice.sh` (poza kompletem) | prawdziwy LibreOffice z budowy: instalacja ze Sklepu, okno zapisu K1, Ctrl+S w oryginale, dwuklik w dokument, jedna wersja sprzed otwarcia w Koszu; NEGATYWNE: nazwy pliku nie ma w logu |
| stanowisko `libreoffice.py`, `okno_plikow.py`, `dokumenty.py` | to samo okno bez maszyny, w kilka minut (`docs/TESTY.md`) |
