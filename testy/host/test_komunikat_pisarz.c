/* K1 — host test of the service protocol: writing onto a USB stick (0.30.0, ADR 0116; test_komunikat.h) — Pliki ↔ nadzorca,
 * Pliki ↔ pisarz, and Pliki → czytnik that the stick was written on. */
#define K1_TEST_CZESC
#include "test_komunikat.h"

#include "k1_pendrive.h"

static void nadzorca_i_pliki(void)
{
    const enum k1_kanal_kierunek ON = K1_KIER_OD_NADZORCY, DN = K1_KIER_DO_NADZORCY;
    const enum k1_komunikat_typ prosby[] = { K1_KOM_PENDRIVE_PISZ, K1_KOM_PENDRIVE_WYSUN };
    for (int i = 0; i < 2; i++) {
        EXPECT(ok(K(prosby[i], 1, 0, 0, 0, 0, 0), DN) && ok(K(prosby[i], K1_PENDRIVE_MAKS, 0, 0, 0, 0, 0), DN));
        EXPECT(zle(K(prosby[i], 0, 0, 0, 0, 0, 0), DN) && zle(K(prosby[i], K1_PENDRIVE_MAKS + 1, 0, 0, 0, 0, 0), DN) &&
               zle(K(prosby[i], 1, 1, 0, 0, 0, 0), DN) && zle(K(prosby[i], 1, 0, 0, 0, 0, 1), DN) &&
               zle(K(prosby[i], 1, 0, 0, 0, 0, 0), ON) && !k1_komunikat_z_deskryptorem(prosby[i], DN));
    }
    EXPECT(ok(K(K1_KOM_PENDRIVE_PISARZ, 1, 1, 0, 0, 0, 0), ON) && ok(K(K1_KOM_PENDRIVE_PISARZ, 2, 0, 0, 0, 0, 0), ON));
    EXPECT(zle(K(K1_KOM_PENDRIVE_PISARZ, 1, 2, 0, 0, 0, 0), ON) && zle(K(K1_KOM_PENDRIVE_PISARZ, 0, 1, 0, 0, 0, 0), ON) &&
           zle(K(K1_KOM_PENDRIVE_PISARZ, 1, 1, 1, 0, 0, 0), ON) && zle(K(K1_KOM_PENDRIVE_PISARZ, 1, 1, 0, 0, 0, 0), DN));
    const struct k1_komunikat jest = k1_komunikat_nowy(K1_KOM_PENDRIVE_PISARZ, 1, 1, 0, 0, 0, 0),
                              nie = k1_komunikat_nowy(K1_KOM_PENDRIVE_PISARZ, 1, 0, 0, 0, 0, 0);
    EXPECT(k1_komunikat_ma_deskryptor(&jest, ON) && !k1_komunikat_ma_deskryptor(&nie, ON)); /* a refusal: no channel */
    EXPECT(ok(K(K1_KOM_PEN_ZAPOMNIJ, 0, 0, 0, 0, 0, 0), K1_KIER_DO_CZYTNIKA) &&
           zle(K(K1_KOM_PEN_ZAPOMNIJ, 1, 0, 0, 0, 0, 0), K1_KIER_DO_CZYTNIKA) &&
           zle(K(K1_KOM_PEN_ZAPOMNIJ, 0, 0, 0, 0, 0, 0), K1_KIER_OD_CZYTNIKA));
}

static void do_pisarza(void)
{
    const enum k1_kanal_kierunek DO = K1_KIER_DO_PISARZA, OD = K1_KIER_OD_PISARZA;
    const int32_t G = K1_PEN_GLEBOKOSC, MB1 = (int32_t)K1_DOK_KAWALEK;
    EXPECT(ok(K(K1_KOM_PISZ_FOLDER, 0, 0, 1, 0, 0, 0), DO) && ok(K(K1_KOM_PISZ_FOLDER, 0, G, K1_DOK_NAZWA - 1, 0, 0, 0), DO));
    EXPECT(zle(K(K1_KOM_PISZ_FOLDER, 0, G + 1, 1, 0, 0, 0), DO) && zle(K(K1_KOM_PISZ_FOLDER, 0, -1, 1, 0, 0, 0), DO) &&
           zle(K(K1_KOM_PISZ_FOLDER, 0, 0, 0, 0, 0, 0), DO) && zle(K(K1_KOM_PISZ_FOLDER, 0, 0, K1_DOK_NAZWA, 0, 0, 0), DO) &&
           zle(K(K1_KOM_PISZ_FOLDER, 1, 0, 1, 0, 0, 0), DO) && zle(K(K1_KOM_PISZ_FOLDER, 0, 0, 1, 1, 0, 0), DO) &&
           zle(K(K1_KOM_PISZ_FOLDER, 0, 0, 1, 0, 0, 0), OD) && zle(K(K1_KOM_PISZ_FOLDER, 0, 0, 1, 0, 0, 0), K1_KIER_DO_CZYTNIKA));
    /* a file: empty, of 4 GiB, over it, a negative size */
    EXPECT(ok(K(K1_KOM_PISZ_PLIK, 0, 3, 8, 0, 0, 0), DO) && ok(K(K1_KOM_PISZ_PLIK, 0, 0, 8, 0, 1, 0), DO));
    EXPECT(zle(K(K1_KOM_PISZ_PLIK, 0, 0, 8, 1, 1, 0), DO) && zle(K(K1_KOM_PISZ_PLIK, 0, 0, 8, 0, -1, 0), DO) &&
           zle(K(K1_KOM_PISZ_PLIK, 0, 0, 8, 5, 0, 1), DO) && zle(K(K1_KOM_PISZ_PLIK, 0, G + 1, 8, 5, 0, 0), DO));
    EXPECT(ok(K(K1_KOM_PISZ_KAWALEK, 0, MB1, 0, 0, 0, 0), DO) && ok(K(K1_KOM_PISZ_KAWALEK, 0, 1, 4095, 0, 0, 0), DO) &&
           ok(K(K1_KOM_PISZ_KAWALEK, 0, 0, 0, 0, 0, 0), DO));
    EXPECT(zle(K(K1_KOM_PISZ_KAWALEK, 0, MB1 + 1, 0, 0, 0, 0), DO) && zle(K(K1_KOM_PISZ_KAWALEK, 0, 1, 4096, 0, 0, 0), DO) &&
           zle(K(K1_KOM_PISZ_KAWALEK, 0, 1, -1, 0, 0, 0), DO) && zle(K(K1_KOM_PISZ_KAWALEK, 0, 0, 1, 0, 0, 0), DO) &&
           zle(K(K1_KOM_PISZ_KAWALEK, 0, 1, 0, 1, 0, 0), DO));
    /* a name and deleting: at least the entry itself */
    EXPECT(ok(K(K1_KOM_PISZ_NAZWA, 0, 1, 5, 0, 0, 0), DO) && ok(K(K1_KOM_PISZ_NAZWA, 0, G + 1, 5, 0, 0, 0), DO) &&
           ok(K(K1_KOM_PISZ_USUN, 0, 1, 0, 0, 0, 0), DO) && ok(K(K1_KOM_PISZ_USUN, 0, G + 1, 0, 0, 0, 0), DO));
    EXPECT(zle(K(K1_KOM_PISZ_NAZWA, 0, 0, 5, 0, 0, 0), DO) && zle(K(K1_KOM_PISZ_NAZWA, 0, 1, 0, 0, 0, 0), DO) &&
           zle(K(K1_KOM_PISZ_USUN, 0, 0, 0, 0, 0, 0), DO) && zle(K(K1_KOM_PISZ_USUN, 0, G + 2, 0, 0, 0, 0), DO) &&
           zle(K(K1_KOM_PISZ_USUN, 0, 1, 1, 0, 0, 0), DO));
    const struct k1_komunikat kaw = k1_komunikat_nowy(K1_KOM_PISZ_KAWALEK, 0, 5, 0, 0, 0, 0),
                              dosc = k1_komunikat_nowy(K1_KOM_PISZ_KAWALEK, 0, 0, 0, 0, 0, 0);
    EXPECT(k1_komunikat_ma_deskryptor(&kaw, DO) && !k1_komunikat_ma_deskryptor(&dosc, DO));
    for (int t = K1_KOM_PISZ_FOLDER; t <= K1_KOM_PISZ_USUN; t++)
        EXPECT(k1_komunikat_z_deskryptorem((uint16_t)t, DO) && !k1_komunikat_z_deskryptorem((uint16_t)t, OD));
}

static void od_pisarza(void)
{
    const enum k1_kanal_kierunek DO = K1_KIER_DO_PISARZA, OD = K1_KIER_OD_PISARZA;
    EXPECT(ok(K(K1_KOM_PISZ_STAN, 0, 16, 0, 0, 0, 0), OD) && ok(K(K1_KOM_PISZ_STAN, 0, 32, 0, 0, 0, 0), OD) &&
           ok(K(K1_KOM_PISZ_STAN, 0, K1_WOL_EXFAT, 0, 0, 0, 0), OD) && ok(K(K1_KOM_PISZ_STAN, 0, 0, K1_PEN_BLAD_TYLKO, 0, 0, 0), OD));
    EXPECT(zle(K(K1_KOM_PISZ_STAN, 0, 12, 0, 0, 0, 0), OD) && zle(K(K1_KOM_PISZ_STAN, 0, K1_WOL_NTFS, 0, 0, 0, 0), OD) && /* never written */
           zle(K(K1_KOM_PISZ_STAN, 0, 0, 0, 0, 0, 0), OD) && zle(K(K1_KOM_PISZ_STAN, 0, 32, -38, 0, 0, 0), OD) &&
           zle(K(K1_KOM_PISZ_STAN, 0, 0, K1_PEN_BLAD_MIN - 1, 0, 0, 0), OD) && zle(K(K1_KOM_PISZ_STAN, 0, 32, 0, 0, 0, 0), DO));
    EXPECT(ok(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_FOLDER, 0, 0x1000, 1, 1), OD) && ok(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_PLIK, 0, 0, 0, 0), OD) &&
           ok(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_USUN, 0, 0, 0, 0), OD) &&
           ok(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_KAWALEK, K1_PEN_BLAD_MIEJSCE, 0, 0, 0), OD));
    EXPECT(zle(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_FOLDER, 0, 0x1000, 0, 0), OD) &&                /* a place without an entry */
           zle(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_FOLDER, K1_PEN_BLAD_ZAPIS, 0, 0, 1), OD) &&     /* failed, yet an entry */
           zle(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_USUN, 0, 1, 0, 1), OD) && zle(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_STAN, 0, 0, 0, 0), OD) &&
           zle(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PEN_SPIS, 0, 0, 0, 0), OD) && zle(K(K1_KOM_PISZ_WYNIK, 0, K1_KOM_PISZ_PLIK, 1, 0, 0, 0), OD) &&
           zle(K(K1_KOM_PISZ_WYNIK, 1, K1_KOM_PISZ_PLIK, 0, 0, 0, 0), OD) && !k1_komunikat_z_deskryptorem(K1_KOM_PISZ_WYNIK, OD));
}

void pisarz(void)
{
    nadzorca_i_pliki();
    do_pisarza();
    od_pisarza();
}
