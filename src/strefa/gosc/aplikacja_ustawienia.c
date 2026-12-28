/* K1 gosc — the lines of an application's settings file that hold at every start (0.32.8; K1_APL_STREFY, aplikacja.h).
 * The rest of the file is the application's and its user's: it writes the file itself, in an order of its own and without
 * what equals its defaults. Files of lines "key=value". Pure (host test: test_aplikacja_ustawienia). */
#include <string.h>

#include "aplikacja.h"

/* The line at p, up to `koniec`: its length without the end of line; *klucz — of its key. */
static size_t wiersz(const char *p, const char *koniec, size_t *klucz)
{
    const char *k = memchr(p, '\n', (size_t)(koniec - p)), *r;
    size_t n = (size_t)((k != NULL ? k : koniec) - p);
    r = memchr(p, '=', n);
    *klucz = r != NULL ? (size_t)(r - p) : n;
    return n;
}

/* How many lines of the text p…koniec have the key of the line l (n bytes); *rowne — how many of them are the same line. */
static int z_kluczem(const char *p, const char *koniec, const char *l, size_t n, size_t klucz, int *rowne)
{
    int ile = 0;
    *rowne = 0;
    while (p < koniec) {
        size_t k, m = wiersz(p, koniec, &k);
        if (k == klucz && memcmp(p, l, k) == 0)
            ile++, *rowne += m == n && memcmp(p, l, n) == 0;
        p += m + (p + m < koniec);
    }
    return ile;
}

/* 1: each line of `zawsze` is in the file once, and its key is in no other line. */
static int sa_wszystkie(const char *plik, const char *koniec, const char *zawsze)
{
    const char *p = zawsze, *koniec_z = zawsze + strlen(zawsze);
    while (p < koniec_z) {
        size_t klucz, m = wiersz(p, koniec_z, &klucz);
        int rowne;
        if (z_kluczem(plik, koniec, p, m, klucz, &rowne) != 1 || rowne != 1)
            return 0;
        p += m + (p + m < koniec_z);
    }
    return 1;
}

int apl_ustawienia_zawsze(const char *plik, size_t n, const char *zawsze, char *w, size_t maks)
{
    const char *p = plik, *koniec = plik + n;
    size_t o = 0, z = strlen(zawsze);
    int rowne;
    if (sa_wszystkie(plik, koniec, zawsze))
        return 0;
    while (p < koniec) {
        size_t klucz, m = wiersz(p, koniec, &klucz);
        if (z_kluczem(zawsze, zawsze + z, p, m, klucz, &rowne) == 0) {
            if (o + m + 1 > maks)
                return -1;
            memcpy(w + o, p, m);
            o += m;
            w[o++] = '\n';
        }
        p += m + (p + m < koniec);
    }
    if (o + z > maks)
        return -1;
    memcpy(w + o, zawsze, z);
    return (int)(o + z);
}
