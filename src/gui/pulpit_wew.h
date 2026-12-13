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

#endif
