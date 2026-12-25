/* K1 — host test of the service protocol: the touchpad (0.30.0, ADR 0115; test_komunikat.h) — its setting, a pinch over
 * a window, three fingers for the shell. */
#define K1_TEST_CZESC
#include "test_komunikat.h"

void gladzik(void)
{
    /* 0.30.0: gładzik — szybkość 1..3, cztery wyłączniki */
    EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_GLADZIK, K1_GLADZIK_DOMYSLNY, 0, 0, 0), K1_KIER_DO_EKRANU) &&
           ok(K(K1_KOM_USTAW, 0, K1_UST_GLADZIK, K1_GLADZIK_MASKA, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_GLADZIK, K1_GLADZIK_BEZ_GESTOW, 0, 0, 0), K1_KIER_DO_EKRANU)); /* bez szybkości */
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_GLADZIK, K1_GLADZIK_MASKA + 1, 0, 0, 0), K1_KIER_DO_EKRANU) &&
           zle(K(K1_KOM_USTAW, 0, K1_UST_GLADZIK, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    /* 0.30.0 (ADR 0115): szczypanie nad oknem, gest trzema palcami dla pulpitu */
    EXPECT(ok(K(K1_KOM_SZCZYPANIE, 1, 40, -3, K1_SZCZYP_START, K1_SZCZYP_JEDEN, 0), K1_KIER_OD_EKRANU) &&
           ok(K(K1_KOM_SZCZYPANIE, 1, 40, 3, K1_SZCZYP_ZMIANA, K1_SZCZYP_MAKS, 0), K1_KIER_OD_EKRANU) &&
           ok(K(K1_KOM_SZCZYPANIE, 1, 40, 3, K1_SZCZYP_KONIEC, K1_SZCZYP_MIN, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_SZCZYPANIE, 1, 0, 0, K1_SZCZYP_START, 1200, 0), K1_KIER_OD_EKRANU)); /* początek = 1 */
    EXPECT(zle(K(K1_KOM_SZCZYPANIE, 0, 0, 0, K1_SZCZYP_ZMIANA, 1200, 0), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_SZCZYPANIE, 1, 0, 0, 0, 1200, 0), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_SZCZYPANIE, 1, 0, 0, 4, 1200, 0), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_SZCZYPANIE, 1, 0, 0, K1_SZCZYP_ZMIANA, K1_SZCZYP_MIN - 1, 0), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_SZCZYPANIE, 1, 0, 0, K1_SZCZYP_ZMIANA, K1_SZCZYP_MAKS + 1, 0), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_SZCZYPANIE, 1, 0, 0, K1_SZCZYP_ZMIANA, 1200, 1), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_SZCZYPANIE, 1, 0, 0, K1_SZCZYP_ZMIANA, 1200, 0), K1_KIER_DO_EKRANU)); /* klient nie wysyła */
    EXPECT(ok(K(K1_KOM_GEST, 0, K1_GEST_GORA, 0, 0, 0, 0), K1_KIER_OD_EKRANU) &&
           ok(K(K1_KOM_GEST, 0, K1_GEST_PRAWO, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_GEST, 0, 0, 0, 0, 0, 0), K1_KIER_OD_EKRANU) && zle(K(K1_KOM_GEST, 0, 5, 0, 0, 0, 0), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_GEST, 1, 1, 0, 0, 0, 0), K1_KIER_OD_EKRANU) && zle(K(K1_KOM_GEST, 0, 1, 1, 0, 0, 0), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_GEST, 0, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
}
