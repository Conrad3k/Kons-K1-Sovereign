/* K1 ekran — which of the card's modes ekran uses (0.25.12, the owner's wish of 2026-12-21): a size from the list of
 * resolutions and a refresh rate of that size. The rate is the largest one unless the user chose another in Ustawienia →
 * Ekran (K1_UST_ODSWIEZANIE) — a monitor's preferred mode is often a slower one. Pure functions over the modes the
 * kernel gave for the screen (host tests: testy/host/test_tryby.c). */
#ifndef K1_TRYBY_H
#define K1_TRYBY_H

#include <stdint.h>

#include <drm/drm.h>
#include <drm/drm_mode.h>

#include "k1_komunikat.h"

#define TRYBY_KARTY_MAKS 256
#define TRYBY_HZ_SPOKOJNE 48 /* slower rates (24–30 Hz, for films) only when the size has nothing faster */

struct tryby_karty {
    struct drm_mode_modeinfo t[TRYBY_KARTY_MAKS];
    uint8_t odrzucony[TRYBY_KARTY_MAKS]; /* the card refused to show it: as if it were not there */
    int n;
};

/* The refresh rates of the size szer × wys in whole Hz, the largest first, each once: how many (≤ K1_ODSW_MAKS). */
int tryby_odswiezania(const struct tryby_karty *k, int szer, int wys, int32_t hz[K1_ODSW_MAKS]);
/* The mode of the size at `hz` (0: the largest rate). A rate the size does not have: the nearest slower one, else its
 * slowest. Of the modes with the same rate: the preferred one, else the first. Its index, -1 when the size has none. */
int tryby_wybierz(const struct tryby_karty *k, int szer, int wys, int32_t hz);

#endif
