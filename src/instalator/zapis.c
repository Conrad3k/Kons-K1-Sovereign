/* K1 instalator — bytes onto a disk that may be failing (zapis.h; ADR 0135). */
#include "zapis.h"

#include <errno.h>
#include <string.h>

#include "monocypher.h"

/* Aligned: the target is read and written past the page cache (O_DIRECT) */
static uint8_t bufor[ZAPIS_KAWALEK] __attribute__((aligned(4096)));
static uint8_t odbicie[ZAPIS_KAWALEK] __attribute__((aligned(4096)));
static uint8_t skroty[ZAPIS_MIB_MAKS][32]; /* of every MiB, as it came from the source */

enum rodzaj { CZYTAJ_ZRODLO, CZYTAJ_CEL, PISZ_CEL };

static int raz(const struct zapis_urz *u, enum rodzaj r, uint64_t od, uint8_t *b, size_t n)
{
    return r == CZYTAJ_ZRODLO ? u->zrodlo(u->ctx, od, b, n) : r == CZYTAJ_CEL ? u->czytaj(u->ctx, od, b, n) : u->pisz(u->ctx, od, b, n);
}

/* The same, again when it fails: first the whole, then piece by piece with pauses — only the piece that fails waits. */
static int ponawiaj(const struct zapis_urz *u, enum rodzaj r, uint64_t od, uint8_t *b, size_t n, struct zapis_stan *s)
{
    size_t i, ile;
    int proba;
    if (raz(u, r, od, b, n) == 0)
        return 0;
    for (i = 0; i < n; i += ile) {
        ile = n - i < ZAPIS_DROBNY ? n - i : ZAPIS_DROBNY;
        for (proba = 2; raz(u, r, od + i, b + i, ile) != 0; proba++) {
            if (proba > ZAPIS_PROBY) {
                s->nosnik = r == CZYTAJ_ZRODLO ? ZAPIS_ZRODLO : ZAPIS_CEL;
                s->gdzie = od + i;
                s->blad = errno;
                return -1;
            }
            u->pauza(u->ctx, proba);
        }
    }
    s->ponowione++;
    return 0;
}

static int synchronizuj(const struct zapis_urz *u, struct zapis_stan *s)
{
    for (int proba = 2; u->sync(u->ctx) != 0; proba++) {
        if (proba > ZAPIS_PROBY) {
            s->nosnik = ZAPIS_CEL;
            s->blad = errno;
            return -1;
        }
        u->pauza(u->ctx, proba);
    }
    return 0;
}

static int rowny(const uint8_t *b, size_t n, const uint8_t skrot[32])
{
    uint8_t w[32];
    crypto_blake2b(w, 32, b, n);
    return crypto_verify32(w, skrot) == 0;
}

/* The piece that begins at byte i of the range: to the next whole MiB of the target. */
static size_t dlugosc(const struct zapis_zakres *z, uint64_t i)
{
    size_t ile = ZAPIS_KAWALEK - (size_t)((z->cel + i) % ZAPIS_KAWALEK);
    return z->n - i < ile ? (size_t)(z->n - i) : ile;
}

/* Where target `t` (0: cel, 1: kopia) of the range has its byte i; 0: no such target. */
static int cel(const struct zapis_zakres *z, int t, uint64_t i, uint64_t *od)
{
    if (t == 1 && z->kopia == ZAPIS_BEZ_KOPII)
        return 0;
    *od = (t == 0 ? z->cel : z->kopia) + i;
    return 1;
}

/* The piece in `bufor` onto both targets. *jest[t]: the target held everything so far (an interrupted job goes on). */
static enum zapis_wynik zapisz(const struct zapis_urz *u, const struct zapis_zakres *z, uint64_t i, size_t ile,
                               const uint8_t skrot[32], int jest[2], struct zapis_stan *s)
{
    uint64_t od;
    for (int t = 0; t < 2; t++) {
        if (!cel(z, t, i, &od))
            continue;
        if (jest[t] && raz(u, CZYTAJ_CEL, od, odbicie, ile) == 0 && rowny(odbicie, ile, skrot)) {
            s->pominiete++;
            continue;
        }
        jest[t] = 0;
        if (ponawiaj(u, PISZ_CEL, od, bufor, ile, s) != 0)
            return ZAPIS_BLAD_ZAPIS;
    }
    return ZAPIS_OK;
}

/* One piece of a target read back: as it was written, or written again from the source (ZAPIS_PROBY times at most). */
static enum zapis_wynik sprawdz(const struct zapis_urz *u, const struct zapis_zakres *z, uint64_t i, size_t ile, uint64_t od,
                                const uint8_t skrot[32], struct zapis_stan *s)
{
    for (int proba = 1;; proba++) {
        if (ponawiaj(u, CZYTAJ_CEL, od, odbicie, ile, s) != 0)
            return ZAPIS_BLAD_ZAPIS;
        if (rowny(odbicie, ile, skrot)) {
            s->poprawione += proba > 1;
            return ZAPIS_OK;
        }
        if (proba == ZAPIS_PROBY) {
            s->nosnik = ZAPIS_CEL, s->gdzie = od, s->blad = 0;
            return ZAPIS_BLAD_SPRAWDZ;
        }
        if (ponawiaj(u, CZYTAJ_ZRODLO, z->zr + i, bufor, ile, s) != 0)
            return ZAPIS_BLAD_ODCZYT;
        if (!rowny(bufor, ile, skrot)) { /* the source gives other bytes than a moment ago */
            s->nosnik = ZAPIS_ZRODLO, s->gdzie = z->zr + i, s->blad = 0;
            return ZAPIS_BLAD_ODCZYT;
        }
        if (ponawiaj(u, PISZ_CEL, od, bufor, ile, s) != 0 || synchronizuj(u, s) != 0)
            return ZAPIS_BLAD_ZAPIS;
    }
}

/* The part of [i, i + ile) of the range that is signed goes into `b2` (from `odbicie`, what the target holds). */
static void podpisane(const struct zapis_zakres *z, uint64_t i, size_t ile, crypto_blake2b_ctx *b2)
{
    uint64_t od = z->zr + i, do_ = od + ile, p_do = z->podpis_od + z->podpis_n;
    uint64_t a = od > z->podpis_od ? od : z->podpis_od, b = do_ < p_do ? do_ : p_do;
    if (z->skrot != NULL && a < b)
        crypto_blake2b_update(b2, odbicie + (a - od), (size_t)(b - a));
}

static int zakresy_dobre(const struct zapis_zakres *z, int n, uint64_t *razem)
{
    uint64_t mib = 0;
    *razem = 0;
    if (n < 1 || n > ZAPIS_ZAKRESY)
        return 0;
    for (int i = 0; i < n; i++) {
        if (z[i].n == 0 || z[i].n > (uint64_t)ZAPIS_MIB_MAKS * ZAPIS_KAWALEK ||
            (z[i].skrot != NULL && (z[i].podpis_od < z[i].zr || z[i].podpis_n > z[i].n ||
                                    z[i].podpis_od - z[i].zr > z[i].n - z[i].podpis_n)))
            return 0;
        mib += z[i].n / ZAPIS_KAWALEK + 2;
        *razem += z[i].n * (z[i].kopia != ZAPIS_BEZ_KOPII ? 2 : 1);
    }
    *razem *= 2; /* written, then read back */
    return mib <= ZAPIS_MIB_MAKS;
}

struct licznik {
    zapis_postep postep;
    void *ctx;
    uint64_t zrobione, razem;
};

/* The second pass: everything from the target itself, the signed part against its manifest's digest. */
static enum zapis_wynik odczytaj(const struct zapis_urz *u, const struct zapis_zakres *z, int n, struct licznik *l,
                                 struct zapis_stan *s)
{
    uint32_t m = 0;
    for (int j = 0; j < n; j++) {
        crypto_blake2b_ctx b2;
        uint8_t w[32];
        size_t ile;
        crypto_blake2b_init(&b2, 32);
        for (uint64_t i = 0, od; i < z[j].n; i += ile, m++) {
            ile = dlugosc(&z[j], i);
            for (int t = 0; t < 2; t++) {
                enum zapis_wynik r;
                if (!cel(&z[j], t, i, &od))
                    continue;
                if ((r = sprawdz(u, &z[j], i, ile, od, skroty[m], s)) != ZAPIS_OK)
                    return r;
                if (t == 0)
                    podpisane(&z[j], i, ile, &b2);
                l->zrobione += ile;
                l->postep(l->ctx, l->zrobione, l->razem, 1);
            }
        }
        crypto_blake2b_final(&b2, w);
        if (z[j].skrot != NULL && crypto_verify32(w, z[j].skrot) != 0) { /* the source changed since it was checked */
            s->nosnik = ZAPIS_ZRODLO, s->gdzie = z[j].podpis_od, s->blad = 0;
            return ZAPIS_BLAD_ODCZYT;
        }
    }
    return ZAPIS_OK;
}

enum zapis_wynik zapis_kopiuj(const struct zapis_urz *u, const struct zapis_zakres *z, int n, zapis_postep postep, void *ctx,
                              struct zapis_stan *s)
{
    uint64_t razem, zrobione = 0, i;
    size_t ile;
    uint32_t m = 0;
    enum zapis_wynik r;
    memset(s, 0, sizeof *s);
    if (!zakresy_dobre(z, n, &razem))
        return ZAPIS_BLAD_ARG;
    for (int j = 0; j < n; j++) {
        int jest[2] = { 1, 1 };
        for (i = 0; i < z[j].n; i += ile, m++) {
            ile = dlugosc(&z[j], i);
            if (ponawiaj(u, CZYTAJ_ZRODLO, z[j].zr + i, bufor, ile, s) != 0)
                return ZAPIS_BLAD_ODCZYT;
            crypto_blake2b(skroty[m], 32, bufor, ile);
            if ((r = zapisz(u, &z[j], i, ile, skroty[m], jest, s)) != ZAPIS_OK)
                return r;
            zrobione += ile * (z[j].kopia != ZAPIS_BEZ_KOPII ? 2u : 1u);
            postep(ctx, zrobione, razem, 0);
        }
    }
    if (synchronizuj(u, s) != 0)
        return ZAPIS_BLAD_ZAPIS;
    return odczytaj(u, z, n, &(struct licznik){ postep, ctx, zrobione, razem }, s);
}

enum zapis_wynik zapis_maly(const struct zapis_urz *u, uint64_t od, const void *b, size_t n, struct zapis_stan *s)
{
    uint8_t skrot[32];
    memset(s, 0, sizeof *s);
    if (n < 1 || n > ZAPIS_KAWALEK)
        return ZAPIS_BLAD_ARG;
    if (b != NULL)
        memcpy(bufor, b, n);
    else
        memset(bufor, 0, n);
    crypto_blake2b(skrot, 32, bufor, n);
    for (int proba = 1; proba <= ZAPIS_PROBY; proba++) {
        if (ponawiaj(u, PISZ_CEL, od, bufor, n, s) != 0 || synchronizuj(u, s) != 0 ||
            ponawiaj(u, CZYTAJ_CEL, od, odbicie, n, s) != 0)
            return ZAPIS_BLAD_ZAPIS;
        if (rowny(odbicie, n, skrot))
            return ZAPIS_OK;
    }
    s->nosnik = ZAPIS_CEL, s->gdzie = od, s->blad = 0;
    return ZAPIS_BLAD_SPRAWDZ;
}

/* The pattern of place j: no two places alike, so a disk that wraps around (less room than it says) gives itself away. */
static void wzor(uint8_t *b, int j)
{
    uint64_t x = UINT64_C(0x9e3779b97f4a7c15) * (uint64_t)(j + 1);
    for (size_t i = 0; i < ZAPIS_DROBNY; i += 8) {
        x ^= x << 13, x ^= x >> 7, x ^= x << 17;
        memcpy(b + i, &x, 8);
    }
}

/* Every place read and compared with what `bufor` holds for it. */
static enum zapis_wynik porownaj(const struct zapis_urz *u, const uint64_t *gdzie, int n, struct zapis_stan *s)
{
    for (int j = 0; j < n; j++) {
        const uint8_t *b = bufor + (size_t)j * ZAPIS_DROBNY;
        if (ponawiaj(u, CZYTAJ_CEL, gdzie[j], odbicie, ZAPIS_DROBNY, s) != 0)
            return ZAPIS_BLAD_ZAPIS;
        if (memcmp(b, odbicie, ZAPIS_DROBNY) != 0) {
            s->nosnik = ZAPIS_CEL, s->gdzie = gdzie[j], s->blad = 0;
            return ZAPIS_BLAD_SPRAWDZ;
        }
    }
    return ZAPIS_OK;
}

/* Every place written, also after one that fails (the old bytes go back wherever they can). */
static int wszystkie(const struct zapis_urz *u, const uint64_t *gdzie, int n, struct zapis_stan *s)
{
    int zle = 0;
    for (int j = 0; j < n; j++)
        zle |= ponawiaj(u, PISZ_CEL, gdzie[j], bufor + (size_t)j * ZAPIS_DROBNY, ZAPIS_DROBNY, s);
    return zle != 0 ? -1 : synchronizuj(u, s);
}

enum zapis_wynik zapis_proba(const struct zapis_urz *u, const uint64_t *gdzie, int n, struct zapis_stan *s, int *nietkniety)
{
    static uint8_t stare[ZAPIS_MIEJSCA * ZAPIS_DROBNY] __attribute__((aligned(4096)));
    enum zapis_wynik r;
    struct zapis_stan p;
    int j;
    memset(s, 0, sizeof *s);
    *nietkniety = 1;
    if (n < 1 || n > ZAPIS_MIEJSCA)
        return ZAPIS_BLAD_ARG;
    for (j = 0; j < n; j++) {
        if (ponawiaj(u, CZYTAJ_CEL, gdzie[j], stare + (size_t)j * ZAPIS_DROBNY, ZAPIS_DROBNY, s) != 0)
            return ZAPIS_BLAD_ZAPIS;
        wzor(bufor + (size_t)j * ZAPIS_DROBNY, j);
    }
    r = wszystkie(u, gdzie, n, s) != 0 ? ZAPIS_BLAD_ZAPIS : porownaj(u, gdzie, n, s);
    p = *s; /* the first failure is the one to tell */
    memcpy(bufor, stare, (size_t)n * ZAPIS_DROBNY);
    j = wszystkie(u, gdzie, n, &p);
    *nietkniety = porownaj(u, gdzie, n, &p) == ZAPIS_OK;
    if (r == ZAPIS_OK && (j != 0 || !*nietkniety)) {
        *s = p;
        r = ZAPIS_BLAD_ZAPIS;
    }
    return r;
}
