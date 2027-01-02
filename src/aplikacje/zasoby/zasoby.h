/* K1 Zasoby — what the parts of the window share (0.24.0, the owner's wish of 2026-12-18: a badge for each resource —
 * the processor, memory, network, graphics card and the battery — with only its percent, and the chosen one's details
 * in the panel beside them):
 *   main.c — the window, the data from nadzorca, the click;
 *   plakietki.c — the column of badges (one table, K1_PLAKIETKI);
 *   system.c — the processor and battery panels, the services; pamiec.c — the memory panel: who takes it;
 *   siec.c — the network panel; karta.c — the graphics cards' panels (0.10.10 step 2; two cards: 0.24.2);
 *   wykres.c — the chart, the headings, the percent;
 *   urzadzenia.c, modele.c — the devices' names in the panels' title rows (0.24.1). */
#ifndef K1_ZASOBY_H
#define K1_ZASOBY_H

#include <stddef.h>

#include "k1_aplikacja.h"
#include "k1_komunikat.h"
#include "k1_uslugi.h"

#define TAG "K1-ZASOBY"
#define PROBKI 60 /* one a second: the last minute */
#define MARG 24
#define WYKRES_H 76
#define GORA (K1_OKNO_TYTUL + 12)    /* the badges and the panel start here */
#define PLAK_W 208                   /* a badge */
#define PLAK_H 60
#define PLAK_ODSTEP 8
#define PANEL_X (MARG + PLAK_W + 20) /* the panel of the chosen badge */
#define PANEL_W 512
#define TYTUL_H 48 /* 0.24.1: the panel's title row (its name, the device) above its content */

extern struct k1_apl apl;
extern struct zasoby_strefa {
    int32_t zajmuje, pliki, znana; /* MiB: everything it takes; of it the page cache K1 takes back when it needs it */
    char nazwa[K1_STREFA_NAZWA_MAKS + 1]; /* the session's name from nadzorca (the user's text: never in the log) */
} strefy[K1_STREFY_MAKS + 1];

/* main.c: a changing place (the reference screenshots leave it out) */
void zmienna(int32_t x, int32_t y, int32_t w, int32_t h, const char *nazwa);

/* wykres.c */
void ramka_wykresu(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w, int32_t h);
void linia(struct k1_obraz *o, int32_t x, int32_t y, int32_t w, int32_t h, const int32_t *v, int n, int32_t maks,
           uint32_t kolor, int pole);
void brak(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t h, const char *t);
void wykres(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w, int32_t h, const int32_t *v,
            int n);
void naglowek(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, const char *nazwa, const char *liczba);
void wiersz_opisu(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, const char *nazwa, const char *wartosc);
void procent_tekst(char *buf, size_t n, int32_t promile);

/* system.c: ZASOBY_SYSTEM, ZASOBY_USLUGA, BATERIA_POMIAR, STREFA_PRZYDZIAL, STREFA_NAZWA */
void system_dane(const struct k1_komunikat *k);
int32_t procesor_promile(void);
void procesor_opis(char *buf, size_t n);
void rysuj_procesor(struct k1_obraz *o, const struct k1_motyw *m, int32_t y);
void rysuj_uslugi(struct k1_obraz *o, const struct k1_motyw *m, int32_t y);
int sesje_teraz(int *nr); /* the running zones nadzorca told us about: their numbers, how many */
extern struct pamiec_teraz {
    int32_t uzyta, calk;     /* MiB */
    int32_t promile[PROBKI]; /* the last minute; valid: the last `probek` */
    int probek;
} pamiec;
int32_t pamiec_promile(void);
void pamiec_opis(char *buf, size_t n);
void pamiec_model(char *buf, size_t n); /* 0.24.1: how much memory the computer has */
void rysuj_pamiec(struct k1_obraz *o, const struct k1_motyw *m, int32_t y); /* pamiec.c */
int bateria_jest(void);       /* a battery is in (its badge shows) */
int32_t bateria_promile(void); /* its charge */
void bateria_opis(char *buf, size_t n);
void bateria_model(char *buf, size_t n); /* 0.24.1: nothing yet (nadzorca sends no battery name) */
int32_t bateria_laptop_mw(void); /* the laptop's draw from the battery now, mW, or -1 (on mains: unknown) */
void rysuj_baterie(struct k1_obraz *o, const struct k1_motyw *m, int32_t y);
int32_t system_czas_pracy(void);

/* siec.c: ZASOBY_SIEC (0.24.0) */
void siec_dane(const struct k1_komunikat *k);
int32_t siec_promile(void);
void siec_opis(char *buf, size_t n);
void rysuj_siec(struct k1_obraz *o, const struct k1_motyw *m, int32_t y);

/* karta.c: ZASOBY_KARTA (with the laptop's power draw now, mW or -1); 0.24.2: ZASOBY_KARTY, ZASOBY_KARTA_INNA — the
 * first card (the zones') karta_*, the second druga_* */
void karta_dane(const struct k1_komunikat *k, int32_t laptop_mw);
void karta_sesja_dane(const struct k1_komunikat *k); /* 0.25.5: STREFA_KARTA — what a session draws with */
void karta_inna_dane(const struct k1_komunikat *k);
void karta_stan_dane(const struct k1_komunikat *k);
void karty_dane(const struct k1_komunikat *k);
int karty_ile(void);
int32_t karta_promile(void);
void karta_opis(char *buf, size_t n);
void karta_model(char *buf, size_t n);
void rysuj_karte(struct k1_obraz *o, const struct k1_motyw *m, int32_t y);
int druga_jest(void);
int32_t druga_promile(void);
void druga_opis(char *buf, size_t n);
void druga_model(char *buf, size_t n);
void rysuj_druga(struct k1_obraz *o, const struct k1_motyw *m, int32_t y);

/* urzadzenia.c (0.24.1): ZASOBY_SPRZET; the devices' names; the panel's title row */
void sprzet_dane(const struct k1_komunikat *k);
void siec_model(char *buf, size_t n);
void tytul_panelu(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, const char *nazwa, const char *model);

/* plakietki.c */
void rysuj_plakietki(struct k1_obraz *o, const struct k1_motyw *m, int wybrana, int najechana);
void rysuj_panel(struct k1_obraz *o, const struct k1_motyw *m, int wybrana);
int plakietka_pod(int32_t x, int32_t y); /* the badge under the point, -1 none */
int plakietka_widoczna(int nr);
const char *plakietka_nazwa(int nr);

#endif
