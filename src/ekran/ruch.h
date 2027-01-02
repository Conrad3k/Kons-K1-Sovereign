/* K1 ekran — a strength that moves in time (0.30.0: shared by kurtyna.c and animacje.c). Part of ekran. */
#ifndef K1_RUCH_H
#define K1_RUCH_H

#include <emmintrin.h>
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

/* (x * a + y * b) / 256 in every channel of four pixels (a + b at most 256) */
static inline __m128i ruch_cztery(__m128i x, __m128i a, __m128i y, __m128i b)
{
    const __m128i zero = _mm_setzero_si128();
    __m128i l = _mm_add_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(x, zero), a), _mm_mullo_epi16(_mm_unpacklo_epi8(y, zero), b));
    __m128i h = _mm_add_epi16(_mm_mullo_epi16(_mm_unpackhi_epi8(x, zero), a), _mm_mullo_epi16(_mm_unpackhi_epi8(y, zero), b));
    return _mm_packus_epi16(_mm_srli_epi16(l, 8), _mm_srli_epi16(h, 8));
}

/* d + (z - d) * a / 256 in n pixels (a 0..PELNA); 0.33.8: four at a time */
static inline void ruch_przenik(uint32_t *d, const uint32_t *z, int32_t n, uint32_t a)
{
    uint32_t b = PELNA - a;
    const __m128i a8 = _mm_set1_epi16((short)a), b8 = _mm_set1_epi16((short)b);
    int32_t i = 0;
    for (; i + 4 <= n; i += 4)
        _mm_storeu_si128((__m128i *)(void *)(d + i), ruch_cztery(_mm_loadu_si128((const __m128i *)(const void *)(d + i)), b8,
                                                                 _mm_loadu_si128((const __m128i *)(const void *)(z + i)), a8));
    for (; i < n; i++)
        d[i] = ((((d[i] & 0xff00ffu) * b + (z[i] & 0xff00ffu) * a) >> 8) & 0xff00ffu) |
               ((((d[i] >> 8) & 0xff00ffu) * b + ((z[i] >> 8) & 0xff00ffu) * a) & 0xff00ff00u);
}

/* d = z * a / 256 in n pixels (a 0..PELNA; d may be z) */
static inline void ruch_oslab(uint32_t *d, const uint32_t *z, int32_t n, uint32_t a)
{
    const __m128i a8 = _mm_set1_epi16((short)a), zero = _mm_setzero_si128();
    int32_t i = 0;
    for (; i + 4 <= n; i += 4)
        _mm_storeu_si128((__m128i *)(void *)(d + i),
                         ruch_cztery(_mm_loadu_si128((const __m128i *)(const void *)(z + i)), a8, zero, zero));
    for (; i < n; i++)
        d[i] = ((((z[i] & 0xff00ffu) * a) >> 8) & 0xff00ffu) | ((((z[i] >> 8) & 0xff00ffu) * a) & 0xff00ff00u);
}

#endif
