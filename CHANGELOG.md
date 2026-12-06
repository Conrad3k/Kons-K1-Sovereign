# Historia zmian K1

Format: każda wersja ma sekcje **Dodane**, **Zmienione**, **Naprawione**, **Usunięte** (tylko potrzebne); wpis wersji jest
zarazem opisem jej wydania na GitHubie. Numeracja: [docs/ARCHITEKTURA.md](docs/ARCHITEKTURA.md#wersjonowanie). Tagi wersji
K1: `k1-vX.Y.Z`. Historia wersji 0.1.0–0.18.1: `CHANGELOG.md` w poprzednim repozytorium projektu,
[Conrad3k/Kons-OS](https://github.com/Conrad3k/Kons-OS/blob/main/CHANGELOG.md).

## [0.19.1] — 2026-12-06

**Pierwsze wydanie w repozytorium Kons-K1-Sovereign — koniec przeprowadzki** (ADR 0085). K1 0.19.0 pobiera tę wersję
sam: nowe repozytorium jest dla niego pierwszym źródłem wydań. Wydania podpisuje ten sam klucz, więc klucz K1 i klucz
Secure Boot (MOK) działają bez zmian, a dane w skarbcu zostają. Od tej wersji aktualizacje jądra i przeglądarki (robot),
codzienne „Ogłoszenie dnia” i katalog Sklepu pochodzą tylko stąd. W samym systemie zmienia się jeden komunikat:
K1 uruchomiony z pendrive'a odsyła po nowszą wersję do wydań na GitHubie.

Opis w K1: K1 aktualizuje się teraz z nowego repozytorium projektu, Kons-K1-Sovereign.

### Zmienione
- **Repozytorium:** kod, skrypty, testy i workflow przeniesione z Conrad3k/Kons-OS. Robot aktualizacji, „Ogłoszenie dnia”
  i „Sprzątanie artefaktów” znów działają według harmonogramu, Dependabot proponuje aktualizacje akcji raz w miesiącu.
- **Opis wydania** na GitHubie składa workflow budowy z wpisu wersji w `CHANGELOG.md` i tabeli plików wydania (do czego
  służy obraz USB, ISO, paczka aktualizacji, sumy kontrolne) wraz ze stanem podpisu.
- **Dokumentacja:** przeniesiona dokumentacja projektu (specyfikacja, decyzje architektoniczne, opisy komponentów, plan,
  słownik, testy, wygląd, ryzyka, zależności) bez historii kroków; instrukcja uruchomienia, instalacji, Secure Boot,
  budowy i testów — nowy `docs/INSTRUKCJA.md` (README i SECURITY pisze opiekun projektu). Odwołania do zamkniętych planów
  i zgłoszeń poprzedniego repozytorium mają postać „plan X (Kons-OS)” i `Kons-OS#N`. `AGENTS.md` i skill `kons-dev`:
  adresy nowego repozytorium i konwencje publicznego repozytorium (commity, PR-y, opisy wydań).
- Szablony zgłoszeń: odnośnik do prywatnego zgłaszania luk (SECURITY), wybór „Dysk komputera (po instalacji)”.
- Komunikaty K1: „Jest nowsza wersja K1 X. Nagraj nowy pendrive z wydania na GitHubie.” (Ustawienia → Aktualizacje, K1
  z pendrive'a); okno Secure Boot w wersji deweloperskiej odsyła do `docs/INSTRUKCJA.md`.

### Usunięte
- Zamknięte plany wersji, dawny CHANGELOG i motyw Claude Code w stylu K1 — zostają w repozytorium Kons-OS.

## [0.19.0] — 2026-12-06

**Pomost przeprowadzki do nowego repozytorium** (ADR 0085) i **Discord, który znikał
po restarcie**. K1 pobiera teraz aktualizacje i aplikacje ze Sklepu z dwóch miejsc: najpierw z nowego repozytorium
projektu (Kons-K1-Sovereign), a ze starego tylko wtedy, gdy nowe nie ma danego pliku. Następna wersja, 0.19.1, wyjdzie
już tylko w nowym repozytorium i K1 weźmie ją sam. Zaufanie się nie zmienia: K1 instaluje tylko pliki podpisane kluczem
wydań. To ostatnie wydanie w repozytorium Kons-OS — robot, „Ogłoszenie dnia” i sprzątanie działają tam już tylko ręcznie.
Na Zephyrusie Discord po każdym restarcie znikał: przy starcie z hasłem K1 czytał listę zainstalowanych aplikacji, zanim
skarbiec się otworzył, brał odmowę za „nie zainstalowana” i po zalogowaniu usuwał obraz aplikacji jako „pozostałość” —
już nie.

Opis w K1: Discord zostaje po restarcie; aktualizacje także z nowego repozytorium K1.

### Naprawione
- **Discord (i każda aplikacja ze Sklepu) znikał po restarcie przy haśle K1**: spis zainstalowanych aplikacji
  (`src/nadzorca/sklep_spis.c`) startował zaraz po starcie, gdy skarbiec jeszcze czekał na hasło. Skarbiec odpowiadał
  wtedy błędem (`K1_MAG_HASLO`), a krok odczytu (`sklep.c`, `K_CZYTAJ`) brał każdy błąd za „nie ma takiego obiektu”:
  aplikacja wychodziła na niezainstalowaną, a praca sprzątania po przerwanych pracach — która ruszała już po
  zalogowaniu — usuwała linię i kawałki jej obrazu. Teraz spis czyta tylko otwarty skarbiec (czysta reguła
  `k1_sklep_spis_mozna`: na dysku albo w pamięci), nowy skarbiec (późna K1-DANE, „Zablokuj”) — spis od nowa, a odczyt
  zakończony błędem innym niż `K1_SKARB_BRAK` przerywa pracę (spis próbuje znowu po 5 s) i nigdy nie znaczy „nie ma”.
  Test na hoście: `test_sklep` (NEGATYWNE: zablokowany skarbiec, skarbiec bez stanu). Obraz Discorda usunięty przez
  wcześniejsze wersje trzeba zainstalować raz jeszcze (Sklep).

### Dodane
- **Dwa źródła wydań** (ADR 0085): jedna tabela `K1_WYDANIA` (`src/wspolne/k1_wydania.h`) — jedyne miejsce adresu
  repozytorium w kodzie K1. Strefa pobierania (`src/strefa/gosc/pobieranie.c`) pyta o każdy plik (ogłoszenie, paczkę,
  katalog Sklepu, obraz aplikacji) najpierw nowe repozytorium, a stare tylko, gdy curl zgłosi błąd HTTP (kod 22 — nic
  nie zostało zapisane do K1); każdy inny błąd kończy pobieranie jak dotąd. W logu tylko kod curl i numer źródła.
- Testy z dwoma udawanymi repozytoriami (`K1_WYDANIA_TESTU`): `scripts/test-aktualizacja-siec.sh` — nowe bez wydań,
  każdy plik najpierw z nowego (404), potem ze starego; `scripts/test-sklep.sh` — katalog tylko z nowego (o stare K1 nie
  pyta), obraz po 404 nowego ze starego.

### Zmienione
- Stare repozytorium bez automatów: harmonogramy workflow „Robot — poprawki jądra i przeglądarki”, „Ogłoszenie dnia”
  i „Sprzątanie artefaktów” zdjęte (zostaje uruchomienie ręczne), Dependabot nie otwiera PR-ów. W 0.19.1 działają w nowym
  repozytorium. K1 starszy niż 0.19.0 zna tylko stare repozytorium: dostaje 0.19.0, póki jego ogłoszenie jest w terminie
  (7 dni od wydania), później — aktualizacja z pendrive'a.
- Adres w sekcji `.sbat` k1.efi: nowe repozytorium.
