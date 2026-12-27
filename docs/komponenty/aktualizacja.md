# Aktualizacja przez sieć (0.10.5 krok 2, ADR 0046)

**Cel:** K1 zainstalowany na dysku sam sprawdza, czy w najnowszym wydaniu na GitHubie jest nowsza wersja, pobiera ją
i czeka z nią na „Zainstaluj”. Bez tej zgody nic się nie zmienia w tym, co startuje. Skąd, w jakiej postaci i dlaczego:
ADR 0046; od 0.13.0 łańcuch wydań — ADR 0056 (zwłoka wydania, ogłoszenie formatu 2 z terminem, czas z HTTPS). Pojęcia:
**ogłoszenie wydania**, **paczka aktualizacji**, **poczekalnia**, **strefa pobierania**, **opis wersji**, **zwłoka wydania**,
**ogłoszenie dnia**, **stopka strefy pobierania** (`docs/SLOWNIK.md`).

## Granica zaufania
Wszystko, co przychodzi z sieci, jest wrogie — także od GitHuba. K1 ufa tylko podpisowi kluczem K1 (manifesty
i ogłoszenie, EdDSA). Bajty z sieci czyta tylko **program zapisujący** (`instalator`, UID 105, klatka bez ścieżek).
Nadzorca podaje je dalej, nie czytając. Pobiera **strefa pobierania** (mikro-maszyna, curl z Debiana). Przejęta strefa
może najwyżej nie podać wersji albo podać śmieci — śmieci odrzuca program zapisujący. Od 0.13.0 (ADR 0056): przejęte
konto GitHub albo CI wyda podpisaną wersję — ale laptop zainstaluje ją najwcześniej **20 minut** po pobraniu i tylko,
jeśli wydanie wtedy wciąż jest na GitHubie (właściciel ma czas je usunąć); stare ogłoszenie podsunięte przez łącze
działa najwyżej 7 dni (termin ważności); czas do terminów — z nagłówka `Date` za TLS-em, nie z SNTP.

## Części
| Część | Plik | Co robi |
|---|---|---|
| ogłoszenie wydania | `src/wspolne/k1_ogloszenie.{h,c}`, `k1_ogloszenie_podpis.c` | format (do 8 KiB): wersja, skrót paczki, opisy wersji, podpis; zasady tekstu (T18); od 0.13.0 format 2 z czasem podpisu (`k1-ogloszenie2.bin`), świeże 7 dni (`k1_ogl_swieze`); od 0.22.0 flaga gałęzi Beta `K1_OGL_BETA` (tylko format 2, ADR 0090) |
| paczka, poczekalnia | `src/wspolne/k1_paczka.{h,c}` | nagłówek paczki, przód i tył K1-EFI, znak poczekalni (od 0.13.0 format 2: widziane, potwierdzone; `k1_pocz_zwloka`) |
| stopka strefy pobierania | `src/wspolne/k1_stopka.{h,c}` | 0.13.0: 16 B za każdym całym plikiem — czas z nagłówka `Date`; `k1_data_http` |
| narzędzie wydania | `narzedzia/wydanie.c`, `scripts/opisy-wersji.py` | paczka i oba ogłoszenia przy budowie (`scripts/zbuduj-usb.sh`; `--galaz beta` — ogłoszenie i katalog gałęzi Beta, bez formatu 1); `odswiez` — „Daily announcement” (flaga gałęzi zostaje); `na-bete` — ogłoszenie albo katalog wydania Głównego podpisane od nowa jako gałęzi Beta (ADR 0090 pkt 8, 11) |
| „Daily announcement” | `.github/workflows/ogloszenie.yml` | 0.13.0: co dzień `k1-ogloszenie2.bin` najnowszego wydania podpisane od nowa (`docs/komponenty/robot.md`); od 0.14.0 krok 2a także katalog Sklepu `k1-sklep.bin` (`wydanie odswiez-sklep`, `docs/komponenty/sklep.md`) |
| program zapisujący | `src/instalator/siec.c`, `siec_instaluj.c` | tryby `STAN`, `POBIERZ`, `ZAINSTALUJ`, `WROC` (`docs/komponenty/instalator.md`); od 0.22.0 przyjmuje tylko ogłoszenie i katalog Sklepu gałęzi, której słucha K1 (`K1_INST_SIEC_BETA` w c), wersję z drugiej gałęzi usuwa z poczekalni |
| nadzorca | `src/nadzorca/aktualizacja.c`, `aktualizacja_ust.c` | kiedy sprawdzać, strefa i program zapisujący, stan dla okien, „Sprawdzaj sam” i gałąź w skarbcu |
| strefa pobierania | wiersz `POBIERANIE` w `K1_STREFY` (bez okna), `src/strefa/gosc/pobieranie.c` | curl przez przekaźnik; bajty do K1 połączeniem `pobrane.k1` |
| źródła wydań | `src/wspolne/k1_wydania.h` (`K1_WYDANIA`) | jedyne miejsce adresu repozytorium w kodzie: od 0.20.0 tylko `Kons-K1-Sovereign` (ADR 0087; w 0.19.x stare `Kons-OS` było drugie — ADR 0085) |
| łącznik | `src/lacznik/protokoly.c` (`lacznik_cel`, `K1_HOSTY_POBIERANIA`) | strefa pobierania łączy się tylko z hostami wydań GitHuba |
| Ustawienia | `src/aplikacje/ustawienia/aktualizacje_siec.c`, `aktualizacje_galaz.c` | stan, „Sprawdź teraz”, „Sprawdzaj sam”, opis, „Zainstaluj…”, „Zainstaluj teraz” (0.14.6), „Wróć…”, lista „Gałąź aktualizacji” z pytaniem o Betę i zdaniem D3 (0.22.0) |
| gui | `src/gui/aktualizacja.c`, `powiadomienia.c` | powiadomienie „Jest nowa wersja K1” (z „BETA” dla wersji Beta), kropka przy Start |

## Droga danych
Każdy plik (ogłoszenie, paczka, katalog Sklepu, obraz aplikacji) strefa pobierania bierze z pierwszego **źródła wydań**,
które go ma (`K1_WYDANIA`, ADR 0085; od 0.20.0 jedno — ADR 0087); niżej „GitHub” to to źródło. Zaufanie daje tylko podpis klucza wydań.
1. **Kiedy** (D4): 30 s po tym, jak K1 ma sieć, potem co 6 godzin — gdy „Sprawdzaj sam” jest włączone (domyślnie tak;
   nadzorca trzyma to w skarbcu, obiekt `K1_OB_AKTUALIZACJE` właściciela `K1_WL_SYSTEM`). Dopóki ustawienie nie jest
   wczytane, K1 sam nie sprawdza. „Sprawdź teraz” w Ustawieniach — zawsze. Raz po starcie pulpitu (po wczytaniu
   ustawienia — 0.22.0), bez sieci: tryb `STAN` (co czeka, co jest poprzednią wersją).
2. **Sprawdzenie:** nadzorca tworzy parę gniazd. Jeden koniec dostaje program zapisujący (tryb `STAN`, fd 4), drugi czeka
   na strefę pobierania. Strefę nadzorca uruchamia z celem `latest/download/k1-ogloszenie2.bin` (na gałęzi Beta —
   `download/k1-galaz-beta/k1-ogloszenie2.bin`, punkt 8; 0.13.0; do 0.12.x
   `k1-ogloszenie.bin`, który każde wydanie wciąż ma — w formacie 1 — dla starszych K1) (argv[4] VMM →
   `k1.pobierz=` jądra strefy). Gość (`gosc/pobieranie.c`) uruchamia przekaźnik, łączy się przez niego z `pobrane.k1:1` —
   VMM prosi wtedy nadzorcę o gniazdo (`STREFA_POLACZ` c = `K1_STREFA_POBRANE`) i dostaje jego koniec pary — i uruchamia
   curl (`--socks5-hostname`: nazwy rozwiązuje łącznik K1, tylko z `K1_HOSTY_POBIERANIA`), który pisze plik w to
   połączenie, a po całym pliku gość dokleja stopkę z czasem serwera (0.13.0). Program zapisujący sprawdza ogłoszenie
   (format 2, podpis, podpisane najwyżej 7 dni przed czasem serwera — inaczej „Nie mogę sprawdzić, czy masz najnowszą
   wersję”) i mówi `INST_SIEC`; przyjęte ogłoszenie zapisuje do memfd od nadzorcy. Nadzorca robi z niego zapieczętowaną
   kopię dla okien (`AKT_OPIS`).
3. **Pobranie:** gdy jest nowsza wersja, jest miejsce, nie ma próby w toku, a „Sprawdzaj sam” jest włączone (albo kliknięto
   „Sprawdź teraz”): tryb `POBIERZ`. Cel strefy nadzorca składa z samego numeru wersji
   (`download/k1-v<w>/k1-<w>.k1a`). Paczka idzie do poczekalni, potem jeszcze raz `STAN` bez sieci.
3a. **Zwłoka wydania** (0.13.0, ADR 0056, D1: A): pobrana wersja czeka 20 minut od pobrania (znak poczekalni „widziane”,
   czas serwera). `AKT_STAN` mówi ją jako c z `K1_AKT_FL_ZWLOKA` (b = 0: nie ma jeszcze „Zainstaluj”); Ustawienia: „K1 X
   jest pobrana. Za kilka minut będzie gotowa.”. Po 21 minutach nadzorca sprawdza jeszcze raz (także przy wyłączonym
   „Sprawdzaj sam”): świeże ogłoszenie tego samego wydania → „potwierdzone”, `AKT_STAN` b = czeka; ogłoszenie starszej
   wersji (wydanie usunięte z GitHuba) → wersja usunięta z poczekalni.
3b. **„Zainstaluj teraz”** (0.14.6, ADR 0074): w zwłoce Ustawienia mają przycisk „Zainstaluj teraz” — wybór użytkownika.
   `AKT_PROSBA` a = `ZAINSTALUJ_TERAZ` (tylko Ustawienia) → tryb `ZAINSTALUJ` z `K1_INST_SIEC_TERAZ` w c: program
   zapisujący przyjmuje wersję jeszcze niepotwierdzoną; skrót paczki, podpisy i próba A/B — jak przy „Zainstaluj”.
   Powiadomienie i „Zainstaluj” bez tego przycisku — dalej dopiero po zwłoce.
4. **Pytanie:** gui pokazuje powiadomienie „Jest nowa wersja K1” (ADR 0128) — raz na start pulpitu i po pobraniu — z najnowszym opisem.
   „Później” zostawia je pod dzwonkiem. Kropka przy Start świeci, dopóki wersja czeka. Ustawienia pokazują pełny opis.
5. **„Zainstaluj”** (Ustawienia albo powiadomienie): tryb `ZAINSTALUJ`, potem ponowne uruchomienie. Nowa wersja startuje na
   próbę, potwierdza ją `rozruch.c` — jak po aktualizacji z pendrive'a.
6. **„Wróć do poprzedniej wersji”** (D7; tylko Ustawienia, z pytaniem): tryb `WROC`, potem ponowne uruchomienie.
   Wersji, z której wrócono, K1 nie proponuje znowu — dopiero następną (program zapisujący porównuje z wolnym miejscem).
7. **Pendrive** (D5): K1-EFI pendrive'a nie ma poczekalni. Tryb `STAN` mówi wtedy o nowszej wersji, a sekcja pokazuje
   „Jest nowsza wersja K1 X. Nagraj nowy pendrive z wydania na GitHubie.”.
8. **Gałąź** (0.22.0 krok 4, ADR 0090): K1 słucha jednej gałęzi aktualizacji — Głównej albo Beta. Ustawienie jest w tym
   samym obiekcie skarbca co „Sprawdzaj sam”: zapis `K1S2` (12 B: „K1S2”, „Sprawdzaj sam” 1/0, gałąź 0 Główna / 1 Beta);
   dawny `K1S1` (8 B) czytany jako gałąź Główna; bez zapisu — **gałąź budowy** (`K1_GALAZ_BUDOWY`, D2: K1 z obrazu Beta
   słucha Bety od początku); zły zapis — „Sprawdzaj sam” włączone i gałąź budowy. K1 do 0.21.x czyta `K1S2` jak zły zapis
   (włączone, Główna) — nic, czego nie zniesie (Z1). Ogłoszenie i katalog Sklepu nadzorca bierze spod adresu gałęzi
   (`K1_GALAZ_CEL`, `k1_wydania.h`): Główna — `latest/download/…`, Beta — stałe wydanie wstępne `download/k1-galaz-beta/…`;
   program zapisujący dostaje gałąź w `INST_ZADANIE` c (`K1_INST_SIEC_BETA`) i przyjmuje tylko pliki z flagą tej gałęzi
   (flaga jest w podpisanej części). Poczekalnia trzyma ogłoszenie, z którym przyszła wersja — z niego program zapisujący
   wie, z której gałęzi czeka wersja; wersja drugiej gałęzi (jeszcze nie zainstalowana) wychodzi z poczekalni przy
   najbliższym `STAN`. **Zmiana gałęzi** (`AKT_PROSBA` `GALAZ_GLOWNA` / `GALAZ_BETA`, tylko Ustawienia): zapis w skarbcu,
   opis ogłoszenia poprzedniej gałęzi zapomniany, katalog Sklepu poprzedniej gałęzi też (`sklep_katalog_galaz`), i od razu
   sprawdzenie jak „Sprawdź teraz” (bez sieci — sam `STAN`). Wersja nigdy się nie cofa (D3): K1, który wraca z Bety na
   Główną, zostaje przy swojej wersji, aż Główna wyda nowszą (program zapisujący bierze tylko wersję nowszą niż działająca).
9. **Wydania obu gałęzi** (0.22.0 krok 6): `k1.yml` buduje `main` (`K1_GALAZ=glowna`) i `beta` (`K1_GALAZ=beta`). Wydanie
   Beta to wydanie wstępne „Kons K1 <wersja> BETA” (nigdy „latest”, bez `k1-ogloszenie.bin` formatu 1 — lista plików:
   `scripts/pliki-wydania.sh`); jego `k1-ogloszenie2.bin` i `k1-sklep.bin` idą też do `k1-galaz-beta` (`--clobber`) — tam
   pisze tylko budowa `beta`. Po każdym wydaniu straż sprawdza, że „latest” to wydanie Główne (inaczej przywraca je
   i kończy budowę na czerwono). Tag na innym commicie = numer zajęty (wspólny licznik, `scripts/nastepna-wersja.sh`)
   — czerwone; chyba że ten commit jest już w historii gałęzi (`VERSION` przyszła ze scaleniem `main`) — wtedy nie ma nic
   do wydania. „Daily announcement” podpisuje od nowa pliki najnowszego wydania i `k1-galaz-beta` (flaga gałęzi zostaje).

Limity: jedno zadanie naraz (wspólne z aktualizacją z pendrive'a), jedna strefa pobierania. Zadanie trwa najwyżej 40 min —
potem nadzorca kończy strefę i program zapisujący. curl: tylko `https`, przekierowania tylko na `https`, do 5, odrzuca
plik ponad 600 MB i łącze wolniejsze niż 1 KB/s przez 2 min.

## Komunikaty
| Komunikat | Kierunek | Pola |
|---|---|---|
| `INST_ZADANIE` | nadzorca → program zapisujący | a = `K1_INST_SIEC_*` (3…6), b = 512, c = flagi: `K1_INST_SIEC_TEST` (1) test aktualizacji, z `ZAINSTALUJ` też `K1_INST_SIEC_TERAZ` (2, 0.14.6), `K1_INST_SIEC_BETA` (4, 0.22.0: K1 słucha gałęzi Beta) |
| `INST_SIEC` | program zapisujący → nadzorca | a = działa, b = czeka, c = nowsza do pobrania, d = `K1_SIEC_FL_*`, e = poprzednia |
| `STREFA_POLACZ` c = `K1_STREFA_POBRANE` | VMM strefy pobierania → nadzorca | a = b = 0: koniec pary do programu zapisującego (raz); odpowiedź `STREFA_GNIAZDO` a = `POBRANE` + fd |
| `AKT_STAN` | nadzorca → Ustawienia (fd 7), gui (fd 5) | a = działa, b = czeka, c = nowsza w wydaniu (z `K1_AKT_FL_ZWLOKA`: pobrana, w zwłoce), d = poprzednia, e = `K1_AKT_FL_*` (nowa linia jądra, pendrive, „Sprawdzaj sam”, próba w toku, K1 na dysku, 0.13.0: zwłoka wydania; 0.22.0: `BETA` — K1 słucha gałęzi Beta, b i c to wersje Beta; `WERSJA_BETA` — działająca wersja to budowa Beta; 0.24.0, #70: `SPRAWDZA` — pierwszy odczyt stanu dysku po starcie jeszcze trwa, albo `rozruch.c` właśnie zatwierdził próbę nowej wersji i nadzorca czyta dysk jeszcze raz (`akt_po_probie`; stan odczytany w trakcie próby miał „próbę w toku”): okna piszą „Sprawdzam aktualizacje…”, nie „z pendrive'a”; z próbą w toku Ustawienia piszą „Nowa wersja działa na próbę.”) |
| `AKT_ETAP` | nadzorca → Ustawienia, gui | a = `K1_AKT_E_*` (sprawdza, pobiera, instaluje, wraca), b = procent, c = `K1_AKT_W_*` ostatnie sprawdzenie (0.13.0: też `STARE` — ogłoszenie podpisane ponad 7 dni temu), d = kiedy (s), e = wynik ostatniego zadania |
| `AKT_OPIS` | nadzorca → Ustawienia, gui | a = bajty; + memfd zapieczętowany z ogłoszeniem (odbiorca czyta je `k1_ogloszenie_czytaj`) |
| `AKT_PROSBA` | Ustawienia (fd 7; gui fd 5 — tylko `ZAINSTALUJ`) → nadzorca | a = `K1_AKT_P_*`: sprawdź, zainstaluj, wróć, „Sprawdzaj sam” wł./wył., zainstaluj teraz (0.14.6, tylko Ustawienia), gałąź Główna / Beta (0.22.0, tylko Ustawienia) |

Kto o co może prosić: `inst_prawa.c` (Ustawienia — `AKT_PROSBA`; Instalator — nie), `obsluz_gui` (gui — tylko
„Zainstaluj”). Złe pola odrzuca `k1_odbierz_komunikat` (`test_komunikat`).

## Test aktualizacji
Obraz testowy z dyskiem o numerze seryjnym `k1-test-aktualizacji` (bez niego obraz testowy nigdy nie sprawdza sam).
- Strefa pobierania łączy się z serwerem testowym na „routerze” QEMU (`https://10.0.2.2:8443/`): adres podany liczbami
  jest dozwolony tylko w tym trybie, a certyfikat nie jest sprawdzany (`-k`).
- Wersja deweloperska przyjmuje pliki bez podpisu. Z kluczem (CI z sekretem) podpis sprawdzany jest zawsze.
- 0.13.0: nadzorca sprawdza wydanie po zwłoce już po 20 s (nie po 21 min), a serwer testowy przesuwa swój nagłówek
  `Date` (po paczce o 25 min, w przebiegu 3 o 8 dni) — zwłoka mija i ogłoszenie starzeje się bez czekania.

Scenariusz: `scripts/test-aktualizacja-siec.sh` (`docs/TESTY.md`).

## Procedury gałęzi Beta (ADR 0090)
Każdy PR do `beta` wypełnia w szablonie `.github/pull_request_template.md` sekcję **„Drzwi w jedną stronę”** (zasada Z1):
Beta nie zmienia niczego, czego Główna nie potrafi przeczytać (formaty w skarbcu, układ K1-EFI i grubenv, `K1_GENERACJA`,
klucze, format ogłoszenia i katalogu). Zmiana formatu idzie zawsze w dwóch krokach: najpierw Główna uczy się czytać nowy
format (zwykłe przeniesienie, nic go jeszcze nie pisze), dopiero potem Beta zaczyna go zapisywać.

1. **Przeniesienie do Głównej (D4)** — tylko na słowo właściciela („przenieś do Głównej”), po testach na sprzęcie:
   - sprawdzić, że na `main` nie trwa budowa wydania i że nie ma konfliktu z otwartym PR-em robota;
   - zsynchronizować `beta` z `main` (`scripts/synchronizuj-bete.sh`; **Główna ma pierwszeństwo** — konflikt rozstrzygany
     na rzecz `main`, `origin/main` musi być przodkiem gałęzi przeniesienia), wyznaczyć kolejny wolny numer ze wspólnego licznika
     (`scripts/nastepna-wersja.sh`) i otworzyć PR `beta` → `main`;
   - w `CHANGELOG.md` dodać jeden zbiorczy wpis Głównej (bez dopisku `BETA`) z wierszem `Opis w K1:`, zbierający zmiany
     z wersji Beta dla użytkowników Głównej; zaktualizować `VERSION`, `docs/DO_ZROBIENIA.txt` („Stan:”) i `docs/INSTRUKCJA.md`;
   - **bez etykiety `testy`** (decyzja właściciela 2026-12-18: wersje Bety przeszły pełne testy na swoich PR-ach i sprawdził
     je właściciel na sprzęcie) scalić do `main` **zwykłym commitem scalenia** (nie squashem, bez `[skip ci]`) i poczekać na
     wydanie `k1-v<wersja>` — `main` buduje i wydaje sam;
   - po wydaniu Głównym opublikować w `k1-galaz-beta` ogłoszenie i katalog tego wydania podpisane z flagą Beta
     (`narzedzia/wydanie na-bete`) — albo zostawić to najbliższemu biegowi robota / „Ogłoszenia dnia”, gdy Beta nie ma
     już własnych zmian.
2. **Wyrzucenie Bety i wydanie powrotu (Z2)** — na słowo właściciela, w każdej chwili:
   - na świeżym `origin/main` i `origin/beta`: odtworzyć treść `main` na gałęzi roboczej z historią starej Bety bez
     przepisywania historii (`git checkout -B <gałąź> origin/main && git merge -s ours origin/beta`);
   - wyznaczyć kolejny wolny numer (`scripts/nastepna-wersja.sh`), wpisać go w `VERSION`, dodać w `CHANGELOG.md` wpis
     `## [<wersja>] BETA — <data>` z `Opis w K1:` informującym o powrocie do kodu gałęzi Głównej;
   - otworzyć PR do `beta` (etykieta `testy`), po zielonym CI scalić — CI wyda **wydanie powrotu** jako wydanie Beta
     i zaktualizuje `k1-galaz-beta`. Laptopy na Becie pobiorą je zwykłą aktualizacją (ze zwłoką 20 minut) i wrócą do kodu
     Głównej bez utraty danych (Z1). Odrzucone zmiany zostają w historii git i zamkniętych PR-ach.
3. **Pojedyncza zła Beta (Z3)** — bez wyrzucania całej gałęzi:
   - jeśli wydanie jest jeszcze w 20-minutowej zwłoce: usunąć je na GitHubie (Releases → wydanie → Delete) i uruchomić
     „Daily announcement” (albo wgrać poprzednie ogłoszenie Bety do `k1-galaz-beta`) — laptopy usuną pobraną paczkę z poczekalni;
   - cofnąć wadliwy commit (`git revert`) w PR-ze do `beta`, podbić `VERSION` kolejnym numerem z `scripts/nastepna-wersja.sh`,
     przejść pełne testy (`testy`) i wydać poprawioną Betę.
4. **Pilna poprawka na Głównej (D5)** — tylko na wyraźne słowo właściciela (np. krytyczna awaria u wszystkich):
   - gałąź robocza od `origin/main`, mała poprawka, numer z `scripts/nastepna-wersja.sh`, PR prosto do `main` z etykietą
     `testy`, scalenie po zielonym CI;
   - do `beta` poprawka trafia automatycznie przy następnej sesji przez `scripts/synchronizuj-bete.sh`.

## Testy
- Na hoście: `test_ogloszenie` (od 0.13.0: format 2, termin, zgodność z zamrożonym czytnikiem 0.12.3; od 0.22.0 flaga gałęzi
  Beta — zamrożony czytnik 0.21.5 jej nie przyjmuje), `test_paczka`
  (znak 2, zwłoka), `test_stopka`, `test_siec_instalatora` (cała droga programu zapisującego na obrazach K1-EFI; od
  0.13.0 stopka, za stare / odświeżone ogłoszenie, zwłoka, wycofanie; 0.14.6 „Zainstaluj teraz”; 0.22.0 ogłoszenie i katalog
  gałęzi Beta odrzucone na Głównej, Głównej — na Becie; wersja pobrana na Becie wychodzi z poczekalni po powrocie na Główną,
  starsza wersja Bety nie jest proponowana), `test_lacznik` (lista hostów, cel strefy),
  `test_komunikat`, `test_inst_prawa`; `obrazy_paczki.sh` (`wydanie odswiez`, `na-bete`, `--galaz beta` i ich odmowy). Fuzzing: `fuzz_ogloszenie`,
  `fuzz_paczka`, `fuzz_stopka`.
- QEMU: `scripts/test-aktualizacja-siec.sh` (0.14.6: przebieg 4 — „Zainstaluj teraz” w zwłoce; 0.22.0 krok 5: przebieg 5 — lista „Gałąź aktualizacji”, zrzuty wzorcowe jasny / ciemny / 150 %, przełączenie na Betę i z powrotem, odrzucenie ogłoszenia złej gałęzi); `scripts/test-powrot.sh` (0.22.0 krok 8, zasada Z1: na gałęzi Beta zapis plików w Notatkach, ustawień, sesji i dysku sesji oraz instalacja aplikacji ze Sklepu z katalogu Bety, potem aktualizacja przez sieć do paczki z kodem Głównej i wyższym numerem — wszystkie dane czytelne, powrót na Główną, odrzucenie katalogu Bety na Głównej i uruchomienie aplikacji ze Sklepu).
