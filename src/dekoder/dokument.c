/* K1 dekoder — the preview kept in a document (dokument.h). The archive is hostile: every length and offset is checked against
 * the bytes there are, names are compared whole, the unpacked size is limited, and the result must have the CRC-32 the
 * archive gives. ZIP as PKWARE describes it (APPNOTE 6.3): the end record, the central directory, the local header. No
 * ZIP64, no encryption: an office file of that kind just has no preview here. */
#include "dokument.h"

#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"
#include "k1_dekoder.h"
#include "k1_dokument.h"

#define KONIEC_DL 22      /* the end record without its comment */
#define KONIEC_SZUKAM (KONIEC_DL + 65535u)
#define SPIS_DL 46        /* an entry of the central directory without its name */
#define LOKALNY_DL 30     /* a local header without its name */

static const char *const nazwy[] = { "Thumbnails/thumbnail.png", "docProps/thumbnail.jpeg", "docProps/thumbnail.jpg",
                                     "docProps/thumbnail.png" };

static int podpis(const uint8_t *p, uint8_t a, uint8_t b)
{
    return p[0] == 'P' && p[1] == 'K' && p[2] == a && p[3] == b;
}

static int nasza_nazwa(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < sizeof nazwy / sizeof nazwy[0]; i++)
        if (strlen(nazwy[i]) == n && memcmp(p, nazwy[i], n) == 0)
            return 1;
    return 0;
}

/* The end record: its place, or n when there is none. */
static size_t koniec(const uint8_t *d, size_t n)
{
    size_t od = n > KONIEC_SZUKAM ? n - KONIEC_SZUKAM : 0;
    if (n < KONIEC_DL)
        return n;
    for (size_t i = n - KONIEC_DL + 1; i-- > od;)
        if (podpis(d + i, 5, 6) && k1_c16(d + i + 20) <= n - i - KONIEC_DL)
            return i;
    return n;
}

/* The entry of the central directory at `s` (whole, named as ours) → its file. */
static int wyjmij(const uint8_t *d, size_t n, const uint8_t *s, uint8_t **plik, size_t *dl)
{
    uint32_t zn = k1_c32(s + 20), cn = k1_c32(s + 24), lok = k1_c32(s + 42);
    int metoda = k1_c16(s + 10), r;
    size_t od;
    if ((k1_c16(s + 8) & 1) != 0 || (metoda != 0 && metoda != 8) || cn == 0 || cn > DOKUMENT_PODGLAD_MAKS)
        return K1_DEK_BLAD_FORMAT;
    if (lok > n || n - lok < LOKALNY_DL || !podpis(d + lok, 3, 4))
        return K1_DEK_BLAD_USZKODZONY;
    od = (size_t)lok + LOKALNY_DL + k1_c16(d + lok + 26) + k1_c16(d + lok + 28);
    if (od > n || zn > n - od || (metoda == 0 && zn != cn))
        return K1_DEK_BLAD_USZKODZONY;
    if ((*plik = malloc(cn)) == NULL)
        return K1_DEK_BLAD_PAMIEC;
    if (metoda == 0) {
        memcpy(*plik, d + od, cn);
        r = 0;
    } else {
        r = wuffs_rozpakuj(d + od, zn, *plik, cn);
    }
    if (r == 0 && wuffs_crc32(*plik, cn) != k1_c32(s + 16))
        r = K1_DEK_BLAD_USZKODZONY;
    if (r != 0) {
        free(*plik);
        *plik = NULL;
        return r;
    }
    *dl = cn;
    return 0;
}

int dokument_podglad(const uint8_t *d, size_t n, uint8_t **plik, size_t *dl)
{
    size_t k = koniec(d, n), i;
    unsigned wpisow;
    *plik = NULL;
    *dl = 0;
    if (k == n)
        return K1_DEK_BLAD_USZKODZONY;
    wpisow = k1_c16(d + k + 10);
    i = k1_c32(d + k + 16);
    for (unsigned w = 0; w < wpisow; w++) { /* always forward: at most 65535 steps */
        size_t nl;
        if (i > k || k - i < SPIS_DL || !podpis(d + i, 1, 2))
            return K1_DEK_BLAD_USZKODZONY;
        nl = k1_c16(d + i + 28);
        if (k - i - SPIS_DL < nl)
            return K1_DEK_BLAD_USZKODZONY;
        if (nasza_nazwa(d + i + SPIS_DL, nl))
            return wyjmij(d, n, d + i, plik, dl);
        i += SPIS_DL + nl + k1_c16(d + i + 30) + k1_c16(d + i + 32);
    }
    return K1_DEK_BLAD_FORMAT;
}
