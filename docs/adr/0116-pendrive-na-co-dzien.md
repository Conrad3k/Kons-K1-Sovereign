# 0116. Pendrive na co dzień: nazwa, kilka naraz, exFAT i NTFS, otwieranie wprost, zapis

- Status: Przyjęty; wdrażany w 0.30.0
- Data: 2026-12-25
- Dotyczy: ADR 0031 (czytnik; zmienia p. 1–3), ADR 0027 (Pliki jako jedyny węzeł), ADR 0052 (pliki do stref), RYZYKA R52

## Kontekst
Pendrive w K1 jest jeden, bez nazwy, tylko z FAT, a plik trzeba najpierw zaimportować. Dzisiejsze pendrive'y i karty mają zwykle exFAT,
dyski z Windowsa NTFS, a użytkownik chce po prostu otworzyć zdjęcie, posłuchać utworu i zapisać coś na pendrive dla kogoś innego.

## Decyzja
1. **Do czterech pendrive'ów naraz**, każdy z własnym czytnikiem w tej samej klatce co dotąd. Czytnik jednego nie widzi drugiego.
2. **Nazwa** to etykieta z pendrive'a, zamieniona na poprawną nazwę K1. Pendrive bez etykiety nazywa się po rozmiarze („Pendrive 32 GB”).
   Czytnik rusza, gdy Pliki są otwarte i pendrive jest włożony — inaczej nazwy nie da się pokazać.
3. **exFAT i NTFS czyta własny kod K1** (`k1_exfat.c`, `k1_ntfs.c`), z tymi samymi zasadami co FAT: każda liczba sprawdzona, każdy
   łańcuch ograniczony, żadnego czytania poza nośnikiem. Sterowników exFAT i NTFS w jądrze nie włączamy (RYZYKA R34).
4. **Plik otwiera się wprost z pendrive'a.** Po geście w Plikach nadzorca przynosi aplikacji kanał do czytnika. Kanał daje jeden plik, a przy
   zdjęciach i muzyce także inne pliki tego samego rodzaju z jego folderu, bo do nich prowadzi „następne”. Czytnik odpowiada tak jak
   skarbiec (`DOK_SPIS`, `DOK_CZYTAJ`), więc aplikacja ma jedną drogę do pliku; każda inna prośba to odmowa.
5. **Notatka z pendrive'a** nie zmienia pliku na nim: pierwsza zmiana robi z niej nową notatkę w Dokumentach.
6. **Do strefy** plik idzie jako kopia, jak z Plików (ADR 0052). Bajty bierze nadzorca od czytnika i przekazuje dalej bez czytania. Zmieniona
   wersja nie ma w Plikach oryginału, więc wraca jako nowy plik w Pobranych.
7. **Zapis robi osobny program** `pisarz`, nie czytnik: uruchamiany dopiero po geście użytkownika („Kopiuj na pendrive”, „Nowy folder”,
   zmiana nazwy, „Usuń”), na jedno zadanie, z tym jednym pendrive'em otwartym do zapisu. Pisze na FAT16, FAT32 i exFAT. NTFS zostaje tylko do odczytu: jego
   dziennik i indeksy wymagają sterownika, któremu można zaufać z cudzymi danymi.
8. **„Wysuń”** kończy czytnik i pisarza i chowa pendrive, dopóki nie zostanie wyjęty.

## Odrzucone
- Montowanie przez jądro: błąd w sterowniku obcego systemu plików to przejęcie całego K1, a nie jednego procesu w klatce.
- Czytnik z prawem zapisu: przejęty przez spreparowany pendrive mógłby od razu na nim pisać, bez żadnego gestu.
- Zapis na NTFS i pliki z dysków sieciowych: poza zakresem tej wersji.

## Konsekwencje
- Do skarbca i K1-EFI nie trafia nic nowego. Drzwi w jedną stronę: brak.
- Wyjęcie pendrive'a w trakcie zapisu może zostawić na nim zajęte miejsce bez pliku i znak „do sprawdzenia”; każda operacja kończy się
  `fdatasync`, a wpis pliku powstaje na końcu, więc wcześniejsze pliki są całe, a niepełnego nie widać.
