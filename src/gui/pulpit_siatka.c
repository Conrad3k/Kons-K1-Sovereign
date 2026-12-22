/* K1 gui — the desktop layer's grid (split from pulpit.c in 0.21.5): its size, the cell of an icon and under the pointer,
 * the icons as elements of the screen's description and their positions in the log, for the tests. */
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "k1_log.h"
#include "pulpit_wew.h"
#include "powitanie.h"

int pulpit_kolumn(void)
{
    int n = (k.szer_ekranu - 2 * SIATKA_X) / KOM_W;
    return n < 1 ? 1 : (n > ROZM_KOMORKA_MAKS + 1 ? ROZM_KOMORKA_MAKS + 1 : n);
}

/* The cell of an icon ("Jeszcze n": the last free cell while some files do not fit); 0, or -1. */
int komorka_klucza(uint32_t klucz, int *kol, int *wiersz)
{
    int i = rozm_ikona(&rozm, klucz);
    if (klucz == KLUCZ_WIECEJ)
        return pliki_ukryte() > 0 ? rozm_ostatnia_wolna(&rozm, pulpit_kolumn(), pulpit_wierszy(), kol, wiersz) : -1;
    if (i < 0)
        return -1;
    *kol = rozm.ikony[i].kol;
    *wiersz = rozm.ikony[i].wiersz;
    return 0;
}

/* The cell under (x, y): 1 inside the grid, 0 outside it (left of it or above it: -1). */
int pulpit_komorka(int32_t x, int32_t y, int *kol, int *wiersz)
{
    *kol = x < SIATKA_X ? -1 : (x - SIATKA_X) / KOM_W;
    *wiersz = y < SIATKA_Y ? -1 : (y - SIATKA_Y) / KOM_H;
    return *kol >= 0 && *wiersz >= 0 && *kol < pulpit_kolumn() && *wiersz < pulpit_wierszy();
}

/* The icons as elements of the screen's description (0.10.2 step 2, ADR 0045): the names of the log below; sent now
 * (a commit of the desktop layer may be far away). Every drawing too: the description may have just been switched on. */
void pulpit_elementy(void)
{
    char nazwa[24];
    int i, kol, wiersz;
    if (!k1_opis_wlaczony() || powitanie_trwa()) /* 0.28.0: the welcome screen has its own (powitanie.c) */
        return;
    k1_el_od_nowa(&pulpit, "Pulpit");
    for (i = 0; i < rozm.n_ikon; i++) {
        struct prost c = komorka(rozm.ikony[i].kol, rozm.ikony[i].wiersz);
        uint32_t kl = rozm.ikony[i].klucz;
        /* k1: opis ekranu */
        snprintf(nazwa, sizeof nazwa, "plik %d", rozm_plik(kl));
        k1_el(K1_EL_IKONA, rozm_plik(kl) ? nazwa : ikona_nazwa(kl), c.x, c.y, KOM_W, KOM_H, 0);
    }
    if (komorka_klucza(KLUCZ_WIECEJ, &kol, &wiersz) == 0) {
        struct prost c = komorka(kol, wiersz);
        k1_el(K1_EL_IKONA, ikona_nazwa(KLUCZ_WIECEJ), c.x, c.y, KOM_W, KOM_H, 0);
    }
    k1_opis_wyslij(&k, &pulpit);
}

/* The positions of the icons on the screen (centres of the tiles), for the tests: applications and Kosz by name,
 * files by number ("plik 104") — a file's name never goes to the log. */
void pulpit_loguj(void)
{
    static char ostatni[1200 + 96]; /* "(siatka …, co …): " and the icons */
    char buf[1200], nazwa[24], linia[sizeof ostatni];
    size_t n = 0;
    int i, kol, wiersz;
    pulpit_elementy();
    for (i = 0; i < rozm.n_ikon && n < sizeof buf - 48; i++) {
        struct prost c = komorka(rozm.ikony[i].kol, rozm.ikony[i].wiersz);
        uint32_t kl = rozm.ikony[i].klucz;
        /* k1: opis ekranu */
        if (rozm_plik(kl))
            snprintf(nazwa, sizeof nazwa, "plik %d", rozm_plik(kl));
        n += (size_t)snprintf(buf + n, sizeof buf - n, "%s%s %d,%d", i ? "; " : "", rozm_plik(kl) ? nazwa : ikona_nazwa(kl),
                              c.x + KOM_W / 2, c.y + 8 + KAFEL / 2);
    }
    if (komorka_klucza(KLUCZ_WIECEJ, &kol, &wiersz) == 0 && n < sizeof buf - 48) { /* "Jeszcze 12" (L19) */
        struct prost c = komorka(kol, wiersz);
        n += (size_t)snprintf(buf + n, sizeof buf - n, "%s%s %d,%d", n ? "; " : "", ikona_nazwa(KLUCZ_WIECEJ), c.x + KOM_W / 2,
                              c.y + 8 + KAFEL / 2);
    }
    /* k1: napis do logu */
    snprintf(linia, sizeof linia, "(siatka %dx%d, co %d,%d): %s", pulpit_kolumn(), pulpit_wierszy(), KOM_W, KOM_H, n ? buf : "brak");
    if (strcmp(linia, ostatni) == 0)
        return; /* the same as last time (every change of the files sends a list: an import of 1000 files, 0.8.2) */
    memcpy(ostatni, linia, sizeof linia);
    k1_log(TAG, "ikony na pulpicie %s", linia);
}
