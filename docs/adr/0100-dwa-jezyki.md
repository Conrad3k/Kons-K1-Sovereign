# 0100. Dwa języki: polski w kodzie, angielski w tabeli obok

- Status: Przyjęty; wdrożony w 0.28.0
- Data: 2026-12-22
- Dotyczy: ADR 0015 (ustawienia w skarbcu), ADR 0022 i 0058 (grubenv), ADR 0045 (opis ekranu dla testów)

## Kontekst
Właściciel poprosił o angielski jako drugi język do wyboru: w Ustawieniach i w ekranie powitalnym (ADR 0101). Kod, dzienniki,
raporty i nazwy części systemu zostają polskie — zmienia się tylko to, co widzi użytkownik. Po przełączeniu nic nie może
zostać w poprzednim języku, a każda następna funkcja ma powstawać od razu w obu.

W programach K1 jest około 1250 tekstów dla użytkownika, w kilkunastu procesach, które nie czytają plików (klatki).

## Decyzja
1. **Polski tekst stoi w kodzie, w miejscu użycia: `T("Menu Start")`.** Angielski jest wierszem tabeli
   `jezyki/angielski/<część>.txt`. Polski tekst jest więc zarazem kluczem: kod czyta się jak dotąd, a poprawka polskiego
   tekstu bez poprawki angielskiego nie przejdzie budowy. Odrzucone: klucze z nazwami (`TEKST_MENU_START` — kod przestaje
   mówić, co widać na ekranie) i gettext (obca biblioteka, pliki w klatkach).
2. **Tabela jest wbudowana w każdy program, który rysuje** (`scripts/jezyki.py generuj` → skrót polskiego tekstu → angielski,
   szukanie połówkowe). Bez plików, bez pamięci na stercie, bez nowych wywołań jądra.
3. **Brak tłumaczenia zatrzymuje budowę.** Skrypt czyta kod: każdy napis w miejscu dla użytkownika musi być w `T`, `TS` albo
   `TK` i mieć parę; formaty (`%d`) obu stron muszą się zgadzać. To samo sprawdza `sprawdz-czytelnosc.py`, a w teście
   w maszynie (`test-jezyk.sh`) — okna po angielsku nie zawierają polskich tekstów.
4. **Język jest ustawieniem ekranu, jak motyw** (`K1_UST_JEZYK`): ekran rozsyła go wszystkim oknom, każde rysuje się od nowa.
   Zmiana działa od razu, bez restartu.
5. **Kopia języka i motywu leży jawnie na partycji startowej** (`k1_jezyk`, `k1_motyw` w grubenv nośnika startu). Ekran hasła
   i ekran ratunkowy są przed otwarciem skarbca; bez kopii mówiłyby po polsku do kogoś, kto wybrał angielski. To nie jest
   sekret. Starszy K1 tych pól nie zna i zostawia je w spokoju.
6. **Nazwy aplikacji i folderów widać w języku systemu** (Settings, Files, Desktop, Downloads); w kodzie, skarbcu i dziennikach
   zostają numery i polskie nazwy. Nazwy nadane przez użytkownika nie są tłumaczone nigdy.
7. **Angielski jest brytyjski w słowach i datach** („22 December”, zegar 24-godzinny, tydzień od poniedziałku), liczby po
   angielsku (`12.5`, `1,234`). Układ klawiatury to osobne ustawienie — język go nie zmienia.
8. **Zostaje po polsku:** dziennik, raport na pendrive, nazwy części systemu w Zasobach (z angielskim objaśnieniem obok) i opisy
   nowych wersji z sieci — przychodzą w ogłoszeniu, którego format zna też starszy K1. Po angielsku K1 pokazuje w ich
   miejscu jedno zdanie, że nowa wersja jest gotowa.
9. **Poza K1 — oba języki naraz:** menu i błąd startu GRUB-a oraz ekran awarii jądra nie znają ustawień, więc mają tekst polski
   i pod nim angielski.

## Konsekwencje
- Nowy tekst to `T("…")` w kodzie i jeden wiersz w tabeli; przepis: `AGENTS.md`, rozdział 6, „Tekst w dwóch językach”.
- Każdy program z oknem jest większy o tabelę (ok. 85 KB); w pamięci to jedne strony tylko do odczytu.
- Trzeci język to drugi katalog obok `jezyki/angielski/`, numer w `enum k1_jezyk` i wiersz w Ustawieniach; mechanizm już tego
  nie ogranicza, ale teksty trzeba napisać.
- Drzwi w jedną stronę: brak. Język zajmuje w zapisie ustawień miejsce, w którym dotąd było zero i którego starszy K1 nie
  czyta, a nieznane pola grubenv starszy K1 pomija.
