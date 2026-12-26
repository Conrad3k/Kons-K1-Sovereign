/* K1 — prints the lists of the graphics card's ioctls (src/nadzorca/ioctle_karty.h) as numbers for
 * scripts/sprawdz-ioctle.py: "<program> <hex number>", and "wspolne <hex>" for the numbers every program with the
 * messages has in its code only to compare them (k1_posrednik.c). */
#include <stdio.h>

#include "ioctle_karty.h"

#define WYPISZ(program, t)                                                       \
    for (unsigned i = 0; i < sizeof(t) / sizeof((t)[0]); i++)                    \
        printf("%s %08x\n", program, (t)[i].wartosc)

int main(void)
{
#define X(n, nr, kier, rozmiar, uchwyt) (uint32_t) K1_POSR_I915_IOCTL_##n,
    static const uint32_t wspolne[] = { K1_POSR_I915_IOCTLE(X) };
#undef X
    WYPISZ("ekran", wa_ekran);
    WYPISZ("filmy", wa_filmy);
    WYPISZ("posrednik", wa_posrednik);
    for (unsigned i = 0; i < sizeof wspolne / sizeof wspolne[0]; i++)
        printf("wspolne %08x\n", wspolne[i]);
    return 0;
}
