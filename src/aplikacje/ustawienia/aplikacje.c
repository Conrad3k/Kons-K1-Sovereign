/* K1 Ustawienia — Aplikacje (0.8.0, ADR 0030): every type of file with the program a double click opens it with — the
 * types of one family in one row ("Obrazy": PNG, JPEG, GIF, BMP, WebP). Since 0.28.5 (ADR 0104) a program is an
 * application of K1 or one in a zone (a session of the browser, an application from the Sklep): a row with two or more
 * has a dropdown list (k1_lista, as in Ekran), a row with one names it, a row whose program waits in the Sklep says so.
 * Types nothing opens (an archive, "Plik") have no row. More rows than room: the wheel moves them. The choice is a setting of ekran (K1_UST_OTWIERANIE + type), like
 * the theme: saved in skarbiec, sent to every client. With an application from the Sklep installed, this is the tab
 * "Otwieranie plików" beside "Ze Sklepu" (aplikacje_sklep.c). Part of Ustawienia (ustawienia.h). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_lista.h"
#include "k1_log.h"
#include "k1_menu.h"
#include "k1_przewijane.h"
#include "k1_uslugi.h"
#include "ustawienia.h"

#define WIERSZ_H 41
#define POLE_W 232 /* the list; the name and its types keep the rest */
#define WIERSZY_MAKS 16
#define PODPIS_H 34 /* the line at the bottom of the window */

static struct wiersz {
    int typ;                          /* its first type a program opens; the others of the family follow it */
    int programy[K1_PROGRAMOW_MAKS], n; /* what can open it now */
    char nazwa[40];                   /* "Obrazy", "Dokument tekstowy" — also the list's name for the tests */
    struct k1_lista lista;            /* n >= 2 */
} w[WIERSZY_MAKS];
static int n_w;
static struct k1_przewijane czesc; /* the part of the window with the rows */

static uint32_t strefy(void)
{
    return (uint32_t)apl.k.ustawienia[K1_UST_PROGRAMY];
}

static int program_teraz(int typ)
{
    return k1_dok_czym_otworzyc(typ, apl.k.ustawienia[K1_UST_OTWIERANIE + typ - 1], strefy());
}

/* 1: `t` belongs to the row of type `typ` and some program (also one still in the Sklep) opens it. */
static int w_wierszu(int t, int typ)
{
    int r = k1_typ_rodzina(typ);
    return (t == typ || (r != 0 && k1_typ_rodzina(t) == r)) && k1_dok_domyslna(t) != K1_APL_PLIKI;
}

static int ile_wierszy(void)
{
    int n = 0;
    for (int t = 1; t <= K1_TYPY_MAKS; t++) {
        int pierwszy = k1_dok_domyslna(t) != K1_APL_PLIKI;
        for (int i = 1; i < t && pierwszy; i++)
            pierwszy = !(k1_dok_domyslna(i) != K1_APL_PLIKI && w_wierszu(t, i));
        n += pierwszy;
    }
    return n < WIERSZY_MAKS ? n : WIERSZY_MAKS;
}

/* The rows again (what is installed or the language may have changed): every type in table order, a family once. */
static void wiersze(void)
{
    int32_t y = sklep_ust_zakladki() ? SIEC_Y - 10 : seg_y();
    k1_przewijane_ustaw(&czesc, TRESC_X, y, apl.szer - TRESC_X - 8, apl.wys - y - PODPIS_H, ile_wierszy() * WIERSZ_H);
    n_w = 0;
    for (int t = 1; t <= K1_TYPY_MAKS && n_w < WIERSZY_MAKS; t++) {
        struct wiersz *x = &w[n_w];
        char nazwa[64];
        int i = 0;
        while (i < n_w && !w_wierszu(t, w[i].typ))
            i++;
        if (i < n_w || k1_dok_domyslna(t) == K1_APL_PLIKI)
            continue;
        x->typ = t;
        x->n = k1_dok_programy(t, strefy(), x->programy);
        k1_rodzaj_nazwa(t, x->nazwa, sizeof x->nazwa);
        if (x->lista.nazwa == NULL)
            k1_lista_zacznij(&x->lista, x->nazwa, 0, 0, POLE_W);
        x->lista.x = apl.szer - 24 - POLE_W;
        x->lista.y = y + n_w * WIERSZ_H + 2 - czesc.przes;
        k1_lista_wiersze(&x->lista);
        for (i = 0; i < x->n; i++)
            k1_lista_dodaj(&x->lista, k1_program_nazwa(x->programy[i], nazwa, sizeof nazwa), x->programy[i]);
        k1_lista_wybierz(&x->lista, program_teraz(t));
        n_w++;
    }
}

/* "PNG, JPEG, GIF, BMP, WebP": the types of a family's row, each without the family's word; a type of one word
 * ("Rysunek": the formats without a type of their own) is "inne", the last one. */
static void typy_wiersza(const struct wiersz *x, char *buf, size_t n)
{
    int inne = 0;
    buf[0] = '\0';
    for (int t = 1; k1_typ_rodzina(x->typ) != 0 && t <= K1_TYPY_MAKS; t++)
        if (w_wierszu(t, x->typ)) {
            const char *sp = strchr(k1_typ_nazwa(t), ' '); /* "Muzyka Ogg Vorbis" → "Ogg Vorbis" */
            size_t d = strlen(buf);
            inne |= sp == NULL;
            if (sp != NULL)
                snprintf(buf + d, n - d, "%s%s", d ? ", " : "", sp + 1);
        }
    if (inne)
        snprintf(buf + strlen(buf), n - strlen(buf), T(", inne"));
}

/* What the right side says of a row without a choice. */
static const char *jeden_program(const struct wiersz *x, char *buf, size_t n)
{
    const struct k1_strefa_opis *z = k1_strefa(k1_dok_ze_sklepu(x->typ));
    if (x->n > 0)
        return k1_program_nazwa(x->programy[0], buf, n);
    snprintf(buf, n, T("%s ze Sklepu"), z != NULL ? k1_t(z->tytul) : "");
    return buf;
}

/* A row into the image of the moving part (its y from the part's top). */
static void rysuj_wiersz(struct k1_obraz *o, const struct k1_motyw *m, const struct wiersz *x)
{
    int32_t y = x->lista.y - 2 - czesc.y, prawy = apl.szer - 24, miejsce = x->lista.x - TRESC_X - 12;
    char typy[96], program[64];
    typy_wiersza(x, typy, sizeof typy);
    k1_tekst(o, K1_CZ_TEKST, TRESC_X, y + (typy[0] ? 17 : 25), x->nazwa, k1_kolor(m->tekst, 255), miejsce);
    if (typy[0])
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 33, typy, k1_kolor(m->tekst3, 255), miejsce);
    if (x->n >= 2) {
        struct k1_lista l = x->lista;
        l.y -= czesc.y;
        k1_lista_pole(o, m, &l);
        return;
    }
    jeden_program(x, program, sizeof program);
    k1_tekst(o, K1_CZ_TEKST, prawy - k1_tekst_szer(K1_CZ_TEKST, program) - 12, y + 25, program,
             k1_kolor(x->n > 0 ? m->tekst2 : m->tekst3, 255), 0);
}

void aplikacje_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    struct k1_obraz l;
    naglowek(o, m, T("Aplikacje"));
    if (sklep_ust_zakladki()) /* 0.14.0 step 2b: "Ze Sklepu | Otwieranie plików" */
        sklep_ust_rysuj(o, m);
    if (!sklep_ust_pliki())
        return;
    wiersze();
    l = k1_przewijane_poczatek(o, &czesc);
    for (int i = 0; i < n_w; i++)
        if (w[i].lista.y + WIERSZ_H > czesc.y && w[i].lista.y < czesc.y + czesc.wys)
            rysuj_wiersz(&l, m, &w[i]);
    k1_przewijane_koniec(o, m, &czesc);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, apl.wys - 14, T("Inną aplikację: prawy przycisk na pliku → „Otwórz za pomocą”."),
             k1_kolor(m->tekst3, 255), apl.szer - TRESC_X - 24);
    for (int i = 0; i < n_w; i++) /* last: over the rest */
        k1_lista_panel(o, m, &w[i].lista, apl.wys);
}

/* The page or its tab comes up: the list from its first row (0.28.8). Left scrolled, it seemed to be all there was. */
void aplikacje_od_gory(void)
{
    czesc.przes = czesc.reszta = 0;
}

int aplikacje_otwarta(void)
{
    for (int i = 0; i < n_w; i++)
        if (w[i].lista.otwarta)
            return sekcja == S_APLIKACJE && sklep_ust_pliki();
    return 0;
}

int aplikacje_zamknij(void)
{
    int r = 0;
    for (int i = 0; i < n_w; i++)
        r |= k1_lista_zamknij(&w[i].lista) != K1_LW_NIC;
    return r;
}

int aplikacje_przesun(int32_t x, int32_t y, int32_t d)
{
    return sekcja == S_APLIKACJE && sklep_ust_pliki() && !aplikacje_otwarta() && x >= TRESC_X &&
           k1_przewijane_y(&czesc, y) >= 0 && k1_przewijane_ruch(&czesc, d, WIERSZ_H);
}

int aplikacje_przewin(int32_t x, int32_t y, int ile)
{
    if (!aplikacje_otwarta())
        return 0;
    for (int i = 0; i < n_w; i++)
        k1_lista_przewin(&w[i].lista, x, y, ile, apl.wys);
    return 1;
}

/* Hover; 1 when it changed. */
int aplikacje_najechanie(int32_t x, int32_t y)
{
    int r = 0;
    if (sklep_ust_najechanie(sklep_ust_pliki() ? -1 : x, y))
        return 1;
    if (!aplikacje_otwarta() && k1_przewijane_y(&czesc, y) < 0)
        x = -1; /* a field half behind the edge is not under the pointer beyond it */
    for (int i = 0; sklep_ust_pliki() && i < n_w; i++)
        r |= w[i].n >= 2 && k1_lista_najechanie(&w[i].lista, x, y, apl.wys) != K1_LW_NIC;
    return r;
}

/* The choice for a row: for its type and every type of its family (k1_menu_zawsze — as "Zawsze otwieraj"). */
static void wybierz(int typ, int program)
{
    struct k1_komunikat ust[K1_TYPY_MAKS];
    for (int j = k1_menu_zawsze(typ, program, ust); j > 0; j--) {
        k1_log(TAG, "zmiana ustawienia %d → %d", ust[j - 1].a, ust[j - 1].b);
        k1_wyslij(&apl.k, ust[j - 1]);
    }
}

int aplikacje_klik(int32_t x, int32_t y)
{
    int otwarta = aplikacje_otwarta(), program = 0;
    if (!otwarta && sklep_ust_klik(x, y)) /* 0.14.0 step 2b: the tabs, the cards of "Ze Sklepu" */
        return 1;
    for (int i = 0; sklep_ust_pliki() && i < n_w; i++) {
        enum k1_lista_wynik r;
        if (w[i].n < 2 || (otwarta && !w[i].lista.otwarta)) /* the open one alone: a click outside it only closes it */
            continue;
        if (!otwarta && k1_przewijane_y(&czesc, y) < 0)
            break;
        r = k1_lista_klik(&w[i].lista, x, y, apl.wys, &program);
        if (r == K1_LW_NIC)
            continue;
        if (r == K1_LW_WYBRANA && program != program_teraz(w[i].typ))
            wybierz(w[i].typ, program);
        k1_apl_odswiez(&apl);
        return 1;
    }
    return otwarta;
}

/* The tests check by these lines: every row and what opens it, how many there are to choose from; as many rows a line as
 * a line of the log holds. */
void aplikacje_loguj(void)
{
    char buf[360], program[64]; /* a line of a program in the log: 400 bytes (LOG_LINIA), its tag in it */
    size_t d = 0;
    const char *dalej = "";
    wiersze();
    for (int i = 0; i < n_w; i++) {
        char w_[160], ile[24] = "";
        const char *p = w[i].n < 2 ? jeden_program(&w[i], program, sizeof program)
                                   : k1_program_nazwa(program_teraz(w[i].typ), program, sizeof program);
        if (w[i].n >= 2)
            snprintf(ile, sizeof ile, " (do wyboru %d)", w[i].n);         /* k1: napis do logu */
        snprintf(w_, sizeof w_, "%s — %s%s", w[i].nazwa, p, ile);         /* k1: napis do logu */
        if (d + strlen(w_) + 3 > sizeof buf) {
            k1_log(TAG, "aplikacje%s: %s", dalej, buf);
            dalej = ", dalej"; /* k1: napis do logu */
            d = 0;
        }
        d += (size_t)snprintf(buf + d, sizeof buf - d, "%s%s", d ? "; " : "", w_);
    }
    k1_log(TAG, "aplikacje%s: %s", dalej, d ? buf : "");
}
