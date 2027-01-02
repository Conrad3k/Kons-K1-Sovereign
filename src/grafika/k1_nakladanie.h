/* K1 — one row of premultiplied ARGB laid over another ("over"), four pixels at a time (0.27.0, ADR 0099): the inside of
 * k1_skladaj and k1_naloz_sprite (k1_grafika.c), where the screen without the card's layers spends its time. SSE2, which
 * every 64-bit processor has. Every channel of every pixel exactly as the formula for one pixel below — the reference
 * pictures (testy/wzorce) and testy/host/test_nakladanie.c hold it to the bit. */
#ifndef K1_NAKLADANIE_H
#define K1_NAKLADANIE_H

#include <emmintrin.h>
#include <stdint.h>

/* One pixel: source + destination × (255 − alpha) / 255, rounded; the alpha too — a window behind it stays opaque. */
static inline uint32_t k1_naloz_piksel(uint32_t dp, uint32_t sp)
{
    uint32_t a = sp >> 24, ia = 255u - a;
    uint32_t r = ((sp >> 16) & 0xffu) + (((dp >> 16) & 0xffu) * ia + 127u) / 255u;
    uint32_t g = ((sp >> 8) & 0xffu) + (((dp >> 8) & 0xffu) * ia + 127u) / 255u;
    uint32_t b = (sp & 0xffu) + ((dp & 0xffu) * ia + 127u) / 255u;
    uint32_t al = a + ((dp >> 24) * ia + 127u) / 255u;
    return (al > 255u ? 255u : al) << 24 | ((r > 255u ? 255u : r) << 16) | ((g > 255u ? 255u : g) << 8) |
           (b > 255u ? 255u : b);
}

/* Two pixels in words of 16 bits: (d × (255 − alpha of s) + 127) / 255. x / 255 = (x × 0x8081) >> 23 for every x < 65536. */
static inline __m128i k1_naloz_reszta(__m128i d, __m128i s)
{
    __m128i a = _mm_shufflehi_epi16(_mm_shufflelo_epi16(s, 0xff), 0xff);
    __m128i x = _mm_add_epi16(_mm_mullo_epi16(d, _mm_sub_epi16(_mm_set1_epi16(255), a)), _mm_set1_epi16(127));
    return _mm_srli_epi16(_mm_mulhi_epu16(x, _mm_set1_epi16((short)0x8081)), 7);
}

/* n pixels of s over d. `lite`: what is written for the top byte of an opaque source pixel (0xff000000, or 0: k1_skladaj). */
static inline void k1_naloz_wiersz(uint32_t *d, const uint32_t *s, int64_t n, uint32_t lite)
{
    const __m128i rgb = _mm_set1_epi32(0xffffff), zero = _mm_setzero_si128(), pelna = _mm_set1_epi32(255),
                  gora = _mm_set1_epi32((int)lite);
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        __m128i sp = _mm_loadu_si128((const __m128i *)(const void *)(s + i)), dp, w, kryje;
        kryje = _mm_cmpeq_epi32(_mm_srli_epi32(sp, 24), pelna);
        if (_mm_movemask_epi8(kryje) == 0xffff) { /* the common ones first: all four opaque, all four empty */
            _mm_storeu_si128((__m128i *)(void *)(d + i), _mm_or_si128(_mm_and_si128(sp, rgb), gora));
            continue;
        }
        if (_mm_movemask_epi8(_mm_cmpeq_epi32(sp, zero)) == 0xffff)
            continue;
        dp = _mm_loadu_si128((const __m128i *)(const void *)(d + i));
        w = _mm_packus_epi16(k1_naloz_reszta(_mm_unpacklo_epi8(dp, zero), _mm_unpacklo_epi8(sp, zero)),
                             k1_naloz_reszta(_mm_unpackhi_epi8(dp, zero), _mm_unpackhi_epi8(sp, zero)));
        w = _mm_adds_epu8(sp, w);
        kryje = _mm_andnot_si128(rgb, kryje); /* the top bytes of the opaque ones */
        w = _mm_or_si128(_mm_andnot_si128(kryje, w), _mm_and_si128(kryje, gora));
        _mm_storeu_si128((__m128i *)(void *)(d + i), w);
    }
    for (; i < n; i++)
        d[i] = s[i] >> 24 == 255 ? (s[i] & 0xffffffu) | lite : k1_naloz_piksel(d[i], s[i]);
}

/* n pixels set to c (0.33.8). */
static inline void k1_ustaw_wiersz(uint32_t *d, uint32_t c, int64_t n)
{
    const __m128i w = _mm_set1_epi32((int)c);
    int64_t i = 0;
    for (; i + 4 <= n; i += 4)
        _mm_storeu_si128((__m128i *)(void *)(d + i), w);
    for (; i < n; i++)
        d[i] = c;
}

/* n pixels of one colour c over d: the inside of a panel, a selected row. */
static inline void k1_naloz_kolor(uint32_t *d, uint32_t c, int64_t n)
{
    const __m128i zero = _mm_setzero_si128(), sp = _mm_set1_epi32((int)c), s = _mm_unpacklo_epi8(sp, zero);
    int64_t i = 0;
    if (c >> 24 == 255) {
        k1_ustaw_wiersz(d, c, n);
        return;
    }
    for (; i + 4 <= n; i += 4) {
        __m128i dp = _mm_loadu_si128((const __m128i *)(const void *)(d + i));
        __m128i w = _mm_packus_epi16(k1_naloz_reszta(_mm_unpacklo_epi8(dp, zero), s), k1_naloz_reszta(_mm_unpackhi_epi8(dp, zero), s));
        _mm_storeu_si128((__m128i *)(void *)(d + i), _mm_adds_epu8(sp, w));
    }
    for (; i < n; i++)
        d[i] = k1_naloz_piksel(d[i], c);
}

/* n pixels of black with the opacities al[] over d: a soft shadow. */
static inline void k1_naloz_cien(uint32_t *d, const uint8_t *al, int64_t n)
{
    const __m128i zero = _mm_setzero_si128();
    int64_t i = 0;
    for (; i + 4 <= n; i += 4) {
        uint32_t cztery = (uint32_t)al[i] | (uint32_t)al[i + 1] << 8 | (uint32_t)al[i + 2] << 16 | (uint32_t)al[i + 3] << 24;
        __m128i sp, dp, w;
        if (cztery == 0)
            continue;
        sp = _mm_unpacklo_epi16(zero, _mm_unpacklo_epi8(zero, _mm_cvtsi32_si128((int)cztery)));
        dp = _mm_loadu_si128((const __m128i *)(const void *)(d + i));
        w = _mm_packus_epi16(k1_naloz_reszta(_mm_unpacklo_epi8(dp, zero), _mm_unpacklo_epi8(sp, zero)),
                             k1_naloz_reszta(_mm_unpackhi_epi8(dp, zero), _mm_unpackhi_epi8(sp, zero)));
        _mm_storeu_si128((__m128i *)(void *)(d + i), _mm_adds_epu8(sp, w));
    }
    for (; i < n; i++)
        d[i] = k1_naloz_piksel(d[i], (uint32_t)al[i] << 24);
}

#endif
