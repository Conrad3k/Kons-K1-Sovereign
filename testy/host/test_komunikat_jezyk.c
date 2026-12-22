/* K1 — host test of the service protocol: the language (0.28.0, ADR 0100) — the setting K1_UST_JEZYK (Ustawienia and the
 * shell → ekran, ekran → everyone) and K1_KOM_JEZYK, the language and the theme between ekran and nadzorca (grubenv);
 * src/wspolne/k1_kom_ekran.c, k1_kom_nadzorca.c. Part of test_komunikat (test_komunikat.h). */
#define K1_TEST_CZESC
#include "k1_jezyk.h"
#include "test_komunikat.h"

void jezyk(void)
{
    static const int kierunki[] = { K1_KIER_STEROWANIE, K1_KIER_DO_NADZORCY };
    for (int j = K1_JEZYK_POLSKI; j <= K1_JEZYK_MAKS; j++) {
        EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_JEZYK, j, 0, 0, 0), K1_KIER_DO_EKRANU));
        EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_JEZYK, j, 0, 0, 0), K1_KIER_OD_EKRANU));
    }
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_JEZYK, K1_JEZYK_MAKS + 1, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_JEZYK, -1, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_JEZYK, K1_JEZYK_MAKS + 1, 0, 0, 0), K1_KIER_OD_EKRANU));
    /* it is the last setting: the ones before it keep their numbers (saved vaults, older programs) */
    EXPECT(K1_UST_JEZYK == K1_UST_ODSWIEZANIE + 1 && K1_UST_MAKS == K1_UST_JEZYK);
    /* both, on ekran's control channel only, both ways */
    for (size_t i = 0; i < sizeof kierunki / sizeof kierunki[0]; i++) {
        enum k1_kanal_kierunek kier = (enum k1_kanal_kierunek)kierunki[i];
        EXPECT(ok(K(K1_KOM_JEZYK, 0, K1_JEZYK_POLSKI, 0, 0, 0, 0), kier));
        EXPECT(ok(K(K1_KOM_JEZYK, 0, K1_JEZYK_ANGIELSKI, 1, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, K1_JEZYK_MAKS + 1, 0, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, -1, 0, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 2, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 1, 0, 0, 0, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 1, 0, 0), kier));
        EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 0, 0, 1), kier));
        EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_JEZYK, kier));
    }
    EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_JEZYK, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
}
