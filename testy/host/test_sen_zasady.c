/* K1 — host test: the rules of sleep (src/nadzorca/sen_zasady.c; 0.29.0, ADR 0109): when the hardware clock wakes the
 * computer to look at its battery, what K1 does awake, how fast the battery goes down. */
#include "k1_test_host.h"
#include "sen_zasady.h"

static void budzik(void)
{
    struct sen_bateria b = { 1, 80, 0 };
    int poprz = 1 << 30;
    EXPECT(sen_alarm_s(&b, -1) == 3600);      /* the first look after an hour */
    EXPECT(sen_alarm_s(&b, 0) == 6 * 3600);   /* it takes nothing: rarely */
    EXPECT(sen_alarm_s(&b, 5) == 6 * 3600);   /* half a percent an hour, a good S0ix */
    EXPECT(sen_alarm_s(&b, 200) == 6750);     /* 20 % an hour: half of the 3 h 45 min left */
    EXPECT(sen_alarm_s(&b, 1000) == 1350);
    for (int spadek = 1; spadek <= 1000; spadek++) { /* faster down — never a later look; always within the limits */
        int s = sen_alarm_s(&b, spadek);
        EXPECT(s <= poprz && s >= 15 * 60 && s <= 6 * 3600);
        poprz = s;
    }
    for (int p = 11; p <= 100; p++) /* the look comes before K1_SEN_BATERIA_KONIEC at every rate it can still catch */
        for (int spadek = 1; spadek <= 60; spadek++) {
            b.procent = p;
            EXPECT((double)sen_alarm_s(&b, spadek) / 3600 * spadek / 10 <= p - K1_SEN_BATERIA_KONIEC);
        }
    b.procent = 15;
    EXPECT(sen_alarm_s(&b, -1) == 30 * 60);
    b.procent = 8;
    EXPECT(sen_alarm_s(&b, 1) == 15 * 60);
    b.zasilacz = 1;
    EXPECT(sen_alarm_s(&b, 500) == 3 * 3600); /* on mains: somebody may pull the plug */
    b.procent = -1;
    EXPECT(sen_alarm_s(&b, -1) == 0);
    b = (struct sen_bateria){ 0, -1, 1 }; /* a desktop computer: nothing to guard */
    EXPECT(sen_alarm_s(&b, -1) == 0);
}

static void pobudka(void)
{
    struct sen_bateria pelna = { 1, 60, 0 }, pusta = { 1, 5, 0 }, laduje = { 1, 3, 1 }, brak = { 0, -1, 1 }, nieznana = { 1, -1, 0 };
    struct sen_pobudka ktos = { 0, 0, 0 }, alarm = { 1, 0, 0 }, torba = { 0, 1, 0 }, przycisk = { 0, 0, 1 };
    struct sen_pobudka klamie = { 0, 1, 1 }, zawsze = { 1, 0, 1 }, budzik_w_torbie = { 1, 1, 1 };
    EXPECT(sen_po_pobudce(&ktos, &pelna) == SEN_WSTAN && sen_po_pobudce(&ktos, &brak) == SEN_WSTAN);
    EXPECT(sen_po_pobudce(&ktos, &pusta) == SEN_WSTAN); /* somebody opened it: they see the battery themselves */
    EXPECT(sen_po_pobudce(&alarm, &pelna) == SEN_SPIJ && sen_po_pobudce(&alarm, &pusta) == SEN_WYLACZ);
    EXPECT(sen_po_pobudce(&alarm, &laduje) == SEN_SPIJ && sen_po_pobudce(&alarm, &nieznana) == SEN_SPIJ);
    EXPECT(sen_po_pobudce(&torba, &pelna) == SEN_SPIJ && sen_po_pobudce(&torba, &pusta) == SEN_WYLACZ);
    EXPECT(sen_po_pobudce(&torba, &brak) == SEN_SPIJ);
    EXPECT(sen_po_pobudce(&przycisk, &pusta) == SEN_WSTAN);
    EXPECT(sen_po_pobudce(&klamie, &pelna) == SEN_WSTAN); /* a person pressed it, the firmware still says "closed" */
    EXPECT(sen_po_pobudce(&zawsze, &pelna) == SEN_SPIJ);  /* firmware that reports its button after every wake-up */
    EXPECT(sen_po_pobudce(&budzik_w_torbie, &pelna) == SEN_SPIJ && sen_po_pobudce(&budzik_w_torbie, &pusta) == SEN_WYLACZ);
}

static void kto_obudzil(void)
{
    EXPECT(sen_budzik_to_on(3600, 3599.2) && sen_budzik_to_on(3600, 3603) && !sen_budzik_to_on(3600, 3590));
    EXPECT(!sen_budzik_to_on(3600, 28800)); /* the alarm did not wake this computer; in the morning somebody did */
    EXPECT(!sen_budzik_to_on(0, 3600) && !sen_budzik_to_on(0, 0));
    EXPECT(sen_zrodlo_przycisk("PNP0C0C:00") && sen_zrodlo_przycisk("LNXPWRBN:00"));
    EXPECT(!sen_zrodlo_przycisk("PNP0C0D:00") && !sen_zrodlo_przycisk("PNP0C0E:00") && !sen_zrodlo_przycisk("rtc_cmos"));
    EXPECT(!sen_zrodlo_przycisk("PNP0C0C") && !sen_zrodlo_przycisk(""));
}

static void reszta(void)
{
    EXPECT(sen_przerwa_s(-3) == 2 && sen_przerwa_s(0) == 2 && sen_przerwa_s(1) == 5 && sen_przerwa_s(3) == 60 &&
           sen_przerwa_s(1000) == 60);
    EXPECT(sen_spadek(10, 3600) == 10 && sen_spadek(5, 7200) == 3 && sen_spadek(0, 3600) == 0);
    EXPECT(sen_spadek(-1, 3600) == -1 && sen_spadek(10, 100) == -1); /* unknown; too short to tell */
    EXPECT(sen_spadek(1000, 900) == 1000);
}

int main(void)
{
    budzik();
    pobudka();
    kto_obudzil();
    reszta();
    return K1_TEST_KONIEC("test_sen_zasady");
}
