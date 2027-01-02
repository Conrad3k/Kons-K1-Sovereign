# K1 — budowa programów natywnych (C, musl, statycznie) i testów na hoście.
#
#   make            programy K1 → build/bin/ (wymaga nagłówków jądra: scripts/zbuduj-jadro.sh)
#   make testy-host testy jednostkowe na hoście (glibc + ASan/UBSan); równolegle: make -j4 -O testy-host
#   make fuzz       fuzzing parserów (clang + libFuzzer, lista FUZZ), FUZZ_CZAS sekund każdy; równolegle: make -j4 -O fuzz
#
# Flagi: SPEC §11, zweryfikowane w ADR 0002; scripts/sprawdz-binaria.sh sprawdza wynik.
# Biblioteka C: nasz musl (0.9.0 krok 4: musl/, scripts/zbuduj-musl.sh → build/musl), kontrola przepełnień w funkcjach
# biblioteki: fortify-headers (src/zewnetrzne/fortify-headers, _FORTIFY_SOURCE=3; korekta ADR 0007).

BUDOWA    ?= build
BIN       := $(BUDOWA)/bin
OBJ       := $(BUDOWA)/obj
NAGLOWKI  ?= $(BUDOWA)/naglowki/include
MUSL      := $(BUDOWA)/musl/bin/musl-gcc
CC_K1     ?= $(MUSL)
CC_HOST   ?= gcc
CC_FUZZ   ?= clang
FUZZ_CZAS ?= 30
# more libFuzzer flags for every fuzzer (the nightly run: a limit for one input)
FUZZ_OPCJE ?=
GEN       := $(BUDOWA)/gen
CZCIONKI  ?= /usr/share/fonts/truetype/ibm-plex
WERSJA    := $(shell cat VERSION)
# The kernel's version (Ustawienia → Informacje, 0.10.7 step 2): from its one source, jadro/wersja.env.
JADRO     := $(shell sed -n 's/^K1_JADRO_WERSJA=//p' jadro/wersja.env)
# 0.22.0 step 3 (ADR 0090 pkt 6): the update branch this K1 is built for — from the environment (CI sets K1_GALAZ; never a
# file in the repository: a merge would carry it to the other branch), glowna by default. K1_GALAZ_BUDOWY: 0 Główna, 1 Beta.
GALAZ     := $(or $(K1_GALAZ),glowna)
ifeq ($(filter glowna beta,$(GALAZ)),)
$(error K1_GALAZ: glowna albo beta, nie „$(GALAZ)”)
endif
GALAZ_NR  := $(if $(filter beta,$(GALAZ)),1,0)
# The build time (skarbiec's lower bound for the clock, 0.8.1): the time of the commit, as scripts/wspolne.sh sets it.
CZAS_BUDOWY := $(or $(SOURCE_DATE_EPOCH),$(shell git log -1 --format=%ct 2>/dev/null),0)

OSTRZEZENIA := -Wall -Wextra -Werror -Wformat=2 -Wformat-security -Wconversion -Wshadow \
               -Wstrict-prototypes -Wmissing-prototypes
# fortify-headers first (they overlay musl's headers with #include_next), as system headers (no warnings from them)
CFLAGS_K1   := -std=c11 -O2 -D_GNU_SOURCE -D_FORTIFY_SOURCE=3 $(OSTRZEZENIA) -fstack-protector-strong \
               -fstack-clash-protection -fPIE -ftrivial-auto-var-init=zero -ffile-prefix-map=$(CURDIR)=. \
               -isystem src/zewnetrzne/fortify-headers/include -isystem $(NAGLOWKI) -Isrc/wspolne -Isrc/grafika -Isrc/przybornik \
               '-DK1_WERSJA="$(WERSJA)"' -DK1_GALAZ_BUDOWY=$(GALAZ_NR)
LDFLAGS_K1  := -static-pie -Wl,-z,relro,-z,now,-z,noexecstack -Wl,--build-id=none -s
CFLAGS_HOST := -std=c11 -O1 -g -D_GNU_SOURCE $(OSTRZEZENIA) -fsanitize=address,undefined \
               -fno-sanitize-recover=all -fno-omit-frame-pointer -D_FORTIFY_SOURCE=3 -Isrc/wspolne -Isrc/grafika \
               -Isrc/przybornik '-DK1_WERSJA="$(WERSJA)"' -DK1_GALAZ_BUDOWY=$(GALAZ_NR)

# The user's files: entries, types, names (k1_dokument.h) — linked by services, Pliki and host tests.
DOK_C   := src/wspolne/k1_dokument.c $(wildcard src/wspolne/k1_dok_*.c) src/wspolne/k1_tekst_kod.c src/wspolne/k1_otwieranie.c src/wspolne/k1_nazwy.c
WSPOLNE := src/wspolne/k1_log.c src/wspolne/k1_cmdline.c src/wspolne/k1_zdarzenie.c
# Every program depends on all shared headers: one list to keep, a header change rebuilds a little more.
NAGL    := $(wildcard src/wspolne/*.h) $(GEN)/galaz VERSION
# The message of the services and its checks, one file per group of channels (0.9.0 step 2).
KOMUNIKAT := src/wspolne/k1_komunikat.c src/wspolne/k1_kom_ekran.c src/wspolne/k1_kom_skarb.c \
             src/wspolne/k1_kom_nadzorca.c src/wspolne/k1_kom_pliki.c src/wspolne/k1_kom_siec.c src/wspolne/k1_siec.c \
             src/wspolne/k1_kom_wifi.c src/wspolne/k1_wifi.c src/wspolne/k1_kom_strefa.c src/wspolne/k1_opis.c \
             src/wspolne/k1_kom_filmy.c src/wspolne/k1_filmy.c src/wspolne/k1_kom_posrednik.c src/wspolne/k1_posrednik.c src/wspolne/k1_rodziny_kart.c src/wspolne/k1_kom_pobrane.c src/wspolne/k1_pliki_strefy.c src/wspolne/k1_schowek.c \
             src/wspolne/k1_kom_dzwiek.c src/wspolne/k1_kom_muzyka.c src/wspolne/k1_kom_sen.c src/wspolne/k1_kom_lacznik.c \
             src/wspolne/k1_kom_bluetooth.c src/wspolne/k1_bt.c src/wspolne/k1_kom_powiad.c src/wspolne/k1_kom_ladowacz.c src/wspolne/k1_napis.c
# 0.29.5 (ADR 0112): what a process gives up for good — the services' sandbox, nadzorca's and PID 1's
KLATKA  := src/wspolne/k1_uprawnienia.c src/wspolne/k1_filtr.c
# Services (M3): protocol, channels, sandbox.
USLUGI  := src/wspolne/k1_uslugi.c $(KOMUNIKAT) src/wspolne/k1_kanal.c src/wspolne/k1_klatka.c $(KLATKA) src/wspolne/k1_memfd.c \
           src/wspolne/k1_skarb_klient.c src/wspolne/k1_odbior.c src/wspolne/k1_bat_arch.c \
           $(DOK_C) src/wspolne/k1_pendrive.c src/wspolne/k1_ogloszenie.c \
           src/wspolne/k1_sklep.c src/wspolne/k1_obraz_strefy.c src/wspolne/k1_muzyka.c \
           src/wspolne/k1_mapa.c src/wspolne/k1_efi_wpis.c src/wspolne/k1_okno_zapisu.c src/wspolne/k1_powiad.c # 0.14.0 step 2a: the Sklep's catalog (nadzorca, Sklep, instalator); 0.14.8: the map of the disks, the boot entry, the write window
# Blob Vault (M5c, ADR 0015): format + Monocypher (src/zewnetrzne, docs/ZALEZNOSCI.md). Monocypher is
# compiled as is; on the host (ASan build) -Wconversion warns about its code, so only there it is off.
MONOCYPHER := src/zewnetrzne/monocypher/monocypher.c
MAGAZYN_C := src/skarbiec/magazyn.c src/skarbiec/naglowek.c src/skarbiec/odcinki.c src/skarbiec/spis.c src/skarbiec/szyfr.c
MAGAZYN := $(MAGAZYN_C) src/wspolne/k1_indeks.c $(MONOCYPHER)
GRAFIKA := src/grafika/k1_grafika.c src/grafika/k1_skala.c src/grafika/k1_grafika.h src/grafika/k1_skala.h src/grafika/k1_nakladanie.h
# 0.28.0 (ADR 0100): the two languages of what the user sees — the lookup and its table, made of jezyki/angielski/*.txt
JEZYK   := src/wspolne/k1_jezyk.c $(GEN)/k1_jezyk_dane.c
# GUI toolkit (M4): drawing, fonts (generated at build time), time, keyboard, client, windows.
PRZYB   := src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c src/przybornik/k1_wachlarz.c src/przybornik/k1_liczba.c src/wspolne/k1_czas.c src/przybornik/k1_klawiatura.c \
           src/przybornik/k1_okno.c src/przybornik/k1_klient.c src/przybornik/k1_opis_klient.c src/przybornik/k1_aplikacja.c \
           src/przybornik/k1_dekodowanie.c src/przybornik/k1_zrodlo.c src/przybornik/k1_menu.c src/przybornik/k1_przeciaganie.c src/przybornik/k1_prz_okienko.c \
           src/przybornik/k1_zaznaczenie.c src/przybornik/k1_wycinek.c src/przybornik/k1_przewijane.c src/przybornik/k1_sciezka.c src/przybornik/k1_lista.c src/przybornik/k1_raport_opis.c src/przybornik/k1_dzwiek_klient.c src/przybornik/k1_bt_klient.c src/wspolne/k1_dzwiek.c src/wspolne/k1_korektor.c \
           src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c src/wspolne/k1_prz_proba.c src/wspolne/k1_skaluj.c src/grafika/k1_grafika.c src/grafika/k1_skala.c \
           src/przybornik/k1_data.c $(JEZYK) $(GEN)/k1_czcionki_dane.c
# Host: without the sandbox, the app skeleton and what uses it (they need our kernel's headers).
HOST_PRZYB := $(filter-out src/przybornik/k1_aplikacja.c src/przybornik/k1_dekodowanie.c src/przybornik/k1_zrodlo.c src/przybornik/k1_dzwiek_klient.c src/przybornik/k1_bt_klient.c,$(PRZYB)) $(KOMUNIKAT) $(DOK_C) src/wspolne/k1_kanal.c \
              src/wspolne/k1_log.c src/wspolne/k1_uslugi.c src/wspolne/k1_memfd.c
NAGL_P  := $(wildcard src/przybornik/*.h) src/grafika/k1_znaki.h src/grafika/k1_grafika.h src/grafika/k1_czcionka.h src/grafika/k1_skala.h VERSION
# Native applications: every directory src/aplikacje/<program> (its line in k1_uslugi.h K1_APLIKACJE names it).
APLIKACJE := $(patsubst src/aplikacje/%/main.c,$(BIN)/%,$(wildcard src/aplikacje/*/main.c))

# System services: one line each in K1_SYSTEM (src/wspolne/k1_uslugi.h, the only list): scripts/uslugi-systemu.sh.
USLUGI_SYSTEMU := $(shell sh scripts/uslugi-systemu.sh)
ifneq ($(.SHELLSTATUS),0)
$(error K1_SYSTEM (src/wspolne/k1_uslugi.h): scripts/uslugi-systemu.sh nie rozumie wiersza)
endif
PROGRAMY := $(BIN)/k1-initramfs $(BIN)/init $(BIN)/nadzorca $(BIN)/ladowacz $(addprefix $(BIN)/,$(USLUGI_SYSTEMU)) $(APLIKACJE) \
            $(BIN)/strefa $(BIN)/lacznik $(BIN)/gosc $(BIN)/kompozytor $(BIN)/przekaznik $(BIN)/agent $(BIN)/otworz-link $(BIN)/k1-test-systemu

# 0.13.2 step 4: the zone's VA driver (its rule below, with the zone's programs)
VA_STREFY := $(sort $(wildcard src/strefa/gosc/va/*.c))
VA_STREFY_SO := $(BUDOWA)/strefa-va/virtio_gpu_drv_video.so
# 0.28.5 (ADR 0105): the module of GTK that shows K1's window of files (its rule below)
MODUL_PLIKOW := $(sort $(wildcard src/strefa/modul/*.c))
MODUL_PLIKOW_SO := $(BUDOWA)/strefa-modul/libk1-pliki.so
# 0.32.0 (ADR 0128): K1's libnotify in the browser's zone (its rule below)
POWIAD_STREFY := $(sort $(wildcard src/strefa/powiad/*.c))
POWIAD_STREFY_SO := $(BUDOWA)/strefa-powiad/libnotify.so.4
# What scripts/zbuduj-strefe.sh puts into the zones' images — the only list: `all` and scripts/zbuduj-aplikacje.sh (the
# Sklep's workflow builds nothing else) take it; testy/host/test_aplikacje_sklepu.sh checks that nothing is missing.
PROGRAMY_STREFY := $(BIN)/gosc $(BIN)/kompozytor $(BIN)/przekaznik $(BIN)/agent $(BIN)/otworz-link $(VA_STREFY_SO) $(MODUL_PLIKOW_SO) $(POWIAD_STREFY_SO)

# 0.14.0 step 3: the program that plays Discord in scripts/test-discord.sh (versions 1 and 2; never in an image of K1)
DISCORD_PROBNY := $(foreach w,1 2 3 4,$(OBJ)/discord-probny-$(w))
# 0.32.6 (ADR 0132): …and Spotify in scripts/test-spotify.sh (versions 1 and 2)
SPOTIFY_PROBNY := $(foreach w,1 2,$(OBJ)/spotify-probny-$(w))
# 0.26.0 (ADR 0097): the program in the layer of the test application (scripts/test-sklep.sh; never in an image of K1)
OKNO_PROBNE := $(OBJ)/okno-probne
all: $(PROGRAMY) $(GEN)/start/tryby.txt $(OBJ)/podpisz $(OBJ)/wydanie $(GEN)/sb/k1_sb_cert.h $(OBJ)/proba_fortify $(OBJ)/wypisz_ioctle $(OBJ)/wypisz_wywolania $(PROGRAMY_STREFY) \
     $(DISCORD_PROBNY) $(SPOTIFY_PROBNY) $(OKNO_PROBNE)
programy-strefy: $(PROGRAMY_STREFY)
spis-programow-strefy:
	@echo $(PROGRAMY_STREFY:$(BUDOWA)/%=%)
$(OBJ)/discord-probny-%: testy/strefa/discord_probny.c src/strefa/powiad_gniazdo.h | $(OBJ) $(MUSL)
	$(CC_K1) $(CFLAGS_K1) -Isrc/strefa -DWERSJA=$* -o $@ $< $(LDFLAGS_K1)
$(OBJ)/spotify-probny-%: testy/strefa/spotify_probny.c | $(OBJ) $(MUSL)
	$(CC_K1) $(CFLAGS_K1) -DWERSJA=$* -o $@ $< $(LDFLAGS_K1)
$(OKNO_PROBNE): testy/strefa/okno_probne.c | $(OBJ) $(MUSL)
	$(CC_K1) $(CFLAGS_K1) -o $@ $< $(LDFLAGS_K1)

# Our musl (0.9.0 step 4): built when musl/ changes; every program is built again with a new one.
$(MUSL): musl/wersja.env $(wildcard musl/latki/*.patch) scripts/zbuduj-musl.sh
	K1_BUDOWA=$(abspath $(BUDOWA)) sh scripts/zbuduj-musl.sh
$(PROGRAMY) $(OBJ)/init-symbole $(OBJ)/nadzorca-symbole $(OBJ)/ladowacz-symbole $(OBJ)/proba_fortify: $(MUSL) $(wildcard src/zewnetrzne/fortify-headers/include/*.h src/zewnetrzne/fortify-headers/include/*/*.h)
# the probe of _FORTIFY_SOURCE with the flags of the K1 programs (scripts/sprawdz-binaria.sh runs it)
$(OBJ)/proba_fortify: testy/host/proba_fortify.c | $(OBJ)
	$(CC_K1) $(CFLAGS_K1) -o $@ testy/host/proba_fortify.c $(LDFLAGS_K1)

# M6a (ADR 0021): manifests and signatures of system images. The key comes from the environment
# (K1_KLUCZ_PODPISU, the CI secret); without it: a developer build (unsigned, no key in K1).
MANIFEST := src/wspolne/k1_manifest.c src/wspolne/k1_uklad.c $(MONOCYPHER)
# the boot files of a K1-EFI as a tree (0.9.0 step 3, ADR 0038): the build and the installer
FAT32    := src/wspolne/k1_fat32.c
# what nadzorca and the installer read from a K1-EFI partition (k1_efi.h)
EFI      := $(MANIFEST) src/wspolne/k1_efi.c
PLYTA    := src/wspolne/k1_plyta.c
$(OBJ)/podpisz: narzedzia/podpisz.c narzedzia/klucz.c narzedzia/klucz.h $(MANIFEST) $(PLYTA) $(FAT32) $(NAGL) | $(OBJ)
	$(CC_HOST) -std=c11 -O2 -D_GNU_SOURCE -Wall -Wextra -Werror -Isrc/wspolne -Isrc/zewnetrzne/monocypher \
		-o $@ narzedzia/podpisz.c narzedzia/klucz.c $(MANIFEST) $(PLYTA) $(FAT32)

# 0.10.5 step 2 (ADR 0046): the release announcement and the update package — formats in src/wspolne/, the tool that
# makes both at build time (narzedzia/wydanie.c; the signature in k1_ogloszenie_podpis.c)
OGLOSZENIE := src/wspolne/k1_ogloszenie.c
SKLEP      := src/wspolne/k1_sklep.c src/wspolne/k1_obraz_strefy.c # 0.14.0 step 2a: the Sklep's catalog (k1_sklep.h)
PACZKA     := src/wspolne/k1_paczka.c src/wspolne/k1_ogloszenie_podpis.c src/wspolne/k1_sklep_podpis.c src/wspolne/k1_sha256.c \
              src/wspolne/k1_stopka.c # + $(OGLOSZENIE) (in USLUGI); k1_stopka: 0.13.0, ADR 0056 — the footer of the download zone
$(OBJ)/wydanie: narzedzia/wydanie.c narzedzia/klucz.c narzedzia/klucz.h $(PACZKA) $(MANIFEST) $(NAGL) | $(OBJ)
	$(CC_HOST) -std=c11 -O2 -D_GNU_SOURCE -Wall -Wextra -Werror -Isrc/wspolne -Isrc/zewnetrzne/monocypher \
		-o $@ narzedzia/wydanie.c narzedzia/klucz.c $(PACZKA) $(OGLOSZENIE) $(SKLEP) $(MANIFEST)

# regenerated on every build, replaced only when it changed (the key may differ between builds)
$(GEN)/k1_klucz.h: $(OBJ)/podpisz FORCE | $(GEN)
	$(OBJ)/podpisz klucz-publiczny > $@.tmp && { cmp -s $@.tmp $@ && rm -f $@.tmp || mv $@.tmp $@; }
FORCE:

# 0.22.0 step 3: the build's branch as a file replaced only when K1_GALAZ changed — every program depends on it (NAGL), so
# a build for the other branch in the same build directory compiles everything again with its K1_GALAZ_BUDOWY
# (the shell's number in the temporary name: scripts/fuzzing-nocny.sh runs several makes at once)
$(GEN)/galaz: FORCE | $(GEN)
	echo $(GALAZ) > $@.$$$$ && { cmp -s $@.$$$$ $@ && rm -f $@.$$$$ || mv $@.$$$$ $@; }

# M6d (ADR 0022): the Secure Boot key derived from the same seed (narzedzia/klucz_sb.py) — the private key for
# scripts/zbuduj-k1efi.sh (deleted there after signing), the certificate for nadzorca (MOK enrolment). The
# header is replaced only when it changed, so programs are not rebuilt every time.
$(GEN)/sb/k1_sb_cert.h: narzedzia/klucz_sb.py FORCE | $(GEN)
	python3 -I narzedzia/klucz_sb.py $(GEN)/sb.nowy >/dev/null && mkdir -p $(GEN)/sb && \
	mv -f $(GEN)/sb.nowy/k1-sb.key $(GEN)/sb.nowy/k1-sb.crt $(GEN)/sb.nowy/k1-sb.cer $(GEN)/sb/ && \
	{ cmp -s $(GEN)/sb.nowy/k1_sb_cert.h $@ || mv -f $(GEN)/sb.nowy/k1_sb_cert.h $@; } && rm -rf $(GEN)/sb.nowy

# Boot screen for GRUB (0.5.8): the K1 mark drawn on the host with the same code, as PNGs — 0.20.7: one per screen mode
# of the table in the tool, the text with FreeType in its size, and the lists of modes for grub.cfg (scripts/wspolne.sh).
# 0.29.0 (ADR 0108): the card "Jeszcze jeden krok: klucz K1", shown before MokManager.
$(OBJ)/ekran_startowy $(OBJ)/ekran_klucza: $(OBJ)/%: narzedzia/%.c narzedzia/obraz_png.c narzedzia/obraz_png.h $(HOST_PRZYB) $(NAGL_P) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) $(FT_CFLAGS) -o $@ $< narzedzia/obraz_png.c $(HOST_PRZYB) -lm -lz $(FT_LIBS)

$(GEN)/start/tryby.txt: $(OBJ)/ekran_startowy $(OBJ)/ekran_klucza | $(GEN)
	rm -rf $(GEN)/start $(GEN)/start.tmp && mkdir -p $(GEN)/start.tmp/klucz && $(OBJ)/ekran_startowy $(CZCIONKI) $(GEN)/start.tmp \
		&& $(OBJ)/ekran_klucza $(CZCIONKI) $(GEN)/start.tmp/klucz && mv $(GEN)/start.tmp $(GEN)/start

$(BIN)/k1-initramfs: src/initramfs/main.c src/wspolne/k1_verity.c src/wspolne/k1_verity.h $(WSPOLNE) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ src/initramfs/main.c src/wspolne/k1_verity.c $(WSPOLNE) $(LDFLAGS_K1)

# 0.29.5 (ADR 0112): init, nadzorca and ladowacz with their symbols first — scripts/sprawdz-wywolania.py reads the numbers of their
# system calls (scripts/zbuduj-obraz.sh); the program itself without them, as every other
Z_SYMBOLAMI := $(filter-out -s,$(LDFLAGS_K1))
$(BIN)/init $(BIN)/nadzorca $(BIN)/ladowacz: $(BIN)/%: $(OBJ)/%-symbole | $(BIN)
	strip -s -o $@ $<

$(OBJ)/init-symbole: src/init/main.c src/init/wywolania.h $(KLATKA) $(WSPOLNE) $(NAGL) | $(OBJ)
	$(CC_K1) $(CFLAGS_K1) -o $@ src/init/main.c $(KLATKA) $(WSPOLNE) $(Z_SYMBOLAMI)

$(OBJ)/ladowacz-symbole: src/ladowacz/main.c src/ladowacz/wywolania.h src/wspolne/k1_moduly.c $(KLATKA) $(WSPOLNE) \
		src/wspolne/k1_kanal.c src/wspolne/k1_odbior.c src/wspolne/k1_memfd.c $(KOMUNIKAT) $(DOK_C) src/wspolne/k1_uslugi.c $(NAGL) | $(OBJ)
	$(CC_K1) $(CFLAGS_K1) -o $@ src/ladowacz/main.c src/wspolne/k1_moduly.c $(KLATKA) $(WSPOLNE) \
		src/wspolne/k1_kanal.c src/wspolne/k1_odbior.c src/wspolne/k1_memfd.c $(KOMUNIKAT) $(DOK_C) src/wspolne/k1_uslugi.c $(Z_SYMBOLAMI)

# nadzorca in modules (0.6.0, ADR 0019): main.c (loop), uslugi, profile, urzadzenia, skarb, instalacja, zasoby,
# test; pure parts with host tests: bateria, dyski, uevent.
NADZORCA := $(sort $(wildcard src/nadzorca/*.c))
# 0.10.9 step 4 (ADR 0050): the zone images outside the core (obraz_strefy.c)
OBRAZ_STREFY := src/wspolne/k1_obraz_strefy.h src/wspolne/k1_verity.c src/wspolne/k1_verity.h # k1_obraz_strefy.c: USLUGI
$(OBJ)/nadzorca-symbole: $(NADZORCA) $(wildcard src/nadzorca/*.h) $(OBRAZ_STREFY) src/wspolne/k1_karta_pomiar.c src/wspolne/k1_nl.c src/wspolne/k1_nl.h src/wspolne/k1_zwiad.c $(PLYTA) src/wspolne/k1_sklep_podpis.c $(EFI) $(GEN)/sb/k1_sb_cert.h $(GEN)/k1_klucz.h src/wspolne/k1_sha256.c src/wspolne/k1_sha1.c src/wspolne/k1_dzwiek.c src/wspolne/k1_tpm.c src/wspolne/k1_urz_wejscia.c src/wspolne/k1_urz_wejscia.h src/wspolne/k1_usb_siec.c src/wspolne/k1_usb_siec.h src/wspolne/k1_karty.c src/wspolne/k1_karty.h src/wspolne/k1_skala_auto.c src/wspolne/k1_jasnosc.c src/wspolne/k1_jasnosc.h src/wspolne/k1_energia.c src/wspolne/k1_energia.h $(WSPOLNE) $(USLUGI) $(NAGL) | $(OBJ)
	$(CC_K1) $(CFLAGS_K1) -DK1_CZAS_BUDOWY=$(CZAS_BUDOWY) -Isrc/zewnetrzne/monocypher -I$(GEN) -I$(GEN)/sb -o $@ $(NADZORCA) src/wspolne/k1_zwiad.c $(PLYTA) src/wspolne/k1_sklep_podpis.c $(EFI) \
		$(filter %.c,$(OBRAZ_STREFY)) src/wspolne/k1_karta_pomiar.c src/wspolne/k1_sha256.c src/wspolne/k1_sha1.c src/wspolne/k1_nl.c \
		src/wspolne/k1_dzwiek.c src/wspolne/k1_tpm.c src/wspolne/k1_urz_wejscia.c src/wspolne/k1_usb_siec.c src/wspolne/k1_bez_ster.c src/wspolne/k1_karty.c src/wspolne/k1_skala_auto.c src/wspolne/k1_jasnosc.c src/wspolne/k1_energia.c $(WSPOLNE) $(USLUGI) $(Z_SYMBOLAMI)

# M5f (ADR 0018): the program that writes the disk, and its partition table (host test: test_gpt)
# 0.9.0 step 3 (ADR 0038): start.c — the boot files swapped beside the old ones (host test: test_start)
INSTALATOR := $(sort $(wildcard src/instalator/*.c))
# 0.13.0 step 3 (ADR 0058): the rescue mode's report onto a USB stick (raport.c) uses the shared FAT reader
# 0.30.0 (ADR 0116): every file system czytnik reads (k1_wolumin.c over FAT, exFAT, NTFS; host test: test_wolumin)
CZYTNIK_FAT := src/wspolne/k1_fat.c src/wspolne/k1_fat_nazwy.c src/wspolne/k1_partycje.c
WOLUMIN     := src/wspolne/k1_wolumin.c src/wspolne/k1_exfat.c src/wspolne/k1_ntfs.c src/wspolne/k1_ntfs_rekord.c src/wspolne/k1_czas.c $(CZYTNIK_FAT)
ZAPIS       := src/wspolne/k1_zapis.c src/wspolne/k1_fat_zapis.c src/wspolne/k1_exfat_zapis.c src/wspolne/k1_pisak.c $(WOLUMIN)
$(BIN)/instalator: $(INSTALATOR) $(wildcard src/instalator/*.h) src/wspolne/k1_gpt.c $(EFI) $(FAT32) $(PACZKA) $(CZYTNIK_FAT) $(GEN)/k1_klucz.h $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -Isrc/zewnetrzne/monocypher -I$(GEN) -o $@ $(INSTALATOR) src/wspolne/k1_gpt.c \
		$(EFI) $(FAT32) $(PACZKA) $(CZYTNIK_FAT) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.8.0 step 3 (ADR 0031): the USB stick reader — FAT in a sandbox (host test: test_fat, fuzzing: fuzz_fat)
# 0.8.0 step 4 (ADR 0032): the picture decoder — Wuffs (src/zewnetrzne, docs/ZALEZNOSCI.md) compiled as is inside
# src/dekoder/wuffs.c; obraz.c and wuffs.c are also built on the host (test_dekoder, fuzz_dekoder).
WUFFS   := src/zewnetrzne/wuffs/wuffs-v0.4.c
DEKODER_OBRAZ := src/dekoder/obraz.c src/dekoder/dokument.c src/dekoder/webp.c src/dekoder/wuffs.c src/wspolne/k1_skaluj.c
$(BIN)/dekoder: src/dekoder/main.c $(DEKODER_OBRAZ) src/dekoder/obraz.h $(WUFFS) $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -Isrc/zewnetrzne/wuffs -o $@ src/dekoder/main.c $(DEKODER_OBRAZ) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.17.5 (ADR 0084): the music decoder — dr_mp3, dr_flac, dr_wav, stb_vorbis (src/zewnetrzne/muzyka, docs/ZALEZNOSCI.md)
# compiled as they are inside src/dekoder_muzyki/biblioteki.c, as system headers (their own warnings are not ours);
# opis.c, tagi.c (pure) and the shared k1_przelicz.c are also built on the host (test_muzyka, fuzz_muzyka).
DEKODER_MUZYKI := $(sort $(wildcard src/dekoder_muzyki/*.c)) src/wspolne/k1_przelicz.c
$(BIN)/dekoder_muzyki: $(DEKODER_MUZYKI) src/dekoder_muzyki/dekoder_muzyki.h $(wildcard src/zewnetrzne/muzyka/*) $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -isystem src/zewnetrzne/muzyka -o $@ $(DEKODER_MUZYKI) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.10.9 step 2 (ADR 0049 pkt 3): the film decoder — libva + i965 + libdrm built statically by scripts/zbuduj-va.sh
# (src/zewnetrzne/va/zrodla.txt, docs/ZALEZNOSCI.md); the file functions of those libraries fail without a system call and
# their dlopen gives i965 linked in (src/filmy/obce.c, --wrap: the list in src/filmy/obce.txt).
VA       := $(BUDOWA)/va
FILMY    := $(sort $(wildcard src/filmy/*.c))
FILMY_LD := $(foreach f,$(shell cat src/filmy/obce.txt),-Wl,--wrap=$(f)) -L$(VA)/pref/lib \
            -Wl,--start-group -lva -li965 -ldrm_intel -ldrm -Wl,--end-group -lm -Wl,--gc-sections
$(VA)/gotowe: scripts/zbuduj-va.sh src/zewnetrzne/va/zrodla.txt $(MUSL)
	K1_BUDOWA=$(abspath $(BUDOWA)) sh scripts/zbuduj-va.sh
$(BIN)/filmy: $(FILMY) $(wildcard src/filmy/*.h) src/filmy/obce.txt $(VA)/gotowe $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -isystem $(VA)/pref/include -DK1_VA_INIT=$$(cat $(VA)/funkcja-startowa.txt) -o $@ $(FILMY) \
		$(WSPOLNE) $(USLUGI) $(FILMY_LD) $(LDFLAGS_K1)

# 0.10.9 step 5 (ADR 0049 pkt 7): the graphics broker — our code only (virglrenderer's i915 bridge is the pattern, not a
# library); the kernel's i915 layouts from the UAPI headers (build/naglowki)
POSREDNIK := $(sort $(wildcard src/posrednik/*.c))
# the checks of each family's requests (0.31.5, ADR 0126: src/wspolne/k1_posr_<driver>.c — a new one needs nothing here)
POSR_RODZINY := $(sort $(wildcard src/wspolne/k1_posr_*.c))
$(BIN)/posrednik: $(POSREDNIK) $(wildcard src/posrednik/*.h) $(POSR_RODZINY) $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(POSREDNIK) $(POSR_RODZINY) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.12.0 step 1 (ADR 0054): the sound service — ALSA without alsa-lib (sound/asound.h from build/naglowki); a client's ring
# in src/wspolne/k1_dzwiek.c, the path (mixing, the volume, the limiter, the dither; 0.12.3, ADR 0055) in k1_dzw_tor.c
# (host tests: test_dzwiek, test_dzw_tor; fuzzing: fuzz_dzwiek); the system equalizer (0.12.3 step 2) in k1_korektor.c
# (test_korektor, fuzz_korektor); Kons Spatial Audio (step 3) in k1_przestrzen.c, k1_prz_licz.c (test_przestrzen,
# fuzz_przestrzen); its sample "Posłuchaj" (step 4) in k1_prz_proba.c — made by the clients (przybornik), not the service;
# the microphone (0.13.5 step 1, ADR 0065) in k1_mikrofon.c (test_mikrofon, fuzz_mikrofon)
DZWIEK := $(sort $(wildcard src/dzwiek/*.c)) src/wspolne/k1_przelicz.c src/wspolne/k1_dzwiek.c src/wspolne/k1_dzw_tor.c src/wspolne/k1_korektor.c \
          src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c src/wspolne/k1_mikrofon.c
$(BIN)/dzwiek: $(DZWIEK) $(wildcard src/dzwiek/*.h) $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(DZWIEK) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.31.0 (ADR 0122): reads for nadzorca what K1 did not make; both sides share k1_zwiad.c (the checks of its answers)
$(BIN)/zwiadowca: src/zwiadowca/main.c src/wspolne/k1_gpt.c $(PLYTA) $(EFI) $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -Isrc/zewnetrzne/monocypher -o $@ src/zwiadowca/main.c src/wspolne/k1_gpt.c $(PLYTA) $(EFI) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

PISARZ := $(sort $(wildcard src/pisarz/*.c))
$(BIN)/pisarz: $(PISARZ) $(ZAPIS) src/wspolne/k1_pendrive.c $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(PISARZ) $(ZAPIS) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

CZYTNIK := $(sort $(wildcard src/czytnik/*.c))
$(BIN)/czytnik: $(CZYTNIK) $(WOLUMIN) src/wspolne/k1_indeks.c $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(CZYTNIK) $(WOLUMIN) src/wspolne/k1_indeks.c $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# skarbiec in modules (0.8.0): main.c (loop, channels), obiekty, haslo, dokumenty, dok_kanal + the format — skarbiec.h
SKARBIEC := $(filter-out $(MAGAZYN_C),$(sort $(wildcard src/skarbiec/*.c))) $(MAGAZYN)
$(BIN)/skarbiec: $(SKARBIEC) $(wildcard src/skarbiec/*.h) $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -DK1_CZAS_BUDOWY=$(CZAS_BUDOWY) -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ $(SKARBIEC) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.9.0 step 6 (ADR 0039): the address from the router — DHCP packets and the client (host test: test_siec, fuzz_dhcp)
SIEC := $(sort $(wildcard src/siec/*.c))
$(BIN)/siec: $(SIEC) $(wildcard src/siec/*.h) src/wspolne/k1_sha1.c src/wspolne/k1_aes.c src/wspolne/k1_nl.c $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(SIEC) src/wspolne/k1_sha1.c src/wspolne/k1_aes.c src/wspolne/k1_nl.c $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.31.5 (ADR 0127): Bluetooth — keyboards, mice, headphones; the formats are pure functions (host tests: test_bluetooth_*,
# fuzzing: fuzz_bluetooth)
BLUETOOTH := $(sort $(wildcard src/bluetooth/*.c))
$(BIN)/bluetooth: $(BLUETOOTH) $(wildcard src/bluetooth/*.h) $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(BLUETOOTH) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.10.0 step 1 (ADR 0042): the VMM of a zone — one process per micro machine (host tests: test_virtio, test_strefa_start;
# fuzzing: fuzz_virtq), its window drawn with a part of przybornik; gosc — /init of the test zone's image (it runs inside
# the machine, not in K1; our flags all the same)
STREFA := $(sort $(wildcard src/strefa/*.c)) src/wspolne/k1_pomiar.c src/wspolne/k1_dzwiek.c \
          src/wspolne/k1_sha256.c src/wspolne/k1_udp_strefy.c # 0.14.0 step 1b: warstwa_skarb.c; step 4: udp.c
STREFA_PRZYB := src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c src/przybornik/k1_okno.c src/przybornik/k1_klient.c src/przybornik/k1_opis_klient.c src/wspolne/k1_czas.c src/grafika/k1_grafika.c src/grafika/k1_skala.c \
                $(JEZYK) $(GEN)/k1_czcionki_dane.c
$(BIN)/strefa: $(STREFA) $(wildcard src/strefa/*.h) $(STREFA_PRZYB) $(WSPOLNE) $(USLUGI) $(NAGL) $(NAGL_P) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(STREFA) $(STREFA_PRZYB) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)
# 0.31.0 (ADR 0124): the zone's connector — what its pages' connections ask for and the DNS answers, outside the VMM
LACZNIK := $(sort $(wildcard src/lacznik/*.c))
$(BIN)/lacznik: $(LACZNIK) $(wildcard src/lacznik/*.h) $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(LACZNIK) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)
GOSC := $(sort $(wildcard src/strefa/gosc/*.c)) src/wspolne/k1_pliki_strefy.c src/wspolne/k1_schowek.c src/wspolne/k1_stopka.c \
        src/wspolne/k1_udp_strefy.c src/wspolne/k1_siec.c src/wspolne/k1_sha256.c # 0.14.0 step 4: the UDP port in the test of the bridge
# 0.14.0 step 3 (ADR 0070): gosc reads an application's package (gosc/rozpakuj.c) — gzip with Wuffs (gosc/gzip.c); its SHA-256
$(BIN)/gosc: $(GOSC) $(wildcard src/strefa/gosc/*.h) src/strefa/okno_gniazdo.h src/strefa/powiad_gniazdo.h src/grafika/k1_skala.h src/wspolne/k1_czas.h src/wspolne/k1_pliki_strefy.h src/wspolne/k1_stopka.h src/wspolne/k1_udp_strefy.h src/wspolne/k1_wydania.h $(WUFFS) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -Isrc/zewnetrzne/wuffs -Isrc/strefa -o $@ $(GOSC) $(LDFLAGS_K1)
# 0.10.0 step 2 (ADR 0043): the browser zone's own programs — the Wayland compositor (with gosc's display, kms.c) and
# the relay of the browser's connections; they run inside the machine, built like gosc
KOMPOZYTOR := $(sort $(wildcard src/strefa/kompozytor/*.c)) src/strefa/gosc/kms.c src/ekran/odczyt.c src/wspolne/k1_pomiar.c src/wspolne/k1_schowek.c
$(BIN)/kompozytor: $(KOMPOZYTOR) $(wildcard src/strefa/kompozytor/*.h) src/strefa/gosc/kms.h src/ekran/odczyt.h src/wspolne/k1_pomiar.h | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -Isrc/strefa/gosc -Isrc/ekran -o $@ $(KOMPOZYTOR) $(LDFLAGS_K1)
PRZEKAZNIK := $(sort $(wildcard src/strefa/przekaznik/*.c)) src/wspolne/k1_udp_strefy.c src/wspolne/k1_siec.c
$(BIN)/przekaznik: $(PRZEKAZNIK) $(wildcard src/strefa/przekaznik/*.h) src/wspolne/k1_udp_strefy.h src/wspolne/k1_siec.h | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(PRZEKAZNIK) $(LDFLAGS_K1)
# 0.11.0 step 2 (ADR 0052): the agent of the zone's files (in the browser zone, like the relay)
AGENT := $(sort $(wildcard src/strefa/agent/*.c)) src/wspolne/k1_pliki_strefy.c src/wspolne/k1_schowek.c src/wspolne/k1_powiad.c src/wspolne/k1_napis.c
$(BIN)/agent: $(AGENT) $(wildcard src/strefa/agent/*.h) src/wspolne/k1_pliki_strefy.h src/wspolne/k1_powiad.h src/strefa/okno_gniazdo.h src/strefa/powiad_gniazdo.h | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -Isrc/strefa/agent -Isrc/strefa -o $@ $(AGENT) $(LDFLAGS_K1)
# 0.32.7 (ADR 0133): the program for an application's links (it hands them to gosc)
$(BIN)/otworz-link: src/strefa/link/main.c src/strefa/gosc/linki.h | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -Isrc/strefa/gosc -o $@ $< $(LDFLAGS_K1)

# 0.13.2 step 4 (ADR 0063 pkt 2): the VA driver of the browser zone — a library for the zone's glibc (Firefox's RDD
# process loads it through libva: virtio_gpu_drv_video.so), built with the build computer's compiler and libva's headers
# (libva-dev) like our Mesa; it needs only libc. scripts/zbuduj-strefe.sh puts it into the zone image; its pure parts
# and its way through VA are tested on the host (test_va_strefy, fuzz_va_strefy).
$(VA_STREFY_SO): $(VA_STREFY) src/strefa/gosc/va/sterownik.h src/wspolne/k1_filmy.h
	mkdir -p $(dir $@)
	$(CC_HOST) -std=c11 -O2 -D_GNU_SOURCE -D_FORTIFY_SOURCE=3 $(OSTRZEZENIA) -fPIC -fvisibility=hidden \
	    -fstack-protector-strong -fstack-clash-protection -ffile-prefix-map=$(CURDIR)=. -Isrc/wspolne -shared -o $@ \
	    $(VA_STREFY) -Wl,-z,relro,-z,now,-z,noexecstack,-z,defs -Wl,--build-id=sha1 -s

# 0.28.5 (ADR 0105): K1's module of GTK in the zone's programs — like the driver above for the zone's glibc, and it needs
# only libc: GTK's functions are looked up in the GTK the program has loaded (src/strefa/modul/gtk.c), so no headers of
# GTK are needed here either.
$(MODUL_PLIKOW_SO): $(MODUL_PLIKOW) src/strefa/modul/gtk.h src/strefa/modul/modul.h src/strefa/okno_gniazdo.h
	mkdir -p $(dir $@)
	$(CC_HOST) -std=c11 -O2 -D_GNU_SOURCE -D_FORTIFY_SOURCE=3 $(OSTRZEZENIA) -fPIC -fvisibility=hidden \
	    -fstack-protector-strong -fstack-clash-protection -ffile-prefix-map=$(CURDIR)=. -Isrc/strefa -shared -o $@ \
	    $(MODUL_PLIKOW) -Wl,-z,relro,-z,now,-z,noexecstack,-z,defs -Wl,--build-id=sha1 -s

# 0.32.0 (ADR 0128): K1's libnotify (src/strefa/powiad/) — the same way: only libc, GObject's functions looked up in the one
# the program has loaded.
$(POWIAD_STREFY_SO): $(POWIAD_STREFY) src/strefa/powiad/glib.h src/strefa/powiad_gniazdo.h
	mkdir -p $(dir $@)
	$(CC_HOST) -std=c11 -O2 -D_GNU_SOURCE -D_FORTIFY_SOURCE=3 $(OSTRZEZENIA) -fPIC -fvisibility=hidden \
	    -fstack-protector-strong -fstack-clash-protection -ffile-prefix-map=$(CURDIR)=. -Isrc/strefa -shared -o $@ \
	    $(POWIAD_STREFY) -Wl,-soname,libnotify.so.4 -Wl,-z,relro,-z,now,-z,noexecstack,-z,defs -Wl,--build-id=sha1 -s

$(BIN)/wejscie: src/wejscie/main.c src/wejscie/touchpad.c src/wejscie/gesty.c src/wejscie/touchpad.h $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ src/wejscie/main.c src/wejscie/touchpad.c src/wejscie/gesty.c $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# 0.10.0 (ADR 0042): the frame of the zones' windows (strefy.c) is drawn with przybornik's shapes, icons and text
EKRAN := src/ekran/main.c src/ekran/scena.c src/ekran/cien.c src/ekran/okna.c src/ekran/powierzchnie.c src/ekran/wskaznik.c src/ekran/gladzik.c src/ekran/rozped.c src/ekran/drm.c src/ekran/tryby.c src/ekran/zapis.c \
         src/ekran/zdjecie.c src/ekran/zalegle.c src/ekran/strefy.c src/ekran/strefy_kolor.c src/wspolne/k1_ramka.c src/ekran/strefy_dzwiek.c src/ekran/strefy_pliki.c src/ekran/opis.c src/ekran/rozmiar.c \
         src/ekran/wylaczanie.c src/ekran/kurtyna.c src/ekran/sen_ekran.c src/ekran/sen_obraz.c src/ekran/pelny.c src/ekran/glosnosc.c src/ekran/jasnosc.c src/ekran/przeciaganie.c src/ekran/schowek.c src/ekran/pomiar.c src/ekran/strefa_bufor.c src/ekran/odczyt.c src/ekran/warstwa.c src/ekran/pas_warstwy.c src/ekran/zabezpieczenia.c src/ekran/skala.c src/ekran/klatki_stref.c src/ekran/animacje.c src/wspolne/k1_skaluj.c \
         src/wspolne/k1_pomiar.c src/wspolne/k1_skala_auto.c src/wspolne/k1_jasnosc.c
EKRAN_PRZYB := src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c src/przybornik/k1_okno.c src/przybornik/k1_przeciaganie.c src/przybornik/k1_liczba.c src/przybornik/k1_wylaczanie.c src/przybornik/k1_opis_klient.c $(JEZYK) $(GEN)/k1_czcionki_dane.c
$(BIN)/ekran: $(EKRAN) src/ekran/ekran.h src/ekran/cien.h src/ekran/ruch.h src/ekran/sen_obraz.h src/ekran/tryby.h src/ekran/zalegle.h src/ekran/rozped.h src/ekran/odczyt.h src/ekran/pas_warstwy.h src/ekran/prost.h src/ekran/predkosc.h $(EKRAN_PRZYB) $(GRAFIKA) $(WSPOLNE) $(USLUGI) $(NAGL) $(NAGL_P) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(EKRAN) $(EKRAN_PRZYB) src/grafika/k1_grafika.c src/grafika/k1_skala.c $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

$(BIN)/logowanie: $(wildcard src/logowanie/*.c src/logowanie/*.h) $(PRZYB) $(WSPOLNE) $(USLUGI) $(NAGL) $(NAGL_P) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(sort $(wildcard src/logowanie/*.c)) $(PRZYB) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# the desktop shell in modules (0.7.5): main.c (loop), okna, pasek_gorny, pasek_dolny, menu_start — gui.h
GUI := $(sort $(wildcard src/gui/*.c)) src/aplikacje/zasoby/modele.c
$(BIN)/gui: $(GUI) src/aplikacje/zasoby/modele.h $(wildcard src/zewnetrzne/karty/*) src/gui/gui.h src/gui/pulpit_wew.h src/gui/powitanie.h $(PRZYB) $(WSPOLNE) $(USLUGI) $(NAGL) $(NAGL_P) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -Isrc/aplikacje/zasoby -o $@ $(GUI) $(PRZYB) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# an application is every .c file of its directory (the Kalkulator: main.c + its engine liczydlo.c) and what it shares
# with another one (APL_WSPOLNE_<program>: Ustawienia -> Zasilanie names the graphics cards as Zasoby do)
APL_WSPOLNE_ustawienia := src/aplikacje/zasoby/modele.c
$(BIN)/ustawienia $(BIN)/zasoby: src/aplikacje/zasoby/modele.h $(wildcard src/zewnetrzne/karty/*)
.SECONDEXPANSION:
$(BIN)/%: src/aplikacje/%/main.c $$(wildcard src/aplikacje/$$*/*.c src/aplikacje/$$*/*.h) $$(APL_WSPOLNE_$$*) $(PRZYB) $(WSPOLNE) $(USLUGI) \
          $(NAGL) $(NAGL_P) jadro/wersja.env | $(BIN)
	$(CC_K1) $(CFLAGS_K1) '-DK1_JADRO="$(JADRO)"' -o $@ $(wildcard src/aplikacje/$*/*.c) $(APL_WSPOLNE_$*) $(PRZYB) $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

# Fonts: rasterised on the host with FreeType (narzedzia/czcionki.c), compiled into the programs.
FT_CFLAGS = $(shell pkg-config --cflags freetype2)
FT_LIBS = $(shell pkg-config --libs freetype2)
# The spare characters (narzedzia/znaki.c, ADR 0123): scripts/zbuduj-strefe.sh runs it, with the fonts of strefy/czcionki.txt
$(OBJ)/znaki: narzedzia/znaki.c narzedzia/czcionki_kody.h src/grafika/k1_znaki.h src/grafika/k1_czcionka.h src/grafika/k1_skala.h \
		src/wspolne/k1_skala_auto.h | $(OBJ)
	$(CC_HOST) -std=c11 -O2 -Wall -Wextra -Werror -Isrc/wspolne -Isrc/grafika $(FT_CFLAGS) -o $@ narzedzia/znaki.c $(FT_LIBS)

$(OBJ)/czcionki: narzedzia/czcionki.c narzedzia/czcionki_kody.h src/grafika/k1_czcionka.h src/grafika/k1_skala.h src/wspolne/k1_skala_auto.h | $(OBJ)
	$(CC_HOST) -std=c11 -O1 -Wall -Wextra -Werror -Isrc/wspolne $(FT_CFLAGS) -o $@ narzedzia/czcionki.c $(FT_LIBS)

$(GEN)/k1_czcionki_dane.c: $(OBJ)/czcionki | $(GEN)
	$(OBJ)/czcionki $(CZCIONKI) > $@.tmp && mv $@.tmp $@

# The English texts (0.28.0): refuses a text of the interface without its English one (scripts/jezyki.py)
$(GEN)/k1_jezyk_dane.c: scripts/jezyki.py $(wildcard jezyki/angielski/*.txt src/gui/*.[ch] src/przybornik/*.[ch] src/logowanie/*.[ch] \
                        src/ekran/*.[ch] src/aplikacje/*/*.[ch] src/wspolne/*.[ch]) src/strefa/ekran_startu.c | $(GEN)
	python3 -I scripts/jezyki.py generuj . > $@.tmp && mv $@.tmp $@

TEST_SYS := $(sort $(wildcard testy/system/*.c))
$(BIN)/k1-test-systemu: $(TEST_SYS) testy/system/k1_test.h testy/system/t_bt.h testy/udawane_hid.h src/wspolne/k1_moduly.c src/wspolne/k1_nl.c src/wspolne/k1_nl.h src/wspolne/k1_sha1.c src/wspolne/k1_aes.c src/wspolne/k1_dzwiek.c src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c $(WSPOLNE) $(USLUGI) $(NAGL) | $(BIN)
	$(CC_K1) $(CFLAGS_K1) -o $@ $(TEST_SYS) src/wspolne/k1_moduly.c src/wspolne/k1_nl.c src/wspolne/k1_sha1.c src/wspolne/k1_aes.c src/wspolne/k1_dzwiek.c src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c $(WSPOLNE) $(USLUGI) $(LDFLAGS_K1)

$(BIN) $(OBJ) $(GEN):
	mkdir -p $@

# --- testy na hoście ---
$(OBJ)/test_cmdline: testy/host/test_cmdline.c src/wspolne/k1_cmdline.c src/wspolne/k1_cmdline.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_cmdline.c src/wspolne/k1_cmdline.c

$(OBJ)/test_moduly: testy/host/test_moduly.c src/wspolne/k1_moduly.c src/wspolne/k1_rodziny_kart.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_moduly.c src/wspolne/k1_moduly.c src/wspolne/k1_rodziny_kart.c

$(OBJ)/test_zdarzenie: testy/host/test_zdarzenie.c src/wspolne/k1_zdarzenie.c src/wspolne/k1_zdarzenie.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_zdarzenie.c src/wspolne/k1_zdarzenie.c

# 0.10.0 step 4: a touchpad in its own mode (src/wejscie/touchpad.c — pure)
$(OBJ)/test_dysk_strefy: testy/host/test_dysk_strefy.c src/strefa/dysk.c src/strefa/dysk.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_dysk_strefy.c src/strefa/dysk.c
# 0.10.1 step 2 (ADR 0044, D2): the upper limit of a zone's memory
$(OBJ)/test_inst_prawa: testy/host/test_inst_prawa.c src/nadzorca/inst_prawa.c src/nadzorca/inst_prawa.h $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_inst_prawa.c src/nadzorca/inst_prawa.c $(KOMUNIKAT) $(DOK_C)
# 0.30.2 (#168): an application of a zone that started itself again (a Discord that updated itself)
$(OBJ)/test_dysk_rosnie: testy/host/test_dysk_rosnie.c src/strefa/gosc/dysk_rosnie.c src/strefa/gosc/gosc.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -o $@ testy/host/test_dysk_rosnie.c src/strefa/gosc/dysk_rosnie.c
$(OBJ)/test_linki: testy/host/test_linki.c src/strefa/gosc/linki_adres.c src/strefa/gosc/linki.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -o $@ testy/host/test_linki.c src/strefa/gosc/linki_adres.c
$(OBJ)/test_aplikacja_ustawienia: testy/host/test_aplikacja_ustawienia.c src/strefa/gosc/aplikacja_ustawienia.c src/strefa/gosc/aplikacja.h src/strefa/gosc/aplikacja_spis.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -o $@ testy/host/test_aplikacja_ustawienia.c src/strefa/gosc/aplikacja_ustawienia.c
$(OBJ)/test_od_nowa: testy/host/test_od_nowa.c src/strefa/gosc/od_nowa.c src/strefa/gosc/od_nowa.h src/strefa/gosc/gosc.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -o $@ testy/host/test_od_nowa.c src/strefa/gosc/od_nowa.c
$(OBJ)/test_czas_goscia: testy/host/test_czas_goscia.c src/strefa/gosc/czas.c src/strefa/gosc/czas.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -o $@ testy/host/test_czas_goscia.c src/strefa/gosc/czas.c
$(OBJ)/test_id_maszyny: testy/host/test_id_maszyny.c src/strefa/gosc/id_maszyny.c src/strefa/gosc/gosc.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -o $@ testy/host/test_id_maszyny.c src/strefa/gosc/id_maszyny.c
$(OBJ)/test_sen_zasady: testy/host/test_sen_zasady.c src/nadzorca/sen_zasady.c src/nadzorca/sen_zasady.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_sen_zasady.c src/nadzorca/sen_zasady.c
$(OBJ)/test_sen_obraz: testy/host/test_sen_obraz.c src/ekran/sen_obraz.c src/ekran/sen_obraz.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/ekran -o $@ testy/host/test_sen_obraz.c src/ekran/sen_obraz.c
$(OBJ)/test_pamiec_przebieg: testy/host/test_pamiec_przebieg.c src/nadzorca/pamiec_stref.c src/nadzorca/pamiec_stref.h testy/host/k1_test_host.h src/wspolne/k1_uslugi.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_pamiec_przebieg.c src/nadzorca/pamiec_stref.c
$(OBJ)/test_pamiec_starty: testy/host/test_pamiec_starty.c src/nadzorca/pamiec_stref.c src/nadzorca/pamiec_stref.h testy/host/k1_test_host.h src/wspolne/k1_uslugi.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_pamiec_starty.c src/nadzorca/pamiec_stref.c
$(OBJ)/test_pamiec_stref: testy/host/test_pamiec_stref.c src/nadzorca/pamiec_stref.c src/nadzorca/pamiec_stref.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_pamiec_stref.c src/nadzorca/pamiec_stref.c
# 0.10.1 step 1 (S3): why a zone ended — the VMM's status and its sandbox's memory events
# 0.10.9 step 4 (ADR 0050): the zone image outside the core
# 0.14.0 step 1b (ADR 0066 pkt 4, T4): the hash tree of an application's image, checked in the VMM (images made by
# veritysetup: testy/host/obrazy_drzewa.sh; fuzzing: fuzz_drzewo)
# 0.14.0 step 3 (ADR 0070): HTTP CONNECT in the zone's relay (Discord's updater)
# 0.14.0 step 4 (ADR 0071): the frames of a zone's UDP port, the packets of its card k1udp
$(OBJ)/test_udp_strefy: testy/host/test_udp_strefy.c src/wspolne/k1_udp_strefy.c src/wspolne/k1_udp_strefy.h src/wspolne/k1_siec.c testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_udp_strefy.c src/wspolne/k1_udp_strefy.c src/wspolne/k1_siec.c
TEST_UDP_PORT := testy/host/test_udp_port.c src/strefa/udp.c src/wspolne/k1_udp_strefy.c src/wspolne/k1_log.c $(KOMUNIKAT) $(DOK_C)
$(OBJ)/test_udp_port: $(TEST_UDP_PORT) src/strefa/udp.h src/strefa/strefa.h src/wspolne/k1_udp_strefy.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ $(TEST_UDP_PORT)
$(OBJ)/test_pakiety: testy/host/test_pakiety.c src/strefa/przekaznik/pakiety.c src/strefa/przekaznik/pakiety.h src/wspolne/k1_siec.c testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/przekaznik -o $@ testy/host/test_pakiety.c src/strefa/przekaznik/pakiety.c src/wspolne/k1_siec.c
$(OBJ)/test_przekaznik_http: testy/host/test_przekaznik_http.c src/strefa/przekaznik/http.c src/strefa/przekaznik/http.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/przekaznik -o $@ testy/host/test_przekaznik_http.c src/strefa/przekaznik/http.c
# 0.14.0 step 3 (ADR 0070 T7): the reader of an application's package (gosc/rozpakuj.c, gzip.c with Wuffs; 0.32.6: a .deb)
ROZPAKUJ := src/strefa/gosc/rozpakuj.c src/strefa/gosc/rozpakuj_deb.c src/strefa/gosc/gzip.c
$(OBJ)/test_rozpakuj: testy/host/test_rozpakuj.c $(ROZPAKUJ) src/strefa/gosc/rozpakuj.h testy/host/gzip_proby.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -Isrc/zewnetrzne/wuffs -o $@ testy/host/test_rozpakuj.c $(ROZPAKUJ)
# 0.32.6 (ADR 0132): the list of a maker's APT repository and the addresses its package may come from
$(OBJ)/test_aplikacja_spis: testy/host/test_aplikacja_spis.c src/strefa/gosc/aplikacja_spis.c src/strefa/gosc/aplikacja_zrodlo.c $(wildcard src/strefa/gosc/*.h) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -o $@ testy/host/test_aplikacja_spis.c src/strefa/gosc/aplikacja_spis.c src/strefa/gosc/aplikacja_zrodlo.c
$(OBJ)/test_drzewo: testy/host/test_drzewo.c src/strefa/drzewo.c src/strefa/drzewo.h src/wspolne/k1_sha256.c testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_drzewo.c src/strefa/drzewo.c src/wspolne/k1_sha256.c
$(OBJ)/test_obraz_strefy: testy/host/test_obraz_strefy.c src/wspolne/k1_obraz_strefy.c src/wspolne/k1_obraz_strefy.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_obraz_strefy.c src/wspolne/k1_obraz_strefy.c

# 0.10.9 step 2 (ADR 0049 pkt 3): the film decoder's requests and messages
$(OBJ)/test_dzwiek: testy/host/test_dzwiek.c src/wspolne/k1_dzwiek.c src/wspolne/k1_dzw_tor.c src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_dzwiek.c src/wspolne/k1_dzwiek.c src/wspolne/k1_dzw_tor.c src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c $(KOMUNIKAT) $(DOK_C) -lm

# 0.13.5 step 1 (ADR 0065): the microphone — who may hear it, its state, its messages, its path and a listener's ring
$(OBJ)/test_mikrofon: testy/host/test_mikrofon.c src/wspolne/k1_mikrofon.c src/wspolne/k1_mikrofon.h src/wspolne/k1_dzwiek.c src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_mikrofon.c src/wspolne/k1_mikrofon.c src/wspolne/k1_dzwiek.c src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c $(KOMUNIKAT) $(DOK_C) -lm

# 0.12.3 step 1 (ADR 0055): the sound path — the measurements of the plan (noise, harmonics, the quietest tone), the
# limiter, the dither, "przezroczystość", the card's formats
$(OBJ)/test_dzw_tor: testy/host/test_dzw_tor.c src/wspolne/k1_dzwiek.c src/wspolne/k1_dzw_tor.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_dzw_tor.c src/wspolne/k1_dzwiek.c src/wspolne/k1_dzw_tor.c -lm

$(OBJ)/test_korektor: testy/host/test_korektor.c src/wspolne/k1_korektor.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_korektor.c src/wspolne/k1_korektor.c -lm

# 0.12.3 step 3 (ADR 0055 points 14–19): Kons Spatial Audio — the crossovers, the head model, the speakers, the level
$(OBJ)/test_przestrzen: testy/host/test_przestrzen.c src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c src/wspolne/k1_prz_proba.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_przestrzen.c src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c src/wspolne/k1_prz_proba.c -lm

# 0.13.0 (ADR 0056): the footer of the download zone — the time of HTTPS
# 0.13.0 step 3 (ADR 0058): the rescue mode's report onto a FAT16/FAT32 stick (images: testy/host/obrazy_raport.sh)
$(OBJ)/test_raport: testy/host/test_raport.c src/instalator/raport.c src/instalator/raport.h $(CZYTNIK_FAT) $(DOK_C) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/instalator -o $@ testy/host/test_raport.c src/instalator/raport.c $(CZYTNIK_FAT) $(DOK_C)
# 0.32.3 (ADR 0130): network cards on USB — without a driver, a "driver CD", which Wi-Fi card K1 uses
$(OBJ)/test_usb_siec: testy/host/test_usb_siec.c src/wspolne/k1_usb_siec.c src/wspolne/k1_bez_ster.c src/wspolne/k1_bez_ster.h src/wspolne/k1_usb_siec.h src/wspolne/k1_siec.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_usb_siec.c src/wspolne/k1_usb_siec.c src/wspolne/k1_bez_ster.c
# 0.13.0 step 5 (ADR 0060): an input device in sysfs — what it is, on USB, its mark
$(OBJ)/test_urz_wejscia: testy/host/test_urz_wejscia.c src/wspolne/k1_urz_wejscia.c src/wspolne/k1_urz_wejscia.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_urz_wejscia.c src/wspolne/k1_urz_wejscia.c
# 0.21.0 step 2 (ADR 0089): the automatic interface scale from the screen's size
$(OBJ)/test_jasnosc: testy/host/test_jasnosc.c src/wspolne/k1_jasnosc.c src/wspolne/k1_jasnosc.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_jasnosc.c src/wspolne/k1_jasnosc.c
$(OBJ)/test_skala_auto: testy/host/test_skala_auto.c src/wspolne/k1_skala_auto.c src/wspolne/k1_skala_auto.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_skala_auto.c src/wspolne/k1_skala_auto.c
$(OBJ)/test_tpm: testy/host/test_tpm.c src/wspolne/k1_tpm.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_tpm.c src/wspolne/k1_tpm.c
$(OBJ)/test_stopka: testy/host/test_stopka.c src/wspolne/k1_stopka.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_stopka.c src/wspolne/k1_stopka.c

$(OBJ)/test_filmy: testy/host/test_filmy.c $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_filmy.c $(KOMUNIKAT) $(DOK_C)
# 0.10.9 step 5: the graphics broker's requests, buffers and messages
$(OBJ)/test_posrednik: testy/host/test_posrednik.c $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_posrednik.c $(KOMUNIKAT) $(DOK_C)
# 0.16.5 (the GPU report K2, S3): the broker's fences — in order per timeline, moved, never ending the broker
# 0.26.0 (ADR 0097): the seccomp filters of the sandbox, run by an interpreter; the graphics card's ioctls of each service
# 0.29.5 (ADR 0112): and nadzorca's filter with every profile in it (src/nadzorca/profile.c)
$(OBJ)/test_filtr: testy/host/test_filtr.c src/wspolne/k1_filtr.c src/nadzorca/profile.c src/wspolne/k1_rodziny_kart.c $(wildcard src/nadzorca/*.h) src/ladowacz/wywolania.h $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -isystem $(NAGLOWKI) -Isrc/nadzorca -o $@ testy/host/test_filtr.c src/wspolne/k1_filtr.c src/nadzorca/profile.c src/wspolne/k1_rodziny_kart.c
# the same lists as numbers: scripts/sprawdz-ioctle.py compares them with the built programs (scripts/zbuduj-obraz.sh)
$(OBJ)/wypisz_ioctle: testy/host/wypisz_ioctle.c src/nadzorca/ioctle_karty.h $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -isystem $(NAGLOWKI) -Isrc/nadzorca -o $@ testy/host/wypisz_ioctle.c
# 0.29.5: the walk over netlink's messages (nadzorca: addresses, Wi-Fi)
$(OBJ)/test_nl: testy/host/test_nl.c src/wspolne/k1_nl.c src/wspolne/k1_nl.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_nl.c src/wspolne/k1_nl.c
# the calls of nadzorca, ladowacz and PID 1, for scripts/sprawdz-wywolania.py
$(OBJ)/wypisz_wywolania: testy/host/wypisz_wywolania.c src/wspolne/k1_filtr.c src/nadzorca/wywolania.h src/init/wywolania.h src/ladowacz/wywolania.h $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -isystem $(NAGLOWKI) -o $@ testy/host/wypisz_wywolania.c src/wspolne/k1_filtr.c
$(OBJ)/test_plot: testy/host/test_plot.c src/posrednik/plot.c src/posrednik/posrednik.h $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_plot.c src/posrednik/plot.c $(KOMUNIKAT) $(DOK_C)
# the requests of each family of cards: testy/host/test_posrednik_<driver>.c with src/wspolne/k1_posr_<driver>.c
$(OBJ)/test_posrednik_%: testy/host/test_posrednik_%.c src/wspolne/k1_posr_%.c src/wspolne/k1_posrednik.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_posrednik_$*.c src/wspolne/k1_posr_$*.c src/wspolne/k1_posrednik.c
# 0.31.5 (ADR 0126): the table of the families of cards, and the contract every family of the broker keeps — the broker's own
# files with a fake card (the kernel's layouts: build/naglowki; glibc's ioctl takes an unsigned long, musl's an int)
TEST_RODZIN := $(filter-out src/posrednik/main.c src/posrednik/testowy.c src/posrednik/wysylka.c,$(POSREDNIK)) $(POSR_RODZINY)
$(OBJ)/test_rodziny_kart: testy/host/test_rodziny_kart.c $(wildcard testy/host/karta_*.h) $(TEST_RODZIN) $(wildcard src/posrednik/*.h) $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-sign-conversion -isystem $(NAGLOWKI) -Isrc/posrednik -o $@ testy/host/test_rodziny_kart.c $(TEST_RODZIN) $(WSPOLNE) $(KOMUNIKAT) $(DOK_C)

$(OBJ)/test_powod_strefy: testy/host/test_powod_strefy.c src/nadzorca/strefy_powod.c src/nadzorca/strefy_powod.h $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_powod_strefy.c src/nadzorca/strefy_powod.c
$(OBJ)/test_sesje: testy/host/test_sesje.c src/nadzorca/sesje.c src/nadzorca/sesje.h $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_sesje.c src/nadzorca/sesje.c $(KOMUNIKAT) $(DOK_C) src/wspolne/k1_uslugi.c
$(OBJ)/test_touchpad: testy/host/test_touchpad.c src/wejscie/touchpad.c src/wejscie/gesty.c src/wejscie/touchpad.h src/wspolne/k1_zdarzenie.c \
	src/wspolne/k1_zdarzenie.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/wejscie -o $@ testy/host/test_touchpad.c src/wejscie/touchpad.c src/wejscie/gesty.c src/wspolne/k1_zdarzenie.c -lm

$(OBJ)/test_komunikat: testy/host/test_komunikat.c testy/host/test_komunikat_pliki.c testy/host/test_komunikat_strefy.c testy/host/test_komunikat_pobrane.c testy/host/test_komunikat_ochrona.c testy/host/test_komunikat_muzyka.c testy/host/test_komunikat_skala.c testy/host/test_komunikat_jasnosc.c testy/host/test_komunikat_gladzik.c testy/host/test_komunikat_powiad.c testy/host/test_komunikat_ladowacz.c testy/host/test_komunikat_pisarz.c testy/host/test_komunikat_zasoby.c testy/host/test_komunikat_jezyk.c testy/host/test_komunikat_sen.c testy/host/test_komunikat.h $(KOMUNIKAT) src/wspolne/k1_kanal.c src/wspolne/k1_komunikat.h src/wspolne/k1_kanal.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_komunikat.c testy/host/test_komunikat_pliki.c testy/host/test_komunikat_strefy.c testy/host/test_komunikat_pobrane.c testy/host/test_komunikat_ochrona.c testy/host/test_komunikat_muzyka.c testy/host/test_komunikat_skala.c testy/host/test_komunikat_jasnosc.c testy/host/test_komunikat_gladzik.c testy/host/test_komunikat_powiad.c testy/host/test_komunikat_ladowacz.c testy/host/test_komunikat_pisarz.c testy/host/test_komunikat_zasoby.c testy/host/test_komunikat_jezyk.c testy/host/test_komunikat_sen.c $(KOMUNIKAT) $(DOK_C) src/wspolne/k1_kanal.c

$(OBJ)/test_pomiar: testy/host/test_pomiar.c src/wspolne/k1_pomiar.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_pomiar.c src/wspolne/k1_pomiar.c
# 0.20.0 (ADR 0086): the colour of a zone window's title bar
$(OBJ)/test_ramka: testy/host/test_ramka.c src/wspolne/k1_ramka.c src/wspolne/k1_ramka.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_ramka.c src/wspolne/k1_ramka.c -lm
# 0.28.6: the bar of a zone's window as ekran draws it, at every scale, with the button "Pliki" — the parts of ekran it takes
PASEK_STREFY := src/ekran/strefy.c src/ekran/strefy_pliki.c src/ekran/strefy_dzwiek.c src/ekran/skala.c src/wspolne/k1_ramka.c
$(OBJ)/test_pasek_strefy: testy/host/test_pasek_strefy.c $(PASEK_STREFY) src/ekran/ekran.h src/ekran/prost.h $(EKRAN_PRZYB) $(GRAFIKA) \
		$(WSPOLNE) $(USLUGI) $(NAGL) $(NAGL_P) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -isystem $(NAGLOWKI) -Isrc/ekran -o $@ testy/host/test_pasek_strefy.c $(PASEK_STREFY) $(EKRAN_PRZYB) \
		src/grafika/k1_grafika.c src/grafika/k1_skala.c $(WSPOLNE) $(USLUGI) -lm
$(OBJ)/test_modele: testy/host/test_modele.c src/aplikacje/zasoby/modele.c src/aplikacje/zasoby/modele.h $(JEZYK) testy/host/k1_test_host.h \
                    $(wildcard src/zewnetrzne/karty/*) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/aplikacje/zasoby -o $@ testy/host/test_modele.c src/aplikacje/zasoby/modele.c $(JEZYK)

$(OBJ)/test_karty: testy/host/test_karty.c src/wspolne/k1_karty.c src/wspolne/k1_karty.h src/wspolne/k1_rodziny_kart.c src/wspolne/k1_rodziny_kart.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_karty.c src/wspolne/k1_karty.c src/wspolne/k1_rodziny_kart.c
$(OBJ)/test_karta_pomiar: testy/host/test_karta_pomiar.c src/wspolne/k1_karta_pomiar.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_karta_pomiar.c src/wspolne/k1_karta_pomiar.c
$(OBJ)/test_siec_pomiar: testy/host/test_siec_pomiar.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_siec_pomiar.c

$(OBJ)/test_log: testy/host/test_log.c src/wspolne/k1_log.c src/wspolne/k1_log.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_log.c src/wspolne/k1_log.c

$(OBJ)/test_bateria: testy/host/test_bateria.c src/nadzorca/bateria.c src/nadzorca/bateria.h $(KOMUNIKAT) src/wspolne/k1_komunikat.h \
		src/wspolne/k1_io.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_bateria.c src/nadzorca/bateria.c $(KOMUNIKAT) $(DOK_C)

# 0.10.7 step 6: the screen "Wyłączanie" as ekran draws it (test-wzorce compares it with its references)
$(OBJ)/podglad_wylaczania: testy/host/podglad_wylaczania.c src/przybornik/k1_wylaczanie.c src/przybornik/k1_wylaczanie.h \
		src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c src/przybornik/k1_okno.c $(JEZYK) $(GRAFIKA) $(NAGL_P) $(GEN)/k1_czcionki_dane.c | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/wspolne -Isrc/grafika -Isrc/przybornik -I$(GEN) -o $@ testy/host/podglad_wylaczania.c \
		src/przybornik/k1_wylaczanie.c src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c src/przybornik/k1_okno.c src/grafika/k1_grafika.c src/grafika/k1_skala.c \
		$(JEZYK) $(GEN)/k1_czcionki_dane.c -lm

# 0.30.0 (ADR 0113): the start screen of a session, as its VMM draws it
$(OBJ)/podglad_startu: testy/host/podglad_startu.c src/strefa/ekran_startu.c src/strefa/ekran_startu.h $(HOST_PRZYB) $(NAGL_P) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/podglad_startu.c src/strefa/ekran_startu.c $(HOST_PRZYB) -lm

# 0.14.8 step 1 (D2): the Instalator window with the map, as the window draws it (test-wzorce compares it)
INST_OKNO := src/aplikacje/instalacja/ekrany.c src/aplikacje/instalacja/uklad.c src/aplikacje/instalacja/mapa_dysku.c src/aplikacje/instalacja/obok.c \
             src/aplikacje/instalacja/ocena.c src/aplikacje/instalacja/awaria.c src/przybornik/k1_raport_opis.c
$(OBJ)/podglad_instalatora: testy/host/podglad_instalatora.c $(INST_OKNO) src/aplikacje/instalacja/instalacja.h \
		src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c src/przybornik/k1_okno.c src/przybornik/k1_wycinek.c src/przybornik/k1_przewijane.c src/przybornik/k1_menu.c $(GRAFIKA) $(NAGL_P) \
		$(JEZYK) $(GEN)/k1_czcionki_dane.c src/wspolne/k1_log.c src/wspolne/k1_uslugi.c $(KOMUNIKAT) $(DOK_C) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/wspolne -Isrc/grafika -Isrc/przybornik -Isrc/aplikacje/instalacja -I$(GEN) -o $@ \
		testy/host/podglad_instalatora.c $(INST_OKNO) src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c src/przybornik/k1_okno.c \
		src/przybornik/k1_wycinek.c src/przybornik/k1_przewijane.c src/przybornik/k1_menu.c src/grafika/k1_grafika.c src/grafika/k1_skala.c $(JEZYK) $(GEN)/k1_czcionki_dane.c src/wspolne/k1_log.c src/wspolne/k1_uslugi.c $(KOMUNIKAT) $(DOK_C) -lm

# 0.28.0 (#114, ADR 0101): the welcome screen of a start from a stick, as gui draws it (test-wzorce compares it)
POWITANIE := src/gui/powitanie_rys.c src/gui/powitanie_komp.c src/aplikacje/zasoby/modele.c
$(OBJ)/podglad_powitania: testy/host/podglad_powitania.c $(POWITANIE) src/gui/powitanie.h src/aplikacje/zasoby/modele.h $(HOST_PRZYB) $(NAGL_P) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/gui -Isrc/aplikacje/zasoby -o $@ testy/host/podglad_powitania.c $(POWITANIE) $(HOST_PRZYB) -lm

$(OBJ)/podglad_grafiki: testy/host/podglad_grafiki.c $(GRAFIKA) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/podglad_grafiki.c src/grafika/k1_grafika.c src/grafika/k1_skala.c -lm

$(OBJ)/test_znaki: testy/host/test_znaki.c $(HOST_PRZYB) $(NAGL_P) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_znaki.c $(HOST_PRZYB) -lm

$(OBJ)/test_przybornik: testy/host/test_przybornik.c $(HOST_PRZYB) $(NAGL_P) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_przybornik.c $(HOST_PRZYB) -lm

# 0.28.5: a program with a window starts with all the settings ekran sends, however slowly they come
$(OBJ)/test_klient_start: testy/host/test_klient_start.c $(HOST_PRZYB) $(NAGL_P) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_klient_start.c $(HOST_PRZYB) -lm

# 0.8.2 step 5: the menu under the right mouse button — its rows for every type and place, layout, drawing
$(OBJ)/test_menu: testy/host/test_menu.c $(HOST_PRZYB) $(NAGL_P) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_menu.c $(HOST_PRZYB) -lm
$(OBJ)/test_lista: testy/host/test_lista.c $(HOST_PRZYB) $(NAGL_P) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_lista.c $(HOST_PRZYB) -lm

# 0.26.0 (ADR 0097): a part of a window that scrolls (Sklep's tiles, the cards of Ustawienia → Aplikacje)
$(OBJ)/test_przewijane: testy/host/test_przewijane.c $(HOST_PRZYB) src/wspolne/k1_odbior.c $(NAGL_P) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_przewijane.c $(HOST_PRZYB) src/wspolne/k1_odbior.c -lm

# 0.8.2 step 6: dragging — the table of rules (every source and target), the windows of a question, the selection of many
$(OBJ)/test_przeciaganie: testy/host/test_przeciaganie.c $(HOST_PRZYB) $(NAGL_P) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_przeciaganie.c $(HOST_PRZYB) -lm

# 0.8.0 (ADR 0030): a K1-DANE partition with notes in the format of 0.5.8–0.7.6 (scripts/test-pliki.sh)
$(OBJ)/notatki_w_plikach: testy/host/notatki_w_plikach.c $(DOK_TEST) $(wildcard src/skarbiec/*.h) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -DK1_CZAS_BUDOWY=$(CZAS_TESTU) -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ \
		testy/host/notatki_w_plikach.c $(DOK_TEST)


# 0.8.2 (ADR 0036): format 2 of the vault — segments, the spis, compaction one segment at a time
# the measurement of the plan's step 1 (not in testy-host: it writes gigabytes): optimised, without ASan
$(OBJ)/pomiar_magazynu: testy/host/pomiar_magazynu.c $(MAGAZYN) src/skarbiec/magazyn.h | $(OBJ)
	gcc -std=c11 -O2 -D_GNU_SOURCE -Wall -Wextra -Werror -Isrc/wspolne -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ testy/host/pomiar_magazynu.c $(MAGAZYN)
# 0.27.0 (ADR 0099): the vault's vector cipher against Monocypher; rows of pixels against the formula for one pixel
$(OBJ)/test_szyfr: testy/host/test_szyfr.c src/skarbiec/szyfr.c src/skarbiec/szyfr.h $(MONOCYPHER) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_szyfr.c src/skarbiec/szyfr.c $(MONOCYPHER)
$(OBJ)/test_cien: testy/host/test_cien.c src/ekran/cien.c src/ekran/cien.h src/ekran/prost.h src/ekran/ruch.h $(HOST_PRZYB) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/ekran -o $@ testy/host/test_cien.c src/ekran/cien.c $(HOST_PRZYB) -lm

$(OBJ)/test_nakladanie: testy/host/test_nakladanie.c $(GRAFIKA) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_nakladanie.c src/grafika/k1_grafika.c src/grafika/k1_skala.c -lm
$(OBJ)/test_odcinki: testy/host/test_odcinki.c testy/host/k1_ram_dysk.h $(MAGAZYN) src/skarbiec/magazyn.h src/skarbiec/magazyn_wew.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_odcinki.c $(MAGAZYN)
# 0.31.0 (ADR 0121): a tool of scripts/test-sen.sh — the key of a vault, to look for in the memory of a sleeping machine
$(OBJ)/klucz_magazynu: testy/host/klucz_magazynu.c $(MAGAZYN) src/skarbiec/magazyn.h src/skarbiec/magazyn_wew.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ testy/host/klucz_magazynu.c $(MAGAZYN)
$(OBJ)/test_odcinki_pelny: testy/host/test_odcinki_pelny.c testy/host/k1_ram_dysk.h $(MAGAZYN) src/skarbiec/magazyn.h src/skarbiec/magazyn_wew.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_odcinki_pelny.c $(MAGAZYN)

# 0.8.0 step 4: dekoder on pictures made by Pillow (testy/host/obrazy_dekoder.py).
$(OBJ)/test_dekoder: testy/host/test_dekoder.c $(DEKODER_OBRAZ) src/dekoder/obraz.h $(WUFFS) testy/host/k1_test_host.h $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/dekoder -Isrc/zewnetrzne/wuffs -o $@ testy/host/test_dekoder.c \
		$(DEKODER_OBRAZ) $(DOK_C) src/wspolne/k1_uslugi.c -lm

# 0.17.5 (ADR 0084): the music decoder's parts on music made once by ffmpeg (testy/host/korpus-muzyka) and WAV the test
# writes; the decoders of src/zewnetrzne/muzyka as in K1 (warnings of their code: -isystem, as there).
MUZYKA_HOST := src/dekoder_muzyki/opis.c src/dekoder_muzyki/tagi.c src/wspolne/k1_przelicz.c \
	src/dekoder_muzyki/biblioteki.c src/dekoder_muzyki/graj.c src/wspolne/k1_muzyka.c src/wspolne/k1_memfd.c
$(OBJ)/test_muzyka: testy/host/test_muzyka.c testy/host/test_muzyka_przelicz.c testy/host/test_muzyka.h $(MUZYKA_HOST) \
		src/dekoder_muzyki/dekoder_muzyki.h $(wildcard src/zewnetrzne/muzyka/*) testy/host/k1_test_host.h $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/dekoder_muzyki -isystem src/zewnetrzne/muzyka -o $@ testy/host/test_muzyka.c \
		testy/host/test_muzyka_przelicz.c $(MUZYKA_HOST) $(DOK_C) src/wspolne/k1_uslugi.c -lm

# 0.8.0 step 3: FAT reader on images made by mtools/sfdisk (testy/host/obrazy_fat.sh), and the list format
# 0.30.0 (ADR 0116): the common reader on images other programs made (testy/host/obrazy-pendrive)
# 0.30.0 (ADR 0116): what writes onto a stick (pisarz, the host test test_zapis, fuzz_zapis)
$(OBJ)/test_zapis: testy/host/test_zapis.c $(ZAPIS) src/wspolne/k1_pendrive.c $(DOK_C) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_zapis.c $(ZAPIS) src/wspolne/k1_pendrive.c $(DOK_C)
$(OBJ)/test_wolumin: testy/host/test_wolumin.c $(WOLUMIN) src/wspolne/k1_pendrive.c $(DOK_C) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_wolumin.c $(WOLUMIN) src/wspolne/k1_pendrive.c $(DOK_C)

$(OBJ)/test_fat: testy/host/test_fat.c $(CZYTNIK_FAT) src/wspolne/k1_pendrive.c $(DOK_C) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_fat.c $(CZYTNIK_FAT) src/wspolne/k1_pendrive.c \
		$(DOK_C) src/wspolne/k1_uslugi.c

# 0.14.8 step 1 (ADR 0072): the map of the disks — other systems' partition tables read and checked
$(OBJ)/test_gpt: testy/host/test_gpt.c src/instalator/gpt_czytaj.c src/instalator/gpt_czytaj.h src/wspolne/k1_gpt.c \
		src/wspolne/k1_mapa.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/instalator -o $@ testy/host/test_gpt.c src/instalator/gpt_czytaj.c src/wspolne/k1_gpt.c src/wspolne/k1_mapa.c
# 0.14.8 step 2 (ADR 0076): K1 beside another system — the write window and K1's entries in someone else's GPT
GPT_OBOK := src/instalator/gpt_obok.c src/instalator/gpt_czytaj.c src/wspolne/k1_gpt.c src/wspolne/k1_mapa.c src/wspolne/k1_okno_zapisu.c
$(OBJ)/test_gpt_obok: testy/host/test_gpt_obok.c $(GPT_OBOK) $(wildcard src/instalator/gpt*.h) $(NAGL) \
		testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/instalator -o $@ testy/host/test_gpt_obok.c $(GPT_OBOK)
# 0.31.0 (ADR 0122): nadzorca's checks of what zwiadowca read for it
ZWIAD := src/wspolne/k1_zwiad.c $(PLYTA) src/wspolne/k1_efi_wpis.c src/wspolne/k1_gpt.c $(EFI)
$(OBJ)/test_zwiad: testy/host/test_zwiad.c $(ZWIAD) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_zwiad.c $(ZWIAD)
# 0.33.6 (ADR 0136): the block of K1's disc
$(OBJ)/test_plyta: testy/host/test_plyta.c $(PLYTA) src/wspolne/k1_plyta.h $(MONOCYPHER) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_plyta.c $(PLYTA) $(MONOCYPHER)
$(OBJ)/test_efi_wpis: testy/host/test_efi_wpis.c src/wspolne/k1_efi_wpis.c src/wspolne/k1_efi_wpis.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/wspolne -o $@ testy/host/test_efi_wpis.c src/wspolne/k1_efi_wpis.c
$(OBJ)/test_instalator: testy/host/test_instalator.c src/wspolne/k1_gpt.c src/nadzorca/dyski.c src/nadzorca/dyski.h \
		$(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_instalator.c src/wspolne/k1_gpt.c src/nadzorca/dyski.c

# 0.9.0 step 8: the clock from the internet — SNTP packets, a round of several sources, the messages of the clock
$(OBJ)/test_czas: testy/host/test_czas.c $(SIEC) $(wildcard src/siec/*.h) $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/siec -o $@ testy/host/test_czas.c src/siec/sntp.c src/siec/czas.c $(KOMUNIKAT) $(DOK_C)

# 0.9.0 step 6 (ADR 0039): addresses, the messages of siec, DHCP packets and the client
# 0.9.1 step 1: the Wi-Fi networks from the air (src/siec/wifi.c) and the shared names and messages (k1_wifi.c)
$(OBJ)/test_krypto: testy/host/test_krypto.c src/wspolne/k1_sha1.c src/wspolne/k1_aes.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_krypto.c src/wspolne/k1_sha1.c src/wspolne/k1_aes.c
$(OBJ)/test_wpa: testy/host/test_wpa.c src/siec/wpa.c src/siec/eapol.c src/siec/wpa.h src/siec/eapol.h src/wspolne/k1_sha1.c src/wspolne/k1_aes.c src/wspolne/k1_wifi.c $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/siec -o $@ testy/host/test_wpa.c src/siec/wpa.c src/siec/eapol.c src/wspolne/k1_sha1.c src/wspolne/k1_aes.c src/wspolne/k1_wifi.c
$(OBJ)/test_wifi_polacz: testy/host/test_wifi_polacz.c src/siec/wifi.c src/siec/pamiec.c src/siec/wifi.h src/siec/pamiec.h $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/siec -o $@ testy/host/test_wifi_polacz.c src/siec/wifi.c src/siec/pamiec.c $(KOMUNIKAT) $(DOK_C)
# 0.10.0 step 1 (ADR 0042): the zones' virtqueues and virtio-mmio, the start of the zone kernel (fuzzing: fuzz_virtq)
# 0.13.2 step 4: the zone's VA driver against a fake K1 that checks every request as the film decoder does (lacze.c —
# virtio-gpu — is replaced by testy/host/va_k1_falszywe.c)
$(OBJ)/test_va_strefy: testy/host/test_va_strefy.c testy/host/va_k1_falszywe.c testy/host/va_k1_falszywe.h $(VA_STREFY) \
		src/strefa/gosc/va/sterownik.h src/wspolne/k1_filmy.c src/wspolne/k1_filmy.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc/va -o $@ testy/host/test_va_strefy.c testy/host/va_k1_falszywe.c \
	    $(filter-out src/strefa/gosc/va/lacze.c,$(VA_STREFY)) src/wspolne/k1_filmy.c -lpthread
# 0.27.0 (ADR 0099): the streams on their way to the graphics broker
$(OBJ)/test_gpu_potok: testy/host/test_gpu_potok.c src/strefa/gpu_potok.c src/strefa/gpu_potok.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_gpu_potok.c src/strefa/gpu_potok.c
# 0.10.9 step 6: the bridge of fast graphics in the VMM (fuzzing: fuzz_gpu_most)
# 0.13.2 step 3: with the film context (gpu_filmy.c; k1_kf_sprawdz from k1_filmy.c)
$(OBJ)/test_gpu_most: testy/host/test_gpu_most.c testy/host/gpu_most_falszywy.h src/strefa/gpu_most.c src/strefa/gpu_most.h \
	src/strefa/gpu_capset.c src/strefa/gpu_capset.h src/wspolne/k1_rodziny_kart.c \
	src/strefa/gpu_filmy.c src/wspolne/k1_filmy.c src/wspolne/k1_filmy.h $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_gpu_most.c src/strefa/gpu_most.c src/strefa/gpu_capset.c \
	    src/strefa/gpu_filmy.c src/wspolne/k1_filmy.c src/wspolne/k1_rodziny_kart.c
# 0.12.0 step 3: the guest's sound card (virtio-snd) — its control requests and transfers (pure)
$(OBJ)/test_blk: testy/host/test_blk.c src/strefa/blk_prosba.c src/strefa/blk_prosba.h src/strefa/virtq.c src/strefa/virtq.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_blk.c src/strefa/blk_prosba.c src/strefa/virtq.c
# 0.26.0 (ADR 0097): the threads that read the images, with the real queues
TEST_BLK_WATKI := testy/host/test_blk_watki.c src/strefa/blk.c src/strefa/blk_prosba.c src/strefa/virtq.c src/strefa/mmio.c src/wspolne/k1_log.c
$(OBJ)/test_blk_watki: $(TEST_BLK_WATKI) $(wildcard src/strefa/*.h) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ $(TEST_BLK_WATKI) -lpthread
$(OBJ)/test_virtio_dzwiek: testy/host/test_virtio_dzwiek.c src/strefa/dzwiek_prosby.c src/strefa/dzwiek.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_virtio_dzwiek.c src/strefa/dzwiek_prosby.c
$(OBJ)/test_virtio: testy/host/test_virtio.c src/strefa/virtq.c src/strefa/mmio.c src/strefa/linia.c $(wildcard src/strefa/*.h) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_virtio.c src/strefa/virtq.c src/strefa/mmio.c src/strefa/linia.c
LACZE_LACZNIKA := src/lacznik/protokoly.c src/lacznik/rozmowa.c src/strefa/polaczenia.c src/strefa/lacznik_lacze.c src/wspolne/k1_memfd.c
# 0.10.0 step 2 (ADR 0043 T9): the zones' connector — SOCKS5, DNS, the D3 rule, the messages (fuzzing: fuzz_lacznik)
$(OBJ)/test_lacznik: testy/host/test_lacznik.c src/lacznik/protokoly.c src/lacznik/protokoly.h src/strefa/linia.c src/strefa/linia.h $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -Isrc/lacznik -o $@ testy/host/test_lacznik.c src/lacznik/protokoly.c src/strefa/linia.c $(KOMUNIKAT) $(DOK_C)
# 0.31.0 (ADR 0124): the VMM's connections with the zone's connector as its own process — the real program's parts on both ends
$(OBJ)/test_lacze_lacznika: testy/host/test_lacze_lacznika.c $(LACZE_LACZNIKA) $(wildcard src/lacznik/*.h src/strefa/*.h) $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -Isrc/lacznik -o $@ testy/host/test_lacze_lacznika.c $(LACZE_LACZNIKA) $(KOMUNIKAT) $(DOK_C)
# 0.10.1 step 2 (ADR 0044): the balloon's lists, blocks and statistics (fuzzing: fuzz_balon)
$(OBJ)/test_palce: testy/host/test_palce.c src/strefa/kompozytor/palce.c src/strefa/kompozytor/palce.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/kompozytor -o $@ testy/host/test_palce.c src/strefa/kompozytor/palce.c
$(OBJ)/test_zawartosc: testy/host/test_zawartosc.c src/strefa/kompozytor/zawartosc.c src/strefa/kompozytor/kompozytor.h src/wspolne/k1_pomiar.c testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/kompozytor -o $@ testy/host/test_zawartosc.c src/strefa/kompozytor/zawartosc.c src/wspolne/k1_pomiar.c
$(OBJ)/test_tlo: testy/host/test_tlo.c src/strefa/tlo.c src/strefa/tlo.h src/strefa/virtq.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_tlo.c src/strefa/tlo.c
$(OBJ)/test_pliki_strefy: testy/host/test_pliki_strefy.c src/wspolne/k1_pliki_strefy.c src/wspolne/k1_pliki_strefy.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_pliki_strefy.c src/wspolne/k1_pliki_strefy.c src/wspolne/k1_schowek.c
$(OBJ)/test_strefy_do: testy/host/test_strefy_do.c src/nadzorca/strefy_do.c src/nadzorca/nadzorca.h src/wspolne/k1_kanal.c src/wspolne/k1_memfd.c $(KOMUNIKAT) $(DOK_C) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -Wl,--wrap=clock_gettime -o $@ testy/host/test_strefy_do.c src/nadzorca/strefy_do.c src/wspolne/k1_kanal.c src/wspolne/k1_memfd.c src/wspolne/k1_log.c $(KOMUNIKAT) $(DOK_C) src/wspolne/k1_uslugi.c
$(OBJ)/test_pliki_do: testy/host/test_pliki_do.c src/strefa/pliki_do.c src/strefa/pliki.h src/wspolne/k1_memfd.c $(KOMUNIKAT) $(DOK_C) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_pliki_do.c src/strefa/pliki_do.c src/wspolne/k1_memfd.c $(KOMUNIKAT) $(DOK_C)
# 0.11.4: the folders the zone's agent watches (inotify on a real folder tree)
$(OBJ)/test_agent_foldery: testy/host/test_agent_foldery.c src/strefa/agent/foldery.c src/strefa/agent/agent.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/agent -Isrc/strefa -o $@ testy/host/test_agent_foldery.c src/strefa/agent/foldery.c
# 0.28.5 (ADR 0105): the agent's part of K1's window of files, with its real folders and files from K1
AGENT_OKNO := src/strefa/agent/okno.c src/strefa/agent/foldery.c src/strefa/agent/odbior.c
$(OBJ)/test_agent_okno: testy/host/test_agent_okno.c $(AGENT_OKNO) src/strefa/agent/agent.h src/strefa/okno_gniazdo.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/agent -Isrc/strefa -o $@ testy/host/test_agent_okno.c $(AGENT_OKNO)
# 0.28.5 (ADR 0105): the module of GTK with a GTK the test plays
$(OBJ)/test_modul_gtk: testy/host/test_modul_gtk.c src/strefa/modul/main.c src/strefa/modul/fokus.c src/strefa/modul/gtk.h src/strefa/modul/modul.h src/strefa/okno_gniazdo.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -Isrc/strefa/modul -D'OKNO_GNIAZDO="$(OBJ)/test-okno.sock"' -o $@ testy/host/test_modul_gtk.c src/strefa/modul/main.c src/strefa/modul/fokus.c
# 0.32.0 (ADR 0128): a zone's notification in the VMM and in nadzorca; K1's libnotify with the agent (GLib: of this computer)
STREFA_POWIAD := src/strefa/pliki_powiad.c src/nadzorca/strefy_powiad.c src/wspolne/k1_powiad.c src/wspolne/k1_kanal.c src/wspolne/k1_memfd.c src/wspolne/k1_log.c src/wspolne/k1_uslugi.c
$(OBJ)/test_strefa_powiad: testy/host/test_strefa_powiad.c $(STREFA_POWIAD) src/strefa/pliki.h src/nadzorca/nadzorca.h src/wspolne/k1_powiad.h $(KOMUNIKAT) $(DOK_C) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -Isrc/strefa -Wl,--wrap=clock_gettime -o $@ testy/host/test_strefa_powiad.c $(STREFA_POWIAD) $(KOMUNIKAT) $(DOK_C)
LIBNOTIFY := $(POWIAD_STREFY) src/strefa/agent/powiadomienia.c src/wspolne/k1_powiad.c src/wspolne/k1_napis.c
$(OBJ)/test_libnotify: testy/host/test_libnotify.c $(LIBNOTIFY) src/strefa/powiad/glib.h src/strefa/powiad_gniazdo.h src/strefa/agent/agent.h src/wspolne/k1_powiad.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -Isrc/strefa/agent -Isrc/strefa/powiad -D'POWIAD_GNIAZDO="$(OBJ)/test-powiad.sock"' -o $@ testy/host/test_libnotify.c $(LIBNOTIFY) -ldl
$(OBJ)/test_powiad: testy/host/test_powiad.c src/wspolne/k1_powiad.c src/wspolne/k1_napis.c src/wspolne/k1_powiad.h src/wspolne/k1_napis.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_powiad.c src/wspolne/k1_powiad.c src/wspolne/k1_napis.c
$(OBJ)/test_powiad_lista: testy/host/test_powiad_lista.c src/gui/powiad_lista.c src/gui/powiad_lista.h src/wspolne/k1_powiad.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/gui -o $@ testy/host/test_powiad_lista.c src/gui/powiad_lista.c
$(OBJ)/test_schowek: testy/host/test_schowek.c src/wspolne/k1_schowek.c src/wspolne/k1_schowek.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_schowek.c src/wspolne/k1_schowek.c
$(OBJ)/test_sygnal: testy/host/test_sygnal.c src/strefa/sygnal.c src/strefa/sygnal.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_sygnal.c src/strefa/sygnal.c
$(OBJ)/test_edid: testy/host/test_edid.c src/strefa/edid.c src/strefa/edid.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_edid.c src/strefa/edid.c
$(OBJ)/test_balon: testy/host/test_balon.c src/strefa/strony.c src/strefa/strony.h src/strefa/virtq.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_balon.c src/strefa/strony.c
$(OBJ)/test_strefa_start: testy/host/test_strefa_start.c src/strefa/start.c $(wildcard src/strefa/*.h) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_strefa_start.c src/strefa/start.c

# 0.31.5 (ADR 0127): the formats of the Bluetooth service, each pure
BT_FORMATY := $(addprefix src/bluetooth/,mgmt.c eir.c pamiec.c sdp.c hid_opis.c hogp.c avdtp.c sbc.c)
$(OBJ)/test_bluetooth_formaty $(OBJ)/test_bluetooth_hid $(OBJ)/test_bluetooth_dzwiek: $(OBJ)/%: testy/host/%.c $(BT_FORMATY) $(wildcard src/bluetooth/*.h) $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h testy/udawane_hid.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/bluetooth -o $@ $< $(BT_FORMATY) $(KOMUNIKAT) $(DOK_C) -lm

$(OBJ)/test_wifi: testy/host/test_wifi.c src/siec/wifi.c src/siec/skan.c src/wspolne/k1_nl.c src/siec/wifi.h $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/siec -o $@ testy/host/test_wifi.c src/siec/wifi.c src/siec/skan.c src/wspolne/k1_nl.c $(KOMUNIKAT) $(DOK_C)

$(OBJ)/test_siec: testy/host/test_siec.c $(SIEC) $(wildcard src/siec/*.h) $(KOMUNIKAT) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/siec -o $@ testy/host/test_siec.c src/siec/dhcp.c src/siec/klient.c src/siec/sntp.c src/siec/czas.c src/siec/wifi.c \
		$(KOMUNIKAT) $(DOK_C) src/wspolne/k1_uslugi.c

$(OBJ)/test_linia_jadra: testy/host/test_linia_jadra.c src/nadzorca/linia_jadra.c src/nadzorca/linia_jadra.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_linia_jadra.c src/nadzorca/linia_jadra.c

$(OBJ)/test_uevent: testy/host/test_uevent.c src/nadzorca/uevent.c src/nadzorca/uevent.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_uevent.c src/nadzorca/uevent.c

$(OBJ)/test_odbior: testy/host/test_odbior.c src/wspolne/k1_odbior.c src/wspolne/k1_odbior.h src/wspolne/k1_kanal.c $(KOMUNIKAT) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_odbior.c src/wspolne/k1_odbior.c src/wspolne/k1_kanal.c $(KOMUNIKAT) $(DOK_C)

$(OBJ)/test_bat_arch: testy/host/test_bat_arch.c src/wspolne/k1_bat_arch.c src/wspolne/k1_bat_arch.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_bat_arch.c src/wspolne/k1_bat_arch.c

$(OBJ)/test_manifest: testy/host/test_manifest.c $(MANIFEST) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_manifest.c src/wspolne/k1_manifest.c $(MONOCYPHER)

$(OBJ)/test_uklad: testy/host/test_uklad.c src/wspolne/k1_uklad.c src/wspolne/k1_uklad.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_uklad.c src/wspolne/k1_uklad.c $(MONOCYPHER)

# 0.9.0 step 3 (ADR 0038): the boot files as a tree, swapped beside the old ones (images: testy/host/obrazy_efi.sh)
$(OBJ)/test_start: testy/host/test_start.c src/instalator/start.c src/instalator/start.h $(FAT32) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/instalator -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_start.c src/instalator/start.c \
		$(FAT32) src/wspolne/k1_log.c $(MONOCYPHER)

# 0.10.5 step 2 (ADR 0046): the release announcement and the update package
# 0.13.0 (ADR 0056, T1): also against the frozen reader of K1 0.12.3 (testy/host/zgodnosc/)
$(OBJ)/test_ogloszenie: testy/host/test_ogloszenie.c $(OGLOSZENIE) src/wspolne/k1_ogloszenie_podpis.c $(MANIFEST) $(NAGL) testy/host/k1_test_host.h \
		$(wildcard testy/host/zgodnosc/*) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/zewnetrzne/monocypher -Itesty/host/zgodnosc -o $@ testy/host/test_ogloszenie.c \
		testy/host/zgodnosc/ogloszenie_0123.c testy/host/zgodnosc/ogloszenie_0215.c $(OGLOSZENIE) \
		src/wspolne/k1_ogloszenie_podpis.c src/wspolne/k1_manifest.c $(MONOCYPHER)

# 0.14.0 step 2a: the Sklep's catalog and its signature, the waiting of an image
# 0.22.0 step 3 (ADR 0090): also against the frozen reader of K1 0.21.5 (testy/host/zgodnosc/)
$(OBJ)/test_sklep: testy/host/test_sklep.c $(SKLEP) src/wspolne/k1_sklep_podpis.c $(OGLOSZENIE) $(MANIFEST) $(NAGL) testy/host/k1_test_host.h \
		$(wildcard testy/host/zgodnosc/*) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/zewnetrzne/monocypher -Itesty/host/zgodnosc -o $@ testy/host/test_sklep.c $(SKLEP) \
		testy/host/zgodnosc/sklep_0215.c src/wspolne/k1_sklep_podpis.c src/wspolne/k1_manifest.c $(MONOCYPHER)

$(OBJ)/test_paczka: testy/host/test_paczka.c src/wspolne/k1_paczka.c $(MANIFEST) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_paczka.c src/wspolne/k1_paczka.c $(MANIFEST)

# 0.33.6 (ADR 0135): the copy onto a failing disk
$(OBJ)/test_zapis_dysku: testy/host/test_zapis_dysku.c src/instalator/zapis.c src/instalator/zapis.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/instalator -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_zapis_dysku.c \
		src/instalator/zapis.c src/zewnetrzne/monocypher/monocypher.c

# the writing program's modes for updates through the network, signed with a test key (its header made here)
KLUCZ_TESTU := AQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQE=
$(OBJ)/klucz-testu/k1_klucz.h: $(OBJ)/podpisz
	mkdir -p $(@D) && K1_KLUCZ_PODPISU=$(KLUCZ_TESTU) $(OBJ)/podpisz klucz-publiczny > $@
SIEC_INST := src/instalator/siec.c src/instalator/siec_instaluj.c src/instalator/start.c src/instalator/system.c src/instalator/urzadzenia.c \
             src/instalator/zapis.c src/instalator/zrodlo.c src/wspolne/k1_okno_zapisu.c
$(OBJ)/test_siec_instalatora: testy/host/test_siec_instalatora.c $(SIEC_INST) $(wildcard src/instalator/*.h) $(PACZKA) $(EFI) $(FAT32) $(OBJ)/klucz-testu/k1_klucz.h $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/instalator -Isrc/zewnetrzne/monocypher -I$(OBJ)/klucz-testu -o $@ \
		testy/host/test_siec_instalatora.c $(SIEC_INST) \
		$(PACZKA) $(OGLOSZENIE) $(SKLEP) $(EFI) $(FAT32) $(KOMUNIKAT) $(DOK_C) src/wspolne/k1_kanal.c src/wspolne/k1_log.c

$(OBJ)/test_efi: testy/host/test_efi.c $(EFI) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/zewnetrzne/monocypher -o $@ testy/host/test_efi.c $(EFI)

$(OBJ)/test_sha256: testy/host/test_sha256.c src/wspolne/k1_sha256.c src/wspolne/k1_sha256.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_sha256.c src/wspolne/k1_sha256.c

$(OBJ)/test_kalkulator: testy/host/test_kalkulator.c src/aplikacje/kalkulator/liczydlo.c src/aplikacje/kalkulator/liczydlo.h \
                       src/przybornik/k1_liczba.c src/przybornik/k1_liczba.h $(JEZYK) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/aplikacje/kalkulator -o $@ testy/host/test_kalkulator.c \
		src/aplikacje/kalkulator/liczydlo.c src/przybornik/k1_liczba.c $(JEZYK) -lm

# 0.8.2 step 4: Podgląd — the order of the pictures (pure functions)
$(OBJ)/test_podglad: testy/host/test_podglad.c src/aplikacje/podglad/kolejnosc.c src/aplikacje/podglad/kolejnosc.h $(DOK_C) \
                     src/aplikacje/podglad/skala.c src/aplikacje/podglad/skala.h src/aplikacje/podglad/fragment.c src/aplikacje/podglad/fragment.h \
                     $(NAGL) $(JEZYK) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/aplikacje/podglad -o $@ testy/host/test_podglad.c src/aplikacje/podglad/kolejnosc.c \
		src/aplikacje/podglad/skala.c src/aplikacje/podglad/fragment.c $(DOK_C) $(JEZYK) -lm

# 0.17.5: Muzyka — the order of the library and the details (pure)
$(OBJ)/test_muzyka_aplikacja: testy/host/test_muzyka_aplikacja.c src/aplikacje/muzyka/kolejnosc.c src/aplikacje/muzyka/muzyka.h \
                              src/przybornik/k1_liczba.c $(JEZYK) $(NAGL) $(NAGL_P) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/aplikacje/muzyka -o $@ testy/host/test_muzyka_aplikacja.c \
		src/aplikacje/muzyka/kolejnosc.c src/przybornik/k1_liczba.c $(JEZYK)

# 0.8.5 step 2: the measurement of Podgląd's view (not in testy-host: a measurement, optimised like the image, no ASan)
$(OBJ)/pomiar_podgladu: testy/host/pomiar_podgladu.c src/aplikacje/podglad/skala.c src/aplikacje/podglad/skala.h \
                        src/wspolne/k1_skaluj.c src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c $(GRAFIKA) $(GEN)/k1_czcionki_dane.c | $(OBJ)
	gcc -std=gnu11 -O2 -D_GNU_SOURCE -Wall -Wextra -Werror -Isrc/wspolne -Isrc/grafika -Isrc/przybornik -Isrc/aplikacje/podglad \
		'-DK1_WERSJA="$(WERSJA)"' -o $@ testy/host/pomiar_podgladu.c src/aplikacje/podglad/skala.c src/wspolne/k1_skaluj.c \
		src/grafika/k1_grafika.c src/grafika/k1_skala.c src/przybornik/k1_rysuj.c src/przybornik/k1_tekst.c src/przybornik/k1_znaki.c src/przybornik/k1_ikony.c $(GEN)/k1_czcionki_dane.c -lm

# 0.8.5 step 1: ekran's queue of what a client has not taken yet (pure functions)
$(OBJ)/test_odczyt: testy/host/test_odczyt.c src/ekran/odczyt.c src/ekran/odczyt.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/ekran -o $@ testy/host/test_odczyt.c src/ekran/odczyt.c

# 0.25.0: the band of the layer — the rows of a zone window's picture the overlay plane shows (pure functions)
$(OBJ)/test_rysowanie: testy/host/test_rysowanie.c src/strefa/rysowanie.c src/strefa/rysowanie.h src/wspolne/k1_komunikat.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa -o $@ testy/host/test_rysowanie.c src/strefa/rysowanie.c

$(OBJ)/test_pas_warstwy: testy/host/test_pas_warstwy.c src/ekran/pas_warstwy.c src/ekran/pas_warstwy.h src/ekran/prost.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/ekran -o $@ testy/host/test_pas_warstwy.c src/ekran/pas_warstwy.c

$(OBJ)/test_rozped: testy/host/test_rozped.c src/ekran/rozped.c src/ekran/rozped.h $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/ekran -o $@ testy/host/test_rozped.c src/ekran/rozped.c
$(OBJ)/test_predkosc: testy/host/test_predkosc.c src/ekran/predkosc.h $(KOMUNIKAT) $(DOK_C) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/ekran -o $@ testy/host/test_predkosc.c $(KOMUNIKAT) $(DOK_C)
$(OBJ)/test_zalegle: testy/host/test_zalegle.c src/ekran/zalegle.c src/ekran/zalegle.h $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/ekran -o $@ testy/host/test_zalegle.c src/ekran/zalegle.c $(KOMUNIKAT) $(DOK_C)

# 0.9.0 step 2: skarbiec's queue of replies a client has not taken yet (on a real channel)
$(OBJ)/test_skarb_zalegle: testy/host/test_skarb_zalegle.c src/skarbiec/zalegle.c src/skarbiec/zalegle.h $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/skarbiec -o $@ testy/host/test_skarb_zalegle.c src/skarbiec/zalegle.c src/wspolne/k1_kanal.c $(KOMUNIKAT) $(DOK_C)

# 0.7.5: the desktop arrangement of gui (pure rules and the saved bytes)
$(OBJ)/test_rozmieszczenie: testy/host/test_rozmieszczenie.c src/gui/rozmieszczenie.c src/gui/rozmieszczenie.h $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/gui -o $@ testy/host/test_rozmieszczenie.c src/gui/rozmieszczenie.c

# 0.8.0: the user's files — names, types, the entry layout, folders, Kosz, the rights of the channel; a fixed build time
# (2026-11-18) so that the tests' clock (2027) stays after it whenever they run
CZAS_TESTU := 1795000000
DOK_TEST := src/skarbiec/dokumenty.c $(wildcard src/skarbiec/dok_*.c) src/skarbiec/dostep.c src/skarbiec/obiekty.c src/skarbiec/przerwy.c src/skarbiec/miejsce.c src/skarbiec/strefy.c src/skarbiec/epoka.c src/skarbiec/klucz_sen.c $(MAGAZYN) $(DOK_C) \
            src/wspolne/k1_log.c $(KOMUNIKAT) src/wspolne/k1_kanal.c src/wspolne/k1_memfd.c src/wspolne/k1_uslugi.c
$(OBJ)/test_dokumenty: $(wildcard testy/host/test_dokumenty*.c) testy/host/test_dokumenty.h $(DOK_TEST) $(wildcard src/skarbiec/*.h) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -DK1_CZAS_BUDOWY=$(CZAS_TESTU) -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ \
		$(wildcard testy/host/test_dokumenty*.c) $(DOK_TEST)

# 0.8.1: Notatki's own code (pliki.c, spis.c) against skarbiec's over a socketpair
NOTATKI_TEST := src/aplikacje/notatki/pliki.c src/aplikacje/notatki/spis.c src/aplikacje/notatki/tresc.c src/aplikacje/notatki/pendrive.c $(DOK_TEST)
$(OBJ)/test_notatki: testy/host/test_notatki.c $(NOTATKI_TEST) $(JEZYK) $(wildcard src/skarbiec/*.h src/aplikacje/notatki/*.h) $(NAGL) | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -DK1_CZAS_BUDOWY=$(CZAS_TESTU) -Isrc/skarbiec -Isrc/aplikacje/notatki \
		-Isrc/zewnetrzne/monocypher -o $@ testy/host/test_notatki.c $(NOTATKI_TEST) $(JEZYK)

# 0.28.0 (ADR 0100): the two languages, over the table of this build
$(OBJ)/test_jezyk_strefy: testy/host/test_jezyk_strefy.c src/strefa/gosc/jezyk.c src/strefa/gosc/przegladarka_env.c src/strefa/gosc/gosc.h src/wspolne/k1_czas.h $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -o $@ testy/host/test_jezyk_strefy.c src/strefa/gosc/jezyk.c src/strefa/gosc/przegladarka_env.c

$(OBJ)/test_strefa_czasu: testy/host/test_strefa_czasu.c src/wspolne/k1_czas.c src/wspolne/k1_czas.h src/wspolne/k1_jezyk.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_strefa_czasu.c src/wspolne/k1_czas.c

# 0.28.5 (ADR 0104): the files from Pliki for a program of documents in a zone
$(OBJ)/test_aplikacja_pliki: testy/host/test_aplikacja_pliki.c src/strefa/gosc/aplikacja_pliki.c $(wildcard src/strefa/gosc/*.h) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/strefa/gosc -D'SESJA_OTWORZ="$(OBJ)/test-otworz.fifo"' -o $@ testy/host/test_aplikacja_pliki.c src/strefa/gosc/aplikacja_pliki.c

$(OBJ)/test_jezyk: testy/host/test_jezyk.c $(JEZYK) src/przybornik/k1_data.c src/wspolne/k1_czas.c $(NAGL_P) $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_jezyk.c $(JEZYK) src/przybornik/k1_data.c src/wspolne/k1_czas.c

# 0.8.1 (ADR 0034): a vault with a long log, or almost full (scripts/test-skarbiec.sh)
$(OBJ)/magazyn_testowy: testy/host/magazyn_testowy.c $(MAGAZYN) src/skarbiec/magazyn.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Wno-conversion -Isrc/skarbiec -Isrc/zewnetrzne/monocypher -o $@ testy/host/magazyn_testowy.c $(MAGAZYN)

# 0.10.2 step 2 (ADR 0045): the screen's description for the tests
$(OBJ)/test_opis: testy/host/test_opis.c $(KOMUNIKAT) $(DOK_C) src/wspolne/k1_opis.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_opis.c $(KOMUNIKAT) $(DOK_C)

# 0.8.1 (ADR 0034): the index by key
$(OBJ)/test_indeks: testy/host/test_indeks.c src/wspolne/k1_indeks.c src/wspolne/k1_indeks.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_indeks.c src/wspolne/k1_indeks.c
# 0.25.10 (#45): power management rules (PCI runtime PM allow-list, CPU EPP)
$(OBJ)/test_energia_plan: testy/host/test_energia_plan.c src/nadzorca/energia_plan.c src/nadzorca/nadzorca.h src/wspolne/k1_energia.c src/wspolne/k1_energia.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -Isrc/nadzorca -o $@ testy/host/test_energia_plan.c src/nadzorca/energia_plan.c src/wspolne/k1_energia.c

$(OBJ)/test_energia: testy/host/test_energia.c src/wspolne/k1_energia.c src/wspolne/k1_energia.h testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -o $@ testy/host/test_energia.c src/wspolne/k1_energia.c

$(OBJ)/test_tryby: testy/host/test_tryby.c src/ekran/tryby.c src/ekran/tryby.h $(NAGL) testy/host/k1_test_host.h | $(OBJ)
	$(CC_HOST) $(CFLAGS_HOST) -isystem $(NAGLOWKI) -Isrc/ekran -o $@ testy/host/test_tryby.c src/ekran/tryby.c

# Every host test includes the shared helpers: a change there rebuilds them all.
$(addprefix $(OBJ)/,test_bat_arch test_bateria test_cmdline test_efi test_instalator test_kalkulator test_komunikat \
	test_dokumenty test_notatki test_indeks test_log test_odcinki test_odcinki_pelny test_manifest test_odbior test_przybornik test_znaki test_rozmieszczenie test_sha256 test_uevent test_linia_jadra test_uklad \
	test_zdarzenie): testy/host/k1_test_host.h

# Host tests (0.10.0): one target per test, so `make -j… -O testy-host` runs them side by side (one after another they
# took most of test-m1's time); `-O` keeps the output of each one together. The slow ones come first, so they start
# first. A plain test (no arguments, no files): its name in TESTY_HOST. One that needs files: its own rule below,
# named host-<name>, and the name in TESTY_HOST_PLIKI.
TESTY_HOST := test_nl test_zapis_dysku test_szyfr test_nakladanie test_cien test_gpu_potok test_udp_strefy test_udp_port test_pakiety test_rozpakuj test_aplikacja_spis test_przekaznik_http test_gpu_most test_va_strefy test_ogloszenie test_sklep test_paczka test_odcinki test_odcinki_pelny test_dokumenty test_indeks test_wpa test_krypto test_virtio test_blk test_blk_watki \
	test_strefa_start test_strefa_czasu test_bluetooth_formaty test_bluetooth_hid test_bluetooth_dzwiek test_wifi_polacz test_wifi test_siec test_czas test_zalegle test_rozped test_predkosc test_odczyt test_pas_warstwy test_rysowanie test_przewijane test_skarb_zalegle test_notatki \
	test_rozmieszczenie test_kalkulator test_podglad test_muzyka_aplikacja test_manifest test_efi test_sha256 test_bat_arch test_odbior \
	test_uevent test_linia_jadra test_cmdline test_moduly test_log test_bateria test_zdarzenie test_komunikat test_przybornik test_znaki test_pasek_strefy test_klient_start test_menu test_lista \
	test_przeciaganie test_lacznik test_lacze_lacznika test_touchpad test_dysk_strefy test_sesje test_powod_strefy test_pamiec_stref test_pamiec_przebieg test_pamiec_starty test_sen_zasady test_sen_obraz test_czas_goscia test_id_maszyny test_od_nowa test_linki test_aplikacja_ustawienia test_dysk_rosnie test_inst_prawa test_balon test_tlo test_edid test_sygnal test_pliki_strefy test_pliki_do test_strefy_do test_schowek test_powiad test_powiad_lista test_strefa_powiad test_libnotify test_agent_foldery test_agent_okno test_modul_gtk test_palce test_zawartosc \
	test_opis test_obraz_strefy test_filtr test_filmy test_posrednik test_karta_pomiar test_siec_pomiar test_pomiar test_dzwiek test_mikrofon test_virtio_dzwiek test_dzw_tor test_korektor test_przestrzen test_stopka test_tpm test_skala_auto test_jasnosc test_jezyk test_jezyk_strefy test_aplikacja_pliki test_urz_wejscia test_usb_siec test_karty test_modele test_posrednik_i915 test_posrednik_amdgpu test_rodziny_kart test_plot test_ramka test_energia test_energia_plan test_tryby
TESTY_HOST_PLIKI := test_gpt test_gpt_obok test_efi_wpis test_zwiad test_plyta podglad_instalatora test_drzewo test_siec_instalatora test_dekoder test_muzyka test_fat test_wolumin test_zapis test_raport test_start test_uklad test_instalator podglad_grafiki \
	podglad_wylaczania podglad_powitania podglad_startu test_harness test_wydania test_synchronizacja test_latki_jadra test_katalog_sklepu test_aplikacje_sklepu

# notatki_w_plikach and magazyn_testowy are not run here: scripts/test-*.sh use them
testy-host: $(TESTY_HOST:%=host-%) $(TESTY_HOST_PLIKI:%=host-%) $(OBJ)/notatki_w_plikach $(OBJ)/magazyn_testowy

$(TESTY_HOST:%=host-%): host-%: $(OBJ)/%
	$(OBJ)/$*

# The harness of the QEMU tests itself (testy/qemu/*.py) on a machine that is only a script, no QEMU
host-test_harness:
	python3 -I testy/host/test_harness.py

# 0.22.0 step 6 (ADR 0090): the release scripts of both branches (next version, release notes and files, k1.yml's guards)
host-test_wydania: | $(OBJ)
	sh testy/host/test_wydania.sh $(OBJ)/wydania

# 0.26.0 (ADR 0097): a new application from the Sklep by the recipe of AGENTS.md (sprawdz-aplikacje.py, the tables)
host-test_aplikacje_sklepu: | $(OBJ)
	sh testy/host/test_aplikacje_sklepu.sh $(NAGLOWKI) $(OBJ)/aplikacje_sklepu

# 0.25.0 (ADR 0094): the Sklep catalog in the k1-sklep release (katalog-sklepu.py, wersje-aplikacji.py)
host-test_katalog_sklepu: $(OBJ)/wydanie
	sh testy/host/test_katalog_sklepu.sh $(OBJ)/wydanie $(OBJ)/katalog_sklepu

# 0.22.0 step 7 (ADR 0090, D6): branch sync (scal-galezie.py, synchronizuj-bete.sh), beta-rowna-glownej.sh, robot.sh
# 0.31.0 (ADR 0119): K1's patches of the kernel never stop a build
host-test_latki_jadra: | $(OBJ)
	sh testy/host/test_latki_jadra.sh

host-test_synchronizacja: | $(OBJ)
	sh testy/host/test_synchronizacja.sh $(OBJ)/synchronizacja

host-test_uklad: $(OBJ)/test_uklad
	rm -f $(OBJ)/grubenv.ref && grub-editenv $(OBJ)/grubenv.ref create && \
		grub-editenv $(OBJ)/grubenv.ref set k1_slot=a k1_start=a k1_nowy= k1_proba= k1_licznik= k1_tryb= k1_jezyk= k1_motyw=
	$(OBJ)/test_uklad $(OBJ)/grubenv.ref

host-test_instalator: $(OBJ)/test_instalator
	$(OBJ)/test_instalator $(OBJ)/gpt.img
	sfdisk -d $(OBJ)/gpt.img | grep -q 'start=        2048, size=     6291456, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B.*name="K1-EFI"'
	sfdisk -d $(OBJ)/gpt.img | grep -q 'start=     6293504, size=     2093056, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4.*name="K1-DANE"'
	sfdisk --verify $(OBJ)/gpt.img >/dev/null
	sfdisk -d $(OBJ)/gpt.img-wiekszy | grep -q 'start=     6293504, size=    27258880, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4.*name="K1-DANE"'
	sfdisk --verify $(OBJ)/gpt.img-wiekszy >/dev/null
	rm -f $(OBJ)/gpt.img $(OBJ)/gpt.img-wiekszy
	@echo "test_instalator: tablica GPT odczytana przez sfdisk (K1-EFI, K1-DANE; K1-DANE powiększona do 16 GiB)"

host-test_gpt: $(OBJ)/test_gpt
	sh testy/host/obrazy_gpt.sh $(OBJ)/gpt && $(OBJ)/test_gpt $(OBJ)/gpt && rm -rf $(OBJ)/gpt

# 0.14.8 step 2: sfdisk reads the table with K1 beside "Windows" (K1-EFI 3 GiB and K1-DANE in the free space, the other
# four as they were); after K1 is taken away the test itself compares the table byte for byte; 0.16.0 (ADR 0081): K1 in
# the place of "Nowy K", Windows as it was
host-test_gpt_obok: $(OBJ)/test_gpt_obok
	sh testy/host/obrazy_gpt_obok.sh $(OBJ)/gpt-obok && $(OBJ)/test_gpt_obok $(OBJ)/gpt-obok
	sfdisk --verify $(OBJ)/gpt-obok/obok.img-k1 >/dev/null
	sfdisk -d $(OBJ)/gpt-obok/obok.img-k1 | grep -q 'img-k1p5 : start=    31696896, size=     6291456, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B.*name="K1-EFI"'
	sfdisk -d $(OBJ)/gpt-obok/obok.img-k1 | grep -q 'img-k1p6 : start=    37988352, size=    44666880, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4.*name="K1-DANE"'
	sfdisk -d $(OBJ)/gpt-obok/obok.img-k1 | grep -q 'img-k1p3 : start=      239616, size=    31457280, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7.*name="Basic data partition"'
	sfdisk --verify $(OBJ)/gpt-obok/nowyk.img >/dev/null
	sfdisk -d $(OBJ)/gpt-obok/nowyk.img | grep -q 'img4 : start=    42182656, size=     6291456, type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B.*name="K1-EFI"'
	sfdisk -d $(OBJ)/gpt-obok/nowyk.img | grep -q 'img6 : start=    48474112, size=    34181120, type=0FC63DAF-8483-4772-8E79-3D69D8477DE4.*name="K1-DANE"'
	sfdisk -d $(OBJ)/gpt-obok/nowyk.img | grep -q 'img3 : start=      239616, size=    41943040, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7.*name="Basic data partition"'
	rm -rf $(OBJ)/gpt-obok
	@echo "test_gpt_obok: sfdisk czyta K1 obok „Windowsa” (K1-EFI, K1-DANE w wolnym miejscu, reszta bez zmian)"

# 0.14.8 step 1: K1's boot entry as efibootmgr reads it (efivarfs in a directory: EFIVARFS_PATH)
host-test_efi_wpis: $(OBJ)/test_efi_wpis
	rm -rf $(OBJ)/efivars && mkdir -p $(OBJ)/efivars && $(OBJ)/test_efi_wpis $(OBJ)/efivars
	EFIVARFS_PATH=$(OBJ)/efivars/ LIBEFIVAR_OPS=efivarfs efibootmgr -v > $(OBJ)/efivars.txt
	grep -qx 'BootOrder: 0003,0000' $(OBJ)/efivars.txt
	grep -qF 'Boot0003* Kons K1	HD(1,GPT,0f2b6c1e-9d3a-4b7f-8c21-5e6d7a8b9c0d,0x800,0x600000)/File(\EFI\BOOT\BOOTX64.EFI)' $(OBJ)/efivars.txt
	grep -qF 'Boot0000* Windows Boot Manager	HD(1,GPT,' $(OBJ)/efivars.txt
	@echo "test_efi_wpis: efibootmgr czyta wpis K1 (HD po GUID, plik shim) i kolejność"
	rm -rf $(OBJ)/efivars $(OBJ)/efivars.txt

host-test_drzewo: $(OBJ)/test_drzewo
	sh testy/host/obrazy_drzewa.sh $(OBJ)/drzewa && $(OBJ)/test_drzewo $(OBJ)/drzewa && rm -rf $(OBJ)/drzewa

host-test_wolumin: $(OBJ)/test_wolumin
	mkdir -p $(OBJ)/wolumin && xz -dc testy/host/obrazy-pendrive/exfat.img.xz > $(OBJ)/wolumin/exfat.img && \
		xz -dc testy/host/obrazy-pendrive/ntfs.img.xz > $(OBJ)/wolumin/ntfs.img && $(OBJ)/test_wolumin $(OBJ)/wolumin && rm -rf $(OBJ)/wolumin

host-test_zapis: $(OBJ)/test_zapis
	sh testy/host/obrazy_zapis.sh $(OBJ)/zapis && $(OBJ)/test_zapis $(OBJ)/zapis && sh testy/host/obrazy_zapis.sh $(OBJ)/zapis sprawdz && \
		rm -rf $(OBJ)/zapis

host-test_fat: $(OBJ)/test_fat
	sh testy/host/obrazy_fat.sh $(OBJ)/fat && $(OBJ)/test_fat $(OBJ)/fat && rm -rf $(OBJ)/fat

host-test_raport: $(OBJ)/test_raport
	sh testy/host/obrazy_raport.sh $(OBJ)/raport && $(OBJ)/test_raport $(OBJ)/raport && \
		sh testy/host/obrazy_raport.sh $(OBJ)/raport sprawdz && rm -rf $(OBJ)/raport

host-test_start: $(OBJ)/test_start
	sh testy/host/obrazy_efi.sh $(OBJ)/efi && $(OBJ)/test_start $(OBJ)/efi && sh testy/host/obrazy_efi.sh $(OBJ)/efi sprawdz && \
		rm -rf $(OBJ)/efi

host-test_siec_instalatora: $(OBJ)/test_siec_instalatora $(OBJ)/podpisz $(OBJ)/wydanie
	K1_KLUCZ_PODPISU=$(KLUCZ_TESTU) sh testy/host/obrazy_paczki.sh $(OBJ)/siec $(OBJ) && \
		$(OBJ)/test_siec_instalatora $(OBJ)/siec && rm -rf $(OBJ)/siec

host-test_muzyka: $(OBJ)/test_muzyka
	$(OBJ)/test_muzyka testy/host/korpus-muzyka

host-test_dekoder: $(OBJ)/test_dekoder
	rm -rf $(OBJ)/obrazy && mkdir -p $(OBJ)/obrazy && python3 -I testy/host/obrazy_dekoder.py $(OBJ)/obrazy && \
		$(OBJ)/test_dekoder $(OBJ)/obrazy && rm -rf $(OBJ)/obrazy

host-podglad_instalatora: $(OBJ)/podglad_instalatora
	$(OBJ)/podglad_instalatora lista 0 > /dev/null
	$(OBJ)/podglad_instalatora potwierdz 1 > /dev/null
	$(OBJ)/podglad_instalatora gdzie 0 > /dev/null
	$(OBJ)/podglad_instalatora obok 1 > /dev/null
	$(OBJ)/podglad_instalatora usun 0 > /dev/null
	$(OBJ)/podglad_instalatora oceny 0 > /dev/null
	$(OBJ)/podglad_instalatora resztka 1 1 > /dev/null
	$(OBJ)/podglad_instalatora raid 0 > /dev/null

host-podglad_powitania: $(OBJ)/podglad_powitania
	$(OBJ)/podglad_powitania 0 0 0 0 > /dev/null
	$(OBJ)/podglad_powitania 2 0 1 0 100 100 1 0 2 > /dev/null
	$(OBJ)/podglad_powitania 3 1 1 1 60 40 2 > /dev/null

host-podglad_startu: $(OBJ)/podglad_startu
	$(OBJ)/podglad_startu 1024 640 2 0 100 300 > /dev/null
	$(OBJ)/podglad_startu 1366 700 7 1 125 900 42 > /dev/null
	$(OBJ)/podglad_startu 480 360 7 0 150 0 -1 1 1 > /dev/null
	$(OBJ)/podglad_startu 320 240 3 1 75 5000 > /dev/null
	@echo "podglad_startu: OK (ASan/UBSan; następna klatka = cała)"

host-podglad_wylaczania: $(OBJ)/podglad_wylaczania
	$(OBJ)/podglad_wylaczania 1280 800 0 0 > /dev/null
	$(OBJ)/podglad_wylaczania 1366 768 1 1 700 > /dev/null
	$(OBJ)/podglad_wylaczania 13 7 0 1 300 > /dev/null
	$(OBJ)/podglad_wylaczania 1 1 1 0 0 > /dev/null
	@echo "podglad_wylaczania: OK (ASan/UBSan; kawałkami = całość; 1280x800, 1366x768, 13x7, 1x1)"

host-podglad_grafiki: $(OBJ)/podglad_grafiki
	$(OBJ)/podglad_grafiki 1280 800 900 400 0 > $(OBJ)/podglad.ppm
	$(OBJ)/podglad_grafiki 13 7 -50 3 1 > /dev/null
	$(OBJ)/podglad_grafiki 1 1 0 0 0 > /dev/null
	@echo "podglad_grafiki: OK (ASan/UBSan, rozmiary 1280x800, 13x7, 1x1)"

# Fuzzing (libFuzzer): one program per parser of untrusted bytes, testy/host/fuzz_<name>.c with the sources
# in FUZZ_ZR_<name> (FUZZ_I_<name>: its own flags, e.g. where its headers are first, when a name repeats); its corpus in build/fuzz-korpus-<name> (plus testy/host/korpus-<name> when there is one),
# inputs up to FUZZ_DL_<name> bytes. A new one: its .c file and these two lines.
FUZZ := cmdline moduly zdarzenie komunikat magazyn uevent bat_arch manifest uklad rozmieszczenie dokument fat pendrive dekoder fat32 dhcp sntp wifi eapol virtq \
        lacznik balon opis ogloszenie paczka vsock filmy posrednik_i915 posrednik_amdgpu gpu_most pliki_strefy schowek powiad dzwiek mikrofon virtio_dzwiek korektor przestrzen stopka tpm raport \
        va_strefy drzewo sklep rozpakuj aplikacja_spis przekaznik_http udp_strefy pakiety gpt efi_wpis muzyka wolumin zapis zwiad plyta bluetooth
FUZZ_ZR_bluetooth := $(BT_FORMATY) src/wspolne/k1_wifi.c
FUZZ_DL_bluetooth := 6000
FUZZ_I_bluetooth  := -Isrc/bluetooth
FUZZ_ZR_cmdline   := src/wspolne/k1_cmdline.c
FUZZ_DL_cmdline   := 8192
FUZZ_ZR_moduly    := src/wspolne/k1_moduly.c src/wspolne/k1_rodziny_kart.c
FUZZ_DL_moduly    := 16384
FUZZ_ZR_zdarzenie := src/wspolne/k1_zdarzenie.c
FUZZ_DL_zdarzenie := 64
FUZZ_ZR_komunikat := $(KOMUNIKAT) $(DOK_C)
FUZZ_ZR_opis      := $(KOMUNIKAT) $(DOK_C)
FUZZ_DL_opis      := 4200
FUZZ_DL_komunikat := 64
FUZZ_ZR_magazyn   := $(MAGAZYN)
FUZZ_DL_magazyn   := 16384
FUZZ_ZR_uevent    := src/nadzorca/uevent.c
FUZZ_DL_uevent    := 8192
FUZZ_ZR_bat_arch  := src/wspolne/k1_bat_arch.c
FUZZ_DL_bat_arch  := 9000
FUZZ_ZR_ogloszenie := $(OGLOSZENIE) src/wspolne/k1_ogloszenie_podpis.c src/wspolne/k1_manifest.c $(MONOCYPHER)
FUZZ_DL_ogloszenie := 8300
FUZZ_ZR_sklep     := $(SKLEP) src/wspolne/k1_sklep_podpis.c src/wspolne/k1_manifest.c $(MONOCYPHER)
FUZZ_DL_sklep     := 2300
FUZZ_ZR_stopka    := src/wspolne/k1_stopka.c
FUZZ_DL_stopka    := 64
FUZZ_ZR_tpm       := src/wspolne/k1_tpm.c
FUZZ_DL_tpm       := 160
FUZZ_ZR_raport    := src/instalator/raport.c $(CZYTNIK_FAT) $(DOK_C)
FUZZ_DL_raport    := 1048576
FUZZ_ZR_paczka    := src/wspolne/k1_paczka.c $(MANIFEST)
FUZZ_DL_paczka    := 8800
FUZZ_ZR_manifest  := src/wspolne/k1_manifest.c $(MONOCYPHER)
FUZZ_DL_manifest  := 512
FUZZ_ZR_uklad     := src/wspolne/k1_uklad.c $(MONOCYPHER)
FUZZ_DL_uklad     := 1024
FUZZ_ZR_rozmieszczenie := src/gui/rozmieszczenie.c
FUZZ_DL_rozmieszczenie := 700
FUZZ_ZR_dokument  := $(DOK_C) src/wspolne/k1_uslugi.c
FUZZ_DL_dokument  := 1200
FUZZ_ZR_fat       := $(CZYTNIK_FAT) $(DOK_C) src/wspolne/k1_uslugi.c
FUZZ_DL_fat       := 65536
FUZZ_ZR_wolumin   := $(WOLUMIN) $(DOK_C) src/wspolne/k1_uslugi.c
FUZZ_DL_wolumin   := 65536
FUZZ_ZR_zapis     := $(ZAPIS) src/wspolne/k1_pendrive.c $(DOK_C)
FUZZ_DL_zapis     := 70000
FUZZ_ZR_pendrive  := src/wspolne/k1_pendrive.c $(DOK_C) src/wspolne/k1_uslugi.c
FUZZ_DL_pendrive  := 1000
FUZZ_I_dekoder    := -DK1_DEK_MAKS_MPX=4
FUZZ_ZR_dekoder   := $(DEKODER_OBRAZ) $(DOK_C) src/wspolne/k1_uslugi.c
FUZZ_DL_dekoder   := 20000
FUZZ_ZR_fat32     := $(FAT32) src/instalator/start.c src/wspolne/k1_log.c $(MONOCYPHER)
FUZZ_DL_fat32     := 65536
FUZZ_ZR_dhcp      := src/siec/dhcp.c src/siec/klient.c src/wspolne/k1_siec.c
FUZZ_DL_dhcp      := 4096
FUZZ_ZR_sntp      := src/siec/sntp.c src/siec/czas.c src/wspolne/k1_siec.c
FUZZ_DL_sntp      := 4096
FUZZ_ZR_wifi      := src/siec/wifi.c src/siec/skan.c src/wspolne/k1_nl.c src/wspolne/k1_wifi.c
FUZZ_DL_wifi      := 8192
FUZZ_ZR_eapol     := src/siec/eapol.c src/siec/wpa.c src/wspolne/k1_sha1.c src/wspolne/k1_aes.c src/wspolne/k1_wifi.c
FUZZ_DL_eapol     := 700
FUZZ_ZR_virtq     := src/strefa/virtq.c src/strefa/mmio.c
FUZZ_DL_virtq     := 40000
FUZZ_ZR_lacznik   := src/lacznik/protokoly.c src/wspolne/k1_siec.c
FUZZ_DL_lacznik   := 700
FUZZ_ZR_balon     := src/strefa/strony.c
# 0.10.5 step 5 (Raptor Bridge, S35): a packet's whole path with the connections' state
FUZZ_ZR_vsock     := src/strefa/vsock.c src/strefa/sterowanie.c src/strefa/rysowanie.c src/strefa/pliki.c src/strefa/pliki_do.c src/strefa/pliki_okno.c src/strefa/pliki_powiad.c src/wspolne/k1_powiad.c src/strefa/schowek.c src/strefa/polaczenia.c src/strefa/lacznik_lacze.c src/lacznik/rozmowa.c src/lacznik/protokoly.c src/strefa/linia.c src/strefa/virtq.c \
                     src/strefa/udp.c src/wspolne/k1_udp_strefy.c \
                     src/strefa/mmio.c src/wspolne/k1_memfd.c $(KOMUNIKAT) $(DOK_C)
FUZZ_DL_vsock     := 20000
FUZZ_DL_balon     := 1100
FUZZ_ZR_filmy     := src/wspolne/k1_filmy.c
FUZZ_DL_filmy     := 4500
FUZZ_ZR_posrednik_i915 := src/wspolne/k1_posr_i915.c src/wspolne/k1_posrednik.c
FUZZ_DL_posrednik_i915 := 4200
FUZZ_ZR_posrednik_amdgpu := src/wspolne/k1_posr_amdgpu.c src/wspolne/k1_posrednik.c
FUZZ_DL_posrednik_amdgpu := 4200
FUZZ_ZR_gpu_most  := src/strefa/gpu_most.c src/strefa/gpu_capset.c src/strefa/gpu_filmy.c src/wspolne/k1_filmy.c src/wspolne/k1_rodziny_kart.c
FUZZ_ZR_pliki_strefy := src/wspolne/k1_pliki_strefy.c src/wspolne/k1_schowek.c
FUZZ_DL_pliki_strefy := 200000
FUZZ_ZR_schowek   := src/wspolne/k1_schowek.c
FUZZ_DL_schowek   := 4096
FUZZ_ZR_powiad    := src/wspolne/k1_powiad.c src/wspolne/k1_napis.c
FUZZ_DL_powiad    := 2047
FUZZ_ZR_dzwiek    := src/wspolne/k1_dzwiek.c src/wspolne/k1_dzw_tor.c
FUZZ_DL_dzwiek    := 4096
FUZZ_ZR_mikrofon  := src/wspolne/k1_mikrofon.c src/wspolne/k1_dzwiek.c src/wspolne/k1_korektor.c
FUZZ_DL_mikrofon  := 16384
FUZZ_ZR_korektor  := src/wspolne/k1_korektor.c
FUZZ_DL_korektor  := 4096
FUZZ_ZR_przestrzen := src/wspolne/k1_korektor.c src/wspolne/k1_przestrzen.c src/wspolne/k1_prz_licz.c
FUZZ_DL_przestrzen := 4096
FUZZ_ZR_virtio_dzwiek := src/strefa/dzwiek_prosby.c
FUZZ_DL_virtio_dzwiek := 4096
FUZZ_DL_gpu_most  := 8192
FUZZ_ZR_drzewo    := src/strefa/drzewo.c src/wspolne/k1_sha256.c
FUZZ_DL_drzewo    := 20000
FUZZ_ZR_udp_strefy := src/wspolne/k1_udp_strefy.c src/wspolne/k1_siec.c
FUZZ_DL_udp_strefy := 3000
FUZZ_ZR_pakiety   := src/strefa/przekaznik/pakiety.c src/wspolne/k1_siec.c
FUZZ_DL_pakiety   := 2000
FUZZ_ZR_przekaznik_http := src/strefa/przekaznik/http.c
FUZZ_DL_przekaznik_http := 5000
FUZZ_ZR_rozpakuj  := $(ROZPAKUJ)
FUZZ_DL_rozpakuj  := 65536
FUZZ_ZR_aplikacja_spis := src/strefa/gosc/aplikacja_spis.c
FUZZ_DL_aplikacja_spis := 4096
# 0.14.8 step 1 (ADR 0072): the partition tables of other systems (the map of the disks)
FUZZ_ZR_gpt       := $(GPT_OBOK)
FUZZ_DL_gpt       := 40000
FUZZ_ZR_efi_wpis  := src/wspolne/k1_efi_wpis.c
FUZZ_DL_efi_wpis  := 1024
FUZZ_ZR_zwiad     := $(ZWIAD)
FUZZ_DL_zwiad     := 9000
FUZZ_ZR_plyta     := $(PLYTA) $(MONOCYPHER)
FUZZ_DL_plyta     := 520
# 0.17.5 (ADR 0084): a music file — its description, its record, its first seconds decoded and changed to 48 kHz
FUZZ_ZR_muzyka    := src/dekoder_muzyki/opis.c src/dekoder_muzyki/tagi.c src/wspolne/k1_przelicz.c \
                     src/dekoder_muzyki/biblioteki.c src/wspolne/k1_muzyka.c $(DOK_C) src/wspolne/k1_uslugi.c
FUZZ_DL_muzyka    := 65536
FUZZ_ZR_va_strefy := src/strefa/gosc/va/h264.c src/strefa/gosc/va/sprawdz.c src/wspolne/k1_filmy.c
FUZZ_DL_va_strefy := 16384
FUZZ_FLAGI := -std=c11 -O1 -g -D_GNU_SOURCE -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all \
              -Isrc/wspolne -Isrc/grafika -Isrc/przybornik -Isrc/nadzorca -Isrc/skarbiec -Isrc/gui -Isrc/czytnik -Isrc/dekoder -Isrc/instalator -Isrc/siec -Isrc/strefa -Isrc/strefa/gosc/va -Isrc/strefa/gosc -Isrc/strefa/przekaznik -Isrc/lacznik -Isrc/zewnetrzne/monocypher \
              -Isrc/zewnetrzne/wuffs -Isrc/dekoder_muzyki -isystem src/zewnetrzne/muzyka

$(OBJ)/fuzz_%: testy/host/fuzz_%.c $$(FUZZ_ZR_$$*) $(NAGL) $(wildcard src/nadzorca/*.h src/skarbiec/*.h src/gui/*.h src/czytnik/*.h src/dekoder/*.h src/siec/*.h src/strefa/*.h src/lacznik/*.h src/bluetooth/*.h) | $(OBJ)
	$(CC_FUZZ) $(FUZZ_I_$*) $(FUZZ_FLAGI) -o $@ $< $(FUZZ_ZR_$*)

# One target per fuzzer (0.8.6): `make -j… fuzz` runs them side by side — one after another they took most of the
# time of the host tests (13 × FUZZ_CZAS). `make -O` keeps the output of each one together.
fuzz: $(FUZZ:%=fuzz-%)
$(FUZZ:%=fuzz-%): fuzz-%: $(OBJ)/fuzz_%
	mkdir -p $(BUDOWA)/fuzz-korpus-$* $(BUDOWA)/fuzz-wyniki
	$(OBJ)/fuzz_$* -max_total_time=$(FUZZ_CZAS) $(FUZZ_OPCJE) -artifact_prefix=$(BUDOWA)/fuzz-wyniki/$*- \
		-max_len=$(FUZZ_DL_$*) $(BUDOWA)/fuzz-korpus-$* $(wildcard testy/host/korpus-$*)

# the list for scripts/fuzzing-nocny.sh (every fuzzer, every night)
spis-fuzzerow:
	@echo $(FUZZ)

clean:
	rm -rf $(BIN) $(OBJ)

.PHONY: all spis-fuzzerow programy-strefy spis-programow-strefy testy-host $(TESTY_HOST:%=host-%) $(TESTY_HOST_PLIKI:%=host-%) fuzz $(FUZZ:%=fuzz-%) clean FORCE
