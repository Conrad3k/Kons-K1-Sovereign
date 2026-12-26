/* K1 ekran — how far the pointer goes (Ustawienia → Mysz): the mouse's speed (K1_UST_MYSZ) and the touchpad's own
 * (K1_GLADZIK_PREDKOSC of K1_UST_GLADZIK), each 1 slow, 2 medium, 3 fast. Pure: tested on the host
 * (testy/host/test_predkosc.c). */
#ifndef K1_PREDKOSC_H
#define K1_PREDKOSC_H

#include "k1_komunikat.h"

/* The mouse: pixels for one step of its sensor. */
static inline float predkosc_myszy(int ust)
{
    static const float p[] = { 1.0f, 0.5f, 1.0f, 2.0f };
    return p[ust >= 1 && ust <= 3 ? ust : 2];
}

/* The touchpad: times what the finger makes (src/wejscie/touchpad.c). The owner's choice (0.30.1): medium is what fast was
 * in 0.30.0, and no pad is slower than with the mouse's speed, which it had before 0.30.0. */
static inline float predkosc_gladzika(int ust)
{
    static const float p[] = { 1.6f, 0.8f, 1.6f, 2.5f };
    return p[ust & K1_GLADZIK_PREDKOSC];
}

/* A vault from before 0.30.0 says nothing about the pad: it keeps the choice made for the mouse, which moved both. */
static inline int gladzik_jak_mysz(int mysz)
{
    return (K1_GLADZIK_DOMYSLNY & ~K1_GLADZIK_PREDKOSC) | (mysz >= 1 && mysz <= 3 ? mysz : K1_GLADZIK_DOMYSLNY & K1_GLADZIK_PREDKOSC);
}

#endif
