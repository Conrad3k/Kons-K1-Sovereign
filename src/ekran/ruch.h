/* K1 ekran — a strength that moves in time (0.30.0: shared by kurtyna.c and animacje.c). Part of ekran. */
#ifndef K1_RUCH_H
#define K1_RUCH_H

#include <stdint.h>

#include "k1_teraz.h"

#define PELNA 256 /* the full strength */

struct ruch {
    int od, cel;
    double t0, czas; /* czas 0: it stands at `cel` */
};

/* Its strength at time t: quick at first, then it settles. */
static inline int ruch_w(const struct ruch *r, double t)
{
    double u = r->czas > 0 ? (t - r->t0) / r->czas : 1;
    if (u >= 1)
        return r->cel;
    u = u < 0 ? 1 : 1 - u;
    return r->cel - (int)((double)(r->cel - r->od) * u * u * u);
}

/* d + (z - d) * a / 256 in n pixels (a 0..PELNA) */
static inline void ruch_przenik(uint32_t *d, const uint32_t *z, int32_t n, uint32_t a)
{
    uint32_t b = PELNA - a;
    for (int32_t i = 0; i < n; i++)
        d[i] = ((((d[i] & 0xff00ffu) * b + (z[i] & 0xff00ffu) * a) >> 8) & 0xff00ffu) |
               ((((d[i] >> 8) & 0xff00ffu) * b + ((z[i] >> 8) & 0xff00ffu) * a) & 0xff00ff00u);
}

#endif
