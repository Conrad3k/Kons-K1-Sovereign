/* K1 bluetooth — SDP: the questions and the reading of the answers (sdp.h). */
#include "sdp.h"

#include <string.h>

#include "bajty.h"

#define PDU_BLAD 0x01
#define PDU_PYTANIE 0x06 /* Service Search Attribute */
#define PDU_ODPOWIEDZ 0x07
#define NAGLOWEK 5
#define ATR_OPISY_HID 0x0206
#define ATR_PRODUCENT 0x0201
#define ATR_PRODUKT 0x0202
#define ATR_WERSJA 0x0203
enum { T_LICZBA = 1, T_NAPIS = 4, T_CIAG = 6 };

void sdp_zacznij(struct sdp_pytanie *p, uint16_t usluga)
{
    p->usluga = usluga;
    p->nr = 0;
    p->dalej[0] = 0;
    p->n = 0;
}

size_t sdp_zapytaj(struct sdp_pytanie *p, uint8_t b[SDP_PYTANIE_MAKS])
{
    size_t n = NAGLOWEK;
    b[0] = PDU_PYTANIE;
    do_be16(b + 1, ++p->nr);
    b[n++] = 0x35; /* a sequence of 3 bytes: one 16-bit number of a service */
    b[n++] = 3;
    b[n++] = 0x19;
    do_be16(b + n, p->usluga);
    n += 2;
    do_be16(b + n, 0x0400); /* at most 1 KiB a part */
    n += 2;
    b[n++] = 0x35; /* the attributes 0x0200–0x0209: both kinds of answers K1 reads */
    b[n++] = 5;
    b[n++] = 0x0A;
    do_be32(b + n, 0x02000209);
    n += 4;
    memcpy(b + n, p->dalej, 1u + p->dalej[0]);
    n += 1u + p->dalej[0];
    do_be16(b + 3, (unsigned)(n - NAGLOWEK));
    return n;
}

int sdp_odpowiedz(struct sdp_pytanie *p, const uint8_t *b, size_t n)
{
    size_t dl, dalej;
    if (n < NAGLOWEK + 3 || b[0] != PDU_ODPOWIEDZ || be16(b + 1) != p->nr || be16(b + 3) != n - NAGLOWEK)
        return -1;
    dl = be16(b + NAGLOWEK);
    b += NAGLOWEK + 2;
    n -= NAGLOWEK + 2;
    if (dl == 0 || dl >= n || dl > sizeof p->lista - p->n)
        return -1; /* a part without a byte would ask for ever */
    dalej = b[dl];
    if (dalej > 16 || n - dl - 1 < dalej)
        return -1;
    memcpy(p->lista + p->n, b, dl);
    p->n += dl;
    memcpy(p->dalej, b + dl, 1 + dalej);
    return dalej == 0;
}

/* One element at b: its type, its data; returns its whole length, 0: cut off or not an element. */
static size_t element(const uint8_t *b, size_t n, int *typ, const uint8_t **d, size_t *dl)
{
    static const uint8_t stale[5] = { 1, 2, 4, 8, 16 };
    size_t nagl = 1;
    if (n < 1)
        return 0;
    *typ = b[0] >> 3;
    switch (b[0] & 7) {
    case 5:
        if (n < 2)
            return 0;
        nagl = 2;
        *dl = b[1];
        break;
    case 6:
        if (n < 3)
            return 0;
        nagl = 3;
        *dl = be16(b + 1);
        break;
    case 7:
        if (n < 5)
            return 0;
        nagl = 5;
        *dl = be32(b + 1);
        break;
    default:
        *dl = *typ == 0 ? 0 : stale[b[0] & 7];
        break;
    }
    if (*dl > n - nagl)
        return 0;
    *d = b + nagl;
    return nagl + *dl;
}

/* The value of attribute `nr` in the first record that has it: its type, data and length; 0, or -1. The answer: a sequence of
 * records, each a sequence of pairs (a 16-bit number, a value). */
static int atrybut(const struct sdp_pytanie *p, uint16_t nr, int *typ, const uint8_t **d, size_t *dl)
{
    const uint8_t *rek, *b;
    size_t n_rek, n, dl_nr;
    if (element(p->lista, p->n, typ, &rek, &n_rek) == 0 || *typ != T_CIAG)
        return -1;
    while (n_rek > 0) {
        size_t c = element(rek, n_rek, typ, &b, &n);
        if (c == 0 || *typ != T_CIAG)
            return -1;
        while (n > 0) {
            const uint8_t *numer;
            size_t a = element(b, n, typ, &numer, &dl_nr), w;
            if (a == 0 || *typ != T_LICZBA || dl_nr != 2)
                return -1;
            w = element(b + a, n - a, typ, d, dl);
            if (w == 0)
                return -1;
            if (be16(numer) == nr)
                return 0;
            b += a + w;
            n -= a + w;
        }
        rek += c;
        n_rek -= c;
    }
    return -1;
}

int sdp_opis_hid(const struct sdp_pytanie *p, const uint8_t **opis)
{
    const uint8_t *l, *jeden, *rodzaj;
    size_t n, dl, dl_r, c;
    int typ;
    if (atrybut(p, ATR_OPISY_HID, &typ, &l, &n) != 0 || typ != T_CIAG)
        return -1;
    /* a sequence of pairs (its kind, its bytes): the report descriptor is of kind 0x22 */
    while ((c = element(l, n, &typ, &jeden, &dl)) != 0 && typ == T_CIAG) {
        size_t r = element(jeden, dl, &typ, &rodzaj, &dl_r);
        if (r == 0 || typ != T_LICZBA || dl_r != 1)
            return -1;
        if (element(jeden + r, dl - r, &typ, opis, &dl_r) == 0 || typ != T_NAPIS)
            return -1;
        if (rodzaj[0] == 0x22)
            return (int)dl_r;
        l += c;
        n -= c;
    }
    return -1;
}

int sdp_producent(const struct sdp_pytanie *p, uint16_t *producent, uint16_t *produkt, uint16_t *wersja)
{
    const uint8_t *d[3];
    size_t dl;
    int typ;
    for (int i = 0; i < 3; i++)
        if (atrybut(p, (uint16_t)(ATR_PRODUCENT + i), &typ, &d[i], &dl) != 0 || typ != T_LICZBA || dl != 2)
            return -1;
    *producent = be16(d[0]);
    *produkt = be16(d[1]);
    *wersja = be16(d[2]);
    return 0;
}
