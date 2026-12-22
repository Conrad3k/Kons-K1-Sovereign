/* K1 gui — many icons selected on the desktop (0.21.5, #22). A click selects one icon, Ctrl+click adds it or takes it
 * away, and a frame drawn with the left button held from an empty place (the selection frame) selects every icon it
 * touches (with Ctrl: adds them to what was selected). Selected icons move together on the grid (pulpit.c — all or
 * none, rozm_przenies_grupe), their files go together onto Kosz or into a folder of Pulpit, and a right click on them
 * opens their own menu (kontekst.c: "Przenieś do Kosza", "Usuń z pulpitu"). The selection is przybornik's
 * k1_zaznaczenie, by the icons' keys (rozmieszczenie.h); "Jeszcze n" is never in a group. */
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "k1_log.h"
#include "k1_przeciaganie.h"
#include "k1_zaznaczenie.h"
#include "pulpit_wew.h"

static struct k1_zaznaczenie zazn, przed, nowe; /* now; before the frame (Ctrl: the frame adds to it); being counted */
static struct {
    int trwa, widac;        /* the left button held from an empty place; drawn (moved far enough) */
    int32_t x0, y0, x1, y1; /* where it started; the pointer */
} ramka;
static int do_kosza_pytanie; /* "Przenieść do Kosza?" waits for the answer about the selected files */

int zazn_jest(uint32_t klucz)
{
    return klucz != 0 && k1_zazn_jest(&zazn, klucz);
}

int zazn_ile(void)
{
    return zazn.n;
}

/* The selected icons on the desktop (never "Jeszcze n"), at most `maks`; how many. */
int zazn_klucze(uint32_t *klucze, int maks)
{
    int n = 0;
    for (int i = 0; i < zazn.n && n < maks; i++)
        if (zazn.id[i] != KLUCZ_WIECEJ && rozm_ikona(&rozm, zazn.id[i]) >= 0)
            klucze[n++] = zazn.id[i];
    return n;
}

/* The selected files of Pulpit (folders among them in `folderow`) and the selected icons of applications and zones. */
int zazn_plikow(int *folderow)
{
    int n = 0, f = 0, folder;
    for (int i = 0; i < zazn.n; i++)
        if (rozm_plik(zazn.id[i])) {
            plik_typ(zazn.id[i], &folder);
            n++;
            f += folder != 0;
        }
    if (folderow != NULL)
        *folderow = f;
    return n;
}

int zazn_aplikacji(void)
{
    int n = 0;
    for (int i = 0; i < zazn.n; i++)
        n += rozm_aplikacja(zazn.id[i]) != 0 || rozm_strefa(zazn.id[i]) != 0;
    return n;
}

static void uszkodz_zaznaczone(void)
{
    for (int i = 0; i < zazn.n; i++)
        pulpit_uszkodz_ikone(zazn.id[i]);
}

static void ustaw(const struct k1_zaznaczenie *z)
{
    if (z->n == zazn.n && memcmp(z->id, zazn.id, (size_t)z->n * sizeof z->id[0]) == 0)
        return;
    uszkodz_zaznaczone(); /* the ones leaving it and the ones coming in */
    zazn = *z;
    uszkodz_zaznaczone();
}

void zazn_jeden(uint32_t klucz)
{
    k1_zazn_jeden(&nowe, klucz);
    ustaw(&nowe);
}

void zazn_przelacz(uint32_t klucz)
{
    nowe = zazn;
    if (klucz == KLUCZ_WIECEJ || k1_zazn_jest(&nowe, KLUCZ_WIECEJ)) /* "Jeszcze n" alone, never in a group */
        k1_zazn_jeden(&nowe, klucz);
    else
        k1_zazn_przelacz(&nowe, klucz);
    ustaw(&nowe);
}

static int na_pulpicie(uint32_t klucz)
{
    return klucz == KLUCZ_WIECEJ ? pliki_ukryte() > 0 : rozm_ikona(&rozm, klucz) >= 0;
}

void zazn_przytnij(void) /* icons that went (a file deleted, an application removed) are not selected any more */
{
    k1_zazn_przytnij(&zazn, na_pulpicie);
}

/* ---- the selection frame ---- */

static struct prost prost_ramki(void)
{
    int32_t x = ramka.x0 < ramka.x1 ? ramka.x0 : ramka.x1, y = ramka.y0 < ramka.y1 ? ramka.y0 : ramka.y1;
    int32_t w = ramka.x0 < ramka.x1 ? ramka.x1 - ramka.x0 : ramka.x0 - ramka.x1;
    int32_t h = ramka.y0 < ramka.y1 ? ramka.y1 - ramka.y0 : ramka.y0 - ramka.y1;
    return (struct prost){ x, y, w + 1, h + 1 };
}

static void uszkodz_ramke(void)
{
    struct prost r = prost_ramki();
    pulpit_brud((struct prost){ r.x - 4, r.y - 4, r.w + 8, r.h + 8 });
}

void ramka_zacznij(int32_t x, int32_t y, int dodaj)
{
    ramka.trwa = 1, ramka.widac = 0;
    ramka.x0 = ramka.x1 = x, ramka.y0 = ramka.y1 = y;
    if (dodaj && !k1_zazn_jest(&zazn, KLUCZ_WIECEJ))
        przed = zazn;
    else
        k1_zazn_wyczysc(&przed);
    if (!dodaj) /* a click on an empty place: nothing selected */
        zazn_jeden(0);
}

int ramka_trwa(void)
{
    return ramka.trwa;
}

void ramka_ruch(int32_t x, int32_t y)
{
    struct prost r;
    if (!ramka.trwa)
        return;
    if (ramka.widac)
        uszkodz_ramke(); /* where it was */
    ramka.x1 = x, ramka.y1 = y;
    if (!ramka.widac && (x - ramka.x0) * (x - ramka.x0) + (y - ramka.y0) * (y - ramka.y0) <= 64)
        return;
    ramka.widac = 1;
    uszkodz_ramke();
    r = prost_ramki();
    nowe = przed;
    for (int i = 0; i < rozm.n_ikon; i++) { /* every icon whose cell the frame touches */
        struct prost c = komorka(rozm.ikony[i].kol, rozm.ikony[i].wiersz);
        if (c.x < r.x + r.w && r.x < c.x + c.w && c.y < r.y + r.h && r.y < c.y + c.h - 4 &&
            !k1_zazn_jest(&nowe, rozm.ikony[i].klucz))
            k1_zazn_przelacz(&nowe, rozm.ikony[i].klucz);
    }
    ustaw(&nowe);
}

void ramka_koniec(void)
{
    if (!ramka.trwa)
        return;
    if (ramka.widac) {
        uszkodz_ramke();
        k1_log(TAG, "pulpit: ramka zaznaczenia — zaznaczone ikony: %d", zazn.n);
    }
    ramka.trwa = ramka.widac = 0;
}

/* Drawn over the icons: a see-through cream (light theme) or night (dark) rectangle with a cream outline. */
void ramka_rysuj(struct k1_obraz *o, int32_t ox, int32_t oy)
{
    struct prost r = prost_ramki();
    int ciemny = k.ustawienia[K1_UST_MOTYW] != 0;
    if (!ramka.widac)
        return;
    k1_zaokraglony(o, (float)(r.x - ox), (float)(r.y - oy), (float)r.w, (float)r.h, 4,
                   ciemny ? k1_kolor(K1_NOC, 70) : k1_kolor(K1_KREM, 40));
    k1_obrys(o, (float)(r.x - ox), (float)(r.y - oy), (float)r.w, (float)r.h, 4, 1.25f,
             k1_kolor(K1_KREM, ciemny ? 140 : 200));
}

/* ---- what the selected icons do together ---- */

void zazn_do_kosza(void)
{
    int n = 0;
    for (int i = 0; i < zazn.n; i++)
        if (rozm_plik(zazn.id[i])) {
            plik_do_kosza(zazn.id[i]);
            n++;
        }
    k1_log(TAG, "pulpit: zaznaczone pliki do Kosza: %d", n);
}

/* "Usuń z pulpitu": the icons of applications and zones (their files and Kosz stay). The words for rozm_zmienione. */
void zazn_usun_z_pulpitu(char *co, size_t n)
{
    int ile = 0;
    for (int i = 0; i < zazn.n; i++)
        if (rozm_aplikacja(zazn.id[i]) || rozm_strefa(zazn.id[i])) {
            rozm_usun_ikone(&rozm, zazn.id[i]);
            ile++;
        }
    zazn_przytnij();
    /* k1: napis do logu */
    snprintf(co, n, "usunięto z pulpitu zaznaczone ikony: %d", ile);
}

static void do_kosza(int odpowiedz)
{
    if (do_kosza_pytanie && odpowiedz == K1_PO_TAK)
        zazn_do_kosza();
    do_kosza_pytanie = 0;
}

static void nic(int odpowiedz)
{
    (void)odpowiedz;
}

/* The selected files dropped on Kosz or on a folder of Pulpit (what the table of dragging said in `oc`). */
void zazn_upusc(int cel, uint32_t cel_klucz, const struct k1_prz_ocena *oc, int32_t x, int32_t y)
{
    struct k1_menu okno;
    uint32_t klucze[ROZM_IKON_MAKS];
    int n = 0;
    for (int i = 0; i < zazn.n; i++)
        if (rozm_plik(zazn.id[i]) && zazn.id[i] != cel_klucz)
            klucze[n++] = zazn.id[i];
    k1_log(TAG, "pulpit: zaznaczone pliki (%d) upuszczone na %s", n, cel == K1_PC_KOSZ ? "Kosz" : "folder");
    if (oc->dzialanie == K1_PD_KOSZ && !oc->pytaj) {
        zazn_do_kosza();
    } else if (oc->dzialanie == K1_PD_KOSZ) {
        do_kosza_pytanie = 1;
        k1_prz_okienko(&okno, oc);
        kontekst_okienko(&okno, "pytanie", x, y, do_kosza);
    } else if (oc->dzialanie == K1_PD_PRZENIES) {
        plik_przenies_grupe(klucze, n, cel_klucz, x, y);
    } else if (oc->dzialanie == K1_PD_ODMOWA) {
        k1_prz_okienko(&okno, oc);
        kontekst_okienko(&okno, "odmowa", x, y, nic);
    }
}
