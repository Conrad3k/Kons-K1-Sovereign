/* K1 Ustawienia — Bateria → Stan: the last sleep (0.29.0, ADR 0109): how long, what it took from the battery and how much
 * of it the computer spent in its deepest state (SEN_STAN from nadzorca). A computer that only looks asleep — awake
 * inside, warm in the bag — shows it here instead of with an empty battery in the morning. */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "ustawienia.h"

#define PLYTKO 80 /* percent: less of the sleep in the deepest state is worth a word */
#define KROTKO_S 120 /* so short a sleep says nothing of it */

static struct k1_komunikat ostatni; /* typ 0: nothing came yet */

void sen_ust_odbierz(const struct k1_komunikat *k)
{
    ostatni = *k;
}

void sen_ust_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w)
{
    char b[192], czas[32];
    size_t n;
    if (ostatni.typ != K1_KOM_SEN_STAN || ostatni.b != K1_SEN_UDANE)
        return;
    k1_minuty(czas, sizeof czas, (long)(ostatni.c + 30) / 60);
    n = (size_t)snprintf(b, sizeof b, T("Ostatni sen: %s"), czas);
    if (ostatni.d >= 0 && n < sizeof b)
        n += (size_t)snprintf(b + n, sizeof b - n, ostatni.d < 10 ? T(" · ubyło mniej niż 1 %% baterii") : T(" · ubyło %d %% baterii"),
                              (int)(ostatni.d + 5) / 10);
    if (ostatni.e >= 0 && n < sizeof b)
        snprintf(b + n, sizeof b - n, T(" · głęboki sen %d %%"), (int)ostatni.e);
    k1_tekst(o, K1_CZ_MALA, x, y, b, k1_kolor(m->tekst2, 255), w);
    if (ostatni.e >= 0 && ostatni.e < PLYTKO && ostatni.c >= KROTKO_S)
        k1_tekst(o, K1_CZ_MALA, x, y + 20, T("Coś nie dało komputerowi zasnąć głęboko. Szczegóły są w raporcie K1."),
                 k1_kolor(m->akcent_tekst, 255), w);
}
