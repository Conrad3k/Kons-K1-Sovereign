/* K1 gosc — the reader of an application's package (0.14.0 step 3, ADR 0070 T7; 0.32.6: Debian packages, read in pieces,
 * ADR 0132): what the program that starts an application downloaded from its maker's site — Discord's .tar.gz, Spotify's
 * .deb (an ar archive with a data.tar.gz: rozpakuj_deb.c). Pure (no system calls: the bytes come from the caller's
 * function, at any place of the file, so a package of hundreds of MiB never lies in the zone's memory): the gzip stream
 * through Wuffs (gzip.c — the decoder K1 already uses for pictures, ADR 0032), the tar read here, by strict rules — only
 * what such a package has: one folder (the row's), folders and regular files, names without ".", ".." or "/" at the start,
 * no links, devices or set-uid bits, limits on everything. What breaks a rule rejects the whole package (nothing of it is
 * written: it is read twice). Tested on the host (test_rozpakuj) and fuzzed (fuzz_rozpakuj). */
#ifndef K1_ROZPAKUJ_H
#define K1_ROZPAKUJ_H

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define ROZP_WPISY_MAKS 512   /* folders and files */
#define ROZP_NAZWA_MAKS 255   /* a name inside the package, its folder included */
#define ROZP_GLEBOKOSC_MAKS 8 /* parts of a name */

/* What went wrong (0: nothing) — the launcher logs the number. */
enum { ROZP_OK = 0, ROZP_GZIP = 1, ROZP_ZA_DUZA = 2, ROZP_NAGLOWEK = 3, ROZP_SUMA = 4, ROZP_TYP = 5, ROZP_NAZWA = 6,
       ROZP_OBCIETA = 7, ROZP_LIMIT = 8, ROZP_POWTORZONA = 9, ROZP_ODMOWA = 10, ROZP_ODCZYT = 11, ROZP_BEZ_PROGRAMU = 12 };

/* The bytes of the package: up to n of them from `poz` into b — how many (fewer than asked: only at the end), -1: an error. */
struct rozp_zrodlo {
    ssize_t (*czytaj)(void *u, uint64_t poz, uint8_t *b, size_t n);
    void *u;
    uint64_t n; /* all of them */
};
enum rozp_rodzaj {
    ROZP_TAR_GZ, /* a .tar.gz with one top folder and nothing outside it */
    ROZP_DEB     /* a Debian package: the program's folder is taken, the rest (menu entries, licences, links in
                  * /usr/bin, the control part with its scripts) is skipped, never run */
};
struct rozp_paczka {
    struct rozp_zrodlo z;
    enum rozp_rodzaj rodzaj;
    const char *katalog; /* the folder taken: "Discord", "usr/share/spotify" */
    uint64_t maks;       /* bytes of the whole tar, at most */
};

/* One entry, in the order of the package. `nazwa` is relative to the folder ("" for the folder itself), never starts
 * with "/" and has no "." or ".." parts. A file comes in pieces, in order: `dl` bytes `dane` at `poz` of `rozmiar`; the
 * first at 0, the last ends at `rozmiar` (an empty file: one piece of 0 bytes). */
struct rozp_wpis {
    const char *nazwa;
    int katalog;         /* 1: a folder (dane NULL, sizes 0) */
    int wykonywalny;     /* 1: a file with any x bit (written 0755; others 0644) */
    const uint8_t *dane;
    size_t dl;
    uint64_t poz, rozmiar;
};
struct rozp_odbior {
    int (*miejsce)(void *u, uint64_t bajty); /* the package is good and its files need so much: 0 go on (NULL: always) */
    int (*wpis)(void *u, const struct rozp_wpis *w); /* 0: go on; else: stop (ROZP_ODMOWA) */
    void *u;
};

/* The package read: first the rules for all of it (its checksums too), then — o not NULL — again, every entry given to
 * `o`: either every one or none. ROZP_* */
int rozpakuj(const struct rozp_paczka *p, const struct rozp_odbior *o);
/* 1: `nazwa` (the part after the folder) is a name the rules allow — also for the launcher's own checks. */
int rozpakuj_nazwa_dobra(const char *nazwa);

/* rozpakuj_deb.c: where data.tar.gz of a Debian package lies in it */
int rozpakuj_deb(const struct rozp_zrodlo *z, uint64_t *od, uint64_t *n);

/* gzip.c: the bytes of one gzip member that takes the whole [od, od + n) of the source, at most `maks` of them. */
struct rozp_gzip;
struct rozp_gzip *gzip_otworz(const struct rozp_zrodlo *z, uint64_t od, uint64_t n, uint64_t maks); /* NULL: no memory */
/* The next `n` bytes into b; *ile fewer only at the end — then the member's CRC-32 and length were right and nothing came
 * after it. ROZP_OK, ROZP_GZIP, ROZP_ZA_DUZA, ROZP_ODCZYT. */
int gzip_czytaj(struct rozp_gzip *g, uint8_t *b, size_t n, size_t *ile);
void gzip_zamknij(struct rozp_gzip *g);

#endif
