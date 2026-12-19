/* K1 — host test of the service protocol, 0.24.0: the network in Zasoby (ZASOBY_SIEC, nadzorca → Zasoby;
 * 0.24.1: ZASOBY_SPRZET, which devices; 0.24.2: ZASOBY_KARTY, ZASOBY_KARTA_INNA — every graphics card;
 * k1_siec_pomiar.h) and "still checking" in the update's state (AKT_STAN e K1_AKT_FL_SPRAWDZA, #70);
 * src/wspolne/k1_kom_nadzorca.c. Part of test_komunikat (test_komunikat.h). */
#define K1_TEST_CZESC
#include "test_komunikat.h"
#include "k1_siec.h"
#include "k1_siec_pomiar.h"

void zasoby_siec(void)
{
    EXPECT(ok(K(K1_KOM_ZASOBY_SIEC, 0, 1200, 30, 1000, K1_SIEC_LACZE_KABEL, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_ZASOBY_SIEC, 0, 0, 0, -1, K1_SIEC_LACZE_WIFI, 0), K1_KIER_OD_NADZORCY));   /* Wi-Fi, speed unknown */
    EXPECT(ok(K(K1_KOM_ZASOBY_SIEC, 0, 5, 1, 0, K1_SIEC_LACZE_BRAK, 0), K1_KIER_OD_NADZORCY));    /* not connected */
    EXPECT(ok(K(K1_KOM_ZASOBY_SIEC, 0, K1_SIEC_KIBS_MAKS, K1_SIEC_KIBS_MAKS, K1_SIEC_PREDKOSC_MAKS, 1, 0),
              K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, -1, 0, 100, 1, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, 0, K1_SIEC_KIBS_MAKS + 1, 100, 1, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, 0, 0, K1_SIEC_PREDKOSC_MAKS + 1, 1, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, 0, 0, -2, 1, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, 0, 0, 100, 3, 0), K1_KIER_OD_NADZORCY));                 /* unknown link */
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, 0, 0, 0, K1_SIEC_LACZE_KABEL, 0), K1_KIER_OD_NADZORCY)); /* speed 0 = not connected */
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, 0, 0, 100, K1_SIEC_LACZE_BRAK, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, 0, 0, 100, 1, 1), K1_KIER_OD_NADZORCY));                 /* e reserved */
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 1, 0, 0, 100, 1, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SIEC, 0, 0, 0, 100, 1, 0), K1_KIER_DO_NADZORCY));
    /* 0.24.1: which devices (ZASOBY_SPRZET) — only PCI / USB numbers; 0.24.2: the network card only (a = b = 0) */
    EXPECT(ok(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0x8086, 0x1502, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0x14c3, 0x0616, K1_SPRZET_SIEC_WIFI), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0x0bda, 0x8153, K1_SPRZET_SIEC_USB), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY)); /* nothing known */
    EXPECT(zle(K(K1_KOM_ZASOBY_SPRZET, 0, 0x8086, 0x0166, 0x8086, 0x1502, 0), K1_KIER_OD_NADZORCY)); /* a card: KARTY */
    EXPECT(zle(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0x0166, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0, 0x1502, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0, 0, K1_SPRZET_SIEC_WIFI), K1_KIER_OD_NADZORCY)); /* no card, yet Wi-Fi */
    EXPECT(zle(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0x8086, 0x10000, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0x8086, 0x1502, 4), K1_KIER_OD_NADZORCY)); /* unknown bit */
    EXPECT(zle(K(K1_KOM_ZASOBY_SPRZET, 1, 0, 0, 0, 0, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_SPRZET, 0, 0, 0, 0, 0, 0), K1_KIER_DO_NADZORCY));
    /* 0.24.2: every graphics card (ZASOBY_KARTY: number of how many, vendor, device, revision) */
    EXPECT(ok(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x1002, 0x1681, 0xc8, 2), K1_KIER_OD_NADZORCY)); /* Zephyrus G14: 680M */
    EXPECT(ok(K(K1_KOM_ZASOBY_KARTY, 0, 1, 0x1002, 0x73ef, 0xc2, 2), K1_KIER_OD_NADZORCY)); /* and RX 6700S */
    EXPECT(ok(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x1234, 0x1111, 0x02, 1), K1_KIER_OD_NADZORCY)); /* QEMU */
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 1, 0x1002, 0x73ef, 0xc2, 1), K1_KIER_OD_NADZORCY)); /* number ≥ how many */
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, -1, 0x1002, 0x73ef, 0xc2, 2), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x1002, 0x73ef, 0xc2, 0), K1_KIER_OD_NADZORCY));  /* no cards */
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x1002, 0x73ef, 0xc2, K1_ZASOBY_KARTY_MAKS + 1), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0, 0x73ef, 0xc2, 1), K1_KIER_OD_NADZORCY));       /* no vendor */
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x10000, 0x73ef, 0xc2, 1), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x1002, 0x10000, 0xc2, 1), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x1002, 0x73ef, 0x100, 1), K1_KIER_OD_NADZORCY)); /* revision is a byte */
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x1002, 0x73ef, -1, 1), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 1, 0, 0x1002, 0x73ef, 0xc2, 1), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTY, 0, 0, 0x1002, 0x73ef, 0xc2, 1), K1_KIER_DO_NADZORCY));
    /* ZASOBY_KARTA_INNA: the other card's busy ‰ and clocks */
    EXPECT(ok(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 1, 120, 800, 2400, 0), K1_KIER_OD_NADZORCY));
    EXPECT(ok(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 1, -1, -1, -1, 0), K1_KIER_OD_NADZORCY)); /* asleep: unknown */
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 0, 120, 800, 2400, 0), K1_KIER_OD_NADZORCY)); /* 0 is ZASOBY_KARTA's */
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 0, K1_ZASOBY_KARTY_MAKS, 120, 800, 2400, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 1, 1001, 800, 2400, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 1, -2, 800, 2400, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 1, 120, K1_KARTA_MHZ_MAKS + 1, 2400, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 1, 120, 800, -2, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 1, 120, 800, 2400, 1), K1_KIER_OD_NADZORCY)); /* e reserved */
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 2, 1, 120, 800, 2400, 0), K1_KIER_OD_NADZORCY));
    EXPECT(zle(K(K1_KOM_ZASOBY_KARTA_INNA, 0, 1, 120, 800, 2400, 0), K1_KIER_DO_NADZORCY));
    /* #70: Ustawienia → Aktualizacje say "Sprawdzam aktualizacje…" until the first state of the network update */
    EXPECT(ok(K(K1_KOM_AKT_STAN, 0, 1, 0, 0, 0, K1_AKT_FL_SPRAWDZA | K1_AKT_FL_SAM), K1_KIER_OD_NADZORCY));
}
