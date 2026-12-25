/* K1 — any sample rate → any other (0.17.5, ADR 0084; the owner: the quality of sound comes first; 0.30.0: shared, see
 * k1_przelicz.h).
 *
 * A polyphase FIR: the ratio out/in in lowest terms L/M (44.1 → 48 kHz: 160/147), the filter a windowed sinc (Kaiser,
 * β = 10: about −100 dB beyond the band), one phase for each of the L positions an output sample can fall on between two
 * input samples — all computed exactly, none interpolated. The edge of the band at 95.5 % of the lower Nyquist
 * frequency, the slope ±4.5 % around it (44.1 kHz in: flat to 20 kHz, silent from 22.05 kHz; 96 → 48 kHz: flat to
 * 21.9 kHz, silent from 24 kHz, as it must be at 48 kHz); the length grows as the band narrows (144 taps going up, 288
 * for half the rate, 576 for a quarter), so the slope stays the same. Each phase is normalised to a sum of 1 (no change
 * of level, no ripple at DC). */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "k1_przelicz.h"

#define PASMO 0.955        /* the middle of the slope, of the lower Nyquist frequency */
#define BETA 10.0          /* Kaiser's window */
#define DLUGOSC_PASMA 144.0 /* taps for the whole band (going up); twice as many for half of it */
#define FAZY_MAKS 48000u   /* the most phases (a whole table of 48 000 × 144 taps: 27 MB; the service: at most 320) */

struct k1_przelicz {
    uint32_t l, m;   /* out / in, in lowest terms */
    uint32_t t;      /* taps of a phase (even) */
    float *h;        /* l × t: phase f, tap j at h[f * t + j] — for input frame idx − t/2 + 1 + j */
    float *wej;      /* the input kept: stereo frames from frame `baza` */
    size_t pojemnosc, ile;
    int64_t baza;    /* the number of wej[0] (negative at the start: the silence before the first frame) */
    uint64_t k;      /* the next output frame */
    uint64_t wejsc;  /* input frames given so far */
    int koniec;      /* the input ended: the silence after its last frame is there */
};

static uint32_t nwd(uint32_t a, uint32_t b)
{
    while (b != 0) {
        uint32_t r = a % b;
        a = b, b = r;
    }
    return a;
}

/* Bessel I0 (the series converges fast for the arguments of the window: x ≤ BETA). */
static double bessel_i0(double x)
{
    double s = 1, w = 1;
    for (int k = 1; k < 64 && w > 1e-12 * s; k++) {
        w *= (x / (2.0 * k)) * (x / (2.0 * k));
        s += w;
    }
    return s;
}

static int tabela(struct k1_przelicz *p, double pasmo)
{
    double i0b = bessel_i0(BETA), pol = p->t / 2.0;
    p->h = malloc((size_t)p->l * p->t * sizeof *p->h);
    if (p->h == NULL)
        return -1;
    for (uint32_t f = 0; f < p->l; f++) {
        double frac = (double)f / p->l, suma = 0;
        float *h = p->h + (size_t)f * p->t;
        for (uint32_t j = 0; j < p->t; j++) {
            double d = frac - ((double)j - pol + 1), x = d / pol, w, s;
            /* d: from the input frame of tap j to the output position, in input frames */
            w = fabs(x) >= 1 ? 0 : bessel_i0(BETA * sqrt(1 - x * x)) / i0b;
            s = fabs(d) < 1e-12 ? 1 : sin(M_PI * pasmo * d) / (M_PI * pasmo * d);
            h[j] = (float)(pasmo * s * w);
            suma += pasmo * s * w;
        }
        for (uint32_t j = 0; j < p->t; j++)
            h[j] = (float)(h[j] / suma);
    }
    return 0;
}

/* `ile` stereo frames of zeros (n = 0) or of `wej` appended to what is kept: 0, or -1 (no memory). */
static int dodaj(struct k1_przelicz *p, const float *wej, size_t ile)
{
    if (p->ile + ile > p->pojemnosc) {
        size_t nowa = (p->ile + ile) * 2;
        float *w = realloc(p->wej, nowa * 2 * sizeof *w);
        if (w == NULL)
            return -1;
        p->wej = w, p->pojemnosc = nowa;
    }
    if (wej != NULL)
        memcpy(p->wej + p->ile * 2, wej, ile * 2 * sizeof *wej);
    else
        memset(p->wej + p->ile * 2, 0, ile * 2 * sizeof *p->wej);
    p->ile += ile;
    return 0;
}

struct k1_przelicz *k1_przelicz_nowe(uint32_t z, uint32_t na)
{
    struct k1_przelicz *p;
    uint32_t g;
    double pasmo;
    if (z < K1_PRZELICZ_HZ_MIN || z > K1_PRZELICZ_HZ_MAKS || na < K1_PRZELICZ_HZ_MIN || na > K1_PRZELICZ_HZ_MAKS)
        return NULL;
    p = calloc(1, sizeof *p);
    if (p == NULL)
        return NULL;
    g = nwd(na, z);
    p->l = na / g;
    p->m = z / g;
    if (p->l == 1 && p->m == 1)
        return p; /* the same rate: as they are */
    /* the band relative to the input's Nyquist frequency: all of it when going up, na/z of it when going down */
    pasmo = PASMO * (z <= na ? 1.0 : (double)na / z);
    p->t = 2 * (uint32_t)ceil(DLUGOSC_PASMA * PASMO / pasmo / 2);
    p->baza = -(int64_t)(p->t / 2);
    if (p->l > FAZY_MAKS || tabela(p, pasmo) != 0 || dodaj(p, NULL, p->t / 2) != 0) { /* the silence before frame 0 */
        k1_przelicz_usun(p);
        return NULL;
    }
    return p;
}

void k1_przelicz_usun(struct k1_przelicz *p)
{
    if (p == NULL)
        return;
    free(p->h);
    free(p->wej);
    free(p);
}

size_t k1_przelicz_maks(const struct k1_przelicz *p, size_t ile)
{
    if (p->t == 0)
        return ile;
    /* never more than the frames all the input so far makes (the end: exactly those), less the ones given */
    return (size_t)(((p->wejsc + ile) * p->l + p->m - 1) / p->m - p->k) + 1;
}

typedef float czworka __attribute__((vector_size(16)));

static inline czworka wez(const float *x)
{
    czworka c;
    memcpy(&c, x, sizeof c); /* any alignment */
    return c;
}

/* Output frame k from the input kept (its taps all there): one stereo frame into `o`. */
static void jedna(const struct k1_przelicz *p, uint64_t k, float *o)
{
    uint64_t poz = k * p->m;
    int64_t idx = (int64_t)(poz / p->l);
    const float *h = p->h + (size_t)(poz % p->l) * p->t;
    const float *x = p->wej + (size_t)(idx - (int64_t)p->t / 2 + 1 - p->baza) * 2;
    czworka s0 = { 0 }, s1 = { 0 }, s2 = { 0 }, s3 = { 0 }; /* left, right, left, right; the sums do not wait for one another */
    uint32_t j = 0;
    for (; j + 8 <= p->t; j += 8) {
        s0 += wez(x + 2 * j) * (czworka){ h[j], h[j], h[j + 1], h[j + 1] };
        s1 += wez(x + 2 * j + 4) * (czworka){ h[j + 2], h[j + 2], h[j + 3], h[j + 3] };
        s2 += wez(x + 2 * j + 8) * (czworka){ h[j + 4], h[j + 4], h[j + 5], h[j + 5] };
        s3 += wez(x + 2 * j + 12) * (czworka){ h[j + 6], h[j + 6], h[j + 7], h[j + 7] };
    }
    for (; j < p->t; j += 2)
        s0 += wez(x + 2 * j) * (czworka){ h[j], h[j], h[j + 1], h[j + 1] };
    s0 += s1 + s2 + s3;
    o[0] = s0[0] + s0[2], o[1] = s0[1] + s0[3];
}

/* What is ready into `wyj` (the frames before `granica`, at most `miejsce`), then what no output needs again forgotten. */
static size_t wydaj(struct k1_przelicz *p, float *wyj, size_t miejsce, uint64_t granica)
{
    size_t dalo = 0;
    int64_t potrzebne;
    while (dalo < miejsce && p->k < granica) {
        int64_t idx = (int64_t)(p->k * p->m / p->l);
        if (idx + (int64_t)p->t / 2 >= p->baza + (int64_t)p->ile)
            break; /* its last tap is not here yet */
        jedna(p, p->k++, wyj + dalo * 2);
        dalo++;
    }
    potrzebne = (int64_t)(p->k * p->m / p->l) - (int64_t)p->t / 2 + 1;
    if (potrzebne > p->baza) {
        size_t z = (size_t)(potrzebne - p->baza) < p->ile ? (size_t)(potrzebne - p->baza) : p->ile;
        memmove(p->wej, p->wej + z * 2, (p->ile - z) * 2 * sizeof *p->wej);
        p->ile -= z;
        p->baza += (int64_t)z;
    }
    return dalo;
}

size_t k1_przelicz(struct k1_przelicz *p, const float *wej, size_t ile, float *wyj, size_t miejsce)
{
    if (p->t == 0) { /* the same rate */
        size_t n = ile < miejsce ? ile : miejsce;
        if (n > 0)
            memcpy(wyj, wej, n * 2 * sizeof *wej);
        return n;
    }
    if (ile > 0 && dodaj(p, wej, ile) != 0)
        return 0;
    p->wejsc += ile;
    return wydaj(p, wyj, miejsce, UINT64_MAX);
}

size_t k1_przelicz_koncz(struct k1_przelicz *p, float *wyj, size_t miejsce)
{
    if (p->t == 0 || (!p->koniec && dodaj(p, NULL, p->t) != 0))
        return 0;
    p->koniec = 1;
    return wydaj(p, wyj, miejsce, (p->wejsc * p->l + p->m - 1) / p->m); /* the frames the whole input makes */
}

size_t k1_przelicz_potrzeba(const struct k1_przelicz *p, size_t n)
{
    int64_t ostatnia, jest = p->baza + (int64_t)p->ile;
    if (p->t == 0 || n == 0)
        return n;
    ostatnia = (int64_t)((p->k + n - 1) * p->m / p->l) + (int64_t)p->t / 2; /* the last tap of the last of them */
    return ostatnia >= jest ? (size_t)(ostatnia - jest + 1) : 0;
}
