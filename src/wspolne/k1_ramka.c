/* K1 — the colour of a zone window's title bar (0.20.0, ADR 0086; k1_ramka.h). Pure: no state, no I/O. */
#include <math.h>

#include "k1_ramka.h"

static uint32_t kubelek(uint32_t c) /* 4 bits a channel */
{
    return (c >> 12 & 0xf00u) | (c >> 8 & 0xf0u) | (c >> 4 & 0xfu);
}

uint32_t k1_ramka_kolor(const uint32_t *px, unsigned n)
{
    unsigned najw = 0, wygrany = 0;
    uint32_t suma[3] = { 0, 0, 0 };
    if (n == 0)
        return 0;
    if (n > K1_RAMKA_PROBKI)
        n = K1_RAMKA_PROBKI;
    for (unsigned i = 0; i < n; i++) { /* at most 64 × 64 comparisons: no table of 4096 buckets */
        unsigned ile = 0;
        for (unsigned j = 0; j < n; j++)
            ile += kubelek(px[j]) == kubelek(px[i]);
        if (ile > najw)
            najw = ile, wygrany = i;
    }
    for (unsigned j = 0; j < n; j++)
        if (kubelek(px[j]) == kubelek(px[wygrany]))
            suma[0] += px[j] >> 16 & 255u, suma[1] += px[j] >> 8 & 255u, suma[2] += px[j] & 255u;
    return (suma[0] + najw / 2) / najw << 16 | (suma[1] + najw / 2) / najw << 8 | (suma[2] + najw / 2) / najw;
}

int k1_ramka_rozne(uint32_t a, uint32_t b)
{
    for (int k = 0; k < 24; k += 8) {
        int d = (int)(a >> k & 255u) - (int)(b >> k & 255u);
        if (d > K1_RAMKA_PROG || d < -K1_RAMKA_PROG)
            return 1;
    }
    return 0;
}

uint32_t k1_ramka_przejscie(uint32_t od, uint32_t cel, unsigned t)
{
    uint32_t w = 0, s;
    if (t >= 1000)
        return cel & 0xffffffu;
    s = t * t * (3000u - 2u * t) / 1000000u; /* smoothstep: 3t² − 2t³, in thousandths */
    for (int k = 0; k < 24; k += 8) {
        uint32_t a = od >> k & 255u, b = cel >> k & 255u;
        w |= (a * (1000u - s) + b * s + 500u) / 1000u << k;
    }
    return w;
}

/* sRGB → linear light (WCAG 2). */
static float liniowo(uint32_t c)
{
    float x = (float)c / 255.0f;
    return x <= 0.03928f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f);
}

int k1_ramka_jasna(uint32_t kolor)
{
    float y = 0.2126f * liniowo(kolor >> 16 & 255u) + 0.7152f * liniowo(kolor >> 8 & 255u) +
              0.0722f * liniowo(kolor & 255u);
    /* where black and white text have the same contrast: (L + 0.05)² = 1.05 · 0.05 → L ≈ 0.179 — above it dark text
     * reads better, below it light text */
    return y >= 0.179f;
}
