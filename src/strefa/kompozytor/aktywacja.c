/* K1 kompozytor — a program asks to show one of its windows (0.28.5; kompozytor.h): xdg_activation_v1 and
 * xdg_activation_token_v1. The zone shows one window on its whole display, so with two documents open LibreOffice's menu
 * "Okno", or a double click in Pliki on the document that lies under the other, changes nothing unless the compositor
 * raises that window. GTK takes a token first and waits for it, then says "activate" with the token and the surface.
 * A token is a number given a moment ago; one we did not give is ignored. It all stays inside the zone: a window comes
 * above the other windows of the same display — never K1's window of the zone, whose place only the user and K1 change. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kompozytor.h"

#define ZETON_DONE 0 /* xdg_activation_token_v1.done */
#define PRZEDROSTEK "k1-"
#define WAZNYCH 16u /* the newest tokens that count */

static uint32_t wydane; /* the number of the last token given */

static void nic(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k, (void)o, (void)a;
}

static void nowy(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)obiekt_nowy(k, a[0].u, IF_ZETON, o->wersja);
}

static void gotowy(struct klient *k, struct obiekt *o, union arg *a)
{
    char b[24];
    (void)k, (void)a;
    snprintf(b, sizeof b, PRZEDROSTEK "%u", ++wydane);
    zdarzenie(o, ZETON_DONE, "s", b);
}

static int nasz(const char *s)
{
    size_t n = strlen(PRZEDROSTEK);
    char *koniec;
    unsigned long nr;
    if (strncmp(s, PRZEDROSTEK, n) != 0 || s[n] < '0' || s[n] > '9')
        return 0;
    nr = strtoul(s + n, &koniec, 10);
    return *koniec == '\0' && nr <= wydane && wydane - (uint32_t)nr < WAZNYCH && nr > 0;
}

static void pokaz(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)o;
    if (obiekt_typu(k, a[1].o, IF_SURFACE, 0) != NULL && nasz(a[0].s) && xdg_na_wierzch(a[1].o->dane))
        kloguj("okno na wierzch na prośbę programu");
}

static const struct zadanie z_a[] = { { "destroy", "", nic, 1 }, { "get_activation_token", "n", nowy, 0 },
                                      { "activate", "so", pokaz, 0 } };
static const struct zadanie z_z[] = { { "set_serial", "uo", nic, 0 }, { "set_app_id", "s", nic, 0 },
                                      { "set_surface", "o", nic, 0 }, { "commit", "", gotowy, 0 },
                                      { "destroy", "", nic, 1 } };
const struct obsluga ob_aktywacja = OBSLUGA(z_a, NULL, NULL);
const struct obsluga ob_zeton = OBSLUGA(z_z, NULL, NULL);
