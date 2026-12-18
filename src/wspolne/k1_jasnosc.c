/* K1 — the screen's brightness: which backlight, its levels and the steps of the keys (0.23.0, ADR 0092). Pure. */
#include "k1_jasnosc.h"

#include <string.h>

#include "k1_komunikat.h"

enum k1_podsw_rodzaj k1_podsw_rodzaj(const char *tekst)
{
    static const struct {
        const char *nazwa;
        enum k1_podsw_rodzaj rodzaj;
    } RODZAJE[] = { { "raw", K1_PODSW_RAW }, { "platform", K1_PODSW_PLATFORM }, { "firmware", K1_PODSW_FIRMWARE } };
    size_t i, n = strcspn(tekst, "\n");
    for (i = 0; i < sizeof RODZAJE / sizeof RODZAJE[0]; i++)
        if (n == strlen(RODZAJE[i].nazwa) && strncmp(tekst, RODZAJE[i].nazwa, n) == 0)
            return RODZAJE[i].rodzaj;
    return K1_PODSW_NIEZNANY;
}

int k1_podsw_lepszy(enum k1_podsw_rodzaj rodzaj, const char *nazwa, enum k1_podsw_rodzaj rodzaj0, const char *nazwa0)
{
    if (rodzaj == K1_PODSW_NIEZNANY)
        return 0;
    if (rodzaj0 == K1_PODSW_NIEZNANY || rodzaj != rodzaj0)
        return rodzaj > rodzaj0;
    return strcmp(nazwa, nazwa0) < 0;
}

static int32_t w_zakresie(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

int32_t k1_jasnosc_poziom(int32_t procent, int32_t maks)
{
    int64_t p = w_zakresie(procent, K1_JASNOSC_MIN, 100), m = w_zakresie(maks, 1, K1_PODSW_MAKS);
    return (int32_t)w_zakresie((int32_t)((p * m + 50) / 100), 1, (int32_t)m);
}

int32_t k1_jasnosc_procent(int32_t poziom, int32_t maks)
{
    int64_t m = w_zakresie(maks, 1, K1_PODSW_MAKS), p = w_zakresie(poziom, 0, (int32_t)m);
    return w_zakresie((int32_t)((p * 100 + m / 2) / m), K1_JASNOSC_MIN, 100);
}

int32_t k1_jasnosc_krok(int32_t procent, int w_gore)
{
    int32_t p = w_zakresie(procent, K1_JASNOSC_MIN, 100);
    p = w_gore ? (p / 10 + 1) * 10 : ((p + 9) / 10 - 1) * 10;
    return w_zakresie(p, K1_JASNOSC_MIN, 100);
}
