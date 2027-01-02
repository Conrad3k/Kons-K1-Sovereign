/* K1 — host test of laying premultiplied ARGB over a picture (0.27.0, ADR 0099, src/grafika/k1_nakladanie.h): the rows of
 * four pixels give what the formula says for every alpha, every source and every destination value, at every length and
 * place of a row, and nothing is touched beside it. The formula here is written on its own: a rounded division in
 * floating point. ASan/UBSan. */
#include <stdlib.h>
#include <string.h>

#include "k1_grafika.h"
#include "k1_nakladanie.h"
#include "k1_test_host.h"

static uint32_t kanal(uint32_t s, uint32_t d, uint32_t a)
{
    double w = (double)s + (double)(uint32_t)(((double)d * (255.0 - (double)a) + 127.0) / 255.0);
    return w > 255.0 ? 255u : (uint32_t)w;
}

static uint32_t wzor(uint32_t d, uint32_t s, uint32_t lite)
{
    uint32_t a = s >> 24;
    if (a == 255)
        return (s & 0xffffffu) | lite;
    return kanal(a, d >> 24, a) << 24 | kanal((s >> 16) & 255, (d >> 16) & 255, a) << 16 |
           kanal((s >> 8) & 255, (d >> 8) & 255, a) << 8 | kanal(s & 255, d & 255, a);
}

/* Every (alpha, destination) and (source, destination) pair, each in one of the four places of a step. */
static void t_wszystkie(void)
{
    static uint32_t s[256], d[256], w[256];
    unsigned long zle = 0;
    for (uint32_t a = 0; a < 256; a++)
        for (uint32_t c = 0; c < 256; c += (a % 16 == 0 ? 1 : 5)) {
            uint32_t lite = (a + c) % 2 ? 0xff000000u : 0;
            for (uint32_t i = 0; i < 256; i++) {
                uint32_t gdzie = (i + c) % 256; /* another place each time */
                s[gdzie] = a << 24 | c << 16 | (255 - c) << 8 | ((c * 7 + a) & 255);
                d[gdzie] = i << 24 | i << 16 | (255 - i) << 8 | ((i * 3 + c) & 255);
                w[gdzie] = wzor(d[gdzie], s[gdzie], lite);
            }
            k1_naloz_wiersz(d, s, 256, lite);
            zle += memcmp(d, w, sizeof d) != 0;
        }
    EXPECT(zle == 0);
}

/* Mixed pixels (empty, opaque, between), rows of every length from every place; the pixels beside stay. */
static void t_wiersze(void)
{
    uint32_t s[80], d[80], w[80];
    unsigned ziarno = 5;
    unsigned long zle = 0;
    for (int proba = 0; proba < 20000; proba++) {
        int od = rand_r(&ziarno) % 8, n = rand_r(&ziarno) % 64;
        uint32_t lite = proba % 2 ? 0xff000000u : 0;
        for (int i = 0; i < 80; i++) {
            uint32_t v = (uint32_t)rand_r(&ziarno) ^ (uint32_t)rand_r(&ziarno) << 9;
            int r = rand_r(&ziarno) % 4;
            s[i] = r == 0 ? 0 : r == 1 ? v | 0xff000000u : v;
            w[i] = d[i] = (uint32_t)rand_r(&ziarno) * 3u;
        }
        for (int i = 0; i < n; i++)
            w[od + i] = wzor(d[od + i], s[i], lite);
        k1_naloz_wiersz(d + od, s, n, lite);
        zle += memcmp(d, w, sizeof d) != 0;
    }
    EXPECT(zle == 0);
}

/* The two functions of the screen: cut to the picture and to the clip, the top byte of an opaque pixel as each wants. */
/* 0.33.8: one colour (a panel's inside) and black with an opacity for each pixel (a shadow), at every length. */
static void t_kolor_i_cien(void)
{
    uint32_t d[80], e[80], w[80], v[80];
    uint8_t al[80];
    unsigned ziarno = 9;
    unsigned long zle = 0;
    for (int proba = 0; proba < 40000; proba++) {
        int od = rand_r(&ziarno) % 8, n = rand_r(&ziarno) % 64;
        uint32_t a = (uint32_t)proba % 256, c = a << 24 | ((uint32_t)rand_r(&ziarno) % (a + 1)) << 16 |
                                                ((uint32_t)rand_r(&ziarno) % (a + 1)) << 8 | (uint32_t)rand_r(&ziarno) % (a + 1);
        for (int i = 0; i < 80; i++) {
            int jest = i >= od && i < od + n;
            al[i] = (uint8_t)(rand_r(&ziarno) % 3 ? rand_r(&ziarno) % 256 : 0);
            d[i] = e[i] = (uint32_t)rand_r(&ziarno) * 3u;
            w[i] = jest ? wzor(d[i], c, 0xff000000u) : d[i];
            v[i] = jest ? (al[i] == 255 ? 0xff000000u : wzor(e[i], (uint32_t)al[i] << 24, 0)) : e[i];
        }
        k1_naloz_kolor(d + od, c, n);
        k1_naloz_cien(e + od, al + od, n);
        zle += memcmp(d, w, sizeof d) != 0 || memcmp(e, v, sizeof e) != 0;
    }
    EXPECT(zle == 0);
}

static void t_funkcje(void)
{
    uint32_t tlo[8 * 6], okno[4 * 4];
    struct k1_obraz o = { .px = tlo, .szer = 8, .wys = 6, .krok = 8 }, z = { .px = okno, .szer = 4, .wys = 4, .krok = 4 };
    for (int i = 0; i < 48; i++)
        tlo[i] = 0xff101010u;
    for (int i = 0; i < 16; i++)
        okno[i] = 0xff203040u;
    k1_skladaj(&o, &z, -1, -1, 0, 0, 8, 6); /* its last three columns and rows */
    EXPECT(tlo[0] == 0x203040u && tlo[2] == 0x203040u && tlo[3] == 0xff101010u && tlo[16] == 0x203040u);
    EXPECT(tlo[24] == 0xff101010u);
    k1_skladaj(&o, &z, 6, 4, 0, 0, 7, 6); /* one column of it inside the clip */
    EXPECT(tlo[4 * 8 + 6] == 0x203040u && tlo[4 * 8 + 7] == 0xff101010u && tlo[4 * 8 + 5] == 0xff101010u);
    k1_skladaj(&o, &z, 20, 20, 0, 0, 8, 6); /* outside */
    k1_naloz_sprite(&o, okno, 4, 4, 5, 2);
    EXPECT(tlo[2 * 8 + 5] == 0xff203040u && tlo[2 * 8 + 4] == 0xff101010u);
}

int main(void)
{
    t_wszystkie();
    t_wiersze();
    t_kolor_i_cien();
    t_funkcje();
    return K1_TEST_KONIEC("test_nakladanie");
}
