/* K1 — the spare characters (0.31.0, ADR 0123): pictures of the characters the fonts compiled into the programs do not have —
 * other alphabets, Chinese, Japanese and Korean, emoji. One file of the core, /rdzen/czcionki/znaki, made at build time by
 * narzedzia/znaki.c from IBM Plex, Noto Sans CJK and Noto Color Emoji. Nadzorca opens it, ekran hands it to every program with
 * a window of K1 (ZNAKI), and the program maps it read only: one copy for all, and only the pages it needs are read.
 *
 * Nothing in it is parsed as a font. The layout: the header; the tables of struct k1_znak, each sorted by `kod`; the pictures.
 * The file is under dm-verity, yet every offset is checked (k1_znaki_sprawdz and each look-up). */
#ifndef K1_ZNAKI_H
#define K1_ZNAKI_H

#include <stdint.h>

#include "k1_czcionka.h"
#include "k1_skala_auto.h"

#define K1_ZNAKI_ZNAK 0x315a4e4bu /* "KNZ1" */
#define K1_ZNAKI_EM 30            /* the size of the patterns, px */
#define K1_ZNAKI_STYLE K1_CZ_ZEGAR /* the styles with letters: all before the big digits */
#define K1_ZNAKI_MAKS (64u << 20) /* a file larger than this is not ours */

enum k1_znak_rodzaj {
    K1_ZN_DOKLADNY = 0, /* 8-bit coverage, made for one style at one scale (other alphabets of IBM Plex) */
    K1_ZN_WZOR = 1,     /* a pattern: 4-bit coverage at K1_ZNAKI_EM, the left pixel in the high half; drawn in any size */
    K1_ZN_KOLOR = 2,    /* a pattern in colour: premultiplied ARGB at K1_ZNAKI_EM (emoji) */
};

struct k1_znak {
    uint32_t kod;
    int8_t lewo, gora;  /* as in struct k1_glif */
    uint8_t szer, wys;
    uint16_t krok;      /* 1/64 px; of a pattern — at K1_ZNAKI_EM; 0: drawn over the character before it, or not at all */
    uint8_t rodzaj, zero;
    uint32_t dane;      /* bytes from the start of the file */
};
_Static_assert(sizeof(struct k1_znak) == 16, "struct k1_znak");

struct k1_znaki_tablica {
    uint32_t od, n; /* bytes from the start of the file (a multiple of 4), entries */
};
struct k1_znaki_nagl {
    uint32_t znak, rozmiar;
    struct k1_znaki_tablica dokladne[K1_SKALE_LICZBA][K1_ZNAKI_STYLE], wspolne;
};
_Static_assert(sizeof(struct k1_znaki_nagl) == 16 + 8 * K1_SKALE_LICZBA * K1_ZNAKI_STYLE, "struct k1_znaki_nagl");

#endif
