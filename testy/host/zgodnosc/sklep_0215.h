/* K1 — FROZEN: the Sklep catalog's header exactly as K1 0.21.5 has it (git show k1-v0.21.5:src/wspolne/k1_sklep.h,
 * names prefixed ogl0215 / OGL0215 / sklep0215 / SKLEP0215), for the test of compatibility of the Beta branch (0.22.0 step 3,
 * ADR 0090 pkt 8): K1 up to 0.21.x must refuse every announcement and catalog of the Beta branch, or a laptop that never
 * chose Beta could take one. Never changed — only removed when no K1 older than 0.22 is supported. */
/* K1 — the catalog of the Sklep (0.14.0 step 2a, ADR 0066 pkt 5, T5, T6): a small signed file in every release on
 * GitHub (k1-sklep.bin), next to the announcement. It names, for each application from the Sklep this release has an
 * image for, the line of that image (k1_obraz_strefy.h: root hash, blocks, bytes — what the zone's VMM checks every block
 * against); nothing else. The application itself — its number, permissions, memory, icon — is a row of K1_STREFY in K1's
 * own code (ADR 0064 pkt 3): an entry whose zone is not a row with zrodlo SKLEP in this K1 is skipped.
 * K1 reads it from the newest release (releases/latest/download/k1-sklep.bin) through the download zone; only the
 * writing program (src/instalator/sklep.c) checks its signature and freshness; nadzorca and the Sklep window get it after
 * that and read it with the same parser.
 *
 * Exactly 128 + n·128 + 64 bytes, little-endian:
 *    0 "K1K1"              24 key id (BLAKE2b-64), zeros if unsigned
 *    4 format 1            32 the base image the images fit (T6): the root hash of its dm-verity tree, 32 bytes — an
 *    8 version (u32) of the  image built for another base waits until K1 has that base (an update of K1)
 *      release that holds  64 signed bytes dl (u32) = 128 + n·128
 *      the images          68..127 zeros
 *   12 entries n (u32, 0..SKLEP0215_MAKS)
 *   16 signed at (u64, s, not 0)
 *  128 n entries of 128 bytes: the zone's number (u32, 1..255, each greater than the one before), the line's length
 *      (u32, 1..SKLEP0215_LINIA_MAKS), the line (k1_obraz_strefy_czytaj: one line, no bytes after it), zeros to 128
 *   dl EdDSA signature (Monocypher, BLAKE2b, the key of the releases) over bytes 0..dl-1.
 * The image's address is not here: K1 makes it from the release's version and the row's image name
 * (download/k1-v<w>/k1-sklep-<obraz>.img) — no text from the network goes into an address.
 * Like the announcement of format 2 (ADR 0056): the workflow "Ogłoszenie dnia" signs it again every day; K1 takes none
 * signed more than K1_OGL_WAZNE before the server's time. An image of an accepted catalog may be installed at once (0.14.6,
 * ADR 0074: no waiting K1_OGL_ZWLOKA, as K1's own releases have). Pure functions (host test + fuzzing); the signature: sklep0215_podpis.c. */
#ifndef SKLEP0215_0215_H
#define SKLEP0215_0215_H

#include <stddef.h>
#include <stdint.h>

#include "k1_obraz_strefy.h"

#define SKLEP0215_MAKS 16u          /* entries at most */
#define SKLEP0215_NAGLOWEK 128u
#define SKLEP0215_WPIS 128u
#define SKLEP0215_LINIA_MAKS 120u
#define SKLEP0215_BAJTY_MAKS (SKLEP0215_NAGLOWEK + SKLEP0215_MAKS * SKLEP0215_WPIS + 64u)
#define SKLEP0215_PLIK "k1-sklep.bin"

struct sklep0215_wpis {
    uint32_t nr;                          /* the zone's number (its row in K1_STREFY) */
    uint32_t dl;                          /* the line's bytes */
    char linia[SKLEP0215_LINIA_MAKS + 1]; /* NUL ended */
    struct k1_obraz_strefy o;             /* the line, parsed */
};

struct sklep0215 {
    uint32_t wersja;    /* the release that holds the images */
    uint64_t podpisano; /* s */
    uint8_t klucz_id[8];
    uint8_t baza[32];   /* the base image's compatibility (ADR 0073: scripts/zgodnosc-bazy.py; root hash before) */
    uint32_t n, dl;
    struct sklep0215_wpis w[SKLEP0215_MAKS];
};

/* Parses `n` bytes (the signature is not checked here: sklep0215_podpis.c). 0 or -1. */
int sklep0215_czytaj(const uint8_t *b, size_t n, struct sklep0215 *s);

/* Builds the signed part (s->dl is set; the lines are taken from w[i].linia/dl): its length, or 0 when `s` breaks a
 * rule above or does not fit in `maks` (at least the length + 64 for the signature). */
size_t sklep0215_zbuduj(struct sklep0215 *s, uint8_t *b, size_t maks);

/* 1: signed at most K1_OGL_WAZNE before `teraz` (s; a time ahead of `teraz` counts as fresh — K1's clock may be behind). */
int sklep0215_swiezy(const struct sklep0215 *s, uint64_t teraz);

/* The entry for zone `nr`, or NULL. */
const struct sklep0215_wpis *sklep0215_wpis(const struct sklep0215 *s, uint32_t nr);

/* 1: the 64 lowercase hex digits `hex` are the 32 bytes `b` (the base image's root hash against the catalog's). */
int sklep0215_ta_sama_baza(const char *hex, const uint8_t b[32]);

/* 0.14.0 step 2b (ADR 0066 pkt 6): the two places of an application's image as skarbiec holds them after a start —
 * `linia[m]` 1: place m has its line, `nowy` the place K1_OB_OBRAZ_NOWY names (-1: none). Which image the application
 * runs (biezace, -1: not installed), which new one waits for its first start (nowe, -1: none) and what is left over to
 * delete (the pieces of a place — sprzatac[m] — and the mark): a download, a switch or a deletion stopped half-way. */
struct sklep0215_miejsca {
    int biezace, nowe;
    int sprzatac[2], znacznik; /* 1: delete place m's pieces (and its line); delete K1_OB_OBRAZ_NOWY */
};
void sklep0215_miejsca(const int linia[2], int nowy, struct sklep0215_miejsca *m);

/* 0.19.0: may nadzorca read the list of installed applications now — `stan` is skarbiec's state (K1_SKARB_*, -1: not
 * reported yet). Only an open skarbiec (on the disk, or in memory without K1-DANE) answers "not there" truthfully; while
 * it waits for the password every read is an error, and a list read then once deleted an installed image. 1: yes. */
int sklep0215_spis_mozna(int stan);

#endif
