# Komponent: aplikacje natywne (`/rdzen/aplikacje/<program>`)

| | |
|---|---|
| **Status** | PRZETESTOWANE — `scripts/test-m4.sh`, testy w systemie (klatki, próby), scenariusze przy aplikacjach niżej |
| **Kod** | `src/aplikacje/<program>/`, szkielet `src/przybornik/k1_aplikacja.c` |
| **Decyzje** | ADR 0008 (pulpit i aplikacje), 0045 (opis ekranu), 0089 (skala interfejsu) |

## Cel
Aplikacja to **jeden wiersz** w `K1_APLIKACJE` (`src/wspolne/k1_uslugi.h`) i katalog `src/aplikacje/<program>/`. Z wiersza wynikają:
usługa i klatka w nadzorcy, menu Start i pasek, nazwa okna, Zasoby, obraz i testy. Przepis na nową: `AGENTS.md` §6. Aplikacje obce
(przeglądarka, Discord) działają w strefach — o nich `strefa.md` i `sklep.md`.

| Aplikacja | Do czego | Opis |
|---|---|---|
| Zegar, Notatki, Kalkulator, Instalator, Wybór pliku, Sklep, Muzyka | — | niżej |
| Ustawienia | wszystko, co da się w K1 zmienić | `ustawienia.md` |
| Zasoby | co robi komputer | `zasoby.md` |
| Pliki, Podgląd | pliki użytkownika, zdjęcia | `pliki.md` |

## Wspólne dla wszystkich
- **Klatka:** wszystkie mają jedną — własne okno (memfd), kanały i nic więcej: bez plików, ścieżek, sieci i urządzeń. Limity i deskryptory
  każdej: `nadzorca.md`, „Aplikacje”.
- **Życie okna:** zamknięcie (×) albo koniec kanału ekranu kończy proces; aplikacji się nie restartuje.
- **Log:** nigdy treść, nazwa pliku, notatki ani sesji — tylko liczby, numery i teksty K1.
- **Kanał bez ekranu:** aplikacja, której kanał się zamknął (np. skarbiec nie działa), działa dalej bez tej części.

### Skala interfejsu (ADR 0089)
Aplikacja liczy, rysuje i dostaje zdarzenia w **pikselach interfejsu**; przybornik (`k1_klient.c`) przelicza je na piksele ekranu. Skalę
ekran daje tuż przed `WITAJ`; gdy się zmieni, `k1_aplikacja` wymienia okno i rysuje je od nowa. Obraz w pamięci (`k1_obraz`) jest
w pikselach ekranu, a `k1_obraz_szer` i `k1_obraz_wys` dają jego rozmiar w pikselach interfejsu. Zdjęcia i obrazy liczone piksel po
pikselu (Podgląd, miniatury, tapety) są w pikselach ekranu, więc są ostre w każdej skali.

### Mały ekran
Aplikacja mówi, jak duże okno chce (`szer`, `wys`), a szkielet (`rozmiar()` w `k1_aplikacja.c`) zmniejsza je, gdy ekran nie ma tyle
miejsca: przed pierwszym rysowaniem i po zmianie skali. Okno nigdy nie jest szersze niż ekran ani wyższe niż miejsce pod górnym paskiem
(wyższego ekran by nie przyjął). Pliki, Podgląd i Muzyka mają `elastyczne` = 1: układ liczą z `apl.szer` i `apl.wys`, więc stoją całe
między paskami. Nowe okno większe niż 760 × 520 też powinno być elastyczne — najmniejszy ekran w skali 125 % ma 1024 × 640 pikseli interfejsu.

### Opis ekranu dla testów (ADR 0045)
W obrazie testowym okno ma tabelę elementów (`k1_opis_klient.c`): przyciski, menu, segmenty i ramkę zgłasza przybornik sam. Własne
elementy aplikacja zgłasza `k1_el(rodzaj, nazwa, x, y, w, h, stan)` tam, gdzie je rysuje — tylko z nazwą K1, nigdy z tekstem
użytkownika. To, co zmienia się samo (czas, liczby, wykresy), to `K1_EL_ZMIENNE`: zrzuty wzorcowe tego nie porównują.

### Przewijanie
Kółko myszy i dwa palce na touchpadzie przesuwają to, co jest **pod kursorem**, także w oknie bez fokusu (`PRZEWIN` →
`k1_apl.przewin`; ząbek to 3 wiersze, części ząbka się sumują). Przewijają się: listy w Plikach, Wyborze pliku, Muzyce i Sklepie, lista
i tekst w Notatkach, zdjęcie w Podglądzie, karty w Ustawieniach → Aplikacje. Pozostałe okna mieszczą całą treść.
Skąd idzie przewijanie, mówi `k1_apl.zrodlo_przewijania`: w Podglądzie kółko powiększa zdjęcie w miejscu kursora, a palce je przesuwają.
**Szczypanie** (ADR 0115) okno dostaje przez `k1_apl.szczypanie` (faza, miejsce, skala od początku) — ma je Podgląd.
Dla nowego okna jest **`k1_przewijane`**: przesuwa treść w prostokącie okna, zanika jej brzegi, gdy jest coś dalej, i rysuje cienki pasek
z miejscem na liście. Gdy wszystko się mieści, nie rysuje nic. Element poza widokiem nie trafia do opisu ekranu (`k1_el_widok`).

### Schowek
Tekst trzyma ekran. Ctrl+C, Ctrl+X, Ctrl+V działają w Notatkach; wklejać można też w polach: nazwa pliku, hasło Wi-Fi, nazwa sesji
(`k1_pole_wklej`: tabulatory i nowe wiersze jako spacje) oraz między K1 a przeglądarką. Pola z hasłem skopiować się nie da.

## Aplikacje

### Zegar
(UID 200) — tarcza analogowa, godzina, data, nazwa aktywnej strefy czasowej i czas letni albo zimowy (`k1_czas_lokalny`).
**Drugi zegar** (`drugi.c`): godzina w wybranym mieście, odstęp od UTC i od aktywnej strefy czasowej, „dziś / jutro / wczoraj”. Miasto zmieniają strzałki na
karcie, ← → i kółko. Miasta i strefy to wiersze `K1_MIASTA` (`src/wspolne/k1_czas.h`): klucz, nazwa, numer, odstęp, reguła czasu
letniego, nazwa IANA i zapis POSIX `TZ`. Wybór pamięta skarbiec (`K1_OB_MIASTO`, fd 4); bez niego — Londyn. Log „drugi zegar: <klucz> (ze skarbca | domyślne miasto |
zapisano)”.

### Notatki
(UID 201) — z lewej lista (tytuł to pierwszy niepusty wiersz, ostatnio zmieniona na górze), z prawej tekst z zapisem automatycznym 0,8 s
po zmianie. „Nowa notatka” (Ctrl+N), „Otwórz…” (Ctrl+O), Ctrl+↑ i ↓ — poprzednia i następna, „Usuń notatkę” z potwierdzeniem.
Zaznaczanie: Shift ze strzałkami, Home, End i kliknięciem, przeciągnięcie myszą, Ctrl+A.
- **Każda notatka to plik** (ADR 0030) w Dokumenty › Notatki, do 256 najnowszych po 1 MB. Nazwa pliku idzie za pierwszym wierszem,
  dopóki użytkownik nie zmieni jej w Plikach. Pusta notatka znika, usunięta idzie do Kosza. Plik tekstowy otwarty z Plików ma „Zamknij
  plik” zamiast „Usuń notatkę”.
- **Notatki nie gubią tekstu:** notatka, której treści skarbiec nie oddał, jest tylko do odczytu, więc klawisz nie zapisze pustki na
  plik. Gdy plik trafi do Kosza, a w notatce jest niezapisany tekst, powstaje jego kopia. Folder Notatek skarbiec pamięta po numerze.
- **Plik z pendrive'a** (ADR 0116) Notatki czytają raz i puszczają pendrive. Nic nie zapisują, dopóki użytkownik go nie zmieni; wtedy
  powstaje nowa notatka pod nazwą pliku, a pendrive zostaje, jaki był.
- **Teksty z dawnych programów** (`k1_tekst_kod`, ADR 0117): Notatki czytają też Windows-1250, ISO 8859-2 i UTF-16. Zapisują zawsze UTF-8;
  stopka mówi o tym, zanim użytkownik coś zmieni. Samo otwarcie nie zmienia pliku.
- **Pismo chińskie, japońskie, koreańskie i emoji** (ADR 0123): Notatki je pokazują, wiersz łamią między znakami, a kursor i Backspace
  traktują znak złożony z kilku (litera z ogonkiem, emoji z odcieniem) jak jeden.
- **Z długiego pliku** lista zna tylko początek (16 KB), a całość jest w pamięci, dopóki plik jest otwarty (`tresc.c`).
- **Kanały:** fd 4 — skarbiec, tylko własne pliki i te, które dał użytkownik; fd 5 — `PLIK_OTWORZ` i `PLIK_PENDRIVE` od nadzorcy.

Moduły: `main.c` (okno), `spis.c` (lista, nazwy), `pliki.c` (skarbiec), `pendrive.c` (plik z pendrive'a), `tresc.c` (tekst w pamięci), `tekst.c`,
`schowek.c`.

### Wybór pliku
(ADR 0030, UID 207) — **okno wyboru pliku K1**. Gdy aplikacja prosi o plik (`DOK_WYBIERZ`), skarbiec uruchamia to okno i mówi, kto prosi
i o jaki typ albo rodzinę typów (`DOK_PROSBA`). Na górze „Notatki prosi o plik (Dokument tekstowy). Dostanie tylko ten, który
wybierzesz.”; pliki innego typu są wyszarzone; „Anuluj” (Esc, ×) i „Otwórz” (Enter, podwójne kliknięcie). Okno widzi tylko nazwy,
bez treści i bez Kosza; wybór (`DOK_WYBRANO`) daje aplikacji dostęp do tego jednego pliku (`DOK_WYBRANY`). Gdy ten, kto prosił,
skończył się, zanim użytkownik wybrał, okno się zamyka. Nie ma go w menu Start.
**Zapis** (`zapis.c`, ADR 0105): gdy „Zapisz jako” wybrał program w strefie, okno nazywa się „Zapisz z <aplikacja> w Plikach” i na dole
ma pole nazwy — zaznaczona jest sama nazwa, bez końcówki, więc pisze się od razu. Zaczyna w folderze, który pasuje do typu. Gdy
plik o tej nazwie już jest, okno pyta „Zastąpić?”; dotychczasowa wersja trafia wtedy do Kosza.

### Instalator
(ADR 0018, UID 204) — okno instalacji na dysk; sam zapis robi program `instalator` (`instalator.md`). Lista dysków z **mapą** partycji
(rodzaje i rozmiary, nigdy nazwy z dysku; `mapa_dysku.c`), „Gdzie zainstalować K1?” (`obok.c`: obok innych systemów, w partycji
przygotowanej dla K1, od nowa w miejscu K1, usunięcie K1, cały dysk), „Na pewno?” z listą tego, co zniknie, i wpisaniem „USUŃ”, postęp
i Secure Boot. „Anuluj” jest głównym przyciskiem, a Enter nie naciska usuwania. Aktualizacja jest w Ustawieniach
(`OTWORZ_AKTUALIZACJE`). Moduły: `main.c`, `uklad.c` (stan, karty), `ekrany.c`, `mapa_dysku.c`, `obok.c`.

### Kalkulator
(UID 205) — cztery działania od lewej do prawej (12 + 7 × 3 = 57), procent (200 + 10 % = 220), zmiana znaku, pamięć (MC, MR, M+, M−),
C / CE / cofnij; liczby po polsku, do 15 cyfr, potem „1,5e20”. Klawiatura: cyfry, + − * /, Enter albo =, Backspace, Esc, %. Silnik bez
rysowania (`liczydlo.c`, `test_kalkulator`). Bez kanałów od nadzorcy — wzór najprostszej aplikacji.

### Ustawienia
Osobny dokument: `ustawienia.md`.

### Zasoby
Osobny dokument: `zasoby.md`.

### Pliki i Podgląd
Osobny dokument: `pliki.md`.

### Sklep
(UID 209) — **aplikacje ze Sklepu**: obce aplikacje, każda w swojej strefie. Okno
760 × 520 (`docs/WYGLAD.md`):
- z lewej tytuł „Sklep” i **lista aplikacji** (ikona, nazwa, stan jednym słowem) — przewija się kółkiem i dwoma
  palcami, gdy się nie mieści (`k1_przewijane`) — a pod nią stan katalogu („Sprawdzam Sklep…”, „Brak internetu”,
  „Nie udało się sprawdzić Sklepu.”);
- z prawej **karta aplikacji**: ikona, nazwa z wersją, wiersz z menu Start, **przycisk zawsze w tym samym miejscu**
  („Zainstaluj”, pasek „Pobieram… N %”, „Otwórz” i „Usuń”, „Usuwam…”) i jedno zdanie pod nim: ile się pobierze, na co czekać
  albo co poszło źle; pola „Rozmiar”, „Pamięć na start”, „Po zamknięciu”; opis; „Może używać” (zgody z wiersza aplikacji
  w K1) i „Nigdy nie dostanie”.

„Usuń” pyta „Usunąć aplikację …?” z polem „Usuń też dane aplikacji”, domyślnie odznaczonym. Bez katalogu — znak Sklepu
i „Aplikacje do zainstalowania”. Zainstalowana aplikacja jest w menu Start i na dolnym pasku; usunięta znika z paska
i pulpitu.

Okno nie widzi katalogu, obrazu ani adresu: stan ma od nadzorcy (fd 4, `KANAL_SKLEPU`: `SKLEP_STAN`, `SKLEP_KATALOG`,
`SKLEP_WERSJA`) i prosi tylko o instalację, usunięcie i otwarcie (`URUCHOM_STREFE`). Jak to działa pod spodem: `sklep.md`.
Opis ekranu: wiersze listy (`K1_EL_KAFELEK`), przyciski, pole w pytaniu; element poza widokiem listy nie trafia do opisu.

### Muzyka
(ADR 0084, UID 210) — **muzyka użytkownika**: prosta biblioteka i odtwarzacz.
Formaty: MP3, FLAC, WAV, Ogg Vorbis (rodzina „muzyka” w `K1_TYPY`; skarbiec rozpoznaje je po treści). Okno 960 × 640:
na górze „Biblioteka” z podsumowaniem („12 utworów · 3 albumy · 54 min”; poniżej minuty — sekundy) i przycisk
**„Otwórz…”**; kolumny #, Tytuł, Wykonawca, Jakość, Czas; utwory pogrupowane w albumy (nagłówek: album, pod nim wykonawca
i rok), kolejność: wykonawca, album, numer utworu, tytuł (A–Z jak a–z, jak w Plikach). Utwór bez tagów stoi tam, gdzie
jego zastępcze nazwy: „Nieznany wykonawca”, „Bez albumu”, tytuł — nazwa pliku bez rozszerzenia. Na dole odtwarzacz:
z lewej tytuł i „wykonawca · album”, w środku **⏮ ⏯ ⏭** i pasek postępu (część już zdekodowana — jaśniej; przeciągnięcie
przewija po puszczeniu), z prawej plakietka jakości i „FLAC · 24 bity · 96 kHz”.

**Plakietki jakości** (jak w Apple Music; tabela `K1_MUZ_JAKOSCI`, `k1_muz_jakosc`): **„Hi-Res Lossless”** — plik
bezstratny (FLAC, WAV) z co najmniej 24 bitami i częstotliwością ponad 48 kHz (wypełniona kolorem akcentu); **„Lossless”**
— plik bezstratny z co najmniej 16 bitami (obrys). MP3 i Ogg Vorbis — bez plakietki. Plakietka mówi o pliku.

**Ponad 48 kHz** (ADR 0118): w słuchawkach na kablu, z płaskim korektorem i wyłączonym Kons Spatial Audio karta gra w częstotliwości pliku,
najwyżej 192 kHz, bez przeliczania. Gdy gra niżej, przy utworze zamiast „96 kHz” jest „96 → 48 kHz”, a wskazanie jakości mówi czemu: głośniki,
korektor i dźwięk przestrzenny, karta albo za długi plik (`o_czestotliwosci`, `odtwarzacz.c`). Do 48 kHz nic nie ginie, więc nic nie pisze.

**Biblioteka** to pliki muzyki z folderu **Muzyka** (i folderów w nim) oraz z folderów plików, które użytkownik otworzył
w Muzyce (prawa w skarbcu: `Z_MUZYKA` — tylko lista i odczyt, `komponenty/skarbiec.md`). Opisy (tagi, długość, jakość)
daje dekoder muzyki w trybie OPIS, plik po pliku, z pierwszego kawałka pliku (1 MiB); trzymane tylko, póki okno jest
otwarte. Utwór, którego dekoder nie umie odczytać, jest wyszarzony, bez plakietki, z „–” zamiast czasu.

**Muzyka z pendrive'a** (ADR 0116): utwór otwarty wprost z pendrive'a zastępuje w oknie bibliotekę utworami ze swojego folderu, a przycisk
„Moja biblioteka” wraca do Plików. Źródło jest zawsze jedno (`k1_zrodlo` w przyborniku, tak samo w Podglądzie): skarbiec albo czytnik.

**Granie.** Kliknięcie utworu (albo nagłówka albumu — jego pierwszy utwór), podwójne kliknięcie pliku muzyki w Plikach
lub na pulpicie (Muzyka jest domyślną aplikacją rodziny „muzyka”, `K1_OTWIERANIE`), „Otwórz…” (Ctrl+O: okno wyboru pliku
z samą muzyką). Dekoder w trybie GRAJ daje próbki w częściach (pierwsza 2 s — gra od razu, potem po 30 s); Muzyka kopiuje
je do swojego pierścienia (F32, w częstotliwości próbek) u usługi dźwięku (klient „Muzyka”, `komponenty/dzwiek.md`). Po końcu utworu —
następny w kolejności biblioteki; po ostatnim — pauza na początku. Klawisze: **Spacja** (i klawisz ⏯ klawiatury)
pauza / dalej, **← / →** 10 s wstecz / naprzód, **Ctrl+← / Ctrl+→** (i ⏮ ⏭ klawiatury) poprzedni / następny (poprzedni
po 3 s utworu — jego początek), **PageUp / PageDown** lista, **Ctrl+O** „Otwórz…”. Komunikaty nad odtwarzaczem: „Ten plik
jest uszkodzony albo niepełny.”, „Tego pliku nie da się odtworzyć: K1 nie zna takiej muzyki.”, „Ten utwór jest za długi.
Muzyka odtwarza utwory do 20 minut.”, „Ten utwór jest za duży dla Muzyki.”. Pusta biblioteka: „Tu będzie Twoja muzyka”
i jak ją dodać.

Muzyka **nie czyta ani bajtu pliku muzyki**: kawałki od skarbca (`DOK_CZYTAJ` → `DOK_TRESC`) przekazuje dekoderowi bez
czytania; z powrotem sprawdza opis pole po polu (`k1_muz_opis_czytaj`) i rozmiar oraz pieczęcie każdej części próbek.
Nazwy, tagi i treść nigdy nie trafiają do logu (tylko numery utworów, typ, plakietka, sekundy). W menu Start (nie na
pasku przy pierwszym starcie — jak Podgląd). Moduły: `main.c` (okno, klawisze, mysz), `lista.c` (biblioteka na ekranie,
przewijanie, kliknięcia), `odtwarzacz.c` (odtwarzacz, plakietki), `biblioteka.c` (skarbiec, plik do otwarcia, opisy),
`dekoder.c` (dekoder muzyki: jedna prośba naraz, 10 s na odpowiedź), `granie.c` (części próbek, pierścień, pauza,
przewijanie, następny), `kolejnosc.c` (kolejność i nazwy zastępcze — czyste funkcje, test na hoście). Opis ekranu:
„album N”, „utwór N” (numer w kolejności — nigdy tytuł), „Otwórz…”, „Poprzedni”, „Odtwórz” / „Wstrzymaj”, „Następny”;
podsumowanie, postęp, utwór i jakość — miejsca zmienne.

Kanały: fd 4 — skarbiec (`DOK_SPIS`, `DOK_LISTA` tylko z muzyką, `DOK_CZYTAJ`, `DOK_WYBIERZ`), fd 5 — `PLIK_OTWORZ` i `PLIK_PENDRIVE` od nadzorcy, fd 6 —
`MUZYKA_DEKODER` → `MUZYKA_KANAL` (nowy dekoder: `DEKM_*`) i `DZWIEK_KANAL` (klient „Muzyka” usługi dźwięku).

## Granica zaufania
Klienci ekranu w roli **aplikacja** mają tylko własne okna. Ustawienia zmieniają tylko Ustawienia (ekran sprawdza rolę i UID), z jednym
wyjątkiem: domyślną aplikację typu pliku zmieniają też Pliki („Zawsze otwieraj tą aplikacją”). Każdy komunikat od nadzorcy i skarbca
aplikacja sprawdza pole po polu, a nadawcę po UID.

## Testy
| Test | Co |
|---|---|
| w systemie: `t_klatki`, `t_proby` | klatka każdej aplikacji z tabeli i zabronione działania w niej; zabita aplikacja nie wraca sama |
| `test-m4.sh` | Notatki (polskie znaki, zapis, dwie notatki po ponownym starcie), Zegar z drugim miastem, Ustawienia (motyw, tapeta, skala, rozdzielczość), Zasoby, Pliki |
| `test-m5.sh` | Ustawienia → Bateria z historią |
| `test-pliki.sh`, `test-pendrive.sh`, `test-pendrive-otwieranie.sh` | pliki, okno wyboru, przeciąganie, import, Podgląd |
| `test-muzyka.sh` | biblioteka, uszkodzony FLAC, ton WAV z plakietką „Hi-Res Lossless”, pauza |
| `test-sklep.sh` | okno Sklepu, instalacja, karty w Ustawieniach |
| `test-wzorce.sh`, `test-skala.sh` | wygląd każdego okna co do piksela; okna w 125 i 150 % |
| `test_przybornik`, `test_menu`, `test_przeciaganie`, `test_kalkulator`, `test_podglad`, `test_muzyka_aplikacja`, `test_dokumenty` | części bez okna, na hoście |
