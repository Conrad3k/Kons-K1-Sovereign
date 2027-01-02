/* K1 ekran — the soft neutral shadow under a window (0.33.8: out of scena.c; cien.h). It is as dark as the distance from the
 * window's rounded edge (radius 14, 4 px inside it, 6 px lower) says. That distance depends on two whole numbers only — how
 * many columns past the straight part of a side, how many rows — so every value there is stands in one table: no square root for
 * every pixel of every frame of a window that moves (one shadow cost four times as much as the window). Four pixels at a time,
 * the picture the same to the bit: testy/host/test_cien.c has the distance as a formula. */
#include "cien.h"

#include <emmintrin.h>
#include <math.h>
#include <string.h>

#define PROMIEN 14
#define ROG (PROMIEN + 4)     /* a side's straight part begins so far from the window's corner */
#define GORA (ROG + 6)        /* …its top (the shadow lies 6 px lower) */
#define DOL (ROG - 5)
#define KOLUMNY (CIEN + ROG)  /* columns past the straight part, at most */
#define WIERSZE (CIEN + GORA)
#define WNETRZE 12            /* rows at the window's top and bottom where its round corners let the shadow through */

/* Opacity by [focus][rows past the straight part][KOLUMNY ± columns past it]. */
static uint8_t alfy[2][WIERSZE + 1][2 * KOLUMNY + 1];

static uint8_t alfa(int sila, int wiersz, int kolumna)
{
    float ox = kolumna > 0 ? (float)kolumna - 0.5f : 0, oy = wiersz > 0 ? (float)wiersz - 0.5f : 0;
    float d = sqrtf(ox * ox + oy * oy) - PROMIEN;
    int n = (int)(d * 8.0f); /* in steps of 1/8 px */
    if (wiersz == 0 && kolumna == 0)
        return 0; /* under the window */
    if (d < 0)
        return (uint8_t)sila;
    d = (float)n / 8.0f;
    return n >= CIEN * 8 + 64 ? 0 : (uint8_t)((float)sila * expf(-(d + 4) * (d + 4) / 200.0f));
}

static void tablica(void)
{
    static const int sily[2] = { 46, 70 };
    static int gotowa;
    if (gotowa)
        return;
    for (int m = 0; m < 2; m++)
        for (int w = 0; w <= WIERSZE; w++)
            for (int k = 0; k <= KOLUMNY; k++)
                alfy[m][w][KOLUMNY - k] = alfy[m][w][KOLUMNY + k] = alfa(sily[m], w, k);
    gotowa = 1;
}

/* x × (255 − a) / 255 for x, a in 0..255 (exact for these ranges); in SSE2 for eight of them. */
static inline uint32_t mnoz(uint32_t x, uint32_t a)
{
    uint32_t t = x * (255 - a) + 128;
    return (t + (t >> 8)) >> 8;
}

static inline __m128i mnoz8(__m128i x, __m128i a)
{
    __m128i t = _mm_add_epi16(_mm_mullo_epi16(x, _mm_sub_epi16(_mm_set1_epi16(255), a)), _mm_set1_epi16(128));
    return _mm_srli_epi16(_mm_add_epi16(t, _mm_srli_epi16(t, 8)), 8);
}

static inline uint32_t piksel(uint32_t px, uint32_t a)
{
    return a == 0 ? px : mnoz((px >> 16) & 0xff, a) << 16 | mnoz((px >> 8) & 0xff, a) << 8 | mnoz(px & 0xff, a);
}

/* `n` pixels darkened, pixel i by al[i]. */
static void sciemnij(uint32_t *d, const uint8_t *al, int32_t n)
{
    const __m128i zero = _mm_setzero_si128(), rgb = _mm_set1_epi32(0xffffff);
    int32_t i = 0;
    for (; i + 4 <= n; i += 4) {
        uint32_t cztery;
        __m128i a, p, w, bez;
        memcpy(&cztery, al + i, sizeof cztery);
        if (cztery == 0)
            continue;
        a = _mm_cvtsi32_si128((int)cztery);
        a = _mm_unpacklo_epi8(a, a);
        a = _mm_unpacklo_epi16(a, a); /* each opacity in all four bytes of its pixel */
        p = _mm_loadu_si128((const __m128i *)(const void *)(d + i));
        w = _mm_packus_epi16(mnoz8(_mm_unpacklo_epi8(p, zero), _mm_unpacklo_epi8(a, zero)),
                             mnoz8(_mm_unpackhi_epi8(p, zero), _mm_unpackhi_epi8(a, zero)));
        bez = _mm_or_si128(_mm_cmpeq_epi32(a, zero), rgb); /* a pixel without shadow keeps its top byte too */
        _mm_storeu_si128((__m128i *)(void *)(d + i), _mm_and_si128(w, bez));
    }
    for (; i < n; i++)
        d[i] = piksel(d[i], al[i]);
}

/* `n` pixels darkened by the same a. */
static void sciemnij_rowno(uint32_t *d, uint32_t a, int32_t n)
{
    const __m128i zero = _mm_setzero_si128(), rgb = _mm_set1_epi32(0xffffff), a8 = _mm_set1_epi16((short)a);
    int32_t i = 0;
    for (; a != 0 && i + 4 <= n; i += 4) {
        __m128i p = _mm_loadu_si128((const __m128i *)(const void *)(d + i));
        __m128i w = _mm_packus_epi16(mnoz8(_mm_unpacklo_epi8(p, zero), a8), mnoz8(_mm_unpackhi_epi8(p, zero), a8));
        _mm_storeu_si128((__m128i *)(void *)(d + i), _mm_and_si128(w, rgb));
    }
    for (; a != 0 && i < n; i++)
        d[i] = piksel(d[i], a);
}

static inline int32_t wieksza(int32_t a, int32_t b) { return a > b ? a : b; }
static inline int32_t mniejsza(int32_t a, int32_t b) { return a < b ? a : b; }

/* A row of a window narrower than its two corners: the larger of the two distances, one pixel at a time. */
static void waski(uint32_t *wiersz, const uint8_t *t, const struct prost *o, int zakryty, int32_t x0, int32_t x1)
{
    for (int32_t i = x0; i < x1; i++) {
        int32_t k = wieksza(0, wieksza(o->x - i + ROG, i - o->x - o->w + ROG + 1));
        if (!zakryty || i < o->x || i >= o->x + o->w)
            sciemnij(wiersz + i, &t[KOLUMNY + k], 1);
    }
}

void cien_okna(uint32_t *px, size_t krok, const struct prost *o, int mocny, const struct prost *k)
{
    int32_t x0 = wieksza(o->x - CIEN, k->x), x1 = mniejsza(o->x + o->w + CIEN, k->x + k->w);
    int32_t y0 = wieksza(o->y - CIEN, k->y), y1 = mniejsza(o->y + o->h + CIEN, k->y + k->h);
    tablica();
    for (int32_t j = y0; j < y1 && x0 < x1; j++) {
        uint32_t *wiersz = px + (size_t)j * krok;
        const uint8_t *t = alfy[mocny != 0][wieksza(0, wieksza(o->y - j + GORA, j - o->y - o->h + DOL))];
        int zakryty = j >= o->y + WNETRZE && j < o->y + o->h - WNETRZE;
        int32_t rog = zakryty ? 0 : ROG;
        int32_t l = mniejsza(x1, o->x + rog), p = wieksza(x0, o->x + o->w - rog); /* the corners' columns: to l, from p */
        if (o->w < 2 * ROG) {
            waski(wiersz, t, o, zakryty, x0, x1);
            continue;
        }
        if (x0 < l)
            sciemnij(wiersz + x0, t + (x0 - (o->x - CIEN)), l - x0);
        if (!zakryty)
            sciemnij_rowno(wiersz + wieksza(x0, l), t[KOLUMNY], mniejsza(x1, p) - wieksza(x0, l));
        if (p < x1)
            sciemnij(wiersz + p, t + KOLUMNY + ROG + 1 + (p - o->x - o->w), x1 - p);
    }
}
