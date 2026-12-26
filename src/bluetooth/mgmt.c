/* K1 bluetooth — the kernel's management interface: packing and unpacking (mgmt.h). */
#include "mgmt.h"

#include <string.h>

#include "bajty.h"

#define OPIS_KARTY_DL 280 /* struct mgmt_rp_read_info */

int mgmt_adres_klucza(const uint8_t *b, struct k1_bt_adres *a)
{
    if (b[6] > K1_BT_ADR_MAKS)
        return -1;
    memcpy(a->b, b, 6);
    a->typ = b[6];
    return 0;
}

/* The events that begin with the address of a device: the bytes that follow it at least, whether a description of a given
 * length (2 bytes, then the bytes) ends it. */
static const struct {
    uint16_t kod;
    uint8_t reszta, opis;
} z_adresem[] = {
    { MGMT_Z_POLACZONE, 6, 1 }, { MGMT_Z_ROZLACZONE, 1, 0 }, { MGMT_Z_BEZ_POLACZENIA, 1, 0 }, { MGMT_Z_PIN, 1, 0 },
    { MGMT_Z_KOD, 5, 0 },       { MGMT_Z_HASLO, 0, 0 },      { MGMT_Z_ODMOWA, 1, 0 },         { MGMT_Z_ZNALEZIONE, 7, 1 },
    { MGMT_Z_WPISZ, 5, 0 },
};

/* What follows the address (`b`, `n` bytes — at least the row's `reszta`). */
static int po_adresie(struct mgmt_zdarzenie *z, const uint8_t *b, size_t n, int opis)
{
    size_t przed = 0;
    if (z->kod == MGMT_Z_ZNALEZIONE) {
        z->rssi = (int8_t)b[0];
        z->flagi = le32(b + 1);
        przed = 5;
    } else if (z->kod == MGMT_Z_POLACZONE) {
        z->flagi = le32(b);
        przed = 4;
    } else if (z->kod == MGMT_Z_KOD) {
        z->podpowiedz = b[0];
        z->kod_parowania = le32(b + 1);
    } else if (z->kod == MGMT_Z_WPISZ) {
        z->kod_parowania = le32(b);
        z->podpowiedz = b[4];
    } else if (z->kod == MGMT_Z_PIN) {
        z->podpowiedz = b[0];
    } else if (n > 0) {
        z->wynik = b[0];
    }
    if (opis) {
        z->dl = le16(b + przed);
        z->dane = b + przed + 2;
        return n - przed - 2 >= z->dl ? 0 : -1;
    }
    return z->kod_parowania <= K1_BT_KOD_MAKS ? 0 : -1;
}

/* A new key: 1 byte (worth remembering), then the key as LOAD_* takes it. */
static int klucz(struct mgmt_zdarzenie *z, const uint8_t *b, size_t n, size_t dl)
{
    if (n < 1 + dl)
        return -1;
    z->podpowiedz = b[0];
    z->dane = b + 1;
    z->dl = dl;
    z->ma_adres = 1;
    return mgmt_adres_klucza(z->dane, &z->adres);
}

int mgmt_czytaj(const uint8_t *b, size_t n, struct mgmt_zdarzenie *z)
{
    memset(z, 0, sizeof *z);
    if (n < MGMT_NAGLOWEK || n - MGMT_NAGLOWEK != le16(b + 4))
        return -1;
    z->kod = le16(b);
    z->karta = le16(b + 2);
    b += MGMT_NAGLOWEK;
    n -= MGMT_NAGLOWEK;
    for (size_t i = 0; i < sizeof z_adresem / sizeof z_adresem[0]; i++)
        if (z_adresem[i].kod == z->kod) {
            if (n < 7u + z_adresem[i].reszta || mgmt_adres_klucza(b, &z->adres) != 0)
                return -1;
            z->ma_adres = 1;
            return po_adresie(z, b + 7, n - 7, z_adresem[i].opis);
        }
    switch (z->kod) {
    case MGMT_Z_WYNIK:
    case MGMT_Z_STAN:
        if (n < 3)
            return -1;
        z->polecenie = le16(b);
        z->wynik = b[2];
        z->dane = b + 3;
        z->dl = n - 3;
        return 0;
    case MGMT_Z_USTAWIENIA:
        if (n < 4)
            return -1;
        z->flagi = le32(b);
        return 0;
    case MGMT_Z_SZUKANIE:
        if (n < 2)
            return -1;
        z->podpowiedz = b[1];
        return 0;
    case MGMT_Z_KLUCZ:
        return klucz(z, b, n, MGMT_KLUCZ_DL);
    case MGMT_Z_KLUCZ_LE:
        return klucz(z, b, n, MGMT_LTK_DL);
    case MGMT_Z_TOZSAMOSC:
        if (n < 7)
            return -1;
        memcpy(z->losowy, b + 1, 6);
        z->podpowiedz = b[0];
        z->dane = b + 7;
        z->dl = MGMT_IRK_DL;
        z->ma_adres = 1;
        return n - 7 < MGMT_IRK_DL ? -1 : mgmt_adres_klucza(z->dane, &z->adres);
    default:
        return 0;
    }
}

int mgmt_opis_karty(const uint8_t *b, size_t n, struct mgmt_karta *k)
{
    if (n < OPIS_KARTY_DL)
        return -1;
    k->wersja = b[6];
    k->producent = le16(b + 7);
    k->umie = le32(b + 9);
    k->ustawione = le32(b + 13);
    return 0;
}

int mgmt_karta_z_listy(const uint8_t *b, size_t n, int i)
{
    if (n < 2 || i < 0 || i >= le16(b) || n < 4 + 2 * (size_t)i)
        return -1;
    return le16(b + 2 + 2 * i);
}

size_t mgmt_polecenie(uint8_t *b, uint16_t kod, uint16_t karta, const void *dane, size_t n)
{
    do_le16(b, kod);
    do_le16(b + 2, karta);
    do_le16(b + 4, (unsigned)n);
    if (n > 0)
        memcpy(b + MGMT_NAGLOWEK, dane, n);
    return MGMT_NAGLOWEK + n;
}

void mgmt_adres(uint8_t b[7], const struct k1_bt_adres *a)
{
    memcpy(b, a->b, 6);
    b[6] = a->typ;
}
