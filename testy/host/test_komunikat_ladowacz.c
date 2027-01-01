/* K1 — host test of the service protocol: kernel module loader channel (0.33.0, ADR 0134; test_komunikat.h). */
#define K1_TEST_CZESC
#include "k1_bez_ster.h"
#include "k1_moduly.h"
#include "test_komunikat.h"

void ladowacz(void)
{
    const enum k1_kanal_kierunek d = K1_KIER_DO_LADOWACZA, o = K1_KIER_OD_LADOWACZA;

    /* K1_KOM_LAD_ZAMONTUJ: dm minor 0..K1_LAD_DM_MAKS, carries block fd */
    EXPECT(ok(K(K1_KOM_LAD_ZAMONTUJ, 0, 0, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_LAD_ZAMONTUJ, 0, K1_LAD_DM_MAKS, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ZAMONTUJ, 0, -1, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ZAMONTUJ, 0, K1_LAD_DM_MAKS + 1, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ZAMONTUJ, 1, 0, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ZAMONTUJ, 0, 0, 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ZAMONTUJ, 0, 0, 0, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_ZAMONTUJ, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));

    /* K1_KOM_LAD_ALIAS: byte size 1..K1_LAD_PACZKA_MAKS, carries sealed memfd */
    EXPECT(ok(K(K1_KOM_LAD_ALIAS, 0, 1, 0, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_LAD_ALIAS, 0, (int32_t)K1_LAD_PACZKA_MAKS, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ALIAS, 0, 0, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ALIAS, 0, (int32_t)K1_LAD_PACZKA_MAKS + 1, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ALIAS, 0, -1, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ALIAS, 1, 10, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ALIAS, 0, 10, 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_ALIAS, 0, 10, 0, 0, 0, 0), o));

    /* K1_KOM_LAD_MODUL: test-only virtual modules */
    EXPECT(ok(K(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_HWSIM, 1, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_HWSIM, K1_LAD_HWSIM_MAKS, 0, 0, 0), d));
    EXPECT(ok(K(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_VHCI, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_HWSIM, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_HWSIM, K1_LAD_HWSIM_MAKS + 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_VHCI, 1, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_MODUL, 0, 0, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_MODUL, 0, 3, 0, 0, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_VHCI, 0, 1, 0, 0), d));
    EXPECT(zle(K(K1_KOM_LAD_MODUL, 0, K1_LAD_TEST_VHCI, 0, 0, 0, 0), o));

    /* K1_KOM_LAD_WYNIK: status 0/-1, counts 0..K1_MOD_MAKS */
    EXPECT(ok(K(K1_KOM_LAD_WYNIK, 0, 0, 0, 0, 0, 0), o));
    EXPECT(ok(K(K1_KOM_LAD_WYNIK, 0, -1, 5, 2, (int32_t)K1_MOD_MAKS, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 0, 1, 0, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 0, -2, 0, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 0, 0, -1, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 0, 0, (int32_t)K1_MOD_MAKS + 1, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 0, 0, 0, -1, 0, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 0, 0, 0, 0, (int32_t)K1_MOD_MAKS + 1, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 0, 0, 0, 0, 0, 1), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 1, 0, 0, 0, 0, 0), o));
    EXPECT(zle(K(K1_KOM_LAD_WYNIK, 0, 0, 0, 0, 0, 0), d));

    /* K1_KOM_SPRZET_BRAK: kinds of devices without a driver, how many; to Ustawienia only */
    EXPECT(ok(K(K1_KOM_SPRZET_BRAK, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_SPRZET_BRAK, 0, K1_BRAK_WSZYSTKO, K1_BRAK_MAKS, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SPRZET_BRAK, 0, K1_BRAK_KAMERA, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SPRZET_BRAK, 0, 0, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SPRZET_BRAK, 0, K1_BRAK_WSZYSTKO + 1, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SPRZET_BRAK, 0, 1, K1_BRAK_MAKS + 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SPRZET_BRAK, 1, 1, 1, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SPRZET_BRAK, 0, 1, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));

    /* descriptors: only ZAMONTUJ and ALIAS carry one */
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_LAD_ZAMONTUJ, d));
    EXPECT(k1_komunikat_z_deskryptorem(K1_KOM_LAD_ALIAS, d));
    EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_LAD_MODUL, d));
    EXPECT(!k1_komunikat_z_deskryptorem(K1_KOM_LAD_WYNIK, o));
}
