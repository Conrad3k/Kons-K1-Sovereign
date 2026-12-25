/* K1 strefa — the start screen (ekran_startu.h). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ekran_startu.h"
#include "k1_jezyk.h"
#include "k1_okno.h"
#include "k1_rysuj.h"
#include "k1_skala.h"

/* interface px */
#define KOLO 68          /* the circle with the sign: its diameter */
#define PIERSCIEN 46     /* the ring: its radius */
#define GRUBOSC 3.0f
#define SRODEK 40        /* the ring's centre above the window's middle */
#define TYTUL_POD 90     /* baselines under the ring's centre */
#define OPIS_POD 116
#define OBROT_S 1.4      /* one turn */
#define DLUGOSC 0.26f    /* the segment that turns, of the whole ring */

static void opis(const struct ekran_startu *e, char *t, size_t n)
{
    if (e->bez_sieci)
        snprintf(t, n, "%s", T("Pierwsze uruchomienie potrzebuje internetu"));
    else if (e->pobieranie >= 0)
        snprintf(t, n, T("Pobieranie: %d %%"), e->pobieranie);
    else if (e->sesja[0] != '\0')
        snprintf(t, n, T("Uruchamianie · %s"), e->sesja);
    else
        snprintf(t, n, "%s", T("Uruchamianie"));
}

static void pierscien(struct k1_obraz *o, const struct ekran_startu *e, const struct k1_motyw *m, float x, float y)
{
    double obrot = e->t / OBROT_S;
    k1_ikona_w_kole(o, (enum k1_ikona)e->ikona, x - KOLO / 2.0f, y - KOLO / 2.0f, KOLO, k1_kolor(e->kolor, 255));
    k1_okrag(o, x, y, PIERSCIEN, GRUBOSC, k1_kolor(m->tekst, 22));
    if (e->bez_sieci)
        return;
    if (e->pobieranie >= 0)
        k1_luk(o, x, y, PIERSCIEN, GRUBOSC, 0, (float)(e->pobieranie < 2 ? 2 : e->pobieranie) / 100.0f, k1_kolor(e->kolor, 255));
    else
        k1_luk(o, x, y, PIERSCIEN, GRUBOSC, (float)(obrot - floor(obrot)), DLUGOSC, k1_kolor(e->kolor, 255));
}

void ekran_startu_rysuj(struct k1_obraz *o, const struct ekran_startu *e, int caly, int32_t zm[4])
{
    const struct k1_motyw *m = k1_motyw(e->ciemny);
    int32_t sw = k1_na_interfejs_w((int32_t)o->szer, e->skala), sh = k1_na_interfejs_w((int32_t)o->wys, e->skala);
    int32_t x = sw / 2, y = sh / 2 - SRODEK, bok = PIERSCIEN + 4;
    char t[160];
    k1_skala_ustaw(e->skala); /* this process's scale only while it draws, as ekran does (src/ekran/skala.c) */
    if (caly) {
        k1_wyczysc(o, k1_kolor(m->tlo, 255));
        k1_tekst(o, K1_CZ_TYTUL, (sw - k1_tekst_szer(K1_CZ_TYTUL, e->tytul)) / 2, y + TYTUL_POD, e->tytul,
                 k1_kolor(m->tekst, 255), 0);
        opis(e, t, sizeof t);
        k1_tekst(o, K1_CZ_TEKST, (sw - k1_tekst_szer(K1_CZ_TEKST, t)) / 2, y + OPIS_POD, t, k1_kolor(m->tekst2, 255), 0);
    } else {
        k1_prostokat(o, x - bok, y - bok, 2 * bok, 2 * bok, k1_kolor(m->tlo, 255));
    }
    pierscien(o, e, m, (float)x, (float)y);
    k1_skala_ustaw(100);
    zm[0] = zm[1] = 0, zm[2] = (int32_t)o->szer, zm[3] = (int32_t)o->wys;
    if (!caly) {
        zm[0] = k1_na_ekran_w(x - bok, e->skala), zm[1] = k1_na_ekran_w(y - bok, e->skala);
        zm[2] = k1_na_ekran_w(x + bok, e->skala) - zm[0], zm[3] = k1_na_ekran_w(y + bok, e->skala) - zm[1];
    }
}
