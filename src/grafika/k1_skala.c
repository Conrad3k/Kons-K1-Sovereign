/* K1 — the interface scale of this process (ADR 0089). See k1_skala.h. */
#include "k1_skala.h"

#define K1_SKALA_PROCENT(nr, procent) procent,
static const int procenty[K1_SKALE_LICZBA] = { K1_SKALE(K1_SKALA_PROCENT) };
#undef K1_SKALA_PROCENT

static int skala = 100;
static enum k1_skala_nr skala_nr = K1_SKALA_100;

int k1_skala_nr_z(int procent)
{
    int i;
    for (i = 0; i < K1_SKALE_LICZBA; i++)
        if (procenty[i] == procent)
            return i;
    return -1;
}

int k1_skala_ustaw(int procent)
{
    int nr = k1_skala_nr_z(procent);
    if (nr < 0)
        return -1;
    skala = procent;
    skala_nr = (enum k1_skala_nr)nr;
    return 0;
}

int k1_skala(void)
{
    return skala;
}

enum k1_skala_nr k1_skala_nr(void)
{
    return skala_nr;
}

/* floor(a / b) for b > 0 (C division rounds towards zero) */
static int32_t podloga(int64_t a, int64_t b)
{
    return (int32_t)(a >= 0 ? a / b : -((-a + b - 1) / b));
}

int32_t k1_na_ekran(int32_t v)
{
    return skala == 100 ? v : podloga((int64_t)v * skala + 50, 100);
}

float k1_na_ekran_f(float v)
{
    return skala == 100 ? v : v * (float)skala / 100.0f;
}

int32_t k1_na_interfejs(int32_t v)
{
    return skala == 100 ? v : podloga((int64_t)v * 100 + skala / 2, skala);
}
