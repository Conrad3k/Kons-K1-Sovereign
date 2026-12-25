/* K1 ekran — scrolling that runs on after two fingers let go (0.30.0, ADR 0115; gladzik.c). Pure: the time comes from the
 * caller, tested on the host (testy/host/test_rozped.c). The speed falls to 1/e in ROZPED_TAU, so the way left is always
 * the speed × ROZPED_TAU — the same feeling for a slow and a fast flick. */
#ifndef K1_ROZPED_H
#define K1_ROZPED_H

#include <stdint.h>

#define ROZPED_TAU 0.35f    /* s */
#define ROZPED_KONIEC 45.0f /* 1/K1_PRZEWIN_ZABEK of a notch a second: slower is standing still */
#define ROZPED_DT 0.05f     /* s: the longest step — after a pause of ekran no leap */

struct rozped {
    int trwa;
    float vx, vy, rx, ry; /* the speed, 1/K1_PRZEWIN_ZABEK of a notch a second; what is less than one unit yet */
};

void rozped_start(struct rozped *r, int32_t vx, int32_t vy);
/* dt seconds later: how far to scroll, at most ±K1_PRZEWIN_MAKS each way; r->trwa 0 after the last step. */
void rozped_krok(struct rozped *r, float dt, int32_t *dx, int32_t *dy);

#endif
