/* Host test: selectable time zones (0.32.12, src/wspolne/k1_czas.c). Verifies K1_MIASTA invariants, active zone
 * selection and fallback, DST switches, k1_czas_na_utc round-trips, and offset formatting (UTC−3, UTC+1 / +2). */
#include <stdio.h>
#include <string.h>

#include "k1_czas.h"
#include "k1_test_host.h"

/* UTC instants for 2026: Jan 15 12:00 UTC and Jul 15 12:00 UTC */
#define ZIMA_2026 1768478400LL
#define LATO_2026 1784116800LL

static void tabela(void)
{
    int widziane[K1_STREFY_CZASU_MAKS + 1] = { 0 };
    EXPECT(k1_miasta_n == K1_STREFY_CZASU_MAKS + 1 && k1_miasta_n == 34);
    for (int i = 0; i < k1_miasta_n; i++) {
        const struct k1_miasto *m = &k1_miasta[i];
        EXPECT(m->klucz != NULL && m->klucz[0] != '\0');
        EXPECT(m->nazwa != NULL && m->nazwa[0] != '\0' && strlen(m->nazwa) < 40);
        EXPECT(m->iana != NULL && m->iana[0] != '\0');
        EXPECT(m->posix != NULL && m->posix[0] != '\0');
        EXPECT(k1_strefa_czasu_jest(m->nr) && !widziane[m->nr]);
        widziane[m->nr] = 1;
        if (i > 0)
            EXPECT(m->odstep >= k1_miasta[i - 1].odstep);
        if (m->nr == 0)
            EXPECT(strcmp(m->klucz, "warszawa") == 0);
        EXPECT(k1_miasto_klucz(m->klucz, strlen(m->klucz)) == i);
    }
    EXPECT(!k1_strefa_czasu_jest(-1) && !k1_strefa_czasu_jest(K1_STREFY_CZASU_MAKS + 1));
    EXPECT(k1_miasto_klucz("rio-extra", 9) == -1);
}

static void wybor_i_czasy(void)
{
    struct k1_data d;
    int rio = k1_miasto_klucz("rio", 3);
    int ny = k1_miasto_klucz("nowy-jork", 9);
    int delhi = k1_miasto_klucz("delhi", 5);
    int adelaide = k1_miasto_klucz("adelaide", 8);
    int auckland = k1_miasto_klucz("auckland", 8);
    int azory = k1_miasto_klucz("azory", 5);
    EXPECT(rio >= 0 && ny >= 0 && delhi >= 0 && adelaide >= 0 && auckland >= 0 && azory >= 0);

    k1_strefa_czasu_ustaw(0);
    EXPECT(k1_strefa_czasu() == 0 && strcmp(k1_strefa_czasu_opis()->klucz, "warszawa") == 0);
    EXPECT(k1_czas_lokalny(ZIMA_2026, &d) == 60 && d.godzina == 13 && d.letni == 0);
    EXPECT(k1_czas_lokalny(LATO_2026, &d) == 120 && d.godzina == 14 && d.letni == 1);

    /* Invalid numbers fall back to Warsaw (0). */
    k1_strefa_czasu_ustaw(999);
    EXPECT(k1_strefa_czasu() == 0 && strcmp(k1_strefa_czasu_opis()->klucz, "warszawa") == 0);
    k1_strefa_czasu_ustaw(-5);
    EXPECT(k1_strefa_czasu() == 0 && strcmp(k1_strefa_czasu_opis()->klucz, "warszawa") == 0);

    k1_strefa_czasu_ustaw(k1_miasta[rio].nr);
    EXPECT(k1_strefa_czasu() == 6 && k1_czas_lokalny(ZIMA_2026, &d) == -180 && d.godzina == 9 && d.letni == 0);
    EXPECT(k1_czas_lokalny(LATO_2026, &d) == -180 && d.godzina == 9 && d.letni == 0);

    k1_strefa_czasu_ustaw(k1_miasta[ny].nr);
    EXPECT(k1_czas_lokalny(ZIMA_2026, &d) == -300 && d.godzina == 7 && d.letni == 0);
    EXPECT(k1_czas_lokalny(LATO_2026, &d) == -240 && d.godzina == 8 && d.letni == 1);

    k1_strefa_czasu_ustaw(k1_miasta[delhi].nr);
    EXPECT(k1_czas_lokalny(ZIMA_2026, &d) == 330 && d.godzina == 17 && d.minuta == 30 && d.letni == 0);

    k1_strefa_czasu_ustaw(k1_miasta[adelaide].nr); /* Southern Hemisphere DST */
    EXPECT(k1_czas_lokalny(ZIMA_2026, &d) == 630 && d.godzina == 22 && d.minuta == 30 && d.letni == 1);
    EXPECT(k1_czas_lokalny(LATO_2026, &d) == 570 && d.godzina == 21 && d.minuta == 30 && d.letni == 0);

    k1_strefa_czasu_ustaw(k1_miasta[auckland].nr);
    EXPECT(k1_czas_lokalny(ZIMA_2026, &d) == 780 && d.dzien == 16 && d.godzina == 1 && d.letni == 1);
    EXPECT(k1_czas_lokalny(LATO_2026, &d) == 720 && d.dzien == 16 && d.godzina == 0 && d.letni == 0);

    k1_strefa_czasu_ustaw(k1_miasta[azory].nr);
    EXPECT(k1_czas_lokalny(ZIMA_2026, &d) == -60 && d.godzina == 11 && d.letni == 0);
    EXPECT(k1_czas_lokalny(LATO_2026, &d) == 0 && d.godzina == 12 && d.letni == 1);
}

static void odwrotna(void)
{
    const char *const klucze[] = { "warszawa", "rio", "nowy-jork", "delhi", "adelaide", "pago-pago", "auckland" };
    const int64_t czasy[] = { ZIMA_2026, LATO_2026 };
    struct k1_data d;
    EXPECT(k1_czas_na_utc(0) == 0 && k1_czas_na_utc(-10) == 0);
    for (size_t i = 0; i < sizeof klucze / sizeof klucze[0]; i++) {
        int m = k1_miasto_klucz(klucze[i], strlen(klucze[i]));
        EXPECT(m >= 0);
        k1_strefa_czasu_ustaw(k1_miasta[m].nr);
        for (size_t j = 0; j < 2; j++) {
            int off = k1_czas_lokalny(czasy[j], &d);
            int64_t lok = czasy[j] + (int64_t)off * 60;
            EXPECT(k1_czas_na_utc(lok) == czasy[j]);
        }
    }
}

static void formatowanie(void)
{
    char b[32];
    k1_strefa_utc_tekst(0, b, sizeof b);
    EXPECT(strcmp(b, "UTC") == 0);
    k1_strefa_utc_tekst(60, b, sizeof b);
    EXPECT(strcmp(b, "UTC+1") == 0);
    k1_strefa_utc_tekst(-180, b, sizeof b);
    EXPECT(strcmp(b, "UTC\xe2\x88\x92" "3") == 0);
    k1_strefa_utc_tekst(330, b, sizeof b);
    EXPECT(strcmp(b, "UTC+5:30") == 0);

    k1_strefa_zakres_tekst(k1_miasto_klucz("utc", 3), b, sizeof b);
    EXPECT(strcmp(b, "") == 0);
    k1_strefa_zakres_tekst(k1_miasto_klucz("warszawa", 8), b, sizeof b);
    EXPECT(strcmp(b, "UTC+1 / +2") == 0);
    k1_strefa_zakres_tekst(k1_miasto_klucz("londyn", 6), b, sizeof b);
    EXPECT(strcmp(b, "UTC / +1") == 0);
    k1_strefa_zakres_tekst(k1_miasto_klucz("azory", 5), b, sizeof b);
    EXPECT(strcmp(b, "UTC\xe2\x88\x92" "1 / UTC") == 0);
    k1_strefa_zakres_tekst(k1_miasto_klucz("rio", 3), b, sizeof b);
    EXPECT(strcmp(b, "UTC\xe2\x88\x92" "3") == 0);
    k1_strefa_zakres_tekst(k1_miasto_klucz("nowy-jork", 9), b, sizeof b);
    EXPECT(strcmp(b, "UTC\xe2\x88\x92" "5 / \xe2\x88\x92" "4") == 0);
    k1_strefa_zakres_tekst(k1_miasto_klucz("adelaide", 8), b, sizeof b);
    EXPECT(strcmp(b, "UTC+9:30 / +10:30") == 0);
}

int main(void)
{
    tabela();
    wybor_i_czasy();
    odwrotna();
    formatowanie();
    k1_strefa_czasu_ustaw(0);
    return K1_TEST_KONIEC("test_strefa_czasu");
}
