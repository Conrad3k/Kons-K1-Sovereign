# Komponent: nadzorca (`/rdzen/system/nadzorca`)

| | |
|---|---|
| **Status** | PRZETESTOWANE — testy w systemie (`scripts/test-m1.sh`, scenariusz `testy-w-systemie`) i scenariusze QEMU każdej części (`docs/TESTY.md`) |
| **Kod** | `src/nadzorca/` — jeden moduł na sprawę (ADR 0019): tabela niżej, każdy plik w jednym wierszu — `docs/MAPA-KODU.md` |
| **Tabele** | usługi `K1_SYSTEM`, aplikacje `K1_APLIKACJE`, strefy `K1_STREFY` (`src/wspolne/k1_uslugi.h`); klatki `KLATKA_<NAZWA>` (`profile.c`); kanały `KANAL_*` (`kanaly.h`); wywołania karty (`ioctle_karty.h`) |
| **Decyzje** | ADR 0006, 0007 (klatki), 0112 (klatka nadzorcy), 0008 (pulpit i aplikacje), 0013 (dyski i USB), 0019 (moduły, zdarzenia jądra), 0022 (A/B, Secure Boot), 0030–0033 (pliki, pendrive, dekoder), 0039 (sieć), 0042 (strefy), 0044 (rozdzielacz), 0057–0060 (TPM, tryb ratunkowy, raport, zgoda na USB), 0072 (mapa dysku, wpis startowy), 0096 (energia), 0134 (modularność jądra, `ladowacz`) |

## Cel
Jedyny proces, który zna cały system. Uruchamia usługi, aplikacje i strefy — każdą w osobnej klatce — łączy je kanałami,
otwiera urządzenia i daje je właścicielom jako deskryptory, zbiera logi, uruchamia ponownie po awarii. Sam nie rysuje, nie
czyta treści użytkownika i nie parsuje niczego z sieci ani z cudzych dysków: robią to procesy w klatkach. W obrazie testowym
uruchamia program testowy i kończy się jego kodem wyjścia (init wyłącza wtedy maszynę).

## Która sprawa — który moduł

| Sprawa | Moduły | Więcej |
|---|---|---|
| pętla, usługi, klatki, logi, prośby pulpitu | `main.c`, `uslugi.c`, `profile.c`, `logi.c`, `prosby_pulpitu.c`, `dziecko.c` | niżej |
| uśpienie, przyciski, blokada sesji | `sen.c`, `sen_zasady.c`, `sen_zrodla.c`, `przyciski.c`, `haslo_ekran.c`, `klucz_sen.c` | niżej, `logowanie.md`, `ekran.md` |
| dane, których K1 nie wytworzył | `zwiad.c` (pyta zwiadowcę) | `zwiadowca.md` |
| urządzenia i zdarzenia jądra | `urzadzenia.c`, `wejscia.c`, `uevent.c`, `dyski.c` | niżej |
| ładowanie sterowników jądra | `ladowacz.c`, `obraz_strefy.c` | `ladowacz.md` |
| skarbiec i etapy startu | `skarb.c`, `powieksz.c`, `od_nowa.c` | niżej, `skarbiec.md` |
| rozruch A/B, Secure Boot, TPM | `rozruch.c`, `efi.c`, `efi_wpis.c`, `tpm.c` | niżej, `instalator.md` |
| instalacja i aktualizacje | `instalacja.c`, `inst_*.c`, `aktualizacja*.c` | niżej, `instalator.md`, `aktualizacja.md` |
| tryb ratunkowy i raport | `ratunek.c`, `raport*.c`, `linia_jadra.c` | niżej, `ratunek.md` |
| język i motyw przed skarbcem, ekran powitalny | `jezyk.c`, `powitanie.c`, `komputer.c` | niżej, `jezyki.md`, `gui.md` |
| pliki, pendrive, dekodery | `pendrive.c`, `dekoder.c`, `muzyka.c` | niżej, `czytnik.md`, `pisarz.md`, `dekoder.md`, `dekoder_muzyki.md` |
| sieć i Wi-Fi | `siec*.c`, `wifi*.c` | `siec.md` |
| Bluetooth | `bluetooth.c` | `bluetooth.md` |
| strefy | `strefy*.c`, `obraz_strefy.c`, `pamiec_stref.c`, `sesje.c` | niżej, `strefa.md`, `raptor-bridge.md` |
| Sklep | `sklep*.c` | `sklep.md` |
| karta graficzna stref, filmy | `karta.c`, `posrednik.c`, `filmy.c` | `posrednik.md`, `filmy.md` |
| łączniki sieci stref | `laczniki.c` | `lacznik.md` |
| dźwięk, jasność | `dzwiek.c`, `dzwiek_karta.c`, `jasnosc.c` | `dzwiek.md`, `ekran.md` |
| bateria, energia, Zasoby | `bateria.c`, `energia*.c`, `karta_stan.c`, `karta_pomiar.c`, `zasoby*.c` | niżej |
| kanał testowy | `test.c` | niżej |

## Granica zaufania
Uruchamia go init jako root. Rootem zostaje, bo zmienia UID usług, tworzy cgroups i otwiera urządzenia, ale we **własnej klatce**
(niżej, „Klatka nadzorcy”). Nadal należy do bazy zaufania. Od innych procesów przyjmuje tylko:
- **wiersze logu** usług — oczyszczane, z limitem;
- **statusy zakończenia** procesów;
- **komunikaty 32 B** na kanałach z tabeli niżej. Każdy sprawdza `k1_komunikat_sprawdz` pole po polu, a nadawcę — `SO_PASSCRED`.
  Kto o co może prosić, wynika z kanału: na przykład `INST_START` z instalacją przyjdzie tylko od okna Instalatora.

Nadzorca jako jedyny dotyka sieci od strony jądra: włącza karty, otwiera gniazda dla usługi siec i stref, ustawia adres
i zegar (`siec.md`). Hasło Wi-Fi idzie z Ustawień prosto do usługi siec, nie przez niego.

Lista usług i klatek jest stała, w kodzie. Jeden wiersz tabeli opisuje usługę całą: kiedy startuje (`PRZY_STARCIE` albo
`NA_PROSBE`), jaką ma rolę przy ekranie i jakie kanały dostaje. Z niego wynikają `uslugi[]`, nazwa i UID klatki, Zasoby i spis
obrazu. Usługi bez `KLATKA_<NAZWA>` nadzorca nie zbuduje. Tablica końców kanałów ma miejsce na każdy kanał każdego wiersza.

## Uprawnienia
Nadzorca: root z 11 z 41 capabilities, w klatce opisanej niżej (RYZYKA R23). Pozostali — według tabeli; źródłem prawdy jest kod: klatki w
`src/nadzorca/profile.c`, deskryptory w kolumnie kanałów `src/wspolne/k1_uslugi.h`. Każda usługa ma jeden proces w swojej cgroup
(`pids.max` = 1; tylko VMM strefy ma wątki). fd 3 to zawsze kanał od nadzorcy albo — u klienta ekranu — do ekranu.

**Pierwszeństwo procesora** (ADR 0099; `PIERWSI` w `profile.c`): `wejscie`, `ekran`, `gui`, `dzwiek`, `filmy` i `posrednik`
mają nice −10 i odcinek 1 ms — obudzone, wchodzą na procesor od razu, nawet gdy liczy coś innego. Wątki urządzeń VMM-a mają
nice −4, procesory strefy i wszystko inne — 0. To zwykła klasa planisty, nie czas rzeczywisty: usługa w pętli nie zabierze
procesora na stałe. Ustawia je `k1_klatka_uruchom` przed zrzuceniem uprawnień; nieudane — usługa nie startuje.

### Klatka nadzorcy
ADR 0112; `klatka_nadzorcy.c`, wspólne kroki w `src/wspolne/k1_uprawnienia.c`. Zamyka się w `przygotuj()`, przed pierwszym
urządzeniem, plikiem i komunikatem; nieudany krok zatrzymuje start.

| Warstwa | Co zostaje |
|---|---|
| Montowania | żadne. Wcześniej powstają dwa deskryptory: `sysfs_zapis` (zapisywalna kopia sysfs — jasność, energia, uśpienie, ratunek karty) i `efi_katalog` (zmienne UEFI); oba bez miejsca w drzewie |
| Capabilities | `SETUID`, `SETGID`, `SETPCAP`, `SYS_NICE`, `KILL`, `SYS_PTRACE`, `NET_ADMIN`, `NET_RAW`, `SYS_TIME`, `SYSLOG`, `SYS_ADMIN` — powody w ADR 0112; `SECBIT_NOROOT` |
| Landlock | czytanie `/rdzen`; programy z `system/` i `aplikacje/`; zapis: urządzenia, `/proc`, sysfs (przez kopię), cgroup, zmienne UEFI; bez portów TCP dla innych |
| seccomp | `wywolania.h` i to, co mają klatki z `profile.c` (`k1_filtr_suma`): każdy proces nadzorcy dziedziczy ten filtr. Inne wywołanie — kod 159 i wyłączenie komputera |

Nowe wywołanie jądra albo `ioctl` w nadzorcy to wiersz w `wywolania.h`: `scripts/sprawdz-wywolania.py` porównuje listę z gotowym
programem przy każdej budowie. Proces `ladowacz` (`ladowacz.md`, ADR 0134) i program testowy (tylko obraz testowy) powstają przed jej zamknięciem, dzięki czemu nadzorca pozostaje bez `CAP_SYS_MODULE`, `mount` i `finit_module`.

### Usługi

| Usługa | UID | Deskryptory od fd 3 | seccomp poza bazą | Pamięć | Pliki | `RLIMIT_FSIZE` |
|---|---|---|---|---|---|---|
| `ladowacz` (poza `K1_SYSTEM`, startowany przed klatką nadzorcy; `ladowacz.md`) | 116 | kanał `K1_KIER_*_LADOWACZA`; przy starcie deskryptor `dm-N` obrazu `sterowniki.img`, potem `memfd` z `modalias` | `openat` (tylko `O_RDONLY`), `finit_module` (`flags == 0`) | 128 MiB | 16 | 0 |
| `skarbiec` | 103 | sterowanie, partycja K1-DANE; kanały klientów w komunikatach | `pread64`, `pwrite64`, `fdatasync`, `getrandom`, `memfd_create`, `sysinfo` | 320 MiB | 8 + 2 × klienci | 24 MiB |
| `ekran` | 101 | sterowanie, karta (DRM master), skarbiec | `memfd_create`, 23 numery `ioctl` karty | 176 MiB | 80 + bufory okien stref | 2 MiB |
| `wejscie` | 100 | ekran, urządzenia `event*` | `ioctl` typu `'E'` | 8 MiB | 48 | 0 |
| `gui` | 102 | ekran, prośby do nadzorcy, bateria, skarbiec | `memfd_create`, `ftruncate` | 128 MiB | 32 | 72 MiB |
| `logowanie` (zamiast gui, gdy jest hasło) | 104 | jak gui, ale prośby tylko `WYLACZ` | jw. | 96 MiB | 32 | 72 MiB |
| `siec` | 108 | nadzorca, skarbiec; gniazda, karta i wyniki szukania sieci w komunikatach | `getrandom`, `memfd_create` | 8 MiB | 24 | 64 KiB |
| `dzwiek` | 111 | nadzorca; węzły karty (`DZWIEK_KARTA`) i kanały klientów (`DZWIEK_KLIENT`) w komunikatach | 15 numerów `ioctl` ALSA (`dzwiek.md`) | 16 MiB | 12 + klienci | 0 |
| `bluetooth` (ADR 0127) | 115 | nadzorca, skarbiec; gniazda, węzły klawiatur (`BT_GNIAZDO`) i kanały klientów (`BT_KLIENT`) w komunikatach | `accept4`, `getrandom`, `memfd_create`, `ftruncate`, `getsockopt` (dwa pytania) | 16 MiB | 48 | 128 KiB |
| `instalator` (na prośbę) | 105 | sterowanie, źródło, cel (dysk, jego K1-EFI albo okno zapisu) | `pread64`, `pwrite64`, `fdatasync`, `getrandom` | 128 MiB | 16 | 16 KiB |
| `czytnik` (na prośbę Plików, jeden na pendrive, do czterech) | 106 | nadzorca, pendrive tylko do odczytu, klienci od nadzorcy | `pread64`, `memfd_create` | 96 MiB | 24 | 17 MiB |
| `pisarz` (po geście w Plikach, na jedno zadanie) | 113 | Pliki, pendrive do zapisu (`O_EXCL`) | `pread64`, `pwrite64`, `fdatasync` | 96 MiB | 16 | 0 |
| `zwiadowca` (jedno pytanie nadzorcy, jeden proces) | 114 | pytanie i odpowiedź (memfd), nośnik tylko do odczytu | `pread64` | 4 MiB | 8 | 64 KiB; 5 s procesora |
| `dekoder` (na prośbę Plików, Podglądu) | 107 | klient | `memfd_create` | 1216 MiB, najwyżej 1/6 pamięci komputera | 8 | 17 MiB; `RLIMIT_AS` 1152 MiB, 20 s procesora |
| `dekoder_muzyki` (na prośbę Muzyki) | 112 | Muzyka | `memfd_create` | 896 MiB | 16 | 16 MiB; `RLIMIT_AS` 832 MiB, 300 s procesora |

### Aplikacje
Wszystkie mają jedną klatkę: `memfd_create` i `ftruncate` poza bazą, 32 pliki, `RLIMIT_FSIZE` 16 MiB. Limit pamięci (32 MiB, gdy
nie podano) jest ostatnią kolumną wiersza `K1_APLIKACJE`. fd 3 to ekran, dalsze:

| Aplikacja | UID | Od fd 4 |
|---|---|---|
| `kalkulator` | 205 | nic |
| `zegar` | 200 | skarbiec (miasto drugiego zegara) |
| `notatki` (64 MiB) | 201 | skarbiec, plik do otwarcia |
| `ustawienia` | 202 | stan od nadzorcy (bateria, energia, aplikacje, głośność), skarbiec, siec (hasło Wi-Fi), aktualizacje |
| `zasoby` | 203 | liczby od nadzorcy (tylko do odczytu) |
| `instalacja` (Instalator) | 204 | dyski i postęp |
| `pliki` | 206 | skarbiec, miejsce do pokazania, pendrive i dekoder |
| `wybor` (Wybór pliku) | 207 | skarbiec |
| `podglad` (128 MiB) | 208 | skarbiec, plik do otwarcia, dekoder |
| `sklep` | 209 | stan aplikacji i prośby (`KANAL_SKLEPU`) |
| `muzyka` (64 MiB) | 210 | skarbiec, plik do otwarcia, dekoder muzyki i usługa dźwięku |

### Strefy i ich usługi

| Proces | UID | Deskryptory | seccomp poza bazą | Pamięć |
|---|---|---|---|---|
| `strefa` — VMM (ADR 0042) | 3xx, z wiersza `K1_STREFY` | ekran, `/dev/kvm`, jądro, obraz; dalsze — `strefa.md`, „Uprawnienia” | `ioctl` typu KVM (0xAE), `memfd_create`, `ftruncate`, `eventfd2`, `futex`, `getrandom`, `pread64`, `shutdown`, `clone` tylko `CLONE_THREAD`, `getsockopt` tylko `SO_ERROR`, `fallocate` tylko dziura; `pids.max` 1 + procesory + 6 + 4 | gościa + 184 MiB, z szybką grafiką też pamięć karty |
| `filmy` (ADR 0049) | 109; 400 + nr strefy | klient, węzeł render i915; dma-buf przy klatce | `getuid`, `geteuid`, 21 numerów `ioctl` karty | 608 MiB |
| `posrednik` (ADR 0049 pkt 7) | 110; 500 + nr strefy | klient, węzeł render (amdgpu: jeszcze raz dla każdego kontekstu gościa) | `ioctl` rodziny swojej karty (i915 21, amdgpu 15, silnik testowy 3) | 896 MiB; u strefy ćwierć pamięci komputera (768 MiB–4 GiB) + 128 MiB |
| `lacznik` (ADR 0124) | 600 + nr strefy | VMM strefy, gniazdo do serwera DNS | `getrandom` | 8 MiB |

`filmy` i `posrednik` z UID 109 i 110 to pytania przy starcie: co karta umie. Numery `ioctl` karty: `src/nadzorca/ioctle_karty.h`.

### Wspólne dla wszystkich klatek

Landlock (ABI ≥ 6, inaczej usługa nie startuje): jedyna reguła to własny program (uruchomienie i odczyt — tylko
do `execve` przy starcie), poza tym żadnej ścieżki; zablokowane też TCP oraz sygnały i abstrakcyjne gniazda UNIX
poza własną klatką. Aplikacje dostają kanał do skarbca (`KN_SKARB`) tylko,
gdy skarbiec działa. `RLIMIT_FSIZE` ogranicza też memfd (powierzchnie okien, dane dla skarbca); na urządzenie
blokowe (skarbiec, instalator) nie działa.

Wspólne dla usług: fd 0 i 1 = `/dev/null`, fd 2 = pipe logu do nadzorcy; brak capabilities (także
zbiór graniczny), `NO_NEW_PRIVS`, securebits zablokowane, `RLIMIT_CORE=0`, niezrzucalne
(`PR_SET_DUMPABLE=0`), `PR_SET_PDEATHSIG=SIGKILL`, drugi filtr seccomp bez `execve`.
Baza seccomp: `read write close exit exit_group rt_sig* brk munmap mremap madvise clock_gettime
clock_nanosleep nanosleep poll ppoll fcntl fstat newfstatat lseek getpid gettid sendmsg recvmsg sendto
recvfrom seccomp set_tid_address restart_syscall execve` + `mmap`/`mprotect` bez `PROT_EXEC`,
`arch_prctl(ARCH_SET_FS)`, `prctl(PR_SET_DUMPABLE)`.

## Wejścia i wyjścia
Wejście: statusy procesów (`signalfd`), logi usług, prośby usług, zdarzenia jądra (uevent, rtnetlink, nl80211), sysfs, kanał
testowy (obraz testowy). Wyjście: procesy usług, kanały (`socketpair`, strona odbiorcy z `SO_PASSCRED`), komunikaty `KLIENT` do
ekranu, log.

## Etapy startu (`skarb.c`)
`dane` (czeka na partycję K1-DANE: do 3 s, a gdy jest pendrive bez dysku — do 15 s) → `stan magazynu` (skarbiec działa, do 20 s
na jego stan) → `hasło` (magazyn zablokowany: ekran hasła zamiast pulpitu) → `pulpit`. Po haśle ekran zostaje i dostaje
`SKARB_STAN`: wczytuje ustawienia bez gaśnięcia obrazu. Etap `przełączanie` (nowy ekran) jest tylko wtedy, gdy tego komunikatu
nie dało się wysłać. Ponowny start skarbca wraca do `stan magazynu`. Każde przejście to wiersz `start: A → B (powód)`.

Usługa, która czeka na część startu (`poczekaj`), rusza od razu, gdy zmieni się etap, ruszy ekran albo przyjdzie zdarzenie
karty graficznej lub wejścia (`uslugi_obudz`); jej zegar to tylko górna granica. Wszystkie czekania i ich granice: tabela „Kto
na co czeka przy starcie” w `docs/ARCHITEKTURA.md`.

- **Skarbiec rusza przed ekranem.** Partycja danych to dokładnie jedna partycja GPT o nazwie „K1-DANE” (sysfs `PARTNAME`),
  otwarta `O_RDWR|O_EXCL`. Znaleziona dopiero po starcie (wolny pendrive; szukanie co 2 s przez 2 min) → restart skarbca, a z nim
  ekranu i pulpitu.
- **Dwie partycje K1-DANE:** wygrywa dysk wewnętrzny przed pendrive'em; z dwóch wewnętrznych — ten, z którego K1 wystartował
  (`efi_dysk_startu`: `BootCurrent` → `Boot####` → `PARTUUID` w sysfs). Gdy tego nie da się ustalić — żadna.
- **K1-DANE do końca pendrive'a** (`powieksz.c`, ADR 0033): pusta partycja na pendrivie rośnie sama, zanim dostanie ją skarbiec.
  Z danymi — tylko na `POWIEKSZ_DANE` od skarbca, po kliknięciu „Użyj całego pendrive'a na dane”; odpowiedź `POWIEKSZONO`.
- **Kanał klienta** (`SKARB_KLIENT`): właściciel, czy K1-DANE jest na USB (klienci piszą wtedy „pendrive K1”), ile pendrive ma
  jeszcze miejsca i czy to kanał obrazu aplikacji. Koniec skarbca → restart ekranu, a klienci dostają nowe kanały.

## Usługi i aplikacje (`uslugi.c`)
- **Kolejność:** skarbiec, ekran, potem klienci ekranu. Kartę ekranu wybiera czysta reguła `k1_karta_ekranu` (ADR 0077): ta
  z podłączonym ekranem laptopa, potem z jakimkolwiek ekranem, potem ze złączem. Karta bez ekranu wchodzi w grę dopiero po
  1,5 s szukania: ta z ekranem może jeszcze startować.
- **Praca, która może stać w jądrze** (otwarcie karty dźwiękowej, odłączenie sterownika), idzie w procesie potomnym
  (`dziecko.c`): bez kanałów nadzorcy i bez wpisów w logu, wynik oddaje kodem zakończenia. Nadzorca nie czeka na sprzęt.
- **Awaria:** wpis w logu (kod 159 = zabronione wywołanie) → restart po 0,2 / 1 / 2 / 4 / 4 s; szóste zakończenie w ciągu 60 s
  → usługa wyłączona. Aplikacji się nie restartuje. Koniec ekranu zatrzymuje i uruchamia jego klientów, bez liczenia im awarii.
  Nieudane uruchomienie skarbca albo ekranu — ponowna próba po 1 s.
- **Logi:** wiersz oczyszczony (`k1_log_oczysc`: znaki sterujące i błędne UTF-8 → `?`), sprawdzony prefiks, najwyżej 20 wierszy/s
  i 100 naraz (start strefy próbnej to ok. 50 wierszy w pół sekundy). Ostatnie 40 KiB zostaje w pamięci (`logi.c`) — w wydaniu to jedyny log (ADR 0059).
- **`URUCHOM`** (od gui): aplikacja, jeśli jeszcze nie działa. **`SKARB_URUCHOM`** (od skarbca): aplikacja z plikiem — plik idzie na
  jej fd 5 (`PLIK_OTWORZ`; w Plikach `PLIKI_POKAZ`), a gui dostaje `POKAZ_APL`, żeby jej okno wyszło na wierzch; obiekt = 0 to okno
  „Wybór pliku”.
- **`WYLACZ`** (od gui): najpierw `WYLACZANIE` do ekranu, potem strefy (najwyżej 30 s), co najmniej jeden obieg kropek ekranu
  „Wyłączanie” (1,5 s), na końcu `SIGTERM` (wyłączenie) albo `SIGINT` (restart) do init. a = 2 — **„Zablokuj”**: blokada nad
  działającą sesją, ta sama co po śnie (`blokada_zaloz()`). a = 4 — **„Wyloguj”**: aplikacje i pulpit kończą się po cichu, potem
  skarbiec zapomina klucz i startuje ekran hasła (`zamknij_sesje()`). Oba tylko, gdy magazyn ma hasło (`blokada_mozliwa()`; ADR 0114).
- **Koniec pracy:** init daje `SIGTERM` najpierw nadzorcy (`init.md`, „Wyłączanie”), więc zdąży on zapisać historię baterii
  w działającym jeszcze skarbcu (najwyżej 1,5 s), zanim zatrzyma usługi.

## Zdarzenia jądra i urządzenia
- **uevent** (`NETLINK_KOBJECT_UEVENT`, tylko od portu 0; parser `uevent.c`): nowe i usunięte `input/eventN` → `wejscie` z nowym
  zestawem; dysk albo partycja → K1-DANE i pendrive dla Plików; `power_supply` → odczyt baterii; „sound” → karta dźwiękowa.
  Nasłuch zaczyna się przed pierwszym spojrzeniem na urządzenia i przed startem usług, więc nic nie ginie po drodze. Bez
  gniazda albo po przepełnieniu kolejki — pełne sprawdzenie; co 10 s robi się i tak, jako zapas.
- **rtnetlink** (`RTMGRP_LINK`): karta sieciowa dodana albo usunięta, kabel włożony albo wyjęty. Wiadomość tylko budzi nadzorcę,
  a co się zmieniło, czyta z sysfs (`siec.c`).

### Zgoda na urządzenie USB (`wejscia.c`, ADR 0060)
- Każdy nowy węzeł `eventN` dostaje z sysfs rodzaj (`k1_urz_rodzaj`), miejsce (`k1_urz_na_usb`) i znak (`k1_urz_znak`). Od
  pierwszego pulpitu urządzenie z USB **czeka na zgodę**: `wejscie` go nie dostaje.
- Bez pytania wchodzi urządzenie nie z USB, sprzed pierwszego pulpitu, ze znakiem z „Pozwól” w tym starcie albo jedyne w komputerze
  („nie ma innej klawiatury ani myszy”).
- Decyzja należy do urządzenia, nie do numeru `eventN`: jądro daje zwolniony numer następnemu. Nadzorca pamięta numer `inputN`
  (rośnie, nie wraca) i sprawdza go jeszcze raz tuż przed oddaniem węzła. Urządzenie, którego miejsca nie da się odczytać, nie
  wchodzi wcale.
- `OCHRONA` a = `K1_OCHR_USB` do gui: b — rodzaje czekających, c — ile (0: okienko znika), d — numer pytania. Odpowiedź
  `K1_OCHR_USB_ZGODA` ze starszym numerem jest pomijana. „Nie pozwalaj” działa do wyłączenia, także po ponownym podłączeniu.
- **Karta sieciowa i dźwiękowa z USB** (`zgoda_usb.c`, ADR 0120, 0138) czekają tak samo, każda w swoim okienku (`K1_URZ_KARTA_SIECI`,
  `K1_URZ_DZWIEK`): karta sieciowa nie dostaje adresu, dźwiękowa — nie trafia do usługi dźwięku. Przyciski słuchawek (głośność,
  odtwarzanie) należą do pytania o dźwięk — drugiego okienka nie ma.
- `SESJA` b = `zacheta_hasla()`: magazyn trwały bez hasła — gui pokazuje „Ustaw hasło” przy pierwszym starcie.

## Pliki, pendrive, dekodery
- **Pendrive'y** (`pendrive.c`, ADR 0116): do czterech całych dysków USB z nośnikiem bez partycji K1, każdy ze swoim numerem, póki jest
  włożony; nadzorca ich nie czyta. Na `PENDRIVE_OTWORZ` od Plików: pendrive `O_RDONLY` dla czytnika tego numeru i kanał czytnik ↔ Pliki
  (`PENDRIVE_KANAL`). Na `PENDRIVE_PLIK`: aplikacja dostaje kanał do czytnika (`PEN_KLIENT`, `PLIK_PENDRIVE`), a strefa — kopię, której
  bajty nadzorca bierze od czytnika kanałem bez aplikacji (`strefy_do.c`). Ostatni klient odszedł → czytnik się kończy. Wyjęty →
  `SIGKILL` czytnika i pisarza, `PENDRIVE` a = 0. Na `PENDRIVE_PISZ`: pendrive `O_RDWR | O_EXCL` dla pisarza (`pisarz.md`), jednego naraz;
  na `PENDRIVE_WYSUN` („Wysuń”): koniec czytnika, a pendrive ukryty do wyjęcia. Prośba w chwili, gdy pisarz się kończy, czeka na jego koniec. Inny pendrive w tym samym gnieździe poznaje po numerze nośnika z jądra (`diskseq`).
- **Dekoder obrazów** (`dekoder.c`, ADR 0032): na `DEKODER` od Plików albo Podglądu nowy proces w klatce; drugi koniec kanału dostaje
  klient w `DEKODER_KANAL`. Jeden obraz na proces, jeden proces naraz, najwyżej jedna prośba w kolejce na klienta. Pamięć klatki —
  najwyżej 1/6 pamięci komputera, nie mniej niż 384 MiB.
- **Dekoder muzyki** (`muzyka.c`, ADR 0084): jeden naraz, nowa prośba Muzyki kończy działający; tą samą drogą Muzyka dostaje kanał
  do usługi dźwięku. Plików, opisów ani próbek nadzorca nie dotyka.

## Strefy
- **Start** (`strefy.c`, ADR 0042) na prośbę gui: `/dev/kvm`, jądro strefy, obraz bazowy i warstwa, kanały według zgód wiersza. Czego
  brakuje (wirtualizacja, pamięć, obraz) — `STREFA_STAN` do gui. Powód końca strefy ustala czysta `strefy_powod.c` z kodu VMM
  i zdarzeń pamięci klatki. Pełna lista deskryptorów: `strefa.md`, „Uprawnienia”.
- **Obrazy** (`obraz_strefy.c`, ADR 0050): z miejsca A/B tego wydania (dysk wewnętrzny, potem pendrive), pod dm-verity ze skrótem
  z rdzenia. Przed każdym startem strefy nadzorca czyta pierwszy blok — wyjęty nośnik → szuka od nowa. Warstwa aplikacji ze Sklepu
  idzie ze skarbca: VMM dostaje kanał do niego i linię obrazu, za którą ręczy K1 (`sklep_linia`; `sklep.md`).
- **Zgody** (`K1_ZGODY`): gniazda tylko z `INTERNET` albo `HOSTY`, UDP tylko z `ROZMOWY`, dźwięk z `GLOSNIKI`, mikrofon z `MIKROFON`;
  bez zgody — odmowa `K1_STREFA_ODM_ZGODA`.
- **Sesje przeglądarki** (`strefy_ust.c`, `sesje.c`): która pamięta, jak się nazywa, czy ma szybką grafikę i mikrofon, czy jej pobrane
  idą od razu do Plików — obiekt 4
  właściciela `K1_WL_SYSTEM`. Od Ustawień `STREFA_TRWALOSC`, `STREFA_NAZWA`, `STREFA_WYCZYSC`, `STREFA_GRAFIKA`; do gui, ekranu
  i Ustawień `STREFY_STAN`, `STREFA_NAZWA`, `STREFY_GRAFIKA`. Strefa, która pamięta, dostaje kanał do skarbca i pusty dysk-wzór.
- **Szybka grafika:** gdy przełącznik jest włączony, a karta się nadaje, z VMM-em startuje pośrednik tej strefy, a klatka VMM dostaje
  tyle więcej pamięci, ile wynosi limit pamięci karty (`posrednik_limit_mib`).
- **Sieć strefy** (`strefy_siec.c`, ADR 0043, 0071): `STREFA_POLACZ` → reguła `k1_siec_dla_strefy`, limit, gniazdo → `STREFA_GNIAZDO`
  albo `STREFA_ODMOWA`. W logu tylko liczniki.
- **Pliki do strefy** (`strefy_do.c`, ADR 0052) — `SKARB_DO_STREFY`, zamknięta sesja się otwiera, plik idzie do VMM kawałkami. W każdej
  strefie jeden plik naraz, a strefy nie czekają na siebie. Sesja w trakcie zamykania otwiera się dla pliku od nowa, a taka, która
  skończyła się sama z plikiem w drodze — jeszcze raz. Plik, którego strefa nie działa od 60 s, odpada. Przy „Otwórz” pulpit wyciąga
  okno programu na wierzch (`STREFA_POKAZ`). Nadzorca pamięta, który numer strefy to który plik i jaką miał treść
  (`struct powiazanie`), póki sesja działa.
- **Pliki ze strefy** (`strefy_pliki.c`, ADR 0104) — `STREFA_PLIK`. Zmieniona wersja pliku, który K1 dał tej strefie, idzie od razu do
  oryginału; gdy oryginał ma już inną treść albo go nie ma — obok, a gdy nie ma i folderu — do Pobranych. O innym pliku decyduje
  pulpit (`POBRANIE` → `POBRANIE_DECYZJA`). Zapis kawałkami, jeden plik naraz w całym K1; plik zostawiony w strefie czeka do jej
  końca i panel „Pliki w tym oknie” może go jeszcze zapisać. Przy zamykaniu sesji najpierw kończą się zapisy.
- **Okno plików dla programu strefy** (`strefy_okno.c`, ADR 0105) — `STREFA_OKNO` do pulpitu (`OKNO_PLIKOW`), z powrotem odmowa albo
  wybór użytkownika od skarbca: plik (`SKARB_DO_STREFY`) albo miejsce (`SKARB_ZAPIS_STREFY`, `STREFA_OKNO_ODP`). Miejsce to
  powiązanie jak przy pliku danym strefie, tylko jeszcze bez pliku: zakłada go pierwszy zapis.
- **Powiadomienia programów stref** (`strefy_powiad.c`, ADR 0128) — `STREFA_POWIAD` do pulpitu (`POWIADOMIENIE`), gdy wiersz strefy ma zgodę
  (`K1_ZGODA_POWIADOMIENIA`), tekst przechodzi `k1_powiad_czytaj` i mieści się w limicie: 8 naraz, potem jedno na 2 s. Tekst nadzorca
  przepisuje do własnego memfd. Kliknięcie albo zamknięcie wraca (`POWIADOMIENIE_ODP` → `STREFA_POWIAD_ODP`); czego nie weźmie, od razu ma
  odpowiedź „zamknięte”. W logu tylko liczby.
- **Zamykanie w tle** (`strefy_zamyk.c`): `STREFA_ZAMYKA` od VMM; prośba o taką strefę otwiera ją, gdy stara maszyna skończy.

## Instalator i aktualizacje
- **Dwa okna, jeden program zapisujący.** Co wolno któremu oknu, rozstrzyga czysta `inst_dozwolone` (`inst_prawa.c`): Instalator —
  instalacja, usunięcie K1, klucz Secure Boot; Ustawienia — aktualizacja i raport na pendrive. Prośba w trakcie zapisu →
  `INST_WYNIK` z `K1_INST_BLAD_TRWA`. `OTWORZ_AKTUALIZACJE` otwiera Ustawienia we właściwym miejscu (`USTAWIENIA_MIEJSCE`).
- Lista dysków z sysfs (`dyski.c`): SATA, NVMe, wirtualne i eMMC. Dyski na USB i karty SD to nośniki, które się wyjmuje (`k1_dysk_wymienny`,
  ADR 0129): nie da się na nich instalować, za to mogą być źródłem, miejscem K1-DANE i pendrive'em w Plikach. Z którego pendrive'a kopiować, kontroler RAID bez dysków i `INST_ZMIANA` do okna, gdy dysk albo
  pendrive przyszedł albo zniknął — `inst_dyski.c` (ADR 0102). Nadzorca otwiera źródło (K1-EFI pendrive'a, odczyt) i cel (`O_EXCL`) i daje je programowi
  `instalator` na fd 4 i 5; postęp i wynik przekazuje oknu.
- **Mapa dysków** (`inst_mapa.c`, ADR 0072): cudzych tablic partycji nadzorca nie czyta — robi to program zapisujący w trybie
  `K1_INST_MAPA`. Do okna idą `INST_MAPA` i `INST_CZESC`: rodzaje, rozmiary, flagi, nigdy nazwy z dysku.
- **Obok innego systemu i „Usuń K1 z tego dysku”** (`inst_okno.c`, ADR 0076): program zapisujący dostaje urządzenie device-mapper
  `k1-okno` — `linear` nad częściami okna, `error` poza nimi. Zapis poza oknem odrzuca jądro. Okno jest najpierw sprawdzane
  z partycjami, które widzi jądro. K1-DANE tego dysku u skarbca → najpierw `od_nowa.c`: strefy kończone, obrazy puszczone, skarbiec
  oddaje partycję (`SKARB_ZWOLNIJ`), a gdy `sterowniki.img` pochodził z zapisywanego dysku — kanał `ladowacz` zostaje zamknięty
  (`ladowacz_zwolnij_dysk()`, tak samo przed zapisem w `instalacja.c` i `inst_okno.c`).
- **Wpis startowy UEFI** (`efi_wpis.c`): po instalacji `Boot####` „Kons K1” i miejsce w `BootOrder`, wynik w `INST_WYNIK` d. Przy
  starcie z dysku zgubiony wpis wraca na koniec `BootOrder`, ale nie na dysku, z którego K1 usunięto w tym starcie. Szczegóły:
  `instalator.md`.
- **Aktualizacja przez sieć** (`aktualizacja.c`): kiedy sprawdzać, strefa pobierania, program zapisujący, stan dla Ustawień i gui —
  `aktualizacja.md`.

## A/B i Secure Boot (ADR 0022)
- `rozruch.c`: 15 s po pierwszym obrazie pulpitu albo ekranu hasła (liczone od `EKRAN_OBRAZ`, żeby czarny ekran nie zatwierdził
  wersji) sprawdza K1-EFI każdego dysku wewnętrznego. Próba tego wydania → `k1_slot`; próba, z której GRUB wrócił → wyczyszczona
  i zgłoszona w Ustawieniach (`INST_AB` d) i raz pulpitowi (`AB_NIEUDANA`). Pisze tylko 1024 B grubenv, pendrive'ów nie rusza.
- `efi.c`: efivarfs jest tylko deskryptorem nadzorcy (`efi_katalog`), bez miejsca w drzewie. Stan Secure Boot, klucz K1 w `MokListRT*`, prośba
  czekająca. Na `SB_KLUCZ` (tylko klucz wydania, `K1_SB_PRAWDZIWY`) zapisuje `MokNew` i `MokAuth`; potem okno Instalatora może
  poprosić o restart.

## TPM — generacja K1 i stan danych (ADR 0057)
- `tpm.c` jako jedyny rozmawia z TPM (tylko 2.0): `/dev/tpm0` otwiera na jedno polecenie. Ramki i parser odpowiedzi — `k1_tpm.c`.
  Przy pierwszym starcie zakłada indeks K1; gdy inny system ustawił hasło właściciela, K1 z TPM nie korzysta i mówi to w logu.
- **Starsza wersja K1:** generacja w TPM wyższa niż `K1_GENERACJA` → skarbiec nie dostaje K1-DANE (dane zostają zamknięte), a A/B się
  nie potwierdza. Inaczej TPM dostaje generację tej wersji 15 s po pulpicie.
- **Dane cofnięte:** `SKARB_EPOKA` od skarbca (identyfikator magazynu, generacja nagłówka). Starsze niż w TPM → znak „cofnięte”
  i pytanie do właściciela; `K1_OCHR_MOJE_DANE` od gui („To moje dane”) zapisuje stan od nowa.
- `OCHRONA` a = `K1_OCHR_STAN` do gui i Ustawień: rodzaj TPM, flagi, generacja. Zapisów do TPM jest najwyżej jeden na start, jeden na
  generację i jeden na decyzję. W logu tylko generacje, nigdy identyfikator magazynu.

## Tryb ratunkowy i raport (ADR 0058, 0059)
- `ratunek.c`: przed usługami czyta grubenv nośników, z których wystartowało to wydanie; `k1_tryb=r` → z usług tylko `ekran`
  i `wejscie`, ekran hasła z argumentem `--ratunek`, bez sieci, bez potwierdzeń A/B i TPM. Pierwszy obraz zwykłego startu zeruje
  licznik nieudanych startów (`k1_licznik`).
- Prośby ekranu ratunkowego (`OCHRONA`, tylko w tym trybie): `NORMALNIE`, `POPRZEDNIA` (drugie miejsce), `RAPORT`.
- `raport.c`: tekst „Kons K1: raport” na pierwszy pendrive bez K1, zapisany przez program zapisujący. Dział „Sprzęt”
  (`raport_sprzet.c`): model, procesor, PCI ze stanem zasilania, USB, ACPI, I2C, wejście, dźwięk, moduły jądra, ekrany ze skalą, mapa dysków, rfkill
  i 70 ostatnich wierszy jądra o kartach (adresy MAC i IP zamienione na „[mac]”, „[ip]”). Bez numerów seryjnych i UUID; tekst ze
  sprzętu tylko w drukowalnym ASCII, najwyżej 64 znaki. Dział „Energia” (`raport_energia.c`): plan, ustawienia i sen procesora,
  próbki poboru mocy z ostatnich 5 minut.

## Język, motyw i ekran powitalny (ADR 0100, 0101)
- `jezyk.c`: kopia języka i motywu jest w grubenv nośnika startu (`k1_jezyk=p|a`, `k1_motyw=j|c`), bo ekran hasła, ekran ratunkowy
  i pierwszy start po instalacji są przed skarbcem. Nadzorca czyta ją przy starcie, daje ekranowi (`JEZYK`) po każdym jego starcie
  i zapisuje, gdy ekran powie, że obowiązuje coś innego (najwyżej jeden zapis naraz, tylko 1024 B grubenv).
- Razem z językiem ekran dostaje plik zapasowych znaków z rdzenia (`ZNAKI`, ADR 0123).
- Strefa dostaje język i motyw przy starcie (`strefy.c`); zmiana języka każe Sklepowi sprawdzić katalog tego języka (`sklep.md`).
- `powitanie.c`: `POWITANIE` do gui jako pierwszy komunikat — nośnik startu (`K1_POWIT_*`) i czy dane na nim zostają. W obrazie
  testowym zawsze „dysk”, chyba że jest dysk-znak `k1-test-powitanie` (wtedy „pendrive”) albo `k1-test-plyta` (wtedy prawdziwy
  nośnik). Płytę (ISO w maszynie wirtualnej) nadzorca poznaje po tym, że system działa, a jego nośnika nigdzie nie ma: jądro K1 nie
  ma sterownika napędów CD. `URUCHOM` Instalatora z b = 1 — okno w miejscu karty.
- **Pierwszy start pendrive'a na komputerze z K1** (ADR 0106): gdy partycja danych pendrive'a jest jeszcze pusta, a na dysku jest
  jedna K1-DANE, skarbiec dostaje tę z pendrive'a, a `POWITANIE` ma c = 1. `POWITANIE_DYSK` od pulpitu zamyka sesję i otwiera ją
  z partycją na dysku.
- **Czy K1 wystartował z pendrive'a** (`start_z_pendrive`): dysk z wpisu startowego firmware'u (`BootCurrent`); gdy wpis nie mówi,
  której partycji dotyczy — nośniki z tą samą wersją K1, a przy tej samej wersji na dysku i na pendrivie rozstrzyga, czy wpis jest
  wpisem USB. `ratunek_sprawdz` czeka na nośnik, który dopiero się zgłasza.
- **„Twój komputer”** (`komputer.c`, ADR 0111): dopóki ekran powitalny o to prosi (`KOMPUTER` a = 1), nadzorca co 2 s patrzy na
  komputer i przy zmianie wysyła gui komplet: `ZASOBY_KARTY` każdej karty, `ZASOBY_SPRZET` i na końcu `KOMPUTER` — pamięć, bity
  (wirtualizacja, Secure Boot, TPM 2.0), odpowiedź pośrednika o szybkiej grafice, liczba dysków i największy z nich. Same liczby.

## Uśpienie (ADR 0109)
**Kto prosi:** `WYLACZ` a = 3 od gui i ekranu hasła, `SEN_EKRAN` a = 2 od ekranu (klawisz uśpienia), przycisk zasilania albo uśpienia
i zamknięta pokrywa (`przyciski.c`: urządzenia ACPI, które nie mają żadnego innego klawisza i nie są na USB — `k1_urz_przycisk`). Prośba jest odrzucana
z powodem w logu, gdy K1 się wyłącza, zapisuje dysk (instalacja, aktualizacja) albo jądro nie umie spać; pokrywa — także, gdy jest inny monitor.

**Przebieg (`sen.c`):**
1. magazyn ma hasło → blokada sesji (`haslo_ekran.c`: `BLOKADA` a = 1 do ekranu, start `logowanie`); strefy zapisują dysk (`STREFA_KLUCZ` a = 1),
   a gdy ekran zgaśnie i minie 1 s — skarbiec kończy zapisy i wymazuje klucz do danych (`klucz_sen.c`: `SKARB_KLUCZ` tam i z powrotem, najwyżej
   6 s; ADR 0121). Klucz wraca z hasłem (`BLOKADA` od skarbca), wtedy strefy dostają `STREFA_KLUCZ` a = 0;
2. `SEN` a = 1 → ekran gasi obraz i odpowiada `SEN_EKRAN` a = 1 (najwyżej 4 s czekania); pokrywa otwarta w tej chwili przerywa uśpienie, o które poprosiła;
3. budzik zegara sprzętowego (`/dev/rtc0`) i `mem` do `/sys/power/state`; jądro wybiera S3 albo S0ix. Odmowa → jeszcze raz po 2 s, potem ekran wraca
   z wiadomością „Komputer nie zasnął”, a w logu jest krok i urządzenie, które odmówiło (`suspend_stats`);
4. pobudka: przycisk, klawisz albo otwarta pokrywa → `SEN` a = 0 i pulpit albo ekran hasła. Budzik i pobudka przy zamkniętej pokrywie zostają z ciemnym
   ekranem: 5 % baterii albo mniej → wyłączenie, inaczej dalszy sen (przerwy 2, 5, 15 i 60 s, gdy coś budzi go raz po raz).

**Kto obudził komputer** (`sen_zrodla.c`): jądro liczy zdarzenia każdego urządzenia, które może budzić (`/sys/class/wakeup`); nadzorca czyta liczniki przed
snem i po nim, a nazwy tych, które wzrosły, zapisuje w logu („obudziło: LNXPWRBN:00” — przycisk zasilania). Pobudka jest z budzika, gdy sen trwał tyle, na ile był
nastawiony (do 15 s dłużej); dłuższy znaczy, że budzik nie zadziałał i obudził ktoś. `KEY_WAKEUP` z przycisku zasilania nie jest naciśnięciem: jądro wysyła
go po każdym śnie.

**Obraz wraca zawsze, gdy ktoś jest przy komputerze:**
- przycisk zasilania budzi także wtedy, gdy firmware dalej mówi „pokrywa zamknięta”; jeśli przez 30 s nikt niczego nie naciśnie, komputer śpi dalej;
- klawisz albo przycisk myszy przy zgaszonym ekranie i otwartej pokrywie włącza obraz;
- pokrywa otwarta przy obudzonym komputerze oraz pierwsze naciśnięcie przycisku zasilania od 1,5 do 10 s po pobudce („nic nie widzę”) włączają wyświetlacz od
  początku (`SEN` a = 0, b = 1); drugie naciśnięcie usypia;
- ekran potwierdza obraz (`SEN_EKRAN` a = 3); gdy nie potwierdzi przez 20 s, mówi o tym log.

Pokrywa zamknięta w ciągu 1,5 s po pobudce albo w trakcie zapisu na dysku nie ginie: prośba o sen wraca, gdy można.

**Budzik** (`sen_zasady.c`, bez wejścia i wyjścia): na baterii pierwszy raz po godzinie, potem po połowie czasu, jaki zostaje przy dotychczasowym spadku
(15 min–6 h); na zasilaczu co 3 h; bez baterii wcale.

**Po pobudce:** log „pobudka (użytkownik): sen 28800 s, z baterii ubyło 1,2 %, najgłębszy stan 97 %; obudziło: …”, `SEN_STAN` do gui i Ustawień, `STREFA_POBUDKA`
do każdej strefy (jej zegar stał), po śnie dłuższym niż minuta nowe pytanie o adres na kablu, pełne sprawdzenie urządzeń. Przez 1,5 s przycisk zasilania nic nie robi:
to nim obudzono komputer.

**Blokada** otwiera się tylko po `BLOKADA` a = 0 od skarbca, który sprawdził hasło (ten sam limit prób co przy starcie). Nowy ekran dostaje `BLOKADA`
przed pierwszym klientem; koniec skarbca zostawia sesję zablokowaną. Podczas blokady oraz na ekranie hasła (`etap_startu() != E_PULPIT`) nadzorca
wstrzymuje ładowanie modułów jądra dla gorąco podłączanych urządzeń i doskanowuje je dopiero po odblokowaniu (`ladowacz_odblokowano()`).

## Bateria
- Co 15 s (i po zdarzeniu jądra) `bateria.c` czyta `class/power_supply` i przy zmianie wysyła `BATERIA` do gui; `BATERIA_POMIAR` —
  pobór mocy i minuty do pustej albo pełnej. Gdy okienko baterii albo Zasoby są otwarte (`BATERIA_OKIENKO`), odczyt jest co 2 s.
- **Ładowanie, którego jądro nie mówi:** część laptopów (Lenovo Y700) przy ładowaniu podaje „Unknown”. Czysta reguła
  `k1_bateria_kierunek` poprawia tylko stan niepewny i tylko, gdy jest zasilacz w sysfs: odłączony — na baterii; ładunek wzrósł
  o ponad 2,5 % od najniższego odczytu — ładowanie (10 min od ostatniego wzrostu); spadł o tyle — na baterii; inaczej „nie ładuje”.
  Stanu, który jądro mówi wprost, K1 nie zmienia.
- **Zasilacz** to `type` = Mains albo USB (ładowarka USB-C; bez tych, które należą do podłączonego urządzenia). Gdy komputer nie pokazuje żadnego,
  a bateria się ładuje, jest pełna albo wstrzymana na progu, K1 uznaje, że jest prąd (ADR 0129) — inaczej plan automatyczny oszczędzałby zawsze.
- **Historia:** próbka co 30 s, do 1440; po zapełnieniu pary się łączą, więc wykres zawsze obejmuje cały czas od startu. Archiwum
  w skarbcu (`K1_OB_BATERIA`, format `k1_bat_arch.h`): zapis co 5 min i przy wyłączaniu, do Ustawień próbki idą w `BATERIA_HIST`, a archiwum jako
  zapieczętowany memfd (`BATERIA_ARCH`).
- **`POKAZ_USTAWIENIA`** od gui (a = miejsce `K1_UST_MIEJSCA`) otwiera Ustawienia w tym miejscu — tak działają „Ustawienia
  baterii”, „Korektor” i „Ustawienia sieci”.

## Zasoby
Gdy okno Zasobów działa, dostaje co sekundę (kanał jednokierunkowy: nadzorca nic od niego nie czyta):

| Komunikat | Co |
|---|---|
| `ZASOBY_SYSTEM` | procesor (z cgroup), pamięć bez odzyskiwalnej pamięci podręcznej, liczba CPU, czas pracy |
| `ZASOBY_USLUGA` | procesor i pamięć każdej usługi, z jej cgroup |
| `ZASOBY_KARTY` | każda karta graficzna z PCI (najwyżej `K1_ZASOBY_KARTY_MAKS`): numery modelu; pierwsza to karta szybkiej grafiki, inaczej ekranu |
| `ZASOBY_KARTA`, `ZASOBY_KARTA_INNA` | obciążenie i taktowanie pierwszej karty (z poborem mocy z RAPL i sesjami) i pozostałych |
| `STREFA_KARTA` | ile pracy sesji poszło do karty — ostatni pomiar jej VMM-a |
| `ZASOBY_SIEC` | KiB/s wszystkich kart sieciowych bez `lo` (ruch stref idzie gniazdami nadzorcy, więc też się liczy) i prędkość łącza |
| `ZASOBY_SPRZET` | numery PCI karty sieciowej, znaki „na USB” i „Wi-Fi” |

- Same liczby: nazwy modeli zna tylko okno Zasobów, a nazw kart i adresów nadzorca nie podaje.
- **Obciążenie karty i915** liczy się z czasu jej snu: RC6 z RC6p i RC6pp (`k1_karta_sen` — bezczynny X230 śpi w RC6p); pliki
  z tabeli `K1_KARTA_PLIKI`. **amdgpu** — z czasu pracy karty nad prośbami K1 (`/proc/<pośrednik>/fdinfo`, `k1_karta_fdinfo`), a zanim
  jest z czego liczyć — z `gpu_busy_percent` i `vcn_busy_percent`.
- **Zasoby nie budzą karty:** uśpiona ma −1, a o taktowanie nadzorca pyta tylko kartę ekranu i tę, która pracowała od ostatniego
  raportu. Każde takie pytanie odsuwa sen karty o 5 s.

## Plany zasilania (ADR 0096)
`energia.c` wybiera wiersz tabeli `k1_plan_nastawy()` (`src/wspolne/k1_energia.c`), a `energia_plan.c` ustawia go przez zapisywalną
kopię sysfs (`sysfs_zapis`, ADR 0092, 0112): preferencję procesora (EPP) i governor, turbo (`intel_pstate/no_turbo` albo
`cpufreq/boost`), profil laptopa (`firmware/acpi/platform_profile`: pierwszy z wiersza, który laptop zna) i — komunikatem
`KLATKI_STREF` do ekranu — ile klatek na sekundę dostają okna stref. Robi to po pierwszym odczycie baterii, po zmianie zasilacza
i po wyborze w Ustawieniach; log „energia: plan automatyczny → oszczędzanie energii (bateria): procesor 16 wątków, turbo
wyłączone, profil laptopa quiet, strefy najwyżej 60 klatek/s”. Czego komputer nie ma, tego plan nie rusza.
- **Governor z listy sterownika** (`k1_energia_governor`, ADR 0129): gdzie zegar dobiera sam procesor (lista bez schedutil), dynamiczny jest
  „powersave”; gdzie dobiera go jądro — „schedutil”, a „powersave” trzymałby tam najniższy zegar, więc K1 go nie wybiera.
- **Wolny bez turbo** (`k1_energia_za_wolny`): po wyłączeniu turbo `cpuinfo_max_freq` to zegar bazowy. Poniżej 2 GHz (cienkie laptopy) turbo wraca,
  a zegar staje na 2,4 GHz (`scaling_max_freq`; w logu „turbo do 2,4 GHz”). Następny plan zdejmuje to ograniczenie.
- **Wybór** (`energia_ust.c`): obiekt `K1_OB_ENERGIA` (6) właściciela `K1_WL_SYSTEM`, „K1E1” + plan + usypianie drugiej
  karty; zły albo z nieznanym numerem — domyślny. Bez trwałych danych wybór obowiązuje do wyłączenia.
- **Usypianie w spoczynku:** przy starcie `power/control` = `auto` dla wybranych klas PCI (`k1_energia_pci_auto`), pół
  minuty później dla urządzeń USB bez sterownika (`energia_usb.c`; nigdy klawiatura, mysz ani koncentrator, także te, które
  czekają na „Pozwól”).
- **Karty graficzne** (`karta_stan.c`): stan z `power_state` i `power/runtime_status` — jądro trzyma je samo, więc odczyt nie
  budzi karty. „Zawsze gotowa” w Ustawieniach to `power/control` = `on` dla każdej karty poza kartą ekranu. O karcie
  odłączonej przez firmware (ASUS „Eco”) mówi tylko `dgpu_disable`; nadzorca pyta o to przy otwarciu Ustawień.
- **Do Ustawień** co 2 s, tylko zmiany: `ENERGIA_STAN`, `ZASOBY_KARTY`, `ZASOBY_KARTA_STAN`; od nich `ENERGIA_USTAW`
  i `SIEC_SZUKAJ` (`ustawienia.md`). Do Zasobów `ZASOBY_KARTA_STAN` co sekundę.

## Rozdzielacz — pamięć komputera dla K1 i stref (ADR 0044, 0137)
Gdy działa strefa, którą rządzi rozdzielacz (każda uruchomiona przez gui; z programu testowego tylko w trybie 10),
`strefy_balon.c` liczy, ile K1 ma wolnej pamięci (wolna + pamięć podręczna plików, którą jądro może zrzucić; tmpfs i pamięć
stref — zajęta; to samo co Zasoby: `pamiec_uzyta`), i daje to czystej funkcji `pamiec_rozdziel` (`pamiec_stref.c`, testy na
hoście `test_pamiec_stref` i `test_pamiec_przebieg` — minuta pracy kilku stref naraz) razem z tym, co każda strefa powiedziała
o sobie (`STREFA_PAMIEC`, `STREFA_WAZNOSC` — podpowiedź, nie prawda; twarda granica to `memory.max` klatki VMM).
- **Kiedy:** raz na sekundę i od razu (najczęściej co 0,2 s), gdy zmieni się okno z fokusem albo ważność strefy, gdy jądro K1
  zgłosi, że programy czekają na pamięć (**nacisk**, PSI: wyzwalacz w `memory.pressure` korzenia cgroup), albo gdy czekają
  programy ważnej strefy.
- **Klasy ważności** (tabela `KLASY`): okno z fokusem (mówi gui: `STREFA_FOKUS`), widoczne, grające (słychać je albo pobiera dla
  K1), schowane (mówi VMM: `STREFA_WAZNOSC`). Klasa ustala zapas wolnej pamięci gościa, od kiedy dostaje pamięć z powrotem i krok
  balonu na sekundę.
- **Rezerwa K1** (768 MiB do 6 GiB pamięci, 1 GiB od 6 GiB — tabela `REZERWA`; przez 5 s po nacisku o 256 MiB większa).
- **Górna granica strefy:** pamięć komputera bez rezerwy, ale nie więcej niż ostatnia kolumna jej wiersza `K1_STREFY`.
- Kolejność jednego kroku: (1) ważnej strefie, której programy czekają albo której brakuje wolnego, balon maleje od razu; (2) gdy K1
  ma mniej niż rezerwę — albo schowane mają co oddać, zanim do niej dojdzie — balony rosną: najpierw schowane, okno z fokusem na
  końcu i nigdy poniżej pamięci na start; (3) gdy wolna pamięć gości się skończyła, schowane są **ściskane** (192 MiB na sekundę ponad
  wolną pamięć — gość pakuje nieużywane strony w zram), póki ich programy nie czekają na pamięć; (4) gdy K1 ma nadmiar, balony maleją.
  Balon daje K1 tylko pamięć, którą gość trzyma, a której nie potrzebuje — wolne strony gość oddał już sam (zgłaszanie), więc cel
  to „gość tak duży, ile K1 ma go trzymać”: granica − (pamięć w K1 − to, co ma wrócić).
- **Obietnica z terminem:** to, o co już poproszono, liczy się 5 s od ostatniego ruchu balonu; potem K1 bierze od następnej strefy,
  a tej pyta znów po 10 s (log „strefa N: balon stoi na A z B MiB — nie liczę na resztę”).
- Żaden balon nie może wziąć więcej, a K1 dalej poniżej rezerwy (2 s z rzędu) → gui dostaje przydział każdej sesji
  (`STREFA_PRZYDZIAL`) i `MALO_PAMIECI`: okienko „Mało pamięci” (D3 (2); najwyżej raz na 2 min), log „mało pamięci: K1 ma
  N MiB (rezerwa R), balony nie mogą wziąć więcej — okienko”.
- Do tego K1 ma mniej niż ćwierć rezerwy (3 s z rzędu) → nadzorca **prosi** najmniej ważną sesję z największą pamięcią
  o zamknięcie (jak „X” okna; nigdy sesji z fokusem) i daje jej 15 s na zapisanie swoich rzeczy; SIGKILL dostaje, gdy nie zdąży
  albo K1 ma mniej niż ósmą część rezerwy. Gui mówi „<tytuł> zamknęła się — Komputerowi zabrakło pamięci…” (`STREFA_STAN`
  `_PAMIEC_K1`); log „brak pamięci: K1 ma N MiB — proszę strefę S o zamknięcie (…)” albo „— zamykam strefę S (…)”.
- Fokus: gui wysyła `STREFA_FOKUS`, gdy zmienia się aktywne okno (log „fokus: strefa N” / „żadna strefa”).
- `oom_score_adj` VMM: 800 w tle (wpisuje je sobie sam proces przy starcie, `.oom` w `profile.c`), 500 z fokusem (usługi K1: 0) — gdy cały komputer naprawdę nie ma pamięci, jądro
  wybiera VMM, nie usługę K1.
- Start sesji (`jest_pamiec`, S5): wolna pamięć K1 + to, co balony działających sesji mogą jeszcze oddać ≥ pamięć na
  start + 64 MiB.
- Zasoby dostają co sekundę przydział każdej działającej strefy (`STREFA_PRZYDZIAL`) i nazwy sesji (`STREFA_NAZWA`).
- `STREFA_PAMIEC` częściej niż co 0,5 s — nadmiar odrzucony (raz w logu), ostatnie liczby zostają. Na końcu strefy
  log „pamięć na końcu — w K1 …, wolne w gościu … (−1: statystyki nie doszły), balon …, oddane …”; przy okienku „Mało
  pamięci” liczby każdej strefy (w K1, wolne, cel).
- W logu jedna linia na sekundę najwyżej, gdy cel się zmienił: „rozdzielacz: K1 ma N MiB (rezerwa R); cel balonu:
  strefa S M MiB, …” — same liczby.

## Kanał testowy (tylko obraz testowy)
Program testowy dostaje fd 3 (`K1_KIER_DO_NADZORCY` / `OD_NADZORCY`, nadawca sprawdzany). W obrazie produkcyjnym go nie ma.

| Prośba | Odpowiedź |
|---|---|
| `TEST_POLACZ` (rola, aplikacja, oczekiwany UID) | `TEST_GNIAZDO`: nowy kanał do ekranu |
| `TEST_SKARB` (właściciel — numer profilu) | `TEST_GNIAZDO`: nowy kanał do skarbca, nadawcą jest program testowy (UID 0) |
| `TEST_PROBA` (profil) | program testowy uruchomiony w klatce tej usługi, na końcu `TEST_WYNIK` (kod wyjścia albo 128 + sygnał) |
| `TEST_OKNO` | `TEST_GNIAZDO`: urządzenie okna zapisu `k1-okno` nad dyskiem testu (ADR 0076) |
| `TEST_DZWIEK`, `TEST_FILMY`, `TEST_POSREDNIK` | kanał do tej usługi |
| `URUCHOM`, `URUCHOM_STREFE` | jak od gui |
| `OCHRONA` a = `K1_OCHR_TEST` | generacja zapisana w TPM jak po nowszej wersji |

## Wywołania systemowe
Pełna lista z podziałem na sprawy: `src/nadzorca/wywolania.h`. Osobno są tam wywołania sprzed zamknięcia klatki (`open_tree`,
`fsopen`, `capset`…) i te, które program ma w kodzie, a nigdy ich nie woła.

## Obsługa błędów
Brak `/dev/null`, `signalfd` albo kontrolerów cgroup → `k1_koniec()` (init wyłącza system). Nieudane nałożenie klatki w dziecku →
wpis w logu i kod 126: usługa **nie** startuje bez klatki (fail closed), potem zwykłe reguły restartu.

## Powierzchnia ataku
Wiersze logu od usług (bufor 400 B), komunikaty 32 B (testy i fuzzing), statusy procesów, pliki sysfs i zdarzenia jądra
o cudzym sprzęcie (parsery czyste, z testami na hoście).

## Testy
| Test | Rodzaj |
|---|---|
| klatki skarbca, ekranu, wejścia, sieci, gui i każdej aplikacji z `K1_APLIKACJE` (`t_klatki`): własny UID/GID, brak grup i capabilities, `NoNewPrivs`, 2 filtry seccomp, własna cgroup z limitami, tylko przekazane deskryptory (`/proc/<pid>/status`, `fd`, `cgroup`) | funkcjonalny |
| próby w klatce **każdego** profilu z `k1_uslugi.h` (`t_proby`, program testowy uruchomiony w cudzej klatce): 27 zabronionych działań (inny program, `open`, `setuid`, `socket` — także `AF_INET`, `AF_PACKET`, `AF_NETLINK` —, `socketpair(AF_INET)`, `ioctl(SIOCSIFADDR)`, `setsockopt(SO_DETACH_FILTER)`, `fork`, `clone`, `kill`, `ptrace`, `mount`, `unshare`, `chroot`, `perf_event_open`, `keyctl`, `memfd_create` z `MFD_EXEC`, pamięć wykonywalna, obcy `ioctl`, `execve`…) | negatywny |
| okno zapisu (`t_okno`, `TEST_OKNO`, `O_DIRECT`): zapis w oknie wraca; LBA 0, sektor poza oknem, zapis przez krawędź i odczyt poza oknem → `EIO` od jądra | negatywny |
| awaria ekranu → nowy ekran i nowe wejscie | funkcjonalny |
| 6 zabić wejscie → usługa wyłączona | negatywny |
