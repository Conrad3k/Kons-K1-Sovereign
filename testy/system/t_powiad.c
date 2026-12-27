/* K1 — in-system test: the scenario of scripts/test-powiadomienia.sh (0.32.0, ADR 0128: notifications from a zone). The
 * disk "k1-test-powiad" beside "k1-test-opis": the test zone starts in its mode of notifications (gosc/powiad_proba.c),
 * then the test program gives the screen's description (t_opis.c) and the script clicks by names. No checks here. */
#include "k1_test.h"

void t_powiad_start(void)
{
    for (int i = 0; i < 600 && find_process("gui") <= 0; i++)
        msleep(100);
    msleep(3000);
    strefa_raz_start(K1_STREFA_TRYB_POWIAD);
}
