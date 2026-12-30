# 0134. Modularność jądra i obraz sterowników

- Status: Przyjęty; wdrożony w 0.33.0 (Beta) i 0.33.2 (Główna)
- Data: 2026-12-29
- Dotyczy: ADR 0003 (jądro i konfiguracja), ADR 0004 (układ plików), ADR 0021 (dm-verity i A/B), ADR 0050 (obrazy w miejscu A/B),
  ADR 0090 (gałąź Beta, Z1 — brak drzwi w jedną stronę), ADR 0112 (klatka nadzorcy); SPEC §5, §10; RYZYKA R125; zgłoszenie #209

## Kontekst
Od ADR 0003 jądro K1 nie miało modułów (`CONFIG_MODULES=n`): każdy sterownik karty graficznej, Wi-Fi, Bluetooth, dźwięku,
gładzika I2C i laptopa oraz wszystkie pliki od producentów (`CONFIG_EXTRA_FIRMWARE`) były wbudowane na stałe w `k1.efi`.
W wersji 0.32.13 same pliki producentów zajmowały ok. 151 MiB nieskompresowanej pamięci jądra (w tym ok. 62 MiB dla kart AMD,
23 MiB dla Bluetooth, reszta dla Wi-Fi i kart Intela), a `k1.efi` urósł do ok. 62 MiB. Na każdym komputerze — także na maszynie
z jedną kartą Intela i bez Radeona — cały ten kod i pliki leżały w pamięci RAM aż do wyłączenia komputera, a dodawanie kolejnych
sterowników z drogi zgodności ze sprzętem (ADR 0129, 0130) pogłębiało ten problem.

Właściciel zaakceptował (2026-12-29, zgłoszenie #209) przejście w jednym wydaniu (0.33.0 Beta) na podpisane moduły jądra i
wydzielony obraz sterowników, z obsługą urządzeń podłączanych po starcie (hotplug), z zachowaniem wszystkich niezmienników
bezpieczeństwa K1 i bez drzwi w jedną stronę przy przejściu z 0.32.

## Decyzja
1. **Podział sterowników na wbudowane (`=y`) i moduły (`=m`):**
   - W jądrze (`k1.efi`) zostaje tylko to, bez czego K1 nie wstanie, nie odczyta obrazu z dysku ani nie otworzy ekranu awarii i
     trybu ratunkowego: jądro, wzmocnienia i LSM, IOMMU, TPM 2.0, dm-verity, SquashFS, loop, IPv4, kryptografia jądra (w całości
     `=y`, żeby uniknąć `request_module`), sterowniki dysków i USB (AHCI, ATA_PIIX, PATA_ATIIXP, NVMe, VMD, SD/eMMC/SDHCI, xHCI,
     EHCI, OHCI, UHCI, `usb-storage`, `virtio-blk`), podstawowy obraz i wejście (`DRM`, `DRM_PANIC`, `simpledrm`, `bochs`,
     `vmwgfx`, `evdev`, `i8042`/`atkbd`/`psmouse`, `usbhid`, `hid-generic`, ACPI zasilania i przycisków), cztery karty sieciowe i
     AC'97 dla maszyn wirtualnych uruchamianych z płyty ISO (`e1000`, `pcnet32`, `virtio-net`, `vmxnet3`, `snd_intel8x0`) oraz
     mikrokod procesorów (`intel-ucode/*`, `amd-ucode/*` — wczytywany przed montowaniem dysku).
   - Jako podpisane moduły (`.ko`) budowane są sterowniki sprzętu konkretnych komputerów: karty graficzne (`i915`, `amdgpu`),
     cały stos i sterowniki Wi-Fi (`cfg80211`, `mac80211` i karty PCIe/USB), Bluetooth (`bluetooth`, `btusb`, `btintel_pcie`),
     przewodowe karty sieciowe PCI (poza czterema z maszyn wirtualnych) i przejściówki USB–Ethernet / RNDIS, dźwięk HD Audio
     (`snd_hda_intel`, kodeki, HDMI) i AMD ACP (`snd_soc`), gładziki I2C i specjalne HID (`i2c-hid`, `hid-multitouch`,
     `hid-asus`, `hid-apple`, `hid-magicmouse`, `bcm5974`, `i2c-designware`, `intel-lpss`, sterowniki `pinctrl`), sterowniki
     platform laptopów (ThinkPad, IdeaPad, ASUS, Dell, HP, Acer, MSI, Samsung, Huawei, LG, Fujitsu, Sony, EeePC, Xiaomi, Redmi,
     Intel HID/VBTN, NVIDIA WMI backlight, Apple gmux), `amd_pmc`, `intel_pmc_core`, `intel_rapl`, `usb4`, czytniki kart USB
     (`rtsx_usb`) oraz wirtualizacja (`kvm`, `kvm-intel`, `kvm-amd`).
   - Wszystkie pliki producentów poza mikrokodem procesorów (karty graficzne, Wi-Fi, Bluetooth, karty sieciowe oraz podpisana baza
     przepisów radiowych `regulatory.db` i `regulatory.db.p7s`) opuszczają `CONFIG_EXTRA_FIRMWARE` i trafiają do katalogu
     `firmware/` w obrazie sterowników. Jądro czyta je z `/rdzen/jadro/sterowniki/firmware` dzięki parametrowi linii poleceń
     `firmware_class.path=/rdzen/jadro/sterowniki/firmware` (bez katalogów `/lib/firmware` ani `/lib/modules` — SPEC §5 zostaje).
   - Włączone zostaje `CONFIG_FW_CACHE=y`, żeby po wybudzeniu ze snu (S3 / S0ix) jądro miało w pamięci kopie plików potrzebnych
     aktywnym kartom, zanim obudzi się dysk albo pendrive.
2. **Podpisy modułów i wzmocnienia jądra:**
   - W jądrze włączone są: `CONFIG_MODULES=y`, `CONFIG_MODULE_SIG=y`, `CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_SIG_SHA512=y`,
     `CONFIG_STRICT_MODULE_RWX=y`. Wyłączone zostają: `CONFIG_MODULE_UNLOAD=n` (`delete_module` nadal zwraca `ENOSYS`),
     `CONFIG_MODULE_FORCE_LOAD=n`, `CONFIG_MODVERSIONS=n` oraz `CONFIG_MODULE_SIG_ALL=n` (`CONFIG_MODULE_SIG_KEY=""`).
   - Klucz podpisywania modułów (RSA-2048 + samopodpisany certyfikat X.509) jest wyprowadzany deterministycznie z sekretu
     `K1_KLUCZ_PODPISU` (w budowach bez sekretu — z publicznego klucza deweloperskiego) z osobną etykietą dziedziny
     (`narzedzia/klucz_modulow.py`), podobnie jak klucz Secure Boot (ADR 0022). Certyfikat publiczny trafia do jądra przez
     `CONFIG_SYSTEM_TRUSTED_KEYS` (jedyny zaufany klucz w `.builtin_trusted_keys`, bez `SECONDARY_TRUSTED_KEYRING`). Kopie
     modułów podpisuje `scripts/sign-file sha512` (CMS bez atrybutów i czasu — bit w bit powtarzalnie), po czym klucz prywatny
     jest natychmiast usuwany i nigdy nie trafia do pamięci podręcznej CI (`build/jadro-obj`).
   - Nadal `CONFIG_STATIC_USERMODEHELPER=y` ze ścieżką `""`: jądro nie uruchamia żadnego `modprobe` ani pomocników. Moduły
     ładuje wyłącznie nasz izolowany proces `/rdzen/system/ladowacz` przez `finit_module(fd, uargs, 0)` (nigdy `init_module`).
3. **Obraz `sterowniki.img` w miejscu A/B (bez drzwi w jedną stronę):**
   - Podpisane moduły `.ko`, binarny indeks `indeks.bin` (format `K1M1`, generowany przy budowie przez `narzedzia/indeks_modulow.py`
     z zależnościami, zależnościami miękkimi `pre:`/`post:` i wzorcami `modalias`) oraz `firmware/` tworzą obraz SquashFS-ZSTD
     z dołączonym drzewem skrótów dm-verity (`build/wynik/sterowniki.img`).
   - Obraz leży w miejscu A/B partycji `K1-EFI` wprost przed obrazami stref:
     `[ slot.fat ] [ sterowniki.img ] [ strefa-baza.img ] [ strefa-przegladarka.img ]`.
   - Jego główny skrót SHA-256 i przesunięcie od końca miejsca (`za = rozmiar(strefa-baza.img) + rozmiar(strefa-przegladarka.img)`)
     zapisane są w rdzeniu (`/rdzen/jadro/sterowniki.skrot`, w tym samym formacie co skróty stref — ADR 0050). Układ partycji
     `K1-EFI` (`K1U1`), `grubenv`, format manifestu, paczka aktualizacji `.k1a` i skarbiec `K1-DANE` nie zmieniają się wcale.
     Oznacza to pełną zgodność z ADR 0090 (Z1): aktualizację z 0.32 oraz ewentualny powrót do 0.32 bez żadnych zmian na dysku.
   - Moduły testowe (`mac80211_hwsim.ko`, `hci_vhci.ko`) budowane są tylko w jądrze testów (`jadro/k1-zamkniete.config` nadal je
     wyłącza w `k1.efi`) i trafiają wyłącznie do obrazu testowego `sterowniki-test.img`, nigdy do wydaniowego `sterowniki.img`.
4. **Izolowany proces `ladowacz` (klatka nadzorcy z ADR 0112 nienaruszona):**
   - Nadzorca nadal nie ma `CAP_SYS_MODULE`, `mount` ani `finit_module` — jego klatka i lista wywołań (ADR 0112) nie dostają
     żadnych nowych uprawnień.
   - Przed zamknięciem własnej klatki (`klatka_nadzorcy`) nadzorca uruchamia potomka `/rdzen/system/ladowacz` (grupa `ladowacz`,
     limit pamięci 128 MiB, `pids.max=1`, `PR_SET_PDEATHSIG=SIGKILL`, kanał `SOCK_SEQPACKET` z `SO_PASSCRED`).
   - W trybie ratunkowym, przy starcie z obrazu ISO bez `sterowniki.img` albo przy uszkodzonym obrazie nadzorca zamyka kanał;
     `ladowacz` przed wyjściem nieodwracalnie blokuje ładowanie modułów (`kernel.modules_disabled=1` przez prywatne montowanie
     `proc`) i kończy się czysto, a system działa wyłącznie na sterownikach wbudowanych.
   - W zwykłym starcie nadzorca znajduje `sterowniki.img` przez zwiadowcę (ADR 0122; preferując nośnik, z którego nastąpił start),
     zakłada dm-verity `k1-sterowniki` i przekazuje `ladowacz`-owi deskryptor urządzenia blokowego (`K1_KOM_LAD_ZAMONTUJ`).
     `ladowacz` sprawdza zgodność deskryptora z węzłem `/rdzen/jadro/dev/dm-N`, montuje obraz tylko do odczytu
     (`MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC`) w pustym katalogu `/rdzen/jadro/sterowniki`, zamyka deskryptor (nadzorca
     natychmiast odłącza odwzorowanie dm-verity z opóźnionym usunięciem) i natychmiast zamyka własną klatkę:
     - stały UID/GID `116` (`K1_UID_LADOWACZ`) z jednym jedynym uprawnieniem `CAP_SYS_MODULE` (`SECBIT_NOROOT` i pozostałe bity
       zablokowane, wszystkie inne capabilities zdjęte z `CapBnd`), `PR_SET_DUMPABLE=0`, `PR_SET_NO_NEW_PRIVS=1`;
     - Landlock: wyłącznie odczyt w `/rdzen/jadro/sterowniki` (bez wykonania, bez zapisu, bez sieci i gniazd);
     - seccomp (`src/ladowacz/wywolania.h`, pilnowany przy budowie przez `scripts/sprawdz-wywolania.py`): baza bez `execve`,
       `openat` tylko do odczytu (bez `O_WRONLY`, `O_RDWR`, `O_CREAT`, `O_TRUNC`, `O_APPEND`) oraz `finit_module` wyłącznie
       z `flags == 0`.
   - Po zamknięciu klatki `ladowacz` czyta `indeks.bin` (parser `src/wspolne/k1_moduly.c`, sprawdzony testami i fuzzingiem) i na
     zlecenia nadzorcy (`K1_KOM_LAD_ALIAS`) dopasowuje `modalias` do wzorców w indeksie, ładując zależności, `pre:`/`post:`
     softdeps oraz pasujące moduły podpisane kluczem jądra.
5. **Wykrywanie sprzętu przy starcie i hotplug:**
   - Przed włączeniem planów zasilania i uruchomieniem usług (`ekran`, `wejscie`, `dzwiek`, `siec`, `bluetooth`, `gui`) nadzorca
     wykonuje wieloprzebiegowe skanowanie `/rdzen/jadro/sys/devices` (z priorytetem dla kart graficznych przed dźwiękiem HDA,
     odbierając zdarzenia `uevent` między przebiegami), aż kolejny przebieg nie załaduje żadnego nowego modułu. Dzięki temu
     kaskady magistral (np. `wmi`, `intel-lpss` → `i2c-designware` → `i2c-hid` → `hid-multitouch`, `pci-acp6x` → `acp6x-mach`)
     domykają się przed startem usług.
   - Po starcie, gdy ekran nie jest zablokowany i działa już pulpit (`!blokada_trwa() && etap_startu() == E_PULPIT`), nadzorca
     przekazuje `MODALIAS=` ze zdarzeń `uevent` (`ACTION=add`) do `ladowacz`-a, dzięki czemu karty Wi-Fi USB, przejściówki
     USB–Ethernet, tethering Android RNDIS, czytniki kart SD USB i gładziki USB działają od razu po podłączeniu. Podczas blokady
     ekranu oraz na ekranie hasła przy starcie i po wylogowaniu ładowanie modułów jest wstrzymane (jak w polityce urządzeń z
     ADR 0120) i wznawiane skanowaniem po odblokowaniu lub wejściu na pulpit.

## Czego to nie daje
- Podpisany moduł nie eliminuje błędów w samym sterowniku, jeśli sprzęt jest podłączony; ogranicza jednak powierzchnię ataku do
  sterowników sprzętu naprawdę obecnego w komputerze i uniemożliwia załadowanie kodu, którego nie podpisał klucz wydania K1.
- Nowe sterowniki spoza obecnej konfiguracji (np. `ath11k`, `xe`, `sof`, `radeon`) nadal wymagają osobnych decyzji i testów na
  sprzęcie — ale od tego wydania nie będą już powiększać `k1.efi` ani pamięci RAM komputerów, które tego sprzętu nie mają.

## Konsekwencje
- Pamięć RAM zajmowana przez jądro i rozmiar `k1.efi` spadają o ponad sto megabajtów (zależnie od liczby sterowników i plików
  producentów).
- Budowa jądra tworzy także moduły `.ko` i podpisuje ich kopie; cache CI (`build/jadro-obj`) nie zawiera klucza prywatnego.
- `scripts/sprawdz-wywolania.py` sprawdza odtąd trzy programy: `nadzorca`, `init` i `ladowacz`.
- Drzwi w jedną stronę: brak. Aktualizacja z 0.32 i powrót do 0.32 działają bez zmian w `K1-EFI` i `K1-DANE`.
