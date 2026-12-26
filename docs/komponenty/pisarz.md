# Komponent: pisarz (zapis na pendrive)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE; PRZETESTOWANE na hoście (każda operacja sprawdzona przez `fsck.fat`, `fsck.exfat` i czytniki K1, fuzzing) i w QEMU (`test-pendrive-zapis.sh`); prawdziwe pendrive'y: test właściciela |
| **Pliki** | `src/pisarz/main.c` (usługa: prośby Plików, odpowiedzi); `src/wspolne/k1_zapis.{c,h}` (jedna droga do zapisu), `k1_fat_zapis.c`, `k1_exfat_zapis.c`, `k1_pisak.c` (nośnik do pisania); `src/nadzorca/pendrive.c` (start, koniec, „Wysuń”); `src/aplikacje/pliki/na_pendrive.c` (kolejka zadań) |
| **Decyzje** | ADR 0116 pkt 7 i 8 |

## Cel
Zapisać na pendrivie dokładnie to, o co użytkownik poprosił w Plikach: skopiować pliki i foldery, zrobić folder, zmienić nazwę, usunąć.
Pisze na FAT16, FAT32 i exFAT. NTFS i FAT12 K1 tylko czyta.

## Granica zaufania
Pendrive jest wrogi, tak jak dla czytnika: te same moduły sprawdzają każdą liczbę, a zapis nigdy nie wychodzi poza znaleziony wolumin.
**Pisarz nie działa, dopóki nic nie jest zapisywane.** Nadzorca uruchamia go po geście w Plikach, na jedno zadanie, z jednym pendrive'em
otwartym do zapisu; po zadaniu Pliki zamykają kanał i proces się kończy. Czytnik, który cały czas ogląda obcy nośnik, prawa zapisu nie ma nigdy.

Prośby przyjmuje tylko od Plików (UID z `SO_PASSCRED`), pole po polu. Folder wskazuje **droga**: miejsca wpisów kolejnych folderów od
głównego w dół. Każdy krok jest przy każdej prośbie szukany na nośniku od nowa, więc nieaktualna droga to błąd, a nie zapis gdzie indziej.
Treść pliku przychodzi w zapieczętowanym memfd prosto ze skarbca; Pliki jej nie czytają. Nazwy i treść nie trafiają do logu.

## Uprawnienia
| UID | seccomp (poza bazą) | Landlock | cgroup | deskryptory |
|---|---|---|---|---|
| 113 | `pread64`, `pwrite64`, `fdatasync` | brak ścieżek | 96 MiB, 1 proces; `RLIMIT_FSIZE` 0 | fd 3: Pliki, fd 4: cały pendrive do odczytu i zapisu, wyłącznie (`O_EXCL`: nie razem z raportem na pendrive); 16 deskryptorów |

## Przebieg
1. Gest w Plikach → `PENDRIVE_PISZ`. Nadzorca otwiera pendrive, uruchamia pisarza i oddaje Plikom kanał (`PENDRIVE_PISARZ` a = 1), albo
   odmawia (a = 0: pendrive ma blokadę zapisu, zniknął). Naraz działa jeden pisarz; prośba, która przyszła, gdy poprzedni się kończy, czeka
   na jego koniec.
2. `PISZ_STAN` mówi raz, jaki to system plików, albo czemu nie da się na nim pisać.
3. Pliki wysyłają prośby po jednej i czekają na `PISZ_WYNIK`. Folder idzie zawsze przed tym, co w nim leży.
4. Plik: `PISZ_PLIK` rezerwuje całe miejsce (brak miejsca wychodzi od razu, nie w połowie), potem kawałki po 1 MiB. Wpis pliku powstaje po
   ostatnim bajcie, więc urwany plik nie pojawia się w folderze wcale.
5. Po zadaniu Pliki mówią czytnikowi `PEN_ZAPOMNIJ` i czytają folder od nowa.

**Co jest na nośniku, nigdy nie jest zastępowane:** zajęta nazwa dostaje „ (2)”, a zmiana nazwy na zajętą to odmowa. Nazwa
zarezerwowana w Windowsie („CON”, „nul.txt”) dostaje „_”, bo Windows nie umiałby takiego pliku otworzyć ani usunąć. Każda operacja kończy się
`fdatasync`. Na czas zmian wolumin ma znak „w trakcie zmian”, jak robi to Windows; zdejmuje go koniec zadania. Gdy pendrive zawiedzie
w połowie, znak zostaje i inny komputer zaproponuje sprawdzenie nośnika.

## „Wysuń”
Ikona przy nazwie pendrive'a w Plikach. `PENDRIVE_WYSUN` → nadzorca kończy czytnik, chowa pendrive (`PENDRIVE` a = 0) i nie pokazuje go,
dopóki nie zostanie wyjęty. W trakcie zapisu ikony nie da się użyć, a prośba, która mimo to przyjdzie, czeka na koniec pisarza.

## Komunikaty
Wszystkie z obiekt = 0, poza trzema pierwszymi (obiekt = numer pendrive'a). „Droga” w memfd to `a` miejsc po 8 bajtów, potem czas (i64, UTC) i nazwa.

| Typ | Kierunek | Pola |
|---|---|---|
| `PENDRIVE_PISZ` | Pliki → nadzorca (fd 6) | uruchom pisarza tego pendrive'a |
| `PENDRIVE_PISARZ` | nadzorca → Pliki | a = 1 + 1 fd: kanał do pisarza; a = 0: nie da się |
| `PENDRIVE_WYSUN` | Pliki → nadzorca | „Wysuń”; odpowiedź: `PENDRIVE` a = 0 |
| `PISZ_FOLDER` | Pliki → pisarz (fd 3) | a = kroki drogi 0…16, b = długość nazwy; + memfd: droga, czas, nazwa |
| `PISZ_PLIK` | Pliki → pisarz | jak wyżej, c, d = rozmiar pliku (0: gotowy od razu) |
| `PISZ_KAWALEK` | Pliki → pisarz | a = bajty kawałka, b = kawałek po kolei; + memfd z treścią; a = 0 bez memfd: plik porzucony, miejsce wraca |
| `PISZ_NAZWA` | Pliki → pisarz | a = kroki z samym wpisem 1…17, b = długość nowej nazwy; + memfd |
| `PISZ_USUN` | Pliki → pisarz | a = kroki z samym wpisem 1…17; + memfd: droga. Folder znika z zawartością |
| `PISZ_STAN` | pisarz → Pliki | raz: a = system plików (16, 32, `K1_WOL_EXFAT`), albo a = 0 i b = `K1_PEN_BLAD_*` |
| `PISZ_WYNIK` | pisarz → Pliki | a = typ prośby, b = 0 albo `K1_PEN_BLAD_*`, c, d = miejsce nowego wpisu, e = 1: wpis powstał |
| `PEN_ZAPOMNIJ` | Pliki → czytnik | na pendrivie coś zapisano: wszystko, co czytnik pamięta, sprawdza od nowa |

## Obsługa błędów
Brak miejsca, blokada zapisu, uszkodzony nośnik i wyjęcie w trakcie mają osobne zdania w stopce Plików. Zadanie z wieloma plikami idzie dalej
po błędzie jednego i na końcu mówi, ile się udało. Wyjęty pendrive: nadzorca kończy pisarza, a Pliki zostają przy tym, co widać.

## Testy
| Test | Rodzaj |
|---|---|
| host `test_zapis` (obrazy z `testy/host/obrazy_zapis.sh`): foldery, pliki w wielu kawałkach, nazwy, usuwanie, pełny nośnik, zajęte nazwy, porzucony plik, awaria nośnika w połowie; po każdym `fsck.fat` albo `fsck.exfat` i odczyt kodem czytnika | jednostkowy / negatywny |
| `fuzz_zapis`: dowolny obraz i dowolne prośby; zapis poza woluminem = błąd | fuzzing |
| host `test_komunikat` (`test_komunikat_pisarz.c`): każde pole i deskryptor `PENDRIVE_PISZ` … `PEN_ZAPOMNIJ` | jednostkowy / negatywny |
| w systemie: próba w klatce pisarza (`t_proby`), spis plików rdzenia | negatywny |
| `test-pendrive-zapis.sh` (QEMU): kopiowanie z menu i przeciągnięciem, nowy folder, nazwa, usuwanie z pytaniem, NTFS i blokada zapisu, „Wysuń”, wyjęcie w trakcie; po teście `fsck` i treść co do bajtu | funkcjonalny / negatywny |
