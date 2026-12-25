/* libFuzzer harness for writing onto a USB stick (k1_zapis.c: FAT16, FAT32, exFAT; 0.30.0, ADR 0116): the input is a whole
 * "stick", as in fuzz_wolumin. Whatever it holds, making a folder and files in it, deleting what is there and closing must
 * end (no hang) and never read or write outside the stick (the functions abort). The first byte chooses: the input as it
 * is, or with a boot sector (exFAT: also the map of clusters and the table of capital letters) that fits its size. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"
#include "k1_wolumin.h"
#include "k1_zapis.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#define NAJWIECEJ (1u << 18)
static uint8_t dane[NAJWIECEJ];
static size_t rozmiar;
static struct k1_zapis z;
static struct k1_wolumin v;

static int czytaj(void *ctx, uint64_t od, void *buf, uint32_t n)
{
    (void)ctx;
    if (od > rozmiar || n > rozmiar - od)
        abort();
    memcpy(buf, dane + od, n);
    return 0;
}

static int pisz(void *ctx, uint64_t od, const void *buf, uint32_t n)
{
    (void)ctx;
    if (od > rozmiar || n > rozmiar - od)
        abort();
    memcpy(dane + od, buf, n);
    return 0;
}

static int synchronizuj(void *ctx)
{
    (void)ctx;
    return 0;
}

static void fat(uint8_t *b, int typ)
{
    uint32_t sektorow = (uint32_t)(rozmiar / 512);
    b[0] = 0xeb;
    k1_z16(b + 11, 512);
    b[13] = 1;
    k1_z16(b + 14, 2);
    b[16] = 2;
    k1_z32(b + 32, sektorow);
    if (typ == 32) {
        k1_z32(b + 36, 6);
        k1_z32(b + 44, 2);
        k1_z16(b + 48, 1);
    } else { /* FAT16 has at least 4085 clusters: this one lies about its size, the end of it is outside the stick */
        k1_z16(b + 17, 64);
        k1_z16(b + 22, 17);
        k1_z32(b + 32, 2 + 34 + 4 + 4090);
    }
}

static void exfat(uint8_t *b)
{
    uint8_t *k = dane + 32 * 512; /* cluster 2: the root folder; 3: the map; 4: the letters */
    memcpy(b + 3, "EXFAT   ", 8);
    b[0] = 0xeb;
    k1_z32(b + 80, 24);
    k1_z32(b + 84, 8);
    k1_z32(b + 88, 32);
    k1_z32(b + 92, (uint32_t)(rozmiar / 512) - 32);
    k1_z32(b + 96, 2);
    b[108] = 9;
    b[110] = 1;
    k1_z32(dane + 24 * 512 + 16, 0xffffffff);
    memset(k, 0, 64);
    k[0] = 0x81;
    k1_z32(k + 20, 3);
    k1_z64(k + 24, 128);
    k[32] = 0x82;
    k1_z32(k + 52, 4);
    k1_z64(k + 56, 2);
    memset(k + 1024, 0, 2); /* one letter, itself; its sum: 0 */
}

static uint64_t znalezione[4];
static int ile;
static int zbierz(void *ctx, const struct k1_wol_wpis *w)
{
    (void)ctx;
    znalezione[ile++] = w->polozenie;
    return ile == 4;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const uint8_t tresc[3000];
    struct k1_pisak p = { { czytaj, NULL, 0 }, pisz, synchronizuj };
    if (size < 1)
        return 0;
    p.n.rozmiar = rozmiar = size - 1 < NAJWIECEJ ? size - 1 : NAJWIECEJ;
    memcpy(dane, data + 1, rozmiar);
    if (data[0] % 4 != 0 && rozmiar >= 40000) {
        memset(dane, 0, 512);
        dane[510] = 0x55;
        dane[511] = 0xaa;
        if (data[0] % 4 == 3)
            exfat(dane);
        else
            fat(dane, data[0] % 4 == 1 ? 32 : 16);
    }
    if (k1_zapis_otworz(&z, &p) != 0)
        return 0;
    ile = 0;
    if (k1_wolumin_otworz(&v, &p.n) == 0)
        (void)k1_wolumin_folder(&v, NULL, zbierz, NULL);
    if (ile > 0 && data[0] & 0x40) /* into a folder that is there */
        (void)k1_zapis_folder(&z, znalezione, 1, "Nowy", 1);
    else
        (void)k1_zapis_folder(&z, NULL, 0, "Nowy folder o nazwie dłuższej niż jeden wpis", 1800000000);
    const uint64_t droga = z.polozenie;
    for (int i = 0; i < 3; i++)
        if (k1_zapis_plik(&z, &droga, i % 2, "plik.txt", 3000u - (unsigned)i * 1000, 1800000000) == 0)
            (void)k1_zapis_dopisz(&z, tresc, 3000u - (unsigned)i * 1000);
    if (ile > 1)
        (void)k1_zapis_nazwij(&z, &znalezione[--ile], 1, "Inna nazwa");
    for (int i = 0; i < ile; i++)
        (void)k1_zapis_usun(&z, &znalezione[i], 1);
    (void)k1_zapis_usun(&z, &droga, 1);
    (void)k1_zapis_zamknij(&z);
    return 0;
}
