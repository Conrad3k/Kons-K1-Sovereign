/* K1 posrednik — what the card was given to do (0.24.4, #45 and #68): the zone's submissions counted by the card's
 * engine, in K1's log at most every PRACA_CO_S seconds while there are any (a zone with nothing to draw logs nothing) and
 * the total at the end. So the owner sees in a report from the hardware whether the card draws the zone's pages
 * ("grafika") and decodes its films on its own video engines ("filmy" — AMD's VCN; Intel's films go through K1's film
 * decoder, src/filmy), or whether the processor does it all. Counters only: nothing of the zone's content. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "k1_log.h"
#include "posrednik.h"

#define PRACA_CO_S 10

/* The kinds of work in the log. The family says which one a submission is (i915: every batch is drawing — iris;
 * amdgpu_cs.c: by the engine of each IB). */
static const char *const rodzaje[POSR_PRACA_RODZAJE] = {
    [POSR_PRACA_GRAFIKA] = "grafika",
    [POSR_PRACA_OBLICZENIA] = "obliczenia",
    [POSR_PRACA_KOPIOWANIE] = "kopiowanie",
    [POSR_PRACA_FILMY] = "filmy",
};

static unsigned long okres[POSR_PRACA_RODZAJE], razem[POSR_PRACA_RODZAJE];
static time_t okres_od; /* s (CLOCK_MONOTONIC) when the counting of this period began; 0: not yet */

static time_t teraz_s(void)
{
    struct timespec t;
    return clock_gettime(CLOCK_MONOTONIC, &t) == 0 ? t.tv_sec : 0;
}

static void wypisz(const char *kiedy, const unsigned long *n)
{
    char b[160];
    int p = 0;
    for (int i = 0; i < POSR_PRACA_RODZAJE && p >= 0 && (size_t)p < sizeof b; i++)
        if (n[i] != 0)
            p += snprintf(b + p, sizeof b - (size_t)p, "%s%s %lu", p > 0 ? ", " : "", rodzaje[i], n[i]);
    if (p > 0)
        k1_log(TAG, "praca karty %s (zgłoszeń): %s", kiedy, b);
}

void praca_dodaj(enum posr_praca r)
{
    time_t t = teraz_s();
    if ((unsigned)r >= POSR_PRACA_RODZAJE)
        return;
    okres[r]++, razem[r]++;
    if (r != POSR_PRACA_FILMY && posr_zgloszenia < K1_POSR_PROSBY_BAJTY / 16)
        posr_zgloszenia++;
    else if (r == POSR_PRACA_FILMY && posr_filmy < K1_POSR_PROSBY_BAJTY / 16)
        posr_filmy++; /* 0.25.5: films through the card (VCN) — for Zasoby, apart from drawing */
    if (okres_od == 0)
        okres_od = t;
    if (t - okres_od >= PRACA_CO_S) {
        char kiedy[32];
        snprintf(kiedy, sizeof kiedy, "w ostatnich %ld s", (long)(t - okres_od));
        wypisz(kiedy, okres);
        memset(okres, 0, sizeof okres);
        okres_od = t;
    }
}

void praca_koniec(void)
{
    wypisz("razem", razem);
}
