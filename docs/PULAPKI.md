# Pułapki, które już wystąpiły

Rzeczy, na których praca nad K1 już raz utknęła — jądro, QEMU, strefy, Firefox, GRUB, kanały, CI. Czytaj sekcję swojej
części przed pracą nad nią i dopisz nową pułapkę, gdy ją znajdziesz (jedna pozycja: objaw, przyczyna, co robić).
Zasady testów: `docs/TESTY.md` i `AGENTS.md` §7.

- *Jądro 7.x:* nowe nazwy opcji wychodzą w `scripts/porownaj-jadro.sh` jako „ZNIKNĘŁA” + „PYTANIE”
  (`PROC_SYSCTL` → `SYSCTL`, `RANDOM_KMALLOC_CACHES` → `KMALLOC_PARTITION_*`, `MEMORY_BALLOON` → `BALLOON`); wybory
  (choice) allnoconfig potrafią się zmienić (TSX „auto”) — wpisuj je wprost; nowe pola UAPI łamią inicjalizację pozycyjną
  struktur (`-Werror`) — inicjuj po nazwach; jądro gościa z `HRTIMER_REARM_DEFERRED` pod emulowanym SVM gubi czas
  (klawisz po minutach) — VMM daje gościowi `highres=off` tylko w emulacji. Ścieżka gniazda monitora QEMU < 108 B: drzewo
  robocze w długim katalogu (scratchpad) psuje wszystkie testy QEMU — trzymaj je pod krótką ścieżką.
- *Klatka nadzorcy dziedziczy się w dół (ADR 0112):* filtr i Landlock nadzorcy ma każdy proces, który uruchamia. Usługa, której brakuje
  wywołania w `wywolania.h`, kończy się kodem 159, choć jej własna lista je ma. Warunek w `wa_nadzorca` i zgoda na to samo wywołanie
  w klatce usługi to suma, nie iloczyn. Plik `/proc/<pid>/…` programu tuż po `execve` należy do jego UID-u, a po `PR_SET_DUMPABLE` 0 do
  roota — root bez `DAC_OVERRIDE` zapisze tylko ten drugi. Tak samo katalog z prawami 0555 (korzeń cgroup2 od jądra): bez
  `DAC_OVERRIDE` nic w nim nie powstanie, więc nadzorca daje mu 0755, zanim zamknie klatkę.
- *Pytanie karty odkłada jej sen:* odczyt `pp_dpm_sclk`, `gpu_busy_percent` albo hwmon karty amdgpu nie budzi śpiącej, ale
  obudzonej zaczyna liczyć 5 s bezczynności od nowa (`pm_runtime_put_autosuspend`) — pytana co sekundę nie zaśnie nigdy
  (tak otwarte Zasoby trzymały drugą kartę Zephyrusa). O to, czy karta śpi, pytaj pliki, które jądro trzyma samo
  (`power_state`, `power/runtime_status`), a o resztę tylko kartę ekranu i tę, która pracuje.
- *Sen S3 w QEMU:* maszyna q35 zasypia tylko raz. Przy pobudce QEMU zeruje układ ICH9, a SeaBIOS nie wpisuje z powrotem adresu
  rejestrów zasilania (PMBASE) — następny sen kończy się po ułamku sekundy, a przycisk zasilania milczy. Test snu startuje na maszynie `pc`
  (PIIX4: BIOS adres przywraca). Z OVMF pobudka w emulacji (TCG) nie dochodzi do jądra wcale: procesor gubi się w 16-bitowym kodzie firmware'u.
  Sen trzeba włączyć (`-global PIIX4_PM.disable_s3=0`), a dysk danych dać jako virtio — sterownika IDE PIIX jądro K1 nie ma.
- *`KEY_WAKEUP` to nie naciśnięcie:* sterownik przycisku zasilania (ACPI) wysyła go po **każdym** śnie, kto by komputera nie obudził. Wzięty za przycisk
  włączał ekran przy zamkniętej pokrywie (0.29.0–0.29.7), a panel laptopa po otwarciu zostawał ciemny. Kto obudził naprawdę, mówi `/sys/class/wakeup/*/event_count`;
  `wakeup_count` stoi w miejscu, gdy nikt nie pisze do `/sys/power/wakeup_count`.
- *Zdarzenie klatki może nie przyjść:* po śnie karta przyjmuje tryb i `PAGE_FLIP`, a `DRM_EVENT_FLIP_COMPLETE` ginie. Program, który czeka na nie bez limitu,
  nie narysuje już nic. Czekaj z limitem, włącz tryb od nowa i oznacz klatki numerem włączenia, bo spóźnione zdarzenie może jeszcze nadejść.
- *Kodeki HD Audio na jednym łączu:* kodek, którego sterownika nie ma w konfiguracji, bierze część ogólna — i potrafi
  zepsuć rozmowę z sąsiednim (IdeaPad 110: HDMI Skylake bez `SND_HDA_CODEC_HDMI_INTEL`, objaw „słuchawki” bez słuchawek
  i cisza w głośnikach). W raporcie patrz na wszystkie kodeki, nie tylko na ten, który ma grać.
- *Dźwięk strefy po postoju gościa (Kons-OS#272):* sterownik virtio-snd w Linuksie zna swoją pozycję tylko modulo cały bufor,
  a bufor nagrywania daje znowu dopiero po odczycie. Gość, który stał dłużej niż jego bufor (przeglądarka: 85 ms) i dostał
  naraz wszystkie, może wziąć pełne okrążenie za „nic nowego”: nikt nie czyta, bufory nie wracają, mikrofon milczy na dobre.
  Dlatego VMM nigdy nie oddaje ostatniego (`dzw_wejscie_oddac`). To samo okrążenie ucisza **odtwarzanie**: program czeka na
  miejsce, którego sterownik nie widzi. Tam ostatni bufor wraca z następnym od gościa albo 40 ms po tym, jak sterownik zabrał
  poprzednie (`dzw_wyjscie_oddac`, `vq_zabrane`), bo koniec dźwięku na niego czeka (jądro: najwyżej 100 ms). Osobno: czekające czytanie ALSA jądro przerywa z „I/O error” po
  110 % bufora bez okresu, choć strumień gra. Strefa próbna zapisuje taką pauzę i czyta dalej; 20 z rzędu (ok. 3 s) to błąd.
  Jak odtworzyć nagrywanie: `kill -STOP` i po 300 ms `kill -CONT` procesu QEMU, co kilka sekund. Odtwarzania tak się nie
  odtworzy, bo razem z gościem staje usługa dźwięku. Trzeba zatrzymać sam procesor gościa (na próbę: sygnał do jego wątku
  w VMM-ie, obsługa śpi 90–300 ms), a karta ma grać dalej. Znak umilknięcia to „zagrane 5 s” z 40, nie sama liczba błędów
  zapisu: pojedynczy błąd daje też zwykły postój.
- *Karta dźwiękowa „jest”, a milczy:* jądro włącza każdy kodek HD Audio wyciszony, a kontrolki (`controlC<k>`) dodaje jako
  ostatni węzeł karty. Węzeł odtwarzania jest wcześniej, otwiera się i gra — w wyciszoną kartę. Zdarzenie jądra o pierwszym
  węźle budzi nadzorcę właśnie w tej chwili (w QEMU 3–5 ms). Bierz urządzenie dopiero po jego ostatnim węźle
  (`k1_dzwiek_gotowe`), a „nie otworzyło się” ponawiaj zamiast obchodzić.
- *Odłączenie sterownika stoi:* `snd_card_free` czeka, aż ktoś zamknie ostatni węzeł karty. Program, który trzyma węzeł
  urządzenia, musi patrzeć na błąd w `poll` (`POLLERR`, `POLLNVAL`) i zamknąć go, inaczej `unbind` nie skończy się nigdy.
- *Dysk strefy:* gość w trybie testowym 5 (`TRYB_DYSK`) jest uczciwy — VMM traktuje jako złośliwe tylko
  tryby 1–4 (`zlosliwy_gosc()`); strefa pamięta tylko z danymi na dysku (test-strefa dodaje K1-DANE),
  a nadzorca daje dysk dopiero po wczytaniu sesji ze skarbca; nazwy sesji to tekst użytkownika — nigdy w logu (menu gui
  loguje „sesja N”); `mke2fs` bez `MKE2FS_CONFIG=/dev/null` bierze cechy z konfiguracji komputera budowy (niepowtarzalnie).
- *Strefy (ADR 0042 T10):* QEMU 8.2 w TCG udaje AMD SVM z NPT, ale gość **bez stronicowania** (tryb rzeczywisty,
  przełączanie na LA57) widzi złą pamięć — start jądra strefy prosto w trybie 64-bit, CPUID bez LA57, strefa testowa
  z 1 procesorem; QEMU zostawia typ zdarzenia w `exit_int_info`, KVM 6.18 widzi „dostarczanie w toku” przy MMIO tuż po
  przerwaniu (`KVM_INTERNAL_ERROR_DELIVERY_EV`) — VMM ponawia (licząc na sekundę, nie „pod rząd”: zwykła praca gościa prawie nie
  wychodzi do VMM-a, ADR 0099), gość z x2APIC; bez `KVM_SET_CPUID2` gość nie wejdzie w tryb
  64-bit (EINVAL); bez `init=/init` jądro z rootfs nie szuka `/init`; KVM tworzy w procesie maszyny własne zadanie
  (`vhost_task`) — `pids.max` = 1 + procesory + 1; `GETCONNECTOR` w gościu: najpierw z liczbą trybów 0 (dopiero to
  wykrywa tryby), tablica nie mniejsza niż liczba trybów; `/proc/cmdline` nie istnieje dla procesów K1 (`subset=pid`) —
  tryb testu stref oznacza dysk z numerem seryjnym `k1-test-strefy` (`addr=0x1e`, żeby rdzeń został `/dev/vda`);
  zrzut ekranu ma kursor — piksel do sprawdzenia obok jego czubka; element strefy na pasku przesuwa wyśrodkowany pasek.
- *Kompozytor strefy na hoście:* błąd Firefoksa w strefie da się odtworzyć bez maszyny — Firefox z kopii
  `build/strefa-przegladarka` w chroot (bind `/dev/null`, `/dev/urandom`…, tmpfs `/run`, `/tmp`, `/home`, `/dev/shm`;
  użytkownik 1000, środowisko jak w `gosc/przegladarka.c`) i kompozytor zbudowany na hoście z ASan: `drm.c` zastąpiony
  wyświetlaczem w pamięci (zrzut PPM), `/dev/input/eventN` — kolejka FIFO, do której skrypt pisze `struct input_event`
  (EV_ABS 0…32767). Tak znaleziono regułę 28 (podgląd karty). Rola powierzchni: ta sama rola drugi raz jest dozwolona.
  Gotowe narzędzie: `scripts/stanowisko.sh [scenariusz]` (`testy/stanowisko/`, opis w TESTY.md).
- *Przewijanie w strefie:* GTK kończy gest touchpada przeglądarki tylko ramką z `axis_stop` — i tylko
  z `axis_source` „finger” w tej samej ramce (bez niego bierze koniec za kółko); Firefox (APZ) wysyła każdą ramkę
  niezakończonego gestu do celu z jego początku — bez `axis_stop` po nowej karcie nic się nie przewijało, w żadnej karcie.
  Ramkę palców oznacza VMM (`BTN_TOOL_FINGER`), nie „same części ząbka” — tak wygląda też precyzyjne kółko. QEMU nie
  udaje touchpada ani precyzyjnego kółka: palce w Firefoksie sprawdza stanowisko.
- *Balon:* bez FREE_PAGE_HINT zgłaszanie to kolejka 3; zgłaszane bloki to bufory do zapisu; pamięć
  wraca przez `fallocate(PUNCH_HOLE)` (nie `MADV_DONTNEED` — memfd współdzielony); gość ponad 3 GiB ma drugą część od
  4 GiB (`gosc_pamiec.dol`) — adres gościa zawsze przez `gp_wsk`. W emulacji (kontener) bezczynny gość bywa budzony
  z dużym opóźnieniem („rcu_sched self-detected stall”) — scenariusze gościa czekają aktywnie, nie śpią; bez czekania
  czynnego KVM (`KVM_CAP_HALT_POLL` = 0, 0.24.4) `sleep(40)` gościa trwał ok. 8 minut — VMM wyłącza je tylko poza emulacją. Gość,
  który po „pierwszy obraz gościa” milczy („liczniki: gość — brak”), a w CI (KVM) działa, to najpewniej ta sama pułapka (`test-skala`).
  Zastój jest losowy (ten sam obraz raz startuje w 2 s, raz w 40 s) i nie wynika z kolejek virtio: zrzut w jego trakcie
  pokazuje każdą kolejkę pustą i każde przerwanie odebrane. Dodatkowe przerwania z VMM-a go nie skracają, a pojedyncza
  próba niczego nie dowodzi — porównuj warianty serią.
- *Rozdzielacz:* rządzi balonem każdej strefy z gui, a ze stref programu testowego tylko trybu 10 —
  tryby 0–9 w test-strefa mają balon „testowy” (K1 w teście ma 1 GiB, czyli mniej niż rezerwa 768 MiB: rozdzielacz
  pompowałby balon i pokazywał „Mało pamięci” w środku klikania); okienka gui spoza menu (sesje, „Mało pamięci”) rysuje się
  na panelu menu kontekstowego przez `struct okienko_wlasne` (`kontekst_wlasne`), nie nowym panelem.
- *Pamięć strefy:* gość ma stałą pamięć z wiersza `K1_STREFY` i bez wymiany — przy braku pamięci jego
  jądro zabija największy proces (często przeglądarkę = koniec strefy); dlatego zram w jądrze strefy (`gosc/pamiec.c`,
  nagłówek wymiany piszemy sami — obraz nie ma `mkswap`) i `oom_score_adj`; `/proc/vmstat` ma `oom_kill` tylko z
  `VM_EVENT_COUNTERS` (za EXPERT); katalog domowy przeglądarki to tmpfs — każda „pamięć podręczna na dysku” to pamięć.
  Firefox z obrazu strefy da się uruchomić w kontenerze pod Xvfb (`chroot` w kopię `build/strefa-przegladarka`,
  `GDK_BACKEND=x11`, `MOZ_GTK_TITLEBAR_DECORATION=client` udaje dekoracje Waylanda) — tak sprawdzono S28 (zrzut).
- *Przewijanie:* QEMU `mouse_move 0 0 dz` — dz > 0 to kółko od siebie (`Maszyna.kolko(x, y, w_dol)`
  odwraca znak sam); QEMU nie udaje touchpada wielodotykowego — touchpad sprawdza właściciel na sprzęcie (log wejścia:
  nazwa i identyfikatory). Touchpad we własnym trybie nie ma `REL_X/REL_Y` — bez `touchpad.c` byłby martwy.
- *Wyłączanie:* init zatrzymuje najpierw samego nadzorcę (ten zapisuje historię baterii, póki skarbiec działa),
  potem resztę; usługi giną razem z nadzorcą (`PR_SET_PDEATHSIG`), więc nic w usłudze nie może liczyć na sprzątanie.
- *Wi-Fi:* sysfs jest w K1 tylko do odczytu — przełącznik radia przez `/dev/rfkill` (`RFKILL_OP_CHANGE`), nie
  `rfkillN/soft`; typ komunikatu niesie deskryptor zawsze albo nigdy (`k1_komunikat_z_deskryptorem`, inaczej odbiorca go
  odrzuca — stąd osobny `SIEC_WIFI_EAPOL`); klatka, która pisze memfd (np. dla skarbca), potrzebuje `.rozmiar_pliku`
  (inaczej SIGXFSZ = 25); jądro potrafi wpisać swój komunikat w środek wiersza K1 na porcie szeregowym, nawet w środku
  znaku UTF-8 — `k1qemu.py` usuwa je z bajtów przed dekodowaniem, a skrypty w powłoce czytają log przez `log_k1`
  (`scripts/wspolne.sh`; `test-m5` padł w CI na „partycja danych [ 2.79] sda: sda1 sda2⏎K1-DANE otwarta”); bez `MAC80211_RC_MINSTREL` (za EXPERT) mac80211 nie rejestruje kart bez własnego doboru prędkości
  („Failed to select rate control algorithm”: ath9k, rtw88, hwsim); `Maszyna.czekaj(wzor, od=n)` — `n` to liczba
  wcześniejszych dopasowań (`q.ile(wzor)`), nie długość logu; pętla `timeout … until grep KONIEC` mogła skończyć się
  limitem — przed nowym przebiegiem testu sprawdź `pgrep -af wifi.py|qemu`, inaczej dwa przebiegi mieszają log (to
  samo z `test-wzorce` — koniec starego przebiegu zamknął gniazdem monitora maszynę nowego).
- *Obraz przeglądarki poza rdzeniem:* miejsce A/B 768 MiB (k1.efi 20 MiB + obraz zstd 126 MiB, zapas
  620 MiB); `zbuduj-usb.sh` przerywa z „brakuje N KiB”. Obrazy testów na hoście zostają przy miejscach 128 MiB (format czyta
  każdy rozmiar od 128 MiB do 2 GiB) — nie powiększaj ich: `mcopy` pisze zera całego miejsca. Pendrive 1,6 GB: kopiuj go
  `cp --sparse=always`, `dd … conv=sparse`. Urządzenie blokowe nie ma `st_size` — rozmiar
  przez `lseek(SEEK_END)`. Test w systemie `t_sprzet` liczy deskryptory urządzeń blokowych: nadzorca może trzymać tylko
  obraz strefy `k1-strefa-*` pod dm-verity, do odczytu. Wyłączanie: nadzorca czeka co najmniej obieg kropek (1,5 s) — bez
  tego init kończył ekran, zanim narysował „Wyłączanie” (X230, 2026-11-19).
- *Nowsze karty Intela:* na Alder Lake P, Raptor Lake i Meteor / Arrow Lake i915 zleca pracę tylko przez
  GuC — bez pliku GuC w `jadro/oprogramowanie-kart.txt` karta jest „zawieszona” od startu (obraz działa, rysowanie nie);
  Mesa na Meteor / Arrow Lake dodaje do każdego bufora rozszerzenie `SET_PAT` (pośrednik je przyjmuje); pliki sysfs samej
  karty z dwiema częściami (gt0, gt1) dają min / max obu — czytaj `gt/gt0/`. Tabela generacji: `docs/komponenty/jadro.md`.
- *GRUB i grubenv:* zmienne w `menuentry` widać tylko po `export`; funkcje GRUB-a (`function`) działają pod
  Secure Boot z gcdx64 Ubuntu; nowa zmienna grubenv = wiersz w tabeli `ZMIENNE` (`k1_uklad.c`) i w `host-test_uklad`
  (`grub-editenv`); testy, które sprawdzają grubenv tekstem, widzą też `k1_licznik=` `k1_tryb=`. W teście QEMU start
  „nieudany” = maszyna bez karty graficznej (`--vga none`): z KVM obraz zdążał przed `quit`, nawet
  wysłanym przy pierwszym wierszu initramfs (CI 393, 395) — nie wyłączaj „na czas”, odbierz możliwość.
- *Ekran awarii w QEMU:* `DRM_PANIC` rysuje tylko na obrazie, który sterownik już wyświetla — `bochs`
  (SeaBIOS, `-vga std`) przed ekranem K1 nie ma ustawionego trybu i panika w initramfs zostawia tekst SeaBIOS-u; test
  idzie przez UEFI z `-vga virtio` (obraz z firmware, simpledrm): `uruchom-qemu.sh --uefi --vga virtio` (bez `--iso`).
  Wiersze initramfs i init nie trafiają do logu w pamięci (`logi.c` zaczyna od nadzorcy) — raport ich nie ma. Plik wyniku
  testu nie może pasować do `rm -f $TESTY/<przedrostek>-*` samego skryptu.
- *Zgoda USB w QEMU:* QEMU kieruje `mouse_move` do **najnowszej** myszy — tej, która czeka na zgodę, więc
  „Pozwól” trzeba kliknąć starą: `mouse_set` z numerem z `info mice` (`q.monitor_tekst`, `test-m5.sh`); klawisze `sendkey`
  idą do najnowszej klawiatury (test negatywny „Nie pozwalaj” z tego korzysta). Kopia testowa (konsola na porcie szeregowym)
  nie pokazuje „Ustaw hasło” — tylko z dyskiem-znakiem „k1-test-haslo” (`test-m5`); obraz wydania — zawsze (`test-wydanie`).
- *Ctrl+Alt+Del w QEMU:* `monitor("sendkey ctrl-alt-delete")` — ekran daje go powłoce (ekran
  zabezpieczeń, log „Ctrl+Alt+Del: do powłoki”); jego wiersze i pola testy biorą z logu gui „ekran zabezpieczeń: …”, Esc
  zamyka (z formularza — dwa razy). Hasło K1 ustawiają testy tylko tam (Ustawienia → Hasło to sam stan). `test-m4`
  w kontenerze bez KVM: żadnych innych wywołań w trakcie — kontener stoi między nimi, maszyna „gubi” kliknięcia.
- *TPM w QEMU:* swtpm (`swtpm socket --tpm2 --tpmstate dir=… --ctrl type=unixio,path=…`) + `-tpmdev
  emulator` + `-device tpm-tis` — ACPI `MSFT0101`, jądro bez PNP go widzi; numer seryjny dysku virtio ma najwyżej 20 znaków
  („k1-test-tpm-generacja” obcięte pasowało do „k1-test-tpm” — znaki krótkie). `jadro/k1-odrzucone.txt` zmienia tylko
  człowiek — opcję „domyślnie tak”, której nie chcesz, wyłącz wprost we fragmencie (`# CONFIG_X is not set` z komentarzem).
- *Skala interfejsu:* odstępy liter w każdej skali to odstępy 100 % razy skala (`narzedzia/czcionki.c`) — z odstępami
  zaokrąglanymi osobno tekst przy 150 % był do 7 % szerszy i „Przeglądarka” nie mieściła się pod ikoną; element ekranu
  w skali rysuje się na kopii pikseli sceny — nie poszerzaj obszaru uszkodzenia „na zapas”, bo odsłoni stare piksele;
  menu pokazane przed pierwszą klatką z nową listą (`POKAZ` przed `RAMKA`) pokazywało przez klatkę poprzednią listę, a test
  w skali w nią klikał; okna stawiane według pasków 100 % chowały dół pod dolnym paskiem 150 % — obszar roboczy zawsze
  w skali (`rozmiar.c`). Panele powłoki rosną z kwadratem skali: ekran daje jej budżet pamięci powierzchni dla skali
  obowiązującej (`budzet_klienta`, `powierzchnie.c`), a gui przy nowej skali usuwa stare panele **przed** utworzeniem nowych —
  razem przekraczały limit (zmiana 125 % → 100 % z 1024 × 768). Funkcja, która na chwilę przestawia skalę procesu
  (`szer_tekstu`), oddaje tę, którą zastała, a nie 100 %: wołana w trakcie rysowania elementu ekranu kończyła mu skalę
  i reszta paska okna strefy wychodziła mniejsza od okna (0.28.5). Strefa próbna nie ma przycisku „Pliki”, więc jej zrzuty
  były dobre — ramkę sprawdza `test_pasek_strefy` na oknach wszystkich stref. Menu Start jest półprzezroczyste: zrzut wzorcowy menu
  bez okien za nim.
- *Czas lokalny:* `localtime_r`, `mktime`, `strftime` z musl czytają strefę z `/etc/localtime` (`open`) —
  w klatce to kod 159 (Ustawienia → Aktualizacje padały dopiero w widoku „Sprawdzono o …”); czas lokalny tylko
  `k1_czas_lokalny` (`src/wspolne/k1_czas.h`), pilnuje `sprawdz-czytelnosc` (punkt 12).
- *Strefa czasowa w strefach bez `tzdata`:* V8/ICU (Chromium, Electron, SpiderMonkey/Firefox) przy `TZ` w postaci reguły POSIX
  (`CET-1CEST,...`, `EST5EDT,...`, `IST-5:30`) wraca po cichu do UTC, ale rozpoznaje nazwy IANA (np. `America/Sao_Paulo`), bo ma
  własne dane stref; odwrotnie glibc (LibreOffice i zwykłe programy Linuksa) — bez `/usr/share/zoneinfo` działa tylko z zapisem
  POSIX `TZ`. Stąd każda pozycja `K1_MIASTA` trzyma oba napisy (`iana` i `posix`).
- *Jądro i procesy:* `/proc/cmdline` nie istnieje dla usług (`subset=pid`) — o nośniku czytaj z sysfs;
  `hidepid` daje ENOENT zamiast EACCES; rodzicem usług jest nadzorca, nie init; filtr seccomp działa od
  `execve`, więc obejmuje start musl; `RLIMIT_FSIZE` ogranicza też `ftruncate` memfd (SIGXFSZ = 25).
- *Kanały:* `SO_PASSCRED` ustawia się na końcu **odbiorcy** (`k1_kanal_utworz`: `pary[0]` dla sprawdzającego);
  pipe otwarty ponownie przez `/proc/<pid>/fd` nie jest pakietowy, a `O_DIRECT` przy open → EINVAL.
- *C i musl:* `ioctl(int, int, …)` — rzutuj numer żądania na `int`; `-Wformat-truncation` wymaga buforów na
  pełny `d_name`; `read_file` w testach zwraca 0 przy sukcesie.
- *Urządzenia:* `LO_FLAGS_AUTOCLEAR` odłącza loop przy zamknięciu ostatniego deskryptora — zamykaj po `mount`;
  usb-storage pokazuje dysk po ~1 s; na X230 pendrive potrafi zniknąć i wrócić (EHCI → xHCI) — K1-DANE
  szukamy też po starcie.
- *QEMU:* usuń stary log i gniazdo **przed** startem QEMU w tle; q35 ma wbudowany AHCI (`bus=ide.0`);
  `mouse_move`/`sendkey` idą do ostatnio aktywnego urządzenia (z USB — do USB); „przerwanie w trakcie” (monitor `quit` po
  wpisie w logu) w CI z KVM przychodzi za późno — zapis kończy się wcześniej; spowolnij dysk tego przebiegu
  (`throttling.bps-write`, test-m5f) i sprawdź, że przerwanie trafiło przed końcem; USB bez PS/2:
  `--maszyna ",i8042=off"`. **Wydajności nie widać w TCG** — emulator ignoruje typy pamięci (brak PAT dał na
  X230 zacinający się pulpit).
  Tak samo pendrive: przed „wyjęty w trakcie” `block_set_io_throttle` w monitorze (`test-pendrive-zapis`). W drugą stronę też:
  z KVM dwa utwory grają bez przerwy, więc nagranie mierz okno po oknie, a nie jako jeden dźwięk (`test-muzyka`).
  W TCG jądro potrafi stanąć w pierwszych sekundach z `Oops: int3` na zwykłej pięciobajtowej instrukcji pustej (np. w `set_next_task_fair`): jądro
  przepisuje wtedy swój kod w locie, a emulator drugiego procesora wykonuje jeszcze starą wersję. Z KVM tego nie ma — powtórz przebieg.
- *Udawane USB (`testy/qemu/k1usb.py`):* `usb-redir` na xHCI wymaga od drugiej strony trzech możliwości (`ep_info_max_packet_size`, `64bits_ids`,
  `32bits_bulk_length`), a pierwsze „hello” idzie jeszcze z krótkim nagłówkiem. `usb-net` z QEMU ma dwa tryby i jądro bierze CDC, nie RNDIS — telefonu z
  Androidem nie zastąpi.
- *GRUB i ekran startowy:* `background_image` rysuje się po wypisaniu czegoś (`echo ""`); `set color_normal=
  black/black` **po** `terminal_output gfxterm`; `quiet` wycisza „EFI stub”; w QEMU fazę GRUB-a widać na
  zrzutach dopiero z `sleep` w kopii `grub.cfg` (`mcopy -i obraz@@1M`).
- *Robot i numery wersji (ADR 0047, S19, S33):* robot i człowiek mogą podbić `VERSION` do tego samego numeru — git
  połączy dwie takie same zmiany bez konfliktu, a CHANGELOG dostanie dwa wpisy; dlatego obie strony sprawdzają `VERSION`
  na `main` tuż przed scaleniem. `k1.yml` na `main` nie anuluje trwającej budowy (kolejka) i taguje tylko `VERSION`, który
  `main` wciąż ma. Zdarzenia `GITHUB_TOKEN` nie uruchamiają workflow — robot woła `k1.yml` przez `workflow_dispatch`.
- *CI i testy naraz (decyzja właściciela 2026-11-22 — na stałe):* `testy.sh` puszcza testy QEMU po tyle naraz, ile
  procesorów (najdłuższe pierwsze), nigdy wszystkie naraz — inaczej runner (4 procesory, 16 GB) dławi się: strefy w środku
  nie zdążają (losowe „D2”, awarie jądra gościa w `test-most`, Kons-OS#159, Kons-OS#208), a runner pada bez logów (kod 143, brak
  artefaktu, API: 404). Każde czekanie skryptu na linię gościa kończy też koniec jego maszyny (`albo_koniec` w
  `test-most.sh`) — po awarii gościa test ma paść od razu, a nie czekać do limitu kroku. Program testowy patrzy na krótko
  żyjące strefy co 50 ms, nie co kilka sekund.
- *Serwer testu gubi UDP:* seria datagramów większa niż domyślny bufor gniazda (212 992 B; datagram 900 B zajmuje w nim 2304 B) ginie
  od końca, gdy serwer testu przez chwilę nie dostaje procesora: w `test-most` brakowało wtedy zawsze ostatniego przepływu, a liczniki
  strefy były bez strat. Serwer ustawia większy bufor (`SerwerUDP`), a ile zgubiło jądro, mówi ostatnia kolumna `/proc/net/udp`.
- *Okna dialogowe w strefie:* okno wyboru pliku GTK („Zapisz obraz jako…”) ma ok. 1124×859 px — więcej niż okno
  sesji na laptopie (1366×768: ok. 640 px); kompozytor strefy daje dialogowi większemu niż ekran `configure` z rozmiarem
  ekranu i nie stawia go ponad górną krawędzią. Stanowisko z ekranem laptopa: `K1_EKRAN=1366x640 scripts/stanowisko.sh …`.
- *Obraz strefy bez skryptów pakietów:* `zbuduj-strefe.sh` rozpakowuje pakiety bez ich skryptów — to, co robią
  wyzwalacze Debiana (spis typów plików, `loaders.cache`, `gschemas.compiled`), robimy sami programem z pakietu. Brak
  `gschemas.compiled` kończył Firefoksa („GLib-GIO-ERROR: No GSettings schemas”) przy pierwszym oknie wyboru pliku
  („Zapisz obraz jako…”), a za nim strefę; GSettings w strefie bez D-Bus: Firefox `keyfile` (plik w domu sesji), aplikacje `memory`. Scenariusz `menu.py`.
- *GTK i schemat `org.gnome.desktop.interface`:* gdy taki schemat jest, GTK czyta z niego także `text-scaling-factor` — schemat z samym
  `gtk-theme` kończy Firefoksa przy starcie („Settings schema … does not contain a key”). Nasz mały schemat ma oba klucze
  (`strefy/przegladarka/k1-motyw.gschema.xml`) i widzi go tylko Firefox (`GSETTINGS_SCHEMA_DIR`): w obrazie bazowym kończył Discorda
  zaraz po starcie, bo Chromium czyta z niego `toolkit-accessibility`. Wykryło to stanowisko z prawdziwym Discordem.
- *Discord po aktualizacji to inny proces:* stara wersja uruchamia nową odłączoną (`setsid`, bez argumentów) i kończy się kodem 0, a
  zmiany modułów i ustawień idą przez `--type=relauncher` Electrona. Dla pętli sesji wyglądało to jak koniec programu, więc K1 zamykał
  sesję w chwili, gdy nowa wersja startowała (#168). Widać to tylko z wersją starszą niż najnowsza: świeża instalacja nic nie aktualizuje.
- *„Update failed — retrying in … sec” w Discordzie:* ten sam napis znaczy brak miejsca na dysku sesji i brak sieci. Powód stoi w
  `~/.config/discord/logs/Discord_updater_rCURRENT.log` („StorageFull” albo „error decoding response body”). Aktualizacja kładzie całą nową
  wersję (564 MiB) obok starej: przy 600 MiB wolnego przechodzi, przy 400 MiB nie (#191, ADR 0131). Na stanowisku starszą wersję daje własny
  pośrednik, który na pytanie `updates.discord.com/distributions/app/manifests/latest` odpowiada manifestem z paczek starszej wersji.
- *Zagnieżdżona emulacja (strefa w QEMU bez KVM) gubi się w przerwaniach:* emulator dostarcza czasem gościowi przerwanie zegara przy
  wyłączonych przerwaniach. Gdy trafi to w `update_vsyscall`, jądro strefy kręci się w `ktime_get` bez końca: strefa stoi, licznik
  „gość — brak”. Prawdziwy procesor tak nie robi; w logu nie ma błędu, pomaga nowy przebieg.
- *„Adwaita-dark” nie jest wbudowana w GTK 3 Debiana:* wbudowana jest „Adwaita” z ciemnym wariantem, a nazwa motywu szuka katalogu
  w `usr/share/themes`. Dlatego warstwa przeglądarki ma własny plik, który tylko włącza ciemny arkusz z samego GTK
  (`strefy/przegladarka/adwaita-dark.css`). Bez niego nazwa dochodzi do Firefoksa, a okno zostaje jasne. Scenariusz `motyw.py`.
- *LibreOffice szuka swoich plików po `argv[0]`:* uruchomiony samą nazwą (`soffice.bin`) kończy się od razu sygnałem 6
  („DeploymentException”), choć ten sam plik z pełną ścieżką działa. Skrypt `soffice` z Debiana robi to za nas, a K1 nie ma powłoki. Stanowisko
  uruchamiało go pełną ścieżką i błędu nie pokazało: gdy program działa na stanowisku, a w strefie nie, najpierw porównaj sposób uruchomienia.
- *Dwa starty LibreOffice naraz:* drugi proces oddaje plik pierwszemu i kończy się, ale gdy pierwszy dopiero startuje, zostać może każdy
  z nich. Dlatego `gosc` podaje plik z K1 dopiero, gdy program ma okno (`apl_pliki_za_ms`); wcześniej sesja kończyła się z kodem 0.
- *LibreOffice kończy pierwszy start kodem 81* („uruchom mnie jeszcze raz”, założył profil) — to nie awaria. Zanim to zrobi, pokazuje ekran
  ładowania, a pliku z argumentu jeszcze nie otwiera: drugi start musi dostać ten sam plik (tylko kod 79, po awarii, idzie bez niego).
  Stanowisko ma profil od pierwszego przebiegu i tego nie pokaże — sprawdzaj na nowym. Fokus po oknie startowym oddaje mu moduł K1
  (`src/strefa/modul/fokus.c`): bez tego pierwsze klawisze przepadają.
- *Bezczynna strefa w emulacji zasypia na dobre:* gubi przerwanie swojego zegara i nic jej już nie budzi (procesor gościa stoi
  w `kvm_vcpu_block`). Program próbny w strefie czeka więc na zdarzenia od K1, nie na `sleep`, a skrypt na końcu porusza kursorem nad jej
  oknem — każde zdarzenie z zewnątrz ją budzi (`test-powiadomienia`).
- *Dwie maszyny stref naraz w emulacji* (np. LibreOffice i strefa, która pyta o katalog Sklepu) stają na wiele minut. Kolejne przebiegi
  `test-libreoffice.sh` z `K1_LIBREOFFICE_DYSK` idą więc bez Sklepu i bez sieci. Obraz w `build/wynik` musi być skończony, zanim ruszy QEMU:
  złapany w połowie budowy daje „obraz strefy … jest zmieniony albo uszkodzony”.
- *Komunikaty programu ze strefy* nie trafiają do logu K1 (niezmiennik 8), widać tylko „zakończony sygnałem N”. Do szukania błędu: w kopii
  roboczej (nigdy w commicie) `konsola.c` wypisuje każdy wiersz gościa, a powód stoi zaraz przed `fatal signal`.
- *Strefa stoi na pierwszych wierszach konsoli, a cała maszyna zużywa 100 % procesora* (kontener bez KVM, `test-strefa`, mniej więcej co któryś
  przebieg): gość kręci się w `__send_to_port` z wyłączonymi przerwaniami i czeka, aż VMM odbierze wiersz, a K1 nie dostaje procesora, bo QEMU nie
  podaje mu przerwania zegara. Sprawdzenie w monitorze: `info registers` (stały `RIP` w jądrze strefy) i `info lapic` (`IRR 236` czeka, `PPR` niżej).
  To błąd emulacji, nie K1: przebieg powtórz bez innych maszyn obok; z KVM (CI, sprzęt) przerwanie zawsze wyrywa gościa.
- *Duże pobranie w strefie w emulacji zagnieżdżonej* (kontener bez KVM, ok. 150 MB pełną prędkością serwera testowego) potrafi skończyć strefę
  „potrójnym błędem” albo po cichu zgasić całą maszynę QEMU (`-no-reboot`). Na KVM tego nie ma. Test nie czeka wtedy do końca limitu: `Straz`
  (`testy/qemu/k1start.py`) widzi po kilku sekundach, że nikt nie słucha na gnieździe monitora, i pisze
  `[uwaga] proces QEMU zniknął` — to maszyna, nie K1; powtórz ten test. `test-libreoffice.sh` zwalnia
  serwer, a dysk z gotową instalacją można podać w `K1_LIBREOFFICE_DYSK`.
- *Dwa procesory w QEMU w emulacji i maszyna strefy w środku:* co jakiś czas jeden z nich staje na dobre, a z nim cały K1.
  Testy ze strefą bez KVM (`uruchom-qemu.sh --emulacja`) dają więc maszynie jeden procesor; z KVM zostają dwa.
- *Więcej plików producentów w jądrze = mniej pamięci w maszynie testowej:* leżą w jądrze przez cały czas, a `test-strefa` potrzebuje
  górnej granicy sesji ponad jej pamięcią na start („granica 128 MiB” w logu = maszyna za mała). Po dodaniu plików maszyna w `test-strefa`,
  `test-skala` i `test-siec` dostaje tyle MiB więcej, o ile urosło jądro (linia `Memory:` w logu), a `test-strefa` puszcza się od nowa.
- *Próbna mysz Bluetooth rusza wskaźnikiem po każdym połączeniu* (`t_bt_le.c`): test klika dopiero po „koniec ruchu” w logu.
- *Pamięć kontenera (16 GB):* maszyna z `test-pendrive.sh` ma 8 GB (zdjęcie 48 Mpx) i razem z testem strefy potrafi zostać zabita
  („Killed process … qemu-system”), a skrypt czeka wtedy do końca limitu. Taki test puszcza się osobno.
- *`tar` w kontenerze Claude Code* zapisuje dowiązania, które wychodzą poza rozpakowywany katalog, jako zwykłe pliki (np. ustawienia
  czcionek w obrazie stref, `syspref` Firefoksa). Obraz zbudowany w kontenerze może więc mieć inne czcionki niż ten z CI, a Firefox
  z niego nie czyta ustawień K1.
- *Serwery plików kart odmawiają:* git.kernel.org odpowiada 403, a gitlab.com 429 z czekaniem na `Retry-After` — `curl --retry`
  stoi wtedy po cichu kilka minut na każdym pliku. Budowa od zera wygląda na zawieszoną po „pliki kart z zapasu”. Pliki są te same
  (sumy w tabeli), więc wystarczy skopiować `build/pobrane/pliki-kart` z innej budowy; bez niej skrypt sam bierze całe wydanie
  linux-firmware (kilkaset MB).
- *Przeglądarka w CI:* test z prawdziwym Firefoksem w strefie (CI z KVM) przez wiele dni padał na
  zachowaniu Firefoksa (Enter bez skutku, lista podpowiedzi niewidoczna, limity czasu), którego na sprzęcie nie było —
  go nie ma (decyzja właściciela 2026-11-17). Firefox w strefie ocenia sieć po kartach systemu (strefa ich nie
  ma) — `network.manage-offline-status` wyłączone w `strefy/przegladarka/k1.js`. Pełny Firefox w emulacji zagnieżdżonej
  (kontener bez KVM) nie rysuje okna — do szukania błędów: stanowisko (`scripts/stanowisko.sh`), obraz strefy wprost
  w QEMU z jednorazowym przekaźnikiem albo sonda zamiast Firefoksa w K1 (tak znaleziono zamykanie fd 0 w VMM).
- *Program z oknem rusza przed ustawieniami:* ekran wita go rozmiarem (`WITAJ`), a ustawienia śle po nim jedno po drugim. Na
  obciążonym komputerze program potrafi zdążyć między nimi — zaczyna po polsku i w jasnym motywie, a właściwy język przychodzi
  chwilę później jako „zmiana” (tak `test-powitanie` klikał w kartę, która jeszcze wjeżdżała). `k1_klient_start` kończy się
  dopiero na ostatnim ustawieniu (`K1_UST_MAKS`) i zostawia resztę komunikatów pętli programu; pilnuje `test_klient_start`.
- *Wiersz, którego nie ma w logu, choć program go wypisał:* nadzorca ogranicza log każdej usługi (`LOG_NARAZ`, `LOG_NA_SEKUNDE`).
  Z KVM strefa startuje w 0,3 s i wypisuje ok. 50 wierszy, a naraz mieściło się 40: raz wypadł ten, na który czekał `test-sklep`
  (CI, 2026-12-23), i test stał 5 minut przy działającym programie. Pod niezaliczonym
  sprawdzeniem harness pisze `[uwaga]` z liczbą pominiętych wierszy i nazwą usługi.
- *Kursor nie dochodzi do celu na wolnej maszynie:* kolejka myszy PS/2 w QEMU mieści cztery ruchy, a reszta długiej drogi
  czeka na następne zdarzenie. Test poprawiał wtedy kurs od miejsca, z którego kursor dopiero ruszał, i po pięciu próbach
  klikał obok („kursor nie dotarł do …”). `Maszyna.idz` wypycha resztę ruchem o zero (`mouse_move 0 0`); testy bez KVM idą
  przez to kilka razy szybciej.
- *Jądro K1 staje w 0,7 s startu* na „PCI: Using ACPI for IRQ routing” (CI z KVM, `neg-zly-skrot`, 2026-12-23): raz, bez śladu
  w logu, zanim ruszy initramfs. 66 takich samych startów w emulacji i poprzednie przebiegi CI były dobre, przyczyna jest
  nieznana. `test-m1` startuje wtedy scenariusz drugi raz z `[uwaga]` i zostawia dowody: `<nazwa>.stoi.log` i stan procesorów
  `<nazwa>.stoi.log.stan` (`testy/qemu/k1start.py`). Druga taka uwaga w CI to nie przypadek: szukaj przyczyny w tych plikach.
- *Firefox mówi „umiem”, a nie umie:* póki proces dekoderów nie ruszył, `MediaSource.isTypeSupported` odpowiada „tak” na wszystko.
  Strona wybiera wtedy dźwięk AAC, a błąd przychodzi dopiero przy odtwarzaniu (#179). W teście pytaj po chwili i sprawdzaj, czy
  naprawdę gra (`testy/stanowisko/na_zywo.py`).
- *Kliknięcie obok „Start”:* pasek środkuje się, gdy dochodzi na niego okno, więc miejsce odczytane przed ruchem kursora bywa stare
  (`test-jezyk`, 28 px obok). `klik_w` sprawdza je po dojściu kursora; dlatego klika się `klik_w("Pasek", "Start")`, a nie
  `klik(*srodek(czekaj_na_element(…)))`.
- *Test zielony, choć nic nie kliknął:* sprawdzenie „kliknięcie nic nie zmienia” przechodzi także wtedy, gdy kliknięcia nie było
  (`test-m4`, wyciszony przełącznik „Szybka grafika”). Dlatego `klik_w` bez elementu to niezaliczone sprawdzenie, a wyciszony element
  klika się jawnie (`wyciszony=True`); przy własnym `cisza(…)` sprawdź najpierw, że to, co miało się nie udać, naprawdę zaszło.
- *Chromium mówi „brak internetu”, choć sieć działa:* w strefie jest sama pętla zwrotna, a `navigator.onLine` wynika z listy kart, nie z połączeń (Spotify:
  `accounts:4`). Pomaga karta z adresem, nawet bez trasy (`gosc/karta.c`). Stanowisko pokazuje to tylko z siecią jak w strefie, a nie z siecią
  kontenera (`K1_SIEC`, `docs/TESTY.md`).
- *Okno Firefoksa się nie pokazuje, w logu kompozytora „za dużo klientów”:* każdy proces Firefoksa i Chromium jest osobnym klientem Waylanda
  (`KLIENCI_MAKS`, `kompozytor.h`). Odrzucony proces kończy się bez słowa o Waylandzie.
- *Nowy program strefy, a Sklep się nie buduje:* workflow „Store apps” nie robi pełnego `make`, tylko
  `make programy-strefy`. Wszystko, co `scripts/zbuduj-strefe.sh` bierze z budowy, stoi w `PROGRAMY_STREFY` (`Makefile`);
  bez tego wydanie K1 jest dobre, a katalog Sklepu zostaje stary (tak nie wszedł LibreOffice przy 0.28.5). Pilnuje
  `test_aplikacje_sklepu.sh`.
- *Spotify zapomina logowanie po zamknięciu:* Spotify szyfruje zapisane dane logowania (`autologin` w `prefs` i plik `dbrts`)
  kluczem wyliczonym z `/etc/machine-id`. Nowy `machine-id` przy każdym starcie sprawiał, że po ponownym otwarciu nie umiał ich
  odszyfrować i wracał do ekranu logowania. Sesja pamiętająca trzyma własny losowy `machine-id` na swoim dysku (`gosc/id_maszyny.c`,
  `/home/.k1-machine-id`), więc każda strefa ma osobny i stały, a wyczyszczenie jej danych daje nowy.
- *Jądro odmawia wyzwalacza PSI („Invalid argument”):* okno krótsze niż 2 s wolno założyć tylko procesowi z `CAP_SYS_RESOURCE`. Nadzorca
  po zamknięciu klatki już go nie ma — dlatego `nacisk_start()` jest przed `klatka_nadzorcy()`. W 0.33.6 odmowa była tylko wierszem w
  logu i nikt jej nie zauważył; teraz `t_nacisk` sprawdza, że alarm naprawdę przychodzi. Tak samo limity: podnieść twardy `RLIMIT_*` ponad odziedziczony może tylko
  proces z tym prawem („setrlimit: Operation not permitted”, strefa nie wstaje) — robi to `klatka_nadzorcy()`, zanim je odda.
- *Klik w nowe okienko pulpitu nic nie robi:* gui nie przyjmuje kliknięć przez pierwsze 0,4 s od pokazania okienka (żeby nikt nie zgodził się
  przypadkiem). Test czeka na element opisu i klika dopiero potem.
- *„Drive 'd2' is already in use” przy podłączaniu pendrive'a w teście:* QEMU puszcza plik dysku chwilę po `device_del`. Następne podłączenie
  czeka na zdarzenie `DEVICE_DELETED`, a nie na samą odpowiedź polecenia.
- *Dwa goście naraz zajmują cały komputer, choć ich programy są małe:* jądro strefy trzyma w wolnej pamięci każdy przeczytany plik. Ile gość ma
  widzieć, mówi przydział (`pamiec.md`), nie sama górna granica.
