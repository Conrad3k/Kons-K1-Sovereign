/* Host test of the copy onto a failing disk (0.33.6, ADR 0135; src/instalator/zapis.c) on disks in memory:
 *  - a good disk: the target is the source, both slots, the signed digest checked; pieces end on whole MiB of the target;
 *  - one bad moment (a read, a write, a sync that fails a few times): the copy finishes and says it tried again;
 *  - a bad place for good: refused with the medium, the byte and errno; a write that comes back changed once: written again;
 *    always: refused; a source that gives other bytes the second time: refused, never written over silently;
 *  - an interrupted copy goes on: what the target holds is not written again;
 *  - NEGATIVE, before anything is wiped: a disk that refuses writes, drops them, or is smaller than it says — refused with its
 *    old content whole. */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "k1_test_host.h"
#include "monocypher.h"
#include "zapis.h"

#define MIB (1u << 20)
#define DYSK (12u * MIB)

static uint8_t zrodlo[DYSK], dysk[DYSK], wzorzec[DYSK];

static struct awaria {
    int zr_bledy, czytaj_bledy, pisz_bledy, sync_bledy; /* so many calls fail, then they work (-1: always) */
    uint64_t zle_od, zle_do;                            /* writes of these bytes of the disk fail for good */
    uint64_t psuj;                                      /* the byte changed on its way to the disk */
    int psuj_razy;                                      /* so many times (-1: always) */
    int gubi;                                           /* writes are taken and dropped */
    uint64_t prawdziwy;                                 /* != 0: the disk wraps around after so many bytes */
    int zmienne;                                        /* the source gives other bytes after its first reads */
    int zapisow, pauz, syncow;
    uint64_t poza;                                      /* pieces that crossed a whole MiB of the target */
} a;

static int minelo(int *ile)
{
    if (*ile == 0)
        return 0;
    if (*ile > 0)
        --*ile;
    errno = EIO;
    return 1;
}

static int f_zrodlo(void *ctx, uint64_t od, void *b, size_t n)
{
    (void)ctx;
    if (minelo(&a.zr_bledy))
        return -1;
    memcpy(b, zrodlo + od, n);
    if (a.zmienne && --a.zmienne == 0)
        zrodlo[5 * MIB] ^= 1;
    return 0;
}

static int f_czytaj(void *ctx, uint64_t od, void *b, size_t n)
{
    (void)ctx;
    if (minelo(&a.czytaj_bledy))
        return -1;
    memcpy(b, dysk + (a.prawdziwy ? od % a.prawdziwy : od), n);
    return 0;
}

static int f_pisz(void *ctx, uint64_t od, const void *b, size_t n)
{
    uint64_t gdzie = a.prawdziwy ? od % a.prawdziwy : od;
    (void)ctx;
    a.zapisow++;
    a.poza += od / MIB != (od + n - 1) / MIB;
    if (minelo(&a.pisz_bledy))
        return -1;
    if (od < a.zle_do && od + n > a.zle_od) {
        errno = EIO;
        return -1;
    }
    if (a.gubi)
        return 0;
    memcpy(dysk + gdzie, b, n);
    if (a.psuj && a.psuj >= od && a.psuj < od + n && a.psuj_razy != 0) {
        dysk[a.psuj] ^= 0x10;
        a.psuj_razy -= a.psuj_razy > 0;
    }
    return 0;
}

static int f_sync(void *ctx)
{
    (void)ctx;
    a.syncow++;
    return minelo(&a.sync_bledy) ? -1 : 0;
}

static void f_pauza(void *ctx, int proba)
{
    (void)ctx;
    EXPECT(proba >= 2 && proba <= ZAPIS_PROBY);
    a.pauz++;
}

static const struct zapis_urz u = { NULL, f_zrodlo, f_czytaj, f_pisz, f_sync, f_pauza };
static uint64_t ostatnio, calosc;

static void postep(void *ctx, uint64_t zrobione, uint64_t wszystko, int sprawdzanie)
{
    (void)ctx;
    EXPECT(zrobione > ostatnio && zrobione <= wszystko && sprawdzanie == (zrobione > wszystko / 2));
    ostatnio = zrobione;
    calosc = wszystko;
}

static void od_nowa(void)
{
    uint64_t x = 88172645463325252ull;
    for (size_t i = 0; i < DYSK; i += 8) {
        x ^= x << 13, x ^= x >> 7, x ^= x << 17;
        memcpy(zrodlo + i, &x, 8);
        x = x * 3 + 1;
        memcpy(dysk + i, &x, 8);
    }
    memcpy(wzorzec, dysk, DYSK);
    memset(&a, 0, sizeof a);
    ostatnio = 0;
}

static uint8_t skrot[32];
static struct zapis_zakres z[2];

/* Like an install: the files before the slots, then the system into both slots, which lie 2048 bytes off a whole MiB. */
static void zakresy(void)
{
    crypto_blake2b(skrot, 32, zrodlo + 1 * MIB + 2048, 3 * MIB + 700);
    z[0] = (struct zapis_zakres){ 0, 300000, 0, ZAPIS_BEZ_KOPII, NULL, 0, 0 };
    z[1] = (struct zapis_zakres){ 1 * MIB + 2048, 3 * MIB + 700, 2 * MIB + 2048, 7 * MIB + 2048, skrot, 1 * MIB + 2048, 3 * MIB + 700 };
}

static int zgodny(void)
{
    return memcmp(dysk, zrodlo, 300000) == 0 && memcmp(dysk + 2 * MIB + 2048, zrodlo + 1 * MIB + 2048, 3 * MIB + 700) == 0 &&
           memcmp(dysk + 7 * MIB + 2048, zrodlo + 1 * MIB + 2048, 3 * MIB + 700) == 0 &&
           memcmp(dysk + 300000, wzorzec + 300000, 2 * MIB + 2048 - 300000) == 0 && /* nothing between them is touched */
           memcmp(dysk + 5 * MIB + 2748, wzorzec + 5 * MIB + 2748, 2 * MIB - 700) == 0 &&
           memcmp(dysk + 10 * MIB + 2748, wzorzec + 10 * MIB + 2748, 2 * MIB - 2748) == 0;
}

static enum zapis_wynik kopia(struct zapis_stan *s)
{
    ostatnio = 0;
    zakresy();
    return zapis_kopiuj(&u, z, 2, postep, NULL, s);
}

static void dobry_dysk(void)
{
    struct zapis_stan s;
    int ile;
    od_nowa();
    EXPECT(kopia(&s) == ZAPIS_OK && zgodny() && s.ponowione == 0 && s.pominiete == 0 && s.poprawione == 0);
    EXPECT(ostatnio == calosc && calosc == 2 * (300000 + 2 * (3 * MIB + 700)) && a.pauz == 0 && a.syncow == 1 && a.poza == 0);
    ile = a.zapisow; /* once more: the target holds everything */
    EXPECT(kopia(&s) == ZAPIS_OK && a.zapisow == ile && s.pominiete == (uint32_t)ile && zgodny());
    dysk[3 * MIB + 9] ^= 1; /* interrupted in the middle of the first copy: from that place on, the other goes its own way */
    EXPECT(kopia(&s) == ZAPIS_OK && zgodny() && s.pominiete > 0 && a.zapisow > ile && a.zapisow < 2 * ile);
}

static void chwilowe(void)
{
    struct zapis_stan s;
    od_nowa();
    a.zr_bledy = 2;
    EXPECT(kopia(&s) == ZAPIS_OK && zgodny() && s.ponowione == 1 && a.pauz >= 1);
    od_nowa();
    a.pisz_bledy = 3;
    EXPECT(kopia(&s) == ZAPIS_OK && zgodny() && s.ponowione >= 1);
    od_nowa();
    a.sync_bledy = 2;
    EXPECT(kopia(&s) == ZAPIS_OK && zgodny() && a.pauz == 2);
    od_nowa();
    a.psuj = 4 * MIB + 5, a.psuj_razy = 1;
    EXPECT(kopia(&s) == ZAPIS_OK && zgodny() && s.poprawione == 1);
}

static void trwale(void)
{
    struct zapis_stan s;
    od_nowa();
    a.zle_od = 8 * MIB + 70000, a.zle_do = a.zle_od + 512;
    EXPECT(kopia(&s) == ZAPIS_BLAD_ZAPIS && s.nosnik == ZAPIS_CEL && s.blad == EIO);
    EXPECT(s.gdzie <= a.zle_od && a.zle_od < s.gdzie + ZAPIS_DROBNY);
    od_nowa();
    a.zr_bledy = -1;
    EXPECT(kopia(&s) == ZAPIS_BLAD_ODCZYT && s.nosnik == ZAPIS_ZRODLO && s.blad == EIO && s.gdzie == 0);
    EXPECT(a.zapisow == 0 && a.pauz == ZAPIS_PROBY - 1);
    od_nowa();
    a.sync_bledy = -1;
    EXPECT(kopia(&s) == ZAPIS_BLAD_ZAPIS && s.nosnik == ZAPIS_CEL);
    od_nowa();
    a.psuj = 4 * MIB + 5, a.psuj_razy = -1;
    EXPECT(kopia(&s) == ZAPIS_BLAD_SPRAWDZ && s.nosnik == ZAPIS_CEL && s.blad == 0 && s.gdzie / MIB == 4);
    od_nowa();
    a.gubi = 1;
    EXPECT(kopia(&s) == ZAPIS_BLAD_SPRAWDZ && memcmp(dysk, wzorzec, DYSK) == 0);
    od_nowa(); /* the source changed after it was checked against its manifest */
    zakresy();
    skrot[7] ^= 1;
    ostatnio = 0;
    EXPECT(zapis_kopiuj(&u, z, 2, postep, NULL, &s) == ZAPIS_BLAD_ODCZYT && s.nosnik == ZAPIS_ZRODLO && s.blad == 0);
    od_nowa(); /* a piece comes back wrong, and the source gives something else for it now */
    a.psuj = 2 * MIB + 2049, a.psuj_razy = -1;
    zakresy();
    z[1] = (struct zapis_zakres){ 5 * MIB, MIB, 2 * MIB, ZAPIS_BEZ_KOPII, NULL, 0, 0 };
    a.zmienne = 2;
    ostatnio = 0;
    EXPECT(zapis_kopiuj(&u, z, 2, postep, NULL, &s) == ZAPIS_BLAD_ODCZYT && s.nosnik == ZAPIS_ZRODLO && s.gdzie == 5 * MIB);
}

static void zle_zakresy(void)
{
    struct zapis_stan s;
    od_nowa();
    zakresy();
    EXPECT(zapis_kopiuj(&u, z, 0, postep, NULL, &s) == ZAPIS_BLAD_ARG);
    EXPECT(zapis_kopiuj(&u, z, ZAPIS_ZAKRESY + 1, postep, NULL, &s) == ZAPIS_BLAD_ARG);
    z[0].n = 0;
    EXPECT(zapis_kopiuj(&u, z, 2, postep, NULL, &s) == ZAPIS_BLAD_ARG);
    zakresy();
    z[1].podpis_n++; /* signed bytes outside the range */
    EXPECT(zapis_kopiuj(&u, z, 2, postep, NULL, &s) == ZAPIS_BLAD_ARG);
    zakresy();
    z[1].podpis_od--;
    EXPECT(zapis_kopiuj(&u, z, 2, postep, NULL, &s) == ZAPIS_BLAD_ARG);
    zakresy();
    z[0].n = (uint64_t)ZAPIS_MIB_MAKS * MIB + 1;
    EXPECT(zapis_kopiuj(&u, z, 2, postep, NULL, &s) == ZAPIS_BLAD_ARG);
    EXPECT(a.zapisow == 0 && memcmp(dysk, wzorzec, DYSK) == 0);
}

static void male(void)
{
    static const uint8_t slowo[] = "k1_slot=a\n";
    struct zapis_stan s;
    od_nowa();
    EXPECT(zapis_maly(&u, 3 * MIB + 5, slowo, sizeof slowo, &s) == ZAPIS_OK && memcmp(dysk + 3 * MIB + 5, slowo, sizeof slowo) == 0);
    EXPECT(zapis_maly(&u, 6 * MIB, NULL, MIB, &s) == ZAPIS_OK && dysk[6 * MIB] == 0 && memcmp(dysk + 6 * MIB, dysk + 6 * MIB + 1, MIB - 1) == 0);
    EXPECT(memcmp(dysk + 7 * MIB, wzorzec + 7 * MIB, MIB) == 0);
    a.psuj = 9 * MIB, a.psuj_razy = 2;
    EXPECT(zapis_maly(&u, 9 * MIB, slowo, sizeof slowo, &s) == ZAPIS_OK && dysk[9 * MIB] == 'k');
    a.psuj_razy = -1;
    EXPECT(zapis_maly(&u, 9 * MIB, slowo, sizeof slowo, &s) == ZAPIS_BLAD_SPRAWDZ && s.gdzie == 9 * MIB);
    a.zle_od = 1, a.zle_do = 2;
    EXPECT(zapis_maly(&u, 0, slowo, sizeof slowo, &s) == ZAPIS_BLAD_ZAPIS && s.blad == EIO);
    EXPECT(zapis_maly(&u, 0, slowo, 0, &s) == ZAPIS_BLAD_ARG && zapis_maly(&u, 0, NULL, MIB + 1, &s) == ZAPIS_BLAD_ARG);
}

static void przed_kasowaniem(void)
{
    static const uint64_t gdzie[3] = { 1 * MIB, 5 * MIB, 11 * MIB };
    struct zapis_stan s;
    int caly;
    od_nowa();
    EXPECT(zapis_proba(&u, gdzie, 3, &s, &caly) == ZAPIS_OK && caly && a.zapisow == 6 && memcmp(dysk, wzorzec, DYSK) == 0);
    od_nowa();
    a.pisz_bledy = -1;
    EXPECT(zapis_proba(&u, gdzie, 3, &s, &caly) == ZAPIS_BLAD_ZAPIS && s.blad == EIO && caly && memcmp(dysk, wzorzec, DYSK) == 0);
    od_nowa();
    a.pisz_bledy = 2;
    EXPECT(zapis_proba(&u, gdzie, 3, &s, &caly) == ZAPIS_OK && caly && memcmp(dysk, wzorzec, DYSK) == 0);
    od_nowa();
    a.gubi = 1;
    EXPECT(zapis_proba(&u, gdzie, 3, &s, &caly) == ZAPIS_BLAD_SPRAWDZ && caly && memcmp(dysk, wzorzec, DYSK) == 0);
    od_nowa();
    a.prawdziwy = 4 * MIB; /* 1 and 5 MiB are one place: a stick sold as larger than it is */
    memcpy(dysk + 4 * MIB, dysk, 4 * MIB), memcpy(dysk + 8 * MIB, dysk, 4 * MIB), memcpy(wzorzec, dysk, DYSK);
    EXPECT(zapis_proba(&u, gdzie, 3, &s, &caly) == ZAPIS_BLAD_SPRAWDZ && caly && memcmp(dysk, wzorzec, DYSK) == 0);
    od_nowa();
    a.czytaj_bledy = -1;
    EXPECT(zapis_proba(&u, gdzie, 3, &s, &caly) == ZAPIS_BLAD_ZAPIS && caly && a.zapisow == 0);
    od_nowa();
    a.zle_od = 11 * MIB, a.zle_do = 11 * MIB + 1; /* one place refuses: the others get their old bytes back */
    EXPECT(zapis_proba(&u, gdzie, 3, &s, &caly) == ZAPIS_BLAD_ZAPIS && caly && memcmp(dysk, wzorzec, DYSK) == 0);
    od_nowa();
    a.psuj = 5 * MIB + 3, a.psuj_razy = -1; /* a place that changes what it gets: its old bytes are gone */
    EXPECT(zapis_proba(&u, gdzie, 3, &s, &caly) == ZAPIS_BLAD_SPRAWDZ && !caly && s.gdzie == 5 * MIB);
    EXPECT(zapis_proba(&u, gdzie, 0, &s, &caly) == ZAPIS_BLAD_ARG && zapis_proba(&u, gdzie, ZAPIS_MIEJSCA + 1, &s, &caly) == ZAPIS_BLAD_ARG);
}

int main(void)
{
    dobry_dysk();
    chwilowe();
    trwale();
    zle_zakresy();
    male();
    przed_kasowaniem();
    return K1_TEST_KONIEC("test_zapis_dysku");
}
