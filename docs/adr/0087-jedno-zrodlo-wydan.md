# 0087. Jedno źródło wydań: tylko Kons-K1-Sovereign

- Status: Przyjęty; wdrożony w 0.20.0
- Data: 2026-12-06
- Dotyczy: ADR 0085 (dwa źródła wydań w tabeli `K1_WYDANIA` — tu korekta: zostaje jedno); prośba właściciela z
  2026-12-06 („upewnij się, że to wersja, która nie szuka czegokolwiek w starym repozytorium”)

## Kontekst
0.19.0 (pomost, ADR 0085) i 0.19.1 pytały o każdy plik (ogłoszenie, paczka, katalog Sklepu, obraz aplikacji) najpierw
nowe repozytorium, a gdy go nie miało — stare `Conrad3k/Kons-OS`. Stare było potrzebne dla obrazów aplikacji, które
wskazywał katalog Sklepu sprzed przeprowadzki. Od 0.19.1 wydania i katalog są już tylko w nowym repozytorium, a
„Ogłoszenie dnia” podpisuje katalog co dzień od nowa — każdy obraz, który katalog wskazuje, leży w jego wydaniu.

## Decyzja
1. `K1_WYDANIA` (`src/wspolne/k1_wydania.h`) ma jeden wiersz: `https://github.com/Conrad3k/Kons-K1-Sovereign/releases/`.
   Strefa pobierania nie zna innego adresu; brak pliku w nowym repozytorium = brak pliku (jak przed 0.19.0).
2. Mechanizm kolejnych źródeł (tabela, pętla w `src/strefa/gosc/pobieranie.c`) zostaje — tabela z jednym wierszem nie
   wymaga zmian w kodzie, który ją czyta. Testy aktualizacji i Sklepu (`test-aktualizacja-siec.sh`, `test-sklep.sh`)
   dalej mają dwa udawane repozytoria (`K1_WYDANIA_TESTU`) — sprawdzają kolejność źródeł, nie adresy wydania.
3. K1 0.19.x po aktualizacji do 0.20.0 pyta już tylko nowe repozytorium; zaufanie dalej tylko z podpisu klucza wydań.

## Skutki
- ADR 0085: dopisek `[korekta: ADR 0087]`.
- Słownik („źródło wydań”), `docs/komponenty/aktualizacja.md`, `docs/komponenty/sklep.md`.
