/* K1 bluetooth — the check of a HID report descriptor (hid_opis.h). */
#include "hid_opis.h"

#include <string.h>

#define ZBIORY_MAKS 8
#define STOS_MAKS 4
#define BITY_MAKS (8u * (HID_RAPORT_MAKS - 1))

struct stan { /* the "global" items: what stays until the next one of its kind */
    uint32_t strona, rozmiar, ile;
    uint8_t numer;
};

/* Main items (type 0) */
enum { M_WEJSCIE = 8, M_WYJSCIE = 9, M_ZBIOR = 10, M_CECHA = 11, M_KONIEC_ZBIORU = 12 };
/* Global items (type 1) */
enum { G_STRONA = 0, G_ROZMIAR = 7, G_NUMER = 8, G_ILE = 9, G_NA_STOS = 10, G_ZE_STOSU = 11 };

struct czytnik {
    struct stan s, stos[STOS_MAKS];
    int na_stosie, glebokosc;
    uint32_t uzycie;             /* the last Usage before a collection, with its page */
    uint32_t bity[3][256];       /* of the input, output and feature report of each number */
    struct hid_opis *o;
};

static int globalny(struct czytnik *c, unsigned co, uint32_t v)
{
    switch (co) {
    case G_STRONA:
        c->s.strona = v;
        return 0;
    case G_ROZMIAR:
        c->s.rozmiar = v;
        return v <= 256 ? 0 : -1; /* the kernel's own limit */
    case G_NUMER:
        c->s.numer = (uint8_t)v;
        c->o->numery = 1;
        return v >= 1 && v <= 255 ? 0 : -1;
    case G_ILE:
        c->s.ile = v;
        return v <= BITY_MAKS ? 0 : -1;
    case G_NA_STOS:
        if (c->na_stosie == STOS_MAKS)
            return -1;
        c->stos[c->na_stosie++] = c->s;
        return 0;
    case G_ZE_STOSU:
        if (c->na_stosie == 0)
            return -1;
        c->s = c->stos[--c->na_stosie];
        return 0;
    default:
        return 0;
    }
}

static int glowny(struct czytnik *c, unsigned co, uint32_t v)
{
    unsigned rodzaj = co == M_WEJSCIE ? 0 : co == M_WYJSCIE ? 1 : 2;
    if (co == M_ZBIOR) {
        if (++c->glebokosc > ZBIORY_MAKS)
            return -1;
        if (v == 1) { /* an application: what the device is (Generic Desktop, Digitizers) */
            c->o->klawiatura |= c->uzycie == 0x10006 || c->uzycie == 0x10007;
            c->o->mysz |= c->uzycie == 0x10002 || c->uzycie == 0x10001;
            c->o->dotyk |= c->uzycie == 0xD0005;
        }
        return 0;
    }
    if (co == M_KONIEC_ZBIORU)
        return --c->glebokosc < 0 ? -1 : 0;
    if (co != M_WEJSCIE && co != M_WYJSCIE && co != M_CECHA)
        return 0;
    /* both at most 2040 and 256: no overflow */
    c->bity[rodzaj][c->s.numer] += c->s.ile * c->s.rozmiar;
    return c->bity[rodzaj][c->s.numer] <= BITY_MAKS && c->glebokosc > 0 ? 0 : -1;
}

int hid_opis_sprawdz(const uint8_t *b, size_t n, struct hid_opis *o)
{
    struct czytnik c = { .o = o };
    int wejscia = 0;
    memset(o, 0, sizeof *o);
    if (n == 0 || n > HID_OPIS_MAKS)
        return -1;
    for (size_t i = 0; i < n;) {
        unsigned dl = b[i] & 3, typ = b[i] >> 2 & 3, co = b[i] >> 4;
        uint32_t v = 0;
        dl = dl == 3 ? 4 : dl;
        if (b[i] == 0xFE || dl > n - i - 1) /* a long item: reserved, nobody uses it */
            return -1;
        for (unsigned j = 0; j < dl; j++)
            v |= (uint32_t)b[i + 1 + j] << (8 * j);
        i += 1 + dl;
        if (typ == 1 && globalny(&c, co, v) != 0)
            return -1;
        if (typ == 2 && co == 0) /* Usage: with its own page when it has 4 bytes */
            c.uzycie = dl == 4 ? v : c.s.strona << 16 | (v & 0xFFFF);
        if (typ == 0) {
            if (glowny(&c, co, v) != 0)
                return -1;
            c.uzycie = 0;
        }
    }
    for (int i = 0; i < 256; i++) {
        o->dl[i] = (uint16_t)((c.bity[0][i] + 7) / 8);
        wejscia += o->dl[i] > 0;
        if (o->numery && i == 0 && (c.bity[0][0] | c.bity[1][0] | c.bity[2][0]) != 0)
            return -1; /* some reports with a number, some without: no way to tell them apart */
    }
    return c.glebokosc == 0 && wejscia > 0 ? 0 : -1;
}
