/* K1 strefa — does a session with fast graphics still draw with the processor (0.25.1)? A pure rule over the zone
 * compositor's "pomiar" (buffers of the card and of memory shown in 10 s, cursors not counted) and the VMM's numbers
 * of the guest's card contexts: rysowanie.c, test_rysowanie. */
#ifndef K1_STREFA_RYSOWANIE_H
#define K1_STREFA_RYSOWANIE_H

#include <stdint.h>

#define RYSOWANIE_PAMIECI_MIN 20u /* buffers of memory in one measurement: fewer is a still page, not drawing */
#define RYSOWANIE_CICHO_MIN 5u    /* fewer total buffers than this is idle and does not reset pod_rzad */
#define RYSOWANIE_RAZ_ZA_RAZEM 2u /* measurements in a row before it counts (one can be a menu or a dialog) */

struct rysowanie {
    uint32_t pod_rzad;         /* measurements that drew with the processor (quiet windows keep the count) */
    uint32_t poprz_zgloszenia; /* cumulative draw submissions at the previous measurement */
    int zgloszone;             /* the reason was given (once in the zone's life) */
};

/* What the VMM knows of its card when the measurement comes. */
struct rysowanie_karta {
    int most;            /* the device offers 3D (the broker said the card can) */
    int padl;            /* the broker ended */
    uint32_t zywe;       /* the guest's card contexts now */
    uint32_t utworzone;  /* ... and since the start */
    uint32_t zgloszenia; /* cumulative draw submissions (not video) done by the broker */
};

/* One measurement: 0 (nothing to say, now or ever again), or the reason K1_STREFA_PROC_* (k1_komunikat.h) — once. */
int rysowanie_ocen(struct rysowanie *r, uint32_t karty, uint32_t pamieci, const struct rysowanie_karta *k);

#endif
