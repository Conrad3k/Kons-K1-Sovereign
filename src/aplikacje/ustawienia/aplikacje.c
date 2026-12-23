/* K1 Ustawienia — Aplikacje (0.8.0, ADR 0030): every type of file with the program a double click opens it with — the
 * types of one family in one row ("Obrazy": PNG, JPEG, GIF, BMP, WebP). Since 0.28.5 (ADR 0104) a program is an
 * application of K1 or one in a zone (a session of the browser, an application from the Sklep): a row with two or more
 * has a dropdown list (k1_lista, as in Ekran), a row with one names it, a row whose program waits in the Sklep says so.
 * Types nothing opens (an archive, "Plik") have no row. The choice is a setting of ekran (K1_UST_OTWIERANIE + type), like
 * the theme: saved in skarbiec, sent to every client. With an application from the Sklep installed, this is the tab
 * "Otwieranie plików" beside "Ze Sklepu" (aplikacje_sklep.c). Part of Ustawienia (ustawienia.h). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_lista.h"
#include "k1_log.h"
#include "k1_menu.h"
#include "k1_uslugi.h"
#include "ustawienia.h"

#define WIERSZ_H 41
#define POLE_W 232 /* the list; the name and its types keep the rest */
#define WIERSZY_MAKS 12

static struct wiersz {
    int typ;                          /* its first type a program opens; the others of the family follow it */
    int programy[K1_PROGRAMOW_MAKS], n; /* what can open it now */
    char nazwa[40];                   /* "Obrazy", "Dokument tekstowy" — also the list's name for the tests */
    struct k1_lista lista;            /* n >= 2 */
} w[WIERSZY_MAKS];
static int n_w;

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

static void nazwij(struct wiersz *x)
{
    const char *r = k1_rodzina_nazwa(k1_typ_rodzina(x->typ));
    snprintf(x->nazwa, sizeof x->nazwa, "%s", k1_t(r != NULL ? r : k1_typ_nazwa(x->typ)));
    if (r != NULL && x->nazwa[0] >= 'a' && x->nazwa[0] <= 'z')
        x->nazwa[0] = (char)(x->nazwa[0] - 32);
}

/* The rows again (what is installed or the language may have changed): every type in table order, a family once. */
static void wiersze(void)
{
    int32_t y = sklep_ust_zakladki() ? SIEC_Y - 10 : seg_y();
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
        nazwij(x);
        if (x->lista.nazwa == NULL)
            k1_lista_zacznij(&x->lista, x->nazwa, 0, 0, POLE_W);
        x->lista.x = apl.szer - 24 - POLE_W;
        x->lista.y = y + n_w * WIERSZ_H + 2;
        k1_lista_wiersze(&x->lista);
        for (i = 0; i < x->n; i++)
            k1_lista_dodaj(&x->lista, k1_program_nazwa(x->programy[i], nazwa, sizeof nazwa), x->programy[i]);
        k1_lista_wybierz(&x->lista, program_teraz(t));
        n_w++;
    }
}

/* "PNG, JPEG, GIF, BMP, WebP": the types of a family's row, each without the family's word. */
static void typy_wiersza(const struct wiersz *x, char *buf, size_t n)
{
    buf[0] = '\0';
    for (int t = 1; k1_typ_rodzina(x->typ) != 0 && t <= K1_TYPY_MAKS; t++)
        if (w_wierszu(t, x->typ)) {
            const char *nt = k1_typ_nazwa(t), *sp = strchr(nt, ' '); /* "Muzyka Ogg Vorbis" → "Ogg Vorbis" */
            size_t d = strlen(buf);
            snprintf(buf + d, n - d, "%s%s", d ? ", " : "", sp != NULL ? sp + 1 : nt);
        }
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

static void rysuj_wiersz(struct k1_obraz *o, const struct k1_motyw *m, const struct wiersz *x)
{
    int32_t y = x->lista.y - 2, prawy = apl.szer - 24, miejsce = x->lista.x - TRESC_X - 12;
    char typy[96], program[64];
    typy_wiersza(x, typy, sizeof typy);
    k1_tekst(o, K1_CZ_TEKST, TRESC_X, y + (typy[0] ? 17 : 25), x->nazwa, k1_kolor(m->tekst, 255), miejsce);
    if (typy[0])
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 33, typy, k1_kolor(m->tekst3, 255), miejsce);
    if (x->n >= 2) {
        k1_lista_pole(o, m, &x->lista);
        return;
    }
    jeden_program(x, program, sizeof program);
    k1_tekst(o, K1_CZ_TEKST, prawy - k1_tekst_szer(K1_CZ_TEKST, program) - 12, y + 25, program,
             k1_kolor(x->n > 0 ? m->tekst2 : m->tekst3, 255), 0);
}

void aplikacje_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    naglowek(o, m, T("Aplikacje"));
    if (sklep_ust_zakladki()) /* 0.14.0 step 2b: "Ze Sklepu | Otwieranie plików" */
        sklep_ust_rysuj(o, m);
    if (!sklep_ust_pliki())
        return;
    wiersze();
    for (int i = 0; i < n_w; i++)
        rysuj_wiersz(o, m, &w[i]);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, apl.wys - 14, T("Inną aplikację: prawy przycisk na pliku → „Otwórz za pomocą”."),
             k1_kolor(m->tekst3, 255), apl.szer - TRESC_X - 24);
    for (int i = 0; i < n_w; i++) /* last: over the rest */
        k1_lista_panel(o, m, &w[i].lista, apl.wys);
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

/* The tests check by this line: every row and what opens it, how many there are to choose from. */
void aplikacje_loguj(void)
{
    char buf[400], program[64];
    size_t d = 0;
    wiersze();
    for (int i = 0; i < n_w && d < sizeof buf - 1; i++) {
        int r = snprintf(buf + d, sizeof buf - d, "%s%s — %s", d ? "; " : "", w[i].nazwa, /* k1: napis do logu */
                         w[i].n < 2 ? jeden_program(&w[i], program, sizeof program)
                                    : k1_program_nazwa(program_teraz(w[i].typ), program, sizeof program));
        if (r > 0 && (size_t)r < sizeof buf - d && w[i].n >= 2) {
            d += (size_t)r;
            r = snprintf(buf + d, sizeof buf - d, " (do wyboru %d)", w[i].n); /* k1: napis do logu */
        }
        if (r < 0 || (size_t)r >= sizeof buf - d)
            break;
        d += (size_t)r;
    }
    k1_log(TAG, "aplikacje: %s", buf);
}
