/* K1 Zegar — the parts of the window: the dial with the time of Poland (main.c) and the second clock (drugi.c). */
#ifndef ZEGAR_H
#define ZEGAR_H

#include <stdint.h>

#include "k1_aplikacja.h"

#define TAG "K1-ZEGAR"
#define FD_SKARBIEC 4 /* the row's KANAL_SKARBCA: the city of the second clock (K1_OB_MIASTO) */

extern struct k1_apl apl;

/* 0.20.5: the second clock — the time in a city the user chose (K1_MIASTA), under the dial, information only. */
void drugi_wczytaj(void);                                         /* its city from skarbiec, once at the start */
void drugi_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int64_t utc);
int drugi_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk); /* 1: redraw */
int drugi_klawisz(unsigned kod, int wartosc);                     /* 1: redraw */
int drugi_przewin(int32_t x, int32_t y, int32_t dy);              /* 1: redraw */
int drugi_zegar(void);  /* the ms until the choice is saved (-1: nothing waits); saves when it is time */
void drugi_zapisz(void); /* the window closes: a choice not saved yet is saved now */
void drugi_skarb(void);  /* skarbiec's answers to the saves: read and dropped */

#endif
