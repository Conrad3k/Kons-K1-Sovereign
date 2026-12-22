/* K1 — SHA-256 (FIPS 180-4), see k1_sha256.h. Tested against the FIPS vectors (testy/host/test_sha256.c). Two ways to do
 * a block, the same digest: the processor's own instructions (SHA-NI: AMD since Zen, Intel since Ice Lake) and plain C —
 * the layer of an application from the Sklep is hashed at every read (strefa/drzewo.c), a package when it comes. */
#include "k1_sha256.h"

#include <cpuid.h>
#include <immintrin.h>
#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
    0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
    0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

static uint32_t ror(uint32_t x, int n)
{
    return x >> n | x << (32 - n);
}

/* One round with the names of the eight words turned instead of the words moved. */
#define RUNDA(a, b, c, d, e, f, g, h, i)                                                                    \
    t = h + (ror(e, 6) ^ ror(e, 11) ^ ror(e, 25)) + (g ^ (e & (f ^ g))) + K[i] + w[i];                      \
    d += t;                                                                                                 \
    h = t + (ror(a, 2) ^ ror(a, 13) ^ ror(a, 22)) + ((a & b) | (c & (a | b)));

static void bloki_c(uint32_t s[8], const uint8_t *p, size_t n)
{
    for (; n > 0; n--, p += 64) {
        uint32_t w[64], t, a = s[0], b = s[1], c = s[2], d = s[3], e = s[4], f = s[5], g = s[6], h = s[7];
        memcpy(w, p, 64);
        for (int i = 0; i < 16; i++)
            w[i] = __builtin_bswap32(w[i]);
        for (int i = 16; i < 64; i++)
            w[i] = (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10) + w[i - 7] +
                   (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 16];
        for (int i = 0; i < 64; i += 8) {
            RUNDA(a, b, c, d, e, f, g, h, i)
            RUNDA(h, a, b, c, d, e, f, g, i + 1)
            RUNDA(g, h, a, b, c, d, e, f, i + 2)
            RUNDA(f, g, h, a, b, c, d, e, i + 3)
            RUNDA(e, f, g, h, a, b, c, d, i + 4)
            RUNDA(d, e, f, g, h, a, b, c, i + 5)
            RUNDA(c, d, e, f, g, h, a, b, i + 6)
            RUNDA(b, c, d, e, f, g, h, a, i + 7)
        }
        s[0] += a, s[1] += b, s[2] += c, s[3] += d, s[4] += e, s[5] += f, s[6] += g, s[7] += h;
    }
}

/* Intel SDM, SHA256RNDS2: the state as (A, B, E, F) and (C, D, G, H), four rounds at a time; m[] — the last 16 words. */
__attribute__((target("sha,sse4.1"))) static void bloki_ni(uint32_t s[8], const uint8_t *p, size_t n)
{
    const __m128i odwroc = _mm_set_epi64x(0x0c0d0e0f08090a0bll, 0x0405060700010203ll);
    __m128i t = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i *)(const void *)s), 0xb1);        /* C D A B */
    __m128i cdgh = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i *)(const void *)(s + 4)), 0x1b); /* E F G H */
    __m128i abef = _mm_alignr_epi8(t, cdgh, 8);
    cdgh = _mm_blend_epi16(cdgh, t, 0xf0);
    for (; n > 0; n--, p += 64) {
        const __m128i abef0 = abef, cdgh0 = cdgh;
        __m128i m[4];
        for (int i = 0; i < 16; i++) {
            __m128i x;
            if (i < 4) {
                x = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *)(const void *)(p + 16 * i)), odwroc);
            } else { /* w[t] out of w[t-16], w[t-15], w[t-7], w[t-2] */
                x = _mm_sha256msg1_epu32(m[i % 4], m[(i + 1) % 4]);
                x = _mm_add_epi32(x, _mm_alignr_epi8(m[(i + 3) % 4], m[(i + 2) % 4], 4));
                x = _mm_sha256msg2_epu32(x, m[(i + 3) % 4]);
            }
            m[i % 4] = x;
            x = _mm_add_epi32(x, _mm_loadu_si128((const __m128i *)(const void *)(K + 4 * i)));
            cdgh = _mm_sha256rnds2_epu32(cdgh, abef, x);
            abef = _mm_sha256rnds2_epu32(abef, cdgh, _mm_shuffle_epi32(x, 0x0e));
        }
        abef = _mm_add_epi32(abef, abef0), cdgh = _mm_add_epi32(cdgh, cdgh0);
    }
    t = _mm_shuffle_epi32(abef, 0x1b);      /* F E B A */
    cdgh = _mm_shuffle_epi32(cdgh, 0xb1);   /* D C H G */
    _mm_storeu_si128((__m128i *)(void *)s, _mm_blend_epi16(t, cdgh, 0xf0));
    _mm_storeu_si128((__m128i *)(void *)(s + 4), _mm_alignr_epi8(cdgh, t, 8));
}

static int bez_ni; /* the test: plain C also on a processor with the instructions */

/* CPUID 7: EBX bit 29 (SHA); 1: ECX bit 19 (SSE4.1; SSSE3 comes with it). Asked once. */
static int ma_ni(void)
{
    static int wynik; /* 0: not asked yet, 1: no, 2: yes (written the same by every thread) */
    int w = __atomic_load_n(&wynik, __ATOMIC_RELAXED);
    if (w == 0) {
        unsigned a = 0, b = 0, c = 0, d = 0, c1 = 0;
        w = __get_cpuid(1, &a, &b, &c1, &d) && (c1 & bit_SSE4_1) && __get_cpuid_count(7, 0, &a, &b, &c, &d) &&
                    (b & (1u << 29))
                ? 2
                : 1;
        __atomic_store_n(&wynik, w, __ATOMIC_RELAXED);
    }
    return w == 2 && !bez_ni;
}

int k1_sha256_wariant(int zwykly)
{
    bez_ni = zwykly;
    return ma_ni();
}

static void bloki(struct k1_sha256 *c, const uint8_t *p, size_t n)
{
    if (ma_ni())
        bloki_ni(c->h, p, n);
    else
        bloki_c(c->h, p, n);
}

void k1_sha256_init(struct k1_sha256 *c)
{
    static const uint32_t h0[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(c->h, h0, sizeof h0);
    c->dl = 0;
    c->n = 0;
}

void k1_sha256_dodaj(struct k1_sha256 *c, const void *dane, size_t n)
{
    const uint8_t *p = dane;
    c->dl += n;
    if (n == 0)
        return;
    if (c->n > 0) { /* first the block begun before */
        size_t ile = 64 - c->n < n ? 64 - c->n : n;
        memcpy(c->blok + c->n, p, ile);
        c->n += ile, p += ile, n -= ile;
        if (c->n < 64)
            return;
        bloki(c, c->blok, 1);
        c->n = 0;
    }
    if (n >= 64)
        bloki(c, p, n / 64); /* whole blocks where they lie */
    c->n = n % 64;
    memcpy(c->blok, p + (n - c->n), c->n);
}

void k1_sha256_koniec(struct k1_sha256 *c, uint8_t out[32])
{
    uint64_t bity = c->dl * 8;
    int i;
    c->blok[c->n++] = 0x80;
    if (c->n > 56) {
        memset(c->blok + c->n, 0, 64 - c->n);
        bloki(c, c->blok, 1);
        c->n = 0;
    }
    memset(c->blok + c->n, 0, 56 - c->n);
    for (i = 0; i < 8; i++)
        c->blok[56 + i] = (uint8_t)(bity >> (56 - 8 * i));
    bloki(c, c->blok, 1);
    for (i = 0; i < 32; i++)
        out[i] = (uint8_t)(c->h[i / 4] >> (24 - 8 * (i % 4)));
}
