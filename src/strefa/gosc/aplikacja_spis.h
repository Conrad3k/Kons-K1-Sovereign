/* K1 gosc — the list of a maker's own APT repository (0.32.6, ADR 0132; aplikacja_zrodlo.c): Spotify publishes its Linux
 * program only there. K1 reads the one file "Packages" of it — the newest version of the row's package, where its .deb
 * lies, how big it is and its SHA-256. Pure; tested on the host (test_aplikacja_spis) and fuzzed (fuzz_aplikacja_spis). */
#ifndef K1_GOSC_APLIKACJA_SPIS_H
#define K1_GOSC_APLIKACJA_SPIS_H

#include <stddef.h>
#include <stdint.h>

#define SPIS_BAJTOW (1u << 20) /* the whole list, at most (Spotify's: 4 KB) */
#define SPIS_PLIK_MAKS 255

struct spis_paczka {
    char wersja[41];               /* without the epoch: "1.3.4.258.gc60b10b0946a" */
    char plik[SPIS_PLIK_MAKS + 1]; /* under the repository's root: "pool/…/….deb", letters, digits and ".+~_-/" only */
    uint64_t rozmiar;
    uint8_t suma[32];              /* SHA-256 of the .deb */
};

/* The newest version of `pakiet` for amd64 in the list `b` of `n` bytes: 1 and *w; 0: the list has none, or an entry of
 * it breaks a rule (then none at all: a list that cannot be trusted is not read in part). */
int spis_najnowsza(const char *b, size_t n, const char *pakiet, struct spis_paczka *w);
/* Debian's order of versions (deb-version(7), "[epoch:]version"): < 0, 0, > 0 */
int spis_porownaj(const char *a, const char *b);
/* 1: a version K1 keeps and logs: 1 to `maks` letters, digits and ".+~-", a digit first */
int spis_wersja_dobra(const char *w, size_t maks);

#endif
