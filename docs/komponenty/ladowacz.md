# Komponent: ładowacz (`/rdzen/system/ladowacz`)

| | |
|---|---|
| **Status** | PRZETESTOWANE (0.33) — testy na hoście (`test_moduly`, `fuzz_moduly`, `test_filtr`, `test_komunikat`), w systemie (`t_moduly`) i QEMU (`test-m1.sh`, `test-moduly.sh`, `test-wifi.sh`, `test-bluetooth.sh`, `test-zgodnosc.sh`, `test-ratunek.sh`). Pracownik i opiekun, kolejka (ADR 0138) — 0.33.6 |
| **Pliki** | `src/ladowacz/main.c` (proces), `src/ladowacz/wywolania.h` (wywołania jądra), `src/wspolne/k1_moduly.{c,h}` (indeks `K1M1`, wzorce, plan zależności), `src/wspolne/k1_kom_ladowacz.c` (komunikaty), `src/nadzorca/ladowacz.c` (uruchamianie, skanowanie, kolejka, gorące podłączanie), `src/nadzorca/sprzet_brak.c` (urządzenia bez sterownika), `narzedzia/klucz_modulow.py`, `narzedzia/indeks_modulow.py`, `scripts/zbuduj-sterowniki.sh` |
| **Decyzje** | ADR 0134 (modularność jądra), ADR 0138 (ładowanie, które nikogo nie zatrzymuje; więcej sprzętu), ADR 0112 (klatka nadzorcy) |

## Cel
Jedyny proces w systemie, który montuje obraz sterowników (`sterowniki.img`) i ładuje podpisane moduły jądra (`.ko`)
na podstawie `modalias` sprzętu. Dzięki wydzieleniu go poza nadzorcę sam nadzorca nadal nie ma `CAP_SYS_MODULE`,
`mount` ani `finit_module`.

## Granica zaufania
- Nadzorca otwiera `sterowniki.img` z miejsca A/B (preferując nośnik, z którego nastąpił start — `efi_dysk_startu` /
  `efi_start_usb`, żeby start z pendrive'a nie wiązał montowania z dyskiem komputera; przy starcie z ISO z partycji złożonej z płyty, `plyta.c`,
  ADR 0136 — albo z dysku testowego w QEMU),
  sprawdza go przez `dm-verity` ze skrótem w `/rdzen/jadro/sterowniki.skrot` i podaje ładowaczowi deskryptor urządzenia
  blokowego (`/rdzen/jadro/dev/dm-N`). Przed zapisem na dysk, z którego pochodzi `sterowniki.img` (instalacja od nowa,
  usuwanie K1), nadzorca zamyka kanał ładowacza (`ladowacz_zwolnij_dysk()`).
- Ładowacz uruchamia się przed zamknięciem klatki nadzorcy (`ladowacz_przygotuj()`), czeka na jeden komunikat
  `K1_KOM_LAD_ZAMONTUJ` od UID 0 (albo czyste zamknięcie kanału w trybie ratunkowym, bez obrazu lub przy odrzuconym
  obrazie — wtedy przed zakończeniem zapisuje `1` do `kernel.modules_disabled` przez prywatne montowanie `proc`
  (`fsopen`/`fsconfig`/`fsmount`, niedostępne po zamknięciu klatki) i wychodzi z kodem 0 bez montowania niczego).
- Po zamontowaniu SquashFS (`ro,nosuid,nodev,noexec`) w `/rdzen/jadro/sterowniki` nieodwracalnie zamyka swoją
  klatkę, wczytuje binarny indeks `indeks.bin` (`K1M1`, sprawdzany ściśle w `k1_moduly.c`) i przyjmuje wyłącznie
  prośby od nadzorcy (UID 0).
- Jądro wymusza podpis kryptograficzny każdego modułu (`CONFIG_MODULE_SIG_FORCE=y`, RSA-2048 + SHA-512 kluczem
  pochodzącym z `K1_KLUCZ_PODPISU`) i nie pozwala na wyładowywanie modułów (`CONFIG_MODULE_UNLOAD=n`).
- Podczas blokady ekranu (`blokada_trwa()`) oraz na ekranie hasła przy starcie i po wylogowaniu (`etap_startu() != E_PULPIT`)
  nadzorca wstrzymuje ładowanie modułów dla gorąco podłączanych urządzeń i wykonuje ponowne skanowanie dopiero po
  odblokowaniu albo wejściu na pulpit (`ladowacz_odblokowano()`). Tak samo urządzenie, o którym jądro powie po ostatnim przeglądzie
  przy starcie (USB szuka swoich jeszcze w trakcie). Gdy kolejka zdarzeń jądra się przepełni i po śnie — przegląd wszystkich urządzeń.

## Opiekun i pracownik
Nadzorca nie może uruchomić ładowacza drugi raz (po zamknięciu swojej klatki nie ma już `CAP_SYS_MODULE`), więc ładowacz pilnuje się sam.
Po zamknięciu klatki dzieli się na dwa procesy o tych samych uprawnieniach: **pracownik** odbiera prośby i ładuje moduły, **opiekun**
patrzy. Pracownik, który się skończył albo czeka w jądrze na jeden moduł dłużej niż 60 s, dostaje następcę, a ten moduł jest odtąd
pomijany („moduł …: zatrzymał ładowanie — pomijam go”); nadzorca dostaje odpowiedź −1 i szuka urządzeń jeszcze raz. Pracowników jest
najwyżej sześciu. Lista załadowanych modułów jest we wspólnej pamięci obu procesów.

## Uprawnienia (po zamontowaniu obrazu)

| Warstwa | Co zostaje |
|---|---|
| UID / GID | `116` (`K1_UID_LADOWACZ`), bez grup dodatkowych |
| Capabilities | wyłącznie `CAP_SYS_MODULE` (także w zbiorze granicznym `CapBnd`); `CapInh = CapAmb = 0`, `NO_NEW_PRIVS`, `SECBIT_NOROOT` zablokowane |
| Landlock | wyłącznie odczyt katalogu `/rdzen/jadro/sterowniki`; zakaz sieci TCP, sygnałów i abstrakcyjnych gniazd UNIX |
| seccomp | baza bez `execve`/`execveat` + warunkowo `openat` (tylko `O_RDONLY`, bez `O_CREAT`/`O_TRUNC`/`O_APPEND`) i `finit_module` (`flags == 0`). Zgodność z kodem pilnuje `scripts/sprawdz-wywolania.py` |
| cgroup i limity | `/ladowacz`: 128 MiB pamięci, `pids.max = 7` (opiekun i najwyżej sześciu pracowników: zabity znika dopiero, gdy jądro skończy z modułem), `RLIMIT_CORE = 0`, `RLIMIT_FSIZE = 0`, `RLIMIT_NOFILE = 16`, `PR_SET_DUMPABLE = 0` |

## Kanał (`K1_KIER_DO_LADOWACZA` / `K1_KIER_OD_LADOWACZA`, fd 3)

| Komunikat | Kierunek | Pola i deskryptor | Znaczenie |
|---|---|---|---|
| `K1_KOM_LAD_ZAMONTUJ` | nadzorca → ładowacz | `a` = numer `dm-N` (0…1023), deskryptor urządzenia blokowego | raz przy starcie: zamontuj obraz sterowników, zamknij klatkę, wczytaj `indeks.bin` |
| `K1_KOM_LAD_ALIAS` | nadzorca → ładowacz | `a` = długość paczki w bajtach (1…65536), zapieczętowany `memfd` z napisami `modalias` rozdzielonymi zerami | dopasuj moduły i załaduj w kolejności zależności (hard deps → pre-softdeps → moduł → post-softdeps) |
| `K1_KOM_LAD_MODUL` | nadzorca → ładowacz | `a` = rodzaj (`K1_LAD_TEST_HWSIM` albo `K1_LAD_TEST_VHCI`), `b` = liczba kart (1…16 dla `hwsim`, 0 dla `vhci`) | wyłącznie obraz testowy: załaduj wirtualny sterownik testowy (`mac80211_hwsim` albo `hci_vhci`) |
| `K1_KOM_LAD_WYNIK` | ładowacz → nadzorca | `a` = status (0 albo −1), `b` = nowe moduły, `c` = błędy, `d` = łącznie załadowanych | odpowiedź na każdą prośbę (wysyłana dopiero jako UID 116) |

## Kolejność przy starcie i diagnostyka
1. Nadzorca skanuje `/rdzen/jadro/sys/devices/**/modalias` w maksymalnie 6 przebiegach (aż przebieg nie załaduje
   nowych modułów). Nazwy idą do jednej kolejki bez powtórzeń (do 4 MiB), paczkami po 64 KiB; odpowiedzi odbiera pętla główna.
   Na sterowniki czeka tylko start K1, najwyżej 30 s — potem usługi ruszają, a reszta ładuje się obok. Kolejność: najpierw karty graficzne PCI (`bc03`), potem pozostałe szyny i urządzenia, a na końcu
   karty dźwiękowe PCI (`bc04`, żeby `i915`/`amdgpu` zdążyły zarejestrować składnik audio przed `snd_hda_intel`).
   **Druga karta graficzna** (bez `boot_vga`) idzie ze znakiem `-` przed nazwą (`K1_LAD_DRUGA`): ładowacz nie daje jej sterownika
   rodziny bez mostu (nouveau, radeon, xe — `k1_moduly_dopasuj`).
2. Dla `video.ko` ładowacz przekazuje parametr `brightness_switch_enabled=0` (sterowanie jasnością zostaje w K1).
3. Jeśli moduł zwróci `ENODEV` albo `EOPNOTSUPP` (brak pasującego sprzętu lub wyłączona funkcja w BIOS-ie, np.
   wirtualizacja dla `kvm_intel`/`kvm_amd`), nie jest już próbowany ponownie. Inne błędy (w tym `ENOENT` przy brakującym
   symbolu) są logowane, a moduł z niezaładowaną zależnością twardą jest pomijany i może zostać ponowiony, gdy pojawi
   się nowy moduł.
4. Jeśli `sterowniki.img` nie istnieje (np. nośnik wyjęto przy starcie), w trybie ratunkowym albo przy zmienionym bajcie (odrzuconym przez
   `dm-verity`), ładowacz blokuje ładowanie modułów (`modules_disabled=1`) i kończy pracę, a K1 uruchamia się dalej na
   sterownikach wbudowanych w `k1.efi`.
5. Po każdej turze ładowania nadzorca liczy **urządzenia, których nie wziął żaden sterownik** (`sprzet_brak.c`) i mówi o nich oknu
   Ustawień (`SPRZET_BRAK`; `ustawienia.md`, „Informacje”).
6. Raport diagnostyczny na pendrive (`raport_sprzet.c`) wypisuje sekcję „Moduły jądra” z listą i rozmiarem wszystkich
   dynamicznie załadowanych modułów (z `/rdzen/jadro/sys/module/*/initstate` i `coresize`).

## Testy
- Na hoście: `test_moduly` (parser `K1M1`, wzorce glob, kolejność zależności i softdepów, cykle, druga karta graficzna, wejścia złośliwe),
  `fuzz_moduly`, `test_komunikat` (`test_komunikat_ladowacz.c`), `test_uevent` (`MODALIAS=`), `test_filtr` (`wa_ladowacz`,
  w tym zakaz `fsopen`/`fsconfig`/`fsmount` po zamknięciu klatki).
- W systemie (`testy/system/t_moduly.c`): montowanie `ro,nosuid,nodev,noexec`, klatka `ladowacz` (UID 116, tylko
  `CAP_SYS_MODULE`, `Seccomp`, cgroup), NEGATYWNE: niepodpisany `.ko` i podpisany `.ko` ze zmienionym bajtem odrzucone
  przez jądro (`EKEYREJECTED`), brak ciężkich sterowników obcego sprzętu w `/proc/modules`.
- QEMU: `test-m1.sh` (w tym `neg-sterowniki-zmienione`: uszkodzony `sterowniki.img` odrzucony, `modules_disabled=1`,
  pulpit startuje na wbudowanych), `test-moduly.sh` (gorące podłączenie `usb-net` na odblokowanym pulpicie ładuje
  `usbnet` + `cdc_ether`, a na ekranie hasła i przy zablokowanej sesji jest wstrzymywane do odblokowania),
  `test-ratunek.sh` i `test-wydanie.sh` (tryb ratunkowy blokuje `modules_disabled=1`, w raporcie „Moduły jądra (0)”
  oraz lista modułów przy zwykłym starcie), `test-wifi.sh`, `test-bluetooth.sh`, `test-zgodnosc.sh`.
