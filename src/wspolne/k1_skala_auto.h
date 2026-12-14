/* K1 — the automatic interface scale (ADR 0089 point 3): from the screen's size in millimetres (EDID, mm_width and
 * mm_height of a DRM connector) and its resolution. A pure function (host test: test_skala_auto); ekran uses it for
 * its screen, nadzorca's report for every connected one.
 *
 * Density = pixels per inch across; 100 % = 100 ppi (IdeaPad 110). The raw scale is the square root of density / 100:
 * the interface grows, but only by half of the difference in density (on a log scale) — a higher resolution still
 * gives a smaller interface and more room. The nearest step of 100 / 125 / 150 % (never 75 % nor more than 150 %), one
 * step lower while the screen in interface px would be smaller than 1280 × 720. Without a credible size (0, more than
 * 2 m, proportions that disagree with the resolution — projectors, some virtual machines) the height stands in for the
 * density: the raw scale is the square root of height / 768. */
#ifndef K1_SKALA_AUTO_H
#define K1_SKALA_AUTO_H

#include <stdint.h>

/* The scales, one row each: index, percent. Every font style is baked at each of them (narzedzia/czcionki.c). */
#define K1_SKALE(X) X(K1_SKALA_75, 75) X(K1_SKALA_100, 100) X(K1_SKALA_125, 125) X(K1_SKALA_150, 150)

#define K1_SKALA_NR(nr, procent) nr,
enum k1_skala_nr { K1_SKALE(K1_SKALA_NR) K1_SKALE_LICZBA };
#undef K1_SKALA_NR

/* Whether `procent` is one of K1_SKALE — in src/wspolne, so the message checks need no drawing code. */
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

/* The screen in interface px is never smaller than this at the automatic scale. */
#define K1_SKALA_AUTO_MIN_SZER 1280
#define K1_SKALA_AUTO_MIN_WYS 720

/* The automatic scale in percent (100, 125 or 150) for a screen of szer × wys px and mm_szer × mm_wys mm. `*ppi` (may
 * be NULL): its density rounded, or 0 when the size was not credible. */
int k1_skala_auto(uint32_t szer, uint32_t wys, uint32_t mm_szer, uint32_t mm_wys, uint32_t *ppi);

#endif
