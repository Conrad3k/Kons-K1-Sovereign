#include "k1_data.h"

#include <stdio.h>

#include "k1_czas.h"
#include "k1_jezyk.h"

void k1_data_tekst(int64_t utc, char *buf, size_t n)
{
    struct k1_data d;
    k1_czas_warszawa(utc, &d);
    if (k1_jezyk() == K1_JEZYK_POLSKI)
        snprintf(buf, n, "%02d.%02d.%04d %02d:%02d", d.dzien, d.miesiac, d.rok, d.godzina, d.minuta);
    else
        snprintf(buf, n, "%d %s %d, %02d:%02d", d.dzien, k1_t(k1_miesiac_skrot(d.miesiac)), d.rok, d.godzina, d.minuta);
}
