/* K1 Zasoby — what every panel draws the same way (0.24.0: one place for the chart of the processor, memory, network,
 * card and battery): the chart's frame and grid, one series of the last minute, the heading of a part, "unknown".
 * Part of Zasoby (zasoby.h). */
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "zasoby.h"

void ramka_wykresu(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w, int32_t h)
{
    k1_zaokraglony(o, (float)x, (float)y, (float)w, (float)h, 8, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)x, (float)y, (float)w, (float)h, 8, 1.0f, k1_kolor(m->tekst, 20));
    k1_prostokat(o, x + 8, y + h / 2, w - 16, 1, k1_kolor(m->tekst, 14));
}

/* One series of v (0..maks; `n` newest samples valid, the newest on the right edge) as a 2-px line with gaps where it is
 * unknown (< 0); with `pole` a soft area under it — columns side by side, no overlap (no stripes in the soft fill). */
void linia(struct k1_obraz *o, int32_t x, int32_t y, int32_t w, int32_t h, const int32_t *v, int n, int32_t maks,
           uint32_t kolor, int pole)
{
    float krok = (float)(w - 16) / (float)(PROBKI - 1), x0 = (float)x + 8, y0 = (float)y + 8, wys = (float)(h - 16);
    if (maks < 1)
        maks = 1;
    for (int i = PROBKI - n; i < PROBKI; i++) {
        float px = x0 + (float)i * krok, py;
        if (v[i] < 0)
            continue;
        py = y0 + wys - wys * (float)(v[i] < maks ? v[i] : maks) / (float)maks;
        if (pole && i < PROBKI - 1)
            k1_prostokat(o, (int32_t)px, (int32_t)py, (int32_t)(px + krok) - (int32_t)px, (int32_t)(y0 + wys) - (int32_t)py,
                         k1_kolor(kolor, 36));
        if (i > PROBKI - n && v[i - 1] >= 0)
            k1_kreska(o, px - krok, y0 + wys - wys * (float)(v[i - 1] < maks ? v[i - 1] : maks) / (float)maks, px, py,
                      2.0f, k1_kolor(kolor, 255));
    }
}

/* A short text in place of the chart. */
void brak(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t h, const char *t)
{
    k1_tekst(o, K1_CZ_MALA, x + 16, y + h / 2 + 5, t, k1_kolor(m->tekst3, 255), 0);
}

/* The chart of a share in ‰ (the processor, the memory): "Zbieram dane…" until two samples. */
void wykres(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w, int32_t h, const int32_t *v,
            int n)
{
    ramka_wykresu(o, m, x, y, w, h);
    if (n < 2)
        brak(o, m, x, y, h, T("Zbieram dane…"));
    else
        linia(o, x, y, w, h, v, n, 1000, m->akcent, 1);
}

/* The heading of a part of the panel: its name on the left, the number (may be "") on the right. */
void naglowek(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, const char *nazwa, const char *liczba)
{
    k1_tekst(o, K1_CZ_TEKST_MOCNA, PANEL_X, y + 16, nazwa, k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, PANEL_X + PANEL_W - k1_tekst_szer(K1_CZ_TEKST_MOCNA, liczba), y + 16, liczba,
             k1_kolor(m->tekst, 255), 0);
}

/* A row "name … value" in the small text (the battery, the network's link). */
void wiersz_opisu(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, const char *nazwa, const char *wartosc)
{
    k1_tekst(o, K1_CZ_MALA, PANEL_X, y + 16, nazwa, k1_kolor(m->tekst2, 255), 0);
    k1_tekst(o, K1_CZ_MALA_MOCNA, PANEL_X + PANEL_W - k1_tekst_szer(K1_CZ_MALA_MOCNA, wartosc), y + 16, wartosc,
             k1_kolor(m->tekst, 255), 0);
}

/* "12 %" of ‰ (rounded to whole percent: a badge shows only that), "–" when unknown. */
void procent_tekst(char *buf, size_t n, int32_t promile)
{
    if (promile < 0)
        snprintf(buf, n, "–");
    else
        snprintf(buf, n, "%d %%", (int)((promile + 5) / 10));
}
