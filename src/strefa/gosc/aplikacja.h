/* K1 gosc — the program that starts an application from the Sklep (0.14.0 step 3, ADR 0070): its table and the parts of
 * aplikacja.c and aplikacja_paczka.c. */
#ifndef K1_GOSC_APLIKACJA_H
#define K1_GOSC_APLIKACJA_H

#include <stddef.h>
#include <stdint.h>

/* The applications from the Sklep, one row each: X(image of its row in K1_STREFY — k1.aplikacja=<obraz> from the VMM,
 * WHERE ITS PROGRAM IS FROM (0.26.0, ADR 0097) — WARSTWA: Debian's packages, in the application's own layer, nothing is
 * downloaded in the zone and its home is noexec; PACZKA: its maker's package, a row of K1_APL_PACZKI, unpacked under the
 * home, — the program (WARSTWA: its whole path in the zone; PACZKA: its file in the package's folder), ITS ENGINE —
 * CHROMIUM: started with Chromium's options (Wayland, the card with or without its GPU process's sandbox), a start with
 * fast graphics is a try; DOKUMENTY (0.28.5, ADR 0104): a program of documents — a file from Pliki is its argument
 * (aplikacja_pliki.c), it is asked before its window closes and may answer with its own question about what is not saved,
 * and it may ask to be started again (LibreOffice's exit codes); ZWYKLY: no options at all, — the settings file written once under the home ("" none) and its
 * content (what K1 needs of the application), the time the application has to quit after its windows were closed, ms, the
 * height of the application's own top bar that K1 hides — px, 0: none; 0.15.0, the owner's decision B: K1's frame has
 * minimise, maximise and close, the application's copies are never shown — kompozytor/xdg.c).
 * Discord — MINIMIZE_TO_TRAY: without it closing the window would leave Discord running with no window (the zone has no
 * tray). Its window has no frame: the top bar (the title, inbox, help and the three buttons) is part of its page — since
 * the 2025 redesign about 32 px at the default UI density (not published by Discord: the owner checks it on the laptop; a
 * wrong number shows a strip of the bar or hides a strip of the page — then only this number changes).
 * libreoffice — whole in its layer, its settings too (strefy/libreoffice/k1.xcd); soffice.bin itself: `soffice` is a
 * script and the zone has no shell.
 * aplikacja-probna — the test application (testy/strefa/okno_probne.c in its layer; the test catalog only). */
#define K1_APL_STREFY(X)                                                                                                \
    X("discord", PACZKA, "discord", CHROMIUM, ".config/discord/settings.json",                                         \
      "{\n  \"MINIMIZE_TO_TRAY\": false,\n  \"OPEN_ON_STARTUP\": false\n}\n", 5000, 32)                                 \
    X("libreoffice", WARSTWA, "/usr/lib/libreoffice/program/soffice.bin", DOKUMENTY, "", "", 15000, 0)                   \
    X("aplikacja-probna", WARSTWA, "/k1-proba/okno", ZWYKLY, "", "", 5000, 0)

/* The packages of the PACZKA rows (ADR 0064 pkt 5: we do not spread their files): X(image, the address K1 asks for the
 * newest package (it answers with redirections to the package itself), the hosts the answers may lead to (the host or a
 * subdomain of it), the package's file name at the end of the last address, its top folder).
 * Discord (2026-12, Linux 1.0.x): discord.com/api/download?platform=linux&format=tar.gz → discord.com/api/downloads/
 * distributions/app/installers/latest?… → https://stable.dl2.discordapp.net/distro/app/stable/linux/x64/<wersja>/
 * Discord.tar.gz — a small package (the launcher `discord` and Discord's own updater, which installs the application
 * itself into ~/.config/discord from updates.discord.com and keeps it up to date). */
#define K1_APL_PACZKI(X)                                                                                                \
    X("discord", "https://discord.com/api/download?platform=linux&format=tar.gz", "discord.com discordapp.net",         \
      "Discord.tar.gz", "Discord")

enum apl_skad { APL_WARSTWA, APL_PACZKA };
enum apl_silnik { APL_ZWYKLY, APL_CHROMIUM, APL_DOKUMENTY };

struct apl_strefy {
    const char *obraz;
    enum apl_skad skad;
    const char *program;
    enum apl_silnik silnik;
    const char *ustawienia, *ustawienia_tresc;
    int zamknij_ms, pasek;
};
struct apl_paczka {
    const char *obraz, *adres, *hosty, *plik, *katalog;
};

/* pulse.c (0.20.15, #15): the application's PulseAudio server — 1: ready at PULSE_GNIAZDO, 0: none; says "dzwiek W M"
 * on the control channel ster (0.20.18) */
#define PULSE_KAT "/run/k1/pulse"
#define PULSE_GNIAZDO PULSE_KAT "/native"
int pulse_serwer(int ster);

#define APL_WERSJA_MAKS 24 /* digits and dots */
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
const struct apl_paczka *apl_paczka(const char *obraz); /* its row of K1_APL_PACZKI, or NULL */
const char *apl_katalog(const struct apl_paczka *z); /* where its package is unpacked: <home>/.k1/<obraz>/obecna */
/* 1: `adres` (an answer of the maker) is https on one of the row's hosts (or the test server's in a test) */
int apl_adres_dobry(const struct apl_paczka *z, const char *adres, int test);
/* 1: `adres` is the package itself: its version (digits and dots) into w */
int apl_wersja_z_adresu(const struct apl_paczka *z, const char *adres, char *w);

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
