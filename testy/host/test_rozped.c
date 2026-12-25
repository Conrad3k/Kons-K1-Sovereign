/* Host test: src/ekran/rozped.c — scrolling that runs on after the fingers let go (0.30.0, ADR 0115). */
#include <stdlib.h>

#include "k1_komunikat.h"
#include "k1_test_host.h"
#include "rozped.h"

/* The whole way of a flick in steps of dt; the steps into *kroki, whether they only got smaller into *maleje. */
static int32_t do_konca(int32_t vx, int32_t vy, float dt, int *kroki, int *maleje, int32_t *w_bok)
{
    struct rozped r;
    int32_t dx, dy, suma = 0, ostatni = K1_PRZEWIN_MAKS;
    rozped_start(&r, vx, vy);
    *kroki = *w_bok = 0;
    *maleje = 1;
    while (r.trwa && *kroki < 100000) {
        rozped_krok(&r, dt, &dx, &dy);
        suma += dy;
        *w_bok += dx;
        *maleje = *maleje && abs(dy) <= ostatni + 1; /* + 1: whole units */
        ostatni = abs(dy);
        (*kroki)++;
    }
    return suma;
}

int main(void)
{
    struct rozped r;
    int32_t dx, dy, a, b, bok;
    int k, m;

    a = do_konca(0, 6000, 0.008f, &k, &m, &bok); /* 50 notches a second: 6000 × 0.35 = 2100 units, 17.5 notches */
    EXPECT(a > 2000 && a <= 2100 && m && bok == 0);
    EXPECT(k > 125 && k < 310); /* 1 s .. 2.5 s: it stops by itself, not after minutes */
    b = do_konca(0, 6000, 0.016f, &k, &m, &bok); /* another rhythm of the loop, the same way */
    EXPECT(abs(a - b) < 60 && m);
    b = do_konca(0, -6000, 0.008f, &k, &m, &bok);
    EXPECT(b == -a);
    b = do_konca(3000, 6000, 0.008f, &k, &m, &bok); /* aslant: both ways, in proportion */
    EXPECT(abs(b - 2 * bok) < 40 && bok > 900);
    a = do_konca(0, 600, 0.008f, &k, &m, &bok); /* a gentle one goes a little further, not far */
    EXPECT(a > 150 && a <= 210);

    rozped_start(&r, 0, 20); /* standing still already */
    EXPECT(!r.trwa);
    rozped_krok(&r, 0.008f, &dx, &dy);
    EXPECT(dx == 0 && dy == 0);
    rozped_start(&r, 0, 30000); /* ekran was busy for a second: no leap of the whole way */
    rozped_krok(&r, 1.0f, &dx, &dy);
    EXPECT(dy > 0 && dy <= 1500 && r.trwa);
    rozped_krok(&r, 0, &dx, &dy);
    EXPECT(dy == 0 && r.trwa);
    rozped_start(&r, INT32_MAX, INT32_MIN); /* whatever comes: within the message's limits */
    rozped_krok(&r, 0.05f, &dx, &dy);
    EXPECT(dx == K1_PRZEWIN_MAKS && dy == -K1_PRZEWIN_MAKS);
    return K1_TEST_KONIEC("test_rozped");
}
