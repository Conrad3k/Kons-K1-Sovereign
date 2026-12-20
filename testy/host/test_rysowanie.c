/* K1 — host test of the rule "a session with fast graphics still draws with the processor" (src/strefa/rysowanie.c,
 * 0.25.1): two measurements in a row with the windows' pictures in memory count, one does not (a menu, a dialog); a
 * still page (few buffers) and a session drawing with the card never count; a measurement between them starts the count
 * again; the reason follows what the VMM knows of the card; it is said once in the zone's life. */
#include "k1_test_host.h"
#include "k1_komunikat.h"
#include "rysowanie.h"

static const struct rysowanie_karta MIMO = { 1, 0, 1, 1 };

static void t_dwa_pod_rzad(void)
{
    struct rysowanie r = { 0 };
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == 0);                         /* one: maybe a menu */
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == K1_STREFA_PROC_MIMO_KARTY); /* two in a row */
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == 0);                         /* once in the zone's life */
    EXPECT(rysowanie_ocen(&r, 0, 600, &MIMO) == 0);
}

static void t_przerwa(void)
{
    struct rysowanie r = { 0 };
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == 0);
    EXPECT(rysowanie_ocen(&r, 300, 10, &MIMO) == 0);  /* the card drew: the count starts again */
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == 0);
    EXPECT(rysowanie_ocen(&r, 0, 19, &MIMO) == 0);    /* a still page: too few to say anything — starts again too */
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == 0);
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == K1_STREFA_PROC_MIMO_KARTY);
}

static void t_granice(void)
{
    struct rysowanie r = { 0 };
    for (int i = 0; i < 10; i++) /* the card's pictures with a few in memory (a menu): never */
        EXPECT(rysowanie_ocen(&r, 600, 40, &MIMO) == 0);
    for (int i = 0; i < 10; i++) /* exactly a quarter of the card: still the card's (karty * 4 == pamieci) */
        EXPECT(rysowanie_ocen(&r, 25, 100, &MIMO) == 0);
    for (int i = 0; i < 10; i++) /* 19 in memory, none of the card: a still page */
        EXPECT(rysowanie_ocen(&r, 0, RYSOWANIE_PAMIECI_MIN - 1, &MIMO) == 0);
    EXPECT(rysowanie_ocen(&r, 24, 100, &MIMO) == 0); /* just under a quarter */
    EXPECT(rysowanie_ocen(&r, 0, RYSOWANIE_PAMIECI_MIN, &MIMO) == K1_STREFA_PROC_MIMO_KARTY);
    struct rysowanie d = { 0 };
    EXPECT(rysowanie_ocen(&d, 1u << 24, 1u << 24, &MIMO) == 0); /* the largest numbers: no overflow in karty * 4 */
    EXPECT(rysowanie_ocen(&d, 1u << 22, 1u << 24, &MIMO) == 0);
    EXPECT(rysowanie_ocen(&d, (1u << 22) - 1, 1u << 24, &MIMO) == 0); /* just under a quarter: the first of two */
    EXPECT(rysowanie_ocen(&d, (1u << 22) - 1, 1u << 24, &MIMO) == K1_STREFA_PROC_MIMO_KARTY);
}

static int powod(struct rysowanie_karta k)
{
    struct rysowanie r = { 0 };
    rysowanie_ocen(&r, 0, 100, &k);
    return rysowanie_ocen(&r, 0, 100, &k);
}

static void t_powody(void)
{
    EXPECT(powod((struct rysowanie_karta){ 0, 0, 0, 0 }) == K1_STREFA_PROC_BEZ_MOSTU);
    EXPECT(powod((struct rysowanie_karta){ 0, 1, 3, 3 }) == K1_STREFA_PROC_BEZ_MOSTU); /* no bridge: nothing else counts */
    EXPECT(powod((struct rysowanie_karta){ 1, 1, 2, 5 }) == K1_STREFA_PROC_POSREDNIK);
    EXPECT(powod((struct rysowanie_karta){ 1, 1, 0, 0 }) == K1_STREFA_PROC_POSREDNIK);
    EXPECT(powod((struct rysowanie_karta){ 1, 0, 0, 0 }) == K1_STREFA_PROC_BEZ_KARTY);
    EXPECT(powod((struct rysowanie_karta){ 1, 0, 0, 4 }) == K1_STREFA_PROC_ZAMKNELA);
    EXPECT(powod((struct rysowanie_karta){ 1, 0, 2, 4 }) == K1_STREFA_PROC_MIMO_KARTY);
}

int main(void)
{
    t_dwa_pod_rzad();
    t_przerwa();
    t_granice();
    t_powody();
    return K1_TEST_KONIEC("test_rysowanie");
}
