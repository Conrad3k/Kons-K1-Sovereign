/* K1 gosc — the reader of an application's package: the tar part (rozpakuj.h; the gzip part: gzip.c, the outside of a
 * Debian package: rozpakuj_deb.c). Pure. Formats read: ustar (POSIX "ustar\0" "00" and GNU "ustar " " \0"), with the long
 * names of GNU ('L') and of POSIX pax ('x': only "path" and "size" mean something here, other keys are skipped; 'g':
 * skipped). Everything else — links, devices, FIFOs, sparse files, numbers in base 256 — rejects the package; in a Debian
 * package only inside the program's folder: what lies outside it is skipped whatever it is, nothing of it is written. */
#include "rozpakuj.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLOK 512u
#define KAWALEK 65536u
#define DODATEK_MAKS 65536u /* the data of a 'L', 'x' or 'g' entry */

struct stan {
    struct rozp_gzip *g;
    const struct rozp_paczka *p;
    const struct rozp_odbior *o;        /* NULL: only the rules */
    char (*nazwy)[ROZP_NAZWA_MAKS + 1]; /* the names seen (folders end with "/"), against repeats and lost parents */
    int ile;
    char dluga[ROZP_NAZWA_MAKS + 1];    /* the next entry's name from 'L' or pax "path" ("": none) */
    long long rozmiar;                  /* the next entry's size from pax "size" (-1: none) */
    uint64_t miejsce;                   /* the files' bytes, each file in whole pages of a disk */
    uint8_t *kawalek;                   /* KAWALEK bytes of an entry */
};

/* An octal field (digits, then NUL or spaces to its end; leading spaces allowed): its value, or -1. */
static long long osemkowo(const uint8_t *p, size_t n)
{
    long long v = 0;
    size_t i = 0;
    int cyfry = 0;
    while (i < n && p[i] == ' ')
        i++;
    for (; i < n && p[i] >= '0' && p[i] <= '7'; i++, cyfry++) {
        if (v > (1ll << 40))
            return -1;
        v = v * 8 + (p[i] - '0');
    }
    for (; i < n; i++)
        if (p[i] != '\0' && p[i] != ' ')
            return -1;
    return cyfry > 0 ? v : -1;
}

static int pusty_blok(const uint8_t *b)
{
    for (unsigned i = 0; i < BLOK; i++)
        if (b[i] != 0)
            return 0;
    return 1;
}

static int suma_dobra(const uint8_t *h)
{
    long long zapisana = osemkowo(h + 148, 8);
    unsigned long s = 0;
    for (unsigned i = 0; i < BLOK; i++)
        s += (i >= 148 && i < 156) ? (unsigned)' ' : h[i];
    return zapisana >= 0 && (unsigned long)zapisana == s;
}

int rozpakuj_nazwa_dobra(const char *nazwa)
{
    size_t dl = strlen(nazwa), czesc = 0;
    int czesci = 1;
    if (dl == 0 || dl > ROZP_NAZWA_MAKS)
        return 0;
    for (size_t i = 0; i <= dl; i++) {
        unsigned char c = (unsigned char)nazwa[i];
        if (c == '/' || c == '\0') {
            if (czesc == 0 || (czesc == 1 && nazwa[i - 1] == '.') ||
                (czesc == 2 && nazwa[i - 1] == '.' && nazwa[i - 2] == '.'))
                return 0; /* "", "." and ".." parts: also a leading "/" and "//" */
            if (c == '/' && ++czesci > ROZP_GLEBOKOSC_MAKS)
                return 0;
            czesc = 0;
        } else if (c < 0x20 || c > 0x7e || c == '\\') {
            return 0;
        } else {
            czesc++;
        }
    }
    return 1;
}

/* A field of text (not NUL-terminated when full) appended to `w`. */
static void dopisz(char *w, size_t maks, const uint8_t *p, size_t n)
{
    size_t d = strlen(w), i;
    for (i = 0; i < n && p[i] != '\0' && d + 1 < maks; i++)
        w[d++] = (char)p[i];
    w[d] = '\0';
}

/* The records of a pax header ("<len> key=value\n" each): "path" and "size" kept for the next entry. */
static int pax(struct stan *s, const uint8_t *p, size_t n)
{
    size_t i = 0;
    while (i < n) {
        size_t dl = 0, j = i, r;
        while (j < n && p[j] >= '0' && p[j] <= '9' && dl < 100000)
            dl = dl * 10 + (size_t)(p[j++] - '0');
        if (j == i || j >= n || p[j] != ' ' || dl < 5 || dl > n - i || p[i + dl - 1] != '\n')
            return ROZP_NAGLOWEK;
        r = j + 1; /* key=value from r to i + dl - 1 */
        if (dl - (r - i) > 5 && memcmp(p + r, "path=", 5) == 0) {
            size_t v = i + dl - 1 - (r + 5);
            if (v == 0 || v > ROZP_NAZWA_MAKS || memchr(p + r + 5, '\0', v) != NULL)
                return ROZP_NAZWA;
            memcpy(s->dluga, p + r + 5, v);
            s->dluga[v] = '\0';
        } else if (dl - (r - i) > 5 && memcmp(p + r, "size=", 5) == 0) {
            long long v = 0;
            size_t k;
            for (k = r + 5; k < i + dl - 1; k++) {
                if (p[k] < '0' || p[k] > '9' || v > (1ll << 40))
                    return ROZP_NAGLOWEK;
                v = v * 10 + (p[k] - '0');
            }
            if (k == r + 5)
                return ROZP_NAGLOWEK;
            s->rozmiar = v;
        }
        i += dl;
    }
    return ROZP_OK;
}

/* The name of an entry under the row's folder: its part after "<katalog>/" into `rel` ("" — the folder itself). *poza = 1:
 * outside of it, in a Debian package. */
static int nazwa_wpisu(struct stan *s, const uint8_t *h, int katalog, char *rel, int *poza)
{
    int posix = memcmp(h + 257, "ustar\0", 6) == 0; /* GNU's header has other fields where POSIX has the prefix */
    char bufor[ROZP_NAZWA_MAKS + 2] = "", *pelna = bufor;
    size_t dk = strlen(s->p->katalog), dl;
    if (s->dluga[0]) {
        memcpy(pelna, s->dluga, strlen(s->dluga) + 1);
    } else {
        if (posix && h[345] != '\0') { /* ustar's prefix */
            dopisz(pelna, sizeof bufor, h + 345, 155);
            dopisz(pelna, sizeof bufor, (const uint8_t *)"/", 1);
        }
        dopisz(pelna, sizeof bufor, h, 100);
    }
    dl = strlen(pelna);
    if (dl > ROZP_NAZWA_MAKS)
        return ROZP_NAZWA;
    if (s->p->rodzaj == ROZP_DEB && strncmp(pelna, "./", 2) == 0) /* dpkg-deb's own names; Spotify's have no "./" */
        pelna += 2, dl -= 2;
    if (katalog && dl > 0 && pelna[dl - 1] == '/')
        pelna[--dl] = '\0';
    if (strncmp(pelna, s->p->katalog, dk) != 0 || (pelna[dk] != '\0' && pelna[dk] != '/')) {
        *poza = s->p->rodzaj == ROZP_DEB;
        return *poza ? ROZP_OK : ROZP_NAZWA;
    }
    if (pelna[dk] == '\0') {
        rel[0] = '\0';
        return katalog ? ROZP_OK : ROZP_NAZWA; /* the row's folder is a folder */
    }
    if (!rozpakuj_nazwa_dobra(pelna + dk + 1))
        return ROZP_NAZWA;
    memcpy(rel, pelna + dk + 1, strlen(pelna + dk + 1) + 1);
    return ROZP_OK;
}

/* Not seen before, and its folder was (the top folder always is). Remembered. */
static int nowa_nazwa(struct stan *s, const char *rel, int katalog)
{
    const char *k = strrchr(rel, '/');
    int rodzic = k == NULL;
    if (s->ile >= ROZP_WPISY_MAKS)
        return ROZP_LIMIT;
    for (int i = 0; i < s->ile; i++) {
        size_t d = strlen(s->nazwy[i]);
        if (strcmp(s->nazwy[i], rel) == 0 || (d == strlen(rel) + 1 && strncmp(s->nazwy[i], rel, d - 1) == 0))
            return ROZP_POWTORZONA; /* the same name, as a file or as a folder */
        if (k != NULL && d == (size_t)(k - rel) + 1 && s->nazwy[i][d - 1] == '/' && strncmp(s->nazwy[i], rel, d - 1) == 0)
            rodzic = 1;
    }
    if (!rodzic)
        return ROZP_NAZWA;
    snprintf(s->nazwy[s->ile++], ROZP_NAZWA_MAKS + 1, katalog ? "%s/" : "%s", rel);
    return ROZP_OK;
}

/* One block; *koniec = 1: the stream ended before it. */
static int blok(struct stan *s, uint8_t b[BLOK], int *koniec)
{
    size_t ile;
    int r = gzip_czytaj(s->g, b, BLOK, &ile);
    if (r != ROZP_OK)
        return r;
    *koniec = ile == 0;
    return ile == 0 || ile == BLOK ? ROZP_OK : ROZP_OBCIETA;
}

/* The data of an entry, `rozmiar` bytes and the zeros to a whole block, a piece at a time to the receiver (w NULL: skipped). */
static int dane_wpisu(struct stan *s, uint64_t rozmiar, struct rozp_wpis *w)
{
    uint64_t reszta = (rozmiar + BLOK - 1) / BLOK * BLOK, poz = 0;
    while (reszta > 0) {
        size_t k = reszta < KAWALEK ? (size_t)reszta : KAWALEK, ile;
        int r = gzip_czytaj(s->g, s->kawalek, k, &ile);
        if (r != ROZP_OK)
            return r;
        if (ile != k)
            return ROZP_OBCIETA;
        reszta -= k;
        if (w != NULL) {
            w->dane = s->kawalek;
            w->poz = poz;
            w->dl = rozmiar - poz < k ? (size_t)(rozmiar - poz) : k;
            if (s->o->wpis(s->o->u, w) != 0)
                return ROZP_ODMOWA;
        }
        poz += k;
    }
    return ROZP_OK;
}

/* A header of the next entry, or of all ('g': skipped). */
static int dodatek(struct stan *s, char typ, uint64_t rozmiar)
{
    size_t ile, k = (size_t)((rozmiar + BLOK - 1) / BLOK * BLOK);
    int r;
    if (s->dluga[0] || (typ == 'L' && (rozmiar < 2 || rozmiar > ROZP_NAZWA_MAKS + 1)))
        return ROZP_NAGLOWEK;
    if (rozmiar > DODATEK_MAKS)
        return ROZP_LIMIT;
    if ((r = gzip_czytaj(s->g, s->kawalek, k, &ile)) != ROZP_OK)
        return r;
    if (ile != k)
        return ROZP_OBCIETA;
    if (typ == 'L') {
        if (s->kawalek[rozmiar - 1] != '\0' || memchr(s->kawalek, '\0', (size_t)rozmiar - 1))
            return ROZP_NAZWA;
        memcpy(s->dluga, s->kawalek, (size_t)rozmiar);
    } else if (typ == 'x') {
        return pax(s, s->kawalek, (size_t)rozmiar);
    }
    return ROZP_OK;
}

/* A zero block: the end of the archive, only zeros after it, in whole blocks. */
static int zakoncz(struct stan *s)
{
    size_t ile;
    int r;
    do {
        if ((r = gzip_czytaj(s->g, s->kawalek, KAWALEK, &ile)) != ROZP_OK)
            return r;
        for (size_t i = 0; i < ile; i++)
            if (s->kawalek[i] != 0)
                return ROZP_NAGLOWEK;
        if (ile % BLOK != 0)
            return ROZP_OBCIETA;
    } while (ile > 0);
    return s->dluga[0] || s->rozmiar >= 0 ? ROZP_NAGLOWEK : ROZP_OK;
}

/* The next header and its data; *koniec = 1 at the end of the archive. */
static int wpis(struct stan *s, int *koniec)
{
    uint8_t h[BLOK];
    char typ, rel[ROZP_NAZWA_MAKS + 1];
    long long rozmiar, tryb;
    int r, katalog, poza = 0;
    if ((r = blok(s, h, koniec)) != ROZP_OK)
        return r;
    if (*koniec)
        return ROZP_OBCIETA; /* no zero block */
    if (pusty_blok(h)) {
        *koniec = 1;
        return zakoncz(s);
    }
    if (!suma_dobra(h))
        return ROZP_SUMA;
    if (!(memcmp(h + 257, "ustar\0" "00", 8) == 0 || memcmp(h + 257, "ustar  \0", 8) == 0))
        return ROZP_NAGLOWEK;
    typ = (char)h[156];
    rozmiar = osemkowo(h + 124, 12);
    tryb = osemkowo(h + 100, 8);
    if (rozmiar < 0 || tryb < 0)
        return ROZP_NAGLOWEK;
    if ((typ == '0' || typ == '\0') && s->rozmiar >= 0)
        rozmiar = s->rozmiar;
    if ((unsigned long long)rozmiar > s->p->maks)
        return ROZP_LIMIT;
    if (typ == 'L' || typ == 'x' || typ == 'g')
        return dodatek(s, typ, (uint64_t)rozmiar);
    katalog = typ == '5';
    r = nazwa_wpisu(s, h, katalog, rel, &poza);
    s->dluga[0] = '\0';
    s->rozmiar = -1;
    if (r != ROZP_OK)
        return r;
    if (poza)
        return dane_wpisu(s, (uint64_t)rozmiar, NULL);
    if (typ != '0' && typ != '\0' && typ != '5')
        return ROZP_TYP; /* links, devices, FIFOs, sparse files … */
    if (katalog && rozmiar != 0)
        return ROZP_NAGLOWEK;
    if (rel[0] != '\0' && (r = nowa_nazwa(s, rel, katalog)) != ROZP_OK)
        return r;
    s->miejsce += ((uint64_t)rozmiar + 4095) / 4096 * 4096;
    {
        struct rozp_wpis w = { rel, katalog, !katalog && (tryb & 0111) != 0, NULL, 0, 0, (uint64_t)rozmiar };
        if (s->o != NULL && rozmiar == 0 && s->o->wpis(s->o->u, &w) != 0)
            return ROZP_ODMOWA;
        return dane_wpisu(s, (uint64_t)rozmiar, s->o != NULL ? &w : NULL);
    }
}

/* The whole package once, from the gzip member at [od, od + n). */
static int przejdz(const struct rozp_paczka *p, uint64_t od, uint64_t n, const struct rozp_odbior *o, uint64_t *miejsce)
{
    struct stan s = { gzip_otworz(&p->z, od, n, p->maks), p, o, NULL, 0, "", -1, 0, NULL };
    int koniec = 0, r = ROZP_OK, wpisy = 0;
    s.nazwy = malloc(sizeof *s.nazwy * ROZP_WPISY_MAKS);
    s.kawalek = malloc(KAWALEK);
    if (s.g == NULL || s.nazwy == NULL || s.kawalek == NULL)
        r = ROZP_LIMIT;
    while (r == ROZP_OK && !koniec) {
        if (++wpisy > 2 * ROZP_WPISY_MAKS + 2)
            r = ROZP_LIMIT;
        else
            r = wpis(&s, &koniec);
    }
    gzip_zamknij(s.g);
    free(s.nazwy);
    free(s.kawalek);
    *miejsce = s.miejsce;
    return r;
}

int rozpakuj(const struct rozp_paczka *p, const struct rozp_odbior *o)
{
    uint64_t od = 0, n = p->z.n, miejsce;
    int r;
    if (p->katalog == NULL || !rozpakuj_nazwa_dobra(p->katalog))
        return ROZP_NAZWA;
    if (p->rodzaj == ROZP_DEB && (r = rozpakuj_deb(&p->z, &od, &n)) != ROZP_OK)
        return r;
    r = przejdz(p, od, n, NULL, &miejsce); /* the rules first: nothing is written of a bad package */
    if (r != ROZP_OK || o == NULL)
        return r;
    if (o->miejsce != NULL && o->miejsce(o->u, miejsce) != 0)
        return ROZP_ODMOWA;
    return przejdz(p, od, n, o, &miejsce);
}
