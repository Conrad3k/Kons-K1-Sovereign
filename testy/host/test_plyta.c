/* K1 — host test (0.33.6, ADR 0136): the block of K1's disc (k1_plyta.c) — what the build writes is read back, and every number
 * nadzorca would hand to device-mapper is refused out of its range. */
#include <string.h>

#include "k1_plyta.h"
#include "k1_test_host.h"
#include "monocypher.h"

#define MIB (1ull << 20)
#define ISO (300 * MIB)

/* As on a real disc: the FAT, slot A, a manifest. */
static struct k1_plyta wzor(void)
{
    return (struct k1_plyta){ .bajty = 1600 * MIB, .n = 3,
                              .c = { { 0, 280 * MIB, 4 * MIB }, { 800 * MIB + 2048, 2 * MIB, 254 * MIB }, { 1538 * MIB, 284 * MIB, 65536 } } };
}

static void podpisz(uint8_t *b) /* the digest over what the test changed */
{
    crypto_blake2b(b + 496, 16, b, 496);
}

static void odczyt(void)
{
    struct k1_plyta p = wzor(), r;
    uint8_t b[K1_PLYTA_BAJTY];
    k1_plyta_zbuduj(&p, b);
    EXPECT(memcmp(b, "K1P1", 4) == 0 && k1_plyta_czytaj(b, ISO, &r) == 0 && memcmp(&p, &r, sizeof p) == 0);
    EXPECT(k1_plyta_czytaj(b, 285 * MIB, &r) == 0);      /* the last part may end with the medium */
    EXPECT(k1_plyta_czytaj(b, 284 * MIB + 2048, &r) != 0 && r.n == 0); /* NEGATIVE: a medium cut short */
    b[20] ^= 1;
    EXPECT(k1_plyta_czytaj(b, ISO, &r) != 0 && r.n == 0); /* NEGATIVE: damaged, the digest does not fit */
    b[20] ^= 1;
    memcpy(b, "K1P2", 4);
    podpisz(b);
    EXPECT(k1_plyta_czytaj(b, ISO, &r) != 0);
    memset(b, 0, sizeof b);
    EXPECT(k1_plyta_czytaj(b, ISO, &r) != 0); /* an ordinary disc */
}

static void zakresy(void)
{
    struct k1_plyta p, r;
    uint8_t b[K1_PLYTA_BAJTY];
#define ZLE(zmiana)                                                                                                     \
    do {                                                                                                                \
        p = wzor();                                                                                                     \
        zmiana;                                                                                                         \
        EXPECT(!k1_plyta_dobra(&p, ISO));                                                                               \
        k1_plyta_zbuduj(&p, b);                                                                                         \
        EXPECT(p.zero != 0 || k1_plyta_czytaj(b, ISO, &r) != 0); /* a right digest does not help */                     \
    } while (0)
    ZLE(p.n = 0);
    ZLE(p.n = K1_PLYTA_CZESCI + 1);
    ZLE(p.n = 2);                 /* a part past the count */
    ZLE(p.n = 4);                 /* an empty part */
    ZLE(p.zero = 1);
    ZLE(p.bajty = 1600 * MIB + 512);
    ZLE(p.bajty = K1_PLYTA_EFI_MIN - MIB);
    ZLE(p.bajty = K1_PLYTA_EFI_MAKS + MIB);
    ZLE(p.bajty = 1538 * MIB);    /* the last part outside the partition */
    ZLE(p.c[0].od = 512);         /* not whole sectors of a disc */
    ZLE(p.c[0].poz += 512);
    ZLE(p.c[0].dl -= 512);
    ZLE(p.c[0].dl = 0);
    ZLE(p.c[0].dl = 801 * MIB);   /* over the next part */
    ZLE(p.c[1].od = 2 * MIB);     /* the same from the other side */
    ZLE(p.c[2].od = 900 * MIB);
    ZLE(p.c[2].od = 1600 * MIB);
    ZLE(p.c[2].od = UINT64_MAX - 2047);
    ZLE(p.c[2].dl = UINT64_MAX - 2047);
    ZLE(p.c[2].dl = 63 * MIB);
    ZLE(p.c[1].poz = 30720);      /* the system area of the ISO */
    ZLE(p.c[1].poz = 47 * MIB);   /* past the medium's end */
    ZLE(p.c[1].poz = UINT64_MAX - 2047);
#undef ZLE
    p = wzor();
    for (int i = 3; i < K1_PLYTA_CZESCI; i++)
        p.c[i] = (struct k1_plyta_czesc){ 1539 * MIB + (uint64_t)i * 2048, 32768, 2048 }; /* the most there may be, one after another */
    p.n = K1_PLYTA_CZESCI;
    EXPECT(k1_plyta_dobra(&p, ISO));
}

int main(void)
{
    odczyt();
    zakresy();
    return K1_TEST_KONIEC("test_plyta");
}
