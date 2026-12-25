# 0112. Nadzorca i PID 1 w klatkach

- Status: Przyjęty; wdrożony w 0.29.5
- Data: 2026-12-24
- Dotyczy: ADR 0007 (klatki usług), ADR 0022 (zmienne UEFI), ADR 0092 (zapis do sysfs), ADR 0097 (listy wywołań pilnowane przy
  budowie); SPEC §7; RYZYKA R23; Kons-OS#234

## Kontekst
Każda usługa K1 działa w klatce, ale proces, który te klatki zakłada, był zwykłym rootem: ze wszystkimi uprawnieniami jądra,
z dostępem do każdej ścieżki i do każdego wywołania. Nadzorca czyta przy tym dane, których K1 nie wytworzył: odpowiedzi jądra
o sieciach Wi-Fi, tablice partycji, pliki sysfs z firmware, odpowiedzi TPM, komunikaty od usług. Jeden błąd pamięci w takim miejscu
oddawał cały system: montowanie, kod w jądrze, PID 1, dyski.

Właściciel poprosił (2026-12-24), żeby zabrać się za roota bez klatki. Nadzorca nie może przestać być rootem: zmienia UID usług,
otwiera urządzenia, ustawia adres i zegar. Może jednak oddać wszystko, czego do tego nie potrzebuje.

## Decyzja
1. **Klatka zamyka się na samym początku** (`src/nadzorca/klatka_nadzorcy.c`), zanim nadzorca otworzy pierwsze urządzenie i przeczyta
   pierwszy plik albo komunikat. Nieudany krok zatrzymuje start (niezmiennik 10). Otworzyć jej już nie można.
2. **Bez montowania.** Dwa miejsca, do których nadzorca pisze przez montowanie, powstają przed zamknięciem klatki i zostają jako
   deskryptory: zapisywalna kopia sysfs (dotąd robiona na chwilę przy każdym zapisie, ADR 0092) i efivarfs (dotąd montowany na
   chwilę w drzewie). Żadne nie jest przyczepione do katalogu, więc nikt inny nie ma do nich ścieżki. Potem w systemie nie ma już
   procesu, który umie montować.
3. **11 z 41 uprawnień roota** (capabilities), także jako zbiór graniczny:

   | Uprawnienie | Po co |
   |---|---|
   | `SETUID`, `SETGID`, `SETPCAP` | usługa dostaje swój UID i traci wszystkie uprawnienia |
   | `SYS_NICE` | pierwszeństwo procesora (ADR 0099) |
   | `KILL` | kończenie usług |
   | `SYS_PTRACE` | `/proc/<pid>/fdinfo` pośredników: ile pracuje karta (Zasoby) |
   | `NET_ADMIN`, `NET_RAW` | adresy, trasy, Wi-Fi, radio; gniazda pakietowe DHCP i EAPOL |
   | `SYS_TIME` | zegar |
   | `SYSLOG` | log jądra w raporcie |
   | `SYS_ADMIN` | device-mapper, loop, ponowne czytanie tablicy partycji |

   Nie ma wśród nich m.in. `DAC_OVERRIDE`, `SYS_MODULE`, `SYS_BOOT`, `SYS_RAWIO`, `MKNOD`, `CHOWN`. Program uruchomiony przez
   nadzorcę jako UID 0 nie dostaje żadnego (`SECBIT_NOROOT`, zablokowany).
4. **Landlock:** `/rdzen` do czytania, programy tylko z `system/` i `aplikacje/`, zapis w plikach urządzeń, `/proc`, sysfs (przez kopię
   z pkt 2), cgroup i zmiennych UEFI. Reszta drzewa, montowanie, otwarcie portu TCP i abstrakcyjne gniazda cudzych procesów są
   zamknięte. Landlock odcina też pamięć procesów spoza klatki, w tym PID 1.
5. **Lista wywołań jądra** (`src/nadzorca/wywolania.h`). Inne wywołanie kończy nadzorcę kodem 159, a init wyłącza komputer. Nie ma na
   niej montowania, `ptrace`, ładowania modułów, `kexec`, `bpf`, `reboot`, nowych przestrzeni nazw, tworzenia węzłów, nasłuchiwania ani
   pamięci wykonywalnej. Gniazda są tylko trzech rodzin (netlink, IPv4, pakietowe), `ioctl` tylko o wymienionych numerach.
6. **Lista nadzorcy jest sumą.** Filtr i Landlock dziedziczy każdy proces, który nadzorca uruchamia, więc filtr wpuszcza też to, co
   mają klatki z `profile.c` (`k1_filtr_suma` składa ją z tych samych tabel). Usługa zakłada potem swoją, dużo krótszą. Zyskuje
   drugą warstwę: nawet błąd w zakładaniu jej klatki nie da jej więcej niż to, co ma nadzorca.
7. **Lista jest zgodna z programem przy każdej budowie** (`scripts/sprawdz-wywolania.py`, jak `sprawdz-ioctle.py` w ADR 0097).
   Skrypt czyta z gotowego programu numer każdego wywołania i każdego `ioctl`. Brak na liście wyłączyłby komputer dopiero na laptopie
   z kartą, której nie ma QEMU, a nadmiar byłby niepotrzebnym prawem; jedno i drugie zatrzymuje budowę.
8. **PID 1 też oddaje resztę.** Gdy nadzorca już działa, init tylko czeka na sygnały, kończy procesy i wyłącza komputer: zostają mu
   `KILL` i `SYS_BOOT`, pięć wywołań poza bazą, bez plików i bez uruchamiania programów.
9. **Program testowy stoi poza klatką.** Gra atakującego i świat na zewnątrz (dyski, sieci), więc jego proces powstaje przed
   zamknięciem klatki i czeka. W obrazie wydania go nie ma.

## Czego to nie daje
Nadzorca zostaje rootem z urządzeniami w ręku. Kto przejmie jego proces, może czytać i pisać dyski (magazyn jest na nich
zaszyfrowany, a rdzeń chroni dm-verity i podpis), udawać usługi i ustawiać sieć. Nie może wejść do jądra modułem ani `kexec`,
zmienić montowań, dotknąć PID 1, uruchomić własnego programu ani zostawić sobie pamięci wykonywalnej. Następny krok to wyjęcie
z procesu roota czytania cudzych danych: wyników Wi-Fi i tablic partycji pendrive'a w usługach bez uprawnień (`docs/DO_ZROBIENIA.txt`).

## Konsekwencje
- Nowe wywołanie jądra albo `ioctl` w nadzorcy to wiersz w `wywolania.h`; budowa sama o tym powie.
- Wywołania karty graficznej i KVM przechodzą przez dwa filtry. Maszyna strefy wykonuje w filtrze nadzorcy najwyżej 16 kroków na
  wyjście z gościa (pilnuje `test_filtr`), czyli ułamek mikrosekundy.
- Pierwszeństwo zabijania przy braku pamięci (`oom_score_adj`) ustawia sobie na starcie proces strefy sam, zanim zmieni UID: plik
  świeżo uruchomionego programu w `/proc` należy do niego, a nadzorca bez `DAC_OVERRIDE` cudzego nie zapisze.
- Drzwi w jedną stronę: brak. Nic nie jest zapisywane w skarbcu ani w K1-EFI.
