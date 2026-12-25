/* K1 — the places on a USB stick where a file system may start. See k1_partycje.h. */
#include "k1_partycje.h"

#include <string.h>

#include "k1_bajty.h"

int k1_nosnik_czytaj(const struct k1_nosnik *n, uint64_t od, void *buf, uint32_t ile)
{
    if (od > n->rozmiar || ile > n->rozmiar - od)
        return NOSNIK_BLAD_USZKODZONY;
    return n->czytaj(n->ctx, od, buf, ile) == 0 ? 0 : NOSNIK_BLAD_ODCZYT;
}

/* The same while looking for a file system: a place beyond the end only means "not here". */
static int zajrzyj(const struct k1_nosnik *n, uint64_t od, void *buf, uint32_t ile)
{
    int r = k1_nosnik_czytaj(n, od, buf, ile);
    return r == 0 || r == NOSNIK_BLAD_ODCZYT ? r : NOSNIK_BLAD_FORMAT;
}

/* GPT (a protective MBR said so): the partitions in its table. */
static int gpt(const struct k1_nosnik *n, int (*proba)(void *, uint64_t), void *ctx)
{
    uint8_t h[512], e[128];
    uint64_t lba;
    uint32_t ile, rozm;
    int r = zajrzyj(n, 512, h, sizeof h);
    if (r != 0 || memcmp(h, "EFI PART", 8) != 0)
        return r != 0 ? r : NOSNIK_BLAD_FORMAT;
    lba = k1_c64(h + 72);
    ile = k1_c32(h + 80);
    rozm = k1_c32(h + 84);
    if (rozm < 128 || rozm > 1024 || rozm % 8 != 0 || lba < 2 || lba > n->rozmiar / 512)
        return NOSNIK_BLAD_FORMAT;
    for (uint32_t i = 0; i < ile && i < 128; i++) {
        uint64_t pierwszy;
        if ((r = zajrzyj(n, lba * 512 + (uint64_t)i * rozm, e, sizeof e)) != 0)
            return r;
        pierwszy = k1_c64(e + 32);
        if (k1_same_zera(e, 16) || pierwszy == 0 || pierwszy > n->rozmiar / 512)
            continue;
        if ((r = proba(ctx, pierwszy * 512)) != NOSNIK_BLAD_FORMAT)
            return r;
    }
    return NOSNIK_BLAD_FORMAT;
}

int k1_partycje_kazda(const struct k1_nosnik *n, int (*proba)(void *ctx, uint64_t start), void *ctx)
{
    uint8_t b[512];
    int r, ochronny = 0;
    if (n->rozmiar < sizeof b)
        return NOSNIK_BLAD_FORMAT;
    if ((r = proba(ctx, 0)) != NOSNIK_BLAD_FORMAT) /* a stick without a partition table ("superfloppy") */
        return r;
    if ((r = zajrzyj(n, 0, b, sizeof b)) != 0)
        return r;
    if (b[510] != 0x55 || b[511] != 0xaa)
        return NOSNIK_BLAD_FORMAT;
    for (int i = 0; i < 4; i++)
        ochronny |= b[446 + 16 * i + 4] == 0xee;
    if (ochronny)
        return gpt(n, proba, ctx);
    for (int i = 0; i < 4; i++) { /* MBR: the four primary partitions (extended ones: not on sticks) */
        const uint8_t *e = b + 446 + 16 * i;
        uint32_t lba = k1_c32(e + 8);
        if (e[4] == 0 || e[4] == 0x05 || e[4] == 0x0f || e[4] == 0x85 || lba == 0)
            continue;
        if ((r = proba(ctx, (uint64_t)lba * 512)) != NOSNIK_BLAD_FORMAT)
            return r;
    }
    return NOSNIK_BLAD_FORMAT;
}
