/* K1 nadzorca — the rules of sleep (0.29.0, ADR 0109). See sen_zasady.h. */
#include "sen_zasady.h"

#include <string.h>

#define MINUTA 60
#define GODZINA 3600
#define ALARM_MIN (15 * MINUTA)
#define ALARM_MAKS (6 * GODZINA)
#define SPOZNIENIE 15 /* s: the kernel resumes the devices before it lets us look at the clock */
#define ALARM_ZASILACZ (3 * GODZINA) /* on mains: somebody may pull the plug while it sleeps */

int sen_alarm_s(const struct sen_bateria *b, int spadek)
{
    long long s;
    if (!b->obecna || b->procent < 0)
        return 0;
    if (b->zasilacz)
        return ALARM_ZASILACZ;
    if (b->procent <= K1_SEN_BATERIA_KONIEC + 5)
        return ALARM_MIN;
    if (spadek < 0) /* the first look: soon enough for a computer that sleeps badly */
        return b->procent > 20 ? GODZINA : 2 * ALARM_MIN;
    if (spadek == 0)
        return ALARM_MAKS;
    /* half of the time left to the end at this rate */
    s = (long long)(b->procent - K1_SEN_BATERIA_KONIEC) * 10 * GODZINA / spadek / 2;
    return s < ALARM_MIN ? ALARM_MIN : s > ALARM_MAKS ? ALARM_MAKS : (int)s;
}

int sen_budzik_to_on(int za, double s)
{
    return za > 0 && s >= za - 2 && s < za + SPOZNIENIE;
}

int sen_zrodlo_przycisk(const char *nazwa)
{
    return strncmp(nazwa, "PNP0C0C:", 8) == 0 || strncmp(nazwa, "LNXPWRBN:", 9) == 0; /* ACPI: a device, or the fixed one */
}

enum sen_dalej sen_po_pobudce(const struct sen_pobudka *p, const struct sen_bateria *b)
{
    /* The alarm first: some firmware reports its button after every wake-up. Whoever pressed it in that very minute sees a
     * dark screen, and the next key brings the picture. */
    if (!p->alarm && (p->przycisk || !p->pokrywa))
        return SEN_WSTAN;
    if (b->obecna && !b->zasilacz && b->procent >= 0 && b->procent <= K1_SEN_BATERIA_KONIEC)
        return SEN_WYLACZ;
    return SEN_SPIJ;
}

int sen_przerwa_s(int n)
{
    static const int s[] = { 2, 5, 15, 60 };
    int ostatnia = (int)(sizeof s / sizeof s[0]) - 1;
    return s[n < 0 ? 0 : n > ostatnia ? ostatnia : n];
}

int sen_spadek(int promile, double s)
{
    double v;
    if (promile < 0 || s < ALARM_MIN)
        return -1;
    v = (double)promile * GODZINA / s;
    return v > 1000 ? 1000 : (int)(v + 0.5);
}
