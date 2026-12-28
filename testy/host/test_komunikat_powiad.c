/* K1 — host test of the service protocol: the notifications of a zone's programs and their switches (0.32.0, ADR 0128;
 * test_komunikat.h). */
#define K1_TEST_CZESC
#include "k1_czas.h"
#include "k1_powiad.h"
#include "test_komunikat.h"

static void od_strefy(void)
{
    const enum k1_kanal_kierunek d = K1_KIER_DO_NADZORCY, o = K1_KIER_OD_NADZORCY;
    const int32_t nr = (int32_t)K1_PS_NR_MAKS;
    EXPECT(ok(K(K1_KOM_STREFA_POWIAD, 1, K1_POWIAD_MIN, 0, 0, 0, 0), d) && ok(K(K1_KOM_STREFA_POWIAD, K1_PS_NR_MAKS, K1_POWIAD_MAKS, 0, 0, 0, 0), d) &&
           ok(K(K1_KOM_STREFA_POWIAD, 1, 0, 0, 0, 0, 0), d)); /* taken back */
    EXPECT(zle(K(K1_KOM_STREFA_POWIAD, 0, 9, 0, 0, 0, 0), d) && zle(K(K1_KOM_STREFA_POWIAD, 1, K1_POWIAD_MAKS + 1, 0, 0, 0, 0), d) &&
           zle(K(K1_KOM_STREFA_POWIAD, 1, 1, 0, 0, 0, 0), d) && zle(K(K1_KOM_STREFA_POWIAD, 1, -1, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_STREFA_POWIAD, 1, 9, 1, 0, 0, 0), d) && zle(K(K1_KOM_STREFA_POWIAD, 1, 9, 0, 0, 0, 1), d) &&
           zle(K(K1_KOM_STREFA_POWIAD, 1, 9, 0, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_POWIADOMIENIE, 1, 1, 9, 0, 0, 0), o) && ok(K(K1_KOM_POWIADOMIENIE, K1_STREFY_MAKS, nr, 0, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_POWIADOMIENIE, 0, 1, 9, 0, 0, 0), o) && zle(K(K1_KOM_POWIADOMIENIE, K1_STREFY_MAKS + 1, 1, 9, 0, 0, 0), o) &&
           zle(K(K1_KOM_POWIADOMIENIE, 1, 0, 9, 0, 0, 0), o) && zle(K(K1_KOM_POWIADOMIENIE, 1, 1, K1_POWIAD_MAKS + 1, 0, 0, 0), o) &&
           zle(K(K1_KOM_POWIADOMIENIE, 1, 1, 9, 1, 0, 0), o) && zle(K(K1_KOM_POWIADOMIENIE, 1, 1, 9, 0, 0, 0), d));
}

static void odpowiedzi(void)
{
    const enum k1_kanal_kierunek d = K1_KIER_DO_NADZORCY, o = K1_KIER_OD_NADZORCY;
    EXPECT(ok(K(K1_KOM_POWIADOMIENIE_ODP, 2, 1, K1_POWIAD_ZAMKNIETE, 0, 0, 0), d) && ok(K(K1_KOM_POWIADOMIENIE_ODP, 2, 1, K1_POWIAD_KLIK, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_POWIADOMIENIE_ODP, 0, 1, 0, 0, 0, 0), d) && zle(K(K1_KOM_POWIADOMIENIE_ODP, 2, 0, 0, 0, 0, 0), d) &&
           zle(K(K1_KOM_POWIADOMIENIE_ODP, 2, 1, K1_POWIAD_KLIK + 1, 0, 0, 0), d) && zle(K(K1_KOM_POWIADOMIENIE_ODP, 2, 1, -1, 0, 0, 0), d) &&
           zle(K(K1_KOM_POWIADOMIENIE_ODP, 2, 1, 0, 1, 0, 0), d) && zle(K(K1_KOM_POWIADOMIENIE_ODP, 2, 1, 0, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_STREFA_POWIAD_ODP, 1, K1_POWIAD_KLIK, 0, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_STREFA_POWIAD_ODP, 0, 0, 0, 0, 0, 0), o) && zle(K(K1_KOM_STREFA_POWIAD_ODP, 1, 2, 0, 0, 0, 0), o) &&
           zle(K(K1_KOM_STREFA_POWIAD_ODP, 1, 0, 1, 0, 0, 0), o) && zle(K(K1_KOM_STREFA_POWIAD_ODP, 1, 0, 0, 0, 0, 0), d));
    /* only a text brings a descriptor */
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_STREFA_POWIAD, d) && k1_komunikat_z_deskryptorem(K1_KOM_POWIADOMIENIE, o) &&
           !k1_komunikat_z_deskryptorem(K1_KOM_POWIADOMIENIE_ODP, d) && !k1_komunikat_z_deskryptorem(K1_KOM_STREFA_POWIAD_ODP, o));
}

static void ustawienia(void)
{
    const enum k1_kanal_kierunek e = K1_KIER_DO_EKRANU;
    EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_POWIADOMIENIA, 0, 0, 0, 0), e) && ok(K(K1_KOM_USTAW, 0, K1_UST_POWIADOMIENIA, K1_POWIAD_MASKA, 0, 0, 0), e));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_POWIADOMIENIA, K1_POWIAD_MASKA + 1, 0, 0, 0), e) &&
           zle(K(K1_KOM_USTAW, 0, K1_UST_POWIADOMIENIA, -1, 0, 0, 0), e));
    EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_POWIAD_STREFY, K1_STREFY_Z_POWIADOMIENIAMI, 0, 0, 0), e) &&
           ok(K(K1_KOM_USTAW, 0, K1_UST_POWIAD_STREFY, 0, 0, 0, 0), e));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_POWIAD_STREFY, 1 << (K1_STREFA_LIBREOFFICE - 1), 0, 0, 0), e)); /* its row does not have it */
    /* what shows from the start, and after a switch of the user */
    EXPECT(k1_powiad_strefy(0) == K1_STREFY_POWIAD_OD_RAZU && !(k1_powiad_strefy(0) >> (K1_STREFA_BANK - 1) & 1) &&
           !(k1_powiad_strefy(0) >> (K1_STREFA_PRYWATNA - 1) & 1) && (k1_powiad_strefy(0) >> (K1_STREFA_OGOLNA - 1) & 1));
    EXPECT((k1_powiad_strefy(1 << (K1_STREFA_BANK - 1)) >> (K1_STREFA_BANK - 1) & 1) &&
           !(k1_powiad_strefy(1 << (K1_STREFA_OGOLNA - 1)) >> (K1_STREFA_OGOLNA - 1) & 1));
    EXPECT(k1_powiad_strefy(-1) == (K1_STREFY_Z_POWIADOMIENIAMI & ~K1_STREFY_POWIAD_OD_RAZU));
    /* time zone setting (0.32.12) */
    EXPECT(ok(K(K1_KOM_USTAW, 0, K1_UST_STREFA_CZASU, 0, 0, 0, 0), e) &&
           ok(K(K1_KOM_USTAW, 0, K1_UST_STREFA_CZASU, 6, 0, 0, 0), e) &&
           ok(K(K1_KOM_USTAW, 0, K1_UST_STREFA_CZASU, K1_STREFY_CZASU_MAKS, 0, 0, 0), e));
    EXPECT(zle(K(K1_KOM_USTAW, 0, K1_UST_STREFA_CZASU, -1, 0, 0, 0), e) &&
           zle(K(K1_KOM_USTAW, 0, K1_UST_STREFA_CZASU, K1_STREFY_CZASU_MAKS + 1, 0, 0, 0), e));
    EXPECT(ok(K(K1_KOM_USTAWIENIE, 0, K1_UST_STREFA_CZASU, K1_STREFY_CZASU_MAKS, 0, 0, 0), K1_KIER_OD_EKRANU) &&
           zle(K(K1_KOM_USTAWIENIE, 0, K1_UST_STREFA_CZASU, K1_STREFY_CZASU_MAKS + 1, 0, 0, 0), K1_KIER_OD_EKRANU));
}

void powiad(void)
{
    od_strefy();
    odpowiedzi();
    ustawienia();
}
