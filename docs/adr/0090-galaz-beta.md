# 0090. Gałąź Beta: dwie gałęzie aktualizacji, które zawsze da się rozdzielić

- Status: Przyjęty; wdrażany w 0.22.0 (plan `docs/PLAN-0.22.0.txt`, kroki 3–9)
- Data: 2026-12-13
- Dotyczy: ADR 0046 (aktualizacje przez sieć — korekta: ogłoszenie i katalog gałęzi Beta), ADR 0047 (robot — korekta:
  wydaje tylko do gałęzi Głównej, numer ze wspólnego licznika), ADR 0056 (łańcuch wydań — ogłoszenie dnia odświeża też
  Betę), ADR 0066 i 0073 (katalog Sklepu i zgodność bazy), ADR 0035 (plan i wersje), AGENTS.md (praca asystentów — od
  kroku 9)

## Kontekst
Do 0.21.x każda zmiana scalona do `main` trafia z najbliższym wydaniem (własnym albo robota) do wszystkich laptopów.
Trudne zmiany — w formatach, strefach, grafice — trafiają więc od razu do każdego, a jedyną drogą odwrotu jest „Wróć do
poprzedniej wersji” (A/B) na jednym laptopie.

Prośba właściciela (2026-12-13, temat wersji 0.22.0): druga gałąź aktualizacji, **Beta**, tylko na sesje właściciela
z asystentami. Ich praca najpierw wychodzi jako wydanie Beta (np. „0.22.1 BETA”) i trafia tylko do laptopów, które
wybrały Betę; do Głównej przechodzi dopiero po słowie właściciela. Cel: śmiało prosić o trudne zmiany — **Betę zawsze da
się wyrzucić bez konsekwencji**. To miara każdej decyzji niżej.

Co dziś zakłada jedną gałąź (plan 0.22.0, L1–L10): K1 czyta ogłoszenie i katalog Sklepu tylko z `latest/download/`;
ogłoszenie i katalog nie mówią, dla której gałęzi są; ustawienie aktualizacji w skarbcu ma tylko „Sprawdzaj sam”;
program zapisujący i poczekalnia nie znają gałęzi; K1 zna tylko numer swojej wersji; CI wydaje tylko z `main` jako
„latest”; robot liczy numer z `VERSION` na `main`; słowo „kanał” jest w K1 zajęte (droga między programami).

Sprawdzone w kodzie przed decyzją: czytnik ogłoszenia (`k1_ogloszenie_czytaj`, od 0.10.5) odrzuca ogłoszenie z nieznaną
flagą, a czytnik katalogu Sklepu (`k1_sklep_czytaj`, od 0.14.0) — katalog z czymkolwiek innym niż zera w bajtach
68–127 nagłówka. K1 do 0.21.x odrzuci więc każde ogłoszenie i każdy katalog oznaczony jako Beta, bez zmiany formatu.

## Decyzja
1. **Nazwa: gałąź** (D1). „Gałąź Główna” i „gałąź Beta”, w kodzie `galaz` — to samo słowo co gałąź w repozytorium
   (`main`, `beta`); „kanał” zostaje dla dróg między programami. W Ustawieniach → Aktualizacje lista rozwijana „Gałąź
   aktualizacji”: „Główna (zalecana)” i „Beta — nowości wcześniej, mogą mieć błędy”. Wersja z gałęzi Beta zawsze
   z dopiskiem „BETA” (0.22.3 BETA) — w Ustawieniach, Informacjach, okienku „Jest nowa wersja K1”, raporcie i na
   ekranie ratunkowym.
2. **Dwie gałęzie w repozytorium.** `main` (Główna) — tam wydaje robot. `beta` (Beta) — sesje właściciela
   z asystentami. PR-y asystentów idą do `beta`; do `main` idą tylko: robot, przeniesienie Bety do Głównej (pkt 9)
   i pilna poprawka na wyraźne słowo właściciela (D5: np. Discord nie startuje u wszystkich; do Bety wchodzi przy
   następnej synchronizacji). Nikt nie pisze prosto do `beta` — tylko PR-y.
3. **Synchronizacja na start sesji** (zasada właściciela, D6). Robot nie rusza Bety. Każda sesja nad Betą zaczyna się
   od gałęzi roboczej (`claude/…`, `codex/…`) od `origin/beta` i `merge origin/main`; konflikty `VERSION` i `CHANGELOG.md`
   rozstrzyga skrypt (większy numer; wpisy obu gałęzi po kolei numerów), każdy inny konflikt zatrzymuje sesję.
   Synchronizacja jedzie w PR-ze sesji do `beta`, więc Beta po każdym scaleniu zawiera całą Główną.
4. **Wydanie Beta.** Każde scalenie do `beta`, które podbija `VERSION`, CI buduje i wydaje jak dziś, ale jako wydanie
   wstępne GitHuba (prerelease, nigdy „latest”) z tytułem „Kons K1 <wersja> BETA”. Tag zostaje `k1-v<wersja>` — adres
   paczki K1 składa z samego numeru, bez zmian. Przed scaleniem wydanie Beta przechodzi ten sam pełny komplet testów
   w CI co wydanie Główne (Z4) — Beta to miejsce na sprawdzenie na sprzęcie, nie na pomijanie testów.
5. **Wspólny licznik numerów w MINOR.** Numer wersji jest jeden na obie gałęzie: następny wolny w danym MINOR (największy
   tag `k1-v<MINOR>.*` i `VERSION` obu gałęzi + 1) — żadne dwa różne wydania nie mają tego samego numeru. Przykład:
   0.22.1 BETA → robot 0.22.2 (Główna) → następna sesja: 0.22.3 BETA → przeniesienie: 0.22.4 (Główna). Robot zostaje
   w MINOR Głównej (Beta może być już w 0.23.x — robot dalej wydaje 0.22.N). Tag, który już istnieje, to błąd wydania
   (czerwone CI), nie „pomijam”. PATCH do 255 wystarcza; gdy zabraknie — nowy MINOR.
6. **K1 wie, z której gałęzi jest zbudowany.** Gałąź budowy daje CI zmienną środowiska `K1_GALAZ` (`glowna` albo `beta`,
   domyślnie `glowna`) — nie plik w repozytorium, bo scalenie przeniosłoby „beta” do `main`. Wchodzi do programów jako
   stała kompilacji obok `K1_WERSJA` i do sprawdzenia powtarzalności (obie gałęzie).
7. **Ogłoszenie i katalog Sklepu Bety pod stałym adresem.** Wydanie wstępne nigdy nie jest „latest”, więc Beta ma jedno
   stałe wydanie wstępne `k1-galaz-beta` (jedyne, które nie zmienia się z wersją): `download/k1-galaz-beta/k1-ogloszenie2.bin`
   i `…/k1-sklep.bin`. Nazwa to litery, cyfry i „-” — przechodzi przez łącznik strefy pobierania (`lacznik_cel_dobry`);
   adres składa K1 z tabeli, nie z sieci. „Ogłoszenie dnia” odświeża oba pliki tak samo jak pliki Głównej.
8. **Gałąź w podpisanej części** (krok 3).
   - Ogłoszenie formatu 2: flaga `K1_OGL_BETA` (2) w polu flag. Czytnik ją przyjmuje; o tym, czy ogłoszenie pasuje do
     gałęzi, której słucha K1, decyduje program zapisujący — K1 słuchający Głównej odrzuca ogłoszenie z flagą Beta,
     K1 słuchający Bety — bez niej. Format 1 (`k1-ogloszenie.bin` dla K1 do 0.12.x) nigdy nie ma flagi Beta (narzędzie
     odmawia) i nie ma go w `k1-galaz-beta`.
   - Katalog Sklepu: pole flag w bajtach 68–71 nagłówka (dotąd zarezerwowane zera), `K1_SKLEP_BETA` (1); format 1
     zostaje. Katalog Bety jest osobny, bo obraz aplikacji pasuje do obrazu bazowego wydania (ADR 0073) — Beta z innym
     obrazem bazowym dostałaby inaczej obraz Głównej.
   - Ogłoszenie Bety może wskazywać wydanie Główne — gdy Beta nie ma nic ponad Główną (zaraz po przeniesieniu albo
     wyrzuceniu): `narzedzia/wydanie na-bete` podpisuje od nowa ogłoszenie i katalog wydania Głównego z flagą Beta.
     Nic innego w nich się nie zmienia.
9. **Przeniesienie do Głównej** (D4) tylko na słowo właściciela („przenieś do Głównej”), po jego testach na sprzęcie;
   bez stałego czasu w Becie. Asystent robi PR `beta` → `main` z następnym numerem i jednym wpisem CHANGELOG, który
   zbiera wersje Beta (notatka wydania Głównej, „Opis w K1:” dla laptopów z Głównej). [Decyzja właściciela 2026-12-18:]
   PR przeniesienia idzie bez pełnych testów CI (bez etykiety `testy`) — wersje Bety przeszły je na swoich PR-ach;
   scalony zwykłym commitem scalenia (nie squashem), `main` od razu buduje i wydaje. Główna ma pierwszeństwo przed
   Betą: przed przeniesieniem Beta dociąga `main` (np. wydania robota) synchronizacją; konflikt — na rzecz `main`.
10. **Wybór gałęzi na laptopie** (D2, D3). Domyślnie Główna; K1 zainstalowany z obrazu Beta słucha od początku Bety.
    Wybór zapisuje skarbiec przy ustawieniu aktualizacji. Wersje nigdy się nie cofają (instalator dalej odmawia
    starszych): laptop, który przechodzi z Bety na Główną, zostaje przy swojej wersji Beta, aż Główna wyda nowszą —
    Ustawienia mówią: „Zostajesz przy 0.22.3 BETA. Następną wersję dostaniesz z gałęzi Głównej, gdy będzie nowsza.”
    Szybciej — „Wróć do poprzedniej wersji”, jeśli poprzednia była z Głównej. Wersja z drugiej gałęzi czekająca
    w poczekalni (jeszcze nie zainstalowana) wychodzi z niej przy zmianie gałęzi.
11. **Robot** (D6) wydaje tylko do Głównej i niczego nie scala do Bety; jego zabezpieczenia bez zmian (tylko tabele jądra
    i pakietów, podpisy źródeł, pełne testy). Numer bierze ze wspólnego licznika (pkt 5). Jeden wyjątek bez scalania:
    gdy Beta nie ma nic ponad Główną, robot po wydaniu przepisuje tylko ogłoszenie Bety na nowe wydanie Główne
    (`wydanie na-bete`) — laptopy na Becie nie zostają w tyle. Poza tym laptop na Becie dostaje poprawkę robota
    z najbliższym wydaniem Beta albo po przeniesieniu.
12. **Bez zmian:** jeden klucz wydań, zwłoka wydania 20 minut i jej potwierdzenie (dla każdej gałęzi tym ogłoszeniem,
    z którego wersja przyszła), „Zainstaluj teraz”, „Wróć do poprzedniej wersji” (A/B), aktualizacja z pendrive'a (każda
    podpisana nowsza wersja z dowolnej gałęzi — to wybór pliku przez użytkownika).

## Betę zawsze da się wyrzucić
- **Z1 — drzwi w jedną stronę.** Beta nie zmienia niczego, czego Główna nie umie przeczytać: formaty w skarbcu (magazyn,
  obiekty, zapisy ustawień), układ K1-EFI i grubenv, generacja K1 (`K1_GENERACJA`), klucze, format ogłoszenia
  i katalogu. Zmiana formatu idzie w dwóch wydaniach: najpierw Główna uczy się czytać nowy format (zwykłe przeniesienie,
  nic jeszcze go nie pisze), dopiero potem Beta zaczyna go pisać. Generację K1 podnosi tylko wydanie Główne. Pilnuje:
  wiersz „Drzwi w jedną stronę: brak / jakie” w opisie każdego PR-a do `beta` i test powrotu `scripts/test-powrot.sh`
  (krok 8: dane zapisane przez Betę czytelne po aktualizacji do kodu Głównej).
- **Z2 — wyrzucenie Bety** (na słowo właściciela, w każdej chwili): gałąź `beta` dostaje z powrotem treść `main`
  (`git checkout -B beta origin/main` + `merge -s ours` starej Bety — bez wypychania z nadpisaniem, historia zostaje),
  a CI wydaje **wydanie powrotu**: kod Głównej z następnym numerem jako Beta. Laptopy na Becie dostają je zwykłą
  aktualizacją (zwłoka 20 minut) i wracają do kodu Głównej; dane zostają (Z1). Zmiany z Bety nie giną — są w historii git
  i w zamkniętych PR-ach.
- **Z3 — pojedyncza zła Beta** bez wyrzucania gałęzi: usunięcie wydania w zwłoce (ADR 0056), `git revert` w `beta`
  i następne wydanie Beta.
- **Z4** — pełny komplet testów w CI przed każdym wydaniem Beta (pkt 4).

## Odrzucone
- **„Kanał aktualizacji”** — drugie znaczenie słowa „kanał” (zasada czytelności 4).
- **Plik z nazwą gałęzi w repozytorium** — przeniesienie `beta` → `main` przeniosłoby go do Głównej; wydanie Główne
  ogłaszałoby się jako Beta.
- **Osobne numery dla Bety** (np. 0.22.1-beta.3) — dwa różne wydania mogłyby mieć ten sam tag i ten sam adres paczki;
  K1 porównuje wersje jedną liczbą (`K1_WERSJA`).
- **Robot scala Główną do Bety sam** — automat pisałby do gałęzi, którą zmieniają ludzie, i rozstrzygał konflikty bez
  nikogo; synchronizacja na start sesji (pkt 3) daje to samo z przeglądem. Doganianie przez robota — „Później”, gdyby
  laptopy na Becie za długo czekały na poprawki jądra.
- **Cofanie wersji przy powrocie na Główną z automatu** — dane zapisane w Becie przez aplikacje w strefach (np. nowszy
  Discord) są poza zasadą Z1; ryzyko danych bez wyraźnego gestu użytkownika.
- **Nowy format ogłoszenia albo katalogu dla Bety** — pole flag (ogłoszenie) i zarezerwowane zera (katalog) wystarczają,
  a starsze K1 i tak odrzucają oba pliki z flagą Beta.

## Skutki
- K1 przyjmuje wersje tylko z gałęzi, której słucha; przejęta gałąź `beta` wyda podpisaną wersję tylko dla laptopów
  na Becie, dalej ze zwłoką 20 minut (`docs/RYZYKA.md`, R132–R134).
- Wydanie Beta oznaczone przez pomyłkę jako „latest” zatrzymują dwie niezależne bariery: straż w `k1.yml` (krok 6)
  i flaga Beta, którą K1 słuchający Głównej odrzuca.
- Więcej numerów w MINOR (wspólny licznik) i więcej wydań na GitHubie (sprzątanie starych wydań Beta — „Później”).
- Zasady pracy asystentów (AGENTS.md, skill `kons-dev`) zmieniają się w kroku 9, po otwarciu gałęzi `beta`; do tego
  czasu wszystkie kroki idą starą drogą (PR → `main`).
