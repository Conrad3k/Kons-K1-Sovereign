/* K1 — host tests: the sound for Bluetooth headphones (0.31.5, ADR 0127) — the talk about it (avdtp.h) with headphones made
 * here, K1 leading and they leading; the encoder of SBC (sbc.h) read back by a decoder written here straight from the
 * description (A2DP 1.4, appendix B). The encoder was also read by FFmpeg's decoder (docs/TESTY.md). */
#include <math.h>
#include <string.h>

#include "avdtp.h"
#include "k1_test_host.h"
#include "sbc.h"

static const uint8_t ICH_SBC[] = { 1, 0, 7, 6, 0, 0, 0x3F, 0xFF, 2, 53 }; /* they take everything, to 53 bits */

/* The headphones' answer to a command of K1; `bez`: this command refused. */
static size_t sluchawki(const uint8_t *b, uint8_t *o, int bez)
{
    size_t n = 2;
    o[0] = (uint8_t)((b[0] & 0xF0) | (b[1] == bez ? 3 : 2));
    o[1] = b[1];
    if (b[1] == bez) {
        o[2] = 0x29;
        return 3;
    }
    if (b[1] == 1) { /* two ends: one taken, one for sound */
        memcpy(o + 2, "\x06\x08\x08\x08", 4);
        n = 6;
    } else if (b[1] == 2) {
        memcpy(o + 2, ICH_SBC, sizeof ICH_SBC);
        n = 2 + sizeof ICH_SBC;
    }
    return n;
}

/* K1's commands answered until it has nothing to send; the last one sent. */
static int rozmowa(struct avdtp *a, int bez)
{
    uint8_t b[AVDTP_PAKIET_MAKS], o[64], odp[AVDTP_PAKIET_MAKS];
    size_t n, n_odp;
    int ostatni = 0;
    for (int i = 0; i < 20 && (n = avdtp_wyslij(a, b)) > 0; i++) {
        ostatni = b[1];
        if (avdtp_odbierz(a, o, sluchawki(b, o, bez), odp, &n_odp) != 0 || n_odp != 0)
            return -1;
    }
    return ostatni;
}

static void t_prowadzi_k1(void)
{
    struct avdtp a;
    uint8_t b[AVDTP_PAKIET_MAKS], odp[AVDTP_PAKIET_MAKS];
    size_t n_odp;
    avdtp_start(&a);
    EXPECT(avdtp_wyslij(&a, b) == 0); /* it waits: they may lead */
    avdtp_prowadz(&a);
    EXPECT(rozmowa(&a, 0) == 6 && a.stan == AVDTP_OTWIERA && a.prowadzi && a.pula == AVDTP_PULA && a.cel == 2);
    avdtp_kanal_jest(&a);
    EXPECT(a.stan == AVDTP_STOI && avdtp_wyslij(&a, b) == 0);
    avdtp_graj(&a, 1);
    EXPECT(rozmowa(&a, 0) == 7 && a.stan == AVDTP_GRA);
    avdtp_graj(&a, 0);
    EXPECT(rozmowa(&a, 0) == 9 && a.stan == AVDTP_STOI);
    /* they close it: from the start */
    EXPECT(avdtp_odbierz(&a, (const uint8_t *)"\x50\x08\x04", 3, odp, &n_odp) == 0 && n_odp == 2 && odp[0] == 0x52 && a.stan == AVDTP_WOLNY);
    for (int bez = 1; bez <= 6; bez++) { /* each command refused in turn: no way to play, no loop */
        if (bez == 4 || bez == 5)
            continue;
        avdtp_start(&a);
        avdtp_prowadz(&a);
        (void)rozmowa(&a, bez);
        EXPECT(a.stan == AVDTP_ZLE && avdtp_wyslij(&a, b) == 0);
    }
}

static void t_prowadza_one(void)
{
    struct avdtp a;
    uint8_t odp[AVDTP_PAKIET_MAKS], b[AVDTP_PAKIET_MAKS], ustaw[] = { 0x10, 3, 0x04, 0x08, 1, 0, 7, 6, 0, 0, 0x11, 0x15, 2, 40 };
    size_t n_odp;
    avdtp_start(&a);
    EXPECT(avdtp_odbierz(&a, (const uint8_t *)"\x00\x01", 2, odp, &n_odp) == 0 && n_odp == 4 && odp[2] == 0x04 && odp[3] == 0);
    EXPECT(avdtp_odbierz(&a, (const uint8_t *)"\x00\x02\x04", 3, odp, &n_odp) == 0 && n_odp == 12 && odp[8] == 0x11 && odp[9] == 0x15 &&
           odp[11] == AVDTP_PULA);
    EXPECT(avdtp_odbierz(&a, (const uint8_t *)"\x00\x02\x08", 3, odp, &n_odp) == 0 && (odp[0] & 3) == 3 && odp[2] == 0x12); /* no such end */
    EXPECT(avdtp_odbierz(&a, (const uint8_t *)"\x00\x06\x04", 3, odp, &n_odp) == 0 && (odp[0] & 3) == 3 && odp[2] == 0x31); /* too early */
    ustaw[10] = 0x21; /* 44.1 kHz: K1 did not offer it */
    EXPECT(avdtp_odbierz(&a, ustaw, sizeof ustaw, odp, &n_odp) == 0 && (odp[0] & 3) == 3 && n_odp == 4 && a.stan == AVDTP_WOLNY);
    ustaw[10] = 0x11;
    EXPECT(avdtp_odbierz(&a, ustaw, sizeof ustaw, odp, &n_odp) == 0 && odp[0] == 0x12 && a.stan == AVDTP_USTAWIONY && a.pula == 40);
    EXPECT(avdtp_odbierz(&a, ustaw, sizeof ustaw, odp, &n_odp) == 0 && (odp[0] & 3) == 3); /* twice */
    EXPECT(avdtp_wyslij(&a, b) == 0); /* they open it */
    EXPECT(avdtp_odbierz(&a, (const uint8_t *)"\x20\x06\x04", 3, odp, &n_odp) == 0 && a.stan == AVDTP_OTWIERA && !a.prowadzi);
    avdtp_kanal_jest(&a);
    EXPECT(avdtp_odbierz(&a, (const uint8_t *)"\x30\x07\x04", 3, odp, &n_odp) == 0 && a.stan == AVDTP_GRA);
    EXPECT(avdtp_odbierz(&a, (const uint8_t *)"\x40\x30\x04", 3, odp, &n_odp) == 0 && odp[0] == 0x41); /* a command nobody knows */
    EXPECT(avdtp_odbierz(&a, ustaw, 1, odp, &n_odp) == -1);
}

/* ---- the decoder ---- */

static const uint8_t *we;
static size_t bit;

static unsigned czytaj(int n)
{
    unsigned v = 0;
    for (; n > 0; n--, bit++)
        v = v << 1 | (we[bit / 8] >> (7 - bit % 8) & 1);
    return v;
}

/* 12.6.3.2, stereo, loudness, 48 kHz, 8 subbands — as the pseudocode there reads */
static void bity(int f[2][8], int pula, int bits[2][8])
{
    static const int offset8[8] = { -4, 0, 0, 0, 0, 0, 1, 2 };
    int bitneed[2][8], max_bitneed = 0, bitcount = 0, slicecount = 0, bitslice, ch = 0, sb = 0;
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < 8; s++) {
            if (f[c][s] == 0) {
                bitneed[c][s] = -5;
            } else {
                int loudness = f[c][s] - offset8[s];
                bitneed[c][s] = loudness > 0 ? loudness / 2 : loudness;
            }
            if (bitneed[c][s] > max_bitneed)
                max_bitneed = bitneed[c][s];
        }
    bitslice = max_bitneed + 1;
    do {
        bitslice--;
        bitcount += slicecount;
        slicecount = 0;
        for (int c = 0; c < 2; c++)
            for (int s = 0; s < 8; s++) {
                if (bitneed[c][s] > bitslice + 1 && bitneed[c][s] < bitslice + 16)
                    slicecount++;
                else if (bitneed[c][s] == bitslice + 1)
                    slicecount += 2;
            }
    } while (bitcount + slicecount < pula);
    if (bitcount + slicecount == pula) {
        bitcount += slicecount;
        bitslice--;
    }
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < 8; s++)
            bits[c][s] = bitneed[c][s] < bitslice + 2 ? 0 : bitneed[c][s] - bitslice < 16 ? bitneed[c][s] - bitslice : 16;
    while (bitcount < pula && sb < 8) {
        if (bits[ch][sb] >= 2 && bits[ch][sb] < 16) {
            bits[ch][sb]++;
            bitcount++;
        } else if (bitneed[ch][sb] == bitslice + 1 && pula > bitcount + 1) {
            bits[ch][sb] = 2;
            bitcount += 2;
        }
        sb += ch == 1;
        ch = !ch;
    }
    ch = sb = 0;
    while (bitcount < pula && sb < 8) {
        if (bits[ch][sb] < 16) {
            bits[ch][sb]++;
            bitcount++;
        }
        sb += ch == 1;
        ch = !ch;
    }
}

/* One frame → the samples of its subbands; its length, 0: not a frame. */
static size_t rozkoduj(const uint8_t *b, double p[2][16][8])
{
    int f[2][8], bits[2][8];
    unsigned lacz;
    we = b;
    bit = 0;
    if (czytaj(8) != 0x9C || czytaj(8) != 0xFD)
        return 0;
    bit = 32;
    lacz = czytaj(8);
    for (int c = 0; c < 2; c++)
        for (int s = 0; s < 8; s++)
            f[c][s] = (int)czytaj(4);
    bity(f, b[2], bits);
    for (int bl = 0; bl < 16; bl++) {
        for (int c = 0; c < 2; c++)
            for (int s = 0; s < 8; s++) {
                double poziomy = (double)((1 << bits[c][s]) - 1);
                p[c][bl][s] = bits[c][s] == 0 ? 0 : (double)(2 << f[c][s]) * ((2.0 * czytaj(bits[c][s]) + 1) / poziomy - 1);
            }
        for (int s = 0; s < 8; s++)
            if (lacz & 0x80u >> s) {
                double m = p[0][bl][s], r = p[1][bl][s];
                p[0][bl][s] = m + r;
                p[1][bl][s] = m - r;
            }
    }
    return (bit + 7) / 8;
}

/* The subbands of a tone: where its power is and how much of it, against the tone's. */
static void t_sbc(void)
{
    static const struct {
        double hz;
        int pasmo;
    } tony[] = { { 1000, 0 }, { 4500, 1 }, { 10500, 3 }, { 16500, 5 } };
    EXPECT(sbc_dlugosc(51) == 115 && sbc_dlugosc(53) == 119 && sbc_dlugosc(2) == 4 + 8 + 5);
    for (size_t t = 0; t < sizeof tony / sizeof tony[0]; t++)
        for (int pula = 19; pula <= 53; pula += 17) {
            struct sbc s;
            uint8_t b[SBC_RAMKA_MAKS];
            double moc[2][8] = { { 0 } }, p[2][16][8];
            int dlugosci = 1;
            sbc_start(&s, pula);
            for (int r = 0; r < 60; r++) {
                float lr[2 * SBC_PROBKI];
                for (int i = 0; i < SBC_PROBKI; i++) {
                    lr[2 * i] = (float)(0.5 * sin(2 * M_PI * tony[t].hz * (r * SBC_PROBKI + i) / 48000));
                    lr[2 * i + 1] = -lr[2 * i] / 2;
                }
                dlugosci &= sbc_koduj(&s, lr, b) == sbc_dlugosc(pula) && rozkoduj(b, p) == sbc_dlugosc(pula);
                for (int i = 0; r >= 4 && i < 16 * 8 * 2; i++)
                    moc[i & 1][i >> 5] += p[i & 1][i >> 1 & 15][i >> 5] * p[i & 1][i >> 1 & 15][i >> 5];
            }
            EXPECT(dlugosci);
            for (int c = 0; c < 2; c++) {
                double suma = 0, tam = moc[c][tony[t].pasmo], ma;
                for (int i = 0; i < 8; i++)
                    suma += moc[c][i];
                EXPECT(tam > 0.98 * suma);
                /* the power of a subband: 1/8 of the samples, of a tone of ±0.5 (±0.25) × 32767 */
                ma = sqrt(suma / (56 * 16)) * sqrt(2) / 32767 / (c == 0 ? 0.5 : 0.25);
                EXPECT(ma > 0.9 && ma < 1.1);
            }
        }
}

/* The loudest sound does not leave the range; silence takes no levels. */
static void t_sbc_krance(void)
{
    struct sbc s;
    uint8_t b[SBC_RAMKA_MAKS];
    double p[2][16][8], szczyt = 0;
    float lr[2 * SBC_PROBKI];
    sbc_start(&s, 51);
    memset(lr, 0, sizeof lr);
    (void)sbc_koduj(&s, lr, b);
    EXPECT(rozkoduj(b, p) == 115 && b[5] == 0 && b[12] == 0);
    for (int r = 0; r < 20; r++) {
        for (int i = 0; i < 2 * SBC_PROBKI; i++)
            lr[i] = (i / 2 + r * SBC_PROBKI) / 24 % 2 ? 1.0f : -1.0f;
        (void)sbc_koduj(&s, lr, b);
        EXPECT(rozkoduj(b, p) == 115);
        for (int i = 0; i < 16 * 8; i++)
            szczyt = fmax(szczyt, fabs(p[0][i / 8][i % 8]));
    }
    EXPECT(szczyt > 20000 && szczyt < 65536);
}

int main(void)
{
    t_prowadzi_k1();
    t_prowadza_one();
    t_sbc();
    t_sbc_krance();
    return K1_TEST_KONIEC("test_bluetooth_dzwiek");
}
