/* K1 — bitmap fonts for the native GUI (ADR 0009).
 *
 * Glyphs are rasterised at BUILD time on the host (narzedzia/czcionki.c, FreeType, IBM Plex Sans
 * and Serif from Ubuntu's fonts-ibm-plex, OFL-1.1) into 8-bit coverage bitmaps compiled into the
 * programs. Nothing parses font files at run time: the GUI processes only index fixed tables. */
#ifndef K1_CZCIONKA_H
#define K1_CZCIONKA_H

#include <stdint.h>

#include "k1_skala.h"

struct k1_glif {
    uint32_t kod;         /* Unicode code point */
    int16_t lewo, gora;   /* bitmap offset from the pen position: x, and y above the baseline */
    uint16_t szer, wys;   /* bitmap size */
    uint16_t krok;        /* advance in 1/64 px */
    uint32_t dane;        /* offset into k1_czcionka.piksele */
};

struct k1_czcionka {
    const struct k1_glif *glify; /* sorted by kod */
    uint16_t n;
    int16_t wznos, opad, linia;  /* ascender (px, > 0), descender (px, < 0), line height (px) */
    const uint8_t *piksele;
};

/* The styles, one row each: name, font file, size at 100 % (px), digits only (0/1). narzedzia/czcionki.c bakes every
 * row at every scale of K1_SKALE: glyphs at the exact scaled size (13 px is 9.75, 13, 16.25 and 19.5 px), advances
 * scaled from 100 % — a text is as wide in interface px at every scale as at 100 %. */
#define K1_STYLE(X)                                                                                                     \
    X(K1_CZ_MALA, "IBMPlexSans-Regular.ttf", 13, 0)       /* the small text */                                     \
    X(K1_CZ_MALA_MOCNA, "IBMPlexSans-Medium.ttf", 13, 0)  /* the small text, medium */                             \
    X(K1_CZ_TEKST, "IBMPlexSans-Regular.ttf", 15, 0)      /* the text */                                           \
    X(K1_CZ_TEKST_MOCNA, "IBMPlexSans-Medium.ttf", 15, 0) /* the text, medium */                                   \
    X(K1_CZ_TYTUL, "IBMPlexSerif-Regular.ttf", 24, 0)     /* titles */                                             \
    X(K1_CZ_ZEGAR, "IBMPlexSerif-Light.ttf", 64, 1)       /* the big clock and the Kalkulator: digits, ':' ' ' ',' '-' 'e' */

#define K1_CZ_NR(nazwa, plik, px, cyfry) nazwa,
enum k1_cz { K1_STYLE(K1_CZ_NR) K1_CZ_LICZBA };
#undef K1_CZ_NR

/* Every style at every scale: k1_czcionki[k1_skala_nr()][styl]. Programs draw text with k1_tekst (k1_rysuj.h), which
 * picks the set of the process's scale. */
extern const struct k1_czcionka k1_czcionki[K1_SKALE_LICZBA][K1_CZ_LICZBA];

/* The glyph for `kod`, or NULL. Binary search, no allocation. */
const struct k1_glif *k1_glif(const struct k1_czcionka *c, uint32_t kod);

#endif
