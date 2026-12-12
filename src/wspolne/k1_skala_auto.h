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

/* The screen in interface px is never smaller than this at the automatic scale. */
#define K1_SKALA_AUTO_MIN_SZER 1280
#define K1_SKALA_AUTO_MIN_WYS 720

/* The automatic scale in percent (100, 125 or 150) for a screen of szer × wys px and mm_szer × mm_wys mm. `*ppi` (may
 * be NULL): its density rounded, or 0 when the size was not credible. */
int k1_skala_auto(uint32_t szer, uint32_t wys, uint32_t mm_szer, uint32_t mm_wys, uint32_t *ppi);

#endif
