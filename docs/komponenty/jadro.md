# Komponent: jądro Linux (konfiguracja K1)

| | |
|---|---|
| **Status** | PRZETESTOWANE (0.1) — start w QEMU, testy `scripts/test-m1.sh` |
| **Wersja** | 7.3.5 — najnowsza linia stabilna, nie długoterminowa (`jadro/wersja.env`; od 0.10.5 krok 7, D14, T20 — wcześniej 6.18 LTS), decyzje: ADR 0003 |
| **Pliki** | `jadro/k1.config` (fragment Kconfig), `jadro/cmdline` (testy), `jadro/cmdline-wydanie` (`k1.efi`, 0.13.0), `jadro/klucze/`, `scripts/zbuduj-jadro.sh`, `scripts/zbuduj-sterowniki.sh`, `narzedzia/klucz_modulow.py`, `narzedzia/indeks_modulow.py` (moduły i `sterowniki.img`, ADR 0134); zamknięte jądro: `jadro/k1-zamkniete.config`, `scripts/zbuduj-k1efi.sh`, klucz Secure Boot: `narzedzia/klucz_sb.py` (ADR 0022) |

## Cel
Jedyny kod działający z pełnymi uprawnieniami sprzętowymi. Wspólna granica zaufania całego świata
natywnego (SPEC §3) — dlatego ma tylko to, czego K1 potrzebuje.

## Granica zaufania
Wszystko w przestrzeni użytkownika (także root) jest „po drugiej stronie”. Lockdown w trybie
confidentiality odcina roota od pamięci jądra (`/dev/mem`, kcore, modyfikacje jądra w locie).
Luka w jądrze = przejęcie całego świata natywnego; stąd minimalna konfiguracja i w przyszłości
osobne jądro dla przeglądarki (0.10, strefy).

## Wejścia i wyjścia
- Wejście: linia poleceń — testy (`jadro/cmdline`: `console=ttyS0 panic=-1 oops=panic k1.rdzen=/dev/vda
  video.brightness_switch_enabled=0 firmware_class.path=/rdzen/jadro/sterowniki/firmware`), wydanie (`jadro/cmdline-wydanie`, wbudowana w `k1.efi`:
  `console=ttynull 8250.nr_uarts=0 panic=60 oops=panic k1.rdzen=wbudowany video.brightness_switch_enabled=0 firmware_class.path=/rdzen/jadro/sterowniki/firmware`), initramfs, urządzenie blokowe
  z obrazem rdzenia, wywołania systemowe procesów.
- `video.brightness_switch_enabled=0` (0.23.0, ADR 0092; dla modułu `video.ko` parametr przekazuje `ladowacz`, ADR 0134): sterownik ACPI „video” przy klawiszach jasności tylko zgłasza klawisz
  (urządzenie wejścia „Video Bus”), sam jasności nie zmienia — zmienia ją ekran K1 (inaczej każdy klawisz zmieniałby jasność
  dwa razy, a późniejsza zmiana jądra nadpisywałaby wybór K1).
- Wyjście: konsola na porcie szeregowym `ttyS0` tylko w testach (`bzImage`, `k1-test.efi`); wydanie od 0.13.0 krok 4
  (ADR 0059) — `ttynull` (`NULL_TTY`: `/dev/console` jest, ale pisze donikąd) i żadnego portu (`8250.nr_uarts=0`, ADR 0119); ekran paniki (`DRM_PANIC`, niżej).
- `panic=-1` (testy) — po panic natychmiastowy restart (w QEMU z `-no-reboot` = koniec maszyny); `panic=60` (wydanie) —
  ekran paniki zostaje minutę, potem restart; `oops=panic` — każdy „oops” jądra kończy się panic (stan jądra po oopsie
  jest niepewny).

## Ekran paniki (0.13.0 krok 4, ADR 0059, R17)
`DRM_PANIC` z `DRM_PANIC_SCREEN="kmsg"`: panika rysuje ostatnie wiersze logu jądra na obrazie, który sterownik już
wyświetla (simpledrm z obrazem z firmware, i915, bochs i virtio — tylko gdy mają ustawiony obraz; vmwgfx nie ma tej
funkcji), w kolorach ciemnego motywu K1 (`DRM_PANIC_BACKGROUND_COLOR=0x262523`, `…FOREGROUND…=0xeeebe5`), czcionką jądra
8×16 (`FONT_8x16`, bez polskich liter). Błąd krytyczny startu K1 (`k1_awaria`, PID 1) czyści log jądra, wpisuje do niego
opis po polsku bez polskich liter i kończy PID 1 — więc ekran pokazuje tylko ten opis i wiersz paniki. Kod QR
(`DRM_PANIC_SCREEN_QR_CODE`) wymaga Rusta w jądrze — nie. NIEPEWNE: ekran na X230 i IdeaPadzie przed ekranem K1 (i915
przejmuje obraz BIOS-u) — lista „co sprawdzić”.

## Zabezpieczenia i odstępstwa od KSPP
Lista KSPP: `scripts/sprawdz-kspp.sh` (dane z kernel-hardening-checker v0.6.17.1). Wynik dla
7.3.5 (0.10.5 krok 7 — ten sam co dla 6.18.60 poza jedną nową nazwą, niżej) i powód każdej różnicy:

| Opcja wg KSPP | Dlaczego u nas inaczej |
|---|---|
| `STRICT_DEVMEM`, `IO_STRICT_DEVMEM` | nie dotyczy — `/dev/mem` w ogóle nie istnieje (`DEVMEM=n`) |
| `SYN_COOKIES` | brak TCP/IP do 0.9 |
| `DEFAULT_MMAP_MIN_ADDR=32768` | mamy 65536 (silniej) |
| `MODULES=n`, `MODULE_SIG_ALL=y` | K1 używa podpisanych modułów sterowników sprzętu (`MODULES=y`, `MODULE_SIG=y`, `MODULE_SIG_FORCE=y`, `MODULE_SIG_SHA512=y`, `STRICT_MODULE_RWX=y`, `MODULE_UNLOAD=n`, ADR 0134). `MODULE_SIG_ALL` jest wyłączone, żeby katalog budowy `build/jadro-obj` (pamięć podręczna CI) nigdy nie zawierał klucza prywatnego — `scripts/zbuduj-jadro.sh` podpisuje kopie `.ko` poza nim narzędziem `sign-file` z jądra i natychmiast usuwa klucz |
| `CFI_CLANG` (w 7.x `CFI`), `UBSAN_LOCAL_BOUNDS` | wymagają Clanga do budowy jądra (budujemy GCC; ADR 0002/0003); Clang 18 zabrałby `KSTACK_ERASE` i `LATENT_ENTROPY` — kCFI w audycie 0.16 (ADR 0069 pkt 5), najpierw `CFI_PERMISSIVE` na laptopach (ADR 0062) |
| `RANDSTRUCT_FULL`, `GCC_PLUGIN_RANDSTRUCT` | **nie** (ADR 0062): wydanie jest publiczne i powtarzalne — układ struktur zna każdy, kto ma `k1.efi` (z jawnego ziarna albo z samej binarki), a tajne ziarno zabrałoby sprawdzalną powtarzalność |
| `HW_RANDOM_TPM` | TPM — 0.13 |
| `INTEL_IOMMU_SVM` | wymaga dodatkowych podsystemów (SVA/PASID), niepotrzebnych K1 |
| `AMD_IOMMU_V2`, `DEBUG_CREDENTIALS`, `GCC_PLUGIN_STRUCTLEAK*`, `PAGE_POISONING_ZERO`, `PAGE_TABLE_ISOLATION`, `SLS`, `UBSAN_SANITIZE_ALL` | nazwy ze starszych wersji jądra; w 6.18 zastąpione (`MITIGATION_PAGE_TABLE_ISOLATION`, `MITIGATION_SLS`, `INIT_STACK_ALL_ZERO`, … — wszystkie włączone) albo usunięte |
| `ARM64_*`, `ARM_*`, `SHADOW_CALL_STACK`, `KASAN_HW_TAGS`, `HIGHMEM*`, `X86_PAE` | inne architektury / 32-bit |
| `RANDOM_KMALLOC_CACHES` | nazwa z 6.18; w 7.x ta sama ochrona to `KMALLOC_PARTITION_CACHES` z trybem `KMALLOC_PARTITION_RANDOM` — włączone (lista KSPP zna jeszcze starą nazwę) |

**Linia 7.3 (0.10.5 krok 7):** w 7.x na x86 nie ma już trybu bez wywłaszczania (`PREEMPT_NONE`) — domyślny jest tryb
„leniwy” (`PREEMPT_LAZY`), K1 bierze pełny (`PREEMPT`, „Wydajność” niżej); `PROC_SYSCTL` nazywa się `SYSCTL`; wybór TSX w allnoconfig to teraz „auto”,
więc fragment mówi wprost „off” (`X86_INTEL_TSX_MODE_OFF`). Nowe opcje „domyślnie tak”, których K1 nie chce, z powodem —
`jadro/k1-odrzucone.txt` i `jadro/strefa-odrzucone.txt` (koniec plików). Rozmiar: jądro K1 12 972 KiB (6.18: 12 625),
jądro stref 2 976 KiB (2 852), `k1.efi` 125 600 KiB (125 110) — w miejscu A/B 128 MiB zostaje ok. 5 MiB. (Od 0.10.9 krok 4 obraz przeglądarki jest poza
rdzeniem: `k1.efi` 18,2 MiB; od kroku 4b miejsce A/B ma 768 MiB, a jądro strefy nie ma XZ — obraz jest w zstd, ADR 0050.)

Pozostałe zalecenia KSPP dla x86_64 są spełnione (np. KASLR, `STACKPROTECTOR_STRONG`,
`HARDENED_USERCOPY`, `INIT_ON_ALLOC/FREE`, `LIST_HARDENED`, `KSTACK_ERASE`, `IOMMU_DEFAULT_DMA_STRICT`,
lockdown, Yama, brak `IA32_EMULATION`, `LEGACY_TIOCSTI`, `LDISC_AUTOLOAD`, `BINFMT_MISC`, `PROC_KCORE`…).

Wymuszone przez architekturę mimo naszego wyboru: `PERF_EVENTS` (x86 `select PERF_EVENTS`) —
`perf_event_paranoid=2`, a od 0.3 seccomp usług.

## Łatki K1 i mikrokod (ADR 0119)
- **Łatki** (`jadro/latki/`, nakłada `scripts/latki-jadra.sh` na oba jądra): strony z kodem łatki ITS tylko do odczytu (RYZYKA R126)
  i cisza zamiast TCP RST na zamkniętych portach (R67). Łatka, która nie pasuje do nowego jądra albo psuje jego budowę, jest pomijana,
  a robot zakłada Issue. Spis nałożonych: `build/wynik/latki-jadra.txt`; zasady: `jadro/latki/README.md`.
- **Mikrokod Intela** (`jadro/mikrokod-intela.txt`, wyjmuje `scripts/mikrokod-intela.sh` z pakietu Debiana): pliki `intel-ucode/…`
  wbudowane przez `EXTRA_FIRMWARE`, jądro wgrywa swój przed startem pierwszego programu i po śnie. Mikrokod AMD jest wśród plików
  linux-firmware (`jadro/oprogramowanie-kart.txt`).

## Uprawnienia, urządzenia
- Sterowniki: PCI, ACPI (wyłączanie zasilania), virtio-blk, 8250 (port szeregowy), IOMMU, EFI stub;
  od 0.2: DRM + `bochs` (karta QEMU stdvga, tylko KMS — bez fbdev/fbcon), evdev, i8042 + atkbd + psmouse
  (bez mousedev; od 0.10.0 krok 4 z protokołami touchpadów Synaptics — X230 — Elantech i ALPS: dopiero w nich jądro
  podaje palce, więc działa przewijanie dwoma palcami i stuknięcia, `src/wejscie/touchpad.c`; wersje przez SMBus — niżej, „Gładziki I2C”; od
  0.13.5 krok 3 gładziki Apple: `MOUSE_BCM5974` — wbudowany w starsze MacBooki (ok. 2008–2015, na USB w środku) i
  `HID_MAGICMOUSE` — Magic Trackpad na kablu; oba podają palce jak touchpad; bez `hid-apple` i bez gładzików SPI; od
  0.14.8 krok 4 gładziki na I2C — niżej, „Gładziki I2C”); od 0.4: `simpledrm` (obraz z firmware), loop, CMOS RTC (od 0.9.0
  krok 8 z `/dev/rtc0` — tylko nadzorca zapisuje tam czas z internetu);
  od 0.5.0: `vmwgfx` (VirtualBox VMSVGA, VMware) z `HYPERVISOR_GUEST` — bez KVM_GUEST i Xen; `PARAVIRT` tylko dlatego, że wybiera go Hyper-V
  (ADR 0012); od 0.5.2 (ADR 0013): dyski SATA (AHCI) i NVMe, dyski SCSI (`sd`: SATA i pamięci USB),
  tablice partycji tylko GPT, USB (xHCI, EHCI, OHCI), HID generic (klawiatury, myszy USB), mass
  storage, napęd CD/DVD (`BLK_DEV_SR`) i `DM_ZERO` — tylko do startu i instalacji z płyty (ADR 0136) — bez `sg`/bsg,
  `hidraw`/`hiddev`, UAS i sterowników producentów.
  Od 0.5.3 (ADR 0014): ACPI Embedded Controller, bateria i zasilacz (`power_supply`).
  Od 0.5.4: `MTRR` + `X86_PAT` — bez nich `ioremap_wc` (pamięć obrazu simpledrm) daje mapowanie bez
  buforowania zapisu i pulpit na X230 się zacinał. Skutek uboczny: `/proc/mtrr` (tylko root; usługi
  nie widzą `/proc` poza własnymi procesami i nie mają do niego dostępu w klatce).
  Od 0.6.3 (ADR 0021): device-mapper z `DM_VERITY` (SHA-256) — obraz rdzenia sprawdzany przy starcie; od 0.7.0
  (ADR 0022): `EFIVAR_FS` (zmienne UEFI dla nadzorcy).
  Od 0.8.6 (audyt przed 0.9): **zarządzanie energią procesora i dysków** — `NO_HZ_IDLE` (bezczynny procesor bez przerwań
  zegara; wcześniej 250 na sekundę zawsze), `HIGH_RES_TIMERS` (`poll`/`nanosleep` dokładniejsze niż takt 4 ms:
  ekran bez page flip składa 60 klatek na sekundę zamiast ok. 50), `CPU_IDLE` + `INTEL_IDLE` (głębokie stany
  uśpienia; governor `menu`), `CPU_FREQ` + `X86_INTEL_PSTATE` i `X86_AMD_PSTATE` (częstotliwość i turbo; domyślny
  governor `CPU_FREQ_DEFAULT_GOV_SCHEDUTIL` oraz `CPU_FREQ_GOV_POWERSAVE` dla trybu aktywnego z EPP),
  `SATA_MOBILE_LPM_POLICY=3` (oszczędny tryb łącza dysków SATA AHCI — `min_power_with_partial`),
  `ACPI_PROCESSOR` (stany uśpienia z tablic ACPI dla innych procesorów), `ACPI_THERMAL` +
  `THERMAL_EMERGENCY_POWEROFF_DELAY_MS=1000` (temperatura krytyczna → jądro wyłącza komputer; bez tej drugiej
  opcji próba kończyłaby się na nieistniejącym programie pomocniczym). Globalny sysfs jest tylko do odczytu
  (usługi w klatkach nie widzą ścieżek); wyłącznie nadzorca (`src/nadzorca/energia.c`) ma jego prywatną
  zapisywalną kopię (deskryptor z `open_tree` + `mount_setattr`, zrobiony przed zamknięciem klatki, ADR 0112) do usypiania bezczynnych urządzeń PCI i USB oraz do
  **planów zasilania** (EPP albo governor, turbo, profil laptopa — ADR 0096, `nadzorca.md`). W QEMU (TCG) oszczędzania energii nie widać — efekt
  sprawdza się na sprzęcie (Zasoby → pobór mocy na baterii). Uśpienie komputera i usypianie urządzeń w czasie
  pracy — „Uśpienie” niżej.
  Od 0.9.0 (ADR 0039): **sieć** — `INET` (tylko IPv4; bez IPv6, zapory netfilter, multicastu, routingu
  zaawansowanego, IPsec, `IP_PNP`, `INET_DIAG`), `SYN_COOKIES`, `PACKET` (gniazdo pakietowe dla DHCP — otwiera je tylko
  nadzorca), sterowniki kart przewodowych szeroko (decyzje D0, T6): Intel (`E1000E`, `E1000`, `IGB`, `IGC`, `E100`),
  Realtek (`R8169`, `8139CP`, `8139TOO`), Broadcom (`TIGON3`), Qualcomm Atheros (`ALX`, `ATL1C`, `ATL1E`, `ATL1`),
  Marvell (`SKY2`, `SKGE`), NVIDIA (`FORCEDETH`), JMicron (`JME`), VIA (`VIA_RHINE`), maszyny wirtualne (`VIRTIO_NET`,
  `VMXNET3`), przejściówki USB (`USB_RTL8152`, `USB_NET_AX8817X`, `USB_NET_AX88179_178A`, `USB_NET_CDCETHER`,
  `USB_NET_CDC_NCM`). `IGC` wymaga `ETHTOOL_NETLINK`; `IGB` wybiera `I2C`; `R8169` wybiera `FW_LOADER` (poprawki
  układu od Realteka leżą w `sterowniki.img` — `firmware/rtl_nic/*`, ADR 0134; karta działa i bez nich). Nie dają się wyłączyć (`def_bool`): `NET_DEVMEM`, `NET_SELFTESTS`.
  Jądro: bzImage 5,0 → 6,3 MiB, `k1.efi` 7,1 → 8,4 MiB. ICMP i ARP ograniczają sysctl w init (`init.md`).
  Brak VT, IPv6.

### Karta graficzna Intela (0.10.9 krok 2, ADR 0049 pkt 1)
`DRM_I915` (X230: HD 4000, Ivy Bridge; IdeaPad: HD 520, Skylake): przejmuje obraz od simpledrm (zawsze —
`aperture_remove_conflicting_pci_devices` w `i915_driver.c`), węzeł card dalej tylko dla ekranu, węzeł render tylko dla
dekodera filmów (`filmy.md`). Wybiera sam m.in. `SHMEM`/`TMPFS` (bufory karty), `I2C` (DDC monitora), `ACPI_VIDEO` z
`BACKLIGHT_CLASS_DEVICE` i `ACPI_WMI`, `RELAY`, `DRM_TTM`, `DRM_BUDDY`. Wyłączone wprost w `k1.config` (opcje „domyślnie
tak”, żeby porównanie jądra o nie nie pytało): `DRM_I915_CAPTURE_ERROR` i `DRM_I915_COMPRESS_ERROR` (zrzut stanu karty
po zawieszeniu — K1 nie ma debugfs), `DRM_I915_USERPTR` (bufory z pamięci procesu — i965 ich nie używa, mniej kodu
w zasięgu strefy), `WMI_BMOF`. Plik DMC dla Skylake (`i915/skl_dmc_ver1_27.bin`, głębokie stany oszczędzania obrazu, S10)
w `jadro/oprogramowanie-kart.txt`; Ivy Bridge go nie ma. bzImage: +1,3 MiB.

**Nowsze karty zintegrowane Intela (0.10.11 krok 3, ADR 0051 — uzupełnienie; decyzje właściciela D5, D6 „A”).** Ten sam
sterownik i915 — bez nowych opcji jądra, tylko pliki od producenta (`jadro/oprogramowanie-kart.txt`; k1.efi +1,3 MiB).
Zakres: karty zintegrowane, które i915 jądra 7.3 obsługuje bez `force_probe` (`i915_pci.c`); karty dyskretne (Arc, DG1,
DG2) — poza zakresem. **Niesprawdzone na sprzęcie** poza Ivy Bridge (X230) i Skylake (IdeaPad) — dowodem są źródła i915
i Mesy 26.2.6 oraz testy na hoście i w CI.

| Generacja (lata) | Przykłady | DMC (obraz, bateria) | GuC | Szybka grafika |
|---|---|---|---|---|
| Ivy Bridge, Haswell, Broadwell (2012–2015) | X230 | brak / niepotrzebny | nie | nie — bez pełnego PPGTT (Ivy Bridge, Haswell); Broadwell: wg sprawdzenia pośrednika |
| Skylake (2015) | IdeaPad 110 | `skl_dmc_ver1_27` | nie | tak (sprawdzone) |
| Apollo Lake, Gemini Lake (2016–2017) | tanie laptopy z Celeronem / Pentium | `bxt_dmc_ver1_07`, `glk_dmc_ver1_04` | nie | wg sprawdzenia pośrednika |
| Kaby / Coffee / Whiskey / Amber / Comet Lake (2016–2020) | 7.–10. gen. Core | `kbl_dmc_ver1_04` | nie | tak — jak Skylake (Gen9) |
| Ice Lake, Elkhart / Jasper Lake (2019–2021) | 10. gen. Core „G” | `icl_dmc_ver1_09` | nie | tak (Gen11) |
| Tiger Lake, Rocket Lake (2020–2021) | 11. gen. Core | `tgl_dmc_ver2_12`, `rkl_dmc_ver2_03` | nie (i915: domyślnie wyłączony) | tak (Gen12) |
| Alder Lake S / HX (2021–2022) | 12. gen. Core, komputery stacjonarne i HX | `adls_dmc_ver2_01` | tylko HuC (nie potrzebny) | tak (Gen12) |
| Alder Lake P / N, Raptor Lake P / U (2022–2023) | 12.–13. gen. Core laptopów | `adlp_dmc` | **tak** — `adlp_guc_70` | tak (Gen12) |
| Raptor Lake S / HX (2022–2023) | 13.–14. gen. Core | `adls_dmc_ver2_01` | **tak** — `tgl_guc_70` | tak (Gen12) |
| Meteor / Arrow Lake (2023–2024) | Core Ultra 1. i 2. serii „H/U” | `mtl_dmc` | **tak** — `mtl_guc_70` | tak (Gen12.7; pośrednik przyjmuje „PAT”) |
| Lunar Lake i nowsze (2024–) | Core Ultra 2. serii „V” | — | — | nie: sterownik xe (D6 „A”: nie w tej wersji); pulpit przez obraz z firmware (simpledrm) |

- **GuC** (`gt/uc/intel_uc.c`: `uc_expand_default_options`): na Alder Lake P, Raptor Lake i Meteor / Arrow Lake i915
  zleca pracę karcie tylko przez GuC; bez pliku uznaje kartę za zawieszoną — obraz działa, rysowanie nie (szybka grafika,
  dekoder filmów). Raptor Lake S / HX biorą plik Tiger Lake (`fw_def(ALDERLAKE_S, …, tgl)`). HuC i GSC (tylko filmy kartą)
  — nie dodane: ich brak i915 zgłasza tylko w logu.
- **DMC** (`display/intel_dmc.c`, `dmc_firmware_default`): bez niego obraz działa, ale bez głębokich stanów oszczędzania
  obrazu (bateria).
- **Zasoby → „Karta graficzna”**: Meteor / Arrow Lake mają dwie części karty (`gt0` — grafika, `gt1` — media); pliki samej
  karty łączą obie (najmniejszy czas snu, najwyższe taktowanie — `gt/intel_gt_sysfs_pm.c`), więc nadzorca czyta najpierw
  `gt/gt0/` (`k1_karta_pomiar.c`, tabela `K1_KARTA_PLIKI`). RAPL „uncore” (pobór mocy karty) — NIEPEWNE na nowszych
  procesorach; bez niego Zasoby pokazują tylko pobór laptopa.
- **Dekoder filmów** (i965, uśpiony) obsługuje karty do Gen9.5 — na nowszych pytanie przy starcie kończy się „nie obsługuje”
  (`vaInitialize` odmawia), bez awarii.
- **Droga obrazu bez kopii** (ADR 0051): warstwa karty wybiera płaszczyznę po typie i formacie (XRGB8888, liniowy), nowy
  bufor najpierw `TEST_ONLY` — nic nie zakłada Skylake; na nowszych kartach kompresji i kafelków (CCS) nie używa.
0.10.10 krok 2: `POWERCAP` i `INTEL_RAPL` — licznik energii procesora (domena „uncore”: karta graficzna) dla Zasobów
(`zasoby.md`); czyta tylko nadzorca, K1 nie ustawia ograniczeń mocy. `IOSF_MBI` był już włączony.

### Karty graficzne i procesory AMD (0.14.8 krok 3, ADR 0077)
`DRM_AMDGPU` z Display Core (`DRM_AMD_DC`, `DRM_AMD_DC_DCE` — wprost, „domyślnie tak”): przejmuje obraz od simpledrm jak
i915. Z `DRM_AMDGPU_SI`, `_CIK` i `DRM_AMD_DC_SI` obsługuje też karty GCN 1 i 2 (ADR 0130; szybkiej grafiki tam nie ma — `posrednik.md`).
Wyłączone wprost: `DRM_AMDGPU_USERPTR` (jak w i915), `HSA_AMD` (obliczenia, `/dev/kfd`), `DRM_AMD_ISP` (kamera w procesorze).
Węzeł card dostaje tylko ekran (karta ekranu — niżej), a węzeł render — pośrednik grafiki strefy z szybką grafiką (`posrednik.md`).
Pliki od producenta (`jadro/oprogramowanie-kart.txt`) dla kart graficznych AMD, kart Bluetooth i starszych kart/USB leżą
w obrazie `sterowniki.img` (`firmware/`, ADR 0134) i jądro wczytuje z niego wyłącznie pliki obecnego sprzętu (nie zajmują już pamięci
na komputerach bez tych kart; RYZYKA R125).

**Reguła z kodu sterownika:** od Vegi / Ravena (gfx9) amdgpu prosi o pliki w `amdgpu_device_ip_early_init`, przed
przejęciem obrazu (`aperture_remove_conflicting_pci_devices`) — karta bez swoich plików zostaje na obrazie z firmware.
GCN 1–4 proszą o część plików dopiero po przejęciu — brak pliku gasi ekran, więc dla nich w tabeli jest wszystko,
także rzadkie odmiany („kicker”, `_k_`, `_2`). **Niesprawdzone na sprzęcie** — QEMU nie udaje kart AMD.

| Generacja (lata) | Przykłady | Rodzina | Pliki |
|---|---|---|---|
| Southern Islands (2012–2013) | Radeon HD 7700–7900, HD 8000M, R7 240–265, R9 270–280 | GCN 1 (SI) | `tahiti_*`, `pitcairn_*`, `verde_*`, `oland_*`, `hainan_*`, `banks_*`, `si58_mc` |
| Sea Islands (2013–2015) | HD 7790, R7 260, R9 290/390; procesory Kaveri, Kabini, Beema, Mullins | GCN 2 (CIK) | `bonaire_*`, `hawaii_*`, `kaveri_*`, `kabini_*`, `mullins_*` |
| Topaz (2014–2017) | druga karta laptopów: R5/R7 M260–M440 | GCN 3 (VI) | `topaz_*` |
| Karty sprzed 2012 (HD 6000 i starsze) | — | sterownik radeon, którego K1 nie ma | brak — obraz z firmware |
| Carrizo, Bristol Ridge, Stoney Ridge (2015–2019) | A4–FX z kartą | GCN 3 (VI) | `carrizo_*`, `stoney_*` (wszystkie) |
| Tonga, Fiji, Polaris 10/11/12, VegaM (2014–2018) | R9 285/380, Fury, RX 460–580, 530/540, Pro 455 w MacBooku | GCN 3–4 (VI) | `tonga_*`, `fiji_*`, `polaris1x_*`, `vegam_*` (wszystkie, z odmianami) |
| Raven Ridge, Picasso, Raven2 (2018–2020) | Ryzen 2000, 3000 z kartą Vega, Athlon 3000 | gfx9 | `raven_*`, `picasso_*`, `raven2_*` |
| Renoir, Lucienne, Cezanne, Barcelo (2020–2023) | Ryzen 4000, 5000, 7x30 | gfx9 | `renoir_*`, `green_sardine_*` |
| Navi 10, 14 (2019–2020) | RX 5500M–5700M, Pro 5300M/5500M | RDNA 1 | `navi10_*`, `navi14_*` |
| Navi 22, 23, 24 (2021–2022) | RX 6300M–6850M XT, **6700S (Zephyrus G14 2022)** | RDNA 2 | `navy_flounder_*`, `dimgrey_cavefish_*`, `beige_goby_*` |
| Rembrandt (2022) | Ryzen 6000, 7x35, **6800HS (Zephyrus G14 2022)** | RDNA 2 | `yellow_carp_*` |
| Raphael, Dragon Range, Mendocino (2022–2023) | Ryzen 7000/9000 (AM5), 7x45HX, 7x20 | RDNA 2 | bloki IP (`dcn_3_1_x`, `gc_10_3_x`, `psp_13_0_x`…) |
| Navi 33 (2023) | RX 7600M, 7700S | RDNA 3 | bloki IP (`gc_11_0_2`…) |
| Phoenix, Hawk Point (2023–2024) | Ryzen 7x40, 8x40 | RDNA 3 | bloki IP (`gc_11_0_1`, `gc_11_0_4`…) |
| Strix Point, Strix Halo, Krackan Point (2024–2025) | Ryzen AI 300, AI Max 300 | RDNA 3.5 | bloki IP (`gc_11_5_x`…) |
| Karty tylko do komputerów stacjonarnych: Vega 10/12/20, Navi 21, 31, 32, RX 9000; Van Gogh (Steam Deck) | — | — | brak — obraz z firmware |

**Procesor AMD:** `CPU_SUP_AMD` wprost (x86 włączał go sam), `X86_AMD_PSTATE` — częstotliwość i turbo Zen 2 i nowszych
(ACPI CPPC; tryb „active” z EPP, domyślny sterownika; wybiera `ACPI_CPPC_LIB` i `ACPI_PLATFORM_PROFILE`). Poprawki
procesorów AMD (`MITIGATION_UNRET_ENTRY`, `_IBPB_ENTRY`, `_SRSO`, `_TSA`, `_RETBLEED`) były włączone. Bez `SENSORS_K10TEMP`
(Zasoby nie pokazują temperatury). **Planista a budowa procesora (0.20.10, zdjęte z listy odrzuconych):** `SCHED_MC`
(rdzenie dzielące pamięć podręczną ostatniego poziomu — do 0.20.9 planista widział tylko pary wątków SMT), `SCHED_MC_PRIO`
(ranking rdzeni od firmware: najszybsze rdzenie Ryzena — amd-pstate „prefcore”, `sched_set_itmt_core_prio`; Intel Turbo
Boost Max 3.0 i rdzenie P przed E w procesorach hybrydowych) i `SCHED_CLUSTER` (grupy rdzeni E Intela ze wspólną L2). **Mikrokod** procesorów AMD (`amd-ucode/microcode_amd_fam{15h,16h,17h,19h,1ah}.bin`, 0,3 MiB z `jadro/oprogramowanie-kart.txt`) oraz procesorów Intela (`jadro/mikrokod-intela.txt`, aktualizowany przez robota — sekcja „Łatki K1 i mikrokod” wyżej) jest wbudowany w jądro (`EXTRA_FIRMWARE`) i wgrywany przy starcie (`get_builtin_microcode`).

**Uśpienie całego komputera (`SUSPEND`, ADR 0109).** Prosi o nie tylko nadzorca (`/sys/power/state`), a jądro wybiera drogę według
tablic firmware: S3 („deep”) albo — w laptopach bez S3 — s2idle, w którym procesor sam schodzi do S0ix. Do tego potrzebne są
sterowniki, bez których laptop tylko zgasiłby ekran: **`AMD_PMC`** (mówi mikrokontrolerowi zasilania AMD, że system zasypia; bez niego
Ryzeny od serii 4000 nie wchodzą w S0i3), **`INTEL_PMC_CORE`** z `INTEL_VSEC` i `INTEL_PMT_TELEMETRY` (to samo i poprawki SLP_S0 u Intela)
i **`USB4`** (kontroler bez sterownika zostaje w D0 i trzyma procesor na nogach). Pierwsze dwa podają też jądru czas snu sprzętu
(`suspend_stats/last_hw_sleep`) — Ustawienia → Bateria i raport pokazują, jaka część snu była naprawdę głęboka. **`ACPI_BUTTON`**: przycisk
zasilania, uśpienia i pokrywa jako urządzenia wejścia, które budzą. **`USB_DEFAULT_PERSIST`**: pendrive z K1 po śnie to dalej to samo
urządzenie. Hibernacji nie ma i nie będzie bez osobnej decyzji: wymaga `SWAP`, a zostawiłaby na dysku klucz magazynu. Tuneli PCIe przez USB4
K1 nie otwiera (`TB_SECURITY_USER` czeka na zgodę, której nikt nie daje), więc obce urządzenie nie dostaje tą drogą DMA.

**Usypianie urządzeń (`PM`, runtime PM).** Nieużywane urządzenie zasypia w czasie pracy. Globalny sysfs jest tylko do odczytu, ale nadzorca (`src/nadzorca/energia.c`) włącza przy starcie
`power/control=auto` przez prywatne podmontowanie sysfs dla wybranych klas PCI (NVMe, SATA, kontrolery USB, sieć, dźwięk,
I2C, SMBus, czytnik kart), a pół minuty później dla urządzeń USB, do których K1 nie ma sterownika (np. kamera —
`energia_usb.c`), dzięki czemu urządzenia przechodzą w D3 oprócz domyślnego usypiania sterowników (amdgpu — druga karta
w BOCO, i915 — karta zintegrowana, USB — wolne koncentratory). `VGA_SWITCHEROO` (usypianie starszych
laptopów z ATPX) wymaga `FB` — nie ma go; nowsze laptopy go nie potrzebują.

**Porty i łącza PCIe (0.20.10, prośba właściciela: za duży pobór mocy, najbardziej na Zephyrusie).** amdgpu usypia drugą
kartę trybem BOCO: prąd odcina ACPI (`_PR3` portu nad kartą), a do tego port musi mieć sterownik i prawo zasnąć (`pm_runtime_forbid`
w `pci_pm_init`). Stąd: **`PCIEPORTBUS`** (sterownik portów — `pm_runtime_allow` dla portu, który może zasnąć; z nim
`PCIE_PME`), **`PCIEASPM`** z zasadami z firmware (`PCIEASPM_DEFAULT`; stany oszczędne łączy dysku NVMe, Wi-Fi, kart —
też na Intelu), **`PCI_MMCONFIG`** (rozszerzona przestrzeń konfiguracji: L1 Substates, LTR, Resizable BAR — zapisywane
i odtwarzane, gdy urządzenie traci prąd) i **`PCI_QUIRKS`** (poprawki sprzętu PCI, m.in. powiązanie karty z jej wyjściem
dźwięku HDMI — `quirk_gpu_hda`, kontrolery USB Ryzena — `quirk_ryzen_xhci_d3hot`). Bez usług portu AER, DPC i gorącego
podłączania. Z listy odrzuconych zdjęte: `PCIEASPM`, `PCIEASPM_DEFAULT`, `PCI_MMCONFIG`, `PCI_QUIRKS`,
`CFG80211_DEFAULT_PS` — ta ostatnia: **oszczędzanie energii Wi-Fi** po połączeniu (radio śpi między ramkami „beacon”).
Efekt widać tylko na sprzęcie (QEMU nie ma poboru mocy): Zasoby — pobór mocy, raport z Ustawień → Informacje.

**Gorące podłączanie PCIe (0.25.0, prośba właściciela: YouTube na Zephyrusie ponad 30 W).** `HOTPLUG_PCI` i
`HOTPLUG_PCI_PCIE` (sterownik `pciehp`). Do 0.24 amdgpu nie mógł wybrać trybu BOCO (`amdgpu_device_supports_boco` zwraca
fałsz bez `HOTPLUG_PCI_PCIE`), a port nad drugą kartą — zwykle z gniazdem gorącego podłączania — nie mógł zasnąć
(`pci_bridge_d3_possible`: port `pciehp` bez sterownika w systemie zostaje w D0). Druga karta spała więc tylko trybem BACO:
rdzeń wyłączony, łącze i pamięć karty pod napięciem — opis „wyłącza się całkiem” z 0.20.10 był nieprawdziwy. Teraz amdgpu
pisze w logu jądra „Using BOCO for runtime pm” i odcina karcie prąd przez ACPI (`_PR3` portu). Inne sterowniki gorącego
podłączania (ACPI, SHPC, Compaq, IBM, CompactPCI) zostają wyłączone; urządzenie dołożone do gniazda PCIe w czasie pracy ma
DMA tylko w swojej domenie IOMMU (`IOMMU_DEFAULT_DMA_STRICT`; `docs/RYZYKA.md`).

### Strefy (0.10.0, ADR 0042)
`VIRTUALIZATION`, `KVM`, `KVM_INTEL`, `KVM_AMD` (moduły ładowane na podstawie sprzętu procesora, ADR 0134), `KVM_IOAPIC` (kontroler przerwań i PIT w jądrze — „default y”,
który allnoconfig wyłącza) i z powrotem `MITIGATION_VMSCAPE`. Bez `KVM_SMM`, `KVM_HYPERV`, `KVM_XEN`, `X86_SGX_KVM`,
`KVM_AMD_SEV`, `KVM_INTEL_TDX`, `KVM_SW_PROTECTED_VM`. KVM wybiera sam `VHOST_TASK`, `KVM_VFIO`, `KVM_GUEST_MEMFD`,
`KVM_MMIO` (nic z tego nie jest używane poza tym, co trzeba maszynom stref). `/dev/kvm` tylko przy wirtualizacji
włączonej w BIOS-ie, prawa 0600 root — otwiera go tylko nadzorca dla VMM strefy. bzImage 12 530 688 B → 12 903 424 B.

**Jądro strefy** (`jadro/strefa.config`, ten sam allnoconfig tych samych źródeł, `scripts/zbuduj-jadro.sh` buduje oba
i sprawdza oba fragmenty; obiekty w `build/jadro-strefy-obj`, wynik `build/wynik/strefa-jadro`, w rdzeniu
`/rdzen/strefy/jadro`): 64-bit, SMP (8 procesorów), zstd, gość KVM (kvmclock, x2APIC), tylko virtio-mmio z urządzeniami
z linii poleceń (blk, konsola z TTY bez VT i pty, rng, input + evdev bez PS/2, DRM virtio-gpu z KMS bez fbdev, vsock
z NET bez INET), proc, sysfs, devtmpfs (montowany sam), tmpfs, SquashFS (zstd), `DEVMEM` bez `STRICT_DEVMEM` (root gościa
i tak ma całą swoją maszynę; testy złośliwego gościa). Bez PCI, ACPI, modułów. 2,2 MB.
0.10.0 krok 3: **`SWAP` + `ZRAM`** (lz4) — pamięć kompresowana w pamięci gościa, nigdy na dysku (S26: ciężkie strony
zabijały przeglądarkę; jądro K1 dalej bez swapu — niezmiennik 3 dotyczy świata natywnego, ADR 0042 T4); SquashFS
`FILE_DIRECT` i `COMPILE_DECOMP_MULTI_PERCPU` — bloki obrazu rozpakowywane wprost do pamięci podręcznej stron i na każdym
procesorze osobno (S30: szybszy start przeglądarki).
0.12.0 krok 3 (ADR 0054 T5): **`SOUND`, `SND`, `SND_VIRTIO`** — karta virtio-snd, którą udaje VMM strefy (przeglądarka gra
przez ALSA); wprost wyłączone opcje „default y” (OSS, timery, `/proc/asound`, stare ioctl, karty PCI/USB/FireWire/x86/SoC,
sekwencer, zastępcze), żeby robot nie miał pytań (`porownaj-jadro.sh`: 0). Od 0.20.18 **`SND_PCM_TIMER`** (wybiera
`SND_TIMER`, węzeł `/dev/snd/timer`): serwer PulseAudio Discorda (`gosc/pulse.c`) przy karcie virtio-snd (flaga BATCH)
zawsze prosi o zdarzenia okresu, a libasound otwiera do nich zegar PCM — bez niego wyjście karty nie startowało (ENOENT).
0.10.0 krok 5: **`EXT4_FS`** — dysk sesji, która pamięta (`/dev/vdb`): ext4 z dziennikiem (przerwane wyłączenie naprawia
jądro gościa przy montowaniu; `JBD2`, `CRC32` jako biblioteka, bez `CRYPTO`); pusty system plików robi budowa
(`mke2fs`), w strefie nie ma `mkfs` (ADR 0042 T11).
0.10.1 krok 2: **`VIRTIO_BALLOON`** (wybiera `MEMORY_BALLOON` i `PAGE_REPORTING`) — balon: gość zgłasza wolne bloki
(2 MiB, ok. 2 s po zwolnieniu), VMM oddaje je K1; na prośbę K1 gość oddaje strony do balonu (ADR 0044). Bez
`BALLOON_COMPACTION` (wymaga `COMPACTION`, której jądro strefy nie ma).
0.11.2 (szybsza przeglądarka): jądro K1 — **`TRANSPARENT_HUGEPAGE`** z `COMPACTION` i `MIGRATION` (zdjęte z listy
`k1-odrzucone.txt`), domyślnie tylko na prośbę: zwykła pamięć `TRANSPARENT_HUGEPAGE_MADVISE`, memfd
`TRANSPARENT_HUGEPAGE_SHMEM_HUGE_ADVISE` — duże strony (2 MiB) dostaje tylko pamięć gościa strefy (VMM:
`madvise(MADV_HUGEPAGE)`, jak QEMU); usługi K1 nic nie proszą, więc dla nich bez zmian. Na procesorach z błędem iTLB
multihit (X230, IdeaPad) KVM i tak dzieli wykonywalne strony gościa na małe (`nx_huge_pages`, ustawienie domyślne) — duże
zostają dla danych. Jądro strefy — **`PARAVIRT_SPINLOCKS`**: procesor strefy czekający na blokadę, którą trzyma
wstrzymany procesor tej samej strefy, śpi do „kopnięcia” od KVM zamiast kręcić się w miejscu (przeglądarka ma do 4
procesorów na komputerze, na którym pracuje też K1).
0.11.3: jądro strefy — `NR_CPUS=256` (procesory komputera, do `K1_STREFA_PROCESORY_MAKS` = 254); **`TRANSPARENT_HUGEPAGE`**
(`ALWAYS`, z `COMPACTION` i `MIGRATION` zdjętymi z `strefa-odrzucone.txt`) — duże strony w gościu na dużych stronach K1;
**`CPU_IDLE` + `HALTPOLL_CPUIDLE`** (z listy odrzuconych zdjęte też `CPU_IDLE_GOV_HALTPOLL`) — bezczynny procesor strefy
czekał chwilę czynnie przed HLT (`cpuidle_haltpoll.force=1` od VMM-a, od 0.20.10 najwyżej 50 µs). **0.24.4 (#45, pobór
mocy):** `HALTPOLL_CPUIDLE` wyłączony wprost (`# CONFIG_HALTPOLL_CPUIDLE is not set` — opcja „domyślnie tak”), VMM nie
dodaje już `cpuidle_haltpoll`, a maszynie ustawia `KVM_CAP_HALT_POLL` = 0 (K1 też nie kręci się za procesor strefy;
domyślnie do 200 µs; poza emulacją QEMU w testach): bezczynny procesor strefy zasypia od razu i nie trzyma procesora
komputera w pracy.
0.20.13: jądro strefy — **`MTRR` + `X86_PAT`** (zdjęte z `jadro/strefa-odrzucone.txt`; `MTRR_SANITIZER` zostaje na liście
odrzuconych). Bez `X86_PAT` jądro gościa nie ustawia wpisu `WC` w `MSR_IA32_CR_PAT`, więc bufory karty z `virtio-gpu`
(`VIRTIO_GPU_MAP_CACHE_WC` → `pgprot_writecombine`) trafiają w tablicach stron gościa do `UC-`. Na Intelu KVM domyślnie
ignoruje PAT gościa (`EPT IPAT`), ale na AMD SVM (NPT) łączy go z pamięcią hosta i daje niebuforowane `UC` przy każdym
zapisie Mesy `radeonsi` oraz psuje ładowanie strumieniowe (`MOVNTDQA`) w kompozytorze strefy. Porównanie jądra
(`scripts/porownaj-jadro.sh`) — bez nowych pytań; efekt sprawdza się na sprzęcie z procesorem AMD (Zephyrus G14).

### Gładziki I2C i klawisze ASUS (0.14.8 krok 4, ADR 0078)
`I2C_HID` + `I2C_HID_ACPI` (gładzik HID przez I2C, opis z ACPI „PNP0C50”; bez wersji dla Device Tree), `HID_MULTITOUCH`
(tryb palców gładzików „precision”: sloty `ABS_MT_*`, płyta-przycisk, dłoń jako `MT_TOOL_PALM` — touchpad K1 ją pomija,
`wejscie.md`), `HID_ASUS` (klawiatura ROG „N-KEY” i klawiatury ASUS na I2C: klawisze Fn, `KEY_MICMUTE`; wybiera
`POWER_SUPPLY`, wymaga `LEDS_CLASS` — był). Kontroler I2C DesignWare (`I2C_DESIGNWARE_CORE`, `_PLATFORM`; wybiera
`REGMAP`) w Intelu przez LPSS (`MFD_INTEL_LPSS_PCI`, `_ACPI`, od Skylake; wybierają `COMMON_CLK`, `MFD_CORE`), w AMD
przez ACPI „AMDI0010” (`X86_AMD_PLATFORM_DEVICE`: zegar kontrolera z `acpi_apd.c`, wybiera `COMMON_CLK` i `PINCTRL`).
Przerwanie gładzika to linia GPIO z ACPI (GpioInt) — sterownik GPIO generacji (`PINCTRL` — menu, wprost; sterowniki
wybierają `GPIOLIB`):

| Generacja | Sterownik GPIO |
|---|---|
| AMD (Carrizo i nowsze, także Ryzen) | `PINCTRL_AMD` |
| Intel Apollo Lake | `PINCTRL_BROXTON` |
| Intel Gemini Lake | `PINCTRL_GEMINILAKE` |
| Intel Skylake, Kaby Lake (IdeaPad 110-15ISK) | `PINCTRL_SUNRISEPOINT` |
| Intel Coffee, Whiskey, Comet Lake | `PINCTRL_CANNONLAKE` |
| Intel Ice Lake | `PINCTRL_ICELAKE` |
| Intel Jasper Lake | `PINCTRL_JASPERLAKE` |
| Intel Tiger Lake, Alder Lake P/U, Raptor Lake P/U | `PINCTRL_TIGERLAKE` |
| Intel Alder Lake N i S, Raptor Lake S i HX | `PINCTRL_ALDERLAKE` |
| Intel Meteor Lake, Arrow Lake | `PINCTRL_METEORLAKE` |
| Intel Lunar Lake, Panther Lake | `PINCTRL_INTEL_PLATFORM` |

| Intel Haswell, Broadwell | `PINCTRL_LYNXPOINT` |
| Intel Bay Trail, Cherry Trail (Atom) | `PINCTRL_BAYTRAIL`, `PINCTRL_CHERRYVIEW` |

W Haswellu, Broadwellu i Atomach kontroler I2C jest urządzeniem ACPI (`X86_INTEL_LPSS`), a w Atomach dzieli go z procesorem
układ zasilania (`I2C_DESIGNWARE_BAYTRAIL`). Ten łańcuch (kontroler, GPIO, `I2C_HID`, `HID_MULTITOUCH`) jest **w jądrze**, nie w modułach
(ADR 0138): gładzik działa od ekranu hasła, także w trybie ratunkowym, gdzie modułów nie ma.

Gładziki poza HID przez I2C są w modułach: `MOUSE_ELAN_I2C` (Elan na I2C i SMBus — wiele modeli ASUS, Acer, Lenovo), `RMI4_SMB` z `I2C_I801`
(Synaptics przez SMBus — ThinkPady i HP; `MOUSE_PS2_SYNAPTICS_SMBUS`, `MOUSE_PS2_ELANTECH_SMBUS` oddają im gładzik z PS/2), `HID_RMI`, `HID_ALPS`,
`HID_ELAN`, `HID_LENOVO`. Bez: `I2C_CHARDEV` i `HIDRAW` (żaden proces nie mówi do I2C ani HID wprost), gładzików SPI.

### Sterowniki laptopów i starszego sprzętu (ADR 0129)
Każdy rejestruje się tylko na swoim sprzęcie (ACPI, WMI albo DMI), a powód stoi przy opcji w `jadro/k1.config`.

| Co | Opcje | Co to daje w K1 |
|---|---|---|
| Lenovo | `THINKPAD_ACPI` (bez ALSA, wideo i odpytywania klawiszy), `IDEAPAD_LAPTOP`, `LENOVO_WMI_GAMEZONE` | profil pracy laptopa, klawisze Fn (uśpienie, wyciszenie mikrofonu), wyłącznik radia |
| HP, Dell, Alienware | `HP_WMI`; `DELL_SMBIOS` tylko przez WMI, `DELL_WMI`, `DELL_LAPTOP`, `DELL_PC`, `ALIENWARE_WMI` | jak wyżej. Bez `DCDBAS` i `DELL_SMBIOS_SMM`: K1 nie wysyła poleceń do SMM |
| Acer, MSI, Samsung, Huawei, LG, Fujitsu | `ACER_WMI`, `MSI_WMI`, `SAMSUNG_GALAXYBOOK`, `HUAWEI_WMI`, `LG_LAPTOP`, `FUJITSU_LAPTOP` | profil tam, gdzie jest, i klawisze Fn |
| klawisze Intela | `INTEL_HID_EVENT`, `INTEL_VBTN` | klawisze Fn i przycisk zasilania laptopów, które zgłaszają je przez „Intel HID events” |
| jasność | `NVIDIA_WMI_EC_BACKLIGHT`, `APPLE_GMUX` | podświetlenie sterowane przez kontroler laptopa z kartą NVIDIA i w MacBookach z dwiema kartami |
| ACPI | `ACPI_SBS`, `ACPI_I2C_OPREGION`, `ACPI_REV_OVERRIDE_POSSIBLE`, `ATA_ACPI` | bateria na SMBus (starsze MacBooki), tablice, które mówią przez I2C, poprawki dla konkretnych modeli |
| procesor | `X86_ACPI_CPUFREQ` | zegar i turbo procesorów, których nie obsługuje `intel_pstate` ani `amd_pstate` (starsze AMD, Core 2) |
| starsze dyski (ADR 0130) | `ATA_SFF`, `ATA_BMDMA`, `ATA_PIIX`, `PATA_ATIIXP` | dysk za kontrolerem IDE: komputery Intela ok. 2006–2012 z SATA w trybie „IDE” w BIOS-ie, płyty AMD |
| dyski | `VMD`, `MMC` z `MMC_BLOCK`, `MMC_SDHCI_PCI`, `MMC_SDHCI_ACPI`, `MMC_RICOH_MMC`, `MISC_RTSX_PCI`, `MISC_RTSX_USB` | dysk NVMe za Intel VMD (Tiger Lake i nowsze), eMMC tanich laptopów, czytniki kart SD |
| gładziki PS/2 | `MOUSE_PS2_FOCALTECH`, `_CYPRESS`, `_BYD`, `_SENTELIC` | palce zamiast zwykłej myszy |
| kabel | `AQTION` | karty 2,5–10 Gb/s Aquantia (Marvell) |
| Sony, Eee PC, Xiaomi, Redmi (ADR 0130) | `SONY_LAPTOP`, `EEEPC_WMI`, `XIAOMI_WMI`, `REDMI_WMI` | klawisze Fn, u Sony i w Eee PC też jasność i radio |
| klawiatury Apple (ADR 0130) | `HID_APPLE` | klawisz Fn i klawisze specjalne, także w MacBookach z klawiaturą na USB |
| USB 1.1 (ADR 0130) | `USB_UHCI_HCD` | mysz i klawiatura w komputerach Intela i VIA sprzed ok. 2010 r. |
| przejściówki USB–Ethernet (ADR 0130) | `USB_LAN78XX`, `USB_NET_SMSC75XX`, `_SMSC95XX`, `_AQC111`, `_DM9601`, `_SR9700`, `_SR9800`, `_MCS7830`, `_CH9200` | tanie i starsze przejściówki, 2,5 i 5 Gb/s |
| telefon z Androidem (ADR 0130) | `USB_NET_RNDIS_HOST` | internet z telefonu po kablu USB, za zgodą (`siec.md`) |

`ASUS_WMI` jest niżej, przy dźwięku i DMI. Sterowniki platformy zapisują ustawienia tylko przez sysfs, a do niego pisze wyłącznie nadzorca.

### Wi-Fi (0.9.1, ADR 0041)
`WIRELESS`, `CFG80211` (bez `CFG80211_WEXT` i CRDA), `MAC80211` z minstrelem (bez mesh), `RFKILL` (bez `RFKILL_INPUT`),
sterowniki kart PCIe: Intel iwlwifi (DVM, MVM; od 0.14.8 krok 4 MLD — Wi-Fi 7: BE200, BE201), Qualcomm Atheros ath9k
(z `ATH9K_PCOEM`) i ath10k, Realtek rtlwifi (8723BE, 8821AE), rtw88 (8822CE, 8822BE, 8821CE, 8723DE), rtw89 (8852BE; od
0.14.8 krok 4 także 8852AE, 8852CE, 8851BE, 8852BE-VT, 8922AE), MediaTek MT7921E (MT7921; od 0.14.8 krok 4 z plikami
MT7922 — Zephyrus — i MT7902) i MT7925E (od 0.14.8 krok 4). Starsze karty (ADR 0129): Ralink `RT2800PCI` (z RT3290, RT53xx), Broadcom `BRCMSMAC`
(BCM4313, 43224, 43225), Realtek `RTL8188EE`, `RTL8192CE`, `RTL8192EE`, `RTL8723AE`; ADR 0130: `ATH5K`, `RTL8192SE`, `RTL8192DE`,
MediaTek `MT76x0E`, `MT76x2E`, `MT7615E`, Realtek 8821AE–8814AE w rtw88. **Karty na USB** (ADR 0130; za zgodą): Atheros `ATH9K_HTC`, Ralink
`RT2800USB`, MediaTek `MT7601U`, `MT76x0U`, `MT76x2U`, `MT7921U`, `MT7925U`, Realtek `RTL8XXXU` i rtw88 (8821AU, 8812AU, 8814AU, 8821CU, 8822BU, 8822CU,
8723DU), rtw89 (8851BU, 8852AU, 8852BU, 8852CU, 8922AU). ADR 0138: Qualcomm Wi-Fi 6/6E `ATH11K_PCI` (QCA6390, WCN6855, QCA2066) i Wi-Fi 7 `ATH12K`
(WCN7850, QCC2072) — same wybierają MHI, QRTR i QMI; Broadcom `BRCMFMAC` (PCIe i USB — MacBooki, Delle), Marvell `MWIFIEX` (PCIe i USB — Surface).
`MAC80211_HWSIM` do testów
— tylko jako moduł w jądrze testów i obrazie `sterowniki-test.img` (włączany w `test-wifi.sh` znacznikiem dysku `k1-test-wifi`);
`k1.efi` i `sterowniki.img` go nie mają (`jadro/k1-zamkniete.config`). **Pliki od producentów** kart (`jadro/oprogramowanie-kart.txt`,
z linux-firmware 20261019) i **baza przepisów radiowych** (`regulatory.db` z wireless-regdb 2026.09.03) leżą w obrazie
`sterowniki.img` pod `firmware/` (`firmware_class.path=/rdzen/jadro/sterowniki/firmware`, ADR 0134); w samym jądrze
(`CONFIG_EXTRA_FIRMWARE`, `build/pliki-kart/`) zostaje wyłącznie mikrokod procesorów (Intel i AMD). Baza przepisów radiowych
nadal jest sprawdzana podpisem (`CFG80211_REQUIRE_SIGNED_REGDB`, `CFG80211_USE_KERNEL_REGDB_KEYS` — „default y” za pytaniem
ukrytym bez `CFG80211_CERTIFICATION_ONUS`). **Odstępstwo:** to wybiera `SYSTEM_DATA_VERIFICATION` — w jądrze jest kod
podpisów (RSA, X.509, PKCS#7, `KEYS`, `SYSTEM_TRUSTED_KEYRING`) — używany także do podpisów modułów (ADR 0134); wywołania `add_key`/`keyctl`
są w każdej klatce zablokowane (seccomp), używa ich tylko jądro. **Kompresja jądra: zstd** (od 0.9.1; bzImage
6 595 584 B → 12 530 688 B, `k1.efi` 8 923 792 B → 14 899 856 B; z gzip byłoby 20 MB).

### Dźwięk (0.12.0 krok 1, ADR 0054)
Karta Intel HD Audio (X230: kontroler 7 Series, kodek Realtek ALC269 — do potwierdzenia w logu; IdeaPad 110: Sunrise
Point, kodek Realtek albo Conexant — do potwierdzenia; QEMU: `ich9-intel-hda` + `hda-output`): `SOUND`, `SND`, `SND_PCI`,
`SND_HDA_INTEL` (wybiera `SND_HDA` i `SND_INTEL_DSP_CONFIG`), `SND_HDA_GENERIC`, `SND_HDA_CODEC_REALTEK` z `ALC269`
(rodzina ALC2xx), `SND_HDA_CODEC_CONEXANT`. `SND_HDA_I915` wybiera sam i915 (wiązanie z kartą graficzną; na Skylake
i nowszych zasila łącze kodeka HDMI — analogowy działa i bez niego). Kodeki Realteka i Conexanta wybierają klasę LED
(dioda wyciszenia), więc `INPUT_LEDS` wprost wyłączone. Wprost wyłączone opcje „default y” (żeby robot nie miał pytań —
`scripts/porownaj-jadro.sh`: 0): OSS, timery ALSA, `/proc/asound`, stare ioctl, karty z `sound/drivers`, FireWire,
`sound/x86`, ASoC (SOF/AVS/SST), sekwencer, hwdep, „beep”, łatki kodeka, pozostałe rodziny Realteka (`ALC260`, `ALC262`, `ALC268`, `ALC680`, `ALC861`). Kodek analogowy od
0.18.1 zasypia 1 s po zamknięciu ostatniego węzła PCM (`SND_HDA_POWER_SAVE_DEFAULT=1`; `PM` jest od 0.14.8 krok 3) — węzły
zamyka usługa dźwięku po 5 s ciszy i przy zmianie w gnieździe, a jądro po obudzeniu ustawia kodek od nowa (Zephyrus G14
2022, ALC289: tor słuchawek włącza tylko wtedy — `docs/komponenty/dzwiek.md`, „Uśpienie kodeka”).
Maszyny wirtualne: `SND_INTEL8X0` (AC'97, z niego `SND_AC97_CODEC`) — VirtualBox daje tę kartę domyślnie maszynom „Linux”
(kodek AD1980) i „Other” (STAC9700). Sieć VirtualBoksa: `E1000` („Linux”) i `PCNET32` („Other”). Oba sterowniki rusza tylko karta o ich identyfikatorze
PCI; pilnuje ich `test-powitanie.sh`, przebieg `plyta`.
Od 0.14.8 krok 3 (ADR 0077) **kodek HDMI kart AMD** (`SND_HDA_CODEC_HDMI` + `_HDMI_ATI`) — tylko po to, żeby Radeon mógł
zasnąć: wyjście dźwięku HDMI karty to osobna funkcja PCI, od której karta zależy (`quirk_gpu_hda`), a dopiero sterownik
kodeka HDMI AMD pozwala jej zasnąć (`auto_runtime_pm`). Dźwięku przez HDMI K1 nie wybiera. **Kodek HDMI Intela**
(`SND_HDA_CODEC_HDMI_INTEL`, #127) — dla kodeka analogowego na tym samym łączu: od Haswella kodek HDMI siedzi w części
procesora, którą zasila i915, i tylko ten sterownik prosi o prąd na czas rozmowy z nim. Pod częścią ogólną kodek przy
usypianiu nie odpowiadał, kontroler przechodził w tryb awaryjny i czytał z kodeka analogowego same jedynki — K1 widział
słuchawki w pustym gnieździe, więc głośniki milczały (IdeaPad 110). Kodeki HDMI NVIDII, Tegry i „simple” — wprost wyłączone. Laptopy AMD:
kontroler HD Audio AMD zna `SND_HDA_INTEL`, kodeki Realtek ALC2xx z laptopów ASUS (Zephyrus G14 2022: ALC289) — rodzina
`ALC269`; **wzmacniacze głośników** obok kodeka — niżej. Od 0.20.17 (#15) **mikrofon cyfrowy przez ACP AMD** (Ryzen 6000,
Zephyrus G14 2022: PCI 1022:15e2): `SND_SOC`, `SND_SOC_AMD_ACP6x` i `SND_SOC_AMD_YC_MACH` (wybierają `SND_SOC_DMIC`,
`SND_SOC_ACPI`, `SND_AMD_ACP_CONFIG`) — osobna karta „acp6x” z samym węzłem nagrywania (S32_LE, 48 kHz, 2 kanały);
karta rejestruje się tylko, gdy ACPI albo tabela DMI sterownika mówi, że mikrofon jest. Inne części ASoC (SOF, AVS, SST,
pozostałe ACP) zostają wyłączone. To samo dla mikrofonów Ryzenów 4000–5000 (`SND_SOC_AMD_RENOIR`) i 7040–8040 (`SND_SOC_AMD_PS`; ADR 0129).
**Kodeki innych producentów** (ADR 0129), bo laptop z kodekiem bez sterownika gra najwyżej przez część ogólną, bez poprawek dla modelu: Realtek
`ALC662` i `ALC882`, `SIGMATEL` (IDT — starsze HP i Delle), `CIRRUS` z `CS420X`, `CS421X` i `CS8409` (MacBooki, Delle), `SENARYTECH`, `VIA`, `CMEDIA`.
**Wzmacniacze głośników** (ADR 0138): w wielu laptopach od ok. 2021 r. (ASUS, Lenovo Legion, HP) kodek daje tylko sygnał, a głośniki napędza osobny układ na
I2C albo SPI — bez sterownika milczą. `SND_HDA_SCODEC_CS35L41_*`, `CS35L56_*`, `TAS2781_*` z `SPI_AMD`, `SPI_PXA2XX` i `SERIAL_MULTI_INSTANTIATE` (ACPI opisuje
kilka układów jednym urządzeniem); program układu i ustawienia dla modelu — `jadro/pliki-wzmacniaczy.txt`.
**Karty dźwiękowe USB** (ADR 0138): `SND_USB_AUDIO` (słuchawki, przejściówki USB-C, stacje dokujące); działają za zgodą (`dzwiek.md`, RYZYKA R152).
Węzły `/dev/snd` otwiera tylko nadzorca i daje tylko usłudze dźwięku (`docs/komponenty/dzwiek.md`).

### Karty z samym obrazem i maszyny wirtualne (0.33.6, ADR 0138)
`DRM_XE` (Intel od Lunar Lake, Arc Battlemage), `DRM_RADEON` (Radeony sprzed GCN), `DRM_NOUVEAU` (NVIDIA do RTX 30; bez plików producenta) dają pulpit
w rozdzielczości ekranu, drugie ekrany i jasność, ale bez szybkiej grafiki w strefach. Ładowacz daje je tylko karcie, z której komputer pokazał ekran startowy
(`boot_vga`; `VGA_ARB` — jądro porównuje adres obrazu z UEFI z pamięcią kart): druga karta w laptopie zostaje bez sterownika i z odciętym prądem, zamiast grzać się na darmo (`ladowacz.md`). `HWMON` wybiera
radeon; czujników nikt nie czyta. Maszyny wirtualne: Hyper-V (`HYPERV_STORAGE`, `HYPERV_KEYBOARD`, `HID_HYPERV_MOUSE` w jądrze, bo generacja 2 nie ma
innego dysku i klawiatury; `HYPERV_NET`, `DRM_HYPERV` jako moduły; `HYPERV` wybiera `PARAVIRT` — na prawdziwym sprzęcie jądro przy starcie podmienia te
miejsca na zwykłe instrukcje), dyski PVSCSI i LSI Logic (`VMWARE_PVSCSI`, `FUSION_SPI`).

### Nacisk na pamięć (0.33.6, ADR 0137)
`PSI` w jądrze K1 i w jądrze strefy: ile czasu programy czekają na pamięć. Nadzorca ustawia w pliku `memory.pressure` korzenia cgroup próg, który go budzi (150 ms w ciągu 1 s; takie okno wolno założyć tylko
procesowi z `CAP_SYS_RESOURCE`, więc robi to przed swoją klatką); jądro
strefy podaje swój nacisk VMM-owi (`pamiec.md`). Poza nimi nikt tych liczb nie czyta.

DMI (0.14.8 krok 1, ADR 0072): `DMI` i `DMIID` — model komputera z firmware w `/sys/class/dmi/id` (producent, model, płyta,
BIOS; numery seryjne i UUID czyta tylko root, raport ich nie bierze) dla działu „Sprzęt” w raporcie i poprawki jądra dla
konkretnych modeli (`dmi_check_system` w ACPI, i915, sterownikach touchpadów i dźwięku). Do 0.14.3 wyłączone (pierwsze
wypełnienie listy „świadomie nie chcemy” z `allnoconfig`, ADR 0003) — zdjęte z `jadro/k1-odrzucone.txt`.

**Sterownik platformy ASUS (ADR 0096, #123):** `ASUS_WMI`, `ASUS_NB_WMI` — profil pracy laptopa (`platform_profile`: cichy,
zrównoważony, wydajny), z którym firmware zmienia limity mocy procesora i karty oraz wentylatory; ustawia go tylko
nadzorca według planu zasilania. `ASUS_ARMOURY` — ustawienia firmware (`class/firmware-attributes`), z których K1 tylko
czyta, czy druga karta graficzna jest odłączona (`dgpu_disable`). Stare atrybuty (`ASUS_WMI_DEPRECATED_ATTRS`) wyłączone.
Skutki uboczne: przy starcie profil zrównoważony i limit ładowania baterii 100 %, Fn+F5 zmienia profil w jądrze, na
liście urządzeń wejścia dochodzą „Asus WMI hotkeys”. Na innych laptopach sterowniki niczego nie rejestrują.

## Wydajność (ADR 0099)
Oba jądra — K1 i strefy:
- **`PREEMPT`** — jądro przerywa swoją pracę od razu, gdy budzi się ktoś ważniejszy (ekran, dźwięk, wejście), a nie dopiero
  przy powrocie do programu. Razem z pierwszeństwem procesora (`nadzorca.md`).
- **`JUMP_LABEL`** — wyłączone ścieżki jądra to instrukcja „nic”, a nie sprawdzany warunek. Kod jądra zmienia tylko samo jądro
  (`text_poke`); strony kodu zostają tylko do odczytu.
- **`LRU_GEN`** — jądro pamięta wiek stron w pokoleniach, więc przy małej pamięci usuwa to, czego nikt nie używa.
- **`BQL`, `CRC_OPTIMIZATIONS`, `SCHED_OMIT_FRAME_POINTER`, `PCPU_DEV_REFCNT`** — krótsze kolejki karty sieciowej, sumy
  kontrolne instrukcjami procesora, tańsze przełączanie i liczniki.

Tylko jądro K1: **`SQUASHFS_FILE_DIRECT`** i **`SQUASHFS_DECOMP_MULTI_PERCPU`** (programy z rdzenia rozpakowują się prosto do pamięci
podręcznej, na każdym procesorze osobno), **`X86_X2APIC`** z **`IRQ_REMAP`** (tańsze przerwania; zewnętrzne urządzenie nie wyśle dowolnego
przerwania), **`MQ_IOSCHED_DEADLINE`** (dyski SATA i pendrive'y: odczyt przed zapisem w tle), **`X86_UMIP`**, **`X86_MCE`** (błędy
sprzętowe procesora w logu) oraz sterowniki sprzętu: `X86_PM_TIMER`, `USB_EHCI_TT_NEWSCHED`, `USB_PCI_AMD`, `MOUSE_PS2_TRACKPOINT`,
`ACPI_FAN`. Powód każdej opcji — komentarz przy niej w `jadro/k1.config`.

## Moduły jądra i obraz sterowników (ADR 0134)
Sterowniki zależne od konkretnego sprzętu (karty graficzne `i915`/`amdgpu`, sieciowe poza kartami maszyn wirtualnych, Wi-Fi, Bluetooth, dźwięk HD Audio i AMD ACP, gładziki I2C, kontrolery ACPI/WMI laptopów, KVM) są budowane jako podpisane moduły `.ko` i wraz z plikami od producentów kart (`firmware/`) oraz bazą `regulatory.db` trafiają do obrazu `sterowniki.img` (SquashFS + `dm-verity`) w miejscu A/B. W samym `k1.efi` zostają wyłącznie sterowniki rozruchowe i maszyn wirtualnych (`simpledrm`, `bochs`, `vmwgfx`, cztery karty sieciowe VM, `snd_intel8x0`, SATA/NVMe/USB/HID/PS2/SD, GPT, SquashFS, `dm-verity`, TPM) oraz mikrokod procesorów. Jądro wymusza podpis RSA-2048 + SHA-512 kluczem z `K1_KLUCZ_PODPISU` (`CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_STRICT_MODULE_RWX=y`, `CONFIG_MODULE_UNLOAD=n`), a moduły ładuje wyłącznie izolowany `/rdzen/system/ladowacz` (`docs/komponenty/ladowacz.md`).

## Wywołania systemowe usunięte z jądra (test: `t_syscalls`)
`delete_module`, `kexec_load`, `kexec_file_load`, `io_uring_setup`, `bpf`,
`userfaultfd`, `modify_ldt`, `iopl`, `ioperm` → `ENOSYS`. `init_module` i `finit_module` wymagają ważnego podpisu K1 (`CONFIG_MODULE_SIG_FORCE=y`; niepodpisany albo zmieniony moduł → `EKEYREJECTED`, test `t_moduly`) i są zablokowane w seccomp wszędzie poza `ladowacz` (który ma wyłącznie `finit_module` z `flags == 0`). Gniazda `AF_INET6` → `EAFNOSUPPORT`; `AF_INET` (od 0.9.0) i UNIX
są (UNIX od 0.3 — kanały między usługami, ADR 0007), a `socket` i `socketpair` blokuje seccomp każdej klatki (`t_proby`:
`AF_INET`, `AF_PACKET`, `AF_NETLINK`) — gniazdo sieciowe otwiera tylko nadzorca (ADR 0039).

## Obsługa błędów
`panic=-1 oops=panic` — błąd jądra kończy się restartem, nie pracą w niepewnym stanie.

## Powierzchnia ataku (najważniejsze)
Parser SquashFS (od 0.6.3 obraz sprawdzany przez dm-verity), wywołania systemowe dostępne dla procesów
(zawężane przez seccomp od 0.3), sterowniki virtio, ACPI (dane z firmware), `perf_event_open`;
od 0.5.2: urządzenia USB podłączane z zewnątrz (deskryptory USB, raporty HID, komendy mass storage)
i parser GPT obcych nośników (RYZYKA R33–R34); od 0.9.1: stos 802.11 (cfg80211, mac80211), sterowniki kart Wi-Fi
i pliki producentów działające w karcie (RYZYKA R70–R72); od 0.9.0: stos IPv4 i sterowniki kart sieciowych — pakiety od każdego
w tej samej sieci, przejściówki USB–Ethernet (RYZYKA R66, R67; test z zewnątrz `scripts/test-siec.sh`). Dzięki modularności (ADR 0134) na danym komputerze do jądra ładują się tylko sterowniki wykrytego w nim sprzętu.

## Testy
`scripts/sprawdz-konfiguracje-jadra.sh` (każdy build), `scripts/sprawdz-kspp.sh` (przy zmianie
wersji), w systemie: `testy/system/t_system.c` (LSM, lockdown, Landlock, usunięte syscalle, sysctl) i `testy/system/t_moduly.c` (podpisy modułów, klatka `ladowacz`, `sterowniki.img`).

## Zamknięte jądro `k1.efi` (0.7.0, ADR 0022)
Wydania (pendrive, dysk, ISO) uruchamiają `k1.efi`: to samo jądro z `k1.config` plus `jadro/k1-zamkniete.config`
— `CMDLINE_BOOL` + `CMDLINE_OVERRIDE` (linia z `jadro/cmdline-wydanie` — do 0.12.3 z `jadro/cmdline`; `k1.rdzen=wbudowany`,
`k1.rdzen_skrot`, `noinitrd`, `quiet loglevel=7`) i `INITRAMFS_SOURCE` (initramfs + `rdzen.squashfs`, bez osobnej kompresji). Podpisane do Secure
Boot (`sbsign`, RSA-2048 z `narzedzia/klucz_sb.py`, zegar zamrożony `faketime` — powtarzalne). Bez protokołu „EFI
handover” (wyłączony) i z `noinitrd` program ładujący nie ma jak podać initrd — sprawdzone w QEMU z GRUB-em
Ubuntu. Budowane w tym samym katalogu co jądro deweloperskie (`bzImage`, które zostaje dla testów `test-m1`).
`CONFIG_EFIVAR_FS=y` (0.7.0): zmienne UEFI dla nadzorcy (stan Secure Boot, wpisanie klucza K1).
Od 0.13.0 krok 2 (ADR 0057) `k1-zamkniete.config` dodaje `EFI_SBAT_FILE`: sekcja `.sbat` z wierszem
`k1,<generacja>,Kons K1,k1,<wersja>,…` (generacja — `K1_GENERACJA` w `src/wspolne/k1_tpm.h`; plik CSV robi
`scripts/zbuduj-k1efi.sh`). Shim sprawdza SBAT obrazu od GRUB-a tylko, gdy sekcja jest, a generacji „k1” w swojej
`SbatLevel` nie ma — odwołanie starszych wersji robi więc TPM (nadzorca); sekcja czeka na własny shim.
Od 0.13.0 krok 4 (ADR 0059) `scripts/zbuduj-k1efi.sh` składa dwa pliki z tej samej konfiguracji: `k1.efi` (wydanie,
`console=ttynull`) i `k1-test.efi` (ta sama linia z dopiskiem `console=ttyS0 panic=-1` — kopia testowa wydania, tylko do obrazów
`k1-<wersja>-test.iso` i `-test-usb.img`, nigdy w wydaniu); moduły testowe (`mac80211_hwsim`, `hci_vhci`) trafiają wyłącznie do `sterowniki-test.img`, nie do produkcyjnego `sterowniki.img`.

## TPM (0.13.0 krok 2, ADR 0057)
`TCG_TPM`, `TCG_TIS` (TPM 2.0 przez FIFO, ACPI `MSFT0101`; w testach QEMU `tpm-tis` z swtpm), `TCG_CRB` (TPM w firmware
Intela — PTT, IdeaPad 110). Bez `PNP`, więc TPM 1.2 (X230: `PNP0C31`/`IFX0102` — tylko przez `tpm_tis_pnp`) nie jest
widoczny — K1 i tak korzysta tylko z TPM 2.0. Bez `HW_RANDOM_TPM` (`HW_RANDOM` wyłączone) i `TCG_TPM2_HMAC` (domyślnie
nie). Jądro przy starcie wysyła TPM-owi `Startup`, gdy firmware tego nie zrobiło, i czyta jego banki PCR; poza tym
z TPM rozmawia tylko nadzorca (`/dev/tpm0`).

