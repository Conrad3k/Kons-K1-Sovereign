/* K1 — the network in Zasoby (0.24.0): the card's byte counters → throughput, and how much of the link it uses. Pure, in
 * the header (nadzorca measures, Zasoby shows the percent); test_siec_pomiar. */
#ifndef K1_SIEC_POMIAR_H
#define K1_SIEC_POMIAR_H

#include <stdint.h>

#define K1_SIEC_KIBS_MAKS 100000000 /* KiB/s (≈ 800 Gb/s): ZASOBY_SIEC a, b — anything above is a counter's error */

/* What kind of link carries the data (ZASOBY_SIEC d). */
enum { K1_SIEC_LACZE_BRAK = 0, K1_SIEC_LACZE_KABEL = 1, K1_SIEC_LACZE_WIFI = 2, K1_SIEC_LACZE_MAKS = 2 };

/* KiB/s between two readings of a byte counter `dt` seconds apart; a counter that went back (the card came again, its
 * counters from 0) or no time: 0. Never above K1_SIEC_KIBS_MAKS. */
static inline int32_t k1_siec_kibs(uint64_t przed, uint64_t teraz, double dt)
{
    double v;
    if (teraz < przed || !(dt > 0.0))
        return 0;
    v = (double)(teraz - przed) / 1024.0 / dt;
    return v >= (double)K1_SIEC_KIBS_MAKS ? K1_SIEC_KIBS_MAKS : (int32_t)(v + 0.5);
}

/* ‰ of the link the busier way uses (the link carries both ways at once): -1 when its speed is unknown (≤ 0 Mb/s);
 * never above 1000. 1 Mb/s = 1000 000 bit/s, 1 KiB = 8192 bit. */
static inline int32_t k1_siec_promile(int32_t pobieranie_kibs, int32_t wysylanie_kibs, int32_t mbps)
{
    double bity, p;
    if (mbps <= 0)
        return -1;
    bity = (double)(pobieranie_kibs > wysylanie_kibs ? pobieranie_kibs : wysylanie_kibs) * 8192.0;
    p = bity * 1000.0 / ((double)mbps * 1e6);
    return p >= 1000.0 ? 1000 : p <= 0.0 ? 0 : (int32_t)(p + 0.5);
}

#endif
