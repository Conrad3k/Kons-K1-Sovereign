/* K1 — the automatic interface scale (ADR 0089). See k1_skala_auto.h.
 *
 * In whole numbers, without a square root: the nearest step of the raw scale √r (r = ppi / 100, or height / 768) is
 * 100 % below √r = 1.125, 125 % below 1.375, else 150 % — that is r below 81/64 and 121/64. With ppi = szer · 25.4 /
 * mm_szer: r < 81/64 ⇔ szer · 254 · 64 < mm_szer · 1000 · 81. */
#include "k1_skala_auto.h"

#include <stddef.h>

/* Is mm_szer × mm_wys a credible size of a screen of szer × wys px? */
static int wiarygodny(uint64_t szer, uint64_t wys, uint64_t mm_szer, uint64_t mm_wys)
{
    if (mm_szer < 100 || mm_wys < 50 || mm_szer > 2000 || mm_wys > 2000) /* 4″ to 2 m; also EDID's aspect-only codes */
        return 0;
    /* the proportions of the millimetres within 15 % of those of the pixels (square pixels) */
    return mm_szer * wys * 100 >= mm_wys * szer * 85 && mm_szer * wys * 100 <= mm_wys * szer * 115;
}

int k1_skala_auto(uint32_t szer, uint32_t wys, uint32_t mm_szer, uint32_t mm_wys, uint32_t *ppi)
{
    uint64_t licznik, mianownik; /* r = licznik / mianownik */
    int procent;
    if (ppi != NULL)
        *ppi = 0;
    if (szer == 0 || wys == 0)
        return 100;
    if (wiarygodny(szer, wys, mm_szer, mm_wys)) {
        licznik = (uint64_t)szer * 254;
        mianownik = (uint64_t)mm_szer * 1000;
        if (ppi != NULL)
            *ppi = (uint32_t)(((uint64_t)szer * 254 + (uint64_t)mm_szer * 5) / ((uint64_t)mm_szer * 10));
    } else {
        licznik = wys;
        mianownik = 768;
    }
    procent = licznik * 64 < mianownik * 81 ? 100 : licznik * 64 < mianownik * 121 ? 125 : 150;
    while (procent > 100 && ((uint64_t)szer * 100 < (uint64_t)K1_SKALA_AUTO_MIN_SZER * (uint64_t)procent ||
                             (uint64_t)wys * 100 < (uint64_t)K1_SKALA_AUTO_MIN_WYS * (uint64_t)procent))
        procent -= 25;
    return procent;
}
