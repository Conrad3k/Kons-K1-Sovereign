# 0113. Okna przychodzą i odchodzą płynnie, sesja otwiera się tak, jak ją zostawiono

- Status: Przyjęty; wdrożony w 0.30.0
- Data: 2026-12-25
- Dotyczy: ADR 0045 (opis ekranu), ADR 0051 (warstwa karty), ADR 0089 (skala), ADR 0110 (kurtyna)

## Kontekst
Okna pojawiały się i znikały jednym skokiem. Najbardziej widać to było przy przeglądarce zamkniętej jako zmaksymalizowana: okno
otwierało się w swoim zwykłym rozmiarze, a powiększało dopiero po pierwszej klatce, bo rozmiar sesji znał tylko ekran i mówił go
VMM-owi za późno. Gość startował przez to z innym wyświetlaczem niż ten, na którym miał pracować. Ekran startu miał pasek
z odcinkiem jeżdżącym tam i z powrotem, dziesięć klatek na sekundę, i tylko polskie napisy.

## Decyzja
1. **Dwa krótkie ruchy, oba w kompozytorze** (`src/ekran/animacje.c`). **Wejście:** okno nowe albo przywrócone z paska podnosi się
   o 14 px i nabiera krycia (0,22 s). **Ślad:** okno zamknięte albo zminimalizowane zostawia ostatni obraz, który znika (0,15 s).
   Aplikacje i strefy nic o tym nie wiedzą, więc każda ma to samo.
2. **Okno od pierwszej chwili stoi tam, gdzie będzie stało.** Kliknięcia, klawisze i opis ekranu nie znają ruchu; przesuwa się tylko
   rysunek. Chwycone okno idzie za ręką od razu.
3. **W trakcie ruchu żadne okno nie jest na warstwie karty i żadne nie zasłania innego** (`warstwa.c`, `klatki_stref_lita`): widać przez
   nie to, co pod spodem. Kopia tła to najwyżej 64 wiersze naraz.
4. **Rozmiar sesji idzie z powitaniem.** Zaraz po `WITAJ` ekran mówi VMM-owi, jaki rozmiar miało okno tej sesji (`OKNO_SESJI`;
   zmaksymalizowane — dzisiejszy obszar roboczy). Pierwsza powierzchnia i wyświetlacz gościa mają go od razu.
5. **Ekran startu** (`src/strefa/ekran_startu.c`): znak aplikacji w kole w kolorze sesji, dookoła pierścień z krążącym łukiem — przy
   pobieraniu pokazuje, ile już jest — pod nim nazwa i co się dzieje, w obu językach. Rysuje się w pełnej płynności, bo co klatkę
   zmienia się tylko pierścień.
6. **Ekran startu przechodzi w okno programu** (0,3 s): VMM mówi ekranowi `OKNO_ZMIANA` przed pierwszym obrazem gościa.
7. **Bez ruchu**, gdy test czyta ekran (`K1_UST_OPIS`), pod kurtyną, w ciemności i przy wyłączaniu.

## Konsekwencje
- Przez ułamek sekundy ekran składa okno strefy procesorem także tam, gdzie zwykle pokazuje je karta.
- Pamięć: kopia obrazu okna, które znika, tylko na czas ruchu — mieści się w limicie klatki ekranu.
- Drzwi w jedną stronę: brak; zapis rozmiarów okien w skarbcu bez zmian.
