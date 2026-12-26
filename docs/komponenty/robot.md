# Robot aktualizacji (0.10.5 krok 3, ADR 0047)

**Co to:** workflow GitHub Actions `.github/workflows/robot.yml`, który raz dziennie (02:41 UTC) sprawdza, czy jest
poprawione jądro Linux albo poprawione pakiety przeglądarki strefy. Jeśli tak — przygotowuje nową wersję K1 (PATCH), puszcza
pełne testy i po zielonych sam ją wydaje. Wtedy laptop po 1–2 dniach pyta „Jest nowa wersja K1” (ADR 0046).
**Działa w pełnym trybie** — od wydania 0.10.5 i znowu od wydania 0.10.9 (przed nimi — próbnym: PR i testy, bez scalania
i wydania; drugi raz od kroku 4 planu 0.10.9, który zmienił to, co niesie aktualizacja; niżej, „Tryb próbny”).

## Co sprawdza
| Co | Skąd | Jak sprawdza źródło | Plik, który zmienia |
|---|---|---|---|
| jądro Linux — ta sama linia | `www.kernel.org/releases.json` (stable, longterm) | `sha256sums.asc` podpisany kluczem z `jadro/klucze/` | `jadro/wersja.env` |
| jądro — nowsza linia długoterminowa | jw., `longterm`, po 7 dniach spokoju | jw. + `scripts/porownaj-jadro.sh` (T19) | `jadro/wersja.env` |
| mikrokod procesorów Intela (ADR 0119) | Debian 13, pakiet `intel-microcode` | jak pakiety niżej (`odswiez-strefe.py --mikrokod`); błąd nie wstrzymuje jądra | `K1_MIKROKOD_*` w `jadro/wersja.env` |
| pakiety przeglądarki (Firefox ESR, biblioteki, curl) | Debian 13 (trixie, -updates, -security) | `InRelease` kluczami z `strefy/klucze/` (`scripts/odswiez-strefe.py`) | `strefy/baza.txt` (obraz bazowy stref, od 0.14.0 krok 1 — ADR 0066), `strefy/przegladarka.txt` (warstwa przeglądarki) |
| pakiety aplikacji ze Sklepu — tylko razem z nowym obrazem bazowym (od 0.25.0, ADR 0094; poprawki bez nowej bazy robi robot aplikacji, niżej) | jw. | jw. (lista `APLIKACJE` w `scripts/odswiez-strefe.py`, każda osobno) | `strefy/<aplikacja>.txt` i nowa wersja aplikacji w `strefy/sklep.txt`; błąd jednej — jej tabela i wersja bez zmian i Issue „robot” z jej nazwą (ADR 0064 pkt 6), reszta idzie dalej; po scaleniu robot woła „Store apps” (`sklep.yml`) |

Przy zmianie robot podbija `VERSION` (tylko PATCH) i dopisuje wpis w `CHANGELOG.md` — po angielsku, a pod nagłówkiem
`### Po polsku` to samo po polsku ze znacznikiem `<!-- k1: poprawki -->`
(K1 pokazuje swoje zdanie „Ta aktualizacja zawiera istotne poprawki dotyczące bezpieczeństwa i jakości.”).
Od 0.22.0 (ADR 0090, D6) numer jest wspólny dla gałęzi Głównej i Beta: `scripts/robot.sh` bierze następny wolny numer
w MINOR Głównej z `scripts/nastepna-wersja.sh` (a `k1.yml` odmawia wydania, gdy tag tej wersji jest już na innym commicie).
Robot wydaje tylko do `main` i niczego nie scala do `beta`; jeden wyjątek po wydaniu Głównym: gdy gałąź Beta istnieje,
ma starszą wersję i nie wprowadza zmian poza `VERSION` i `CHANGELOG.md` (`scripts/beta-rowna-glownej.sh`, np. po otwarciu
Bety, przeniesieniu albo wyrzuceniu), workflow czeka na wydanie `k1-v<wersja>`, przepisuje jego ogłoszenie i katalog Sklepu
na flagę Beta (`narzedzia/wydanie na-bete`) i wgrywa je do `k1-galaz-beta`.

**Łatki jądra K1** (`jadro/latki/`, ADR 0119) nigdy nie wstrzymują nowego jądra: niepasującą budowa pomija i zostawia ostrzeżenie „K1 kernel
patches”, a robot po zielonych testach zakłada z niego Issue „Robot: a kernel patch of K1 was left out”. Wydanie idzie dalej bez niej.

## Robot aplikacji ze Sklepu (0.25.0, ADR 0094)
Drugi workflow, `.github/workflows/robot-aplikacje.yml` („Robot Store: app updates”, raz dziennie o 05:07 UTC), robi
poprawki aplikacji ze Sklepu **bez nowej wersji K1**: `scripts/robot-aplikacje.sh` odświeża tabele pakietów aplikacji na
obrazie bazowym, który K1 już ma (`odswiez-strefe.py --tylko-aplikacje`; pakiet, który chce nowszej wersji pakietu bazy,
niż ma baza, czeka na nowy obraz bazowy robota K1 — Issue), a zmieniona tabela (nie sam wiersz migawki) dostaje nową
wersję aplikacji (`wersje-aplikacji.py --nowa`, PATCH + 1). Dalej jak robot K1: gałąź `robot/aplikacje-<aplikacja>-<wersja>`,
PR z etykietą „robot”, sprawdzenie — „Store apps” na gałęzi robota (warstwa się buduje: sumy, podpis Debiana),
scalenie do `main`, gdy `main` się w tym czasie nie zmienił, i „Store apps” na `main` (obraz i wpis w katalogu
Sklepu — K1 pobiera go sam, w tle). Tabelę angielskiej wersji aplikacji
(`strefy/<aplikacja>-en.txt`, gdy ją ma) odświeża razem z polską. Zmienia tylko `strefy/<aplikacja>*.txt` i `strefy/sklep.txt`; `VERSION`
i `CHANGELOG.md` — nigdy. Obaj roboci są w jednej kolejce (`concurrency: robot`) i robią najwyżej jeden PR naraz; robot
aplikacji czeka też, gdy otwarty PR człowieka zmienia tabele stref. Ręcznie: Actions → „Robot Store: app updates” →
Run workflow (`proba` — PR i sprawdzenie, bez scalania). Zatrzymanie — tak samo jak robota K1 (niżej).

## Nazwy i opisy w Actions
Listę przebiegów czyta każdy, więc wszystko, co w niej widać (nazwy workflow i przebiegów, kroki, podsumowania, komunikaty),
jest po angielsku. Od razu widać też, który robot ruszył — każdy workflow robotów ma `run-name`:
- „Robot K1: system update (kernel and browser)” — `robot.yml` (z dopiskiem „, trial” przy `proba`);
- „Robot Store: app updates” — `robot-aplikacje.yml` (też z „, trial”);
- przebiegi, które roboci uruchamiają sami (`workflow_dispatch` od `github-actions[bot]`): w `k1.yml` „Robot K1: tests
  of branch robot/…” i „Robot K1: release build on Main”, w `sklep.yml` „Robot Store: check of the layers on branch …”
  i „Store: catalog after the robot's merge”; codzienny bieg `sklep.yml` — „Store: daily refresh of the catalogs”.
Przebiegi ludzi (push, PR, ręczne) zostają przy nazwie, którą daje GitHub: tytuł commita albo PR-a — dlatego tytuł PR-a jest
po angielsku. PR-y, Issue i commity robotów mają angielski tytuł, a w treści angielski opis nad polskim (`### Po polsku`).

## Czego nie rusza
- **Pliki:** wszystko poza `jadro/wersja.env`, tabelami pakietów stref (`strefy/<nazwa>.txt`: baza, przeglądarka, aplikacje ze
  Sklepu), `VERSION`, `CHANGELOG.md` — workflow przerywa
  przy każdym innym pliku. W szczególności: kod, skrypty, `jadro/k1.config`, `jadro/strefa.config`, listy odrzuconych opcji,
  workflow.
- **Wersje:** nigdy MINOR ani MAJOR.
- **Kiedy nie zaczyna:**
  - gdy otwarty PR człowieka zmienia `VERSION`, jądro albo pakiety strefy (log: „czekam na wydanie ludzi”);
  - gdy jest już otwarty PR robota;
  - gdy na main trwa budowa.

## Kiedy prosi człowieka (Issue z etykietą „robot”)
- **Tabela aplikacji ze Sklepu nie odświeżona (0.14.0 krok 2b; od 0.25.0 też robot aplikacji):** np. pakiet zniknął
  z Debiana albo chce nowszej bazy — tytuł z nazwą aplikacji, treść z powodem (`build/robot-aplikacje.md`); jądro,
  przeglądarka i inne aplikacje idą w tym samym biegu dalej. Katalog gałęzi nie odświeżony („Store apps” czerwony
  na `main` albo `beta`) — Issue „Store: the catalog of … was not refreshed”.
- **Nowa linia jądra z pytaniami o konfigurację:** lista opcji z opisem z Kconfig. Każdą rozstrzyga człowiek: do fragmentu
  albo do `jadro/*-odrzucone.txt` z powodem. Następny bieg robota rusza dalej.
- **Koniec krótkiej linii jądra (T20, 0.10.5 krok 7):** K1 może stać na linii „stable”, która nie jest długoterminowa (od
  0.10.5: 7.3). Jej poprawki robot robi sam; gdy linia kończy wsparcie, a nowszej długoterminowej nie ma, robot nie wybiera
  sam następnej krótkiej linii — Issue „Robot: the kernel line X reaches its end of life, the next one is to be chosen” (jedno otwarte naraz;
  przejście robi człowiek według `jadro/README.md`). Pojawi się długoterminowa nie starsza od obecnej — robot przechodzi na
  nią sam (7 dni spokoju, porównanie konfiguracji).
- **Czerwone testy:** PR robota zostaje otwarty — zmianę robi asystent zwykłym PR-em.
- **Zła suma, zły podpis źródła, błąd przebiegu:** nic nie scalone.

## Wymagane ustawienie repozytorium
Robot otwiera i scala PR-y tokenem workflow (`GITHUB_TOKEN`). GitHub pozwala na to dopiero po jednym ustawieniu:
**Settings → Actions → General → Workflow permissions → „Allow GitHub Actions to create and approve pull requests”**.
Bez niego bieg kończy się błędem „GitHub Actions is not permitted to create or approve pull requests” i Issue „Robot:
przebieg nie skończył się” (tak było 2026-11-24 i 2026-11-25: Issue Kons-OS#216, Kons-OS#217). Włącza je właściciel, raz.

## Jak zatrzymać
- **Przeprowadzka (ADR 0085):** robot, „Daily announcement” i sprzątanie artefaktów działają od 0.19.1 w tym repozytorium;
  w poprzednim (`Kons-OS`) od 0.19.0 nie mają harmonogramu.
- **Zawsze:** GitHub → Actions → „Robot K1: system update” → ⋯ → **Disable workflow**. Włączenie — to samo
  miejsce.
- **Na czas dużych prac** (np. ręczna zmiana jądra w kroku planu): wyłącz workflow i dopisz to w `docs/DO_ZROBIENIA.txt`
  („Tymczasowe”, z terminem), żeby robot nie został wyłączony na zawsze.
- **Tryb próbny:** `ROBOT_PROBNY: "1"` w `robot.yml` (do wydania 0.10.5 i od kroku 4 planu 0.10.9 do wydania 0.10.9; dziś `"0"` — pełny tryb) albo ręczne uruchomienie z `proba`.

## Łańcuch wydań (0.13.0, ADR 0056)
- **Zwłoka wydania:** wydanie robota — jak każde — laptop zainstaluje najwcześniej 20 minut po pobraniu i tylko wtedy,
  gdy wciąż jest na GitHubie. Obce wydanie (przejęte konto albo CI) właściciel zatrzymuje, **usuwając je** na GitHubie
  (Releases → wydanie → Delete) w te 20 minut — laptopy, które je pobrały, usuną je z poczekalni.
- **„Daily announcement”** (`.github/workflows/ogloszenie.yml`, 04:23 UTC): podpisuje `k1-ogloszenie2.bin` najnowszego
  wydania od nowa z dzisiejszym czasem (`narzedzia/wydanie odswiez` — tylko ogłoszenie tego klucza, nigdy wstecz).
  K1 nie bierze ogłoszenia podpisanego ponad 7 dni temu. Nie działa ponad 7 dni (np. GitHub wyłączył zaplanowane
  workflow po 60 dniach bez zmian w repo: Actions → „Daily announcement” → Enable workflow) — laptopy mówią „Nie mogę
  sprawdzić, czy masz najnowszą wersję” i nic nie pobierają. Ręcznie: Actions → „Daily announcement” → Run workflow.
- **Akcje GitHuba przypięte pełnym skrótem commita** (`uses: actions/…@<skrót> # vX.Y.Z`) w `k1.yml`, `robot.yml`,
  `ogloszenie.yml`. Nowsze proponuje Dependabot raz w miesiącu (`.github/dependabot.yml`) — PR scala człowiek po
  zielonych testach; robot ich nie zmienia (zmiana workflow jest poza jego plikami).

## Procedury gałęzi Beta i rola robota (0.22.0 krok 8, ADR 0090)
Robot zawsze działa tylko na `main` (Głównej) i nigdy nie scala zmian do `beta`. Pełne kroki dla każdej procedury opisuje
[`aktualizacja.md`](aktualizacja.md#procedury-gałęzi-beta-adr-0090):
- **Przeniesienie do Głównej (D4):** na słowo właściciela PR `beta` → `main` z kolejnym numerem ze wspólnego licznika
  (`scripts/nastepna-wersja.sh`) i zbiorczym wpisem w `CHANGELOG.md`. Po wydaniu Głównym `beta` i `main` mają ten sam kod
  — najbliższy bieg robota przepisze ogłoszenie i katalog Bety (`narzedzia/wydanie na-bete`) na nowe wydanie Główne.
- **Wyrzucenie Bety i wydanie powrotu (Z2):** na słowo właściciela `beta` wraca do treści `main` (`git checkout -B beta
  origin/main` + `git merge -s ours origin/beta`), dostaje kolejny numer i wychodzi jako wydanie Beta z kodem Głównej.
  Od tej chwili `scripts/beta-rowna-glownej.sh` znów zwraca 0, więc robot przy kolejnych wydaniach Głównej utrzymuje
  `k1-galaz-beta` na bieżąco.
- **Pojedyncza zła Beta (Z3):** usunięcie wydania w zwłoce 20 minut na GitHubie (Releases → Delete), `git revert` w PR-ze do
  `beta` i kolejne wydanie Beta — `main` i robot zostają nietknięte.
- **Pilna poprawka (D5):** tylko na wyraźne słowo właściciela PR prosto do `main` z kolejnym numerem ze wspólnego licznika;
  do `beta` wchodzi przy następnej sesji przez `scripts/synchronizuj-bete.sh` (robot jej nie rusza). Gdy na `main` trwa
  przeniesienie albo pilna poprawka (otwarty PR zmienia `VERSION`, jądro lub pakiety stref), robot sam czeka.

## Jak przetestować
- **Ręcznie:** Actions → „Robot K1: system update” → Run workflow (`proba` = tak, `start` = gałąź startowa —
  np. z celowo starszym jądrem w `jadro/wersja.env`).
- **Lokalnie, bez GitHuba:** `scripts/robot.sh` w kopii repo — wypisze `co=…` i zmieni pliki.
- **Porównanie konfiguracji:**
  `scripts/porownaj-jadro.sh <źródła> build/wynik/jadro.config build/jadro-fragment.config jadro/k1-odrzucone.txt`.
