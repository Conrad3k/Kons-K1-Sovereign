/* Test (host): the network in Zasoby — counters → KiB/s, ‰ of the link (k1_siec_pomiar.h, 0.24.0). */
#include "k1_siec_pomiar.h"
#include "k1_test_host.h"

int main(void)
{
    EXPECT(k1_siec_kibs(0, 1024, 1.0) == 1);
    EXPECT(k1_siec_kibs(1000, 1000 + 10 * 1024, 2.0) == 5);
    EXPECT(k1_siec_kibs(5000, 4000, 1.0) == 0); /* the counter went back: the card came again */
    EXPECT(k1_siec_kibs(0, 1024, 0.0) == 0 && k1_siec_kibs(0, 1024, -1.0) == 0);
    EXPECT(k1_siec_kibs(0, UINT64_MAX, 1.0) == K1_SIEC_KIBS_MAKS);
    EXPECT(k1_siec_kibs(0, 0, 1.0) == 0);
    /* 100 Mb/s = 12 207 KiB/s: half of it is 500 ‰; the busier way counts */
    EXPECT(k1_siec_promile(6104, 10, 100) == 500);
    EXPECT(k1_siec_promile(10, 6104, 100) == 500);
    EXPECT(k1_siec_promile(0, 0, 1000) == 0);
    EXPECT(k1_siec_promile(K1_SIEC_KIBS_MAKS, 0, 1) == 1000); /* never above the whole link */
    EXPECT(k1_siec_promile(100, 100, 0) == -1 && k1_siec_promile(100, 100, -1) == -1); /* speed unknown */
    EXPECT(k1_siec_promile(1, 0, 800000) == 0); /* a trickle on a fast link: 0 ‰ */
    return K1_TEST_KONIEC("test_siec_pomiar");
}
