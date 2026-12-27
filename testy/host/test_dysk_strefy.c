/* Host test of the disk of a zone that remembers (0.10.0 step 5, src/strefa/dysk.c): the cache of pieces over a source
 * in memory that plays skarbiec (with pieces it never saw: the empty disk) — random reads and writes against a model,
 * more pieces than the cache holds, FLUSH saves everything (and only then), a whole piece written is not read first,
 * the edges of the disk and past them, a source that fails (an error, never wrong data; the dirty piece stays), the
 * order of saving; what the guest freed (0.27.0, ADR 0099): whole pieces only, deleted once, nothing of them saved. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dysk.h"
#include "k1_test_host.h"

#define KAWALKI 1024u /* 64 MiB */

static uint8_t *zrodlo;   /* skarbiec + the empty disk: what was saved */
static uint8_t *wzorzec;  /* what the guest must see */
static int zle_wczytaj = -1, zle_zapisz = -1;
static unsigned wczytan, zapisan, paczek;
static uint32_t ostatni_zapis[DYSK_PAMIEC * 2];
static unsigned n_zapisow;

static int wczytaj(void *ctx, uint32_t nr, uint8_t *buf)
{
    (void)ctx;
    if ((int)nr == zle_wczytaj)
        return -1;
    wczytan++;
    memcpy(buf, zrodlo + (size_t)nr * DYSK_KAWALEK, DYSK_KAWALEK);
    return 0;
}

static void zapisz(void *ctx, struct dysk_zapis *z, int n)
{
    (void)ctx;
    EXPECT(n >= 1 && n <= DYSK_PACZKA);
    paczek++;
    for (int i = 0; i < n; i++) {
        z[i].wynik = (int)z[i].nr == zle_zapisz || zle_zapisz == -2 ? -1 : 0; /* -2: every save fails */
        if (z[i].wynik != 0)
            continue;
        zapisan++;
        if (n_zapisow < sizeof ostatni_zapis / sizeof ostatni_zapis[0])
            ostatni_zapis[n_zapisow++] = z[i].nr;
        memcpy(zrodlo + (size_t)z[i].nr * DYSK_KAWALEK, z[i].dane, DYSK_KAWALEK);
    }
}

/* the empty disk under the pieces, 0x11; which pieces skarbiec keeps */
static uint8_t jest[KAWALKI];
static int zle_usun;
static unsigned usuniec, paczek_usun;

static int wczytaj_pamietane(void *ctx, uint32_t nr, uint8_t *buf)
{
    if (jest[nr])
        return wczytaj(ctx, nr, buf);
    memset(buf, 0x11, DYSK_KAWALEK);
    return 1;
}

static void zapisz_pamietane(void *ctx, struct dysk_zapis *z, int n)
{
    zapisz(ctx, z, n);
    for (int i = 0; i < n; i++)
        if (z[i].wynik == 0)
            jest[z[i].nr] = 1;
}

static int usun(void *ctx, const uint32_t *nr, int n)
{
    (void)ctx;
    EXPECT(n >= 1 && n <= DYSK_PACZKA);
    paczek_usun++;
    if (zle_usun)
        return -1;
    for (int i = 0; i < n; i++)
        usuniec++, jest[nr[i]] = 0;
    return 0;
}

static void t_zwalnianie(uint8_t *buf, uint8_t *wyn)
{
    static struct dysk d;
    const uint64_t na = DYSK_KAWALEK / DYSK_SEKTOR;
    struct dysk_zrodlo z = { NULL, wczytaj_pamietane, zapisz_pamietane, usun };
    memset(jest, 0, sizeof jest);
    EXPECT(dysk_start(&d, KAWALKI, z) == 0);
    for (uint64_t i = 0; i < 40; i++)
        EXPECT(dysk_pisz(&d, (100 + i) * na, buf, DYSK_KAWALEK) == 0);
    EXPECT(dysk_oproznij(&d) == 0 && jest[100] && jest[139]);
    /* pieces 101..138 whole; 100 and 139 only partly: they stay. Two of them dirty again: not saved any more */
    EXPECT(dysk_pisz(&d, 110 * na, buf, DYSK_SEKTOR) == 0 && dysk_pisz(&d, 111 * na, buf, DYSK_SEKTOR) == 0);
    EXPECT(dysk_zwolnij(&d, 100 * na + 1, 40 * na - 2) == 0 && usuniec == 38 && paczek_usun == 3 && d.zwolnione == 38);
    EXPECT(jest[100] && !jest[101] && !jest[138] && jest[139] && dysk_brudne(&d) == 0);
    EXPECT(dysk_czytaj(&d, 100 * na, wyn, DYSK_KAWALEK) == 0 && memcmp(wyn, buf, DYSK_KAWALEK) == 0);
    EXPECT(dysk_czytaj(&d, 110 * na, wyn, DYSK_KAWALEK) == 0 && wyn[0] == 0x11 && wyn[DYSK_KAWALEK - 1] == 0x11);
    /* again: known to be empty, nothing asked; a piece only read from the empty disk — neither */
    EXPECT(dysk_zwolnij(&d, 100 * na + 1, 40 * na - 2) == 0 && usuniec == 38);
    EXPECT(dysk_czytaj(&d, 700 * na, wyn, DYSK_SEKTOR) == 0 && dysk_zwolnij(&d, 700 * na, na) == 0 && usuniec == 38);
    /* written after it was freed: kept again, and freed again */
    EXPECT(dysk_pisz(&d, 120 * na, buf, DYSK_KAWALEK) == 0 && dysk_oproznij(&d) == 0 && jest[120]);
    EXPECT(dysk_zwolnij(&d, 120 * na, na) == 0 && usuniec == 39 && !jest[120]);
    /* nothing whole inside, nothing at all, past the end, and a source that fails (tried again the next time) */
    EXPECT(dysk_zwolnij(&d, 100 * na + 1, na) == 0 && dysk_zwolnij(&d, 5, 0) == 0 && usuniec == 39);
    EXPECT(dysk_zwolnij(&d, d.sektory, 0) == 0 && dysk_zwolnij(&d, d.sektory - na, na + 1) == -1);
    EXPECT(dysk_zwolnij(&d, UINT64_MAX, 2) == -1 && dysk_zwolnij(&d, 1, UINT64_MAX) == -1 && usuniec == 39);
    zle_usun = 1;
    EXPECT(dysk_zwolnij(&d, 139 * na, na) == -1 && d.bledy == 1);
    zle_usun = 0;
    EXPECT(dysk_zwolnij(&d, 139 * na, na) == 0 && usuniec == 40 && !jest[139]);
    dysk_koniec(&d);
}

static uint64_t los = 88172645463325252ull;
static uint64_t losowa(void)
{
    los ^= los << 13;
    los ^= los >> 7;
    los ^= los << 17;
    return los;
}

int main(void)
{
    static struct dysk d;
    static uint8_t buf[1u << 20], wyn[1u << 20];
    memset(buf, 0x5a, sizeof buf);
    const size_t bajty = (size_t)KAWALKI * DYSK_KAWALEK;
    struct dysk_zrodlo z = { NULL, wczytaj, zapisz, usun };
    int zle = 0;
    zrodlo = malloc(bajty);
    wzorzec = malloc(bajty);
    for (size_t i = 0; i < bajty; i++) /* the empty disk: not zeros, so that a piece read from it is checked */
        zrodlo[i] = wzorzec[i] = (uint8_t)(i * 2654435761u >> 13);
    EXPECT(dysk_start(&d, 0, z) == -1 && dysk_start(&d, K1_STREFA_DYSK_KAWALKI + 1, z) == -1);
    EXPECT(dysk_start(&d, K1_STREFA_DYSK_KAWALKI, z) == 0 && d.sektory == 8u << 20); /* 4 GiB (ADR 0131) */
    dysk_koniec(&d);
    EXPECT(dysk_start(&d, KAWALKI, z) == 0 && d.sektory == (uint64_t)bajty / DYSK_SEKTOR);

    /* random requests (1..2048 sectors) over 64 MiB with a cache of 16 MiB: what is read is always what was written */
    for (int i = 0; i < 4000; i++) {
        uint64_t n = 1 + losowa() % 2048, s = losowa() % (d.sektory - n);
        size_t od = (size_t)s * DYSK_SEKTOR, dl = (size_t)n * DYSK_SEKTOR;
        if (losowa() % 3 == 0) {
            for (size_t k = 0; k < dl; k++)
                buf[k] = (uint8_t)losowa();
            EXPECT(dysk_pisz(&d, s, buf, dl) == 0);
            memcpy(wzorzec + od, buf, dl);
        } else {
            EXPECT(dysk_czytaj(&d, s, wyn, dl) == 0);
            zle += memcmp(wyn, wzorzec + od, dl) != 0;
        }
        if (i % 500 == 499)
            EXPECT(dysk_oproznij(&d) == 0 && dysk_brudne(&d) == 0);
    }
    EXPECT(zle == 0);
    /* FLUSH: everything written is in the source — the guest's synced data is in skarbiec */
    EXPECT(dysk_oproznij(&d) == 0 && dysk_brudne(&d) == 0 && memcmp(zrodlo, wzorzec, bajty) == 0);

    /* a whole piece written at once is not read from the source first; part of one is */
    wczytan = 0;
    EXPECT(dysk_pisz(&d, 900ull * DYSK_KAWALEK / DYSK_SEKTOR, buf, DYSK_KAWALEK) == 0 && wczytan == 0);
    memcpy(wzorzec + 900ull * DYSK_KAWALEK, buf, DYSK_KAWALEK);
    EXPECT(dysk_pisz(&d, 901ull * DYSK_KAWALEK / DYSK_SEKTOR + 1, buf, DYSK_SEKTOR) == 0 && wczytan == 1);
    memcpy(wzorzec + 901ull * DYSK_KAWALEK + DYSK_SEKTOR, buf, DYSK_SEKTOR);
    EXPECT(dysk_oproznij(&d) == 0 && memcmp(zrodlo, wzorzec, bajty) == 0);

    /* the edges: the last sector works, one past it — an error, and a length not of whole sectors */
    EXPECT(dysk_czytaj(&d, d.sektory - 1, wyn, DYSK_SEKTOR) == 0 && memcmp(wyn, wzorzec + bajty - DYSK_SEKTOR, DYSK_SEKTOR) == 0);
    EXPECT(dysk_czytaj(&d, d.sektory, wyn, DYSK_SEKTOR) == -1 && dysk_pisz(&d, d.sektory - 1, buf, 2 * DYSK_SEKTOR) == -1);
    EXPECT(dysk_czytaj(&d, 0, wyn, 100) == -1 && dysk_pisz(&d, UINT64_MAX / 2, buf, DYSK_SEKTOR) == -1);
    EXPECT(dysk_czytaj(&d, d.sektory, wyn, 0) == 0); /* nothing at the very end: fine */

    /* the order of saving: by the pieces' numbers */
    for (uint32_t p = 50; p > 40; p--)
        EXPECT(dysk_pisz(&d, (uint64_t)p * DYSK_KAWALEK / DYSK_SEKTOR, buf, DYSK_SEKTOR) == 0);
    n_zapisow = 0;
    EXPECT(dysk_oproznij(&d) == 0 && n_zapisow == 10);
    for (unsigned i = 1; i < n_zapisow; i++)
        EXPECT(ostatni_zapis[i] > ostatni_zapis[i - 1]);
    for (uint32_t p = 41; p <= 50; p++)
        memcpy(wzorzec + (size_t)p * DYSK_KAWALEK, buf, DYSK_SEKTOR);

    /* a source that fails: reading — an error, never other data; saving — FLUSH fails, the piece stays dirty and is
     * saved by the next FLUSH once the source works */
    zle_wczytaj = 333;
    EXPECT(dysk_czytaj(&d, 333ull * DYSK_KAWALEK / DYSK_SEKTOR, wyn, DYSK_SEKTOR) == -1);
    zle_wczytaj = -1;
    zle_zapisz = 222;
    EXPECT(dysk_pisz(&d, 222ull * DYSK_KAWALEK / DYSK_SEKTOR, buf, 8 * DYSK_SEKTOR) == 0);
    EXPECT(dysk_pisz(&d, 223ull * DYSK_KAWALEK / DYSK_SEKTOR, buf, 8 * DYSK_SEKTOR) == 0);
    memcpy(wzorzec + 222ull * DYSK_KAWALEK, buf, 8 * DYSK_SEKTOR);
    memcpy(wzorzec + 223ull * DYSK_KAWALEK, buf, 8 * DYSK_SEKTOR);
    EXPECT(dysk_oproznij(&d) == -1 && dysk_brudne(&d) == 1 && d.bledy > 0);
    EXPECT(memcmp(zrodlo + 223ull * DYSK_KAWALEK, buf, 8 * DYSK_SEKTOR) == 0); /* the other one went */
    EXPECT(dysk_czytaj(&d, 222ull * DYSK_KAWALEK / DYSK_SEKTOR, wyn, 8 * DYSK_SEKTOR) == 0 && memcmp(wyn, buf, 8 * DYSK_SEKTOR) == 0);
    zle_zapisz = -1;
    EXPECT(dysk_oproznij(&d) == 0 && dysk_brudne(&d) == 0 && memcmp(zrodlo, wzorzec, bajty) == 0);

    /* a cache full of dirty pieces whose saving fails (skarbiec full): a new piece gets no place — an error, nothing
     * written is lost; once saving works, FLUSH saves all of them */
    zle_zapisz = -2;
    for (int i = 0; i < DYSK_PAMIEC; i++) {
        EXPECT(dysk_pisz(&d, (uint64_t)(400 + i) * DYSK_KAWALEK / DYSK_SEKTOR, buf, DYSK_SEKTOR) == 0);
        memcpy(wzorzec + (size_t)(400 + i) * DYSK_KAWALEK, buf, DYSK_SEKTOR);
    }
    EXPECT(dysk_brudne(&d) == DYSK_PAMIEC && dysk_pisz(&d, 7ull * DYSK_KAWALEK / DYSK_SEKTOR, buf, DYSK_SEKTOR) == -1);
    EXPECT(dysk_czytaj(&d, 7ull * DYSK_KAWALEK / DYSK_SEKTOR, wyn, DYSK_SEKTOR) == -1 && dysk_oproznij(&d) == -1);
    zle_zapisz = -1;
    EXPECT(dysk_oproznij(&d) == 0 && dysk_brudne(&d) == 0 && memcmp(zrodlo, wzorzec, bajty) == 0);

    /* 0.26.0: pieces are saved together — a FLUSH of 40 in 3 batches; a cache full of dirty pieces frees a batch of the
     * oldest at once, so 16 new pieces cost one */
    paczek = 0;
    for (int i = 0; i < 40; i++)
        EXPECT(dysk_pisz(&d, (uint64_t)i * DYSK_KAWALEK / DYSK_SEKTOR, buf, DYSK_KAWALEK) == 0);
    EXPECT(dysk_oproznij(&d) == 0 && paczek == 3 && dysk_brudne(&d) == 0);
    for (int i = 0; i < DYSK_PAMIEC; i++)
        EXPECT(dysk_pisz(&d, (uint64_t)(100 + i) * DYSK_KAWALEK / DYSK_SEKTOR, buf, DYSK_KAWALEK) == 0);
    EXPECT(paczek == 3);
    n_zapisow = 0;
    for (int i = 0; i < DYSK_PACZKA; i++)
        EXPECT(dysk_pisz(&d, (uint64_t)(500 + i) * DYSK_KAWALEK / DYSK_SEKTOR, buf, DYSK_KAWALEK) == 0);
    EXPECT(paczek == 4 && n_zapisow == DYSK_PACZKA && ostatni_zapis[0] == 100 && ostatni_zapis[DYSK_PACZKA - 1] == 115);
    EXPECT(dysk_pisz(&d, 600ull * DYSK_KAWALEK / DYSK_SEKTOR, buf, DYSK_KAWALEK) == 0 && paczek == 5);
    dysk_koniec(&d);
    t_zwalnianie(buf, wyn);
    free(zrodlo);
    free(wzorzec);
    return K1_TEST_KONIEC("test_dysk_strefy");
}
