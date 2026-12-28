/* K1 — for the tests of the package reader (test_rozpakuj, fuzz_rozpakuj): bytes put into one gzip member with stored
 * deflate blocks (no compression: the header, blocks of at most 65535 B, CRC-32, the length), and a source of bytes in
 * memory that gives them in short pieces, as a file may. */
#ifndef K1_GZIP_PROBY_H
#define K1_GZIP_PROBY_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>

#define GZIP_PROBY_DODATEK(n) ((n) / 65535 * 5 + 23) /* bytes more than the data */

static uint32_t crc32_proby(const uint8_t *p, size_t n)
{
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1)));
    }
    return ~c;
}

static size_t gzip_proby(const uint8_t *d, size_t n, uint8_t *w)
{
    size_t p = 0, i = 0;
    uint32_t c = crc32_proby(d, n);
    static const uint8_t nag[10] = { 0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3 };
    memcpy(w, nag, 10);
    p = 10;
    do {
        size_t k = n - i > 65535 ? 65535 : n - i;
        w[p++] = (uint8_t)(i + k == n);
        w[p++] = (uint8_t)k, w[p++] = (uint8_t)(k >> 8), w[p++] = (uint8_t)~k, w[p++] = (uint8_t)(~k >> 8);
        if (k > 0)
            memcpy(w + p, d + i, k);
        p += k, i += k;
    } while (i < n);
    for (int k = 0; k < 4; k++)
        w[p++] = (uint8_t)(c >> (8 * k));
    for (int k = 0; k < 4; k++)
        w[p++] = (uint8_t)(n >> (8 * k));
    return p;
}

struct pamiec_proby {
    const uint8_t *b;
    size_t n, naraz; /* at most so many bytes at once */
};
static ssize_t z_pamieci(void *u, uint64_t poz, uint8_t *b, size_t n)
{
    const struct pamiec_proby *z = u;
    if (poz > z->n)
        return -1;
    n = n < z->n - (size_t)poz ? n : z->n - (size_t)poz;
    n = n < z->naraz ? n : z->naraz;
    if (n > 0)
        memcpy(b, z->b + poz, n);
    return (ssize_t)n;
}

#endif
