/* K1 — the block of K1's disc (k1_plyta.h). Pure: host test test_plyta, fuzzing fuzz_plyta. */
#include "k1_plyta.h"

#include <string.h>

#include "monocypher.h"

#define SKROT_OFF 496u
#define SKROT_BAJTY 16u
#define CZESC_OFF 16u
#define CZESC_BAJTY 24u
#define ZA_SYSTEMEM 32768u /* the ISO's system area: nothing of the file system lies in it */

_Static_assert(CZESC_OFF + K1_PLYTA_CZESCI * CZESC_BAJTY == SKROT_OFF, "the parts end where the digest starts");

static uint64_t czytaj_le(const uint8_t *b, int n)
{
    uint64_t v = 0;
    while (n-- > 0)
        v = v << 8 | b[n];
    return v;
}

static void pisz_le(uint8_t *b, uint64_t v, int n)
{
    for (int i = 0; i < n; i++, v >>= 8)
        b[i] = (uint8_t)v;
}

int k1_plyta_dobra(const struct k1_plyta *p, uint64_t nosnik)
{
    uint64_t koniec = 0;
    if (p->n < 1 || p->n > K1_PLYTA_CZESCI || p->zero != 0 || p->bajty < K1_PLYTA_EFI_MIN || p->bajty > K1_PLYTA_EFI_MAKS ||
        p->bajty % (1u << 20) != 0)
        return 0;
    for (uint32_t i = 0; i < K1_PLYTA_CZESCI; i++) {
        const struct k1_plyta_czesc *c = &p->c[i];
        if (i >= p->n) {
            if ((c->od | c->poz | c->dl) != 0)
                return 0;
            continue;
        }
        if (c->dl == 0 || (c->od | c->poz | c->dl) % K1_PLYTA_SEKTOR != 0 || c->od < koniec || c->od > p->bajty ||
            c->dl > p->bajty - c->od || c->poz < ZA_SYSTEMEM || c->poz > nosnik || c->dl > nosnik - c->poz)
            return 0;
        koniec = c->od + c->dl;
    }
    return 1;
}

int k1_plyta_czytaj(const uint8_t *b, uint64_t nosnik, struct k1_plyta *p)
{
    uint8_t s[SKROT_BAJTY];
    memset(p, 0, sizeof *p);
    if (memcmp(b, "K1P1", 4) != 0)
        return -1;
    crypto_blake2b(s, sizeof s, b, SKROT_OFF);
    if (memcmp(s, b + SKROT_OFF, sizeof s) != 0)
        return -1;
    p->n = (uint32_t)czytaj_le(b + 4, 4);
    p->bajty = czytaj_le(b + 8, 8);
    for (int i = 0; i < K1_PLYTA_CZESCI; i++) {
        const uint8_t *c = b + CZESC_OFF + (size_t)i * CZESC_BAJTY;
        p->c[i] = (struct k1_plyta_czesc){ czytaj_le(c, 8), czytaj_le(c + 8, 8), czytaj_le(c + 16, 8) };
    }
    if (k1_plyta_dobra(p, nosnik))
        return 0;
    memset(p, 0, sizeof *p);
    return -1;
}

void k1_plyta_zbuduj(const struct k1_plyta *p, uint8_t *b)
{
    memset(b, 0, K1_PLYTA_BAJTY);
    memcpy(b, "K1P1", 4);
    pisz_le(b + 4, p->n, 4);
    pisz_le(b + 8, p->bajty, 8);
    for (int i = 0; i < K1_PLYTA_CZESCI; i++) {
        uint8_t *c = b + CZESC_OFF + (size_t)i * CZESC_BAJTY;
        pisz_le(c, p->c[i].od, 8);
        pisz_le(c + 8, p->c[i].poz, 8);
        pisz_le(c + 16, p->c[i].dl, 8);
    }
    crypto_blake2b(b + SKROT_OFF, SKROT_BAJTY, b, SKROT_OFF);
}
