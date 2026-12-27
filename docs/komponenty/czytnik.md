# Komponent: czytnik (pendrive tylko do odczytu)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE; PRZETESTOWANE na hoście (FAT, exFAT, NTFS zrobione obcymi programami, uszkodzone obrazy, fuzzing) i w QEMU (`test-pendrive.sh`, `test-pendrive-otwieranie.sh`); prawdziwe pendrive'y — test właściciela |
| **Pliki** | `src/czytnik/main.c` (kanał Plików, klienci), `znane.c` (wpisy, foldery, treść), `klienci.c` (aplikacje i strefy); `src/wspolne/k1_wolumin.{c,h}` (jedna droga do systemu plików), `k1_partycje.c` (MBR, GPT), `k1_fat.c`, `k1_exfat.c`, `k1_ntfs.c`, `k1_ntfs_rekord.c`, `k1_fat_nazwy.c` (nazwy → nazwy K1), `k1_pendrive.{c,h}` (lista folderu); `src/nadzorca/pendrive.c` (start, klienci, wyjęcie), `src/nadzorca/dyski.c` (`k1_pendrive_spis`) |
| **Decyzje** | ADR 0031, 0116 (też 0026 p. 3, 0027, 0052) |

## Cel
Pokazać w Plikach foldery i pliki z pendrive'a z innego komputera i oddać wybrany plik: do importu, prosto do aplikacji K1 albo do strefy.
Ani jądro, ani żadna część K1 poza czytnikiem i pisarzem (`pisarz.md`, zapis po geście użytkownika) nie dotyka obcego systemu plików.

## Granica zaufania
Wszystko na pendrivie jest wrogie: tablica partycji, sektor rozruchowy, tablice klastrów, rekordy NTFS, wpisy folderów, nazwy, treść.
Każda liczba jest sprawdzana przed użyciem (zakresy, zgodność pól, długość łańcuchów i list fragmentów, granice nośnika — nigdy nie czyta
poza pendrive'em), każda nazwa staje się poprawną nazwą K1. Na każdy pendrive jest osobny proces, więc spreparowany nie widzi drugiego.

Kanał Plików (`PEN_*`) przynosi nadzorca, tak samo kanał każdej aplikacji. Nadawcę sprawdza `SO_PASSCRED`, komunikat —
`k1_odbierz_komunikat`, pole po polu. Aplikacja widzi **tylko plik, który otworzył użytkownik**; przy zdjęciach i muzyce także pliki tego
samego rodzaju z jego folderu. Odbiorcy sprawdzają odpowiedzi jak od skarbca (`k1_pen_lista_czytaj`, `k1_dok_lista_czytaj`); treść
przekazują dalej bez czytania.

## Uprawnienia
| UID | seccomp (poza bazą) | Landlock | cgroup | deskryptory |
|---|---|---|---|---|
| 106 | `pread64`, `memfd_create` | brak ścieżek | 96 MiB, 1 proces; `RLIMIT_FSIZE` 17 MiB (memfd to najwyżej kawałek 1 MiB i nazwa) | fd 3: nadzorca (kanały klientów), fd 4: cały pendrive tylko do odczytu; potem kanały klientów, do sześciu (`K1_PEN_KLIENTOW`) |

## Przebieg
1. Po każdym zdarzeniu dysku (i co 10 s) nadzorca szuka pendrive'ów: całe dyski USB i karty SD z nośnikiem, bez partycji `K1-EFI` i `K1-DANE`
   (`k1_pendrive_spis`, sysfs), do czterech. Każdy dostaje numer 1–4 na czas włożenia: `PENDRIVE` obiekt = numer, b = rozmiar, c = 1 karta SD
   (Pliki piszą wtedy „Karta SD 32 GB”, ADR 0129).
2. Pliki proszą o kanał (`PENDRIVE_OTWORZ`), gdy tylko widzą pendrive — bez tego nie znają jego nazwy. Nadzorca otwiera pendrive
   `O_RDONLY`, uruchamia czytnik tego numeru, daje mu kanał Plików (`PEN_KLIENT`), a drugi koniec Plikom (`PENDRIVE_KANAL`).
3. Czytnik szuka systemu plików: na początku nośnika, potem w partycjach MBR (4 główne) albo GPT (do 128). Wysyła `PEN_STAN`:
   a = 12, 16, 32 (FAT), `K1_WOL_EXFAT`, `K1_WOL_NTFS`, i etykietę w memfd; albo a = 0 i `K1_PEN_BLAD_*`.
4. `PEN_SPIS(folder, od)` → `PEN_LISTA`: do 1024 elementów od `od` (c = 1: jest więcej), bez ukrytych, systemowych i nazw od kropki; typ
   pliku z jego pierwszych 64 bajtów, czas z pendrive'a. Folder do 16 384 elementów. Numery wpisów nadaje czytnik: ten sam wpis — ten sam
   numer, a pytać można tylko o numery z list. Zaczynają się od `K1_DOK_PIERWSZY`, więc nie mylą się z folderami Plików.
5. `PEN_CZYTAJ(plik, kawałek)` → `PEN_PLIK`: zapieczętowany memfd z najwyżej 1 MiB treści, w kawałku 0 także nazwa; plik do 4 GB. Tak
   idzie import: Pliki przekazują memfd skarbcowi nieczytany. Czytnik pamięta, gdzie skończył, więc następny kawałek nie idzie od początku.
6. **Otwieranie wprost:** Pliki wysyłają `PENDRIVE_PLIK` (plik i aplikacja albo strefa).
   - Aplikacja: nadzorca tworzy kanał, jeden koniec daje czytnikowi (`PEN_KLIENT` a = aplikacja, obiekt = plik), drugi aplikacji
     (`PLIK_PENDRIVE`, jej fd 5). Czytnik odpowiada jej jak skarbiec: `DOK_SPIS` → `DOK_LISTA`, `DOK_CZYTAJ` → `DOK_TRESC`; na każdą inną
     prośbę `K1_DOK_BLAD_PRAWA`.
   - Strefa: nadzorca sam jest klientem (`PEN_KLIENT` a = 0) i przekazuje kawałki VMM-owi jak kopię z Plików (`strefa.md`).
7. `PEN_KLIENCI` mówi nadzorcy, ilu klientów zostało. Gdy nikt nie czyta, nadzorca kończy czytnik; wyjęty pendrive — `SIGKILL`.

## Systemy plików
- **FAT12, 16, 32** (`k1_fat.c`): FAT32, gdy sektor rozruchowy nie ma 16-bitowego rozmiaru FAT i stałego folderu głównego, jak w Linuksie;
  inaczej rodzaj wynika z liczby klastrów.
- **exFAT** (`k1_exfat.c`): suma sektora rozruchowego, zestawy wpisów z sumą, pliki ciągłe i w łańcuchu, etykieta z folderu głównego.
  Bajty za `ValidDataLength` to zera, nie to, co zostało na nośniku.
- **NTFS** (`k1_ntfs.c`, `k1_ntfs_rekord.c`): rekordy z poprawkami sektorów, listy fragmentów, listy atrybutów, indeksy folderów, pliki
  dziurawe i skompresowane, treść w samym rekordzie. Pomija dowiązania, nazwy DOS i pliki systemowe; zaszyfrowanego nie czyta.

## Komunikaty
| Typ | Kierunek | Pola |
|---|---|---|
| `PENDRIVE` | nadzorca → Pliki (fd 6) | obiekt = numer 1–4, a = 1 jest, 0 brak, b = rozmiar w MiB (gdy jest) |
| `PENDRIVE_OTWORZ` | Pliki → nadzorca | obiekt = numer (uruchom czytnik) |
| `PENDRIVE_KANAL` | nadzorca → Pliki | obiekt = numer; + 1 fd: kanał do czytnika |
| `PENDRIVE_PLIK` | Pliki → nadzorca | otwórz wprost: obiekt = plik, a = numer pendrive'a, b = aplikacja albo 0, c = strefa (gdy b = 0), d = `K1_PS_TRYB_*`; + memfd: wpis pliku (`k1_dok_wpis_zapisz`) |
| `PEN_ZAPOMNIJ` | Pliki → czytnik | po zapisie pisarza: wpisy i foldery czytane od nowa (`pisarz.md`) |
| `PEN_KLIENT` | nadzorca → czytnik (fd 3) | nowy klient: a = aplikacja, obiekt = jej plik; a = Pliki, obiekt = 0; a = 0: nadzorca dla strefy; + 1 fd |
| `PEN_KLIENCI` | czytnik → nadzorca | a = ilu zostało, b = ilu przyniesiono dotąd |
| `PLIK_PENDRIVE` | nadzorca → aplikacja (fd 5) | obiekt = plik, a = numer pendrive'a; + 1 fd: kanał do czytnika |
| `PEN_SPIS` | Pliki → czytnik | obiekt = folder (0: główny), a = pierwszy element listy 0…16 383 |
| `PEN_CZYTAJ` | Pliki → czytnik | obiekt = plik, a = kawałek 0…4095 |
| `PEN_STAN` | czytnik → Pliki | a = system plików i b = długość etykiety (+ memfd, gdy jest), albo a = 0 i b = `K1_PEN_BLAD_*` |
| `PEN_LISTA` | czytnik → Pliki | obiekt = folder, a = długość, b = elementów, c = 1 jest więcej, d = pierwszy element; + memfd (`k1_pendrive.h`, „K1P2”) |
| `PEN_PLIK` | czytnik → Pliki | obiekt = plik, a = długość nazwy (tylko kawałek 0), b = bajty kawałka, c = kawałek, d, e = rozmiar pliku; + memfd |
| `PEN_WYNIK` | czytnik → Pliki | obiekt, a = typ prośby, b = `K1_PEN_BLAD_*` |

## Nazwy z pendrive'a
Zasady nazw są te same co w skarbcu (`src/wspolne/k1_nazwy.c`; słownik: „zasady nazw”). Czytnik składa nazwę z UTF-16 albo 8.3, a
`k1_dok_tekst_nazwy` zamienia na „_” znaki, których nazwa K1 nie może mieć, składa literę i znak diakrytyczny w jedną literę (macOS),
zdejmuje spacje z brzegów i kropki z końca. Nazwa dłuższa niż 127 bajtów traci koniec podstawy, rozszerzenie zostaje. Nazwa bez niczego
przed rozszerzeniem staje się „Plik.jpg”; zaczynająca się od kropki jest ukryta. Dwie nazwy różne dopiero po 127. bajcie wyglądają w K1
tak samo — przy imporcie skarbiec nadaje drugiej „ (2)”. Etykieta pendrive'a przechodzi te same zasady.

## Obsługa błędów
Nieznany system plików → Pliki: „K1 nie zna systemu plików tego pendrive'a. Czyta FAT32, exFAT i NTFS.” Uszkodzony → „Pendrive jest
uszkodzony. Sprawdź go na innym komputerze.”, błąd odczytu → „Pendrive nie odpowiada. Wyjmij go i włóż ponownie.” Awaria czytnika nie
dotyka reszty systemu: Pliki wracają do Dokumentów, a aplikacja z otwartym plikiem mówi, że pendrive jest odłączony. W logu tylko liczby.

## Testy
| Test | Rodzaj |
|---|---|
| host `test_wolumin`: obrazy exFAT i NTFS zrobione obcymi programami (`testy/host/obrazy-pendrive`) — etykieta, polskie i długie nazwy, plik w kawałkach, dziurawy, skompresowany, w rekordzie, folder 1100 plików; zepsute pola odrzucone | jednostkowy / negatywny |
| host `test_fat`: obrazy z mtools i sfdisk (`testy/host/obrazy_fat.sh`) — FAT12 bez partycji, FAT16 w MBR, FAT32 w GPT, „mały” FAT32 z folderem 3000 plików; nazwy; lista `k1_pendrive`, każda zmiana jej pola odrzucona; pętla w łańcuchu, łańcuch urwany, klaster poza woluminem, zły sektor rozruchowy | jednostkowy / negatywny |
| `fuzz_fat`, `fuzz_wolumin` (cały „pendrive”: otwarcie, foldery, pliki; odczyt poza nośnikiem = błąd), `fuzz_pendrive` (lista) | fuzzing |
| host `test_komunikat` (`PENDRIVE*`, `PEN_*`, `PLIK_PENDRIVE`), `test_instalator` (`k1_pendrive_spis`: nie pendrive K1, nie czytnik kart bez karty), `test_notatki` (Notatki z plikiem od czytnika) | jednostkowy / negatywny |
| w systemie: próba w klatce czytnika (`t_proby`), spis plików rdzenia | negatywny |
| `test-pendrive.sh` (QEMU): import pojedynczo i wszystkich, 17 MB i 300 MB kawałkami, folder 1100 zdjęć, wyjęcie, uszkodzony NTFS | funkcjonalny / negatywny |
| `test-pendrive-otwieranie.sh` (QEMU): trzy pendrive'y naraz, nazwy, pliki otwierane wprost, wyjęcie w trakcie, obrazy bez zmienionego bajtu; `test-pobrane.sh`: plik z pendrive'a upuszczony na okno strefy | funkcjonalny / negatywny |
