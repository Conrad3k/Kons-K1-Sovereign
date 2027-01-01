# Komponent: logowanie (ekran hasła)

| | |
|---|---|
| **Status** | PRZETESTOWANE w QEMU (`test-m4.sh`, scenariusz `haslo`; `test-sen.sh`) |
| **Pliki** | `src/logowanie/main.c`, `src/logowanie/ratunek.c` (ekran ratunkowy) |
| **Decyzje** | ADR 0017 (hasło), 0109 (uśpienie), 0110 (kurtyna); wygląd: szkic B „Zegar” (`docs/WYGLAD.md`) |

## Cel
Pełnoekranowy ekran z zegarem i datą, polem hasła (kropki), baterią, „Uśpij” i wyłączaniem. Pokazuje się w dwóch sytuacjach:
- **przy starcie**, gdy magazyn danych jest chroniony hasłem — po poprawnym haśle nadzorca uruchamia pulpit;
- **po śnie** (ADR 0109), nad działającą sesją — po poprawnym haśle wraca ta sama sesja.

Ekran hasła i ekran zabezpieczeń pulpitu (Ctrl+Alt+Del, ADR 0061) to jedyne miejsca, gdzie wpisuje się hasło K1; tutaj Ctrl+Alt+Del jest zwykłym
klawiszem (cały ekran i tak należy do K1).

## Granica zaufania
Dostaje klawisze (od ekranu), stan baterii (od nadzorcy) i wynik od skarbca. Hasła nie sprawdza sam — sprawdza je i ogranicza próby skarbiec, a o dobrym
haśle po śnie skarbiec mówi nadzorcy sam: ekran hasła nie może otworzyć sesji. Nie ma plików ani urządzeń.

## Uprawnienia
UID/GID 104, klatka: seccomp = baza + `memfd_create`, `ftruncate`; Landlock bez ścieżek; cgroup 96 MiB, 1 proces; `RLIMIT_FSIZE` 72 MiB (jeden panel na cały
ekran do 4096 × 2160). W ekranie rola `LOGOWANIE` (panele, wszystkie klawisze).

## Wejścia i wyjścia
fd 3: ekran (rola `LOGOWANIE`); fd 4: prośby do nadzorcy (tylko `WYLACZ`: wyłącz albo uśpij); fd 5: bateria i `SEN_STAN` (od nadzorcy, jednokierunkowo);
fd 6: skarbiec (`SKARB_ODBLOKUJ` + memfd z hasłem). Log: „ekran hasła gotowy (skala N %, …)” (położenia dla testów w pikselach interfejsu),
„próba odblokowania”, „złe hasło”, „odblokowano” — nigdy hasło ani jego długość.

## Wygląd
- **Tło nie jest jego:** panel jest przezroczysty, a tapetę, jej cień i cały ruch trzyma ekran (`ekran.md`, „Kurtyna”). `logowanie` rysuje tylko zegar, pole
  i przyciski.
- **Skala** (ADR 0089): ekran hasła i ekran ratunkowy liczą w pikselach interfejsu (`k1_klient`, rola `LOGOWANIE` w skali). Nowa skala albo tryb — `WITAJ` od
  nowa: panel od nowa.
- **Język** (ADR 0100): polski albo angielski z grubenv nośnika startu — ekran mówi go w `USTAWIENIE`, zanim skarbiec się otworzy.

## Ekran ratunkowy (ADR 0058)
Ten sam program z argumentem `--ratunek` (nadzorca w trybie ratunkowym): bez skarbca; ciemny ekran „Tryb ratunkowy” z wersją i czterema przyciskami
w kolumnie — „Uruchom K1 normalnie”, „Uruchom poprzednią wersję (X)” (gdy drugie miejsce ma system; tę samą wersję nazywa „Uruchom zapasową kopię (X)”), „Zapisz raport na pendrive”, „Wyłącz komputer” —
i zdaniem o raporcie. fd 4: `OCHRONA` a = `NORMALNIE`, `POPRZEDNIA`, `RAPORT` i `WYLACZ`; fd 5: `OCHRONA` a = `RATUNEK` (stan). Opis:
`docs/komponenty/ratunek.md`.

## Testy
| Test | Rodzaj |
|---|---|
| `test-sen.sh`: ekran hasła po śnie, złe hasło nie otwiera sesji, dobre oddaje te same okna; kurtyna przy starcie | funkcjonalny + negatywny |
| `test-m4.sh` (`haslo`): ekran hasła zamiast pulpitu, złe hasło odrzucone, dobre → pulpit z zapisanymi ustawieniami, hasła brak w logu | funkcjonalny + negatywny |
| `test-ratunek.sh`: ekran ratunkowy, przyciski klikane po położeniach z logu, raport, poprzednia wersja | funkcjonalny |
| w systemie: próba klatki `logowanie` | negatywny |
| `test_komunikat`: `SKARB_ODBLOKUJ`, `SKARB_HASLO`, `SKARB_INFO`, `SKARB_STAN`, `BLOKADA`, rola `LOGOWANIE` | negatywny |
| `test_odcinki`: `k1_mag_sprawdz_haslo` | funkcjonalny |
