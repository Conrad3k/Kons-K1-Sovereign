/* libFuzzer harness for the common reader of a USB stick (k1_wolumin.c: exFAT, NTFS, FAT; 0.30.0, ADR 0116): the input is a
 * whole "stick". Whatever it holds, opening it, its label, two levels of folders and the start and the middle of files must
 * end (no hang), never read outside the stick (the read function aborts) and give only valid K1 names. Without a seed the
 * boot sectors of exFAT and NTFS are put together from the input, so that the rest of it is their tables. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"
#include "k1_wolumin.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#define NAJWIECEJ (1u << 20)
static uint8_t dane[NAJWIECEJ];
static size_t rozmiar;
static struct k1_wolumin v;

static int czytaj(void *ctx, uint64_t od, void *buf, uint32_t n)
{
    (void)ctx;
    if (od > rozmiar || n > rozmiar - od)
        abort(); /* the readers must check the bounds themselves */
    memcpy(buf, dane + od, n);
    return 0;
}

static int nic(void *ctx, const void *buf, uint32_t n)
{
    (void)ctx;
    (void)buf;
    (void)n;
    return 0;
}

static int kazdy(void *ctx, const struct k1_wol_wpis *w)
{
    int *ile = ctx;
    if (!k1_dok_nazwa_poprawna(w->nazwa, strlen(w->nazwa)) || w->czas < 0)
        abort();
    if (++*ile > 32)
        return 1;
    if (!w->folder) {
        (void)k1_wolumin_czytaj(&v, &w->plik, 0, 1u << 14, nic, NULL);
        (void)k1_wolumin_czytaj(&v, &w->plik, w->plik.rozmiar / 2, 1u << 14, nic, NULL);
        (void)k1_wolumin_czytaj(&v, &w->plik, w->plik.rozmiar / 5, 1u << 14, nic, NULL);
    }
    return 0;
}

static struct k1_wol_plik foldery[8];
static int n_folderow;
static int do_folderow(void *ctx, const struct k1_wol_wpis *w)
{
    if (w->folder && n_folderow < 8)
        foldery[n_folderow++] = w->plik;
    return kazdy(ctx, w);
}

/* NTFS: marks a block as whole (its fixups), as a record of the MFT or a block of an index. */
static void calosc(uint8_t *b, const char znak[4])
{
    memcpy(b, znak, 4);
    k1_z16(b + 4, 48);
    k1_z16(b + 6, 3);
    memcpy(b + 510, b + 48, 2);
    memcpy(b + 1022, b + 48, 2);
}

static void rekordy(void)
{
    uint8_t *m = dane + 1024, *a = m + 56;
    uint32_t ile = (uint32_t)(rozmiar / 1024 / 2); /* half of the stick: records, the other half: blocks of folders */
    k1_z16(m + 20, 56);
    k1_z16(m + 22, 1);
    memset(a, 0, 80);
    k1_z32(a, 0x80); /* $MFT: $DATA, one run of clusters from the second on */
    k1_z32(a + 4, 72);
    a[8] = 1;
    k1_z64(a + 24, ile * 2 - 1);
    k1_z16(a + 32, 64);
    k1_z64(a + 48, ile * 1024ull);
    k1_z64(a + 56, ile * 1024ull);
    a[64] = 0x12;
    k1_z16(a + 65, (uint16_t)(ile * 2));
    a[67] = 2;
    k1_z32(a + 72, 0xffffffffu);
    calosc(m, "FILE");
    for (uint32_t i = 1; i < ile; i++) {
        k1_z16(m + i * 1024 + 20, 56);
        m[i * 1024 + 22] |= 1;
        calosc(m + i * 1024, "FILE");
    }
    for (uint32_t i = 1 + ile; (i + 1) * 1024 <= rozmiar; i++)
        calosc(dane + i * 1024, "INDX");
}

/* The first byte of the input chooses: as it is, or with a boot sector of exFAT / NTFS that fits its size. */
static void sektor(int co)
{
    uint8_t *b = dane;
    if (co == 0 || rozmiar < 32768)
        return;
    memset(b, 0, 512);
    b[0] = 0xeb;
    b[510] = 0x55;
    b[511] = 0xaa;
    if (co == 1) {
        memcpy(b + 3, "EXFAT   ", 8);
        k1_z32(b + 80, 24);
        k1_z32(b + 84, 8);
        k1_z32(b + 88, 32);
        k1_z32(b + 92, (uint32_t)((rozmiar - 16384) / 512));
        k1_z32(b + 96, 2);
        b[108] = 9;
        b[110] = 1;
    } else {
        memcpy(b + 3, "NTFS    ", 8);
        k1_z16(b + 11, 512);
        b[13] = 1;
        k1_z64(b + 40, rozmiar / 512);
        k1_z64(b + 48, 2);
        b[64] = (uint8_t)-10;
        rekordy();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct k1_nosnik n = { czytaj, NULL, 0 };
    char nazwa[K1_DOK_NAZWA];
    int ile = 0;
    if (size < 1)
        return 0;
    n.rozmiar = rozmiar = size - 1 < NAJWIECEJ ? size - 1 : NAJWIECEJ;
    memcpy(dane, data + 1, rozmiar);
    sektor(data[0] % 3);
    n_folderow = 0;
    if (k1_wolumin_otworz(&v, &n) != 0)
        return 0;
    if (k1_wolumin_etykieta(&v, nazwa) == 0 && nazwa[0] && !k1_dok_nazwa_poprawna(nazwa, strlen(nazwa)))
        abort();
    (void)k1_wolumin_folder(&v, NULL, do_folderow, &ile);
    for (int i = 0; i < n_folderow; i++) {
        ile = 0;
        (void)k1_wolumin_folder(&v, &foldery[i], kazdy, &ile);
    }
    return 0;
}
