/* K1 — the catalog of the Sklep (0.14.0 step 2a, ADR 0066 pkt 5, T5, T6; format 2 since 0.25.0, ADR 0094): a small
 * signed file that names, for each application from the Sklep, the line of its image (k1_obraz_strefy.h: root hash,
 * blocks, bytes — what the zone's VMM checks every block against), the application's own version and the base image it
 * fits. The application itself — its number, permissions, memory, icon — is a row of K1_STREFY in K1's own code (ADR 0064
 * pkt 3): an entry whose zone is not a row with zrodlo SKLEP in this K1 is skipped. Only the writing program
 * (src/instalator/siec.c) checks its signature and freshness; nadzorca and the Sklep window read it after that with the
 * same parser.
 *
 * Format 2 (ADR 0094: the applications have their own versions, apart from K1's releases) — K1 from 0.25.0 reads only
 * this one: download/k1-sklep/k1-sklep2.bin (the Main branch) or …/k1-sklep2-beta.bin (the Beta branch), in the one
 * prerelease "k1-sklep" that holds the applications' images too (k1-sklep-<obraz>-<the first 16 hex digits of the root
 * hash>.img — K1 makes the address from the row's image name and the line; no text from the network goes into it).
 * Exactly 128 + n·192 + 64 bytes, little-endian:
 *    0 "K1K1"              24 key id (BLAKE2b-64), zeros if unsigned
 *    4 format 2            32..63 zeros
 *    8 zeros (u32)         64 signed bytes dl (u32) = 128 + n·192
 *   12 entries n (u32,     68 flags (u32, K1_SKLEP_*)
 *      0..K1_SKLEP_MAKS)   72..127 zeros
 *   16 signed at (u64, s, not 0)
 *  128 n entries of 192 bytes:  0 the zone's number (u32, 1..255, never smaller than the one before)
 *                               4 the application's version (u32, a<<16 | b<<8 | c, not 0)
 *                               8 the oldest K1 it runs on (u32, the same way; 0: any)
 *                              12 the line's length (u32, 1..K1_SKLEP_LINIA_MAKS)
 *                              16 the base image's compatibility it fits (32 bytes, ADR 0073) — the same zone at most
 *                                 once for each base: during a change of the base one entry for each
 *                              48 the line (k1_obraz_strefy_czytaj: one line, no bytes after it), zeros to 192
 *   dl EdDSA signature (Monocypher, BLAKE2b, the key of the releases) over bytes 0..dl-1.
 * Format 1 (0.14.0–0.24.x, k1-sklep.bin of a release: one base and the release's version in the header, entries of 128
 * bytes — nr, length, line; at most 16): only read and signed again (wydanie odswiez-sklep — the K1 of then still read
 * it; its frozen reader: testy/host/zgodnosc/), never taken by K1 0.25.
 * The workflow "Ogłoszenie dnia" signs both again every day; K1 takes none signed more than K1_OGL_WAZNE before the
 * server's time. An image of an accepted catalog may be installed at once (0.14.6, ADR 0074). Pure functions (host test +
 * fuzzing); the signature: k1_sklep_podpis.c. */
#ifndef K1_SKLEP_H
#define K1_SKLEP_H

#include <stddef.h>
#include <stdint.h>

#include "k1_obraz_strefy.h"

#define K1_SKLEP_MAKS 32u          /* entries at most (format 2) */
#define K1_SKLEP_MAKS1 16u         /* format 1 */
#define K1_SKLEP_NAGLOWEK 128u
#define K1_SKLEP_WPIS 192u         /* an entry of format 2 */
#define K1_SKLEP_WPIS1 128u        /* of format 1 */
#define K1_SKLEP_LINIA_MAKS 120u
#define K1_SKLEP_BAJTY_MAKS (K1_SKLEP_NAGLOWEK + K1_SKLEP_MAKS * K1_SKLEP_WPIS + 64u)
#define K1_SKLEP_WYDANIE "k1-sklep"           /* the prerelease of the catalogs and images (never "latest") */
#define K1_SKLEP_PLIK "k1-sklep2.bin"         /* the Main branch's catalog */
#define K1_SKLEP_PLIK_BETA "k1-sklep2-beta.bin" /* the Beta branch's */
#define K1_SKLEP_PLIK1 "k1-sklep.bin"         /* format 1 in K1's releases (K1 up to 0.24.x) */
/* 0.28.0 (ADR 0103): the same catalogs for K1 in English — the images of an application that has its own English one, of
 * all the others the same entries. The catalogs above are the default ones (Polish): K1 takes them when the language's
 * own does not come. */
#define K1_SKLEP_PLIK_EN "k1-sklep2-en.bin"
#define K1_SKLEP_PLIK_BETA_EN "k1-sklep2-beta-en.bin"
#define K1_SKLEP_ADRES(plik) "download/" K1_SKLEP_WYDANIE "/" plik
#define K1_SKLEP_CEL(beta, angielski)                                                                                 \
    ((angielski) ? ((beta) ? K1_SKLEP_ADRES(K1_SKLEP_PLIK_BETA_EN) : K1_SKLEP_ADRES(K1_SKLEP_PLIK_EN))                 \
                 : ((beta) ? K1_SKLEP_ADRES(K1_SKLEP_PLIK_BETA) : K1_SKLEP_ADRES(K1_SKLEP_PLIK)))
/* 0.22.0 step 3 (ADR 0090 pkt 8): the catalog of the Beta update branch — its images fit the Beta's base image. The
 * parser takes it; whether it fits the branch K1 listens to, the writing program decides. */
#define K1_SKLEP_BETA 1u
#define K1_SKLEP_FLAGI K1_SKLEP_BETA

struct k1_sklep_wpis {
    uint32_t nr;                          /* the zone's number (its row in K1_STREFY) */
    uint32_t wersja;                      /* the application's version (format 1: 0) */
    uint32_t min_k1;                      /* the oldest K1 it runs on (0: any; format 1: 0) */
    uint8_t baza[32];                     /* the base image's compatibility (format 1: the header's) */
    uint32_t dl;                          /* the line's bytes */
    char linia[K1_SKLEP_LINIA_MAKS + 1]; /* NUL ended */
    struct k1_obraz_strefy o;             /* the line, parsed */
};

struct k1_sklep {
    uint32_t format;    /* 2 (1: an old release's) */
    uint32_t wersja;    /* format 1: the release that holds the images; format 2: 0 */
    uint64_t podpisano; /* s */
    uint8_t klucz_id[8];
    uint8_t baza[32];   /* format 1: the base image's compatibility (ADR 0073: scripts/zgodnosc-bazy.py); format 2: 0 */
    uint32_t flagi;     /* K1_SKLEP_* */
    uint32_t n, dl;
    struct k1_sklep_wpis w[K1_SKLEP_MAKS];
};

/* Parses `n` bytes of format 1 or 2 (the signature is not checked here: k1_sklep_podpis.c). 0 or -1. */
int k1_sklep_czytaj(const uint8_t *b, size_t n, struct k1_sklep *s);

/* Builds the signed part in s->format (s->dl is set; the lines are taken from w[i].linia/dl; format 1: the header's base
 * and version): its length, or 0 when `s` breaks a rule above or does not fit in `maks` (the length + 64 at least). */
size_t k1_sklep_zbuduj(struct k1_sklep *s, uint8_t *b, size_t maks);

/* 1: signed at most K1_OGL_WAZNE before `teraz` (s; a time ahead of `teraz` counts as fresh — K1's clock may be behind). */
int k1_sklep_swiezy(const struct k1_sklep *s, uint64_t teraz);

/* The entry of zone `nr` for this K1: its base image's compatibility `baza`, its version `wersja_k1` — or NULL; then
 * *inna = 1 when the catalog has the zone for another base or a newer K1 only (an update of K1 brings it), else 0. */
const struct k1_sklep_wpis *k1_sklep_dla(const struct k1_sklep *s, uint32_t nr, const uint8_t baza[32],
                                         uint32_t wersja_k1, int *inna);

/* The 64 lowercase hex digits `hex` as 32 bytes into `b`: 0, or -1 (then `b` is zeros). */
int k1_sklep_hex(const char *hex, uint8_t b[32]);

/* 1: the 64 lowercase hex digits `hex` are the 32 bytes `b`. */
int k1_sklep_ta_sama_baza(const char *hex, const uint8_t b[32]);


/* Where the image of entry `w` is, for the row's image name `obraz` (lowercase letters, digits, '-'):
 * "download/k1-sklep/k1-sklep-<obraz>-<16 hex digits>.img" into `t` (n). Its length, or 0 (does not fit, a bad name). */
size_t k1_sklep_cel_obrazu(char *t, size_t n, const char *obraz, const struct k1_sklep_wpis *w);

/* 0.14.0 step 2b (ADR 0066 pkt 6): the two places of an application's image as skarbiec holds them after a start —
 * `linia[m]` 1: place m has its line, `nowy` the place K1_OB_OBRAZ_NOWY names (-1: none). Which image the application
 * runs (biezace, -1: not installed), which new one waits for its first start (nowe, -1: none) and what is left over to
 * delete (the pieces of a place — sprzatac[m] — and the mark): a download, a switch or a deletion stopped half-way. */
struct k1_sklep_miejsca {
    int biezace, nowe;
    int sprzatac[2], znacznik; /* 1: delete place m's pieces (and its line); delete K1_OB_OBRAZ_NOWY */
};
void k1_sklep_miejsca(const int linia[2], int nowy, struct k1_sklep_miejsca *m);

/* 0.19.0: may nadzorca read the list of installed applications now — `stan` is skarbiec's state (K1_SKARB_*, -1: not
 * reported yet). Only an open skarbiec (on the disk, or in memory without K1-DANE) answers "not there" truthfully; while
 * it waits for the password every read is an error, and a list read then once deleted an installed image. 1: yes. */
int k1_sklep_spis_mozna(int stan);

#endif
