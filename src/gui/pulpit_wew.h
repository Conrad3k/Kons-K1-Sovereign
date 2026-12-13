/* K1 gui — the desktop layer's grid, shared by its parts (pulpit.c: drawing and the pointer; pulpit_siatka.c: the grid,
 * the screen's description and the log of the icons). */
#ifndef PULPIT_WEW_H
#define PULPIT_WEW_H

#include <stdint.h>

#define KOM_W 84
#define KOM_H 92
#define SIATKA_X 16
#define SIATKA_Y (K1_PASEK_GORNY + 16)
#define DOL 100          /* the bottom bar's strip: no icons there */
#define KAFEL 52

struct prost {
    int32_t x, y, w, h;
};

static inline struct prost komorka(int kol, int wiersz)
{
    return (struct prost){ SIATKA_X + kol * KOM_W, SIATKA_Y + wiersz * KOM_H, KOM_W, KOM_H };
}

int komorka_klucza(uint32_t klucz, int *kol, int *wiersz); /* the cell of an icon ("Jeszcze n" too); 0, or -1 */
void pulpit_elementy(void);                                /* the icons in the screen's description (ADR 0045) */
void pulpit_brud(struct prost r);                          /* pulpit.c: draw this part again */
void pulpit_uszkodz_ikone(uint32_t klucz);                 /* pulpit.c: draw this icon's cell again */

/* pulpit_zazn.c — many icons selected (0.21.5, #22) */
struct k1_obraz;
struct k1_prz_ocena;
int zazn_jest(uint32_t klucz);
int zazn_ile(void);
int zazn_klucze(uint32_t *klucze, int maks); /* the selected icons on the desktop, never "Jeszcze n" */
void zazn_jeden(uint32_t klucz);             /* a click: only this one (0: none) */
void zazn_przelacz(uint32_t klucz);          /* Ctrl+click */
void zazn_przytnij(void);                    /* icons that went are not selected */
void zazn_upusc(int cel, uint32_t cel_klucz, const struct k1_prz_ocena *oc, int32_t x, int32_t y);
void ramka_zacznij(int32_t x, int32_t y, int dodaj); /* the selection frame from an empty place (Ctrl: adds) */
int ramka_trwa(void);
void ramka_ruch(int32_t x, int32_t y);
void ramka_koniec(void);
void ramka_rysuj(struct k1_obraz *o, int32_t ox, int32_t oy);

#endif
