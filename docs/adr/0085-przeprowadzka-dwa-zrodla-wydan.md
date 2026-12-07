# 0085. Przeprowadzka do nowego repozytorium: dwa źródła wydań i koniec automatów w starym

- Status: Przyjęty; wdrożony w 0.19.0 (pomost) i 0.19.1 (przeprowadzka); od 0.20.0 tylko nowe repozytorium [korekta: ADR 0087]
- Data: 2026-12-06
- Dotyczy: ADR 0046 (aktualizacje przez sieć, strefa pobierania), ADR 0056 (łańcuch wydań: podpis, termin 7 dni,
  „Ogłoszenie dnia”), ADR 0047 (robot), ADR 0064 i 0066 (Sklep, katalog), ADR 0075 (mapa drogi: nowe repozytorium jako
  0.20); decyzja właściciela z 2026-12-06 („wersja pomostowa 0.19.0, która będzie sprawdzać sklep z obu źródeł
  i aktualizacje z obu źródeł, zawsze jednak biorąc nowe repo jako najbardziej wiarygodne źródło i o większej mocy”;
  „wszystkie automatyczne działania na starym repo zatrzymaj”; 0.19.1 „już wyłącznie na nowym repo”)

## Kontekst
K1 pobierał ogłoszenie wydania, paczkę aktualizacji, katalog Sklepu i obrazy aplikacji z jednego adresu w kodzie
(`https://github.com/Conrad3k/Kons-OS/releases/`). Właściciel założył repozytorium docelowe `Conrad3k/Kons-K1-Sovereign`
(publiczne od początku, Apache 2.0, własne README i polityka bezpieczeństwa, sekret klucza wydań). Laptopy z K1 mają
przejść na nie same, zwykłą aktualizacją, bez pendrive'a i bez utraty danych. Szkic planu 0.20 zakładał okno
przejściowe, w którym stare repozytorium dalej daje „Ogłoszenie dnia”; właściciel zdecydował inaczej: automaty starego
repozytorium kończą się teraz, a przeprowadzkę robią dwa wydania 0.19.x.

## Decyzja
1. **Źródła wydań** — jedna tabela `K1_WYDANIA` w `src/wspolne/k1_wydania.h`, jedyne miejsce adresu repozytorium w
   kodzie K1. Kolejność: nowe repozytorium, potem stare. Strefa pobierania (`src/strefa/gosc/pobieranie.c`) pyta źródła
   po kolei o każdy plik (ogłoszenie, paczka, katalog Sklepu, obraz aplikacji) i bierze go z pierwszego, które go ma.
2. **Nowe repozytorium ma większą moc:** gdy ma plik, o stare K1 nie pyta wcale — także gdy stare ma wydanie „nowsze”.
   Następne źródło dostaje pytanie tylko wtedy, gdy serwer odpowie błędem HTTP (curl `--fail`, kod 22: nic nie zostało
   zapisane do K1); każdy inny błąd kończy pobieranie (bajty mogły już pójść), jak dotąd.
3. **Zaufanie bez zmian:** K1 nie ufa źródłu, tylko podpisowi klucza wydań. Oba repozytoria wydają pliki podpisane tym
   samym kluczem (sekret repozytorium), więc klucz K1 i klucz Secure Boot (MOK) działają dalej; program zapisujący
   sprawdza podpis, termin 7 dni i wersję (starszej nie bierze) jak przedtem. Hosty strefy pobierania
   (`K1_HOSTY_POBIERANIA`) się nie zmieniają — oba repozytoria są na github.com.
4. **0.19.0 — pomost, ostatnie wydanie starego repozytorium.** Do czasu 0.19.1 nowe repozytorium nie ma wydań
   (404 — K1 bierze pliki ze starego). Stare repozytorium nie ma już automatów: harmonogramy robota, „Ogłoszenia dnia”
   i sprzątania artefaktów zdjęte, Dependabot nie otwiera PR-ów; workflow budowy zostaje, żeby wydać 0.19.0.
   Ogłoszenie i katalog wydania 0.19.0 (podpisane przy budowie) są ostatnimi ze starego repozytorium.
5. **0.19.1 — tylko w nowym repozytorium:** kod, workflow (budowa i wydanie, robot, „Ogłoszenie dnia”, sprzątanie)
   i potrzebna dokumentacja przechodzą tam; K1 0.19.0 bierze 0.19.1 z nowego repozytorium sam.
6. **Skutek dla starszego K1:** K1 sprzed 0.19.0 zna tylko stare repozytorium. Dostaje 0.19.0, póki jego ogłoszenie
   jest w terminie (7 dni od podpisu przy budowie 0.19.0); później „Nie mogę sprawdzić, czy masz najnowszą wersję”
   i aktualizacja z pendrive'a (Ustawienia → Aktualizacje; dane w skarbcu zostają).
7. **Stare źródło w kodzie** zostaje, póki K1 w obiegu może potrzebować wydań do 0.19.0 ze starego repozytorium (obrazy
   aplikacji wskazane katalogiem starszego wydania); usuwa je osobna decyzja w nowym repozytorium, przed archiwizacją
   starego (repozytorium „Archive” jest tylko do odczytu, ale jego wydania dalej da się pobrać).
8. **Dokumentacja w nowym repozytorium (0.19.1):** przechodzi dokumentacja projektu — SPEC, ADR-y, komponenty, plan,
   słownik, testy, wygląd, ryzyka, zależności — bez historii kroków: zamknięte plany wersji i dawny CHANGELOG zostają
   w repozytorium Kons-OS (odwołania do nich: „plan X (Kons-OS)”, zgłoszenia `Kons-OS#N`); zamknięty plan nie przechodzi
   już do archiwum w repozytorium, tylko jest usuwany (zostaje w historii git). README i SECURITY pisze opiekun projektu;
   instrukcja uruchomienia, instalacji i budowy — `docs/INSTRUKCJA.md`. Motyw Claude Code w stylu K1 zostaje w Kons-OS.
   Commity, PR-y i opisy wydań w nowym repozytorium są pisane rzeczowo (konwencje w AGENTS.md, §9); opis wydania składa
   workflow budowy z wpisu wersji w CHANGELOG.
9. **Testy:** serwer testowy udaje dwa repozytoria (`K1_WYDANIA_TESTU`: `/nowe/`, `/stare/`): `test-aktualizacja-siec.sh`
   — nowe bez wydań, każdy plik najpierw z nowego (404), potem ze starego; `test-sklep.sh` — katalog tylko z nowego
   (o stare K1 nie pyta), obraz po 404 nowego ze starego.

## Konsekwencje
- Korekta szkicu planu 0.20 i ADR 0075: przeprowadzka to wersje 0.19.0–0.19.1, bez okna przejściowego z „Ogłoszeniem
  dnia” w starym repozytorium.
- Każde pobranie z nowego repozytorium przed 0.19.1 kosztuje jedno dodatkowe pytanie HTTPS (404) — kilka razy na dobę.
- Ryzyko: ktoś, kto kontroluje łącze, nie rozróżni repozytoriów (ten sam host, ścieżka w TLS), więc nie wymusi
  „starego źródła” wybiórczo; nawet gdyby — stary plik ma ten sam podpis, termin i regułę wersji.
