# 0123. Zapasowe znaki: pismo chińskie, japońskie, koreańskie i emoji

- Status: Przyjęty; wdrożony w 0.31.0
- Data: 2026-12-26
- Dotyczy: ADR 0009 (czcionki i tekst), 0043 i 0066 (obraz bazowy stref), 0073 (zgodność obrazu bazowego), 0089 (skala); prośba właściciela

## Kontekst
Programy K1 mają wbudowane gotowe obrazki liter IBM Plex: polski, angielski i część innych języków z alfabetem łacińskim. Notatka z japońskim
tekstem albo nazwa pliku z emoji pokazywała puste ramki. W strefach było tak samo, bo obraz bazowy miał tylko DejaVu. Pełna czcionka chińska,
japońska i koreańska ma kilkadziesiąt tysięcy znaków, więc wbudowanie jej w każdy program nie wchodzi w grę, a czytnika czcionek w świecie
natywnym nie chcemy (ADR 0009).

## Decyzja
1. **Jeden plik obrazków dla wszystkich.** Budowa robi `/rdzen/czcionki/znaki` (`narzedzia/znaki.c`): każdy znak to gotowy obrazek i jego
   wymiary, bez żadnego formatu czcionki. Plik jest w rdzeniu, więc pilnuje go dm-verity.
2. **Tylko do odczytu, jedna kopia w pamięci.** Nadzorca otwiera plik, ekran daje go każdemu programowi z oknem K1 (`ZNAKI`), a program mapuje go
   tylko do odczytu. Pamięć zajmują tylko strony z użytymi znakami, wspólne dla wszystkich.
3. **Najpierw wbudowane, potem zapasowe, na końcu ramka.** Wygląd dotychczasowych tekstów nie zmienia się ani o piksel.
4. **Trzy rodzaje obrazków:** dokładny (inne alfabety IBM Plex, w każdym stylu i skali), wzór w odcieniach (Noto Sans CJK, 30 px, skalowany do wielkości
   tekstu) i wzór w kolorze (Noto Color Emoji). Znaki, które Chiny i Japonia piszą inaczej, mają formy japońskie.
5. **Każde przesunięcie jest sprawdzane** przy podłączeniu pliku i przy każdym szukaniu. Zły plik to brak zapasowych znaków, nigdy błąd programu.
6. **Strefy dostają te same czcionki** (Noto Sans CJK Regular i Noto Color Emoji) w obrazie bazowym; tam rysuje je sam program w strefie.
7. **Osobna tabela pakietów** `strefy/czcionki.txt`. Od czcionek nie zależy żadna aplikacja, więc nie zmieniają zgodności obrazu bazowego (ADR 0073)
   i nikt nie pobiera przez nie aplikacji ze Sklepu od nowa. Odświeża ją człowiek (`scripts/odswiez-strefe.py --czcionki`), nie robot.

## Odrzucone
- FreeType i pliki czcionek w programach K1: parser obcego formatu w każdym oknie, także na ekranie hasła.
- Osobny program, który rysuje litery na prośbę: każde okno czekałoby na niego przy każdym wierszu.
- Wszystkie grubości Noto Sans CJK w strefach: 90 MB zamiast 20; pogrubienie programy robią same.

## Konsekwencje
- Rdzeń rośnie o ok. 7 MB, obraz bazowy stref o ok. 27 MB.
- Pisma składane z sąsiednich znaków i pisane od prawej (arabskie, hebrajskie, dewanagari, tajskie) dalej są ramkami w oknach K1; w strefach
  działają tak, jak umie program.
- Emoji złożone z kilku (rodzina, zawód) okna K1 rysują jako kilka obok siebie, a odcień skóry pomijają. Kursor i Backspace traktują całość
  jak jeden znak.
- Pisać po japońsku ani po chińsku K1 jeszcze nie umie: nie ma metody wprowadzania. Tekst można wkleić albo otworzyć.
