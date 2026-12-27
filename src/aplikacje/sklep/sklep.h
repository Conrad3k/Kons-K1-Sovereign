/* K1 Sklep — what the parts of the window share (main.c: the state from nadzorca, the pointer and the keys; widok.c: the
 * list of the applications, the clicks; karta.c: the card of the chosen one; pytania.c: the questions over the window). */
#ifndef K1_SKLEP_APL_H
#define K1_SKLEP_APL_H

#include "k1_aplikacja.h"
#include "k1_komunikat.h"
#include "k1_przewijane.h"
#include "k1_rysuj.h"
#include "k1_uslugi.h"

#define TAG "K1-SKLEP"
#define FD_NADZORCA 4

extern struct k1_apl apl;

/* What nadzorca said of each application from the Sklep (SKLEP_STAN) and of the catalog. */
struct sklep_stan {
    int znany;               /* a state came */
    int32_t stan, mib, d, blad;
};
extern struct sklep_stan stany[K1_STREFY_MAKS + 1];
/* The application's own versions (SKLEP_WERSJA, 0.25.0 — ADR 0094): installed, in the catalog for this K1; 0 — unknown. */
struct sklep_wersje {
    uint32_t zainstalowana, w_katalogu;
};
extern struct sklep_wersje wersje[K1_STREFY_MAKS + 1];
extern int32_t katalog, siec; /* K1_SKLEP_KAT_*; 1: K1 has a network */
extern int wybrana;           /* the tile whose details are shown: a zone, 0 — none (no application in the Sklep) */
enum { PYT_BRAK = 0, PYT_USUN, PYT_INSTALUJ };
extern int pytanie;           /* the question that is open: PYT_* */
extern int najechany;         /* the button or the tile under the pointer (widok_pod), -1 */

/* The layout (0.24.1, the owner 2026-12-19: "bardzo toporna" — a new look): on the left the title and the list of the
 * applications, on the right a card with the chosen one. Drawing and clicks take the same rectangles. */
#define LEWA_X 24
#define LISTA_Y (KARTA_Y + 68)
#define LISTA_W 220
#define ZRODLO_Y (apl.wys - 24 - 2 * LINIA)      /* 0.32.2: where the applications come from — three lines at the bottom */
#define STOPKA_Y (ZRODLO_Y - 28)                 /* the line about the catalog, above it */
#define LISTA_WYS (STOPKA_Y - 24 - LISTA_Y)      /* above both; more applications: it scrolls */
#define WIERSZ_H 60
#define WIERSZ_ODST 6
#define KARTA_X (LEWA_X + LISTA_W + 20)
#define KARTA_Y (K1_OKNO_TYTUL + 12)
#define KARTA_W (apl.szer - KARTA_X - 24)
#define KARTA_H (apl.wys - KARTA_Y - 20)
#define TX (KARTA_X + 24)  /* the card's text column */
#define TW (KARTA_W - 48)
#define AKCJA_Y (KARTA_Y + 96)
#define AKCJA_W 140
#define AKCJA_H 36
#define LINIA 20 /* the line of K1_CZ_MALA in wrapped text */

/* widok.c — the list, the clicks */
enum { W_KAFELEK = 0, W_ZAINSTALUJ = 100, W_OTWORZ, W_USUN, W_P_DANE, W_P_ANULUJ, W_P_TAK, W_P_OKNO, W_P_RODZAJ = 200 };
int widok_kafelki(int *nr);  /* the applications of the list in order (zones); how many */
void widok_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int widok_przewin(int32_t x, int32_t y, int32_t d); /* the wheel over the list: 1 — it moved */
int widok_pod(int32_t x, int32_t y); /* W_KAFELEK + i (the row i), W_* — or -1 */
void ikona(struct k1_obraz *o, int nr, int32_t x, int32_t y, int32_t r);
int32_t zawiniety(struct k1_obraz *o, enum k1_cz cz, int32_t x, int32_t y, int32_t w, const char *t, uint32_t kolor);
int32_t zawiniety_srodkiem(struct k1_obraz *o, int32_t x, int32_t y, int32_t w, const char *t, uint32_t kolor);

/* karta.c — the card of the chosen application (or of none) */
void karta_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
void pusta_karta(struct k1_obraz *o, const struct k1_motyw *m);

/* pytania.c — "Usunąć…?" and "Co ma otwierać…?" before an installation */
int pytanie_usun(void);     /* the value of `pytanie` that opens it */
int pytanie_instaluj(void); /* PYT_BRAK: the chosen application opens no files — nothing to ask */
int pytania_przyciski(struct k1_przycisk *p, int *rodzaj);
int pytania_pod(int32_t x, int32_t y);
/* The click on `co`: the question that got its yes (PYT_*, *dane: "Usuń też dane aplikacji"), else 0. */
int pytania_klik(int co, int *dane);
void pytania_rysuj(struct k1_obraz *o, const struct k1_motyw *m);

#endif
