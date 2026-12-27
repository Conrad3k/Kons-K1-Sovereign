/* K1 bluetooth — the SBC encoder (sbc.h). The steps and the names of the tables: A2DP 1.4, 12.6 and 12.7. */
#include "sbc.h"

#include <math.h>
#include <string.h>

#define NAGLOWEK 4

/* Table 12.24: the filter's window for 8 subbands (symmetric: the second half from the first) */
static const float okno[41] = {
    0.00000000E+00f, 1.56575398E-04f, 3.43256425E-04f, 5.54620202E-04f, 8.23919506E-04f, 1.13992507E-03f,
    1.47640169E-03f, 1.78371725E-03f, 2.01182542E-03f, 2.10371989E-03f, 1.99454554E-03f, 1.61656283E-03f,
    9.02154502E-04f, -1.78805361E-04f, -1.64973098E-03f, -3.49717454E-03f, 5.65949473E-03f, 8.02941163E-03f,
    1.04584443E-02f, 1.27472335E-02f, 1.46525263E-02f, 1.59045603E-02f, 1.62208471E-02f, 1.53184106E-02f,
    1.29371806E-02f, 8.85757540E-03f, 2.92408442E-03f, -4.91578024E-03f, -1.46404076E-02f, -2.61098752E-02f,
    -3.90751381E-02f, -5.31873032E-02f, 6.79989431E-02f, 8.29847578E-02f, 9.75753918E-02f, 1.11196689E-01f,
    1.23264548E-01f, 1.33264415E-01f, 1.40753505E-01f, 1.45389847E-01f, 1.46955068E-01f,
};
static float okno_cale[10 * SBC_PASMA], macierz[SBC_PASMA][16];

/* The other half of the window: the same sizes; the signs of each 16 turn as in the table (48 and 64 on: negative where
 * their mirror is not). */
static void tablice(void)
{
    if (macierz[0][4] != 0.0f)
        return;
    for (int i = 0; i < 80; i++)
        okno_cale[i] = i <= 40 ? okno[i] : okno[80 - i];
    okno_cale[48] = -okno[32];
    okno_cale[64] = -okno[16];
    for (int i = 0; i < SBC_PASMA; i++)
        for (int k = 0; k < 16; k++)
            macierz[i][k] = cosf(((float)i + 0.5f) * (float)(k - 4) * (float)M_PI / 8.0f);
}

void sbc_start(struct sbc *s, int pula)
{
    memset(s, 0, sizeof *s);
    s->pula = pula < SBC_PULA_MIN ? SBC_PULA_MIN : pula > SBC_PULA_MAKS ? SBC_PULA_MAKS : pula;
    tablice();
}

size_t sbc_dlugosc(int pula)
{
    return NAGLOWEK + 2 * SBC_PASMA / 2 + (size_t)(SBC_PASMA + SBC_BLOKI * pula + 7) / 8;
}

/* 8 new samples of one channel → its 8 subbands, in the scale of 16-bit samples */
static void analiza(float x[80], const float *nowe, float *s)
{
    float y[16] = { 0 };
    memmove(x + SBC_PASMA, x, 72 * sizeof *x);
    for (int i = 0; i < SBC_PASMA; i++)
        x[SBC_PASMA - 1 - i] = nowe[2 * i] * 32767.0f;
    for (int i = 0; i < 80; i++)
        y[i & 15] += okno_cale[i] * x[i];
    for (int i = 0; i < SBC_PASMA; i++) {
        s[i] = 0;
        for (int k = 0; k < 16; k++)
            s[i] += macierz[i][k] * y[k];
    }
}

/* The scale factor of a subband: the least f with |sample| < 2^(f+1) */
static int skala(float p[SBC_BLOKI][SBC_PASMA], int pasmo)
{
    float m = 0;
    int f = 0;
    for (int b = 0; b < SBC_BLOKI; b++)
        m = fmaxf(m, fabsf(p[b][pasmo]));
    while (f < 15 && m >= (float)(2 << f))
        f++;
    return f;
}

/* Joint stereo: the middle and the side of a subband instead of left and right, where that takes less room (never the
 * highest one: the format has no bit for it). */
static int lacz(float p[2][SBC_BLOKI][SBC_PASMA], int f[2][SBC_PASMA])
{
    int maska = 0;
    for (int sb = 0; sb < SBC_PASMA - 1; sb++) {
        float ms[2][SBC_BLOKI][SBC_PASMA];
        int fm, fs;
        for (int b = 0; b < SBC_BLOKI; b++) {
            ms[0][b][sb] = (p[0][b][sb] + p[1][b][sb]) / 2;
            ms[1][b][sb] = (p[0][b][sb] - p[1][b][sb]) / 2;
        }
        fm = skala(ms[0], sb);
        fs = skala(ms[1], sb);
        if (fm + fs >= f[0][sb] + f[1][sb]) /* the scale factors are what the bits go by */
            continue;
        for (int b = 0; b < SBC_BLOKI; b++) {
            p[0][b][sb] = ms[0][b][sb];
            p[1][b][sb] = ms[1][b][sb];
        }
        f[0][sb] = fm;
        f[1][sb] = fs;
        maska |= 0x80 >> sb;
    }
    return maska;
}

/* How many bits a sample of each subband gets (12.6.3.2: both channels out of one pool); the decoder counts the same. */
static void bity(const int f[2][SBC_PASMA], int pula, int ile[2][SBC_PASMA])
{
    static const int8_t glosnosc[SBC_PASMA] = { -4, 0, 0, 0, 0, 0, 1, 2 }; /* 48 kHz */
    int potrzeba[2][SBC_PASMA], najw = 0, dane = 0, warstwa = 0, prog;
    for (int i = 0; i < 2 * SBC_PASMA; i++) {
        int k = i & 1, sb = i >> 1, g = f[k][sb] - glosnosc[sb];
        potrzeba[k][sb] = f[k][sb] == 0 ? -5 : g > 0 ? g / 2 : g;
        najw = potrzeba[k][sb] > najw ? potrzeba[k][sb] : najw;
    }
    prog = najw + 1;
    do {
        prog--;
        dane += warstwa;
        warstwa = 0;
        for (int i = 0; i < 2 * SBC_PASMA; i++) {
            int p = potrzeba[i & 1][i >> 1];
            warstwa += p > prog + 1 && p < prog + 16 ? 1 : p == prog + 1 ? 2 : 0;
        }
    } while (dane + warstwa < pula);
    if (dane + warstwa == pula) {
        dane += warstwa;
        prog--;
    }
    for (int i = 0; i < 2 * SBC_PASMA; i++) {
        int p = potrzeba[i & 1][i >> 1];
        ile[i & 1][i >> 1] = p < prog + 2 ? 0 : p - prog > 16 ? 16 : p - prog;
    }
    for (int i = 0; i < 2 * SBC_PASMA && dane < pula; i++) {
        int *n = &ile[i & 1][i >> 1];
        if (*n >= 2 && *n < 16) {
            (*n)++;
            dane++;
        } else if (potrzeba[i & 1][i >> 1] == prog + 1 && pula > dane + 1) {
            *n = 2;
            dane += 2;
        }
    }
    for (int i = 0; i < 2 * SBC_PASMA && dane < pula; i++)
        if (ile[i & 1][i >> 1] < 16) {
            ile[i & 1][i >> 1]++;
            dane++;
        }
}

struct zapis {
    uint8_t *b;
    size_t bit;
};

static void dopisz(struct zapis *z, uint32_t v, int ile)
{
    for (int i = ile - 1; i >= 0; i--, z->bit++)
        z->b[z->bit / 8] |= (uint8_t)((v >> i & 1) << (7 - z->bit % 8));
}

/* CRC-8 (x^8 + x^4 + x^3 + x^2 + 1, from 0x0F) of `n` bytes */
static uint8_t suma(uint8_t s, const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        s ^= b[i];
        for (int j = 0; j < 8; j++)
            s = (uint8_t)(s & 0x80 ? s << 1 ^ 0x1D : s << 1);
    }
    return s;
}

size_t sbc_koduj(struct sbc *s, const float *lr, uint8_t *b)
{
    float p[2][SBC_BLOKI][SBC_PASMA];
    int f[2][SBC_PASMA], ile[2][SBC_PASMA];
    size_t dl = sbc_dlugosc(s->pula);
    struct zapis z = { b, 8 * NAGLOWEK };
    memset(b, 0, dl);
    for (int bl = 0; bl < SBC_BLOKI; bl++)
        for (int k = 0; k < 2; k++)
            analiza(s->x[k], lr + 2 * SBC_PASMA * bl + k, p[k][bl]);
    for (int k = 0; k < 2; k++)
        for (int sb = 0; sb < SBC_PASMA; sb++)
            f[k][sb] = skala(p[k], sb);
    b[0] = 0x9C;
    b[1] = 0xFD; /* 48 kHz, 16 blocks, joint stereo, loudness, 8 subbands */
    b[2] = (uint8_t)s->pula;
    dopisz(&z, (uint32_t)lacz(p, f), 8);
    for (int k = 0; k < 2; k++)
        for (int sb = 0; sb < SBC_PASMA; sb++)
            dopisz(&z, (uint32_t)f[k][sb], 4);
    b[3] = suma(suma(0x0F, b + 1, 2), b + NAGLOWEK, 1 + SBC_PASMA);
    bity((const int(*)[SBC_PASMA])f, s->pula, ile);
    for (int bl = 0; bl < SBC_BLOKI; bl++)
        for (int k = 0; k < 2; k++)
            for (int sb = 0; sb < SBC_PASMA; sb++) {
                float poziomy = (float)((1 << ile[k][sb]) - 1), v;
                if (ile[k][sb] == 0)
                    continue;
                v = floorf((p[k][bl][sb] / (float)(2 << f[k][sb]) + 1.0f) * poziomy / 2.0f);
                dopisz(&z, (uint32_t)(v < 0 ? 0 : v > poziomy ? poziomy : v), ile[k][sb]);
            }
    return dl;
}
