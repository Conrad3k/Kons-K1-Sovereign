/* K1 gui — the notifications (0.32.0, ADR 0128; the owner's choice: sketch C, a pill that opens into a card): what its three
 * modules share.
 *   powiadomienia.c  the list (powiad_lista.c), what the user's switches let in, what a click does
 *   pigulki.c        on the screen: the pills at the top right, the card under the pointer (surface P_POWIADOMIENIA)
 *   dzwonek.c        the bell on the top bar and its popover with the list */
#ifndef K1_POWIADOMIENIA_H
#define K1_POWIADOMIENIA_H

#include "gui.h"
#include "powiad_lista.h"

extern struct powiad_lista powiadomienia;

/* What a notification says, in the language in force: of K1 from gui's own words, of a zone its checked text. */
struct powiad_slowa {
    enum k1_ikona ikona;
    unsigned kropka;            /* the session's colour, 0: none (K1 itself) */
    char skad[64];              /* "Kons K1", "Przeglądarka · Ogólna" */
    char czas[16];              /* "teraz", "14:32" */
    const char *tytul;
    char tresc[K1_POWIAD_TRESC + 64]; /* of the card */
    char druga[80];             /* K1's: the line under it ("": the body takes both lines) */
    char krotko[K1_POWIAD_TRESC + 1]; /* of the row on the list */
};
void powiad_slowa(const struct powiad *p, struct powiad_slowa *s);

void powiad_kliknij(int i); /* the user clicked it: its session, its program hears; it leaves the list */
void powiad_zamknij(int i); /* × */
void powiad_zamknij_wszystkie(void);
/* The line with the source and the time, its baseline at y, from x to `prawa`: a card's and a row's (pigulki.c). */
void powiad_naglowek(struct k1_obraz *o, const struct k1_motyw *m, const struct powiad_slowa *s, int32_t x, int32_t y,
                     int32_t prawa);
int powiad_cisza(void);     /* "Nie przeszkadzać" is on */
int powiad_wylaczone(void); /* no notifications at all (Ustawienia): no bell either */
void powiad_zmiana(void);   /* the list changed: the bell, its popover, the pills are drawn again */

/* pigulki.c */
int pigulki_pelne(void);    /* 1: the pointer is on them and there is no room for one more: it goes under the bell */
void pigulki_zmiana(void);  /* what shows changed: the surface is made, drawn again or given back */

#endif
