/* K1 — the vault's cipher, fast (szyfr.h). ChaCha20 (RFC 8439, with the 64-bit counter and nonce of the original, as
 * Monocypher's crypto_chacha20_djb) many blocks at a time: each vector holds one word of the state of 4 (SSE2) or 8 (AVX2)
 * blocks. Poly1305 (RFC 8439) in three limbs of 44, 44 and 42 bits. */
#include "szyfr.h"

#include <string.h>

#include "monocypher.h"

typedef uint32_t v4 __attribute__((vector_size(16)));
typedef uint32_t v8 __attribute__((vector_size(32)));
typedef uint8_t b32 __attribute__((vector_size(32)));

static int tylko_sse2;

static int avx2(void)
{
    return !tylko_sse2 && __builtin_cpu_supports("avx2");
}

void szyfr_wariant(int wariant)
{
    tylko_sse2 = wariant != 0;
}

const char *szyfr_nazwa(void)
{
    return avx2() ? "AVX2" : "SSE2";
}

/* --- ChaCha20 --- */

static uint32_t c32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, 4); /* x86-64: little-endian, as the cipher wants it */
    return v;
}

/* The state of block 0: constants, key, counter, nonce. */
static void stan(uint32_t s[16], const uint8_t klucz[32], const uint8_t nonce[8], uint64_t licznik)
{
    static const uint8_t stale[16] = { 'e', 'x', 'p', 'a', 'n', 'd', ' ', '3', '2', '-', 'b', 'y', 't', 'e', ' ', 'k' };
    for (int i = 0; i < 4; i++)
        s[i] = c32(stale + 4 * i);
    for (int i = 0; i < 8; i++)
        s[4 + i] = c32(klucz + 4 * i);
    s[12] = (uint32_t)licznik, s[13] = (uint32_t)(licznik >> 32);
    s[14] = c32(nonce), s[15] = c32(nonce + 4);
}

#define OBROT(v, n) (((v) << (n)) | ((v) >> (32 - (n))))
#define CWIARTKA(a, b, c, d, O16, O8)  \
    a += b, d ^= a, d = O16(d);        \
    c += d, b ^= c, b = OBROT(b, 12);  \
    a += b, d ^= a, d = O8(d);         \
    c += d, b ^= c, b = OBROT(b, 7);
#define DWIE_RUNDY(x, O16, O8)                      \
    CWIARTKA(x[0], x[4], x[8], x[12], O16, O8)      \
    CWIARTKA(x[1], x[5], x[9], x[13], O16, O8)      \
    CWIARTKA(x[2], x[6], x[10], x[14], O16, O8)     \
    CWIARTKA(x[3], x[7], x[11], x[15], O16, O8)     \
    CWIARTKA(x[0], x[5], x[10], x[15], O16, O8)     \
    CWIARTKA(x[1], x[6], x[11], x[12], O16, O8)     \
    CWIARTKA(x[2], x[7], x[8], x[13], O16, O8)      \
    CWIARTKA(x[3], x[4], x[9], x[14], O16, O8)

#define SSE_16(v) OBROT(v, 16)
#define SSE_8(v) OBROT(v, 8)

/* Four words of one block out of four vectors (rows: the blocks), and into the text. */
static void przeplec4(uint8_t *cel, const uint8_t *src, v4 a, v4 b, v4 c, v4 d)
{
    v4 ab0 = __builtin_shufflevector(a, b, 0, 4, 1, 5), ab1 = __builtin_shufflevector(a, b, 2, 6, 3, 7);
    v4 cd0 = __builtin_shufflevector(c, d, 0, 4, 1, 5), cd1 = __builtin_shufflevector(c, d, 2, 6, 3, 7);
    v4 r[4] = { __builtin_shufflevector(ab0, cd0, 0, 1, 4, 5), __builtin_shufflevector(ab0, cd0, 2, 3, 6, 7),
                __builtin_shufflevector(ab1, cd1, 0, 1, 4, 5), __builtin_shufflevector(ab1, cd1, 2, 3, 6, 7) };
    for (int i = 0; i < 4; i++) {
        v4 t;
        memcpy(&t, src + 64 * i, 16);
        t ^= r[i];
        memcpy(cel + 64 * i, &t, 16);
    }
}

/* 4 blocks (256 bytes) of the key stream over src into cel; the counter in s goes on. */
static void bloki4(uint8_t *cel, const uint8_t *src, uint32_t s[16])
{
    v4 x[16], y[16];
    uint64_t licznik = s[12] | ((uint64_t)s[13] << 32);
    for (int i = 0; i < 16; i++)
        y[i] = (v4){ s[i], s[i], s[i], s[i] };
    for (int i = 0; i < 4; i++)
        y[12][i] = (uint32_t)(licznik + (uint64_t)i), y[13][i] = (uint32_t)((licznik + (uint64_t)i) >> 32);
    memcpy(x, y, sizeof x);
    for (int i = 0; i < 10; i++) {
        DWIE_RUNDY(x, SSE_16, SSE_8)
    }
    for (int i = 0; i < 16; i++)
        x[i] += y[i];
    for (int i = 0; i < 4; i++)
        przeplec4(cel + 16 * i, src + 16 * i, x[4 * i], x[4 * i + 1], x[4 * i + 2], x[4 * i + 3]);
    licznik += 4;
    s[12] = (uint32_t)licznik, s[13] = (uint32_t)(licznik >> 32);
}

#define AVX __attribute__((target("avx2")))
/* Rotations by whole bytes: one shuffle instead of two shifts and an or. */
#define AVX_POWTORZ(a, b, c, d) \
    a, b, c, d, a + 4, b + 4, c + 4, d + 4, a + 8, b + 8, c + 8, d + 8, a + 12, b + 12, c + 12, d + 12
#define AVX_16(v) ((v8)__builtin_shufflevector((b32)(v), (b32)(v), AVX_POWTORZ(2, 3, 0, 1), AVX_POWTORZ(18, 19, 16, 17)))
#define AVX_8(v) ((v8)__builtin_shufflevector((b32)(v), (b32)(v), AVX_POWTORZ(3, 0, 1, 2), AVX_POWTORZ(19, 16, 17, 18)))

/* The key stream's words w[0..7] of 8 blocks (a vector a word) turned into 8 rows of 32 bytes (a row a block), over the
 * text at src, 64 bytes from row to row. */
AVX static void przeplec8(uint8_t *cel, const uint8_t *src, const v8 w[8])
{
    v8 a[8], b[8], r[8];
    for (int i = 0; i < 4; i++) {
        a[2 * i] = __builtin_shufflevector(w[2 * i], w[2 * i + 1], 0, 8, 1, 9, 4, 12, 5, 13);
        a[2 * i + 1] = __builtin_shufflevector(w[2 * i], w[2 * i + 1], 2, 10, 3, 11, 6, 14, 7, 15);
    }
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            b[4 * i + 2 * j] = __builtin_shufflevector(a[4 * i + j], a[4 * i + j + 2], 0, 1, 8, 9, 4, 5, 12, 13);
            b[4 * i + 2 * j + 1] = __builtin_shufflevector(a[4 * i + j], a[4 * i + j + 2], 2, 3, 10, 11, 6, 7, 14, 15);
        }
    for (int i = 0; i < 4; i++) {
        r[i] = __builtin_shufflevector(b[i], b[i + 4], 0, 1, 2, 3, 8, 9, 10, 11);
        r[i + 4] = __builtin_shufflevector(b[i], b[i + 4], 4, 5, 6, 7, 12, 13, 14, 15);
    }
    for (int i = 0; i < 8; i++) {
        v8 t;
        memcpy(&t, src + 64 * i, 32);
        t ^= r[i];
        memcpy(cel + 64 * i, &t, 32);
    }
}

/* 8 blocks (512 bytes), as bloki4. */
AVX static void bloki8(uint8_t *cel, const uint8_t *src, uint32_t s[16])
{
    v8 x[16], y[16];
    uint64_t licznik = s[12] | ((uint64_t)s[13] << 32);
    for (int i = 0; i < 16; i++)
        y[i] = (v8){ s[i], s[i], s[i], s[i], s[i], s[i], s[i], s[i] };
    for (int i = 0; i < 8; i++)
        y[12][i] = (uint32_t)(licznik + (uint64_t)i), y[13][i] = (uint32_t)((licznik + (uint64_t)i) >> 32);
    memcpy(x, y, sizeof x);
    for (int i = 0; i < 10; i++) {
        DWIE_RUNDY(x, AVX_16, AVX_8)
    }
    for (int i = 0; i < 16; i++)
        x[i] += y[i];
    przeplec8(cel, src, x);
    przeplec8(cel + 32, src + 32, x + 8);
    licznik += 8;
    s[12] = (uint32_t)licznik, s[13] = (uint32_t)(licznik >> 32);
}

static void chacha20(uint8_t *cel, const uint8_t *src, size_t n, const uint8_t klucz[32], const uint8_t nonce[8],
                     uint64_t licznik)
{
    uint32_t s[16];
    uint8_t reszta[256];
    stan(s, klucz, nonce, licznik);
    if (avx2())
        for (; n >= 512; n -= 512, cel += 512, src += 512)
            bloki8(cel, src, s);
    for (; n >= 256; n -= 256, cel += 256, src += 256)
        bloki4(cel, src, s);
    if (n > 0) {
        memset(reszta, 0, sizeof reszta);
        memcpy(reszta, src, n);
        bloki4(reszta, reszta, s);
        memcpy(cel, reszta, n);
        crypto_wipe(reszta, sizeof reszta);
    }
    crypto_wipe(s, sizeof s);
}

/* --- Poly1305 --- */

#define M44 0xfffffffffffull
#define M42 0x3ffffffffffull
typedef unsigned __int128 u128;

struct poly {
    uint64_t r[3], h[3], s[2]; /* the multiplier (clamped), the sum, the last addend */
};

static uint64_t c64(const uint8_t *p)
{
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
}

static void poly_start(struct poly *p, const uint8_t klucz[32])
{
    uint64_t a = c64(klucz) & 0x0ffffffc0fffffffull, b = c64(klucz + 8) & 0x0ffffffc0ffffffcull;
    p->r[0] = a & M44;
    p->r[1] = ((a >> 44) | (b << 20)) & M44;
    p->r[2] = b >> 24;
    p->h[0] = p->h[1] = p->h[2] = 0;
    p->s[0] = c64(klucz + 16), p->s[1] = c64(klucz + 24);
}

/* Whole blocks of 16 bytes: h = (h + block + 2^128) r mod 2^130 - 5. */
static void poly_bloki(struct poly *p, const uint8_t *d, size_t bloki)
{
    uint64_t h0 = p->h[0], h1 = p->h[1], h2 = p->h[2];
    const uint64_t r0 = p->r[0], r1 = p->r[1], r2 = p->r[2], s1 = r1 * 20, s2 = r2 * 20; /* 5 × 4: 2^132 = 20 (mod p) */
    for (; bloki > 0; bloki--, d += 16) {
        uint64_t a = c64(d), b = c64(d + 8), prz;
        u128 d0, d1, d2;
        h0 += a & M44;
        h1 += ((a >> 44) | (b << 20)) & M44;
        h2 += (b >> 24) | (1ull << 40);
        d0 = (u128)h0 * r0 + (u128)h1 * s2 + (u128)h2 * s1;
        d1 = (u128)h0 * r1 + (u128)h1 * r0 + (u128)h2 * s2;
        d2 = (u128)h0 * r2 + (u128)h1 * r1 + (u128)h2 * r0;
        prz = (uint64_t)(d0 >> 44), h0 = (uint64_t)d0 & M44;
        d1 += prz;
        prz = (uint64_t)(d1 >> 44), h1 = (uint64_t)d1 & M44;
        d2 += prz;
        prz = (uint64_t)(d2 >> 42), h2 = (uint64_t)d2 & M42;
        h0 += prz * 5;
        prz = h0 >> 44, h0 &= M44;
        h1 += prz;
    }
    p->h[0] = h0, p->h[1] = h1, p->h[2] = h2;
}

/* n bytes padded with zeros to whole blocks (the construction of the AEAD). */
static void poly_dopelnione(struct poly *p, const uint8_t *d, size_t n)
{
    poly_bloki(p, d, n / 16);
    if (n % 16 != 0) {
        uint8_t b[16] = { 0 };
        memcpy(b, d + (n & ~(size_t)15), n % 16);
        poly_bloki(p, b, 1);
    }
}

static void poly_koniec(struct poly *p, uint8_t mac[16])
{
    uint64_t h0 = p->h[0], h1 = p->h[1], h2 = p->h[2], g0, g1, g2, prz, maska, a, b;
    u128 suma;
    for (int i = 0; i < 2; i++) { /* carried through completely */
        prz = h1 >> 44, h1 &= M44, h2 += prz;
        prz = h2 >> 42, h2 &= M42, h0 += prz * 5;
        prz = h0 >> 44, h0 &= M44, h1 += prz;
    }
    g0 = h0 + 5, prz = g0 >> 44, g0 &= M44; /* h - p, taken when it is not negative */
    g1 = h1 + prz, prz = g1 >> 44, g1 &= M44;
    g2 = h2 + prz - (1ull << 42);
    maska = (g2 >> 63) - 1;
    h0 = (h0 & ~maska) | (g0 & maska), h1 = (h1 & ~maska) | (g1 & maska), h2 = (h2 & ~maska) | (g2 & maska & M42);
    a = h0 | (h1 << 44), b = (h1 >> 20) | (h2 << 24);
    suma = (u128)a + p->s[0];
    a = (uint64_t)suma;
    b += p->s[1] + (uint64_t)(suma >> 64);
    memcpy(mac, &a, 8), memcpy(mac + 8, &b, 8);
    crypto_wipe(p, sizeof *p);
}

/* --- the AEAD --- */

/* The one key of this nonce (HChaCha20, Monocypher's) and the authenticator's key (the start of block 0). */
static void klucze(uint8_t pod[32], struct poly *p, const uint8_t klucz[32], const uint8_t nonce[24])
{
    uint8_t blok[64] = { 0 };
    crypto_chacha20_h(pod, klucz, nonce);
    chacha20(blok, blok, sizeof blok, pod, nonce + 16, 0);
    poly_start(p, blok);
    crypto_wipe(blok, sizeof blok);
}

static void podpis(struct poly *p, uint8_t mac[16], const uint8_t *ad, size_t n_ad, const uint8_t *tajne, size_t n)
{
    uint64_t dl[2] = { n_ad, n };
    uint8_t b[16];
    memcpy(b, dl, 16);
    poly_dopelnione(p, ad, n_ad);
    poly_dopelnione(p, tajne, n);
    poly_bloki(p, b, 1);
    poly_koniec(p, mac);
}

void szyfr_zamknij(uint8_t *tajne, uint8_t mac[16], const uint8_t klucz[32], const uint8_t nonce[24], const uint8_t *ad,
                   size_t n_ad, const uint8_t *jawne, size_t n)
{
    uint8_t pod[32];
    struct poly p;
    klucze(pod, &p, klucz, nonce);
    chacha20(tajne, jawne, n, pod, nonce + 16, 1);
    podpis(&p, mac, ad, n_ad, tajne, n);
    crypto_wipe(pod, sizeof pod);
}

int szyfr_otworz(uint8_t *jawne, const uint8_t mac[16], const uint8_t klucz[32], const uint8_t nonce[24],
                 const uint8_t *ad, size_t n_ad, const uint8_t *tajne, size_t n)
{
    uint8_t pod[32], jest[16];
    struct poly p;
    int zle;
    klucze(pod, &p, klucz, nonce);
    podpis(&p, jest, ad, n_ad, tajne, n);
    zle = crypto_verify16(jest, mac);
    if (zle == 0)
        chacha20(jawne, tajne, n, pod, nonce + 16, 1);
    crypto_wipe(pod, sizeof pod);
    crypto_wipe(jest, sizeof jest);
    return zle;
}
