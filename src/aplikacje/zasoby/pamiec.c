/* K1 Zasoby — the memory panel: how much the computer uses, the last minute, and (0.33.7, the owner's wish of 2027-01-01) who takes
 * it — one bar for the whole memory of the computer: K1, every running session in its colour, what is free; under it a row for
 * each. They add up to "W użyciu": a session's number is everything it costs (its guest, VMM, pictures and films), not only its
 * guest. Its lighter part is files it keeps at hand: K1 takes that back when somebody needs the memory. What a session may get at
 * most is not shown: it is K1's plan for the next second, not the user's memory (docs/komponenty/pamiec.md). Part of Zasoby
 * (zasoby.h). */
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "zasoby.h"

#define WIERSZ 24
#define PASEK_H 12
#define JASNE 105 /* the alpha of the part that can be taken back */

static void wiersz(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, uint32_t kolor, const char *nazwa, const char *dopisek,
                   int32_t mib)
{
    char b[24];
    int32_t x = PANEL_X, szer;
    k1_kolo(o, (float)x + 5, (float)y + 11, 4, kolor);
    k1_pamiec_tekst(b, sizeof b, mib);
    k1_tekst(o, K1_CZ_MALA_MOCNA, x + 16, y + 16, nazwa, k1_kolor(m->tekst, 255), 180);
    szer = k1_tekst_szer(K1_CZ_MALA, b);
    k1_tekst(o, K1_CZ_MALA, x + PANEL_W - szer, y + 16, b, k1_kolor(m->tekst2, 255), 0);
    if (dopisek[0])
        k1_tekst(o, K1_CZ_MALA, x + PANEL_W - 88 - k1_tekst_szer(K1_CZ_MALA, dopisek), y + 16, dopisek, k1_kolor(m->tekst3, 255), 0);
}

/* A part of the bar: `od` and `mib` of the whole memory. */
static void czesc(struct k1_obraz *o, int32_t y, int32_t *od, int32_t mib, uint32_t kolor)
{
    int32_t a = (int32_t)((int64_t)PANEL_W * *od / pamiec.calk), b = (int32_t)((int64_t)PANEL_W * (*od + mib) / pamiec.calk);
    if (b > PANEL_W)
        b = PANEL_W;
    if (b > a)
        k1_prostokat(o, PANEL_X + a, y, b - a, PASEK_H, kolor);
    *od += mib;
}

/* Who takes the memory, while a session runs; returns the new y. */
static int32_t kto(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    int nr[K1_STREFY_MAKS], n = sesje_teraz(nr);
    int32_t k1 = pamiec.uzyta, od = 0;
    uint32_t szary = k1_kolor(m->tekst, 120);
    char a[24], b[64];
    if (n == 0 || pamiec.calk <= 0)
        return y;
    zmienna(PANEL_X, y, PANEL_W, 28 + PASEK_H + 8 + (n + 2) * WIERSZ + 12, "Kto zajmuje pamięć teraz");
    k1_tekst(o, K1_CZ_TEKST_MOCNA, PANEL_X, y + 16, T("Kto zajmuje pamięć"), k1_kolor(m->tekst, 255), 0);
    y += 28;
    for (int i = 0; i < n; i++)
        k1 -= strefy[nr[i]].zajmuje;
    k1 = k1 > 0 ? k1 : 0;
    k1_prostokat(o, PANEL_X, y, PANEL_W, PASEK_H, k1_kolor(m->tekst, 22));
    czesc(o, y, &od, k1, szary);
    for (int i = 0; i < n; i++) {
        uint32_t kolor = k1_strefa(nr[i])->kolor;
        czesc(o, y, &od, strefy[nr[i]].zajmuje - strefy[nr[i]].pliki, k1_kolor(kolor, 255));
        czesc(o, y, &od, strefy[nr[i]].pliki, k1_kolor(kolor, JASNE));
    }
    y += PASEK_H + 8;
    for (int i = 0; i < n; i++, y += WIERSZ) {
        const struct k1_strefa_opis *z = k1_strefa(nr[i]);
        k1_pamiec_tekst(a, sizeof a, strefy[nr[i]].pliki);
        snprintf(b, sizeof b, T("w tym %s do odzyskania"), a);
        wiersz(o, m, y, k1_kolor(z->kolor, 255), strefy[nr[i]].nazwa[0] ? k1_t_nazwa(strefy[nr[i]].nazwa, z->sesja) : k1_t(z->tytul),
               strefy[nr[i]].pliki > 0 ? b : "", strefy[nr[i]].zajmuje);
    }
    wiersz(o, m, y, szary, T("K1 i jego aplikacje"), "", k1);
    y += WIERSZ;
    wiersz(o, m, y, k1_kolor(m->tekst, 40), T("Wolne"), "", pamiec.calk > pamiec.uzyta ? pamiec.calk - pamiec.uzyta : 0);
    return y + WIERSZ + 12;
}

void rysuj_pamiec(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    char buf[64];
    pamiec_opis(buf, sizeof buf);
    naglowek(o, m, y, T("W użyciu"), pamiec.calk > 0 ? buf : "");
    k1_tekst(o, K1_CZ_MALA, PANEL_X + k1_tekst_szer(K1_CZ_TEKST_MOCNA, T("W użyciu")) + 10, y + 16, T("ostatnia minuta"),
             k1_kolor(m->tekst3, 255), 0);
    wykres(o, m, PANEL_X, y + 26, PANEL_W, WYKRES_H, pamiec.promile, pamiec.probek);
    zmienna(PANEL_X + 200, y, PANEL_W - 200, 22, "Pamięć teraz");
    zmienna(PANEL_X, y + 24, PANEL_W, WYKRES_H + 4, "Wykres pamięci");
    rysuj_uslugi(o, m, kto(o, m, y + 26 + WYKRES_H + 20));
}
