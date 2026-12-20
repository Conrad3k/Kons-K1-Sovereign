/* K1 — host test of the rule "a session with fast graphics still draws with the processor" (src/strefa/rysowanie.c,
 * 0.25.1): two measurements in a row with the windows' pictures in memory count, one does not (a menu, a dialog); a
 * still page (few buffers) and a session drawing with the card never count; a measurement between them starts the count
 * again; the reason follows what the VMM knows of the card; it is said once in the zone's life. */
#include "k1_test_host.h"
#include "k1_komunikat.h"
#include "rysowanie.h"

static const struct rysowanie_karta MIMO = { 1, 0, 1, 1, 0 };

static struct rysowanie_karta z_zgl(uint32_t z)
{
    return (struct rysowanie_karta){ 1, 0, 1, 1, z };
}

static void t_dwa_pod_rzad(void)
{
    struct rysowanie r = { 0 };
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == 0);                         /* one: maybe a menu */
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == K1_STREFA_PROC_MIMO_KARTY); /* two in a row */
    EXPECT(rysowanie_ocen(&r, 0, 300, &MIMO) == 0);                         /* once in the zone's life */
    EXPECT(rysowanie_ocen(&r, 0, 600, &MIMO) == 0);
}

static void t_dmabuf_bez_karty(void)
{
    struct rysowanie r = { 0 };
    struct rysowanie_karta k = z_zgl(10);
    EXPECT(rysowanie_ocen(&r, 300, 0, &k) == 0);                            /* real GPU drawing: delta=10 */
    k = z_zgl(25);
    EXPECT(rysowanie_ocen(&r, 300, 0, &k) == 0);                            /* delta=15 */
    EXPECT(rysowanie_ocen(&r, 300, 0, &k) == 0);                            /* SW-WR dmabuf, delta=0 (1st) */
    EXPECT(rysowanie_ocen(&r, 300, 0, &k) == K1_STREFA_PROC_MIMO_KARTY);    /* SW-WR dmabuf, delta=0 (2nd) */
}

static void t_przerwa(void)
{
    struct rysowanie r = { 0 };
    struct rysowanie_karta k1 = z_zgl(5), k2 = z_zgl(20);
    EXPECT(rysowanie_ocen(&r, 0, 300, &k1) == 0);
    EXPECT(rysowanie_ocen(&r, 300, 10, &k2) == 0); /* the card drew (delta=15): resets streak */
    EXPECT(rysowanie_ocen(&r, 0, 300, &k2) == 0);
    EXPECT(rysowanie_ocen(&r, 0, 2, &k2) == 0);    /* quiet window (<5): keeps streak */
    EXPECT(rysowanie_ocen(&r, 0, 300, &k2) == K1_STREFA_PROC_MIMO_KARTY);
}

static void t_granice(void)
{
    struct rysowanie r = { 0 };
    struct rysowanie_karta k = z_zgl(0);
    for (int i = 0; i < 10; i++) { /* the card's pictures with actual GPU submissions: never */
        k.zgloszenia += 10;
        EXPECT(rysowanie_ocen(&r, 600, 40, &k) == 0);
    }
    for (int i = 0; i < 10; i++) { /* exactly a quarter of the card with GPU submissions: never */
        k.zgloszenia += 5;
        EXPECT(rysowanie_ocen(&r, 25, 100, &k) == 0);
    }
    for (int i = 0; i < 10; i++) /* 19 total, none of the card: too few to report */
        EXPECT(rysowanie_ocen(&r, 0, RYSOWANIE_PAMIECI_MIN - 1, &k) == 0);
    EXPECT(rysowanie_ocen(&r, 24, 100, &k) == 0); /* just under a quarter */
    EXPECT(rysowanie_ocen(&r, 0, RYSOWANIE_PAMIECI_MIN, &k) == K1_STREFA_PROC_MIMO_KARTY);
    struct rysowanie d = { 0 };
    struct rysowanie_karta kd = z_zgl(0);
    kd.zgloszenia += 10;
    EXPECT(rysowanie_ocen(&d, 1u << 24, 1u << 24, &kd) == 0); /* the largest numbers: no overflow in karty * 4 */
    kd.zgloszenia += 10;
    EXPECT(rysowanie_ocen(&d, 1u << 22, 1u << 24, &kd) == 0);
    EXPECT(rysowanie_ocen(&d, (1u << 22) - 1, 1u << 24, &kd) == 0); /* just under a quarter: the first of two */
    EXPECT(rysowanie_ocen(&d, (1u << 22) - 1, 1u << 24, &kd) == K1_STREFA_PROC_MIMO_KARTY);
}

static int powod(struct rysowanie_karta k)
{
    struct rysowanie r = { 0 };
    rysowanie_ocen(&r, 0, 100, &k);
    return rysowanie_ocen(&r, 0, 100, &k);
}

static void t_powody(void)
{
    EXPECT(powod((struct rysowanie_karta){ 0, 0, 0, 0, 0 }) == K1_STREFA_PROC_BEZ_MOSTU);
    EXPECT(powod((struct rysowanie_karta){ 0, 1, 3, 3, 0 }) == K1_STREFA_PROC_BEZ_MOSTU); /* no bridge: nothing else counts */
    EXPECT(powod((struct rysowanie_karta){ 1, 1, 2, 5, 0 }) == K1_STREFA_PROC_POSREDNIK);
    EXPECT(powod((struct rysowanie_karta){ 1, 1, 0, 0, 0 }) == K1_STREFA_PROC_POSREDNIK);
    EXPECT(powod((struct rysowanie_karta){ 1, 0, 0, 0, 0 }) == K1_STREFA_PROC_BEZ_KARTY);
    EXPECT(powod((struct rysowanie_karta){ 1, 0, 0, 4, 0 }) == K1_STREFA_PROC_ZAMKNELA);
    EXPECT(powod((struct rysowanie_karta){ 1, 0, 2, 4, 0 }) == K1_STREFA_PROC_MIMO_KARTY);
}

int main(void)
{
    t_dwa_pod_rzad();
    t_dmabuf_bez_karty();
    t_przerwa();
    t_granice();
    t_powody();
    return K1_TEST_KONIEC("test_rysowanie");
}
