/* K1 gui — three fingers on the touchpad (0.30.0, ADR 0115; ekran sends K1_KOM_GEST to the shell only): up — every window
 * as a tile, a click takes one (the panel of Alt+Tab: przelacznik.c); down — the desktop: every window goes to the bar,
 * once more brings the same ones back; sideways — the next window, in the order they were opened, so that going on in one
 * direction visits each of them. */
#include "gui.h"
#include "k1_log.h"
#include "powitanie.h"

#define OKNA_MAKS 32

static uint32_t schowane[OKNA_MAKS]; /* the windows the gesture put on the bar, the one used last first */
static int n_schowanych;

static void do_okna(int typ, uint32_t id)
{
    k1_wyslij(&k, k1_komunikat_nowy((enum k1_komunikat_typ)typ, id, 0, 0, 0, 0, 0));
}

static void na_pulpit(void)
{
    struct okno t[OKNA_MAKS];
    int n = okna_ostatnio_uzyte(t, OKNA_MAKS), ile = 0;
    for (int i = 0; i < n; i++)
        if (t[i].stan != K1_OKNO_ZMINIMALIZOWANE) {
            schowane[ile++] = t[i].id;
            do_okna(K1_KOM_MINIMALIZUJ_OKNO, t[i].id);
        }
    if (ile > 0) {
        n_schowanych = ile;
        k1_log(TAG, "gest: pulpit (okna na pasek: %d)", ile);
        return;
    }
    ile = 0;
    for (int j = n_schowanych - 1; j >= 0; j--) /* the last one on top again */
        for (int i = 0; i < n; i++)
            if (t[i].id == schowane[j])
                do_okna(K1_KOM_AKTYWUJ_OKNO, t[i].id), ile++;
    n_schowanych = 0;
    if (ile > 0)
        k1_log(TAG, "gest: okna wracają (%d)", ile);
}

/* The window opened right after (kier 1) or before (-1) the active one, round and round; those on the bar stay there. */
static void nastepne(int kier)
{
    struct okno t[OKNA_MAKS];
    int n = okna_ostatnio_uzyte(t, OKNA_MAKS), cel = -1, skraj = -1;
    uint32_t teraz = 0;
    for (int i = 0; i < n; i++)
        if (t[i].stan == K1_OKNO_AKTYWNE)
            teraz = t[i].id;
    for (int i = 0; i < n; i++) {
        if (t[i].stan == K1_OKNO_ZMINIMALIZOWANE || t[i].id == teraz)
            continue;
        if (skraj < 0 || (kier > 0) == (t[i].id < t[skraj].id))
            skraj = i; /* the first one of all in this direction */
        if ((kier > 0) == (t[i].id > teraz) && (cel < 0 || (kier > 0) == (t[i].id < t[cel].id)))
            cel = i;
    }
    cel = cel < 0 ? skraj : cel;
    if (cel < 0)
        return;
    k1_log(TAG, "gest: następne okno");
    do_okna(K1_KOM_AKTYWUJ_OKNO, t[cel].id);
}

void gest_okien(int gest)
{
    int otwarty = przelacznik_otwarty();
    if (powitanie_trwa()) /* 0.28.0: the start from a stick has the whole screen */
        return;
    kontekst_zamknij();
    pokaz_menu(0);
    if (gest == K1_GEST_GORA && !otwarty)
        przelacznik_pokaz();
    else if (gest == K1_GEST_DOL && !otwarty)
        na_pulpit();
    else if (gest == K1_GEST_LEWO || gest == K1_GEST_PRAWO)
        nastepne(gest == K1_GEST_PRAWO ? 1 : -1);
}
