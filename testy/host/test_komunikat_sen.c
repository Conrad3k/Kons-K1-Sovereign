/* K1 — host test of the service protocol: sleep and the lock after it (0.29.0, ADR 0109); src/wspolne/k1_kom_sen.c,
 * WYLACZ a=3 in k1_kom_nadzorca.c. Part of test_komunikat (test_komunikat.h). */
#define K1_TEST_CZESC
#include "test_komunikat.h"

/* A message checked where it lies: read and written in the same place (fuzz_vsock did, and every one was refused — #184). */
static void w_miejscu(void)
{
    struct k1_komunikat k = K(K1_KOM_SEN, 0, 1, 0, 0, 0, 0), m = k;
    EXPECT(k1_komunikat_sprawdz(&m, sizeof m, K1_KIER_STEROWANIE, &m) == 0 && memcmp(&m, &k, sizeof k) == 0);
}

void sen(void)
{
    w_miejscu();
    /* the picture off and on: only nadzorca, on ekran's control channel */
    EXPECT(ok(K(K1_KOM_SEN, 0, 1, 0, 0, 0, 0), K1_KIER_STEROWANIE) && ok(K(K1_KOM_SEN, 0, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SEN, 0, 2, 0, 0, 0, 0), K1_KIER_STEROWANIE) && zle(K(K1_KOM_SEN, 1, 1, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(ok(K(K1_KOM_SEN, 0, 0, 1, 0, 0, 0), K1_KIER_STEROWANIE) && zle(K(K1_KOM_SEN, 0, 0, 2, 0, 0, 0), K1_KIER_STEROWANIE) &&
           zle(K(K1_KOM_SEN, 0, 0, 1, 1, 0, 0), K1_KIER_STEROWANIE)); /* the display from the beginning */
    EXPECT(zle(K(K1_KOM_SEN, 0, 1, 1, 0, 0, 0), K1_KIER_STEROWANIE) && zle(K(K1_KOM_SEN, 0, 1, 0, 0, 0, 1), K1_KIER_STEROWANIE));
    EXPECT(zle(K(K1_KOM_SEN, 0, 1, 0, 0, 0, 0), K1_KIER_DO_EKRANU) && zle(K(K1_KOM_SEN, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    /* ekran's answer and the sleep key */
    EXPECT(ok(K(K1_KOM_SEN_EKRAN, 0, K1_SEN_EKRAN_ZGASZONY, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_SEN_EKRAN, 0, K1_SEN_EKRAN_KLAWISZ, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_SEN_EKRAN, 0, K1_SEN_EKRAN_OBRAZ, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_SEN_EKRAN, 0, K1_SEN_EKRAN_DOTYK, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_SEN_EKRAN, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY) && zle(K(K1_KOM_SEN_EKRAN, 0, 5, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_SEN_EKRAN, 0, 1, 0, 0, 0, 0), K1_KIER_STEROWANIE) && zle(K(K1_KOM_SEN_EKRAN, 0, 1, 1, 0, 0, 0), K1_KIER_DO_NADZORCY));
    /* the lock: ekran is told both; skarbiec only ever opens it */
    EXPECT(ok(K(K1_KOM_BLOKADA, 0, 1, 0, 0, 0, 0), K1_KIER_STEROWANIE) && ok(K(K1_KOM_BLOKADA, 0, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(ok(K(K1_KOM_BLOKADA, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY) && zle(K(K1_KOM_BLOKADA, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_BLOKADA, 0, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU) && zle(K(K1_KOM_BLOKADA, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_BLOKADA, 0, 2, 0, 0, 0, 0), K1_KIER_STEROWANIE) && zle(K(K1_KOM_BLOKADA, 7, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    /* the last sleep: numbers only with one that worked */
    EXPECT(ok(K(K1_KOM_SEN_STAN, 0, 0, K1_SEN_NIE_BYLO, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_SEN_STAN, 0, 1, K1_SEN_UDANE, 28800, 12, 97), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_SEN_STAN, 0, 1, K1_SEN_UDANE, K1_SEN_MAKS_S, -1, -1), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_SEN_STAN, 0, 1, K1_SEN_NIEUDANE, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SEN_STAN, 0, 1, K1_SEN_NIEUDANE, 5, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SEN_STAN, 0, 1, K1_SEN_UDANE, K1_SEN_MAKS_S + 1, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SEN_STAN, 0, 1, K1_SEN_UDANE, 5, 1001, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SEN_STAN, 0, 1, K1_SEN_UDANE, 5, 0, 101), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SEN_STAN, 0, 2, 0, 0, 0, 0), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_SEN_STAN, 0, 1, 3, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_SEN_STAN, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    /* a zone's VMM: how long K1 slept */
    EXPECT(ok(K(K1_KOM_STREFA_POBUDKA, 0, 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY) &&
           ok(K(K1_KOM_STREFA_POBUDKA, 0, K1_SEN_MAKS_S, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_POBUDKA, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_STREFA_POBUDKA, 0, -5, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_POBUDKA, 0, 5, 1, 0, 0, 0), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_STREFA_POBUDKA, 0, 5, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(ok(K(K1_KOM_STREFA_ZEGAR, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY)); /* 0.30.2: K1's clock was set */
    EXPECT(zle(K(K1_KOM_STREFA_ZEGAR, 0, 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_STREFA_ZEGAR, 3, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY) &&
           zle(K(K1_KOM_STREFA_ZEGAR, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY) && zle(K(K1_KOM_STREFA_ZEGAR, 0, 0, 0, 0, 0, 0), K1_KIER_DO_EKRANU));
    /* none of them brings a descriptor; "Uśpij" from the Start menu and the password screen */
    /* 0.31.0 (ADR 0121): the key of the data during sleep */
    EXPECT(ok(K(K1_KOM_SKARB_KLUCZ, 0, 1, 0, 0, 0, 0), K1_KIER_STEROWANIE) && zle(K(K1_KOM_SKARB_KLUCZ, 0, 0, 0, 0, 0, 0), K1_KIER_STEROWANIE));
    EXPECT(ok(K(K1_KOM_SKARB_KLUCZ, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY) && ok(K(K1_KOM_SKARB_KLUCZ, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    EXPECT(zle(K(K1_KOM_SKARB_KLUCZ, 0, 2, 0, 0, 0, 0), K1_KIER_DO_NADZORCY) && zle(K(K1_KOM_SKARB_KLUCZ, 1, 1, 0, 0, 0, 0), K1_KIER_STEROWANIE) &&
           zle(K(K1_KOM_SKARB_KLUCZ, 0, 1, 0, 0, 0, 1), K1_KIER_STEROWANIE) && zle(K(K1_KOM_SKARB_KLUCZ, 0, 1, 0, 0, 0, 0), K1_KIER_DO_SKARBCA));
    EXPECT(ok(K(K1_KOM_STREFA_KLUCZ, 0, 1, 0, 0, 0, 0), K1_KIER_OD_NADZORCY) && ok(K(K1_KOM_STREFA_KLUCZ, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_STREFA_KLUCZ, 0, 2, 0, 0, 0, 0), K1_KIER_OD_NADZORCY) && zle(K(K1_KOM_STREFA_KLUCZ, 0, 1, 1, 0, 0, 0), K1_KIER_OD_NADZORCY) &&
           zle(K(K1_KOM_STREFA_KLUCZ, 0, 1, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    for (uint16_t t = K1_KOM_SEN; t <= K1_KOM_STREFA_POBUDKA; t++)
        for (int kier = 1; kier <= K1_KIER_MAKS; kier++)
            EXPECT(!k1_komunikat_z_deskryptorem(t, (enum k1_kanal_kierunek)kier));
    EXPECT(ok(K(K1_KOM_WYLACZ, 0, 3, 0, 0, 0, 0), K1_KIER_DO_NADZORCY) && zle(K(K1_KOM_WYLACZ, 0, 5, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
}
