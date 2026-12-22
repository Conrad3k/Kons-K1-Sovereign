/* K1 Ustawienia — Aktualizacje: the update branch dropdown ("Gałąź aktualizacji"), the confirmation modal when choosing
 * Beta (D7), and the D3 explanation when running a Beta build while listening to Main (0.22.0 step 5, ADR 0090).
 * Drawn inside aktualizacje_siec.c on a disk with K1 installed; uses przybornik's k1_lista (as ekran.c) and the same
 * in-window modal look as Sklep's "Usunąć aplikację…?". Part of Ustawienia (ustawienia.h). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_lista.h"
#include "k1_log.h"
#include "k1_menu.h"
#include "k1_wydania.h"
#include "ustawienia.h"

#define PYT_W 420
#define PYT_H 196
#define PYT_LINIA 20
#define D3_LINIA 18
#define PRZ_H 36

static struct k1_lista lista;
static int pytanie;        /* 1: "Przełączyć na gałąź Beta?" modal open */
static int hover_pyt = -1; /* 0: Anuluj, 1: Przełącz na Betę */

struct zawijany {
    struct k1_obraz *o;
    int32_t x, y, w, krok;
    uint32_t kolor;
};

static void rysuj_linie(const char *t, int nr, void *k)
{
    const struct zawijany *z = k;
    k1_tekst(z->o, K1_CZ_MALA, z->x, z->y + nr * z->krok, t, z->kolor, z->w);
}

static void uklad(int d3, int32_t *linia_y, int32_t *etyk_y, int32_t *pole_y, int32_t *d3_y, int32_t *sam_y)
{
    if (d3) {
        *linia_y = 358;
        *etyk_y = 378;
        *pole_y = 386;
        *d3_y = 440;
        *sam_y = 482;
    } else {
        *linia_y = 372;
        *etyk_y = 394;
        *pole_y = 402;
        *d3_y = 0;
        *sam_y = 464;
    }
}

int32_t akt_galaz_sam_y(int d3)
{
    int32_t a, b, c, d, sam;
    uklad(d3, &a, &b, &c, &d, &sam);
    return sam;
}

static void przygotuj(int beta, int d3)
{
    int32_t a, b, pole_y, d, sam, szer = apl.szer - TRESC_X - 28;
    struct k1_lista_poz *p;
    uklad(d3, &a, &b, &pole_y, &d, &sam);
    if (lista.nazwa == NULL)
        k1_lista_zacznij(&lista, T("Gałąź aktualizacji"), TRESC_X, pole_y, szer);
    lista.x = TRESC_X;
    lista.y = pole_y;
    lista.szer = szer;
    k1_lista_wiersze(&lista);
    p = k1_lista_dodaj(&lista, T("Główna"), K1_GALAZ_GLOWNA);
    snprintf(p->dopisek, sizeof p->dopisek, T("zalecana"));
    p = k1_lista_dodaj(&lista, T("Beta"), K1_GALAZ_BETA);
    snprintf(p->dopisek, sizeof p->dopisek, T("nowości wcześniej, mogą mieć błędy"));
    k1_lista_wybierz(&lista, beta ? K1_GALAZ_BETA : K1_GALAZ_GLOWNA);
}

static void pytanie_ramka(int32_t *x, int32_t *y)
{
    *x = (apl.szer - PYT_W) / 2;
    *y = K1_OKNO_TYTUL + (apl.wys - K1_OKNO_TYTUL - PYT_H) / 2;
}

static void pytanie_przyciski(struct k1_przycisk p[2])
{
    int32_t x, y;
    pytanie_ramka(&x, &y);
    memset(p, 0, 2 * sizeof p[0]);
    p[1].etykieta = T("Przełącz na Betę");
    p[1].styl = K1_PRZ_GLOWNY;
    p[1].h = PRZ_H;
    p[1].w = k1_tekst_szer(K1_CZ_TEKST_MOCNA, p[1].etykieta) + 32;
    p[1].x = x + PYT_W - 20 - p[1].w;
    p[1].y = y + PYT_H - 52;
    p[0].etykieta = T("Anuluj");
    p[0].styl = K1_PRZ_ZWYKLY;
    p[0].h = PRZ_H;
    p[0].w = k1_tekst_szer(K1_CZ_TEKST_MOCNA, p[0].etykieta) + 32;
    p[0].x = p[1].x - 10 - p[0].w;
    p[0].y = p[1].y;
}

void akt_galaz_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int beta, int d3, const char *wersja)
{
    int32_t linia_y, etyk_y, pole_y, d3_y, sam_y, szer = apl.szer - TRESC_X - 28;
    uklad(d3, &linia_y, &etyk_y, &pole_y, &d3_y, &sam_y);
    przygotuj(beta, d3);
    k1_prostokat(o, TRESC_X, linia_y, szer, 1, k1_kolor(m->linia, 255));
    k1_tekst(o, K1_CZ_MALA, TRESC_X, etyk_y, T("Gałąź aktualizacji"), k1_kolor(m->tekst2, 255), 0);
    k1_lista_pole(o, m, &lista);
    if (d3) { /* D3 (ADR 0090 pkt 10): Beta build switched back to Main stays on its version until Main is newer */
        char t[160];
        struct zawijany z = { o, TRESC_X, d3_y, szer, D3_LINIA, k1_kolor(m->tekst2, 255) };
        snprintf(t, sizeof t, T("Zostajesz przy %s BETA. Następną wersję dostaniesz z gałęzi Głównej, gdy będzie nowsza."),
                 wersja && wersja[0] ? wersja : K1_WERSJA);
        k1_zawin(t, szer, K1_CZ_MALA, rysuj_linie, &z);
    }
}

void akt_galaz_nakladka(struct k1_obraz *o, const struct k1_motyw *m)
{
    if (lista.nazwa != NULL)
        k1_lista_panel(o, m, &lista, apl.wys);
    if (!pytanie)
        return;
    int32_t x, y;
    struct k1_przycisk p[2];
    struct zawijany z;
    pytanie_ramka(&x, &y);
    k1_zaokraglony(o, 1, K1_OKNO_TYTUL, (float)apl.szer - 2, (float)(apl.wys - K1_OKNO_TYTUL) - 1, 0,
                   k1_kolor(0x000000, 64));
    k1_cien(o, (float)x, (float)y, PYT_W, PYT_H, 12, 4, 16, 60);
    k1_zaokraglony(o, (float)x, (float)y, PYT_W, PYT_H, 12, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)x, (float)y, PYT_W, PYT_H, 12, 1, k1_kolor(m->linia, 255));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x + 20, y + 34, T("Przełączyć na gałąź Beta?"), k1_kolor(m->tekst, 255), PYT_W - 40);
    z = (struct zawijany){ o, x + 20, y + 64, PYT_W - 40, PYT_LINIA, k1_kolor(m->tekst2, 255) };
    k1_zawin(T("Nowe funkcje trafiają tu wcześniej, przed gałęzią Główną, ale mogą mieć błędy. Twoje dane zostają. "
             "W każdej chwili wrócisz na Główną w tym samym miejscu."),
             PYT_W - 40, K1_CZ_MALA, rysuj_linie, &z);
    pytanie_przyciski(p);
    k1_przycisk(o, m, &p[0], K1_CZ_TEKST_MOCNA, hover_pyt == 0, 1);
    k1_przycisk(o, m, &p[1], K1_CZ_TEKST_MOCNA, hover_pyt == 1, 1);
}

int akt_galaz_otwarte(void)
{
    return pytanie || lista.otwarta;
}

int akt_galaz_pytanie(void)
{
    return pytanie;
}

int akt_galaz_najechanie(int32_t x, int32_t y)
{
    if (pytanie) {
        struct k1_przycisk p[2];
        int h;
        pytanie_przyciski(p);
        h = x < 0 ? -1 : k1_przycisk_pod(p, 2, x, y);
        if (h == hover_pyt)
            return 0;
        hover_pyt = h;
        return 1;
    }
    if (lista.nazwa == NULL)
        return 0;
    return k1_lista_najechanie(&lista, x, y, apl.wys) != K1_LW_NIC;
}

int akt_galaz_klik(int32_t x, int32_t y, int beta, int *nowa)
{
    *nowa = -1;
    if (pytanie) {
        struct k1_przycisk p[2];
        int32_t rx, ry;
        int w;
        pytanie_ramka(&rx, &ry);
        pytanie_przyciski(p);
        w = k1_przycisk_pod(p, 2, x, y);
        if (w == 1) {
            pytanie = 0;
            hover_pyt = -1;
            *nowa = K1_GALAZ_BETA;
            return 1;
        }
        if (w == 0 || x < rx || x >= rx + PYT_W || y < ry || y >= ry + PYT_H) {
            pytanie = 0;
            hover_pyt = -1;
            k1_log(TAG, "aktualizacje: przełączenie na gałąź Beta anulowane");
        }
        return 1;
    }
    if (lista.nazwa == NULL)
        return 0;
    {
        int w = -1, przed = lista.otwarta;
        enum k1_lista_wynik r = k1_lista_klik(&lista, x, y, apl.wys, &w);
        if (r == K1_LW_NIC)
            return 0;
        if (!przed && lista.otwarta)
            k1_log(TAG, "lista „%s” otwarta", lista.nazwa);
        if (r == K1_LW_WYBRANA && w != (beta ? K1_GALAZ_BETA : K1_GALAZ_GLOWNA)) {
            if (w == K1_GALAZ_BETA) {
                pytanie = 1;
                hover_pyt = -1;
                k1_log(TAG, "aktualizacje: pytanie o przełączenie na gałąź Beta");
            } else {
                *nowa = K1_GALAZ_GLOWNA;
            }
        }
        return 1;
    }
}

int akt_galaz_zamknij(void)
{
    int z = 0;
    if (pytanie) {
        pytanie = 0;
        hover_pyt = -1;
        z = 1;
    }
    if (lista.nazwa != NULL && k1_lista_zamknij(&lista) != K1_LW_NIC)
        z = 1;
    return z;
}
