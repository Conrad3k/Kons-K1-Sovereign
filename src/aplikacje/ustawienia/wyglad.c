/* K1 Ustawienia — Wygląd (the wallpapers: their thumbnails, the photo card; 0.28.0: the language of K1, on the first page
 * one sees, its title in both languages); the theme's segmented buttons stay in main.c. Moved out of main.c in 0.13.0 step 4 (before Informacje grew); Ekran went to ekran.c in 0.21.0 step 8.
 * Part of Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_wycinek.h"
#include "ustawienia.h"

#define KARTA_W 100
#define KARTA_H 64
#define KARTA_ODST 12
#define KARTY_W_RZEDZIE 4
#define RZAD_H (KARTA_H + 40) /* card, its name and a gap */

/* a thumbnail in screen px (ADR 0089): at most the card at 150 % */
#define MIN_MAKS_W (KARTA_W * 3 / 2)
#define MIN_MAKS_H (KARTA_H * 3 / 2)
_Static_assert(KARTA_W % 4 == 0 && KARTA_H % 4 == 0, "a card has the same size in screen px wherever it is drawn");

static int hover_karta = -1, hover_jezyk = -1;
static const char *const jezyki[] = { "Polski", "English" }; /* k1: bez tłumaczenia — każdy język we własnym języku */
_Static_assert(sizeof jezyki / sizeof jezyki[0] == K1_JEZYK_MAKS + 1, "one name per language");
static uint32_t miniatury[K1_TAPETY][MIN_MAKS_W * MIN_MAKS_H], min_w, min_h; /* rendered at min_w × min_h */
static const char *const nazwy_tapet[] = { TS("Glina"), TS("Zmierzch"), TS("Noc"), TS("Świt"), TS("Las") };
_Static_assert(sizeof nazwy_tapet / sizeof nazwy_tapet[0] == K1_TAPETY, "one name per wallpaper");

static int32_t karty_y(void)
{
    return seg_y() + SEG_H + 44;
}

/* Top-left corner of thumbnail i: KARTY_W_RZEDZIE in a row, then the next row. */
static int32_t karta_x(int i)
{
    return TRESC_X + (i % KARTY_W_RZEDZIE) * (KARTA_W + KARTA_ODST);
}

static int32_t karta_y(int i)
{
    return karty_y() + (i / KARTY_W_RZEDZIE) * RZAD_H;
}

/* The language under the cards: its segmented buttons (enum k1_jezyk from the left). */
static int32_t jezyk_y(void)
{
    return karty_y() + 2 * RZAD_H + 28;
}

/* Wallpaper thumbnails w × h screen px (a card at the scale in force): rendered by the same code ekran uses, again only
 * when the size changes. */
static void miniatury_w(uint32_t w, uint32_t h)
{
    static uint32_t duzy[4 * MIN_MAKS_W * MIN_MAKS_H];
    uint32_t i, x, y;
    if ((w == min_w && h == min_h) || w > MIN_MAKS_W || h > MIN_MAKS_H)
        return;
    for (i = 0; i < K1_TAPETY; i++) {
        /* rendered at twice the size and averaged 2×2: smooth edges in a small picture */
        struct k1_obraz o = { duzy, 2 * w, 2 * h, 2 * w };
        k1_rysuj_tlo(&o, (int)i);
        for (y = 0; y < h; y++)
            for (x = 0; x < w; x++) {
                const uint32_t *p = duzy + (size_t)(2 * y) * (2 * w) + (size_t)(2 * x);
                uint32_t a = p[0], b = p[1], c = p[2 * w], d = p[2 * w + 1], r = 0, k;
                for (k = 0; k < 24; k += 8)
                    r |= ((((a >> k) & 0xffu) + ((b >> k) & 0xffu) + ((c >> k) & 0xffu) + ((d >> k) & 0xffu) + 2u) / 4u) << k;
                miniatury[i][y * w + x] = r;
            }
    }
    min_w = w, min_h = h;
}

void wyglad_start(void)
{
    miniatury_w((uint32_t)k1_na_ekran(KARTA_W), (uint32_t)k1_na_ekran(KARTA_H));
}

/* Thumbnail i into the card at (x, y): rounded corners (radius 8) left out; a card cut by the window's edge, only
 * what is inside. */
static void miniatura(struct k1_obraz *o, int i, int32_t x, int32_t y)
{
    struct k1_obraz v = k1_wycinek(o, x, y, KARTA_W, KARTA_H);
    int32_t w = k1_na_ekran(x + KARTA_W) - k1_na_ekran(x), h = k1_na_ekran(y + KARTA_H) - k1_na_ekran(y);
    int32_t r = k1_na_ekran(8), px, py;
    miniatury_w((uint32_t)w, (uint32_t)h);
    if ((uint32_t)w != min_w || (uint32_t)h != min_h || x < 0 || y < 0)
        return;
    for (py = 0; py < (int32_t)v.wys; py++)
        for (px = 0; px < (int32_t)v.szer; px++) {
            int32_t dx = px < r ? r - px : (px >= w - r ? px - (w - r - 1) : 0);
            int32_t dy = py < r ? r - py : (py >= h - r ? py - (h - r - 1) : 0);
            if (dx * dx + dy * dy > r * r)
                continue;
            v.px[(size_t)py * v.krok + (size_t)px] = 0xff000000u | miniatury[i][py * w + px];
        }
}

/* The cards: the painted wallpapers, then "Zdjęcie" when ekran keeps a photo (0.8.0, set from Pliki). */
static int kart(void)
{
    return K1_TAPETY + (apl.k.ustawienia[K1_UST_ZDJECIE] ? 1 : 0);
}

static int tapeta_karty(int i)
{
    return i == K1_TAPETY ? K1_TAPETA_ZDJECIE : i;
}

/* The photo card (Ustawienia never sees the photo itself — only ekran and Pliki do): a picture icon; without a photo,
 * how to set one. */
static void karta_zdjecia(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t x = karta_x(K1_TAPETY), y = karta_y(K1_TAPETY);
    if (!apl.k.ustawienia[K1_UST_ZDJECIE]) {
        k1_tekst(o, K1_CZ_MALA, x, y + 22, T("Własne zdjęcie: w Plikach"), k1_kolor(m->tekst3, 255), 0);
        k1_tekst(o, K1_CZ_MALA, x, y + 40, T("wybierz je i kliknij"), k1_kolor(m->tekst3, 255), 0);
        k1_tekst(o, K1_CZ_MALA, x, y + 58, T("„Ustaw jako tapetę”."), k1_kolor(m->tekst3, 255), 0);
        return;
    }
    k1_zaokraglony(o, (float)x, (float)y, KARTA_W, KARTA_H, 8, k1_kolor(m->pole, 255));
    k1_ikona(o, K1_IK_OBRAZ, (float)x + KARTA_W / 2 - 14, (float)y + KARTA_H / 2 - 14, 28, k1_kolor(m->tekst2, 255));
}

void wyglad_karty(struct k1_obraz *o, const struct k1_motyw *m)
{
    int i;
    k1_tekst(o, K1_CZ_TEKST_MOCNA, TRESC_X, karty_y() - 14, T("Tapeta"), k1_kolor(m->tekst, 255), 0);
    karta_zdjecia(o, m);
    for (i = 0; i < kart(); i++) {
        int32_t x = karta_x(i), y = karta_y(i);
        int wybrana = apl.k.ustawienia[K1_UST_TAPETA] == tapeta_karty(i);
        if (i < K1_TAPETY)
            miniatura(o, i, x, y);
        if (wybrana)
            k1_obrys(o, (float)x - 3, (float)y - 3, KARTA_W + 6, KARTA_H + 6, 11, 2.0f, k1_kolor(m->akcent, 255));
        else
            k1_obrys(o, (float)x, (float)y, KARTA_W, KARTA_H, 8, 1.0f,
                     k1_kolor(m->tekst, hover_karta == i ? 70 : 24));
        k1_tekst(o, wybrana ? K1_CZ_MALA_MOCNA : K1_CZ_MALA, x, y + KARTA_H + 20, i < K1_TAPETY ? k1_t(nazwy_tapet[i]) : T("Zdjęcie"),
                 k1_kolor(wybrana ? m->tekst : m->tekst2, 255), 0);
        k1_el(K1_EL_KAFELEK, i < K1_TAPETY ? nazwy_tapet[i] : "Zdjęcie", x, y, KARTA_W, KARTA_H, wybrana ? K1_EL_WYBRANY : 0);
    }
    /* k1: bez tłumaczenia — w obu językach naraz: kto nie zna obecnego, też go znajdzie */
    k1_tekst(o, K1_CZ_TEKST_MOCNA, TRESC_X, jezyk_y() - 14, "Język / Language", k1_kolor(m->tekst, 255), 0);
    k1_segment(o, m, TRESC_X, jezyk_y(), SEG_W, SEG_H, jezyki, K1_JEZYK_MAKS + 1, apl.k.ustawienia[K1_UST_JEZYK], hover_jezyk);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, jezyk_y() + SEG_H + 22,
             T("Przeglądarka i aplikacje ze Sklepu zmienią język przy następnym otwarciu."), k1_kolor(m->tekst2, 255), 0);
}

static int jezyk_pod(int32_t x, int32_t y)
{
    return sekcja == S_WYGLAD && x >= 0 ? k1_segment_trafienie(TRESC_X, jezyk_y(), SEG_W, SEG_H, K1_JEZYK_MAKS + 1, x, y) : -1;
}

static int karta_pod(int32_t x, int32_t y)
{
    int i;
    for (i = 0; i < kart(); i++) {
        int32_t kx = karta_x(i), ky = karta_y(i);
        if (x >= kx && x < kx + KARTA_W && y >= ky && y < ky + KARTA_H)
            return i;
    }
    return -1;
}

void wyglad_uklad(int32_t *x, int32_t *y, int32_t *krok)
{
    *x = TRESC_X + KARTA_W / 2;
    *y = karty_y() + KARTA_H / 2;
    *krok = KARTA_W + KARTA_ODST;
}

/* The pointer at (x, y) — x < 0: nowhere: the card or the language under it; 1 = it changed (redraw). */
int wyglad_najechanie(int32_t x, int32_t y)
{
    int karta = sekcja == S_WYGLAD && x >= 0 ? karta_pod(x, y) : -1;
    int jezyk = jezyk_pod(x, y);
    if (karta == hover_karta && jezyk == hover_jezyk)
        return 0;
    hover_karta = karta;
    hover_jezyk = jezyk;
    return 1;
}

/* A click at (x, y): a wallpaper or the language to ekran; 1 = handled. */
int wyglad_klik(int32_t x, int32_t y)
{
    int karta = sekcja == S_WYGLAD ? karta_pod(x, y) : -1, jezyk = jezyk_pod(x, y);
    if (jezyk >= 0) {
        k1_log(TAG, "zmiana ustawienia %d → %d", K1_UST_JEZYK, jezyk);
        k1_wyslij(&apl.k, k1_komunikat_nowy(K1_KOM_USTAW, 0, K1_UST_JEZYK, jezyk, 0, 0, 0));
        return 1;
    }
    if (karta >= 0) {
        k1_log(TAG, "zmiana ustawienia %d → %d", K1_UST_TAPETA, tapeta_karty(karta));
        k1_wyslij(&apl.k, k1_komunikat_nowy(K1_KOM_USTAW, 0, K1_UST_TAPETA, tapeta_karty(karta), 0, 0, 0));
    }
    return karta >= 0;
}
