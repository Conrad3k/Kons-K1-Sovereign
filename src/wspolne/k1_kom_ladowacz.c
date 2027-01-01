/* K1 — checking the messages of the kernel module loader (0.33.0, ADR 0134): nadzorca ↔ ladowacz.
 * One of the groups of k1_komunikat_sprawdz (k1_kom_wew.h). */
#include "k1_kom_wew.h"

#include "k1_bez_ster.h"
#include "k1_moduly.h"

int k1_kom_sprawdz_ladowacz(const struct k1_komunikat *k, enum k1_kanal_kierunek kier)
{
    switch (k->typ) {
    case K1_KOM_LAD_ZAMONTUJ:
        return kier == K1_KIER_DO_LADOWACZA && k->obiekt == 0 && w(k->a, 0, K1_LAD_DM_MAKS) && zera(k, 1);
    case K1_KOM_LAD_ALIAS:
        return kier == K1_KIER_DO_LADOWACZA && k->obiekt == 0 && w(k->a, 1, (int32_t)K1_LAD_PACZKA_MAKS) && zera(k, 1);
    case K1_KOM_LAD_MODUL:
        if (kier != K1_KIER_DO_LADOWACZA || k->obiekt != 0 || !zera(k, 2))
            return 0;
        if (k->a == K1_LAD_TEST_HWSIM)
            return w(k->b, 1, K1_LAD_HWSIM_MAKS);
        return k->a == K1_LAD_TEST_VHCI && k->b == 0;
    case K1_KOM_LAD_WYNIK:
        return kier == K1_KIER_OD_LADOWACZA && k->obiekt == 0 && (k->a == 0 || k->a == -1) &&
               w(k->b, 0, (int32_t)K1_MOD_MAKS) && w(k->c, 0, (int32_t)K1_MOD_MAKS) &&
               w(k->d, 0, (int32_t)K1_MOD_MAKS) && k->e == 0;
    case K1_KOM_SPRZET_BRAK:
        return kier == K1_KIER_OD_NADZORCY && k->obiekt == 0 && w(k->a, 0, K1_BRAK_WSZYSTKO) &&
               w(k->b, k->a != 0, k->a != 0 ? K1_BRAK_MAKS : 0) && zera(k, 2);
    default:
        return 0;
    }
}
