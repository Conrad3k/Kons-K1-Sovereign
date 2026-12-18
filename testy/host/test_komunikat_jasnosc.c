/* K1 — host test of the service protocol: the screen's brightness (0.23.0, ADR 0092) — the backlight from nadzorca
 * (PODSWIETLENIE, ekran's control channel, with its file) and the setting K1_UST_JASNOSC (Ustawienia and the shell →
 * ekran, ekran → everyone; 0 = no backlight, from ekran only); src/wspolne/k1_kom_ekran.c, k1_kom_nadzorca.c. Part of
 * test_komunikat (test_komunikat.h). */
#define K1_TEST_CZESC
#include "test_komunikat.h"

void jasnosc(void)
{
    static const int32_t dobre[] = { K1_JASNOSC_MIN, 10, 55, 100 }, zle_wartosci[] = { -1, 1, 4, 101, 255, 1000 };
    size_t i;
    /* the backlight: only from nadzorca on ekran's control channel, always with its file */
    EXPECT(ok(K(K1_KOM_PODSWIETLENIE, 0, 255, 128, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(ok(K(K1_KOM_PODSWIETLENIE, 0, 1, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(ok(K(K1_KOM_PODSWIETLENIE, 0, K1_PODSW_MAKS, K1_PODSW_MAKS, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_PODSWIETLENIE, K1_KIER_STEROWANIE));
    EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_PODSWIETLENIE, K1_KIER_DO_EKRANU));
    /* NEGATIVE: no levels, a level above the highest, too many levels, another field, another channel */
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 0, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 0, 255, 256, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 0, 255, -1, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 0, K1_PODSW_MAKS + 1, 5, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 1, 255, 128, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 0, 255, 128, 1, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 0, 255, 128, 0, 0, 1), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 0, 255, 128, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_PODSWIETLENIE, 0, 255, 128, 0, 0, 0), K1_KIER_OD_NADZORCY));
    /* the brightness: 5..100 % both ways */
    for (i = 0; i < sizeof dobre / sizeof dobre[0]; i++) {
        EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_JASNOSC, dobre[i], 0, 0, 0), K1_KIER_DO_EKRANU));
        EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_JASNOSC, dobre[i], 0, 0, 0), K1_KIER_OD_EKRANU));
    }
    for (i = 0; i < sizeof zle_wartosci / sizeof zle_wartosci[0]; i++) {
        EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_JASNOSC, zle_wartosci[i], 0, 0, 0), K1_KIER_DO_EKRANU));
        EXPECT(zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_JASNOSC, zle_wartosci[i], 0, 0, 0), K1_KIER_OD_EKRANU));
    }
    /* 0 = no backlight: ekran says it, nobody sets it (a dark screen) */
    EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_JASNOSC, 0, 0, 0, 0), K1_KIER_OD_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_JASNOSC, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_JASNOSC, 50, 1, 0, 0), K1_KIER_DO_EKRANU));
    EXPECT(zle(K(K1_KOM_USTAW, 1, K1_UST_JASNOSC, 50, 0, 0, 0), K1_KIER_DO_EKRANU));
    /* the keys before it still mean what they meant; nothing after the last */
    EXPECT(K1_UST_JASNOSC == K1_UST_SKALA_AUTO + 1 && K1_UST_MAKS == K1_UST_JASNOSC);
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_MAKS + 1, 50, 0, 0, 0), K1_KIER_DO_EKRANU));
}
