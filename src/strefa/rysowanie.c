/* K1 strefa — does a session with fast graphics still draw with the processor (0.25.1)? Pure (test_rysowanie).
 * A measurement draws with the processor when the windows showed at least RYSOWANIE_PAMIECI_MIN buffers of memory and
 * fewer than a quarter as many of the card: the program in the zone fills its pictures itself. Two measurements in a row
 * count (a menu or a dialog drawn in memory is one); a measurement with too few buffers starts the count again. Then the
 * reason, from what the VMM knows of the card, once in the zone's life:
 *  - K1_STREFA_PROC_BEZ_MOSTU: the broker gave no bridge at the start (it did not answer, the card cannot keep zones
 *    apart, the bridge's window failed) — the device has no 3D;
 *  - K1_STREFA_PROC_POSREDNIK: the broker ended (its crash, the card hung);
 *  - K1_STREFA_PROC_BEZ_KARTY: the program in the zone never opened a card context (its graphics library did not take the
 *    card, or the program turned it off);
 *  - K1_STREFA_PROC_ZAMKNELA: it had contexts and closed them all (it gave the card up while running);
 *  - K1_STREFA_PROC_MIMO_KARTY: it has a context with the card and still fills its pictures itself. */
#include "rysowanie.h"
#include "k1_komunikat.h"

static int rysuje_procesorem(uint32_t karty, uint32_t pamieci, int most, uint32_t delta_zgloszen)
{
    if (pamieci >= RYSOWANIE_PAMIECI_MIN && (uint64_t)karty * 4u < pamieci)
        return 1;
    /* SW WebRender with widget.dmabuf.force-enabled still submits dmabufs, but sends zero GPU draw batches. */
    return most && (uint64_t)karty + pamieci >= RYSOWANIE_PAMIECI_MIN && delta_zgloszen == 0;
}

static int powod(const struct rysowanie_karta *k)
{
    if (!k->most)
        return K1_STREFA_PROC_BEZ_MOSTU;
    if (k->padl)
        return K1_STREFA_PROC_POSREDNIK;
    if (k->utworzone == 0)
        return K1_STREFA_PROC_BEZ_KARTY;
    if (k->zywe == 0)
        return K1_STREFA_PROC_ZAMKNELA;
    return K1_STREFA_PROC_MIMO_KARTY;
}

int rysowanie_ocen(struct rysowanie *r, uint32_t karty, uint32_t pamieci, const struct rysowanie_karta *k)
{
    uint32_t delta = k->zgloszenia - r->poprz_zgloszenia;
    uint64_t razem = (uint64_t)karty + pamieci;
    r->poprz_zgloszenia = k->zgloszenia;
    if (r->zgloszone)
        return 0;
    if (!rysuje_procesorem(karty, pamieci, k->most, delta)) {
        if (razem >= RYSOWANIE_CICHO_MIN && delta > 0)
            r->pod_rzad = 0; /* only actual GPU drawing clears the streak; quiet pages keep it */
        else if (razem >= RYSOWANIE_PAMIECI_MIN)
            r->pod_rzad = 0;
        return 0;
    }
    if (++r->pod_rzad < RYSOWANIE_RAZ_ZA_RAZEM)
        return 0;
    r->zgloszone = 1;
    return powod(k);
}
