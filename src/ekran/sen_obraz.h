/* K1 ekran — is the picture back after sleep? (0.29.8, ADR 0109): pure rules of sen_ekran.c, no I/O (test_sen_obraz).
 *
 * After a sleep a graphics card may refuse the mode for a moment, or take it and never show a frame: the event of the page
 * flip is lost with the interrupt, and ekran, which waits for it, draws nothing more — behind the black frame it slept with.
 * So a display that was switched on counts as on only when a frame was shown; until then it is switched on again, from the
 * beginning, and after SEN_OBRAZ_MAKS_S ekran gives up: nadzorca starts a new one. */
#ifndef K1_SEN_OBRAZ_H
#define K1_SEN_OBRAZ_H

#define SEN_OBRAZ_KLATKA_S 3.0 /* no frame shown for this long: the card lost it */
#define SEN_OBRAZ_ODMOWA_S 0.5 /* the card refused the mode: again after this */
#define SEN_OBRAZ_MAKS_S 15.0
#define SEN_OBRAZ_PROBY 3      /* at least this many, however long the kernel held each of them */

struct sen_obraz {
    int czeka;    /* the display is wanted on and no frame was shown yet */
    int proby;    /* how many times it was switched on for that */
    double od;    /* since when it is wanted */
    double kiedy; /* the next try, unless a frame comes */
};

enum sen_obraz_co { SEN_OBRAZ_NIC, SEN_OBRAZ_WLACZ, SEN_OBRAZ_KONIEC };

void sen_obraz_chce(struct sen_obraz *o, double t); /* the display is wanted on: the first try now */
enum sen_obraz_co sen_obraz_krok(const struct sen_obraz *o, double t);
void sen_obraz_proba(struct sen_obraz *o, int przyjety, double t); /* it was switched on: did the card take the mode? */
int sen_obraz_klatka(struct sen_obraz *o); /* a frame was shown: which try brought it, 0: nobody waited for one */
int sen_obraz_ms(const struct sen_obraz *o, double t); /* how soon to look again, -1: no need */

#endif
