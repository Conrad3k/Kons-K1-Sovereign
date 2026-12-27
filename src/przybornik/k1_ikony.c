/* K1 przybornik — the icons (K1_IK_*): strokes on a 24×24 grid, drawn with the signed distances of k1_rysuj.c.
 * Split from k1_rysuj.c before the speaker's levels (0.12.0 step 1: the file was at 560 lines). */
#include "k1_rysuj.h"
#include "k1_rysuj_wew.h"

#include <math.h>
#include <stddef.h>

enum { P_KRESKA = 1, P_OKRAG, P_PROST, P_KOLO, P_LUK, P_ZNAK };
struct prym {
    int typ;
    float a, b, c, d, e; /* kreska: x0 y0 x1 y1; okrag/kolo: cx cy r; prost: x y w h r; luk: cx cy r od do (deg);
                          * znak: a = its number in znaki[] */
};

static const struct prym ik_zegar[] = { { P_OKRAG, 12, 12, 8.5f, 0, 0 }, { P_KRESKA, 12, 12, 12, 7.5f, 0 },
                                        { P_KRESKA, 12, 12, 15, 13.5f, 0 } };
static const struct prym ik_notatki[] = { { P_PROST, 5, 3, 14, 18, 2.5f }, { P_KRESKA, 8.5f, 8, 15.5f, 8, 0 },
                                          { P_KRESKA, 8.5f, 12, 15.5f, 12, 0 }, { P_KRESKA, 8.5f, 16, 12.5f, 16, 0 } };
static const struct prym ik_ustawienia[] = {
    { P_KRESKA, 4, 7, 20, 7, 0 },   { P_KRESKA, 4, 17, 20, 17, 0 }, { P_KOLO, 9, 7, 2.6f, 0, 0 },
    { P_KOLO, 15, 17, 2.6f, 0, 0 },
};
static const struct prym ik_glosnik[] = {
    { P_KRESKA, 4, 9.5f, 7.5f, 9.5f, 0 }, { P_KRESKA, 7.5f, 9.5f, 12, 5.5f, 0 }, { P_KRESKA, 12, 5.5f, 12, 18.5f, 0 },
    { P_KRESKA, 12, 18.5f, 7.5f, 14.5f, 0 }, { P_KRESKA, 7.5f, 14.5f, 4, 14.5f, 0 }, { P_KRESKA, 4, 14.5f, 4, 9.5f, 0 },
    { P_LUK, 12, 12, 4, 50, 130 },        { P_LUK, 12, 12, 7.5f, 45, 135 },
};
/* 0.12.0 step 1: the speaker's levels — its body (the six strokes above), one wave or a × */
#define GLOSNIK                                                                                                     \
    { P_KRESKA, 4, 9.5f, 7.5f, 9.5f, 0 }, { P_KRESKA, 7.5f, 9.5f, 12, 5.5f, 0 }, { P_KRESKA, 12, 5.5f, 12, 18.5f, 0 }, \
        { P_KRESKA, 12, 18.5f, 7.5f, 14.5f, 0 }, { P_KRESKA, 7.5f, 14.5f, 4, 14.5f, 0 }, { P_KRESKA, 4, 14.5f, 4, 9.5f, 0 }
static const struct prym ik_glosnik_cicho[] = { GLOSNIK, { P_LUK, 12, 12, 4, 50, 130 } };
static const struct prym ik_glosnik_wyciszony[] = { GLOSNIK, { P_KRESKA, 15.5f, 9.5f, 20.5f, 14.5f, 0 },
                                                    { P_KRESKA, 20.5f, 9.5f, 15.5f, 14.5f, 0 } };
static const struct prym ik_zasilanie[] = { { P_LUK, 12, 13, 7, 40, 320 }, { P_KRESKA, 12, 4, 12, 11, 0 } };
static const struct prym ik_restart[] = { { P_LUK, 12, 12, 7.5f, 60, 330 },
                                          { P_KRESKA, 18.5f, 5, 18.5f, 8.6f, 0 },
                                          { P_KRESKA, 18.5f, 8.6f, 14.9f, 8.6f, 0 } };
static const struct prym ik_sen[] = { { P_LUK, 12, 12, 8, 95, 355 }, { P_LUK, 15.64f, 8.36f, 6.15f, 135, 315 } };
static const struct prym ik_zamknij[] = { { P_KRESKA, 7.5f, 7.5f, 16.5f, 16.5f, 0 }, { P_KRESKA, 16.5f, 7.5f, 7.5f, 16.5f, 0 } };
static const struct prym ik_minimalizuj[] = { { P_KRESKA, 7.5f, 12, 16.5f, 12, 0 } };
/* 0.10.5 step 4 (D8): maximize — a square; restore — two squares, the back one only where the front does not cover it */
static const struct prym ik_maksymalizuj[] = { { P_PROST, 6.5f, 6.5f, 11, 11, 2 } };
static const struct prym ik_przywroc[] = { { P_PROST, 5, 9, 10, 10, 2 }, { P_KRESKA, 9, 9, 9, 7, 0 },
                                          { P_KRESKA, 10.5f, 5.5f, 17, 5.5f, 0 }, { P_KRESKA, 18.5f, 7, 18.5f, 13.5f, 0 },
                                          { P_KRESKA, 18.5f, 15, 15, 15, 0 } };
/* 0.10.9 step 6 (D7): the mark of fast graphics — a chip with its pins */
static const struct prym ik_karta[] = {
    { P_PROST, 6.5f, 6.5f, 11, 11, 2 },     { P_PROST, 9.5f, 9.5f, 5, 5, 1 },       { P_KRESKA, 9.5f, 3.5f, 9.5f, 6.5f, 0 },
    { P_KRESKA, 14.5f, 3.5f, 14.5f, 6.5f, 0 }, { P_KRESKA, 9.5f, 17.5f, 9.5f, 20.5f, 0 }, { P_KRESKA, 14.5f, 17.5f, 14.5f, 20.5f, 0 },
    { P_KRESKA, 3.5f, 9.5f, 6.5f, 9.5f, 0 },  { P_KRESKA, 3.5f, 14.5f, 6.5f, 14.5f, 0 }, { P_KRESKA, 17.5f, 9.5f, 20.5f, 9.5f, 0 },
    { P_KRESKA, 17.5f, 14.5f, 20.5f, 14.5f, 0 },
};
/* 0.23.0: the Sklep — a shop front: an awning with three scallops, the walls and a door (the bag of 0.14.0 looked like
 * the lock) */
static const struct prym ik_sklep[] = {
    { P_KRESKA, 5, 4.5f, 19, 4.5f, 0 },        { P_KRESKA, 5, 4.5f, 3.5f, 9, 0 },        { P_KRESKA, 19, 4.5f, 20.5f, 9, 0 },
    { P_LUK, 6.33f, 9, 2.83f, 90, 270 },       { P_LUK, 12, 9, 2.83f, 90, 270 },         { P_LUK, 17.67f, 9, 2.83f, 90, 270 },
    { P_KRESKA, 9.17f, 9, 9.67f, 4.5f, 0 },    { P_KRESKA, 14.83f, 9, 14.33f, 4.5f, 0 }, { P_KRESKA, 5, 13.5f, 5, 19.5f, 0 },
    { P_KRESKA, 19, 13.5f, 19, 19.5f, 0 },     { P_KRESKA, 5, 19.5f, 19, 19.5f, 0 },     { P_KRESKA, 10, 19.5f, 10, 15, 0 },
    { P_KRESKA, 14, 19.5f, 14, 15, 0 },        { P_KRESKA, 10, 15, 14, 15, 0 },
};
/* 0.23.0: the screen's brightness — a sun: a circle and eight rays */
static const struct prym ik_jasnosc[] = {
    { P_OKRAG, 12, 12, 3.8f, 0, 0 },          { P_KRESKA, 12, 3.5f, 12, 5.5f, 0 },      { P_KRESKA, 12, 18.5f, 12, 20.5f, 0 },
    { P_KRESKA, 3.5f, 12, 5.5f, 12, 0 },      { P_KRESKA, 18.5f, 12, 20.5f, 12, 0 },    { P_KRESKA, 6, 6, 7.4f, 7.4f, 0 },
    { P_KRESKA, 18, 6, 16.6f, 7.4f, 0 },      { P_KRESKA, 6, 18, 7.4f, 16.6f, 0 },      { P_KRESKA, 18, 18, 16.6f, 16.6f, 0 },
};
static const struct prym ik_klodka[] = { { P_PROST, 5.5f, 10.5f, 13, 10, 2.5f }, { P_LUK, 12, 10.5f, 4, -90, 90 },
                                         { P_KRESKA, 8, 10.5f, 8, 9, 0 }, { P_KRESKA, 16, 10.5f, 16, 9, 0 } };
static const struct prym ik_info[] = { { P_OKRAG, 12, 12, 8.5f, 0, 0 }, { P_KOLO, 12, 8, 1.2f, 0, 0 },
                                       { P_KRESKA, 12, 11, 12, 16.5f, 0 } };
static const struct prym ik_mysz[] = { { P_PROST, 6.5f, 3.5f, 11, 17, 5.5f }, { P_KRESKA, 12, 7, 12, 10, 0 } };
static const struct prym ik_wyglad[] = { { P_PROST, 3.5f, 5, 17, 14, 2.5f }, { P_KRESKA, 6.5f, 16, 10.5f, 11, 0 },
                                        { P_KRESKA, 10.5f, 11, 13, 14, 0 }, { P_KRESKA, 13, 14, 15, 12, 0 },
                                        { P_KRESKA, 15, 12, 17.5f, 16, 0 }, { P_KOLO, 15.5f, 8.5f, 1.3f, 0, 0 } };

/* activity: a frame with a pulse line */
static const struct prym ik_zasoby[] = { { P_PROST, 3.5f, 4.5f, 17, 15, 2.5f }, { P_KRESKA, 6.5f, 13, 9.5f, 13, 0 },
                                        { P_KRESKA, 9.5f, 13, 11.5f, 8.5f, 0 }, { P_KRESKA, 11.5f, 8.5f, 13.5f, 15.5f, 0 },
                                        { P_KRESKA, 13.5f, 15.5f, 15, 12, 0 },  { P_KRESKA, 15, 12, 17.5f, 12, 0 } };
/* display: a monitor on a stand */
static const struct prym ik_ekran[] = { { P_PROST, 3.5f, 4.5f, 17, 12, 2 }, { P_KRESKA, 12, 16.5f, 12, 19.5f, 0 },
                                       { P_KRESKA, 8, 19.5f, 16, 19.5f, 0 } };

/* battery: a body with a terminal and a half fill (0.5.5, Ustawienia → Bateria) */
static const struct prym ik_bateria[] = { { P_PROST, 3.5f, 7.5f, 15, 9, 2 }, { P_KRESKA, 20.5f, 10.5f, 20.5f, 13.5f, 0 },
                                         { P_KRESKA, 6.5f, 12, 11.5f, 12, 0 } };

/* disk: a drive body, its line and the activity light (Instalator) */
static const struct prym ik_dysk[] = { { P_PROST, 3.5f, 5.5f, 17, 13, 2.5f }, { P_KRESKA, 3.5f, 13.5f, 20.5f, 13.5f, 0 },
                                       { P_KOLO, 16.5f, 16, 1.2f, 0, 0 } };

/* 0.9.0 step 7 (D1: sketch C): a network plug (RJ45) — its body, four contacts, the latch, the cable (not without one);
 * Wi-Fi: three arcs over a dot (the list of cards in Ustawienia → Sieć) */
#define WTYCZKA                                                                                                     \
    { P_PROST, 5, 6, 14, 11, 2 }, { P_KRESKA, 8.5f, 9.5f, 8.5f, 11.5f, 0 }, { P_KRESKA, 11, 9.5f, 11, 11.5f, 0 },  \
        { P_KRESKA, 13.5f, 9.5f, 13.5f, 11.5f, 0 }, { P_KRESKA, 16, 9.5f, 16, 11.5f, 0 }, { P_PROST, 9.5f, 17, 5, 2.5f, 0.6f }
static const struct prym ik_siec[] = { WTYCZKA, { P_KRESKA, 12, 19.5f, 12, 22.5f, 0 } };
static const struct prym ik_siec_bez[] = { WTYCZKA };
static const struct prym ik_wifi[] = { { P_LUK, 12, 19, 4.5f, -45, 45 }, { P_LUK, 12, 19, 9, -45, 45 },
                                       { P_LUK, 12, 19, 13.5f, -45, 45 }, { P_KOLO, 12, 19, 1.3f, 0, 0 } };

/* 0.10.5 step 1 (D1: icon B, the arrow turned down — the owner 2026-11-17): an arrow down in a circle — a version to get */
static const struct prym ik_aktualizacje[] = { { P_OKRAG, 12, 12, 8.5f, 0, 0 }, { P_KRESKA, 12, 7.5f, 12, 16.5f, 0 },
                                               { P_KRESKA, 8.5f, 13, 12, 16.5f, 0 }, { P_KRESKA, 12, 16.5f, 15.5f, 13, 0 } };

static const struct prym ik_kalkulator[] = {
    { P_PROST, 5.5f, 3, 13, 18, 2.5f }, { P_KRESKA, 8.5f, 7.5f, 15.5f, 7.5f, 0 }, { P_KOLO, 9, 12, 1.2f, 0, 0 },
    { P_KOLO, 12, 12, 1.2f, 0, 0 },     { P_KOLO, 15, 12, 1.2f, 0, 0 },          { P_KOLO, 9, 15.5f, 1.2f, 0, 0 },
    { P_KOLO, 12, 15.5f, 1.2f, 0, 0 },  { P_KOLO, 15, 15.5f, 1.2f, 0, 0 },       { P_KRESKA, 9, 18.5f, 15, 18.5f, 0 },
};
/* 0.8.0 Pliki: a folder (body and tab), a page with a folded corner, a picture (as Wygląd), Kosz (empty: two
 * ribs; full: a crumpled sheet inside), a note, a camera, a download into a tray, an arrow up */
static const struct prym ik_folder[] = { { P_PROST, 3.5f, 7.5f, 17, 11.5f, 2 }, { P_KRESKA, 4.5f, 7.5f, 6.5f, 5, 0 },
                                         { P_KRESKA, 6.5f, 5, 10, 5, 0 }, { P_KRESKA, 10, 5, 11.5f, 7.5f, 0 } };
#define KARTKA                                                                                                      \
    { P_KRESKA, 6, 3.5f, 13.5f, 3.5f, 0 }, { P_KRESKA, 13.5f, 3.5f, 18.5f, 8.5f, 0 },                              \
        { P_KRESKA, 18.5f, 8.5f, 18.5f, 20.5f, 0 }, { P_KRESKA, 18.5f, 20.5f, 6, 20.5f, 0 },                       \
        { P_KRESKA, 6, 20.5f, 6, 3.5f, 0 }, { P_KRESKA, 13.5f, 3.5f, 13.5f, 8.5f, 0 }, { P_KRESKA, 13.5f, 8.5f, 18.5f, 8.5f, 0 }
static const struct prym ik_plik[] = { KARTKA };
/* 0.28.5 (ADR 0104): a document (the page with text), a sheet (with a table), a presentation, an archive */
static const struct prym ik_dokument[] = { KARTKA, { P_KRESKA, 9, 11.5f, 15.5f, 11.5f, 0 }, { P_KRESKA, 9, 14.5f, 15.5f, 14.5f, 0 },
                                           { P_KRESKA, 9, 17.5f, 13, 17.5f, 0 } };
static const struct prym ik_arkusz[] = { KARTKA, { P_PROST, 9, 11.5f, 6.5f, 6, 0.6f }, { P_KRESKA, 9, 14.5f, 15.5f, 14.5f, 0 },
                                         { P_KRESKA, 12.25f, 11.5f, 12.25f, 17.5f, 0 } };
static const struct prym ik_prezentacja[] = { { P_PROST, 3.5f, 4.5f, 17, 11.5f, 2 }, { P_KRESKA, 12, 16, 12, 18, 0 },
                                              { P_KRESKA, 12, 18, 8.5f, 20.5f, 0 }, { P_KRESKA, 12, 18, 15.5f, 20.5f, 0 },
                                              { P_KRESKA, 8, 12.5f, 8, 10.5f, 0 }, { P_KRESKA, 12, 12.5f, 12, 8, 0 },
                                              { P_KRESKA, 16, 12.5f, 16, 9.5f, 0 } };
static const struct prym ik_rysunek[] = { KARTKA, { P_OKRAG, 10.4f, 12.4f, 2.2f, 0, 0 }, { P_KRESKA, 13.8f, 12.5f, 16.3f, 17.6f, 0 },
                                          { P_KRESKA, 16.3f, 17.6f, 11.3f, 17.6f, 0 }, { P_KRESKA, 11.3f, 17.6f, 13.8f, 12.5f, 0 } };
static const struct prym ik_archiwum[] = { { P_PROST, 3.5f, 4.5f, 17, 4.5f, 1.2f }, { P_KRESKA, 5, 9, 5, 19.5f, 0 },
                                           { P_KRESKA, 5, 19.5f, 19, 19.5f, 0 }, { P_KRESKA, 19, 19.5f, 19, 9, 0 },
                                           { P_KRESKA, 10, 12.5f, 14, 12.5f, 0 } };
static const struct prym ik_kosz[] = { { P_KRESKA, 4.5f, 6.5f, 19.5f, 6.5f, 0 }, { P_KRESKA, 9.5f, 6.5f, 10, 4, 0 },
                                       { P_KRESKA, 10, 4, 14, 4, 0 },          { P_KRESKA, 14, 4, 14.5f, 6.5f, 0 },
                                       { P_KRESKA, 6.5f, 6.5f, 7.5f, 19.5f, 0 }, { P_KRESKA, 7.5f, 19.5f, 16.5f, 19.5f, 0 },
                                       { P_KRESKA, 16.5f, 19.5f, 17.5f, 6.5f, 0 }, { P_KRESKA, 10.5f, 10, 10.5f, 16, 0 },
                                       { P_KRESKA, 13.5f, 10, 13.5f, 16, 0 } };
static const struct prym ik_kosz_pelny[] = { { P_KRESKA, 4.5f, 6.5f, 19.5f, 6.5f, 0 }, { P_KRESKA, 9.5f, 6.5f, 10, 4, 0 },
                                             { P_KRESKA, 10, 4, 14, 4, 0 },          { P_KRESKA, 14, 4, 14.5f, 6.5f, 0 },
                                             { P_KRESKA, 6.5f, 6.5f, 7.5f, 19.5f, 0 }, { P_KRESKA, 7.5f, 19.5f, 16.5f, 19.5f, 0 },
                                             { P_KRESKA, 16.5f, 19.5f, 17.5f, 6.5f, 0 }, { P_KOLO, 12, 13, 3.2f, 0, 0 } };
static const struct prym ik_muzyka[] = { { P_KOLO, 8, 17, 2.4f, 0, 0 },          { P_KOLO, 15.5f, 15, 2.4f, 0, 0 },
                                         { P_KRESKA, 10.2f, 17, 10.2f, 6, 0 },    { P_KRESKA, 17.7f, 15, 17.7f, 4, 0 },
                                         { P_KRESKA, 10.2f, 6, 17.7f, 4, 0 } };
static const struct prym ik_wideo[] = { { P_PROST, 3.5f, 6.5f, 12, 11, 2.5f }, { P_KRESKA, 15.5f, 10.5f, 20.5f, 7.5f, 0 },
                                        { P_KRESKA, 20.5f, 7.5f, 20.5f, 16.5f, 0 }, { P_KRESKA, 20.5f, 16.5f, 15.5f, 13.5f, 0 } };
static const struct prym ik_pobrane[] = { { P_KRESKA, 12, 4, 12, 14.5f, 0 },      { P_KRESKA, 7.5f, 10, 12, 14.5f, 0 },
                                          { P_KRESKA, 12, 14.5f, 16.5f, 10, 0 },  { P_KRESKA, 4.5f, 15.5f, 4.5f, 19.5f, 0 },
                                          { P_KRESKA, 4.5f, 19.5f, 19.5f, 19.5f, 0 }, { P_KRESKA, 19.5f, 19.5f, 19.5f, 15.5f, 0 } };
static const struct prym ik_w_gore[] = { { P_KRESKA, 12, 19, 12, 5.5f, 0 }, { P_KRESKA, 6.5f, 11, 12, 5.5f, 0 },
                                         { P_KRESKA, 12, 5.5f, 17.5f, 11, 0 } };

static const struct prym ik_wysun[] = { { P_KRESKA, 5, 14, 12, 5.5f, 0 }, { P_KRESKA, 12, 5.5f, 19, 14, 0 },
                                        { P_KRESKA, 5, 14, 19, 14, 0 }, { P_KRESKA, 5, 18.5f, 19, 18.5f, 0 } };

/* 0.13.5 step 1 (D2: A): the microphone — its head, its holder, its stand; muted: crossed out */
#define MIKROFON                                                                                                    \
    { P_PROST, 9, 3.5f, 6, 11, 3 }, { P_LUK, 12, 11, 6.5f, 90, 270 }, { P_KRESKA, 12, 17.5f, 12, 20.5f, 0 },          \
        { P_KRESKA, 8.5f, 20.5f, 15.5f, 20.5f, 0 }
/* 0.31.5 (ADR 0127): Bluetooth's rune — one line with two bends; a keyboard — two rows of keys and the space bar; headphones */
static const struct prym ik_bluetooth[] = {
    { P_KRESKA, 6.5f, 7.5f, 17, 16, 0 }, { P_KRESKA, 17, 16, 12, 20.5f, 0 }, { P_KRESKA, 12, 20.5f, 12, 3.5f, 0 },
    { P_KRESKA, 12, 3.5f, 17, 8, 0 },    { P_KRESKA, 17, 8, 6.5f, 16.5f, 0 },
};
static const struct prym ik_klawiatura[] = {
    { P_PROST, 3, 6, 18, 12, 2.5f },     { P_KRESKA, 6.8f, 9.8f, 7, 9.8f, 0 },   { P_KRESKA, 10.3f, 9.8f, 10.5f, 9.8f, 0 },
    { P_KRESKA, 13.7f, 9.8f, 13.9f, 9.8f, 0 }, { P_KRESKA, 17, 9.8f, 17.2f, 9.8f, 0 }, { P_KRESKA, 8, 14.2f, 16, 14.2f, 0 },
};
static const struct prym ik_sluchawki[] = {
    { P_LUK, 12, 12, 7.5f, 270, 450 }, { P_KRESKA, 4.5f, 12, 4.5f, 14, 0 },
    { P_KRESKA, 19.5f, 12, 19.5f, 14, 0 }, { P_PROST, 4.5f, 13.5f, 3.5f, 6.5f, 1.5f }, { P_PROST, 16, 13.5f, 3.5f, 6.5f, 1.5f },
};
static const struct prym ik_mikrofon[] = { MIKROFON };
#define DZWONEK { P_LUK, 12, 10, 5.5f, -90, 90 }, { P_KRESKA, 6.5f, 10, 6.5f, 13.2f, 0 }, { P_KRESKA, 17.5f, 10, 17.5f, 13.2f, 0 }, \
                { P_KRESKA, 6.5f, 13.2f, 4.8f, 16.6f, 0 }, { P_KRESKA, 17.5f, 13.2f, 19.2f, 16.6f, 0 }, \
                { P_KRESKA, 4.8f, 16.6f, 19.2f, 16.6f, 0 }, { P_LUK, 12, 17.8f, 2.4f, 101, 259 }
static const struct prym ik_dzwonek[] = { DZWONEK };
static const struct prym ik_dzwonek_cisza[] = { DZWONEK, { P_KRESKA, 4.5f, 3.5f, 19.5f, 20.5f, 0 } };
static const struct prym ik_mikrofon_wyciszony[] = { MIKROFON, { P_KRESKA, 4.5f, 3.5f, 19.5f, 20.5f, 0 } };

/* 0.14.4 (the owner 2026-12-03: "its real icon, 1:1"): Discord's own mark — the outline and its eyes, flattened from the
 * published path (simple-icons, Discord's brand mark) into 20 units across, centred on (12, 12); filled by the even-odd
 * rule (the eyes are holes). Points per polygon in discord_wielokaty. */
static const float discord_punkty[][2] = {
    { 18.93f, 5.64f }, { 17.88f, 5.20f }, { 17.07f, 4.92f }, { 15.98f, 4.61f }, { 14.86f, 4.38f }, { 14.79f, 4.41f },
    { 14.29f, 5.45f }, { 13.14f, 5.32f }, { 12.28f, 5.28f }, { 11.13f, 5.30f }, { 9.72f, 5.45f }, { 9.34f, 4.66f },
    { 9.20f, 4.41f }, { 9.13f, 4.38f }, { 8.02f, 4.61f }, { 6.92f, 4.92f }, { 6.12f, 5.20f }, { 5.06f, 5.64f },
    { 4.36f, 6.74f }, { 3.52f, 8.35f }, { 2.88f, 9.95f }, { 2.49f, 11.28f }, { 2.26f, 12.33f }, { 2.14f, 13.12f },
    { 2.02f, 14.44f }, { 2.01f, 16.01f }, { 2.08f, 17.05f }, { 2.11f, 17.10f }, { 3.38f, 17.95f }, { 4.64f, 18.64f },
    { 5.88f, 19.19f }, { 7.10f, 19.62f }, { 7.17f, 19.60f }, { 7.64f, 18.91f }, { 8.19f, 17.94f }, { 8.16f, 17.85f },
    { 7.36f, 17.51f }, { 6.60f, 17.10f }, { 6.59f, 17.00f }, { 6.90f, 16.75f }, { 8.04f, 17.18f }, { 9.12f, 17.51f },
    { 10.49f, 17.77f }, { 11.87f, 17.87f }, { 12.97f, 17.83f }, { 14.34f, 17.63f }, { 15.69f, 17.27f },
    { 17.08f, 16.75f }, { 17.40f, 17.00f }, { 17.39f, 17.10f }, { 16.62f, 17.51f }, { 15.83f, 17.85f },
    { 15.79f, 17.94f }, { 16.50f, 19.14f }, { 16.82f, 19.60f }, { 16.89f, 19.62f }, { 18.12f, 19.19f },
    { 19.36f, 18.64f }, { 20.36f, 18.10f }, { 21.38f, 17.46f }, { 21.89f, 17.10f }, { 21.98f, 16.16f },
    { 22.00f, 14.99f }, { 21.94f, 13.85f }, { 21.85f, 13.01f }, { 21.66f, 11.92f }, { 21.33f, 10.59f },
    { 20.79f, 9.05f }, { 19.97f, 7.32f }, { 19.56f, 6.60f }, { 8.68f, 14.78f }, { 8.44f, 14.76f }, { 7.99f, 14.62f },
    { 7.59f, 14.36f }, { 7.41f, 14.19f }, { 7.13f, 13.78f }, { 7.03f, 13.54f }, { 6.90f, 13.03f }, { 6.89f, 12.76f },
    { 6.90f, 12.49f }, { 7.03f, 11.98f }, { 7.13f, 11.74f }, { 7.41f, 11.34f }, { 7.77f, 11.02f }, { 7.98f, 10.90f },
    { 8.44f, 10.76f }, { 8.68f, 10.75f }, { 8.93f, 10.76f }, { 9.39f, 10.91f }, { 9.60f, 11.02f }, { 9.97f, 11.34f },
    { 10.12f, 11.53f }, { 10.35f, 11.98f }, { 10.47f, 12.49f }, { 10.48f, 12.76f }, { 10.42f, 13.30f },
    { 10.34f, 13.54f }, { 10.24f, 13.78f }, { 9.96f, 14.19f }, { 9.79f, 14.36f }, { 9.39f, 14.62f },
    { 8.93f, 14.76f }, { 15.33f, 14.78f }, { 15.09f, 14.76f }, { 14.63f, 14.62f }, { 14.23f, 14.36f },
    { 14.06f, 14.19f }, { 13.78f, 13.78f }, { 13.67f, 13.54f }, { 13.55f, 13.03f }, { 13.53f, 12.76f },
    { 13.55f, 12.49f }, { 13.67f, 11.98f }, { 13.77f, 11.74f }, { 14.05f, 11.34f }, { 14.42f, 11.02f },
    { 14.63f, 10.90f }, { 15.08f, 10.76f }, { 15.33f, 10.75f }, { 15.58f, 10.76f }, { 16.04f, 10.91f },
    { 16.25f, 11.02f }, { 16.61f, 11.34f }, { 16.76f, 11.53f }, { 16.99f, 11.98f }, { 17.07f, 12.23f },
    { 17.13f, 12.76f }, { 17.11f, 13.03f }, { 16.99f, 13.54f }, { 16.76f, 13.99f }, { 16.61f, 14.19f },
    { 16.43f, 14.36f }, { 16.04f, 14.62f }, { 15.58f, 14.76f },
};
static const int discord_wielokaty[] = { 70, 32, 32 };

/* 0.25.5 (the owner 2026-12-20: "ikonkę przeglądarki podmienić na logo Firefoxa, ale również białe … żeby użytkownik od
 * razu wiedział, jaka przeglądarka jest zainstalowana"): Firefox's own mark — the fox around the globe, flattened the
 * same way from the published monochrome path (simple-icons, "Firefox Browser") into 20 units across, centred on
 * (12, 12). One polygon. */
static const float firefox_punkty[][2] = {
    { 20.98f, 8.71f }, { 20.59f, 7.94f }, { 20.10f, 7.23f }, { 19.56f, 6.64f }, { 19.04f, 6.25f }, { 19.40f, 7.05f },
    { 19.69f, 7.83f }, { 20.02f, 9.21f }, { 19.73f, 8.56f }, { 19.07f, 7.42f }, { 18.33f, 6.44f }, { 16.73f, 4.58f },
    { 15.93f, 3.56f }, { 15.29f, 2.56f }, { 15.07f, 2.01f }, { 15.02f, 2.00f }, { 14.51f, 2.33f }, { 13.63f, 3.10f },
    { 13.26f, 3.51f }, { 12.66f, 4.39f }, { 12.42f, 4.83f }, { 12.05f, 5.70f }, { 11.74f, 6.88f }, { 10.76f, 7.03f },
    { 10.28f, 7.18f }, { 9.76f, 7.41f }, { 9.69f, 7.61f }, { 9.75f, 7.76f }, { 9.93f, 7.84f }, { 10.85f, 7.52f },
    { 11.27f, 7.43f }, { 12.17f, 7.37f }, { 12.99f, 7.47f }, { 13.73f, 7.68f }, { 14.35f, 7.96f }, { 15.08f, 8.45f },
    { 15.53f, 8.87f }, { 15.93f, 9.33f }, { 16.27f, 9.85f }, { 15.63f, 9.50f }, { 15.04f, 9.32f }, { 14.38f, 9.24f },
    { 13.94f, 9.28f }, { 14.72f, 9.80f }, { 15.31f, 10.46f }, { 15.73f, 11.22f }, { 15.97f, 12.05f }, { 16.03f, 12.92f },
    { 15.91f, 13.78f }, { 15.63f, 14.59f }, { 15.17f, 15.34f }, { 14.54f, 15.96f }, { 13.74f, 16.44f }, { 12.78f, 16.73f },
    { 11.66f, 16.80f }, { 10.70f, 16.65f }, { 10.17f, 16.46f }, { 9.65f, 16.20f }, { 9.11f, 15.80f }, { 8.62f, 15.33f },
    { 8.21f, 14.79f }, { 7.90f, 14.19f }, { 7.71f, 13.53f }, { 7.66f, 13.19f }, { 7.78f, 12.93f }, { 8.03f, 12.56f },
    { 8.49f, 12.15f }, { 9.20f, 11.78f }, { 9.67f, 11.65f }, { 10.22f, 11.55f }, { 10.87f, 11.52f }, { 11.06f, 11.46f },
    { 11.68f, 10.96f }, { 11.96f, 10.61f }, { 12.03f, 10.45f }, { 10.85f, 9.83f }, { 10.09f, 9.37f }, { 8.77f, 8.22f },
    { 8.64f, 7.64f }, { 8.59f, 7.04f }, { 8.63f, 6.44f }, { 8.74f, 5.86f }, { 8.26f, 6.10f }, { 7.61f, 6.53f },
    { 7.04f, 7.01f }, { 6.40f, 7.66f }, { 6.24f, 7.33f }, { 6.14f, 6.89f }, { 6.04f, 5.23f }, { 5.58f, 5.52f },
    { 4.94f, 6.07f }, { 4.40f, 6.65f }, { 3.89f, 7.30f }, { 3.46f, 7.98f }, { 3.10f, 8.70f }, { 2.81f, 9.45f },
    { 2.59f, 10.23f }, { 2.38f, 11.49f }, { 2.32f, 12.26f }, { 2.41f, 13.63f }, { 2.67f, 14.89f }, { 3.08f, 16.08f },
    { 3.65f, 17.20f }, { 4.34f, 18.23f }, { 5.16f, 19.16f }, { 6.09f, 19.98f }, { 7.12f, 20.68f }, { 8.24f, 21.24f },
    { 9.44f, 21.65f }, { 10.70f, 21.91f }, { 12.01f, 22.00f }, { 13.19f, 21.93f }, { 14.33f, 21.72f }, { 15.42f, 21.38f },
    { 16.45f, 20.93f }, { 17.41f, 20.36f }, { 18.29f, 19.69f }, { 19.10f, 18.92f }, { 19.81f, 18.07f }, { 20.42f, 17.14f },
    { 20.92f, 16.13f }, { 21.31f, 15.07f }, { 21.57f, 13.95f }, { 21.68f, 12.32f }, { 21.60f, 11.07f }, { 21.46f, 10.25f },
    { 21.25f, 9.46f },
};
static const int firefox_wielokaty[] = { 127 };

/* 0.28.5: LibreOffice's own mark — the page with its corner turned, flattened the same way from the published monochrome
 * path (simple-icons, "LibreOffice"). Three polygons: the corner, the page, the page's inside. */
static const float libreoffice_punkty[][2] = {
    { 15.64f, 2.00f }, { 15.45f, 2.03f }, { 15.29f, 2.14f }, { 15.17f, 2.29f }, { 15.14f, 2.48f }, { 15.18f, 2.67f },
    { 15.28f, 2.82f }, { 19.44f, 6.99f }, { 19.59f, 7.09f }, { 19.78f, 7.13f }, { 19.96f, 7.10f }, { 20.12f, 6.99f },
    { 20.23f, 6.84f }, { 20.27f, 6.66f }, { 20.27f, 2.48f }, { 20.20f, 2.24f }, { 20.02f, 2.07f }, { 19.78f, 2.00f },
    { 4.22f, 2.00f }, { 4.03f, 2.04f }, { 3.87f, 2.15f }, { 3.77f, 2.31f }, { 3.73f, 2.49f }, { 3.73f, 21.51f },
    { 3.77f, 21.69f }, { 3.87f, 21.85f }, { 4.03f, 21.96f }, { 4.22f, 22.00f }, { 19.78f, 22.00f },
    { 19.96f, 21.96f }, { 20.12f, 21.86f }, { 20.23f, 21.70f }, { 20.27f, 21.51f }, { 20.27f, 9.26f },
    { 20.23f, 9.07f }, { 20.13f, 8.91f }, { 13.39f, 2.15f }, { 13.24f, 2.04f }, { 13.04f, 2.00f }, { 4.71f, 2.99f },
    { 12.84f, 2.99f }, { 19.28f, 9.46f }, { 19.28f, 21.01f }, { 4.71f, 21.01f },
};
static const int libreoffice_wielokaty[] = { 18, 21, 5 };

/* 0.32.6: Spotify's own mark — its three waves, flattened the same way from the published monochrome path (simple-icons,
 * "Spotify"); its green circle is K1's circle of the application. Not 20 units across as the others: placed so that in
 * that circle (k1_ikona_w_kole) the waves lie exactly where they do in the mark. */
static const float spotify_punkty[][2] = {
    { 19.14f, 19.69f }, { 18.88f, 19.85f }, { 18.59f, 19.92f }, { 18.33f, 19.90f }, { 18.11f, 19.82f },
    { 17.43f, 19.43f }, { 16.55f, 18.98f }, { 15.94f, 18.71f }, { 15.00f, 18.36f }, { 14.36f, 18.17f },
    { 13.37f, 17.92f }, { 12.69f, 17.79f }, { 11.65f, 17.65f }, { 10.94f, 17.59f }, { 9.84f, 17.55f },
    { 7.95f, 17.61f }, { 5.98f, 17.84f }, { 3.67f, 18.28f }, { 3.37f, 18.22f }, { 3.11f, 18.08f }, { 2.87f, 17.83f },
    { 2.72f, 17.52f }, { 2.68f, 17.27f }, { 2.72f, 17.01f }, { 2.84f, 16.77f }, { 3.04f, 16.54f }, { 3.23f, 16.41f },
    { 3.44f, 16.32f }, { 4.35f, 16.13f }, { 5.68f, 15.90f }, { 6.56f, 15.78f }, { 8.27f, 15.63f }, { 9.52f, 15.60f },
    { 10.33f, 15.61f }, { 11.92f, 15.73f }, { 13.45f, 15.96f }, { 14.92f, 16.31f }, { 16.33f, 16.78f },
    { 17.68f, 17.37f }, { 19.08f, 18.14f }, { 19.29f, 18.33f }, { 19.43f, 18.56f }, { 19.49f, 18.86f },
    { 19.46f, 19.14f }, { 19.36f, 19.44f }, { 21.01f, 15.34f }, { 20.68f, 15.54f }, { 20.32f, 15.63f },
    { 20.00f, 15.62f }, { 19.73f, 15.52f }, { 18.93f, 15.06f }, { 17.88f, 14.54f }, { 17.15f, 14.23f },
    { 16.00f, 13.81f }, { 15.21f, 13.58f }, { 13.99f, 13.28f }, { 13.17f, 13.11f }, { 11.91f, 12.93f },
    { 10.64f, 12.82f }, { 9.79f, 12.78f }, { 8.52f, 12.79f }, { 7.69f, 12.84f }, { 6.45f, 12.98f }, { 5.63f, 13.11f },
    { 4.84f, 13.28f }, { 3.63f, 13.61f }, { 3.34f, 13.64f }, { 2.92f, 13.57f }, { 2.58f, 13.40f }, { 2.32f, 13.14f },
    { 2.16f, 12.80f }, { 2.12f, 12.46f }, { 2.17f, 12.08f }, { 2.33f, 11.74f }, { 2.54f, 11.49f }, { 2.74f, 11.36f },
    { 2.91f, 11.29f }, { 4.30f, 10.93f }, { 5.21f, 10.74f }, { 6.13f, 10.60f }, { 8.01f, 10.42f }, { 9.91f, 10.39f },
    { 10.87f, 10.43f }, { 12.29f, 10.56f }, { 14.16f, 10.86f }, { 15.99f, 11.30f }, { 17.74f, 11.88f },
    { 18.59f, 12.22f }, { 19.41f, 12.59f }, { 20.20f, 13.00f }, { 21.00f, 13.46f }, { 21.24f, 13.68f },
    { 21.41f, 13.99f }, { 21.48f, 14.35f }, { 21.43f, 14.73f }, { 21.28f, 15.04f }, { 20.65f, 10.12f },
    { 19.81f, 9.73f }, { 18.93f, 9.37f }, { 17.54f, 8.91f }, { 16.58f, 8.65f }, { 15.11f, 8.33f }, { 14.10f, 8.16f },
    { 12.58f, 7.97f }, { 11.56f, 7.89f }, { 10.05f, 7.84f }, { 9.05f, 7.84f }, { 7.59f, 7.90f }, { 6.19f, 8.04f },
    { 4.87f, 8.24f }, { 4.04f, 8.41f }, { 2.70f, 8.76f }, { 2.40f, 8.78f }, { 2.12f, 8.74f }, { 1.70f, 8.57f },
    { 1.52f, 8.44f }, { 1.32f, 8.25f }, { 1.16f, 8.02f }, { 1.06f, 7.81f }, { 0.98f, 7.40f }, { 1.03f, 6.94f },
    { 1.11f, 6.73f }, { 1.25f, 6.49f }, { 1.43f, 6.27f }, { 1.60f, 6.13f }, { 2.00f, 5.92f }, { 3.34f, 5.57f },
    { 5.28f, 5.23f }, { 7.37f, 5.01f }, { 9.01f, 4.94f }, { 11.25f, 4.98f }, { 12.96f, 5.10f }, { 14.09f, 5.23f },
    { 15.22f, 5.41f }, { 16.90f, 5.74f }, { 17.99f, 6.02f }, { 19.05f, 6.34f }, { 20.59f, 6.91f }, { 22.05f, 7.58f },
    { 23.01f, 8.11f }, { 23.29f, 8.34f }, { 23.44f, 8.52f }, { 23.58f, 8.78f }, { 23.66f, 9.00f }, { 23.71f, 9.29f },
    { 23.70f, 9.59f }, { 23.66f, 9.82f }, { 23.55f, 10.11f }, { 23.46f, 10.24f }, { 23.26f, 10.42f },
    { 23.03f, 10.57f }, { 22.77f, 10.68f }, { 22.49f, 10.74f }, { 21.95f, 10.74f }, { 21.66f, 10.66f },
    { 21.44f, 10.56f },
};
static const int spotify_wielokaty[] = { 45, 51, 60 };

/* The brand marks (filled, the even-odd rule) — a row each; P_ZNAK's a is the row's number. */
enum { ZNAK_DISCORD, ZNAK_FIREFOX, ZNAK_LIBREOFFICE, ZNAK_SPOTIFY };
#define ZNAK(p, w) { p, w, sizeof w / sizeof w[0] }
static const struct znak {
    const float (*punkty)[2];
    const int *wielokaty;
    size_t n;
} znaki[] = { [ZNAK_DISCORD] = ZNAK(discord_punkty, discord_wielokaty),
              [ZNAK_FIREFOX] = ZNAK(firefox_punkty, firefox_wielokaty),
              [ZNAK_LIBREOFFICE] = ZNAK(libreoffice_punkty, libreoffice_wielokaty),
              [ZNAK_SPOTIFY] = ZNAK(spotify_punkty, spotify_wielokaty) };
static const struct prym ik_discord[] = { { P_ZNAK, ZNAK_DISCORD, 0, 0, 0, 0 } };
static const struct prym ik_libreoffice[] = { { P_ZNAK, ZNAK_LIBREOFFICE, 0, 0, 0, 0 } };
static const struct prym ik_spotify[] = { { P_ZNAK, ZNAK_SPOTIFY, 0, 0, 0, 0 } };
static const struct prym ik_przegladarka[] = { { P_ZNAK, ZNAK_FIREFOX, 0, 0, 0, 0 } };

/* The signed distance to a brand mark: negative inside (an odd number of its edges to the left). */
static float sd_znak(const struct znak *z, float x, float y)
{
    float d = 1e9f;
    int w = 0, od = 0;
    for (size_t k = 0; k < z->n; od += z->wielokaty[k++])
        for (int i = 0, j = z->wielokaty[k] - 1; i < z->wielokaty[k]; j = i++) {
            const float *a = z->punkty[od + j], *b = z->punkty[od + i];
            d = fminf(d, k1_rw_sd_kreska(x, y, a[0], a[1], b[0], b[1]));
            if ((b[1] > y) != (a[1] > y) && x < (a[0] - b[0]) * (y - b[1]) / (a[1] - b[1]) + b[0])
                w = !w;
        }
    return w ? -d : d;
}

static float sd_prym(const struct prym *p, float x, float y, float g)
{
    switch (p->typ) {
    case P_KRESKA:
        return k1_rw_sd_kreska(x, y, p->a, p->b, p->c, p->d) - g / 2;
    case P_OKRAG:
        return fabsf(sqrtf((x - p->a) * (x - p->a) + (y - p->b) * (y - p->b)) - p->c) - g / 2;
    case P_KOLO:
        return sqrtf((x - p->a) * (x - p->a) + (y - p->b) * (y - p->b)) - p->c;
    case P_PROST:
        return fabsf(k1_rw_sd_box(x, y, p->a + p->c / 2, p->b + p->d / 2, p->c / 2, p->d / 2, p->e)) - g / 2;
    case P_LUK: {
        /* angle 0 = up, clockwise; the stroke between `od` and `do` (degrees) */
        float dx = x - p->a, dy = y - p->b, kat = atan2f(dx, -dy) * 57.29578f, srodek = (p->d + p->e) / 2,
              pol = (p->e - p->d) / 2, roz = kat - srodek;
        while (roz > 180)
            roz -= 360;
        while (roz < -180)
            roz += 360;
        if (fabsf(roz) <= pol)
            return fabsf(sqrtf(dx * dx + dy * dy) - p->c) - g / 2;
        {
            float k1 = (srodek + (roz > 0 ? pol : -pol)) / 57.29578f;
            return sqrtf((x - p->a - sinf(k1) * p->c) * (x - p->a - sinf(k1) * p->c) +
                         (y - p->b + cosf(k1) * p->c) * (y - p->b + cosf(k1) * p->c)) -
                   g / 2;
        }
    }
    case P_ZNAK:
        return (size_t)p->a < sizeof znaki / sizeof znaki[0] ? sd_znak(&znaki[(size_t)p->a], x, y) : 1e9f;
    default:
        return 1e9f;
    }
}

#define IK(t) { t, sizeof t / sizeof t[0] }
void k1_ikona(struct k1_obraz *o, enum k1_ikona ik, float x, float y, float rozmiar, uint32_t kolor)
{
    static const struct {
        const struct prym *p;
        size_t n;
    } t[] = {
        [K1_IK_ZEGAR] = IK(ik_zegar),       [K1_IK_NOTATKI] = IK(ik_notatki),
        [K1_IK_USTAWIENIA] = IK(ik_ustawienia), [K1_IK_GLOSNIK] = IK(ik_glosnik),
        [K1_IK_ZASILANIE] = IK(ik_zasilanie), [K1_IK_RESTART] = IK(ik_restart), [K1_IK_SEN] = IK(ik_sen),
        [K1_IK_ZAMKNIJ] = IK(ik_zamknij),   [K1_IK_MINIMALIZUJ] = IK(ik_minimalizuj),
        [K1_IK_MAKSYMALIZUJ] = IK(ik_maksymalizuj), [K1_IK_PRZYWROC] = IK(ik_przywroc),
        [K1_IK_KLODKA] = IK(ik_klodka),     [K1_IK_INFO] = IK(ik_info),
        [K1_IK_MYSZ] = IK(ik_mysz),         [K1_IK_WYGLAD] = IK(ik_wyglad),
        [K1_IK_ZASOBY] = IK(ik_zasoby),     [K1_IK_EKRAN] = IK(ik_ekran),
        [K1_IK_BATERIA] = IK(ik_bateria),   [K1_IK_DYSK] = IK(ik_dysk),
        [K1_IK_KALKULATOR] = IK(ik_kalkulator),
        [K1_IK_FOLDER] = IK(ik_folder),     [K1_IK_PLIK] = IK(ik_plik),
        [K1_IK_OBRAZ] = IK(ik_wyglad),      [K1_IK_KOSZ] = IK(ik_kosz),
        [K1_IK_KOSZ_PELNY] = IK(ik_kosz_pelny), [K1_IK_MUZYKA] = IK(ik_muzyka),
        [K1_IK_WIDEO] = IK(ik_wideo),       [K1_IK_POBRANE] = IK(ik_pobrane),
        [K1_IK_W_GORE] = IK(ik_w_gore),     [K1_IK_SIEC] = IK(ik_siec),
        [K1_IK_WYSUN] = IK(ik_wysun),
        [K1_IK_SIEC_BEZ_KABLA] = IK(ik_siec_bez), [K1_IK_WIFI] = IK(ik_wifi),
        [K1_IK_PRZEGLADARKA] = IK(ik_przegladarka), [K1_IK_AKTUALIZACJE] = IK(ik_aktualizacje),
        [K1_IK_KARTA] = IK(ik_karta),       [K1_IK_DOKUMENT] = IK(ik_dokument),
        [K1_IK_ARKUSZ] = IK(ik_arkusz),     [K1_IK_PREZENTACJA] = IK(ik_prezentacja),
        [K1_IK_ARCHIWUM] = IK(ik_archiwum), [K1_IK_RYSUNEK] = IK(ik_rysunek),
        [K1_IK_GLOSNIK_CICHO] = IK(ik_glosnik_cicho), [K1_IK_GLOSNIK_WYCISZONY] = IK(ik_glosnik_wyciszony),
        [K1_IK_MIKROFON] = IK(ik_mikrofon),   [K1_IK_MIKROFON_WYCISZONY] = IK(ik_mikrofon_wyciszony),
        [K1_IK_SKLEP] = IK(ik_sklep),       [K1_IK_DISCORD] = IK(ik_discord),
        [K1_IK_LIBREOFFICE] = IK(ik_libreoffice), [K1_IK_SPOTIFY] = IK(ik_spotify),
        [K1_IK_JASNOSC] = IK(ik_jasnosc),   [K1_IK_BLUETOOTH] = IK(ik_bluetooth),
        [K1_IK_KLAWIATURA] = IK(ik_klawiatura), [K1_IK_SLUCHAWKI] = IK(ik_sluchawki),
        [K1_IK_DZWONEK] = IK(ik_dzwonek),   [K1_IK_DZWONEK_CISZA] = IK(ik_dzwonek_cisza),
    };
    float s, g = 1.6f;
    int32_t x0, y0, x1, y1, i, j;
    size_t k;
    x = k1_na_ekran_f(x); /* the scale (ADR 0089): the icon exactly scaled, its strokes with it */
    y = k1_na_ekran_f(y);
    rozmiar = k1_na_ekran_f(rozmiar);
    s = rozmiar / 24.0f;
    if ((unsigned)ik >= sizeof t / sizeof t[0] || t[ik].p == NULL ||
        !k1_rw_ramka(o, x, y, x + rozmiar, y + rozmiar, &x0, &y0, &x1, &y1))
        return;
    for (j = y0; j < y1; j++) {
        uint32_t *row = o->px + (size_t)j * o->krok;
        for (i = x0; i < x1; i++) {
            float ux = ((float)i + 0.5f - x) / s, uy = ((float)j + 0.5f - y) / s, d = 1e9f;
            uint32_t c;
            for (k = 0; k < t[ik].n; k++)
                d = fminf(d, sd_prym(&t[ik].p[k], ux, uy, g));
            c = pokr(d * s);
            if (c)
                row[i] = mieszaj(row[i], kolor, c);
        }
    }
}

void k1_ikona_w_kole(struct k1_obraz *o, enum k1_ikona ik, float x, float y, float srednica, uint32_t kolo)
{
    k1_kolo(o, x + srednica / 2, y + srednica / 2, srednica / 2, kolo);
    /* the sign at 3/4 of the circle, a little above its centre (the eye sees it centred) */
    k1_ikona(o, ik, x + srednica * 0.125f, y + srednica * 0.115f, srednica * 0.75f, k1_kolor(0xffffff, 255));
}
