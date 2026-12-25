/* K1 wejscie — what the fingers on a touchpad do together (0.30.0, ADR 0115; touchpad.h): two of them apart or together
 * (a pinch: zoom), two that let go while they scroll (how fast: the scrolling runs on), three or four moved together
 * (up, down, sideways). This file only says what the fingers did; ekran decides what comes of it, by the user's settings.
 * Pure: no system calls — host test test_touchpad. */
#include "touchpad.h"

#include <math.h>
#include <string.h>

static float bezwzgl(float v)
{
    return v < 0 ? -v : v;
}

static struct k1_zdarzenie nowe(int typ, int kod, int wartosc)
{
    struct k1_zdarzenie z = { .wersja = K1_ZDARZENIE_WERSJA, .typ = (uint8_t)typ, .dlugosc = sizeof z };
    z.kod = (uint16_t)kod;
    z.wartosc = (int16_t)wartosc;
    return z;
}

/* The distance of the two fingers of t->para (mm) and the middle between them; 0: one of them is not there. */
static int para_teraz(const struct touchpad *t, float *odl, float *sx, float *sy)
{
    float x[2] = { 0, 0 }, y[2] = { 0, 0 };
    int jest = 0;
    for (int i = 0; i < TP_SLOTY; i++)
        for (int j = 0; j < 2; j++)
            if (t->sloty[i].id >= 0 && t->sloty[i].id == t->para.id[j]) {
                x[j] = (float)t->sloty[i].x / t->na_mm_x;
                y[j] = (float)t->sloty[i].y / t->na_mm_y;
                jest |= 1 << j;
            }
    if (jest != 3)
        return 0;
    *odl = sqrtf((x[0] - x[1]) * (x[0] - x[1]) + (y[0] - y[1]) * (y[0] - y[1]));
    *sx = (x[0] + x[1]) / 2;
    *sy = (y[0] + y[1]) / 2;
    return 1;
}

/* The first frame of two fingers: which two (the pad's own slots tell them apart) and where they are. */
static void para_nowa(struct touchpad *t)
{
    int n = 0;
    t->para.jest = 0;
    for (int i = 0; i < TP_SLOTY && n < 2; i++)
        if (t->sloty[i].id >= 0 && !t->sloty[i].dlon)
            t->para.id[n++] = t->sloty[i].id;
    t->para.jest = n == 2 && para_teraz(t, &t->para.odl, &t->para.sx, &t->para.sy);
}

static void szczyp_wyslij(struct touchpad *t, int kod, int skala, void (*wyslij)(const struct k1_zdarzenie *))
{
    struct k1_zdarzenie z = nowe(K1_ZD_SZCZYPANIE, kod, skala);
    t->szczyp_skala = skala;
    wyslij(&z);
}

int tpg_dwa(struct touchpad *t, void (*wyslij)(const struct k1_zdarzenie *))
{
    float odl, sx, sy, d, s;
    int skala;
    if (!t->sa_sloty)
        return TPG_NIE_WIEM;
    if (!t->para.jest) {
        para_nowa(t);
        return t->para.jest ? TPG_CZEKAJ : TPG_NIE_WIEM;
    }
    if (!para_teraz(t, &odl, &sx, &sy))
        return t->szczypie ? TPG_SZCZYPIE : TPG_CZEKAJ;
    if (t->szczypie) {
        skala = (int)(odl / t->para.odl * (float)K1_ZD_SKALA_JEDEN + 0.5f);
        skala = skala < K1_ZD_SKALA_MIN ? K1_ZD_SKALA_MIN : skala > K1_ZD_SKALA_MAX ? K1_ZD_SKALA_MAX : skala;
        if (skala != t->szczyp_skala)
            szczyp_wyslij(t, K1_ZD_SZCZYP_ZMIANA, skala, wyslij);
        return TPG_SZCZYPIE;
    }
    if (t->przewija)
        return TPG_PRZEWIJA;
    d = bezwzgl(odl - t->para.odl);
    s = sqrtf((sx - t->para.sx) * (sx - t->para.sx) + (sy - t->para.sy) * (sy - t->para.sy));
    if (s >= TP_PROG_MM && s >= d)
        return TPG_PRZEWIJA;
    if (d < TP_SZCZYP_MM || d <= s)
        return TPG_CZEKAJ;
    t->para.odl = odl < TP_PARA_MIN_MM ? TP_PARA_MIN_MM : odl; /* from here: no jump by what the threshold took */
    t->szczypie = 1;
    szczyp_wyslij(t, K1_ZD_SZCZYP_START, K1_ZD_SKALA_JEDEN, wyslij);
    return TPG_SZCZYPIE;
}

void tpg_trzy(struct touchpad *t, float dx, float dy, void (*wyslij)(const struct k1_zdarzenie *))
{
    float x, y, prog = t->gest ? TP_GEST_KROK_MM : TP_GEST_MM;
    struct k1_zdarzenie z;
    t->sx += dx;
    t->sy += dy;
    x = bezwzgl(t->sx);
    y = bezwzgl(t->sy);
    if (x < prog && y < prog)
        return;
    if (y > x && !t->gest)
        z = nowe(K1_ZD_GEST, t->sy < 0 ? K1_ZD_GEST_GORA : K1_ZD_GEST_DOL, 0);
    else if (x >= y && t->gest != TPG_PION)
        z = nowe(K1_ZD_GEST, t->sx < 0 ? K1_ZD_GEST_LEWO : K1_ZD_GEST_PRAWO, 0);
    else
        return;
    t->gest = y > x ? TPG_PION : TPG_POZIOM; /* sideways: one more after each TP_GEST_KROK_MM; up or down: once */
    t->sx = t->sy = 0;
    wyslij(&z);
}

void tpg_probka(struct touchpad *t, int64_t czas, float dx, float dy)
{
    if (t->n_probek == TP_PROBKI) {
        memmove(&t->probki[0], &t->probki[1], sizeof t->probki - sizeof t->probki[0]);
        t->n_probek--;
    }
    t->probki[t->n_probek].ms = czas;
    t->probki[t->n_probek].dx = dx;
    t->probki[t->n_probek++].dy = dy;
}

static int16_t predkosc(float mm, float ms)
{
    float v = -mm / ms * 1000.0f * (float)K1_ZD_ZABEK / TP_ZABEK_MM;
    return (int16_t)(v > K1_ZD_ROZPED_MAX ? K1_ZD_ROZPED_MAX : v < -K1_ZD_ROZPED_MAX ? -K1_ZD_ROZPED_MAX : v);
}

/* The two fingers let go while they scrolled: how fast they were at the end — unless they had stopped before. */
static void rozped(const struct touchpad *t, int64_t czas, void (*wyslij)(const struct k1_zdarzenie *))
{
    struct k1_zdarzenie z = nowe(K1_ZD_PALCE, 0, 0);
    float x = 0, y = 0, dt;
    int od = t->n_probek;
    if (od == 0 || czas - t->probki[od - 1].ms > TP_ROZPED_PRZERWA_MS)
        return;
    while (od > 1 && t->probki[t->n_probek - 1].ms - t->probki[od - 1].ms < TP_ROZPED_MS)
        od--;
    for (int i = od; i < t->n_probek; i++) /* the first one gives the time the others are counted from */
        x += t->probki[i].dx, y += t->probki[i].dy;
    dt = (float)(t->probki[t->n_probek - 1].ms - t->probki[od - 1].ms);
    if (dt < 1.0f || bezwzgl(x) + bezwzgl(y) < TP_ROZPED_MM_S * dt / 1000.0f)
        return;
    z.dx = predkosc(x, dt);
    z.dy = predkosc(y, dt);
    if (z.dx != 0 || z.dy != 0)
        wyslij(&z);
}

void tpg_zmiana(struct touchpad *t, int palce, int64_t czas, void (*wyslij)(const struct k1_zdarzenie *))
{
    if (t->szczypie) {
        szczyp_wyslij(t, K1_ZD_SZCZYP_KONIEC, t->szczyp_skala, wyslij);
        t->gest = TPG_PION; /* a finger still on the pad does nothing more */
    }
    if (t->przewija && palce < t->palce) {
        rozped(t, czas, wyslij);
        t->bez_ruchu_do = czas + TP_PO_PRZEWIJANIU_MS;
    }
    if (palce > t->palce) {
        struct k1_zdarzenie z = nowe(K1_ZD_PALCE, 0, palce);
        wyslij(&z);
    }
    if (palce == 0)
        t->gest = 0;
    t->szczypie = 0;
    t->para.jest = 0;
    t->n_probek = 0;
}
