/* Host tests of the dropdown list (0.21.0 step 8, src/przybornik/k1_lista.c): the rows and the chosen one, the panel's
 * place (below the field, above it near the bottom), clicks (open, choose, a muted row, outside), the pointer, the
 * wheel at the ends and drawing at the edges of an image. ASan/UBSan build. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_lista.h"
#include "k1_test_host.h"

/* A list of n rows "r0"…; row k has the value 10 + k. */
static void lista(struct k1_lista *l, int32_t y, int n)
{
    char t[16];
    k1_lista_zacznij(l, "Skala", 40, y, 300);
    for (int k = 0; k < n; k++) {
        snprintf(t, sizeof t, "r%d", k);
        k1_lista_dodaj(l, t, 10 + k);
    }
}

/* The middle of row i of the open panel (window wys high). */
static int32_t y_wiersza(const struct k1_lista *l, int i, int32_t wys)
{
    int32_t py, ph;
    int widoczne;
    k1_lista_panel_miejsce(l, wys, &py, &ph, &widoczne);
    return py + K1_LISTA_MARG + (i - l->pierwsza) * K1_LISTA_WIERSZ + K1_LISTA_WIERSZ / 2 - 2;
}

static void t_wiersze(void)
{
    struct k1_lista l;
    lista(&l, 100, 5);
    EXPECT(l.n == 5 && l.wybrana == -1 && !l.otwarta && l.najechana == -1);
    k1_lista_wybierz(&l, 12);
    EXPECT(l.wybrana == 2);
    k1_lista_wybierz(&l, 99); /* a value no row has: none chosen */
    EXPECT(l.wybrana == -1);
    /* a full list: the row nobody sees, the list keeps K1_LISTA_MAKS */
    for (int k = 0; k < K1_LISTA_MAKS + 3; k++)
        EXPECT(k1_lista_dodaj(&l, "x", 0) != NULL);
    EXPECT(l.n == K1_LISTA_MAKS);
    /* a text longer than the row: cut, ended */
    k1_lista_wiersze(&l);
    k1_lista_dodaj(&l, "Automatycznie (125 %) — bardzo długi tekst, który się nie zmieści", 1);
    EXPECT(l.n == 1 && l.p[0].tekst[sizeof l.p[0].tekst - 1] == '\0');
    /* 0.22.0 step 5: the Beta branch's note (40 UTF-8 bytes + NUL) fits without cutting */
    {
        static const char beta_dop[] = "nowości wcześniej, mogą mieć błędy";
        struct k1_lista_poz *p = k1_lista_dodaj(&l, "Beta", 2);
        snprintf(p->dopisek, sizeof p->dopisek, "%s", beta_dop);
        EXPECT(strcmp(p->dopisek, beta_dop) == 0);
    }
}

static void t_miejsce(void)
{
    struct k1_lista l;
    int32_t py, ph;
    int widoczne;
    lista(&l, 100, 5);
    k1_lista_panel_miejsce(&l, 600, &py, &ph, &widoczne); /* room below: all rows under the field */
    EXPECT(widoczne == 5 && py == 100 + K1_LISTA_POLE_H + K1_LISTA_ODST && ph == 5 * K1_LISTA_WIERSZ + 2 * K1_LISTA_MARG);
    lista(&l, 520, 5); /* near the bottom: above the field, ending K1_LISTA_ODST over it */
    k1_lista_panel_miejsce(&l, 600, &py, &ph, &widoczne);
    EXPECT(widoczne == 5 && py + ph == 520 - K1_LISTA_ODST);
    lista(&l, 100, K1_LISTA_MAKS); /* more rows than room: as many as fit, inside the window */
    k1_lista_panel_miejsce(&l, 400, &py, &ph, &widoczne);
    EXPECT(widoczne > 0 && widoczne < K1_LISTA_MAKS && py + ph <= 400 - K1_LISTA_KRAWEDZ);
}

static void t_klik(void)
{
    struct k1_lista l;
    int w = -1;
    lista(&l, 100, 5);
    k1_lista_wybierz(&l, 10);
    EXPECT(k1_lista_klik(&l, 10, 10, 600, &w) == K1_LW_NIC); /* closed, not on the field: not the list's */
    EXPECT(k1_lista_klik(&l, 60, 110, 600, &w) == K1_LW_ZMIANA && l.otwarta);
    EXPECT(k1_lista_klik(&l, 60, y_wiersza(&l, 3, 600), 600, &w) == K1_LW_WYBRANA && w == 13 && l.wybrana == 3 &&
           !l.otwarta);
    /* a muted row: nothing chosen, the panel stays open */
    l.p[1].wyszarzona = 1;
    w = -1;
    k1_lista_klik(&l, 60, 110, 600, &w);
    EXPECT(k1_lista_klik(&l, 60, y_wiersza(&l, 1, 600), 600, &w) == K1_LW_ZMIANA && l.otwarta && w == -1 &&
           l.wybrana == 3);
    /* open, a click elsewhere: closed, nothing chosen, the click goes nowhere else */
    EXPECT(k1_lista_klik(&l, 500, 500, 600, &w) == K1_LW_ZMIANA && !l.otwarta && w == -1);
    /* the field again closes it */
    k1_lista_klik(&l, 60, 110, 600, &w);
    EXPECT(k1_lista_klik(&l, 60, 110, 600, &w) == K1_LW_ZMIANA && !l.otwarta);
    /* Esc */
    k1_lista_klik(&l, 60, 110, 600, &w);
    EXPECT(k1_lista_zamknij(&l) == K1_LW_ZMIANA && !l.otwarta && k1_lista_zamknij(&l) == K1_LW_NIC);
    /* an empty list does not open */
    k1_lista_wiersze(&l);
    EXPECT(k1_lista_klik(&l, 60, 110, 600, &w) == K1_LW_NIC && !l.otwarta);
}

static void t_najechanie(void)
{
    struct k1_lista l;
    int w;
    lista(&l, 100, 5);
    EXPECT(k1_lista_najechanie(&l, 60, 110, 600) == K1_LW_ZMIANA && l.najechane_pole);
    EXPECT(k1_lista_najechanie(&l, 60, 112, 600) == K1_LW_NIC); /* the same: no redraw */
    k1_lista_klik(&l, 60, 110, 600, &w);
    EXPECT(k1_lista_najechanie(&l, 60, y_wiersza(&l, 2, 600), 600) == K1_LW_ZMIANA && l.najechana == 2);
    EXPECT(k1_lista_najechanie(&l, -1, 0, 600) == K1_LW_ZMIANA && l.najechana == -1 && !l.najechane_pole);
    /* the rows came again, fewer: the row under the pointer no longer exists */
    k1_lista_najechanie(&l, 60, y_wiersza(&l, 4, 600), 600);
    EXPECT(l.najechana == 4);
    k1_lista_wiersze(&l);
    k1_lista_dodaj(&l, "a", 1);
    k1_lista_wybierz(&l, 1);
    EXPECT(l.najechana == -1 && l.otwarta && l.wybrana == 0);
}

static void t_przewijanie(void)
{
    struct k1_lista l;
    int32_t py, ph;
    int widoczne, w;
    lista(&l, 100, K1_LISTA_MAKS);
    k1_lista_wybierz(&l, 10 + 15);
    k1_lista_klik(&l, 60, 110, 400, &w);
    k1_lista_panel_miejsce(&l, 400, &py, &ph, &widoczne);
    /* opened: the chosen row is shown */
    EXPECT(l.pierwsza <= 15 && 15 < l.pierwsza + widoczne);
    /* the wheel outside the panel: not the list's */
    EXPECT(k1_lista_przewin(&l, 600, 600, 1, 400) == K1_LW_NIC);
    /* far down: stops at the last row; far up: at the first */
    EXPECT(k1_lista_przewin(&l, 60, py + 20, 100, 400) == K1_LW_ZMIANA && l.pierwsza == K1_LISTA_MAKS - widoczne);
    EXPECT(k1_lista_przewin(&l, 60, py + 20, -100, 400) == K1_LW_ZMIANA && l.pierwsza == 0);
    k1_lista_przewin(&l, 60, py + 20, 2, 400);
    EXPECT(l.pierwsza == 2);
    /* the row under the pointer follows the scroll; a click there chooses that row */
    EXPECT(k1_lista_klik(&l, 60, y_wiersza(&l, 3, 400), 400, &w) == K1_LW_WYBRANA && w == 13);
    /* closed: the wheel is not the list's */
    EXPECT(k1_lista_przewin(&l, 60, py + 20, 1, 400) == K1_LW_NIC);
}

static void t_rysowanie(void)
{
    struct k1_obraz o = { calloc(320 * 240, 4), 320, 240, 320 };
    struct k1_lista l;
    int i, w, rysowane = 0;
    EXPECT(o.px != NULL);
    if (o.px == NULL)
        return;
    for (int ciemny = 0; ciemny <= 1; ciemny++) {
        lista(&l, 60, K1_LISTA_MAKS); /* partly outside the image: clipped, no ASan error */
        l.x = 200;
        snprintf(l.p[1].dopisek, sizeof l.p[1].dopisek, "za duża dla ekranu");
        l.p[1].wyszarzona = 1;
        snprintf(l.p[0].dopisek, sizeof l.p[0].dopisek, "zalecana");
        k1_lista_wybierz(&l, 10);
        k1_lista_pole(&o, k1_motyw(ciemny), &l);
        k1_lista_klik(&l, 210, 70, 400, &w);
        k1_lista_najechanie(&l, 210, y_wiersza(&l, 2, 400), 400);
        k1_lista_pole(&o, k1_motyw(ciemny), &l);
        k1_lista_panel(&o, k1_motyw(ciemny), &l, 400);
        l.x = -150;
        l.y = 200;
        k1_lista_pole(&o, k1_motyw(ciemny), &l);
        k1_lista_panel(&o, k1_motyw(ciemny), &l, 240);
    }
    for (i = 0; i < 320 * 240; i++)
        rysowane += o.px[i] != 0;
    EXPECT(rysowane > 320 * 240 / 8);
    free(o.px);
}

int main(void)
{
    t_wiersze();
    t_miejsce();
    t_klik();
    t_najechanie();
    t_przewijanie();
    t_rysowanie();
    return K1_TEST_KONIEC("test_lista");
}
