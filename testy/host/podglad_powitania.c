/* Host picture of the welcome screen (0.28.0, #114, ADR 0101): the same powitanie_rys.c the desktop layer draws with, on
 * the wallpaper, as the user sees it.
 *   podglad_powitania KROK JEZYK MOTYW WYBOR [WEJSCIE TRESC NOSNIK NA_DYSKU] > obraz.ppm
 *   KROK 0..3 (language, theme, how, the end), JEZYK / MOTYW 0/1, WYBOR 0/1 of the third step, the animation in percent,
 *   NA_DYSKU 1: this computer has a K1 already (ADR 0106)
 * Checked on the way (ASan/UBSan): the card and everything in it lie on the screen at every scale, the smallest screen
 * K1 takes (1024 × 640) and a big one; a point of each card and button finds it; drawn in parts the same as whole. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_skala.h"
#include "k1_wycinek.h"
#include "powitanie.h"

static uint32_t *tapeta(void)
{
    uint32_t *px = pw_podglad_tapety(0);
    if (px == NULL)
        abort();
    return px;
}

/* The layer over the wallpaper `tlo` (NULL: black): premultiplied, as ekran composes it. */
static void zloz(uint32_t *cel, const uint32_t *w, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        uint32_t a = 255 - (w[i] >> 24), r = 0;
        for (int k = 0; k < 24; k += 8)
            r |= ((((cel[i] >> k) & 0xff) * a + 127) / 255 + ((w[i] >> k) & 0xff)) << k;
        cel[i] = r;
    }
}

static int blad(const char *co, int krok, int32_t W, int32_t H)
{
    fprintf(stderr, "podglad_powitania: %s (krok %d, ekran %dx%d, skala %d %%)\n", co, krok, (int)W, (int)H, k1_skala());
    return 1;
}

/* Every step at one screen size: the layout inside the screen, hit-testing, the same picture in parts. */
static int sprawdz(int32_t W, int32_t H, int na_dysku)
{
    struct pw_widok w = { .hover = PW_NIC, .wejscie = 1, .tresc = 1, .zmiana = 1, .nosnik = K1_POWIT_PENDRIVE, .trwale = 1,
                          .na_dysku = na_dysku, .wybor[PW_KROK_SPOSOB] = na_dysku };
    uint32_t sw = (uint32_t)k1_na_ekran(W), sh = (uint32_t)k1_na_ekran(H);
    uint32_t *a = calloc((size_t)sw * sh, 4), *b = calloc((size_t)sw * sh, 4), *t = tapeta();
    struct k1_obraz oa = { a, sw, sh, sw }, ob = { b, sw, sh, sw };
    int zle = a == NULL || b == NULL;
    w.tapeta = t;
    for (w.krok = 0; w.krok <= PW_KROK_KONIEC && !zle; w.krok++) {
        struct k1_przycisk p[2];
        int32_t x, y, kw, kh;
        w.poprzedni = w.krok;
        pw_przyciski(W, H, &w, p);
        for (int i = 0; i < 2; i++) {
            pw_karta(W, H, i, &x, &y, &kw, &kh);
            if (w.krok < PW_KROK_KONIEC && (x < 0 || y < 0 || x + kw > W || y + kh > H || pw_pod(W, H, &w, x + 5, y + 5) != i))
                zle = blad("karta poza ekranem albo nietrafiona", w.krok, W, H);
            if (p[i].w > 0 && (p[i].x < 0 || p[i].y + p[i].h > H || p[i].y < y + kh ||
                               pw_pod(W, H, &w, p[i].x + 3, p[i].y + 3) != (i == 0 ? PW_DALEJ : PW_WSTECZ)))
                zle = blad("przycisk poza ekranem, na karcie albo nietrafiony", w.krok, W, H);
        }
        if (p[1].w > 0 && p[1].x + p[1].w > p[0].x - 120)
            zle = blad("przyciski za blisko siebie", w.krok, W, H);
        if (pw_pod(W, H, &w, 2, 2) != PW_NIC)
            zle = blad("trafienie obok karty", w.krok, W, H);
        memset(a, 0, (size_t)sw * sh * 4);
        memset(b, 0, (size_t)sw * sh * 4);
        pw_rysuj(&oa, 0, 0, W, H, &w);
        for (y = 0; y < H; y += H / 4 & ~3)
            for (x = 0; x < W; x += W / 2 & ~3) { /* on the 4 px grid, as pulpit.c cuts the layer */
                struct k1_obraz c = k1_wycinek(&ob, x, y, (W / 2 & ~3) < W - x ? W / 2 & ~3 : W - x, (H / 4 & ~3) < H - y ? H / 4 & ~3 : H - y);
                pw_rysuj(&c, x, y, W, H, &w);
            }
        if (k1_skala() == 100 && memcmp(a, b, (size_t)sw * sh * 4) != 0)
            zle = blad("rysowany w częściach wygląda inaczej", w.krok, W, H);
    }
    free(a), free(b), free(t);
    return zle;
}

int main(int argc, char **argv)
{
    static const int skale[] = { 75, 100, 125, 150 };
    int32_t W = 1280, H = 800;
    int a[8] = { 0, 0, 0, 0, 100, 100, K1_POWIT_PENDRIVE, 0 };
    struct pw_widok w = { .hover = PW_NIC, .zmiana = 1, .trwale = 1 };
    uint32_t *px, *tlo;
    struct k1_obraz o, t;
    for (int i = 1; i < argc && i <= 8; i++)
        a[i - 1] = atoi(argv[i]);
    k1_jezyk_ustaw(a[1]);
    for (size_t i = 0; i < sizeof skale / sizeof skale[0]; i++) {
        k1_skala_ustaw(skale[i]);
        for (int d = 0; d < 2; d++)
            if (sprawdz(1024, 640, d) != 0 || sprawdz(1920, 1080, d) != 0)
                return 1;
    }
    k1_skala_ustaw(100);
    w.krok = a[0];
    w.poprzedni = a[5] < 100 && a[0] > 0 ? a[0] - 1 : a[0];
    w.kierunek = 1;
    w.wybor[PW_KROK_JEZYK] = a[1];
    w.wybor[PW_KROK_MOTYW] = a[2];
    w.wybor[PW_KROK_SPOSOB] = a[3];
    w.wejscie = (float)a[4] / 100.0f;
    w.tresc = (float)a[5] / 100.0f;
    w.nosnik = a[6];
    w.na_dysku = a[7];
    w.trwale = a[6] == K1_POWIT_PENDRIVE;
    w.tapeta = tapeta();
    px = calloc((size_t)W * (size_t)H, 4);
    tlo = calloc((size_t)W * (size_t)H, 4);
    if (px == NULL || tlo == NULL)
        return 1;
    o = (struct k1_obraz){ px, (uint32_t)W, (uint32_t)H, (uint32_t)W };
    t = (struct k1_obraz){ tlo, (uint32_t)W, (uint32_t)H, (uint32_t)W };
    k1_rysuj_tlo(&t, 0);
    pw_rysuj(&o, 0, 0, W, H, &w);
    zloz(tlo, px, (size_t)W * (size_t)H);
    printf("P6\n%d %d\n255\n", (int)W, (int)H);
    for (size_t i = 0; i < (size_t)W * (size_t)H; i++) {
        unsigned char c[3] = { (unsigned char)(tlo[i] >> 16), (unsigned char)(tlo[i] >> 8), (unsigned char)tlo[i] };
        fwrite(c, 1, 3, stdout);
    }
    free(px), free(tlo), free((void *)(uintptr_t)w.tapeta);
    return ferror(stdout) != 0;
}
