/* K1 — the interface scale (ADR 0089).
 *
 * Two units: the screen pixel (a pixel of the card) and the interface pixel (the unit of every layout constant of K1:
 * the 36 px buttons, the 32 px top bar, the 4 px grid). A process has one scale, in percent; the drawing functions of
 * przybornik take interface px and draw screen px. At 100 % the two are equal and nothing is converted (the reference
 * screenshots stay the same pixel for pixel). The steps are 25 % apart: the 4 px grid lands on whole screen pixels
 * (3, 4, 5, 6) and there are four font sets, no more.
 *
 * No includes but <stdint.h>: narzedzia/czcionki.c (host, build time) reads the table of the scales from here. */
#ifndef K1_SKALA_H
#define K1_SKALA_H

#include <stdint.h>

/* The scales, one row each: index, percent. Every font style is baked at each of them (narzedzia/czcionki.c). */
#define K1_SKALE(X) X(K1_SKALA_75, 75) X(K1_SKALA_100, 100) X(K1_SKALA_125, 125) X(K1_SKALA_150, 150)

#define K1_SKALA_NR(nr, procent) nr,
enum k1_skala_nr { K1_SKALE(K1_SKALA_NR) K1_SKALE_LICZBA };
#undef K1_SKALA_NR

/* Whether `procent` is one of K1_SKALE — in the header, so the message checks (src/wspolne) need no drawing code. */
#define K1_SKALA_JEST(nr, procent) || p == (procent)
static inline int k1_skala_jest(int32_t p) { return 0 K1_SKALE(K1_SKALA_JEST); }
#undef K1_SKALA_JEST

/* 0.21.0 step 8 (ADR 0089): a scale above 100 % fits a screen of szer × wys screen px only while the screen in interface
 * px stays at least K1_SKALA_MIN_SZER × K1_SKALA_MIN_WYS (K1's windows and panels fit); 100 % and 75 % always fit.
 * ekran keeps a choice that does not fit at the largest step that does; Ustawienia mutes the others. */
#define K1_SKALA_MIN_SZER 1024
#define K1_SKALA_MIN_WYS 640
static inline int k1_skala_miesci(int32_t szer, int32_t wys, int32_t procent)
{
    return procent <= 100 || ((int64_t)szer * 100 >= (int64_t)K1_SKALA_MIN_SZER * procent &&
                              (int64_t)wys * 100 >= (int64_t)K1_SKALA_MIN_WYS * procent);
}

/* Sets the scale of this process: one of K1_SKALE; anything else is refused (-1, the scale stays). */
int k1_skala_ustaw(int procent);
/* The scale of this process in percent: 100 until set. */
int k1_skala(void);
/* Its row in K1_SKALE (which font set). */
enum k1_skala_nr k1_skala_nr(void);
/* The row of `procent` in K1_SKALE, or -1. */
int k1_skala_nr_z(int procent);

/* Interface px → screen px: an edge, round(v · s) — the edges of neighbouring rectangles meet without a gap. */
int32_t k1_na_ekran(int32_t v);
/* Interface px → screen px, exactly: v · s (a position or a length that is not an edge: a centre, a radius). */
float k1_na_ekran_f(float v);
/* Screen px → interface px, a length: the shortest interface length that covers v screen px when drawn (the screen's
 * size, the width of a text drawn on the screen). At 100 %… 150 % the exact inverse of k1_na_ekran where there is one. */
int32_t k1_na_interfejs(int32_t v);
/* Screen px → interface px, a position: the interface pixel drawn over screen pixel v (a pointer). Always inside a
 * surface of interface width w for 0 <= v < k1_na_ekran(w), and exactly what the drawing functions put there. */
int32_t k1_punkt_interfejsu(int32_t v);
/* The same two at another scale `procent` (one of K1_SKALE) than this process's: ekran, whose own drawing stays at
 * 100 % outside its elements (src/ekran/skala.c), and a zone's VMM, which counts in screen px (0.21.0 step 6). */
int32_t k1_na_ekran_w(int32_t v, int procent);
int32_t k1_na_interfejs_w(int32_t v, int procent);

#endif
