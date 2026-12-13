/* K1 — FROZEN: the announcement's reader exactly as K1 0.21.5 has it (git show k1-v0.21.5:src/wspolne/k1_ogloszenie.c,
 * names prefixed ogl0215 / OGL0215 / sklep0215 / SKLEP0215), for the test of compatibility of the Beta branch (0.22.0 step 3,
 * ADR 0090 pkt 8): K1 up to 0.21.x must refuse every announcement and catalog of the Beta branch, or a laptop that never
 * chose Beta could take one. Never changed — only removed when no K1 older than 0.22 is supported. */
/* K1 — the release announcement. See k1_ogloszenie.h. */
#include "ogloszenie_0215.h"
#include "k1_bajty.h"
#include "k1_komunikat.h"

#include <string.h>

_Static_assert(OGL0215_MAKS == K1_OGL_MAKS_BAJTOW, "AKT_OPIS: wielkość ogłoszenia");

/* The characters a description may hold besides ASCII letters and digits: those the fonts of K1 draw
 * (narzedzia/czcionki.c) and a text needs — the Polish letters and plain punctuation. */
static const uint32_t ZNAKI[] = { ' ', '.', ',', ':', ';', '!', '?', '(', ')', '-', '"', '\'', '/', '%', '+',
                                  0x104, 0x105, 0x106, 0x107, 0x118, 0x119, 0x141, 0x142, 0x143, 0x144, 0xd3, 0xf3,
                                  0x15a, 0x15b, 0x179, 0x17a, 0x17b, 0x17c, 0xb7, 0x2013, 0x2014, 0x2026, 0x201e,
                                  0x201d };

static int znak_dobry(uint32_t z)
{
    size_t i;
    if ((z >= 'a' && z <= 'z') || (z >= 'A' && z <= 'Z') || (z >= '0' && z <= '9'))
        return 1;
    for (i = 0; i < sizeof ZNAKI / sizeof ZNAKI[0]; i++)
        if (ZNAKI[i] == z)
            return 1;
    return 0;
}

/* The next character of UTF-8 at t[*i] (shortest form only), or 0xFFFFFFFF. */
static uint32_t utf8(const unsigned char *t, size_t n, size_t *i)
{
    uint32_t z, min;
    int dalej, k;
    unsigned char c = t[*i];
    if (c < 0x80)
        return (*i)++, c;
    if ((c & 0xE0) == 0xC0)
        z = c & 0x1F, dalej = 1, min = 0x80;
    else if ((c & 0xF0) == 0xE0)
        z = c & 0x0F, dalej = 2, min = 0x800;
    else
        return 0xFFFFFFFFu; /* four bytes: nothing of the table */
    if (n - *i <= (size_t)dalej)
        return 0xFFFFFFFFu;
    for (k = 1; k <= dalej; k++) {
        if ((t[*i + (size_t)k] & 0xC0) != 0x80)
            return 0xFFFFFFFFu;
        z = z << 6 | (t[*i + (size_t)k] & 0x3F);
    }
    if (z < min || (z >= 0xD800 && z <= 0xDFFF))
        return 0xFFFFFFFFu;
    *i += (size_t)dalej + 1;
    return z;
}

static int zawiera(const char *t, size_t n, const char *wzor)
{
    size_t m = strlen(wzor), i, j;
    for (i = 0; i + m <= n; i++) {
        for (j = 0; j < m && (t[i + j] | 0x20) == wzor[j]; j++)
            ;
        if (j == m)
            return 1;
    }
    return 0;
}

int ogl0215_tekst_dobry(const char *t, size_t n)
{
    size_t i = 0;
    if (n == 0 || n > OGL0215_TEKST_MAKS || zawiera(t, n, "://") || zawiera(t, n, "www."))
        return 0;
    while (i < n)
        if (!znak_dobry(utf8((const unsigned char *)t, n, &i)))
            return 0;
    return 1;
}

static int zera(const uint8_t *b, size_t od, size_t do_)
{
    for (; od < do_; od++)
        if (b[od] != 0)
            return 0;
    return 1;
}

/* The rules of the descriptions (both ways): kinds, texts, versions newest first and not newer than the release. */
static int opisy_dobre(const struct ogl0215 *o)
{
    uint32_t i;
    if (o->n > OGL0215_OPISOW_MAKS)
        return 0;
    for (i = 0; i < o->n; i++) {
        const struct ogl0215_opis *d = &o->opis[i];
        if (d->wersja == 0 || d->wersja > (i == 0 ? o->wersja : o->opis[i - 1].wersja - 1))
            return 0;
        if (d->rodzaj == OGL0215_POPRAWKI ? d->dl != 0
                                         : d->rodzaj != OGL0215_OPIS || !ogl0215_tekst_dobry(d->tekst, d->dl))
            return 0;
    }
    return 1;
}

int ogl0215_czytaj(const uint8_t *b, size_t n, struct ogl0215 *o)
{
    size_t p = OGL0215_NAGLOWEK;
    uint32_t i;
    memset(o, 0, sizeof *o);
    if (n < OGL0215_NAGLOWEK + 64 || n > OGL0215_MAKS || memcmp(b, "K1O1", 4) != 0 || (k1_c32(b + 4) != 1 && k1_c32(b + 4) != 2))
        goto zle;
    o->format = k1_c32(b + 4);
    o->podpisano = k1_c64(b + 96);
    o->wersja = k1_c32(b + 8);
    o->flagi = k1_c32(b + 12);
    memcpy(o->wydanie, b + 16, 16);
    o->paczka_bajty = k1_c64(b + 32);
    o->czas = k1_c64(b + 40);
    memcpy(o->sha256, b + 48, 32);
    memcpy(o->klucz_id, b + 80, 8);
    o->n = k1_c32(b + 88);
    o->dl = k1_c32(b + 92);
    if (o->wersja == 0 || o->wersja > 0xffffffu || (o->flagi & ~OGL0215_NOWA_LINIA) != 0 || o->paczka_bajty == 0 ||
        o->paczka_bajty > OGL0215_PACZKA_MAKS || o->n > OGL0215_OPISOW_MAKS || (size_t)o->dl + 64 != n ||
        (o->format == 2) != (o->podpisano != 0) || !zera(b, 104, OGL0215_NAGLOWEK))
        goto zle;
    for (i = 0; i < o->n; i++) {
        struct ogl0215_opis *d = &o->opis[i];
        size_t z;
        if (o->dl - p < 12)
            goto zle;
        d->wersja = k1_c32(b + p);
        d->rodzaj = k1_c32(b + p + 4);
        d->dl = k1_c32(b + p + 8);
        p += 12;
        if (d->dl > OGL0215_TEKST_MAKS || o->dl - p < d->dl)
            goto zle;
        memcpy(d->tekst, b + p, d->dl);
        d->tekst[d->dl] = '\0';
        z = (d->dl + 3u) & ~3u;
        if (o->dl - p < z || !zera(b, p + d->dl, p + z))
            goto zle;
        p += z;
    }
    if (p != o->dl || !opisy_dobre(o))
        goto zle;
    return 0;
zle:
    memset(o, 0, sizeof *o);
    return -1;
}

size_t ogl0215_zbuduj(struct ogl0215 *o, uint8_t *b, size_t maks)
{
    size_t p = OGL0215_NAGLOWEK;
    uint32_t i, format = o->format == 0 ? 1 : o->format;
    if (format > 2 || (format == 2) != (o->podpisano != 0))
        return 0;
    if (o->wersja == 0 || o->wersja > 0xffffffu || (o->flagi & ~OGL0215_NOWA_LINIA) != 0 || o->paczka_bajty == 0 ||
        o->paczka_bajty > OGL0215_PACZKA_MAKS || maks < OGL0215_NAGLOWEK + 64 || !opisy_dobre(o))
        return 0;
    memset(b, 0, OGL0215_NAGLOWEK);
    for (i = 0; i < o->n; i++) {
        const struct ogl0215_opis *d = &o->opis[i];
        size_t z = (d->dl + 3u) & ~3u;
        if (p + 12 + z + 64 > maks || p + 12 + z + 64 > OGL0215_MAKS)
            return 0;
        k1_z32(b + p, d->wersja);
        k1_z32(b + p + 4, d->rodzaj);
        k1_z32(b + p + 8, d->dl);
        memset(b + p + 12, 0, z);
        memcpy(b + p + 12, d->tekst, d->dl);
        p += 12 + z;
    }
    o->dl = (uint32_t)p;
    memcpy(b, "K1O1", 4);
    k1_z32(b + 4, format);
    k1_z64(b + 96, format == 2 ? o->podpisano : 0);
    k1_z32(b + 8, o->wersja);
    k1_z32(b + 12, o->flagi);
    memcpy(b + 16, o->wydanie, 16);
    k1_z64(b + 32, o->paczka_bajty);
    k1_z64(b + 40, o->czas);
    memcpy(b + 48, o->sha256, 32);
    memcpy(b + 80, o->klucz_id, 8);
    k1_z32(b + 88, o->n);
    k1_z32(b + 92, o->dl);
    return p;
}

int ogl0215_swieze(const struct ogl0215 *o, uint64_t teraz)
{
    /* audit 0.16.0 (N4): no time (0) is not "now"; a signing more than OGL0215_PRZED ahead of the time is not fresh */
    return o->format == 2 && o->podpisano != 0 && teraz != 0 && o->podpisano <= teraz + OGL0215_PRZED &&
           (teraz <= o->podpisano || teraz - o->podpisano <= OGL0215_WAZNE);
}

void ogl0215_wybierz(const struct ogl0215 *o, uint32_t dziala, struct ogl0215_wybor *w)
{
    uint32_t i;
    memset(w, 0, sizeof *w);
    for (i = 0; i < o->n && i < OGL0215_OPISOW_MAKS && o->opis[i].wersja > dziala; i++) {
        const struct ogl0215_opis *d = &o->opis[i];
        if (d->rodzaj == OGL0215_POPRAWKI && w->n > 0 && w->w[w->n - 1].rodzaj == OGL0215_POPRAWKI)
            continue; /* fixes one after another: one line, under the newest of them */
        w->w[w->n].wersja = d->wersja;
        w->w[w->n].rodzaj = d->rodzaj == OGL0215_OPIS ? OGL0215_OPIS : OGL0215_POPRAWKI;
        w->w[w->n].tekst = d->rodzaj == OGL0215_OPIS ? d->tekst : OGL0215_ZDANIE_POPRAWEK;
        w->n++;
    }
    w->wczesniejsze = o->n == OGL0215_OPISOW_MAKS && i == o->n;
}
