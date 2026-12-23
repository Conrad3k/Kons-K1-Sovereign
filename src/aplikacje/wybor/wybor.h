/* K1 Wybór pliku — the file picker (0.8.0 step 2, ADR 0030), a window of K1 itself (never in the Start menu):
 *   main.c   the window: the request, the standard folders, the path, the list, Otwórz / Anuluj, keys and mouse
 *   zapis.c  "Zapisz jako" of a program in a zone (0.28.5, ADR 0105): the field of the name, "Zastąpić?"
 *   dane.c   skarbiec (fd 4): the request (DOK_PROSBA), the list of names (no content), the answer (DOK_WYBRANO) */
#ifndef K1_WYBOR_H
#define K1_WYBOR_H

#include <stdint.h>

#include "k1_aplikacja.h"
#include "k1_dokument.h"

#define TAG "K1-WYBOR"
#define FD_SKARBIEC 4

/* Layout (window coordinates) */
#define SZER 700
#define WYS 470
#define BOK 176                         /* the standard folders on the left */
#define PROSBA_Y (K1_OKNO_TYTUL + 26)   /* baseline of "<application> asks for a file" */
#define NAV_Y (K1_OKNO_TYTUL + 52)
#define NAV_WIERSZ 34
#define LISTA_X (BOK + 16)
#define LISTA_W (SZER - LISTA_X - 16)
#define SCIEZKA_Y (K1_OKNO_TYTUL + 48)  /* the "up" button and the path */
#define WIERSZE_Y (K1_OKNO_TYTUL + 90)
#define WIERSZ 30
#define STOPKA 60                       /* the buttons at the bottom */
#define PRZYCISK_W 104
#define PRZYCISK_H 34

extern struct k1_apl apl;
extern struct k1_dok_wpis wpisy[K1_DOK_MAKS];
extern int n_wpisow, gotowe;
extern struct prosba {
    int jest, apl, typ, rodzina; /* who asks (K1_APL_*), for which type or family (0, 0: any) */
    int strefa;                  /* 0.28.5: a zone's program asks (apl 0) */
    int zapis;                   /* it saves a file: a folder and a name are picked (zapis.c) */
} prosba;
extern const char *blad; /* a message above the buttons (NULL: none) */

/* dane.c */
int dane_start(void);   /* fd 4, or -1 without skarbiec */
void dane_odbierz(void);
const struct k1_dok_wpis *wpis(uint32_t id);
void odpowiedz(uint32_t id); /* the user's choice (0: cancelled); the window closes when skarbiec takes it */

void miejsce(uint32_t folder, const char *nazwa, size_t dl, int zastap); /* …the place for a file to save */

/* zapis.c */
void zapis_nazwa(const char *nazwa);  /* the name the program wants, or of the file clicked */
uint32_t zapis_folder(void);          /* the folder the window opens in */
int zapis_mozna(void);                /* 1: the name is one of K1 */
void zapis_zapisz(uint32_t folder, int zastap);
int zapis_pyta(void);                 /* 1: "Zastąpić?" is shown */
void zapis_pytaj(int tak);
int zapis_klawisz(unsigned kod, unsigned mody); /* 1: a key of the field */
void zapis_wklej(const char *t, size_t n);
void zapis_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w);

/* main.c */
void po_liscie(void);   /* a new list: the folder shown and the selection kept when they still exist */
void po_prosbie(void);  /* the request came: a file to save opens the window in its folder */

#endif
