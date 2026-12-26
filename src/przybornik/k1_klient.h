/* K1 przybornik — client side of the window protocol (ADR 0008), used by the shell and the apps.
 *
 * fd 3 is the channel to ekran (from the supervisor). A surface is a sealed memfd with two halves
 * (premultiplied ARGB, w×h each): the client draws into the half ekran is not showing, commits it
 * and waits for RAMKA before drawing again.
 *
 * The scale (ADR 0089, 0.21.0 step 3): ekran counts in screen px, a client that draws at a scale in interface px. The
 * client applies the scale that comes with WITAJ (K1_UST_SKALA_EKRANU just before it) and converts here, in both
 * directions: sizes, positions and rectangles of the messages, surfaces (their memory in screen px), the elements of
 * the screen's description. Only the roles that lay out at a scale do (an application, the shell, the password and
 * rescue screens — 0.21.0 step 5; a zone's window and the test client never: always 100 %). A surface is never larger
 * than the screen. */
#ifndef K1_KLIENT_H
#define K1_KLIENT_H

#include <stdint.h>

#include "k1_grafika.h"
#include "k1_komunikat.h"

#define K1_FD_EKRAN 3

struct k1_klient {
    int fd;
    int32_t szer_ekranu, wys_ekranu; /* interface px (the whole screen covered) */
    int32_t szer_px, wys_px;         /* screen px, as in WITAJ */
    int32_t hz_ekranu; /* 0.20.11: the screen's refresh (WITAJ e; 0 unknown) */
    int32_t okno_szer, okno_wys; /* 0.30.0: a zone's window — the size its session had, screen px (OKNO_SESJI; 0: none) */
    int rola, aplikacja;
    int ustawienia[K1_UST_MAKS + 1];
    const char *tag;
    struct {
        int32_t szer, wys, hz;
    } tryby[K1_TRYBY_MAKS + 1]; /* screen modes (Ustawienia only), 1..n_trybow */
    int n_trybow, zalecany; /* zalecany: the preferred mode (1..n_trybow, 0: unknown) */
    int32_t odswiezania[K1_ODSW_MAKS]; /* 0.25.12: the refresh rates of the resolution in force (Ustawienia only) */
    int n_odswiezan;
    int nowy_rozmiar;           /* WITAJ with a new screen size arrived (cleared by the client) */
    int nowa_skala;             /* 0.21.0 step 3: WITAJ with a new scale arrived — every surface again (cleared by the
                                 * client; nowy_rozmiar is set with it) */
};

struct k1_el_tab; /* k1_opis_klient.c (0.10.2 step 2): its elements for the screen's description, NULL: none */
struct k1_powierzchnia {
    uint32_t id;
    int32_t szer, wys;       /* interface px */
    int32_t szer_px, wys_px; /* screen px: its memory, the image to draw into */
    uint32_t *pamiec;
    int pokazywana;     /* half ekran shows (-1: none yet) */
    int czeka;          /* commit sent, waiting for RAMKA */
    int brudna;         /* needs redrawing */
    struct k1_obraz obraz; /* the half to draw into (valid after k1_pow_rysuj) */
    struct k1_el_tab *el;
};

/* Waits for WITAJ and the initial settings (≤ 10 s). Ends the program on failure. */
void k1_klient_start(struct k1_klient *k, const char *tag);
/* Creates surface `id` (1..K1_POW_MAKS). kind K1_POW_OKNO / K1_POW_PANEL, x/y for panels. */
void k1_pow_utworz(struct k1_klient *k, struct k1_powierzchnia *p, uint32_t id, int32_t szer, int32_t wys, int rodzaj,
                   int32_t x, int32_t y);
/* Image to draw into, or NULL while a commit is still pending (then the surface stays `brudna`). */
struct k1_obraz *k1_pow_rysuj(struct k1_powierzchnia *p);
void k1_pow_zatwierdz(struct k1_klient *k, struct k1_powierzchnia *p);
/* The same, telling ekran that only the rectangle (x, y, w, h) of the surface changed (0.7.5: the desktop
 * layer — a full-screen surface where an icon changes). The other half must be brought up to date by the
 * client before it is committed (k1_pow_rysuj gives it as it was two commits ago). */
void k1_pow_zatwierdz_obszar(struct k1_klient *k, struct k1_powierzchnia *p, int32_t x, int32_t y, int32_t w, int32_t h);
/* A window surface of a new size in place of the old one (0.10.5 step 4: the size ekran asked for in ROZMIAR): the same
 * number, ekran keeps its place and focus; the old memory is unmapped, the new one must be drawn and committed. */
void k1_pow_zamien(struct k1_klient *k, struct k1_powierzchnia *p, int32_t szer, int32_t wys);
/* Destroys the surface (USUN) and unmaps its memory. */
void k1_pow_usun(struct k1_klient *k, struct k1_powierzchnia *p);
/* Sends one message; ends the program if ekran went away. */
void k1_wyslij(struct k1_klient *k, struct k1_komunikat m);
/* Next validated message from ekran: 1 = message in *m, 0 = nothing more. RAMKA, USTAWIENIE, TRYB
 * and WITAJ are also handled internally (p->czeka, k->ustawienia, k->tryby, screen size), but still
 * returned. Ends the program when the
 * channel closes. `pow` (n) are the client's surfaces, for RAMKA. */
int k1_odbierz(struct k1_klient *k, struct k1_powierzchnia **pow, int n, struct k1_komunikat *m);
/* The same, and the descriptor of a message that carries one (0.11.0 step 5: SCHOWEK — the clipboard's text): *fd, else
 * -1; the caller closes it. */
int k1_odbierz_fd(struct k1_klient *k, struct k1_powierzchnia **pow, int n, struct k1_komunikat *m, int *fd);

#endif
