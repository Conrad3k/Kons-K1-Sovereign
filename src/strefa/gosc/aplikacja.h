/* K1 gosc — the program that starts an application from the Sklep (0.14.0 step 3, ADR 0070): its table and the parts of
 * aplikacja.c and aplikacja_paczka.c. */
#ifndef K1_GOSC_APLIKACJA_H
#define K1_GOSC_APLIKACJA_H

#include <stddef.h>
#include <stdint.h>

#include "aplikacja_spis.h"

/* The applications from the Sklep, one row each: X(image of its row in K1_STREFY — k1.aplikacja=<obraz> from the VMM,
 * WHERE ITS PROGRAM IS FROM (0.26.0, ADR 0097) — WARSTWA: Debian's packages, in the application's own layer, nothing is
 * downloaded in the zone and its home is noexec; PACZKA: its maker's package, a row of K1_APL_PACZKI, unpacked under the
 * home, — the program (WARSTWA: its whole path in the zone; PACZKA: its file in the package's folder), ITS ENGINE —
 * CHROMIUM: started with Chromium's options (Wayland, the card with or without its GPU process's sandbox), a start with
 * fast graphics is a try; DOKUMENTY (0.28.5, ADR 0104): a program of documents — a file from Pliki is its argument
 * (aplikacja_pliki.c), it is asked before its window closes and may answer with its own question about what is not saved,
 * and it may ask to be started again (LibreOffice's exit codes); ZWYKLY: no options at all, — the settings file written once under the home ("" none) and its
 * content (what K1 needs of the application), the lines of it that hold at every start (0.32.8; "" none — only in a file of
 * lines "key=value"), the time the application has to quit after its windows were closed, ms, the
 * height of the application's own top bar that K1 hides — px, 0: none; 0.15.0, the owner's decision B: K1's frame has
 * minimise, maximise and close, the application's copies are never shown — kompozytor/xdg.c).
 * Discord — MINIMIZE_TO_TRAY: without it closing the window would leave Discord running with no window (the zone has no
 * tray). Its window has no frame: the top bar (the title, inbox, help and the three buttons) is part of its page — since
 * the 2025 redesign about 32 px at the default UI density (not published by Discord: the owner checks it on the laptop; a
 * wrong number shows a strip of the bar or hides a strip of the page — then only this number changes).
 * spotify — ui.minimize_to_tray: as Discord's; storage.size: MiB of music it may keep on the session's disk (without it a
 * tenth of the free space). It takes the settings as its own and writes the rest itself. network.proxy.*: the relay
 * (przekaznik/http.c). Its pages and curl take it from the environment, but the connection to Spotify's own server
 * (ap-….spotify.com, right after the login) only from here; without it "accesspoint:31" — its name for "no DNS". At every
 * start: the zone has no other way out, and a session from before 0.32.8 has the file without it.
 * libreoffice — whole in its layer, its settings too (strefy/libreoffice/k1.xcd); soffice.bin itself: `soffice` is a
 * script and the zone has no shell.
 * aplikacja-probna — the test application (testy/strefa/okno_probne.c in its layer; the test catalog only). */
#define K1_SPOTIFY_PREFS "ui.minimize_to_tray=false\nstorage.size=1024\n"
#define K1_SPOTIFY_ZAWSZE "network.proxy.mode=2\nnetwork.proxy.addr=\"127.0.0.1:1081@http\"\n"
#define K1_APL_STREFY(X)                                                                                                \
    X("discord", PACZKA, "discord", CHROMIUM, ".config/discord/settings.json",                                         \
      "{\n  \"MINIMIZE_TO_TRAY\": false,\n  \"OPEN_ON_STARTUP\": false\n}\n", "", 5000, 32)                                 \
    X("libreoffice", WARSTWA, "/usr/lib/libreoffice/program/soffice.bin", DOKUMENTY, "", "", "", 15000, 0)               \
    X("spotify", PACZKA, "spotify", CHROMIUM, ".config/spotify/prefs", K1_SPOTIFY_PREFS, K1_SPOTIFY_ZAWSZE, 5000, 0)      \
    X("aplikacja-probna", WARSTWA, "/k1-proba/okno", ZWYKLY, "", "", "", 5000, 0)

/* The packages of the PACZKA rows (ADR 0064 pkt 5: we do not spread their files): X(image, HOW ITS MAKER GIVES IT, an
 * address, the hosts that may give it (a host or a subdomain of it), a name, the folder with the program inside the
 * package, MiB of the package at most, MiB unpacked at most). The address and the name:
 * PRZEKIEROWANIE — the address K1 asks for the newest package: it answers with redirections to the package itself, a
 * .tar.gz; the name — of the file at the end of the last address, the version is the part before it.
 * SPIS_APT (0.32.6, ADR 0132) — the list "Packages" of the maker's own Debian repository (<root>/dists/…); the name — of
 * the package in it (aplikacja_spis.h: its newest version, a .deb under the root, with its size and SHA-256).
 * Discord (2026-12, Linux 1.0.x): discord.com/api/download?platform=linux&format=tar.gz → discord.com/api/downloads/
 * distributions/app/installers/latest?… → https://stable.dl2.discordapp.net/distro/app/stable/linux/x64/<wersja>/
 * Discord.tar.gz — a small package (the launcher `discord` and Discord's own updater, which installs the application
 * itself into ~/.config/discord from updates.discord.com and keeps it up to date).
 * Spotify (2026-12, Linux 1.3.4): the whole application, 180 MB, unpacked 386; about one new version a month. */
#define K1_APL_PACZKI(X)                                                                                                \
    X("discord", PRZEKIEROWANIE, "https://discord.com/api/download?platform=linux&format=tar.gz",                       \
      "discord.com discordapp.net", "Discord.tar.gz", "Discord", 64, 256)                                               \
    X("spotify", SPIS_APT, "https://repository.spotify.com/dists/stable/non-free/binary-amd64/Packages",                \
      "repository.spotify.com", "spotify-client", "usr/share/spotify", 400, 900)

enum apl_skad { APL_WARSTWA, APL_PACZKA };
enum apl_silnik { APL_ZWYKLY, APL_CHROMIUM, APL_DOKUMENTY };

struct apl_strefy {
    const char *obraz;
    enum apl_skad skad;
    const char *program;
    enum apl_silnik silnik;
    const char *ustawienia, *ustawienia_tresc, *ustawienia_zawsze;
    int zamknij_ms, pasek;
};
enum apl_zrodlo { APL_PRZEKIEROWANIE, APL_SPIS_APT };
struct apl_paczka {
    const char *obraz;
    enum apl_zrodlo zrodlo;
    const char *adres, *hosty, *plik, *katalog;
    unsigned paczka_mib, rozpakowane_mib;
};

/* pulse.c (0.20.15, #15): the application's PulseAudio server — 1: ready at PULSE_GNIAZDO, 0: none; says "dzwiek W M"
 * on the control channel ster (0.20.18) */
#define PULSE_KAT "/run/k1/pulse"
#define PULSE_GNIAZDO PULSE_KAT "/native"
int pulse_serwer(int ster);
/* szyna.c (0.32.6, ADR 0132): the session bus (D-Bus) of an application whose layer includes dbus-daemon — 1: ready at
 * SZYNA_ADRES, 0: none (the layer has no dbus-daemon, or it did not start) */
#define SZYNA_ADRES "unix:path=/run/k1/szyna/gniazdo"
int szyna_start(void);

#define APL_WERSJA_MAKS (sizeof(((struct spis_paczka *)0)->wersja) - 1)
#define APL_ADRES_MAKS 512

/* aplikacja_paczka.c */
struct apl_pobieranie {
    const struct apl_paczka *z;
    const char *program; /* the file that must be in the package, executable */
    int test;    /* the test server of test-sklep (its certificate not checked) */
    int ster;    /* the VMM: "etap pobieranie N" while downloading; "zamknij" stops it */
    char wersja[APL_WERSJA_MAKS + 1]; /* out: the version on the disk after apl_odswiez ("": none) */
};
enum { APL_JEST = 0, APL_BRAK = -1, APL_ZAMKNIJ = -2 };
/* The newest package, when the maker has one newer than the disk: APL_JEST (a version on the disk — maybe the old one,
 * without the network), APL_BRAK (none), APL_ZAMKNIJ (the VMM closed the machine meanwhile). */
int apl_odswiez(struct apl_pobieranie *p);
const char *apl_katalog(const struct apl_paczka *z); /* where its package is unpacked: <home>/.k1/<obraz>/obecna */

/* aplikacja_ustawienia.c: the file `plik` (n bytes) with the lines `zawsze` in place of its own with the same keys, into
 * w[maks]: its new length; 0: they are there already, -1: it does not fit */
int apl_ustawienia_zawsze(const char *plik, size_t n, const char *zawsze, char *w, size_t maks);

/* aplikacja_zrodlo.c */
struct apl_nowa { /* what the maker has */
    char adres[APL_ADRES_MAKS], wersja[APL_WERSJA_MAKS + 1];
    struct spis_paczka spis; /* SPIS_APT: with its size and SHA-256 (else its size is 0) */
};
const struct apl_paczka *apl_paczka(const char *obraz); /* its row of K1_APL_PACZKI, or NULL */
int apl_najnowsza(const struct apl_pobieranie *p, struct apl_nowa *w); /* 1; 0: no answer or a bad one (logged) */
int apl_pobierz(const struct apl_pobieranie *p, const struct apl_nowa *w, int fd); /* into the file: 0, -1, APL_ZAMKNIJ */
/* 1: `adres` (an answer of the maker) is https on one of the row's hosts (or the test server's in a test) */
int apl_adres_dobry(const struct apl_paczka *z, const char *adres, int test);
/* 1: `adres` is the package itself: its version (digits and dots) into w */
int apl_wersja_z_adresu(const struct apl_paczka *z, const char *adres, char *w);
/* SPIS_APT: `plik` under the root of the row's repository, into adres[APL_ADRES_MAKS]; 1: a good address */
int apl_adres_z_repo(const struct apl_paczka *z, const char *plik, int test, char *adres);

/* aplikacja_pliki.c (0.28.5): the files from Pliki for a program of documents and (0.28.7) for the browser */
#define APL_PLIKOW 16 /* files in one start of the program */
int apl_pliki_kolejka(void); /* its FIFO, before the agent starts: the descriptor for sesja_petla (s->pliki), or -1 */
/* a program of documents, which opens them when started again (both live as long as the session); not called: the browser */
void apl_pliki_program(const char *program, char *const env[]);
/* the session was opened for a file: its address (more, when they wait) into argv[0..APL_PLIKOW-1]; how many came in time */
int apl_pliki_na_start(int fd, char *argv[]);
int apl_pliki_za_ms(int64_t od_okna_ms, int od_nowa, uint64_t dziala_ms); /* when the files may go to it: 0 now, else in so many ms */
void apl_pliki_czytaj(int fd); /* the FIFO has something: to the program */
int apl_pliki_adres(const char *a); /* 1: the address of a file K1 gave, as the agent writes it */

#endif
