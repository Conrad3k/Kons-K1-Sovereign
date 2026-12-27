/* K1 gosc — the outside of a Debian package (rozpakuj.h; 0.32.6, ADR 0132): an ar archive ("!<arch>\n", headers of 60
 * bytes, members on even places) of debian-binary ("2.0\n"), control.tar.* — skipped: K1 installs nothing and runs no
 * scripts of a package — and data.tar.gz with the files. Pure; every number checked against the size of the file. Other
 * packings of the files (.xz, .zst) are rejected: the version on the disk stays, and K1 learns the new one in a release. */
#include "rozpakuj.h"

#include <string.h>

#define NAGL 60u
#define CZLONKOW 8

/* A decimal field, spaces to its end: its value, or -1. */
static int64_t dziesietnie(const uint8_t *p, size_t n)
{
    int64_t v = 0;
    size_t i = 0;
    for (; i < n && p[i] >= '0' && p[i] <= '9'; i++)
        v = v * 10 + (p[i] - '0'); /* at most 10 digits */
    if (i == 0)
        return -1;
    for (; i < n; i++)
        if (p[i] != ' ')
            return -1;
    return v;
}

/* 1: the name field (16 bytes, spaces to its end, maybe a "/" after the name) is `nazwa` */
static int nazwany(const uint8_t *h, const char *nazwa)
{
    size_t d = strlen(nazwa), i = d;
    if (d > 16 || memcmp(h, nazwa, d) != 0)
        return 0;
    if (i < 16 && h[i] == '/')
        i++;
    for (; i < 16; i++)
        if (h[i] != ' ')
            return 0;
    return 1;
}

static int czytaj(const struct rozp_zrodlo *z, uint64_t poz, uint8_t *b, size_t n)
{
    size_t m = 0;
    if (poz > z->n || n > z->n - poz)
        return ROZP_OBCIETA;
    while (m < n) {
        ssize_t r = z->czytaj(z->u, poz + m, b + m, n - m);
        if (r <= 0 || (size_t)r > n - m)
            return ROZP_ODCZYT;
        m += (size_t)r;
    }
    return ROZP_OK;
}

int rozpakuj_deb(const struct rozp_zrodlo *z, uint64_t *od, uint64_t *n)
{
    uint8_t h[NAGL];
    uint64_t poz = 8;
    int r = czytaj(z, 0, h, 8);
    if (r != ROZP_OK)
        return r;
    if (memcmp(h, "!<arch>\n", 8) != 0)
        return ROZP_NAGLOWEK;
    for (int i = 0; i < CZLONKOW; i++) {
        int64_t rozmiar;
        if ((r = czytaj(z, poz, h, NAGL)) != ROZP_OK)
            return r;
        poz += NAGL;
        rozmiar = dziesietnie(h + 48, 10);
        if (rozmiar < 0 || h[58] != '`' || h[59] != '\n')
            return ROZP_NAGLOWEK;
        if ((uint64_t)rozmiar > z->n - poz)
            return ROZP_OBCIETA;
        if (i == 0) {
            uint8_t w[4];
            if (!nazwany(h, "debian-binary") || rozmiar != 4)
                return ROZP_NAGLOWEK;
            if ((r = czytaj(z, poz, w, 4)) != ROZP_OK)
                return r;
            if (memcmp(w, "2.0\n", 4) != 0)
                return ROZP_NAGLOWEK;
        } else if (nazwany(h, "data.tar.gz")) { /* what comes after it is nothing to K1 (deb(5)) */
            *od = poz;
            *n = (uint64_t)rozmiar;
            return ROZP_OK;
        } else if (memcmp(h, "control.tar", 11) != 0 && h[0] != '_') { /* "_…": to be skipped (deb(5)) */
            return ROZP_NAGLOWEK;
        }
        poz += (uint64_t)rozmiar + ((uint64_t)rozmiar & 1);
    }
    return ROZP_LIMIT;
}
