/* K1 gui — the welcome screen of a start from a K1 stick (0.28.0, #114, ADR 0101): what it shows. powitanie.c keeps the
 * state and answers the user; powitanie_rys.c lays it out and draws it (pure: the host picture podglad_powitania). */
#ifndef K1_POWITANIE_H
#define K1_POWITANIE_H

#include <stdint.h>

#include "k1_komunikat.h"
#include "k1_okno.h"

/* The card is where the Instalator's window comes (the same size, in the middle of the screen: ekran K1_POW_SRODEK). */
#define PW_KARTA_W 640
#define PW_KARTA_H 520
#define PW_CIEN 40 /* the shadow around it: the part of the screen a frame of the animation redraws */

/* PW_KROK_*: the language, the theme, the Instalator or this medium, the last words; the Instalator's window in place of
 * the card. */
enum { PW_KROK_JEZYK, PW_KROK_MOTYW, PW_KROK_SPOSOB, PW_KROK_KONIEC, PW_KROK_INSTALATOR };
enum { PW_INSTALUJ = 0, PW_BEZ_INSTALACJI = 1 }; /* the cards of PW_KROK_SPOSOB */
/* Under the pointer: a card 0/1, or a button */
enum { PW_NIC = -1, PW_DALEJ = 10, PW_WSTECZ = 11 };

struct pw_widok {
    int krok;
    int wybor[3]; /* the card chosen on each of the first three steps (0 / 1) */
    int hover;
    int nosnik;       /* K1_POWIT_*: a stick (the Instalator can copy it) or a disc */
    int trwale;       /* the medium keeps files and settings */
    int na_dysku;     /* 0.28.5 (ADR 0106): this computer has a K1 already — anew, or that one */
    float wejscie;    /* 0..1: the sign from the middle of the screen to the card, the card coming in */
    float tresc;      /* 0..1: the content of the step coming in */
    int kierunek;     /* from which side: 1 the right (forward), -1 the left (back), 0 in place */
    float zmiana;     /* 0..1: from the other theme to the chosen one */
    int poprzedni;    /* the step before (its dot shrinks) */
    const uint32_t *tapeta; /* the wallpaper in the cards of the theme: pw_podglad_rozmiar, opaque; NULL none */
};

/* Draws into `o`, the part of the layer whose top left is (ox, oy) on a screen of szer × wys (interface px). */
void pw_rysuj(struct k1_obraz *o, int32_t ox, int32_t oy, int32_t szer, int32_t wys, const struct pw_widok *w);
int pw_pod(int32_t szer, int32_t wys, const struct pw_widok *w, int32_t x, int32_t y); /* PW_NIC, a card, a button */
/* [0] the main button (accent), [1] back; a missing one has the width 0. On the screen. */
void pw_przyciski(int32_t szer, int32_t wys, const struct pw_widok *w, struct k1_przycisk p[2]);
int pw_dostepna(const struct pw_widok *w, int karta); /* a disc has no system to copy: no Instalator */
void pw_karta(int32_t szer, int32_t wys, int i, int32_t *x, int32_t *y, int32_t *w, int32_t *h);
void pw_podglad_rozmiar(uint32_t *w, uint32_t *h);
uint32_t *pw_podglad_tapety(int wariant); /* wallpaper WARIANT in that size (malloc), NULL no memory */ /* the wallpaper's picture in a card of the theme, screen px */

/* powitanie.c */
int powitanie_trwa(void);      /* the welcome screen shows: no bars, no icons, no other window of gui */
void powitanie_start(void);    /* before the panels: what nadzorca says of the medium K1 started from */
void powitanie_ukryj_panele(void); /* after the panels were made: only the desktop layer shows */
void powitanie_rysuj(struct k1_obraz *o, int32_t ox, int32_t oy);
void powitanie_wskaznik(const struct k1_komunikat *m);
void powitanie_klawisz(const struct k1_komunikat *m);
void powitanie_ustawienie(int klucz); /* ekran: a setting is in force */
void powitanie_okno(int stan);        /* the Instalator's window: K1_OKNO_* */
void powitanie_okresowe(double t);    /* every loop: the animation */
int powitanie_czas_ms(double t);      /* when it wants the next loop, -1: no matter */

#endif
