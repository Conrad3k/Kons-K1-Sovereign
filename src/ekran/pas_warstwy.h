/* K1 ekran — the band of the layer (0.25.0; pas_warstwy.c, warstwa.c). The overlay plane shows whole rows of a zone
 * window's buffer: when something above covers part of the picture — the bottom panel's margin over a maximized window,
 * a menu — the rows nothing touches go on the layer and only the others are composed by the processor. */
#ifndef K1_PAS_WARSTWY_H
#define K1_PAS_WARSTWY_H

#include "prost.h"

#define PAS_NAD_MAKS 64 /* the most rectangles above a picture (more: no band) */

struct pas_warstwy {
    int32_t od, wys; /* rows od .. od + wys - 1 of the picture (the picture's own coordinates) */
};

/* The band of picture `obraz` (screen coordinates) on a screen ekran_w × ekran_h under the n rectangles `nad`: the
 * longest run of whole rows that no rectangle touches and that lies on the screen; of two as long, the upper. 0 and
 * *pas when the band holds at least half of the picture's rows; -1 when it does not, when n is out of
 * 0..PAS_NAD_MAKS, or when the picture leaves the screen sideways (the plane shows whole rows only). */
int pas_warstwy(const struct prost *obraz, const struct prost *nad, int n, int32_t ekran_w, int32_t ekran_h,
                struct pas_warstwy *pas);

/* The parts of rectangle r outside the rows y .. y + wys - 1 (screen coordinates): the part above and the part below,
 * each only when not empty. Returns how many (0..2) went to cz. */
int pas_poza(const struct prost *r, int32_t y, int32_t wys, struct prost cz[2]);

#endif
