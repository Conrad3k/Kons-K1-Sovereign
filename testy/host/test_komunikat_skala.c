/* K1 — host test of the service protocol: the interface scale (0.21.0 step 3, ADR 0089) — the user's choice
 * K1_UST_SKALA (Ustawienia → ekran, ekran → everyone) and the scale in force K1_UST_SKALA_EKRANU (ekran only, right
 * before WITAJ); src/wspolne/k1_kom_ekran.c. Part of test_komunikat (test_komunikat.h). */
#define K1_TEST_CZESC
#include "test_komunikat.h"
#include "k1_skala.h"

void skala(void)
{
    static const int32_t dobre[] = { 75, 100, 125, 150 }, zle_wartosci[] = { -1, 1, 50, 74, 76, 110, 175, 200 };
    size_t i;
    /* the choice: automatic or one of the scales, both ways */
    EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_SKALA, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    for (i = 0; i < sizeof dobre / sizeof dobre[0]; i++) {
        EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_SKALA, dobre[i], 0, 0, 0), K1_KIER_DO_EKRANU));
        EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA, dobre[i], 0, 0, 0), K1_KIER_OD_EKRANU));
        /* the scale in force: from ekran only, never 0 (ekran has chosen) */
        EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_EKRANU, dobre[i], 0, 0, 0), K1_KIER_OD_EKRANU));
        EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_SKALA_EKRANU, dobre[i], 0, 0, 0), K1_KIER_DO_EKRANU));
    }
    for (i = 0; i < sizeof zle_wartosci / sizeof zle_wartosci[0]; i++) {
        EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_SKALA, zle_wartosci[i], 0, 0, 0), K1_KIER_DO_EKRANU));
        EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA, zle_wartosci[i], 0, 0, 0), K1_KIER_OD_EKRANU));
        EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_EKRANU, zle_wartosci[i], 0, 0, 0), K1_KIER_OD_EKRANU));
    }
    EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_EKRANU, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    /* the other fields stay 0 */
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_SKALA, 125, 1, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAW, 1, K1_UST_SKALA, 125, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_EKRANU, 150, 0, 0, 1), K1_KIER_OD_EKRANU));
    /* step 8: the automatic scale — from ekran only, 100–150 % (the automat never gives 75 %) */
    EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_AUTO, 100, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_AUTO, 125, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_AUTO, 150, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_AUTO, 75, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_SKALA_AUTO, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_SKALA_AUTO, 125, 0, 0, 0), K1_KIER_DO_EKRANU));
    /* whether a scale fits a screen: above 100 % the screen in interface px at least 1024 × 640 */
    EXPECT(k1_skala_miesci(800, 600, 100) && k1_skala_miesci(800, 600, 75) && !k1_skala_miesci(800, 600, 125));
    EXPECT(!k1_skala_miesci(1366, 768, 125) && k1_skala_miesci(1600, 900, 125) && !k1_skala_miesci(1600, 900, 150));
    EXPECT(k1_skala_miesci(1920, 1080, 150) && k1_skala_miesci(1536, 960, 150) && !k1_skala_miesci(1535, 960, 150));
    EXPECT(k1_skala_miesci(2560, 1600, 150) && !k1_skala_miesci(1920, 959, 150));
    /* the keys before them still mean what they meant; nothing after the last */
    EXPECT(K1_UST_SKALA == K1_UST_OPIS + 1 && K1_UST_SKALA_AUTO == K1_UST_SKALA_EKRANU + 1);
    EXPECT(K1_UST_MAKS >= K1_UST_SKALA_AUTO); /* 0.23.0: K1_UST_JASNOSC after it (test_komunikat_jasnosc.c) */
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_MAKS + 1, 100, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_MAKS + 1, 100, 0, 0, 0), K1_KIER_OD_EKRANU));
}
