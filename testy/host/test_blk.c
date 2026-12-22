/* K1 — host tests of one virtio-blk request (0.26.0, src/strefa/blk_prosba.c), the same for every disk of a zone, under
 * ASan/UBSan: what a driver sends works (reads into several pieces, writes, FLUSH, GET_ID, an unknown type); what a broken
 * or hostile one sends is refused — outside the disk (also with a sector near 2^64) or not whole sectors: an I/O error;
 * no header, no place for the status, longer than the limit, a write to a read-only disk: the machine ends. */
#include <string.h>

#include <linux/virtio_blk.h>

#include "blk_prosba.h"
#include "k1_test_host.h"

#define SEKTORY 64u

static uint8_t dysk[SEKTORY * BLK_SEKTOR];
static uint8_t naglowek[BLK_NAGLOWEK], status_b, dane[8 * BLK_SEKTOR];
static uint8_t duze[BLK_ZADANIE_MAKS + BLK_SEKTOR];
static int odczyty, zapisy, oproznienia, wynik; /* wynik: what the disk answers next */

static int czytaj(void *ctx, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl, const char **powod)
{
    EXPECT(ctx == dysk);
    odczyty++;
    if (wynik == BLK_KONIEC)
        *powod = "dysk: koniec";
    if (wynik == 0)
        vq_zapisz(l, 0, dysk + sektor * BLK_SEKTOR, dl);
    return wynik;
}

static int pisz(void *ctx, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl)
{
    (void)ctx;
    zapisy++;
    EXPECT(vq_czytaj(l, BLK_NAGLOWEK, dysk + sektor * BLK_SEKTOR, dl) == dl);
    return wynik;
}

static int oproznij(void *ctx)
{
    (void)ctx;
    oproznienia++;
    return wynik;
}

static uint64_t zwolnione; /* sectors freed so far */

static int zwolnij(void *ctx, uint64_t sektor, uint64_t n)
{
    EXPECT(ctx == dysk && sektor <= SEKTORY && n <= SEKTORY - sektor);
    zwolnione += n;
    return wynik;
}

static const struct blk_dysk rw = { "k1-test-dysk", SEKTORY, czytaj, pisz, oproznij, zwolnij, dysk };
static const struct blk_dysk ro = { "k1-test-dysk-o-dlugiej-nazwie", SEKTORY, czytaj, NULL, NULL, NULL, dysk };

static void dodaj(struct vq_lancuch *l, uint8_t *p, uint32_t dl, int zapis)
{
    l->k[l->n++] = (struct vq_kawalek){ p, dl, zapis };
    if (zapis)
        l->dl_zapis += dl;
    else
        l->n_odczyt++, l->dl_odczyt += dl;
}

/* The chain a driver makes: the header, `dl` bytes of data in two pieces, the status. */
static struct vq_lancuch prosba(uint32_t typ, uint64_t sektor, uint32_t dl, int do_goscia)
{
    struct vq_lancuch l = { 0 };
    uint32_t zero = 0;
    memcpy(naglowek, &typ, 4);
    memcpy(naglowek + 4, &zero, 4);
    memcpy(naglowek + 8, &sektor, 8);
    status_b = 0xaa;
    dodaj(&l, naglowek, sizeof naglowek, 0);
    if (dl > 0)
        dodaj(&l, dane, dl / 3, do_goscia);
    if (dl > 0)
        dodaj(&l, dane + dl / 3, dl - dl / 3, do_goscia);
    dodaj(&l, &status_b, 1, 1);
    return l;
}

/* What the request ends with: the status, or -1 when the machine must end (then nothing was written). */
static int zrob(const struct blk_dysk *d, const struct vq_lancuch *l, uint32_t *n, const char **powod)
{
    *powod = NULL;
    if (blk_prosba(d, l, n, powod) != 0) {
        EXPECT(*powod != NULL && status_b == 0xaa);
        return -1;
    }
    return status_b;
}

static void t_dobre(void)
{
    struct vq_lancuch l;
    const char *p;
    uint32_t n = 0;
    for (size_t i = 0; i < sizeof dysk; i++)
        dysk[i] = (uint8_t)(i * 7 + i / BLK_SEKTOR);
    l = prosba(VIRTIO_BLK_T_IN, 3, 4 * BLK_SEKTOR, 1);
    EXPECT(zrob(&ro, &l, &n, &p) == VIRTIO_BLK_S_OK && n == 4 * BLK_SEKTOR + 1);
    EXPECT(memcmp(dane, dysk + 3 * BLK_SEKTOR, 4 * BLK_SEKTOR) == 0);
    l = prosba(VIRTIO_BLK_T_IN, SEKTORY - 1, BLK_SEKTOR, 1); /* the last sector */
    EXPECT(zrob(&ro, &l, &n, &p) == VIRTIO_BLK_S_OK);
    memset(dane, 0x5c, sizeof dane);
    l = prosba(VIRTIO_BLK_T_OUT, 10, 2 * BLK_SEKTOR, 0);
    EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_OK && n == 1 && zapisy == 1);
    EXPECT(dysk[10 * BLK_SEKTOR] == 0x5c && dysk[12 * BLK_SEKTOR - 1] == 0x5c && dysk[12 * BLK_SEKTOR] != 0x5c);
    l = prosba(VIRTIO_BLK_T_FLUSH, 0, 0, 0);
    EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_OK && oproznienia == 1 && n == 1);
    EXPECT(zrob(&ro, &l, &n, &p) == VIRTIO_BLK_S_OK && oproznienia == 1); /* nothing to keep */
    l = prosba(VIRTIO_BLK_T_GET_ID, 0, 20, 1);
    EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_OK && n == 21 && strcmp((char *)dane, "k1-test-dysk") == 0);
    EXPECT(zrob(&ro, &l, &n, &p) == VIRTIO_BLK_S_OK && memcmp(dane, "k1-test-dysk-o-dlugi", 20) == 0);
    l = prosba(VIRTIO_BLK_T_GET_ID, 0, 5, 1); /* a short place */
    EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_OK && n == 6);
    l = prosba(77, 0, 0, 0);
    EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_UNSUPP && n == 1);
}

static void t_zle(void)
{
    static const struct { uint64_t sektor; uint32_t dl; } poza[] = {
        { SEKTORY, BLK_SEKTOR }, { SEKTORY - 1, 2 * BLK_SEKTOR }, { UINT64_MAX, BLK_SEKTOR },
        { UINT64_MAX / BLK_SEKTOR + 1, BLK_SEKTOR }, { 0, BLK_SEKTOR - 1 }, { 0, 100 },
    };
    struct vq_lancuch l;
    const char *p;
    uint32_t n = 0;
    int o = odczyty, z = zapisy;
    for (size_t i = 0; i < sizeof poza / sizeof poza[0]; i++) {
        l = prosba(VIRTIO_BLK_T_IN, poza[i].sektor, poza[i].dl, 1);
        EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_IOERR && n == 1);
        l = prosba(VIRTIO_BLK_T_OUT, poza[i].sektor, poza[i].dl, 0);
        EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_IOERR);
    }
    EXPECT(odczyty == o && zapisy == z); /* the disk was never asked */
    wynik = BLK_BLAD; /* the disk itself failed */
    l = prosba(VIRTIO_BLK_T_IN, 0, BLK_SEKTOR, 1);
    EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_IOERR && n == 1);
    l = prosba(VIRTIO_BLK_T_FLUSH, 0, 0, 0);
    EXPECT(zrob(&rw, &l, &n, &p) == VIRTIO_BLK_S_IOERR);
    wynik = BLK_KONIEC;
    l = prosba(VIRTIO_BLK_T_IN, 0, BLK_SEKTOR, 1);
    EXPECT(zrob(&rw, &l, &n, &p) == -1 && strcmp(p, "dysk: koniec") == 0);
    wynik = 0;
}

static void t_wrogie(void)
{
    struct vq_lancuch l = prosba(VIRTIO_BLK_T_OUT, 0, BLK_SEKTOR, 0);
    const char *p;
    uint32_t n = 0;
    EXPECT(zrob(&ro, &l, &n, &p) == -1 && strstr(p, "tylko do odczytu") != NULL);
    l = (struct vq_lancuch){ 0 }; /* a short header; no header; no place for the status */
    dodaj(&l, naglowek, sizeof naglowek - 1, 0), dodaj(&l, &status_b, 1, 1);
    EXPECT(zrob(&rw, &l, &n, &p) == -1);
    l = (struct vq_lancuch){ 0 };
    dodaj(&l, dane, BLK_SEKTOR, 1);
    EXPECT(zrob(&rw, &l, &n, &p) == -1);
    l = (struct vq_lancuch){ 0 };
    dodaj(&l, naglowek, sizeof naglowek, 0);
    EXPECT(zrob(&rw, &l, &n, &p) == -1);
    l = prosba(VIRTIO_BLK_T_IN, 0, 0, 0); /* longer than the limit, both ways */
    l.k[1] = (struct vq_kawalek){ duze, sizeof duze, 1 };
    l.k[2] = (struct vq_kawalek){ &status_b, 1, 1 }, l.n = 3, l.dl_zapis = sizeof duze + 1;
    EXPECT(zrob(&rw, &l, &n, &p) == -1 && strstr(p, "dłuższy niż limit") != NULL);
    l = prosba(VIRTIO_BLK_T_OUT, 0, 0, 0);
    l.k[2] = l.k[1], l.k[1] = (struct vq_kawalek){ duze, sizeof duze, 0 }, l.n = 3, l.n_odczyt = 2, l.dl_odczyt += sizeof duze;
    EXPECT(zrob(&rw, &l, &n, &p) == -1 && strstr(p, "dłuższy niż limit") != NULL);
}

/* DISCARD (0.27.0, ADR 0099): `n` ranges as the driver writes them. */
static int zwolnij_zakresy(const struct blk_dysk *d, const struct virtio_blk_discard_write_zeroes *z, uint32_t bajty)
{
    struct vq_lancuch l = prosba(VIRTIO_BLK_T_DISCARD, 0, bajty, 0);
    const char *p;
    uint32_t n = 0;
    int s;
    memcpy(dane, z, bajty);
    s = zrob(d, &l, &n, &p);
    EXPECT(n == 1);
    return s;
}

static void t_zwalnianie(void)
{
    struct virtio_blk_discard_write_zeroes z[BLK_ZWOLNIENIA + 1] = { { 8, 16, 0 }, { SEKTORY, 0, 0 }, { 0, SEKTORY, 0 } };
    EXPECT(zwolnij_zakresy(&rw, z, sizeof z[0]) == VIRTIO_BLK_S_OK && zwolnione == 16);
    EXPECT(zwolnij_zakresy(&rw, z, 3 * sizeof z[0]) == VIRTIO_BLK_S_OK && zwolnione == 32 + SEKTORY);
    zwolnione = 0;
    EXPECT(zwolnij_zakresy(&ro, z, sizeof z[0]) == VIRTIO_BLK_S_UNSUPP); /* a disk that does not offer it */
    /* no range, a part of one, too many: an error, nothing done */
    EXPECT(zwolnij_zakresy(&rw, z, 0) == VIRTIO_BLK_S_IOERR && zwolnij_zakresy(&rw, z, 24) == VIRTIO_BLK_S_IOERR);
    EXPECT(zwolnij_zakresy(&rw, z, sizeof z) == VIRTIO_BLK_S_IOERR && zwolnione == 0);
    /* the second range outside the disk: the first is not done either */
    z[1] = (struct virtio_blk_discard_write_zeroes){ SEKTORY - 1, 2, 0 };
    EXPECT(zwolnij_zakresy(&rw, z, 2 * sizeof z[0]) == VIRTIO_BLK_S_IOERR);
    z[1] = (struct virtio_blk_discard_write_zeroes){ UINT64_MAX, UINT32_MAX, 0 };
    EXPECT(zwolnij_zakresy(&rw, z, 2 * sizeof z[0]) == VIRTIO_BLK_S_IOERR);
    z[1] = (struct virtio_blk_discard_write_zeroes){ 0, 8, 1 }; /* a flag: unsupported, also only in the second */
    EXPECT(zwolnij_zakresy(&rw, z, 2 * sizeof z[0]) == VIRTIO_BLK_S_UNSUPP && zwolnione == 0);
    wynik = BLK_BLAD; /* the disk failed */
    EXPECT(zwolnij_zakresy(&rw, z, sizeof z[0]) == VIRTIO_BLK_S_IOERR);
    wynik = 0;
}

int main(void)
{
    t_dobre();
    t_zwalnianie();
    t_zle();
    t_wrogie();
    return K1_TEST_KONIEC("test_blk");
}
