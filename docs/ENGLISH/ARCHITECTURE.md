[Polski](../ARCHITEKTURA.md) | **English**

# K1 Architecture - How It Is Built

Specification (what and why): [`SPEC.md`](../SPEC.md). Decisions: [`adr/`](../adr/README.md).
This file describes the **current state**: repository map, build and boot flow, and conventions.

## In One Sentence
K1 = Linux kernel (our own minimal configuration) + our initramfs, init, supervisor (`nadzorca`), graphics and input services, desktop and applications, all written in C (statically linked with musl), with every service in its own sandbox.
It runs from a USB stick and from a laptop disk, in virtual machines (ISO) and in QEMU tests. There is no Linux distribution, shell or shared libraries. Third-party applications (such as the browser) run in zones; micro-virtual machines with their own kernel.

## Repository Map

One row per directory. Details of each component (modules, channels, sandboxes, tests) are in its description under `docs/komponenty/`; a summary for assistants is in `AGENTS.md` §3, and individual modules are listed in `docs/MAPA-KODU.md`.

| Path | What is here |
|---|---|
| `VERSION`, `CHANGELOG.md` | K1 version (SemVer) and change history (each entry has an “Opis w K1:” line, shown in Settings → Updates) |
| `Makefile` | builds K1 programs (musl) and host tests; lists of tests `TESTY_HOST` and fuzzers `FUZZ` |
| `src/wspolne/` | shared code: **`k1_uslugi.h` — the single source of truth for services `K1_SYSTEM`, applications `K1_APLIKACJE` and zones `K1_STREFY`** (a new service or app = one row), service protocol `k1_komunikat` (validation per channel in `k1_kom_<kanał>.c`), channels, sandbox, logging, fixed-layout formats (K1-EFI, manifest, announcement, update package, screen description), vault client, file types `K1_TYPY`, SHA-256, AES, SHA-1 |
| `src/initramfs/`, `src/init/`, `src/ladowacz/` | `/init` in initramfs (mounts the core via dm-verity, switches root), `/rdzen/init` — PID 1 (`docs/komponenty/initramfs.md`, `init.md`), and `/rdzen/system/ladowacz` — isolated loader of signed kernel modules (`ladowacz.md`, ADR 0134) |
| `src/nadzorca/` | `/rdzen/system/nadzorca` — supervisor: runs services and applications in sandboxes (`KLATKA_<NAZWA>` in `profile.c`), channels (`kanaly.h`), devices, networking, zones, updates (`docs/komponenty/nadzorca.md`) |
| `src/ekran/`, `src/grafika/`, `src/wejscie/` | the only process with DRM/KMS (window compositing, cursor, zone frames, screen description for tests), renderer and `K1_*` palette, keyboard/mouse/touchpad (`ekran.md`, `wejscie.md`) |
| `src/gui/`, `src/logowanie/` | desktop: bars, Start menu, icons, pop-ups, window switcher (`gui.md`); password screen (`logowanie.md`) |
| `src/przybornik/` | application window toolkit: drawing, text, `K1_IK_*` icons, buttons, menus, drag-and-drop, selection (`aplikacje.md`) |
| `src/aplikacje/` | `/rdzen/aplikacje/<program>` — built-in applications from `K1_APLIKACJE`: Clock, Notes, Settings, Resources, Installer, Calculator, Files, File picker, Viewer, Store, Music (`aplikacje.md`, `ustawienia.md`, `zasoby.md`, `pliki.md`) |
| `src/skarbiec/` | `/rdzen/system/skarbiec` — vault: encrypted data on the “K1-DANE” partition (format 2, ADR 0036), files and folders, zone disks (`skarbiec.md`) |
| `src/instalator/` | `/rdzen/system/instalator` — disk writer: installation to disk (GPT), updates from a USB stick and over the network, boot files (`instalator.md`, `aktualizacja.md`) |
| `src/siec/` | `/rdzen/system/siec` — DHCP, clock from the internet, Wi-Fi (network descriptors, WPA2 authentication, remembered networks); sockets and cards are opened by `nadzorca` (`siec.md`) |
| `src/dzwiek/` | `/rdzen/system/dzwiek` — the only process with the sound card: client mixing, headphones, equaliser, Kons Spatial Audio, microphone (`dzwiek.md`) |
| `src/bluetooth/` | `/rdzen/system/bluetooth` — wireless keyboards, mice, headphones and speakers: pairing, devices, SBC audio (`bluetooth.md`) |
| `src/strefa/` | `/rdzen/system/strefa` — VMM for a single zone (KVM, virtio, window, the pages' connections) and `gosc/` — our programs inside the zone: `/init`, Wayland compositor, relay (`przekaznik`), update downloader (`strefa.md`, `strefa-srodek.md`, `strefa-komunikaty.md`, `raptor-bridge.md`, `szybka-grafika.md`) |
| `src/lacznik/` | `/rdzen/system/lacznik` — reads for the VMM what a page's connection asks for and the DNS answers; one process per zone (`lacznik.md`, ADR 0124) |
| `src/zwiadowca/` | reads for `nadzorca` what K1 did not create: the K1-EFI partition, the partition table, UEFI boot entries; one sandboxed process per question (`zwiadowca.md`, ADR 0122) |
| `src/czytnik/`, `src/pisarz/`, `src/dekoder/`, `src/dekoder_muzyki/` | USB stick reader for Files and for files opened straight from the stick (FAT, exFAT, NTFS; read-only), writing to a stick after a user gesture (FAT16, FAT32, exFAT), single image → pixels and single music file → metadata or F32 48 kHz samples, each in its own sandbox (`czytnik.md`, `pisarz.md`, `dekoder.md`, `dekoder_muzyki.md`) |
| `src/filmy/` | video decoder (`filmy`): video from a zone → graphics card (VA-API, i965) → NV12 frames, one per zone, in a sandbox (`filmy.md`) |
| `src/posrednik/` | graphics broker (`posrednik`): native context bridge requests from a zone → validated field by field → graphics card (i915 or amdgpu), one per zone, in a sandbox (`posrednik.md`) |
| `src/zewnetrzne/` | Monocypher, Wuffs, dr_libs/stb_vorbis (`muzyka/`, for `dekoder_muzyki`) and fortify-headers, plus source checksums for the video decoder libraries (`va/zrodla.txt`: libva, i965, libdrm — built by `zbuduj-va.sh`), Mesa for zones (`mesa/zrodla.txt`, `zbuduj-mese.sh`) and FFmpeg for zones (`ffmpeg/zrodla.txt`, `zbuduj-ffmpeg.sh`) — the last two live in the zone image, not in K1 — the only third-party code in K1 programs (`docs/ZALEZNOSCI.md`) |
| `jadro/` | kernel version (`wersja.env`, also updated by the robot), configuration fragments (`k1.config`, `k1-zamkniete.config`, `strefa.config`), lists of deliberately rejected options, hardware firmware files, PGP keys (`jadro/README.md`, `docs/komponenty/jadro.md`) |
| `musl/` | C library for K1 programs: version and checksum, PGP key, patches (`musl/README.md`) |
| `strefy/` | zone images: Debian package tables with checksums — base image (`baza.txt`), browser layer (`przegladarka.txt`) and Store application layers (`discord.txt`, `spotify.txt`, `libreoffice.txt`; ADR 0066 — also updated by the robot), Firefox settings, archive keys (`strefy/README.md`) |
| `narzedzia/` | host build tools: fonts → bitmaps, the file of spare characters, GRUB boot splash and key card, signing manifests and release announcements, Secure Boot key, module signing key (`klucz_modulow.py`) and `K1M1` module index (`indeks_modulow.py`) |
| `testy/host/`, `testy/system/`, `testy/qemu/` | host tests and fuzzing; in-system test runner (test image); QEMU test library `k1qemu.py` (`docs/TESTY.md`) |
| `testy/wzorce/`, `testy/stanowisko/`, `testy/acpi/` | reference screenshots of K1 windows (updated by `scripts/przyjmij-wzorce.sh` after the owner's “OK”); host workbench (Firefox with the zone compositor); simulated battery for QEMU |
| `scripts/` | build, QEMU, tests, checks, robot (below) |
| `docs/` | SPEC, ADRs, this file, `DO_ZROBIENIA.txt` (roadmap), version plans, TESTY, SLOWNIK, WYGLAD, ZALEZNOSCI, RYZYKA, `INSTRUKCJA.md` (running, installation, building), `komponenty/`, `obrazy/` (the logo and screenshots of the README), `ENGLISH/` (English translations); closed plans up to 0.19.0 are in the previous repository (Conrad3k/Kons-OS) |
| `AGENTS.md`, `CLAUDE.md`, `.claude/skills/kons-dev/` | rules for assistants (Claude, Codex and others) and repository development guide |
| `.github/workflows/` | `k1.yml` — CI: on a PR with the `testy` label, full build and tests; on `main` and `beta`, build and release only (tag, ISO, USB image, announcement, update package) when `VERSION` has a new version; `sklep.yml` — “Store apps”: application layers and catalogue in the `k1-sklep` release (`docs/komponenty/sklep.md`); `ogloszenie.yml` — daily refresh of announcements for both channels; `robot.yml` — K1 robot, `robot-aplikacje.yml` — Store app robot (`docs/komponenty/robot.md`); `fuzzing.yml` — fuzzing of every parser each night (`docs/TESTY.md`); `sprzatanie-artefaktow.yml`, `sprzatanie-przebiegow.yml` (`docs/komponenty/sprzatanie.md`) |
| `.github/ISSUE_TEMPLATE/`, `.github/pull_request_template.md` | issue templates (Test feedback, Bug, Idea) and PR template with the “Drzwi w jedną stronę” (One-way doors) section (ADR 0090) |
| `build/` | everything generated during the build (ignored by git) |

### Scripts

| Script | What it does |
|---|---|
| `przygotuj-srodowisko.sh` | installs Ubuntu packages needed for building and testing |
| `zbuduj.sh` | everything: `zbuduj-jadro.sh`, `zbuduj-musl.sh`, `zbuduj-obraz.sh` (which calls `zbuduj-mese.sh`, `zbuduj-ffmpeg.sh`, `zbuduj-strefe.sh` and `zbuduj-sterowniki.sh`), `zbuduj-k1efi.sh`, `zbuduj-iso.sh`, `zbuduj-usb.sh`, as well as `zbuduj-iso.sh --test` and `zbuduj-usb.sh --test` (release test build: images with `k1-test.efi`) |
| `zbuduj-musl.sh` | musl for K1 programs: download (checksum, PGP signature), patches, build → `build/musl` |
| `zbuduj-mese.sh` | Mesa for the browser zone (fast graphics): sources and meson with checksums in `src/zewnetrzne/mesa/zrodla.txt`; stage 1 — `mesa_clc` with LLVM 18 (build-time only), stage 2 — static libdrm_amdgpu 2.4.134, stage 3 — iris with `intel-virtio-experimental` and radeonsi with `amdgpu-virtio` (ADR 0079), EGL, GBM, without LLVM → `build/mesa/inst`; skips rebuilding when the stamp matches (cached in PR CI) |
| `zbuduj-ffmpeg.sh` | FFmpeg for the browser zone (ADR 0063 item 7): sources with checksum in `src/zewnetrzne/ffmpeg/zrodla.txt`; only `libavcodec.so.61` and `libavutil.so.59` (H.264, AAC, VA-API, LGPL, no executables) → `build/ffmpeg/inst`; ~1–2 min, skips rebuilding when the stamp matches |
| `zbuduj-va.sh` | video decoder libraries: libdrm, libva, i965 from Debian packages (checksums in `src/zewnetrzne/va/zrodla.txt`), built statically with our musl → `build/va`; called by `make` |
| `zbuduj-strefe.sh` | zone base image and browser layer from Debian packages in `strefy/baza.txt` and `strefy/przegladarka.txt` (with checksums) |
| `zbuduj-sterowniki.sh` | (ADR 0134) builds `sterowniki.img` (and `sterowniki-test.img` with test-only `mac80211_hwsim` and `hci_vhci`): signed `.ko` modules, binary `K1M1` `indeks.bin`, and card firmware (`firmware/`) in SquashFS + `dm-verity` |
| `odswiez-strefe.py` | refreshes zone package tables (`strefy/baza.txt`, `strefy/przegladarka.txt`, Store application layers — `strefy/discord.txt` and others) with the latest versions from Debian; `--tylko-aplikacje` refreshes only application layers against the current base (versioned dependencies checked against the base versions); used by both robots |
| `aplikacje-sklepu.py` | Store applications with a layer to build: zone number and image from `K1_STREFY` (`SKLEP` rows with a `strefy/<obraz>.txt` table; `--warstwy` also includes English `<obraz>-en`, ADR 0103) — used by `zbuduj-strefe.sh`, `zbuduj-aplikacje.sh`, `wersje-aplikacji.py` and `katalog-sklepu.py` |
| `zgodnosc-bazy.py` | (ADR 0073) **base compatibility**: SHA-256 of the Debian release and package names in `strefy/baza.txt` — used by `zbuduj-obraz.sh` (core `/rdzen/strefy/baza.zgodnosc`, test catalogues), `zbuduj-aplikacje.sh` and `robot.sh` |
| `sprawdz-aplikacje.py` | (ADR 0097) **application completeness** for Store apps: reports which rows and files are missing for an app in `K1_STREFY` (packages, version, program, icon, texts, test, docs) and where to add them; invoked by `sprawdz-czytelnosc.py` |
| `sprawdz-karty.py` | (ADR 0126) **graphics card families**: reports what a family with a bridge in `K1_RODZINY_KART` is missing (kernel driver, request format, broker file, ioctl list, capset, tests, docs) and where to add it; finds code that knows about a card outside the table; `--plan <driver>` lists all the work for a family without a bridge; invoked by `sprawdz-czytelnosc.py` |
| `wersje-aplikacji.py` | (ADR 0094) **application versions** for Store apps — table `strefy/sklep.txt` (image, version, oldest supported K1 version, package table hash): list, `--sprawdz` (package table cannot change without bumping the app version — also `sprawdz-czytelnosc` item 15), `--nowa OBRAZ [WERSJA]` (robot: PATCH + 1) |
| `zbuduj-aplikacje.sh` | (ADR 0094) builds only Store application layers for the “Store apps” workflow: kernel headers, musl, zone programs, Mesa, FFmpeg, `zbuduj-strefe.sh`, base compatibility → `build/wynik/k1-sklep-<obraz>.img` + `.img.linia` and `strefa-baza.zgodnosc` (without building the kernel or K1 image) |
| `katalog-sklepu.py` | (ADR 0094) Store catalogue for a channel in the `k1-sklep` release: `plan` (apps missing an entry for their version and the tree's base compatibility), `zloz` (rebuilds the catalogue: new entries, at most two older compatibilities, signs it; prints images to upload; with `en` — English catalogue based on the default one), `odbij` (mirrors Main entries into the Beta catalogue without rolling back versions), `sprzataj` (removes images unreferenced for more than 8 days); uses `narzedzia/wydanie` (`sklep`, `pokaz-sklep`) |
| `zbuduj-k1efi.sh` | sealed kernel `k1.efi` (command line from `jadro/cmdline-wydanie` and core embedded inside), Secure Boot signature (ADR 0022); ADR 0059: also builds `k1-test.efi` with `console=ttyS0` — only for release test builds |
| `zbuduj-usb.sh` | USB stick image: K1-EFI in format 2 (A/B, grubenv, layout block) + K1-DANE (ADR 0016, 0022); `--test`: `k1-<wersja>-test-usb.img` with `k1-test.efi` (without update package or announcements) |
| `zbuduj-iso.sh`, `plyta.py` | (ADR 0010, 0136) ISO image: GRUB (UEFI/BIOS) and the whole K1-EFI partition of the USB image without its empty places — K1 starts, installs and opens the Browser from a disc; `plyta.py` splits the partition and checks the finished ISO; `--test`: `k1-<wersja>-test.iso` with `k1-test.efi` |
| `zbuduj-jadro.sh` | downloads the kernel (checksum + PGP signature), configures it, verifies the fragment, compiles `bzImage` and `.ko` modules, and signs them with K1's key |
| `zbuduj-obraz.sh` | compiles programs, checks binaries, assembles `initramfs.cpio`, SquashFS images and `sterowniki.img` |
| `uruchom-qemu.sh` | runs K1 in QEMU (serial log to file, monitor to socket); `--iso FILE [--uefi] [--vga virtio]` — boot from ISO; `--sterowniki FILE\|-` — drivers image on virtio disk (`0x18`) |
| `zrzut-ekranu.sh` | captures a screenshot of a running VM (PNG) |
| `testy.sh`, `test-*.sh` (including `test-ratunek.sh`, `test-tpm.sh`, `test-wydanie.sh`, `test-obok.sh`, `test-powrot.sh`, `test-powitanie.sh`, `test-jezyk.sh`), `stanowisko.sh`, `arkusz-wzorcow.py`, `przyjmij-wzorce.sh` | tests (what CI runs) — what each script verifies: [`docs/TESTY.md`](../TESTY.md) |
| `robot.sh`, `porownaj-jadro.sh` | update robot (ADR 0047): new kernel and zone packages, configuration comparison for a new kernel series (`docs/komponenty/robot.md`) |
| `robot-aplikacje.sh` | (ADR 0094) Store application robot (`robot-aplikacje.yml`): refreshes app package tables on the current base image, bumps app version on change, opens an Issue on error — without a new K1 release (`docs/komponenty/robot.md`) |
| `nazwy-kart.py` | `src/zewnetrzne/karty/amdgpu.ids` (from libdrm, unmodified) → `amdgpu_ids.h` for graphics card names in Resources; run manually after updating the file (`src/zewnetrzne/karty/README.md`), consistency checked by `test_modele` |
| `jezyki.py` | (ADR 0100) Polish and English UI texts: `sprawdz` (every user-visible text has a pair in `jezyki/angielski/` and matching format specifiers — also called by `sprawdz-czytelnosc.py`), `brakuje` (ready-to-paste missing entries), `generuj` (builds the lookup table for programs) |
| `opisy-wersji.py` | extracts “Opis w K1:” from `CHANGELOG.md` for release announcements (ADR 0046); verifies that every entry since 0.10.5 has one and, since 0.30.0, begins with the description in English; `--galaz`: Main announcements omit “BETA” entries (ADR 0090) |
| `nastepna-wersja.sh` | (ADR 0090) next free number in the current MINOR — shared counter across both channels: tags `k1-v<MINOR>.*` and `VERSION` on `main` and `beta` |
| `pliki-wydania.sh`, `notatki-wydania.py` | release files, title and GitHub release notes for `k1.yml` (English first, Polish below) — Main and Beta (title with “BETA”, without format-1 announcement; Beta announcement and catalogue also go to `k1-galaz-beta`) |
| `synchronizuj-bete.sh`, `scal-galezie.py`, `beta-rowna-glownej.sh` | (ADR 0090, D6) start of a Beta session: creates a working branch from `origin/beta` + merges `origin/main` while resolving `VERSION` (higher version) and `CHANGELOG.md` (ordered by version number) conflicts; checks for the robot whether Beta has any changes ahead of Main |
| `oprogramowanie-kart.sh` | hardware firmware files and wireless regulatory database (table `jadro/oprogramowanie-kart.txt`, SHA-256 checksums): CPU microcode into the kernel, card firmware into `sterowniki.img` |
| `pliki-wzmacniaczy.py` | (ADR 0138) writes the table `jadro/pliki-wzmacniaczy.txt` anew — files of the speaker amplifiers of laptops (several hundred models) from an unpacked linux-firmware release |
| `mikrokod-intela.sh` | Intel processor microcode for the kernel from Debian's package (table `jadro/mikrokod-intela.txt`, version and checksum in `jadro/wersja.env`; ADR 0119) |
| `latki-jadra.sh` | applies K1's patches from `jadro/latki/` to the kernel sources; leaves out one that does not fit, with a warning for the robot (ADR 0119) |
| `uslugi-systemu.sh` | list of system service names from `K1_SYSTEM` (for `Makefile` and `zbuduj-obraz.sh` — single list) |
| `ppm-na-png.py` | host graphics preview: PPM → PNG |
| `sprawdz-binaria.sh`, `sprawdz-konfiguracje-jadra.sh`, `sprawdz-kspp.sh` | security checks |
| `sprawdz-ioctle.py` | compares GPU `ioctl` whitelists in sandboxes (`src/nadzorca/ioctle_karty.h`) against what `ekran`, `filmy` and `posrednik` actually call in code — on every image build (ADR 0097) |
| `sprawdz-wywolania.py` | compares syscall and `ioctl` lists of `nadzorca`, `ladowacz` and PID 1 (`wywolania.h`) against what their code actually uses — on every image build (ADR 0112, 0134) |
| `sprawdz-powtarzalnosc.sh` | runs a second build in a separate directory and compares checksums (reproducibility) |
| `sprawdz-czytelnosc.py` | readability rules (`AGENTS.md`): file and function size limits, docs for every service, app and message, “Temporary” entries, ADR index, existing paths in docs, every script/test/fuzzer documented, version state in the manual (`docs/INSTRUKCJA.md`) and roadmap, `AGENTS.md` guide aligned with the skill, impersonal documentation — first step of `test-m1.sh` |
| `wspolne.sh` | shared script helpers: `make_jadra` (make in kernel dir), `grub_poczatek` (header of every `grub.cfg`), `verity`, `obraz_fat`, `efi_podpisane`, `bateria_aml`, `zamknij_qemu` (shuts down test VM), `log_k1` (log stripped of kernel messages interleaved mid-line) |

## How the Image Is Built

```
jadro/wersja.env ──► download + SHA-256 + PGP signature ──► allnoconfig + jadro/k1.config ──► bzImage + signed .ko
                                                          └► allnoconfig + jadro/strefa.config ──► strefa-jadro ──► /rdzen/strefy/jadro
                                                            (verifies every option)        └► UAPI headers, gen_init_cpio
IBM Plex (fonts-ibm-plex) ──► narzedzia/czcionki.c (FreeType, host; styles × scales, ADR 0089) ──► build/gen/k1_czcionki_dane.c
IBM Plex + strefy/czcionki.txt (Noto Sans CJK, Noto Color Emoji) ──► narzedzia/znaki.c (host, ADR 0123) ──► /rdzen/czcionki/znaki
musl/wersja.env ──► download + SHA-256 + PGP signature + musl/latki ──► build/musl (libc.a, musl-gcc)
src/ ──► build/musl/bin/musl-gcc (static-pie, SPEC §11 flags, _FORTIFY_SOURCE=3 from src/zewnetrzne/fortify-headers)
         ──► k1-initramfs, init, ladowacz, nadzorca, services from K1_SYSTEM, apps from K1_APLIKACJE, k1-test-systemu
         ──► ELF and fortify trap checks (sprawdz-binaria.sh)
                     initramfs.cpio  ◄── /init (k1-initramfs)
                     sterowniki.img  ◄── signed .ko + indeks.bin (K1M1) + firmware/ (SquashFS zstd + dm-verity, ADR 0134)
                     rdzen.squashfs  ◄── init, system/{nadzorca, ladowacz + services from K1_SYSTEM}, aplikacje/{from K1_APLIKACJE},
                                         directories jadro/{dev,proc,sys,sterowniki} + jadro/sterowniki.skrot, strefy/{jadro, baza.skrot,
                                         baza.zgodnosc, przegladarka.skrot (ADR 0050, 0066, 0073), dysk.img — empty zone disk, mke2fs at build time}
                     strefa-baza.img, strefa-przegladarka.img, strefa-<aplikacja>.img ◄── Debian packages + gosc,
                                         kompozytor, przekaznik, agent + our Mesa and FFmpeg (SquashFS zstd, 128 KiB blocks)
                                         + dm-verity tree; drivers, base and browser in slot A/B after k1.efi, Store apps
                                         in releases and in the vault
                     rdzen-test.squashfs ◄── + system/test-systemu (+ file with “#!” and unsigned .ko for negative tests)
                     k1.efi ◄── same kernel + built-in command line (noinitrd) + initramfs with rdzen.squashfs,
                                Secure Boot signature (key from K1_KLUCZ_PODPISU; without it — developer key)
                     k1-<wersja>.iso ◄── GRUB (UEFI + BIOS) + the whole K1-EFI of the USB image without its empty places (/k1/a.img,
                                         /k1/reszta.img) and the block "K1P1", which says where its parts lie (ADR 0136)
                     k1-<wersja>-usb.img ◄── GPT: K1-EFI 1600 MiB (shim, GRUB, MokManager, grubenv, /k1/a.img = FAT with k1.efi
                                                  + sterowniki.img + base image + browser layer with dm-verity trees; /k1/b.img;
                                                  768 MiB slots) + K1-DANE; on disk K1-EFI is 3 GiB (with staging area)
                                                  + K1-DANE
                     k1-<wersja>-test.iso, k1-<wersja>-test-usb.img ◄── same with k1-test.efi (serial port log;
                                                  ADR 0059) — QEMU tests only, never released
```
Outputs go to `build/wynik/` (+ `SHA256SUMS`, `srodowisko.txt`). The build is reproducible: fixed `SOURCE_DATE_EPOCH` (last commit timestamp), fixed kernel build metadata, `-frandom-seed`.
**Build channel** (ADR 0090 item 6): the `K1_GALAZ` variable (`glowna` — default — or `beta`; set by CI, never committed in a file) reaches programs as `K1_GALAZ_BUDOWY` (0 / 1, `Makefile`, `build/gen/galaz` — changing channel rebuilds programs) and the release tool (`--galaz`: sets the channel flag in the announcement and Store catalogue; Beta releases omit format-1 `k1-ogloszenie.bin`). Reproducibility is verified separately for each channel (`K1_GALAZ=beta scripts/zbuduj.sh && K1_GALAZ=beta scripts/sprawdz-powtarzalnosc.sh`).

## How the System Boots

```
QEMU (-kernel bzImage -initrd initramfs.cpio, virtio disk = rdzen.squashfs) — tests
  or ISO: firmware (UEFI/BIOS) → GRUB (graphics mode) → k1.efi
  or USB stick / disk: UEFI → shim (MS) → GRUB (Canonical) → grubenv (slot A/B, one-shot trial) →
       (Secure Boot does not know K1's key → key card and MokManager, ADR 0108) →
       loopback /k1/<slot>.img → k1.efi (with Secure Boot: signature verified by shim, K1 key in MOK)
       (ADR 0058): 1 s for Esc → menu (K1, rescue mode, previous version); two starts without a frame
       (k1_licznik) → menu with rescue mode; rescue mode = same k1.efi with k1_tryb=r in grubenv
 └─ Linux kernel 7.3 ─── opens /dev/console in initramfs, starts /init (console: tests — serial port ttyS0; release —
                         ttynull, nothing external, ADR 0059; PID 1 fatal error → crash screen: kernel panic
                         with K1 message on display, reboot after 60 s)
     └─ k1-initramfs (PID 1)
          /proc/cmdline → k1.rdzen=/dev/vda or =wbudowany (/rdzen.squashfs via loop) (validated)
          tmpfs → new root: aplikacje/ dane_uzytkownika/ rdzen/
          SquashFS via dm-verity (root hash from command line) → /rdzen (ro) ; root → ro ;
          wipe initramfs ; MS_MOVE + chroot
          execve /rdzen/init
     └─ /rdzen/init (PID 1)
          security sysctls → mounts /rdzen/jadro/{dev,proc,sys}, cgroup2, /dane_uzytkownika
          “K1: init OK” → /rdzen/system/nadzorca → signal loop (orphans, shutdown)
     └─ nadzorca (root in its own sandbox; ADR 0007, 0112) — every service sandboxed: UID, 0 capabilities, NO_NEW_PRIVS,
        │  Landlock with no paths, seccomp, cgroup; fd 0/1 = /dev/null, fd 2 = log pipe → nadzorca → console;
        │  fd 3 = channel from nadzorca (display client: to ekran), next fds = channels from the service row (k1_uslugi.h)
          ├─ ladowacz (uid 116; ADR 0134) — spawned before nadzorca's sandbox closes: mounts sterowniki.img (dm-verity) on
          │  /rdzen/jadro/sterowniki, locks its own sandbox (only CAP_SYS_MODULE), and loads signed kernel modules;
          │  in rescue mode or without the image it writes kernel.modules_disabled=1 and exits
          ├─ skarbiec (uid 103) — K1-DANE partition (encrypted data; nadzorca waits up to 3 s, up to 15 s with a USB stick), then
          ├─ ekran (101; graphics card, window compositing) → wejscie (100; keyboard, mouse)
          ├─ gui (102; desktop) or logowanie (104), when a password is set
          │  [rescue mode (ADR 0058): only ekran, wejscie and rescue screen (logowanie --ratunek);
          │   report to USB stick is written by instalator (105)]
          ├─ siec (108) at startup: address from router, clock from internet, Wi-Fi
          ├─ dzwiek (111) at startup: the only process with the sound card, client mixing, headphones, microphone (ADR 0054, 0065)
          ├─ bluetooth (115) at startup: waits for an adapter, pairs and connects devices, sockets opened by nadzorca (ADR 0127)
          ├─ on request from gui: apps from K1_APLIKACJE (UID 200+); zones (300+, VMM — browser and Store apps);
          │  instalator (105) on request from Installer or Settings → Updates (also after downloading a network update);
          │  czytnik (106, one per USB stick) on request from Files; dekoder (107, single image) on request from Files or Viewer;
          │  dekoder_muzyki (112, single music file) on request from Music (ADR 0084);
          │  download zone (headless) — checking and downloading updates and Store images (aktualizacja.c, sklep.c)
          ├─ filmy (109) and posrednik (110) at startup: one-time probe of GPU capabilities (Settings); for a zone
          │  with the switch on — video decoder (400 + nr) and graphics broker (500 + nr) for that zone, the only
          │  processes given the GPU render node (ADR 0049, 0079)
          restart on crash (0.2/1/2/4/4 s, max 5 per minute); ekran exit → restart clients;
          A/B boot confirmation (rozruch.c): 15 s of desktop or password screen, counted from the first displayed frame
          (EKRAN_OBRAZ)
          details (channels, descriptors, startup stages): docs/komponenty/nadzorca.md
          [test image: test-systemu (root, fd 3: test channel) → when it finishes, nadzorca exits]
```
Details and mount table: ADR 0004. Error handling: ADR 0005.

### Who Waits for What at Startup
Components start in parallel, and the kernel adds devices whenever it detects them. The rule (ADR 0098): **wait for a state or an event, with time only as an upper bound** — and every wait has a row here. `nadzorca` starts listening to kernel events (`uevent`) before inspecting devices for the first time and before starting services; a waiting service is woken immediately (`uslugi_obudz`).

| Who | Waits for | Woken by | Maximum wait | If it times out |
|---|---|---|---|---|
| `k1-initramfs` (`k1_czekaj_na_wezel`) | block device with the core and its dm-verity | every 0.1 s | 10 s | crash screen |
| `nadzorca`, before services (`ratunek.c`) | boot medium from which K1 started (rescue mode flag) | every 0.2 s | 3 s, UEFI only | normal boot |
| `nadzorca`, before services (`tpm.c`) | TPM reply | reply | 5 s | boot without TPM |
| `nadzorca`, before services (`ladowacz.c`) | mounting `sterowniki.img` and `modalias` scan (or `modules_disabled=1` log without the image) | `ladowacz` reply / uevent (50 ms quiet between passes) | up to 6 passes, 20 s per batch (without image: 2 s for log) | boot on built-in drivers |
| `skarbiec` (`czekaj_na_dane`) | K1-DANE partition | disk event, every 0.25 s | 3 s since kernel boot; 15 s if a USB stick is present without its block device yet | data in memory; a partition found within 120 s restarts `skarbiec` |
| `ekran` (`start_ekran`) | stage after `skarbiec` | stage change | — (`skarbiec` has its own bound) | — |
| `ekran` (`otworz_karte`) | graphics card with the display or the boot framebuffer | card event | 1.5 s, then any card | log entry after 5 s and retry every 4 s |
| `wejscie`, `gui`, `logowanie` | running `ekran` | its start | — | — |
| new windowed program: desktop, password screen, app (`powitaj_nowych` in `ekran`) | display size: saved settings and their resolution | `skarbiec` reply, mode change | 2 s | `ekran` greets it with the current size |
| `wejscie` (`wejscia_czekamy`) | first keyboard, mouse or other input device | input event | 2 s | starts without devices; the first device restarts it |
| `gui` | “desktop” stage: `skarbiec` reported the vault is open | stage change | 20 s without word from `skarbiec` | desktop starts anyway |
| `dzwiek` (`dzwiek_karta.c`) | sound card with an analogue output and its controls | sound event, every 0.5 s | 5 s since kernel boot, or until card recovery ends (~35 s) if the host controller is silent | monitor output or “no sound card”; a card appearing later restarts the service |
| `dzwiek`, first sound | first codec sleep | codec state in sysfs, every 50 ms | 3 s | opens device nodes anyway (logged) |
| silent network or sound card (`karta_ratunek.c`) | its interface or device nodes | timer | network: 30 s from boot, then 2 steps of 20 s; sound: 10 s and 2 steps of 6 s | “Not responding” (Settings → Network), “no sound card” |
| GPU probes: video (`filmy.c`), fast graphics (`posrednik.c`) | desktop, so startup is not slowed down | timer: 3 s and 4 s after desktop starts | GPU reply | Settings reports that the card does not support it |
| session started right after boot (`strefy_na_karte`) | reply to the fast-graphics probe (`nadzorca` triggers it immediately) | reply | 10 s | renders on the CPU |
| version confirmation (`rozruch.c`) | 15 s of desktop or password screen since the first frame | timer | — | after two starts without a frame, GRUB menu |

## Conventions
- **Language:** system UI supports Polish and English; the default `README.md` is in English (Polish: `README.pl.md`), while primary documentation and PRs are in Polish (with English translations in `docs/ENGLISH/`); code identifiers follow the Polish glossary, while code comments and commit messages are in English.
- **C code:** small modules, explicit length limits, every error checked, no `strcpy/strcat/sprintf` (only bounded `snprintf`/`strncat`). Flags in `Makefile` are changed only via ADR.
- **Log prefixes:** `K1-INITRAMFS:`, `K1:` (init), `K1-NADZORCA:`, `K1-LADOWACZ:`, `K1-KLATKA:`, then `K1-<NAME>:` for every service (`K1-SKARBIEC:`, `K1-EKRAN:`, `K1-GUI:`…) and application (tag from `K1_APLIKACJE`, e.g. `K1-PLIKI:`), `K1-TEST:`, `K1-PROBA:`; PID 1 fatal errors use `BŁĄD KRYTYCZNY:` (`k1_awaria` — shutdown), service errors use `BŁĄD:` (`k1_koniec` — exit with code 1).
- **Service channels:** the channel from `nadzorca` is always fd 3. Messages have a fixed size, version, type, length, reserved field = 0, and the receiver validates every field (SPEC §12).
- **Screen dimensions** (ADR 0089): layout of K1 windows, the shell and the password screen is expressed in **interface pixels** — numbers as at 100%, 4 px grid; the toolkit and `ekran` scale them to display pixels at the active scale (75–150%). Display pixels are used for the window protocol, surfaces, photos and thumbnails, zone frames and the test screen description.
- **In-system paths** are in Polish (`/rdzen`, `/dane_uzytkownika`, `/rdzen/system/…`).
- **Component = document** in `docs/komponenty/` (purpose, trust boundary, privileges, inputs/outputs, dependencies, syscalls, errors, attack surface, tests) — SPEC §2.6.
- **Statuses:** ZAIMPLEMENTOWANE (implemented) / PRZETESTOWANE (tested, with evidence) / PLANOWANE (planned) — SPEC §2.4.

## Versioning
SemVer starting from 0.1.0 in `VERSION`; `k1-vX.Y.Z` tags are created by CI after a successful build on `main` whenever `VERSION` holds a new version (tests ran earlier on the PR). A release includes the ISO, USB image, announcement and update package — K1 installed on disk downloads the new version itself (ADR 0046). PATCH versions with updated Linux kernels and browser packages are released by the robot (ADR 0047); MINOR releases and plan steps are done by humans.

**Two channels (ADR 0090):** the same CI also builds the `beta` branch — a Beta release is a GitHub pre-release (titled “Kons K1 <version> BETA”, never “latest”), and its announcement and Store catalogue are also placed in the persistent pre-release `k1-galaz-beta`. Both channels share a single version counter: the next free number in the current MINOR (`scripts/nastepna-wersja.sh`); a tag already pointing to another commit fails CI. A Beta entry in `CHANGELOG.md` uses the heading `## [0.22.3] BETA — <date>` — the Main announcement skips it (what moves to Main is summarised in the transfer entry).

| Change | What to bump |
|---|---|
| new roadmap topic (ADR 0035: 0.9 Network, 0.10 Zones…) | MINOR: 0.8.x → 0.9.0 |
| next step of a version plan, bug fix, kernel update | PATCH: 0.8.1 → 0.8.2 (kernel and zone packages within a series — robot) |
| documentation / CI / repo metadata only | no version change |

## Development Environment Limitations
- Development container without `/dev/kvm` → QEMU runs in TCG emulation (K1 boot ~1–2 s, first frame ~2 s, full build from scratch ~5 min, longer with the kernel; full test suite ~40 min on 4 cores). QEMU graphics: `-vga std` (`bochs` driver) or `virtio-vga` (`simpledrm`) for ISO, PS/2 input.
- Container network: HTTPS via proxy only; allowed hosts include Ubuntu apt, deb.debian.org, GitHub, cdn/www/git.kernel.org.
- CI (GitHub Actions): PR with the `testy` label runs build and full tests (with KVM); `main` and `beta` run build and release only (public repository — unlimited minutes, ADR 0040; a full run takes ~1 h — ~15 min build, ~40 min tests — so changes are grouped into batches).

## Core Mechanisms
Details of flows that cross multiple parts of the system (summary: `AGENTS.md` §2; full descriptions: `docs/komponenty/` and ADRs).

### Zone Images and Store Applications
**A zone boots from two read-only images** combined by `gosc` using overlayfs (`docs/komponenty/strefa.md`, “Obrazy strefy”):

| Image | Source | Verified by |
|---|---|---|
| **base image** — Debian without apps, Mesa, our programs (`strefy/baza.txt`) | slot A/B, after `k1.efi` and `sterowniki.img` | `nadzorca` via dm-verity, hash in the core |
| **browser layer** (`strefy/przegladarka.txt`) | slot A/B | same as above |
| **Store application layer** (`strefy/<obraz>.txt`) | `k1-sklep` release → vault | zone VMM: hash tree verified block by block; root hash from signed catalogue |

**A Store application** is a row in `K1_STREFY` with `zrodlo` = `SKLEP`: its permissions, memory and appearance live in K1's code; only the image comes from the network. It has its own version independent of K1 (`strefy/sklep.txt`), updated by the app robot. Catalogue, installation, background updates and rollback to the old image: `docs/komponenty/sklep.md`; recipe for adding a new app: `AGENTS.md` §6.

**Zone networking** goes exclusively through the VMM (Raptor Bridge, `docs/komponenty/raptor-bridge.md`); UDP voice calls require the `ROZMOWY` permission in the app's row. **GPU access** goes through the zone's graphics broker (`docs/komponenty/szybka-grafika.md`).

**The computer's memory (ADR 0044, 0137, 0139):** every second `nadzorca` shares it out between the sessions by a plan — first what each one needs, then more for what is on the screen — and leaves each one its share through a balloon. The shares together are never more than the computer has (`docs/komponenty/pamiec.md`).

**In tests**, QEMU boots `bzImage` + `initramfs.cpio` with the core on `/dev/vda` (`test-m1` and several scenarios), and receives zone images as virtio disks starting from `0x1b` (`uruchom-qemu.sh --obraz-strefy FILE[,FILE…]`). From the ISO, K1 takes the zone and driver images from the K1-EFI partition put together from its parts on the disc (ADR 0136).

### Updates, Rescue Mode, TPM, Release Chain, Release Image, Disk Map
**Updates (ADR 0021, 0022, 0046):** every release has an EdDSA-signed manifest (`narzedzia/podpisz.c`, CI secret `K1_KLUCZ_PODPISU`, given only to runs of `main` and `beta` — ADR 0125; a PR has a key for one run; without the secret it is a developer build, `K1_KLUCZ_JEST 0`). K1-EFI (format 2, `k1_uklad.h`): FAT32 1600 MiB, layout block, `grubenv` (`k1_slot`/`k1_nowy`/`k1_start`/`k1_proba`), `/k1/a.img` and `/k1/b.img` (768 MiB — size stored in the layout block: `k1.efi` + `sterowniki.img` + zone images + manifest with release ID in the last MiB; on disk the partition is 3 GiB with a staging area; mismatching disk and release layout → `K1_INST_BLAD_UKLAD`, clean reinstall required). An update is written to the inactive slot, the new version starts once on trial, and `rozruch.c` in `nadzorca` confirms it after 15 s or reports a rollback. Installer refuses unsigned and older versions. K1's Secure Boot key is enrolled by a human in MokManager: on first boot the key card guides the user through it (ADR 0108, `instalator.md`), and from a running K1 it can be staged via Installer (`efi.c`: `MokNew`/`MokAuth`). Boot files (shim, GRUB, `grub.cfg`…) are verified by a **boot files manifest** (format 3, next to the slot A manifest: hash of the `k1_fat32` file tree excluding `grubenv` and slots); updates replace them when they differ — new files written beside old ones and switched by a single FAT boot-sector write (`src/instalator/start.c`, ADR 0038).

**Sleep (ADR 0109):** `nadzorca` (`sen.c`) asks `ekran` to turn off the display, writes `mem` to `/sys/power/state` and waits; the kernel chooses S3 or S0ix. A hardware RTC alarm watches the battery, and when a password is set the session is locked upon wake-up (`nadzorca.md`, `ekran.md`). While the computer sleeps, `skarbiec` wipes the data key and gets it back from the password (ADR 0121, `skarbiec.md`).

**Rescue mode (ADR 0058):** `grub.cfg` waits 1 s for Esc (`sleep --interruptible`), showing the menu on the firmware text console (ASCII — `gcdx64` has no font for `gfxterm`); GRUB counts boot attempts (`k1_licznik`), and two boots without a displayed frame open the menu with rescue mode selected by default; rescue mode runs the same `k1.efi` with `k1_tryb=r` in `grubenv`.

**TPM and SBAT (ADR 0057):** `k1.efi` contains a `.sbat` section (`k1,<K1_GENERACJA>`); revoking older versions is enforced via TPM 2.0 (shim does not know “k1”); TPM 1.2 (ThinkPad X230) is invisible without PNP and not used by K1. The generation number is raised manually, only when fixing a flaw that must never return.

**Release chain (ADR 0056):** over the network K1 reads `k1-ogloszenie2.bin` (format 2 with signing timestamp, valid for 7 days; format-1 `k1-ogloszenie.bin` stays byte-for-byte compatible for older K1 builds — verified by a frozen reader in `testy/host/zgodnosc/`, never change format 1); the “Daily announcement” (`ogloszenie.yml`) workflow re-signs it daily; the download zone appends a **footer** containing the HTTPS server's `Date` header (`k1_stopka.h`), which is used to calculate expiry and delays; a downloaded version waits **20 minutes** (release delay, owner decision D1) and is confirmed only when an announcement for the same release is still present after the delay (staging marker format 2) — an older one withdraws it; “Install now” in Settings → Updates skips the remaining delay at the user's choice (`K1_AKT_P_ZAINSTALUJ_TERAZ` → `K1_INST_SIEC_TERAZ`, ADR 0074). GitHub Actions are pinned by full commit hash (Dependabot).

**Release image (ADR 0059):** `k1.efi` uses `jadro/cmdline-wydanie` (`console=ttynull panic=60`) — nothing is written to the serial port; `scripts/zbuduj-k1efi.sh` also builds a **release test copy** `k1-test.efi` (same command line + `console=ttyS0 panic=-1`) and from it `k1-<wersja>-test.iso` and `-test-usb.img` (`zbuduj-iso.sh --test`, `zbuduj-usb.sh --test`) — QEMU ISO/USB tests (`test-m4`, `-m5`, `-m5f`, `-m6`, `test-ratunek`) use these, while releases and PR artefacts do not. The release image is verified by `test-wydanie.sh` (screenshots, empty serial port). Test-only modules (`mac80211_hwsim`, `hci_vhci`) exist only in `sterowniki-test.img` (`k1-zamkniete.config` disables them in releases).
“Save a report to a USB stick” works from rescue mode and from Settings → About (`src/nadzorca/raport.c`, `INST_START` `a` = `K1_INST_RAPORT`; “Sprzęt” hardware section in `raport_sprzet.c`: DMI, CPUID, PCI, USB, ACPI, I2C, input, sound, kernel modules, disk map; the report first requests the disk map).

**Disk map and boot entry (ADR 0072, correcting ADR 0018):** foreign partition tables are read by the disk writer in `K1_INST_MAPA` mode (disks opened `O_RDONLY`, memfd `k1_mapa.h`, parser `src/instalator/gpt_czytaj.c`, types in `K1_RODZAJE_CZESCI`); `nadzorca` (`inst_mapa.c`) validates the map (`k1_mapa_sprawdz`) and sends `INST_MAPA`/`INST_CZESC` to the window — raw partition names from the disk never leave the sandbox; the window shows a bar + legend (`mapa_dysku.c`), and “Erase all and install” is never the default. After installation `nadzorca` (`efi_wpis.c`, in `inst_koniec` after `BLKRRPART`) writes `Boot####` “Kons K1” → `HD(GUID K1-EFI)`/shim in `EFI/BOOT`, placing it first in `BootOrder` (pure bytes: `k1_efi_wpis.c`, `test_efi_wpis` verified against `efibootmgr`); on confirmed boot from disk, a missing entry is restored at the end of `BootOrder`. Tested by `scripts/test-obok.sh` (OVMF with persistent variables, `uruchom-qemu.sh --kolejnosc-uefi` without bootindex, checked with `virt-fw-vars --print -v` on the host).
