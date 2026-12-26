/* K1 — AES-128 (FIPS 197) and the key wrap of RFC 3394. See k1_aes.h. */
#include "k1_aes.h"

#include <string.h>

#include "k1_sha1.h"

/* 0.31.0 (RYZYKA R75): constant time. No table is read and nothing branches at a place that depends on a key or on the
 * data: the substitution of FIPS 197 5.1.1 is computed (the inverse in GF(2^8), then the affine map), eight bytes at a time
 * in one 64-bit number. Slower than tables, by far enough for a group key of a few dozen bytes. */
typedef uint64_t osiem; /* eight bytes at once */
#define KAZDY(b) (0x0101010101010101ull * (b)) /* byte b in each of the eight */

static osiem xt(osiem x) /* multiplication by 2 in GF(2^8) */
{
    return (x & KAZDY(0x7f)) << 1 ^ (x >> 7 & KAZDY(1)) * 0x1b;
}

static osiem mn(osiem x, osiem y) /* multiplication in GF(2^8), byte by byte */
{
    osiem r = 0;
    int i;
    for (i = 0; i < 8; i++) {
        r ^= x & (y >> i & KAZDY(1)) * 0xff;
        x = xt(x);
    }
    return r;
}

static osiem odwrotnosc(osiem x) /* x^254: the inverse, and 0 for 0 */
{
    osiem x2 = mn(x, x), x3 = mn(x2, x), x6 = mn(x3, x3), x12 = mn(x6, x6), y = mn(x12, x3);
    int i;
    for (i = 0; i < 4; i++)
        y = mn(y, y); /* x^240 */
    return mn(mn(y, x12), x2);
}

static osiem obrot(osiem x, int n) /* each byte rotated left by n */
{
    return (x << n & KAZDY(0xffu << n & 0xffu)) | (x >> (8 - n) & KAZDY(0xffu >> (8 - n)));
}

static osiem podstaw(osiem x) /* SubBytes */
{
    x = odwrotnosc(x);
    return x ^ obrot(x, 1) ^ obrot(x, 2) ^ obrot(x, 3) ^ obrot(x, 4) ^ KAZDY(0x63);
}

static osiem podstaw_odwr(osiem x) /* InvSubBytes */
{
    return odwrotnosc(obrot(x, 1) ^ obrot(x, 3) ^ obrot(x, 6) ^ KAZDY(0x05));
}

void k1_aes_klucz(struct k1_aes *a, const uint8_t klucz[16])
{
    uint8_t rc = 1;
    int i;
    memcpy(a->rk, klucz, 16);
    for (i = 16; i < 176; i += 4) {
        uint8_t t[8] = { 0 };
        memcpy(t, a->rk + i - 4, 4);
        if (i % 16 == 0) { /* RotWord, SubWord, Rcon */
            uint8_t u = t[0];
            osiem x;
            memmove(t, t + 1, 3);
            t[3] = u;
            memcpy(&x, t, 8);
            x = podstaw(x);
            memcpy(t, &x, 8);
            t[0] ^= rc;
            rc = (uint8_t)xt(rc);
        }
        a->rk[i] = a->rk[i - 16] ^ t[0];
        a->rk[i + 1] = a->rk[i - 15] ^ t[1];
        a->rk[i + 2] = a->rk[i - 14] ^ t[2];
        a->rk[i + 3] = a->rk[i - 13] ^ t[3];
        k1_wymaz(t, sizeof t);
    }
}

static void dodaj_klucz(uint8_t s[16], const uint8_t *k)
{
    int i;
    for (i = 0; i < 16; i++)
        s[i] ^= k[i];
}

/* The state is column by column (s[4c + r]); ShiftRows moves row r left by r (dir 1) or right (dir -1). */
static void przesun(uint8_t s[16], int dir)
{
    uint8_t t[16];
    int r, c;
    for (r = 0; r < 4; r++)
        for (c = 0; c < 4; c++)
            t[4 * c + r] = s[4 * ((c + dir * r + 4) % 4) + r];
    memcpy(s, t, 16);
}

/* The state through SubBytes (or its inverse). */
static void podstaw_stan(uint8_t s[16], osiem (*f)(osiem))
{
    osiem x[2];
    memcpy(x, s, 16);
    x[0] = f(x[0]);
    x[1] = f(x[1]);
    memcpy(s, x, 16);
}

/* Each byte of a column replaced by the one n below it (columns are the 32-bit halves, the first row the lowest byte). */
static osiem nizej(osiem x, int n)
{
    uint32_t a = (uint32_t)x, b = (uint32_t)(x >> 32);
    a = a >> 8 * n | a << (32 - 8 * n);
    b = b >> 8 * n | b << (32 - 8 * n);
    return (osiem)b << 32 | a;
}

/* MixColumns with the first row `m` of its matrix (or of the inverse one). */
static void mieszaj(uint8_t s[16], const uint8_t m[4])
{
    osiem x[2];
    int i;
    memcpy(x, s, 16);
    for (i = 0; i < 2; i++)
        x[i] = mn(x[i], KAZDY(m[0])) ^ mn(nizej(x[i], 1), KAZDY(m[1])) ^ mn(nizej(x[i], 2), KAZDY(m[2])) ^
               mn(nizej(x[i], 3), KAZDY(m[3]));
    memcpy(s, x, 16);
}

void k1_aes_szyfruj(const struct k1_aes *a, const uint8_t we[16], uint8_t wy[16])
{
    static const uint8_t m[4] = { 2, 3, 1, 1 };
    uint8_t s[16];
    int r;
    memcpy(s, we, 16);
    dodaj_klucz(s, a->rk);
    for (r = 1; r <= 10; r++) {
        podstaw_stan(s, podstaw);
        przesun(s, 1);
        if (r < 10)
            mieszaj(s, m);
        dodaj_klucz(s, a->rk + 16 * r);
    }
    memcpy(wy, s, 16);
    k1_wymaz(s, sizeof s);
}

void k1_aes_odszyfruj(const struct k1_aes *a, const uint8_t we[16], uint8_t wy[16])
{
    static const uint8_t m[4] = { 14, 11, 13, 9 };
    uint8_t s[16];
    int r;
    memcpy(s, we, 16);
    dodaj_klucz(s, a->rk + 160);
    for (r = 9; r >= 0; r--) {
        przesun(s, -1);
        podstaw_stan(s, podstaw_odwr);
        dodaj_klucz(s, a->rk + 16 * r);
        if (r > 0)
            mieszaj(s, m);
    }
    memcpy(wy, s, 16);
    k1_wymaz(s, sizeof s);
}

void k1_aes_zawin(const uint8_t kek[16], const uint8_t *dane, size_t n, uint8_t *wynik)
{
    struct k1_aes a;
    uint8_t b[16];
    size_t ile = n / 8, i, j;
    k1_aes_klucz(&a, kek);
    memset(b, 0xa6, 8);
    memmove(wynik + 8, dane, n);
    for (j = 0; j <= 5; j++)
        for (i = 1; i <= ile; i++) {
            uint64_t t = (uint64_t)(ile * j + i);
            int k;
            memcpy(b + 8, wynik + 8 * i, 8);
            k1_aes_szyfruj(&a, b, b);
            for (k = 0; k < 8; k++)
                b[7 - k] ^= (uint8_t)(t >> (8 * k));
            memcpy(wynik + 8 * i, b + 8, 8);
        }
    memcpy(wynik, b, 8);
    k1_wymaz(&a, sizeof a);
    k1_wymaz(b, sizeof b);
}

int k1_aes_rozwin(const uint8_t kek[16], const uint8_t *dane, size_t n, uint8_t *wynik)
{
    struct k1_aes a;
    uint8_t b[16], roznica = 0;
    size_t ile, i, j;
    int k;
    if (n < 24 || n % 8 != 0)
        return -1;
    ile = n / 8 - 1;
    k1_aes_klucz(&a, kek);
    memcpy(b, dane, 8);
    memmove(wynik, dane + 8, n - 8);
    for (j = 6; j-- > 0;)
        for (i = ile; i >= 1; i--) {
            uint64_t t = (uint64_t)(ile * j + i);
            for (k = 0; k < 8; k++)
                b[7 - k] ^= (uint8_t)(t >> (8 * k));
            memcpy(b + 8, wynik + 8 * (i - 1), 8);
            k1_aes_odszyfruj(&a, b, b);
            memcpy(wynik + 8 * (i - 1), b + 8, 8);
        }
    for (k = 0; k < 8; k++)
        roznica |= (uint8_t)(b[k] ^ 0xa6);
    k1_wymaz(&a, sizeof a);
    k1_wymaz(b, sizeof b);
    if (roznica != 0) {
        k1_wymaz(wynik, n - 8);
        return -1;
    }
    return 0;
}
