/* K1 Ustawienia — Przeglądarka: the browser's sessions, each its own zone (ADR 0020 p. 2). Since 0.31.0 a tab per session on
 * top (its colour and name) and under it the chosen session's settings, a row each: its name, whether it remembers (logins,
 * bookmarks, history: its disk in skarbiec) or forgets everything when closed, fast graphics and films by the card
 * (ADR 0049, 0063: from what POSR_KARTA and FILMY_KARTA say; muted where the card cannot), the microphone (ADR 0065),
 * downloads straight in Pliki (ADR 0104; muted in a session that forgets: there K1 asks each time) and "Wyczyść dane…"
 * (asked in a window). nadzorca keeps the choices (fd 4: STREFY_STAN, STREFA_NAZWA, STREFY_GRAFIKA in; STREFA_TRWALOSC,
 * STREFA_NAZWA, STREFA_WYCZYSC, STREFA_GRAFIKA out); a change works from the session's next start.
 * uklad() is the only place that says where things are — drawing, clicks and the log line all take it from there.
 * The names are the user's text: never in the log nor in the screen's description. Part of Ustawienia (ustawienia.h). */
#include <linux/input-event-codes.h>
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_klawiatura.h"
#include "k1_filmy.h"
#include "k1_log.h"
#include "k1_maszyna.h"
#include "k1_menu.h"
#include "k1_uslugi.h"
#include "ustawienia.h"

#define KARTA_Y (seg_y() + 36) /* under the tabs */
#define WIERSZ_H 50
#define ZAKL_Y (seg_y() - 12)
#define ZAKL_H 36
#define UWAGA_H 20 /* the quiet lines under the card */
#define SEG_PW 196 /* "Pamięta | Zapomina" */
#define SEG_PH 28
#define PRZ_H 28
#define POLE_W 224
#define PRZEL_W 36 /* a switch (k1_przelacznik) */
#define PRZEL_H 20

static struct {
    int znane;
    int32_t pamietaja, wirtualizacja, dysk, dzialaja, grafika, mikrofon, pobrane; /* STREFY_GRAFIKA a, c, d */
    char nazwy[K1_STREFY_MAKS + 1][K1_STREFA_NAZWA_MAKS + 1];
} pr;
static int wybrana;           /* the tab: a session's zone number, 0: the first one */
static int edytowana, pytana; /* the session being renamed; the one "Wyczyść dane…" asks about */
static char nowa[K1_STREFA_NAZWA_MAKS + 1];
static size_t dl_nowej;
static char wiadomosc[120];
static int najechany = -1; /* a row of the question */
static int najechany_p = -1; /* the button under the pointer (P_*), a tab: P_LICZBA + its place */
static struct k1_komunikat filmy; /* the last FILMY_KARTA (typ 0: not yet) */
static struct k1_komunikat grafika; /* the last POSR_KARTA (typ 0: not yet) */

static void do_nadzorcy(struct k1_komunikat k)
{
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        k1_log(TAG, "przeglądarka: prośba do nadzorcy nie wysłana");
}

void przegladarka_odbierz(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_STREFY_STAN) {
        pr.znane = 1;
        pr.pamietaja = k->a, pr.wirtualizacja = k->b, pr.dysk = k->c, pr.dzialaja = k->d;
    } else if (k->typ == K1_KOM_STREFA_NAZWA) {
        const int32_t p[5] = { k->a, k->b, k->c, k->d, k->e }; /* checked: k1_strefa_nazwa_dobra */
        memcpy(pr.nazwy[k->obiekt], p, K1_STREFA_NAZWA_MAKS);
        pr.nazwy[k->obiekt][K1_STREFA_NAZWA_MAKS] = '\0';
    } else if (k->typ == K1_KOM_STREFY_GRAFIKA) {
        pr.grafika = k->a;
        pr.mikrofon = k->c;
        pr.pobrane = k->d;
    } else if (k->typ == K1_KOM_FILMY_KARTA) {
        filmy = *k;
    } else if (k->typ == K1_KOM_POSR_KARTA) {
        grafika = *k;
    } else if (k->typ == K1_KOM_STREFA_WYCZYSZCZONO) {
        snprintf(wiadomosc, sizeof wiadomosc, "%s",
                 k->a == K1_STREFA_WYCZ_OK      ? T("Dane sesji usunięte. Przy następnym otwarciu zacznie od nowa.")
                 : k->a == K1_STREFA_WYCZ_DZIALA ? T("Ta sesja jest otwarta. Zamknij jej okno i spróbuj jeszcze raz.")
                                                 : T("Nie udało się usunąć danych sesji."));
        k1_log(TAG, "przeglądarka: wyczyszczenie sesji %u — wynik %d", k->obiekt, (int)k->a);
    }
}

/* The session's name as the user sees it: their own, or K1's in the language in force ("General"). */
const char *przegladarka_nazwa(int nr)
{
    return k1_t_nazwa(pr.nazwy[nr], k1_strefa(nr)->sesja);
}

/* The sessions in their order: zone numbers; how many. */
static int sesje(int *nr)
{
    int n = 0;
    for (int z = 1; z <= K1_STREFY_MAKS; z++)
        if (pr.nazwy[z][0])
            nr[n++] = z;
    return n;
}

/* The session shown: the tab chosen, or the first one; 0: none. */
static int pokazana(void)
{
    int nr[K1_STREFY_MAKS], n = sesje(nr);
    for (int i = 0; i < n; i++)
        if (nr[i] == wybrana)
            return wybrana;
    return n > 0 ? nr[0] : 0;
}

static int pamieta(int nr)
{
    return (pr.pamietaja >> (nr - 1)) & 1;
}

static int dziala(int nr)
{
    return (pr.dzialaja >> (nr - 1)) & 1;
}

static int z_grafika(int nr)
{
    return (pr.grafika >> (nr - 1)) & 1;
}

static int z_mikrofonem(int nr)
{
    return (pr.mikrofon >> (nr - 1)) & 1;
}

static int od_razu(int nr) /* 0.28.5: its downloads go to Pobrane without a question */
{
    return (pr.pobrane >> (nr - 1)) & 1;
}

static int karta_umie(void) /* the switch works only where the card serves fast graphics (POSR_KARTA) */
{
    return grafika.typ != 0 && grafika.a == K1_POSR_KARTA_UMIE;
}

/* A row of the card, in their order. */
enum { W_NAZWA, W_PAMIEC, W_GRAFIKA, W_MIKROFON, W_POBRANE, W_DANE, W_LICZBA };
/* Where everything of the section is (P_*): the only layout. A switch takes a click anywhere in its row (w_wierszu). */
enum { P_KARTA, P_NAZWA, P_POLE, P_ZAPISZ, P_ANULUJ, P_SEGMENT, P_GRAFIKA, P_MIKROFON, P_POBRANE, P_WYCZYSC, P_LICZBA };
static void uklad(struct k1_przycisk p[P_LICZBA])
{
    const int32_t w = apl.szer - TRESC_X - 24, prawy = TRESC_X + w - 16, y = KARTA_Y;
    const int32_t prz = (WIERSZ_H - PRZ_H) / 2, przel = (WIERSZ_H - PRZEL_H) / 2;
    p[P_KARTA] = (struct k1_przycisk){ TRESC_X, y, w, W_LICZBA * WIERSZ_H, NULL, K1_PRZ_ZWYKLY };
    p[P_NAZWA] = (struct k1_przycisk){ prawy - 112, y + prz, 112, PRZ_H, T("Zmień nazwę"), K1_PRZ_NA_KARCIE };
    p[P_POLE] = (struct k1_przycisk){ TRESC_X + 12, y + prz - 2, POLE_W, PRZ_H + 4, NULL, K1_PRZ_ZWYKLY };
    p[P_ZAPISZ] = (struct k1_przycisk){ prawy - 188, y + prz, 90, PRZ_H, T("Zapisz"), K1_PRZ_GLOWNY };
    p[P_ANULUJ] = (struct k1_przycisk){ prawy - 90, y + prz, 90, PRZ_H, T("Anuluj"), K1_PRZ_ZWYKLY };
    p[P_SEGMENT] = (struct k1_przycisk){ prawy - SEG_PW, y + W_PAMIEC * WIERSZ_H + prz, SEG_PW, SEG_PH, NULL, K1_PRZ_ZWYKLY };
    for (int i = 0; i < 3; i++) /* W_GRAFIKA … W_POBRANE as P_GRAFIKA … P_POBRANE */
        p[P_GRAFIKA + i] = (struct k1_przycisk){ prawy - PRZEL_W, y + (W_GRAFIKA + i) * WIERSZ_H + przel, PRZEL_W, PRZEL_H,
                                                 NULL, K1_PRZ_ZWYKLY };
    p[P_WYCZYSC] = (struct k1_przycisk){ prawy - 120, y + W_DANE * WIERSZ_H + prz, 120, PRZ_H, T("Wyczyść dane…"),
                                         K1_PRZ_NA_KARCIE };
}

/* Tab i of n: a third of the row of tabs with three sessions. */
static struct k1_przycisk zakladka(int i, int n)
{
    const int32_t w = (apl.szer - TRESC_X - 24 - 8) / n;
    return (struct k1_przycisk){ TRESC_X + 4 + i * w, ZAKL_Y + 4, w, ZAKL_H - 8, NULL, K1_PRZ_ZWYKLY };
}

/* The tabs look as k1_segment, with the session's colour before its name; in the description "Sesja 2", never the name. */
static void zakladki(struct k1_obraz *o, const struct k1_motyw *m, const int *nr, int n)
{
    k1_zaokraglony(o, TRESC_X, (float)ZAKL_Y, (float)(apl.szer - TRESC_X - 24), ZAKL_H, 10, k1_kolor(m->zaznaczenie, 255));
    for (int i = 0; i < n; i++) {
        const struct k1_przycisk z = zakladka(i, n);
        const int ta = nr[i] == pokazana();
        const enum k1_cz cz = ta ? K1_CZ_TEKST_MOCNA : K1_CZ_TEKST;
        int32_t tw = k1_tekst_szer(cz, przegladarka_nazwa(nr[i])), x;
        char el[24];
        tw = tw > z.w - 40 ? z.w - 40 : tw;
        x = z.x + (z.w - tw - 18) / 2;
        if (ta || najechany_p == P_LICZBA + i)
            k1_zaokraglony(o, (float)z.x, (float)z.y, (float)z.w, (float)z.h, 6, k1_kolor(ta ? m->pole : m->najechanie, 255));
        if (ta)
            k1_obrys(o, (float)z.x, (float)z.y, (float)z.w, (float)z.h, 6, 1.0f, k1_kolor(m->tekst, 20));
        k1_kolo(o, (float)x + 5, (float)z.y + (float)z.h / 2, 5, k1_kolor(k1_strefa(nr[i])->kolor, 255));
        k1_tekst(o, cz, x + 18, z.y + z.h / 2 + 5, przegladarka_nazwa(nr[i]), k1_kolor(ta ? m->tekst : m->tekst2, 255), tw + 2);
        snprintf(el, sizeof el, "Sesja %d", nr[i]); /* k1: opis ekranu */
        k1_el(K1_EL_ZAKLADKA, el, z.x, z.y, z.w, z.h, ta ? K1_EL_WYBRANY : 0);
    }
}

/* Row w: its title, a quiet line under it, a rule above (not over the first one); `wolne`: the width of its control. */
static void wiersz(struct k1_obraz *o, const struct k1_motyw *m, int w, const char *tytul, const char *opis, int32_t wolne)
{
    const int32_t y = KARTA_Y + w * WIERSZ_H, szer = apl.szer - TRESC_X - 24 - 32 - wolne - 12;
    if (w > 0)
        k1_prostokat(o, TRESC_X + 16, y, apl.szer - TRESC_X - 24 - 32, 1, k1_kolor(m->linia, 255));
    k1_tekst(o, K1_CZ_TEKST, TRESC_X + 16, y + 21, tytul, k1_kolor(m->tekst, 255), szer);
    k1_tekst(o, K1_CZ_MALA, TRESC_X + 16, y + 39, opis, k1_kolor(m->tekst2, 255), szer);
}

static void przelacznik(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_przycisk *g, const char *el, int nr,
                        int wlaczony, int dostepny)
{
    char t[40];
    k1_przelacznik(o, m, g->x, g->y, dostepny && wlaczony, !dostepny);
    snprintf(t, sizeof t, "%s %d", el, nr);
    k1_el(K1_EL_PRZYCISK, t, g->x, g->y, g->w, g->h,
          (dostepny && wlaczony ? K1_EL_WYBRANY : 0) | (dostepny ? 0 : K1_EL_NIEDOSTEPNY));
}

/* What the card of this computer does for the sessions (ADR 0049 pkt 7, 0063): the line of "Szybka grafika i filmy". */
static void linia_grafiki(char *t, size_t n)
{
    char k[48];
    if (grafika.typ == 0 || grafika.a == K1_POSR_KARTA_SPRAWDZA)
        snprintf(t, n, T("Sprawdzam, czy karta graficzna obsługuje szybką grafikę…"));
    else if (grafika.a == K1_POSR_KARTA_BLAD)
        snprintf(t, n, T("Pośrednik grafiki nie ruszył (kod %d), rysuje procesor."), (int)grafika.b);
    else if (grafika.a == K1_POSR_KARTA_NIE && grafika.b == K1_POSR_NIE_MOST)
        snprintf(t, n, T("Szybka grafika na tej karcie jeszcze nie działa, rysuje procesor."));
    else if (grafika.a == K1_POSR_KARTA_NIE)
        snprintf(t, n, T("Karta tego komputera nie oddziela pracy stref."));
    else if (grafika.a != K1_POSR_KARTA_UMIE)
        snprintf(t, n, T("Ten komputer nie obsługuje szybkiej grafiki."));
    else if (filmy.typ != 0 && filmy.b == K1_FILMY_KARTA_UMIE && k1_filmy_nazwy(filmy.a, k, sizeof k) > 0)
        snprintf(t, n, T("Karta graficzna rysuje strony i rozpakowuje filmy: %s."), k);
    else
        snprintf(t, n, T("Strony rysuje karta graficzna zamiast procesora."));
}

static void karta(struct k1_obraz *o, const struct k1_motyw *m, int nr)
{
    static const char *const etykiety[] = { TS("Pamięta"), TS("Zapomina") };
    struct k1_przycisk p[P_LICZBA];
    const struct k1_przycisk *k = &p[P_KARTA], *s = &p[P_SEGMENT], *f = &p[P_POLE];
    const int stala = pr.dysk && pamieta(nr);
    char t[160];
    uklad(p);
    k1_zaokraglony(o, (float)k->x, (float)k->y, (float)k->w, (float)k->h, 10, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)k->x, (float)k->y, (float)k->w, (float)k->h, 10, 1.0f, k1_kolor(m->tekst, 20));
    if (edytowana == nr) {
        k1_zaokraglony(o, (float)f->x, (float)f->y, (float)f->w, (float)f->h, 8, k1_kolor(m->tlo, 255));
        k1_obrys(o, (float)f->x, (float)f->y, (float)f->w, (float)f->h, 8, 1.5f, k1_kolor(m->akcent, 255));
        k1_tekst(o, K1_CZ_TEKST_MOCNA, f->x + 10, f->y + 21, nowa, k1_kolor(m->tekst, 255), f->w - 20);
        k1_przycisk(o, m, &p[P_ZAPISZ], K1_CZ_MALA_MOCNA, 0, dl_nowej > 0);
        k1_przycisk(o, m, &p[P_ANULUJ], K1_CZ_MALA, 0, 1);
    } else {
        wiersz(o, m, W_NAZWA, T("Nazwa sesji"), przegladarka_nazwa(nr), p[P_NAZWA].w);
        k1_przycisk(o, m, &p[P_NAZWA], K1_CZ_MALA, najechany_p == P_NAZWA, 1);
    }
    wiersz(o, m, W_PAMIEC, T("Po zamknięciu"),
           !pr.dysk ? T("K1 działa bez dysku danych.")
           : stala  ? T("Zalogowania, zakładki i historia zostają.")
                    : T("Wszystko z tej sesji znika."), s->w);
    k1_segment(o, m, s->x, s->y, s->w, s->h, etykiety, 2, stala ? 0 : 1, -1);
    if (!pr.dysk) /* muted: nothing to choose */
        k1_zaokraglony(o, (float)s->x, (float)s->y, (float)s->w, (float)s->h, 8, k1_kolor(m->pole, 130));
    linia_grafiki(t, sizeof t);
    wiersz(o, m, W_GRAFIKA, T("Szybka grafika i filmy"), t, PRZEL_W);
    przelacznik(o, m, &p[P_GRAFIKA], "Szybka grafika", nr, z_grafika(nr), karta_umie()); /* k1: opis ekranu */
    wiersz(o, m, W_MIKROFON, T("Mikrofon"), T("Strony tej sesji mogą o niego poprosić."), PRZEL_W);
    przelacznik(o, m, &p[P_MIKROFON], "Mikrofon", nr, z_mikrofonem(nr), 1); /* k1: opis ekranu */
    wiersz(o, m, W_POBRANE, POBRANE_NAPIS,
           pamieta(nr) ? T("Pliki trafiają do folderu Pobrane bez pytania.") : T("Ta sesja zapomina, więc K1 pyta o każdy plik."),
           PRZEL_W);
    przelacznik(o, m, &p[P_POBRANE], "Pobrane", nr, od_razu(nr), pamieta(nr)); /* k1: opis ekranu */
    wiersz(o, m, W_DANE, T("Dane sesji"),
           dziala(nr) && pr.dysk ? T("Najpierw zamknij okno tej sesji.") : T("Usuwa zalogowania, zakładki i historię."), p[P_WYCZYSC].w);
    k1_przycisk(o, m, &p[P_WYCZYSC], K1_CZ_MALA, najechany_p == P_WYCZYSC, pr.dysk && !dziala(nr)); /* no K1-DANE: nothing kept */
}

/* Quiet line nr `i` under the card. */
static void uwaga(struct k1_obraz *o, const struct k1_motyw *m, int i, const char *t)
{
    const int32_t y = KARTA_Y + W_LICZBA * WIERSZ_H + 10 + i * UWAGA_H;
    k1_ikona(o, K1_IK_INFO, TRESC_X, (float)y, 16, k1_kolor(m->tekst3, 255));
    k1_tekst(o, K1_CZ_MALA, TRESC_X + 22, y + 13, t, k1_kolor(m->tekst2, 255), apl.szer - TRESC_X - 46);
}

/* "Wyczyść dane…": the question in a window of przybornik (the one of dragging files), in the middle of the card. */
enum { PY_WYCZYSC = 1, PY_ANULUJ };
static void pytanie(struct k1_menu *q, int32_t *x, int32_t *y)
{
    char t[96];
    snprintf(t, sizeof t, T("Wyczyścić dane sesji %s?"), przegladarka_nazwa(pytana));
    k1_menu_zacznij(q, K1_MENU_SZER_PYTANIE);
    k1_menu_tekst(q, t)->mocna = 1;
    k1_menu_tekst(q, T("Zalogowania, zakładki i historia tej sesji znikną. Inne sesje zostają bez zmian."));
    k1_menu_kreska(q);
    k1_menu_dodaj(q, T("Wyczyść dane"), PY_WYCZYSC, 0)->mocna = 1;
    k1_menu_dodaj(q, T("Anuluj"), PY_ANULUJ, 0);
    *x = TRESC_X + (apl.szer - TRESC_X - 24 - K1_MENU_SZER_PYTANIE) / 2;
    *y = KARTA_Y + 40;
}

void przegladarka_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    int nr[K1_STREFY_MAKS], n = sesje(nr), ta = pokazana(), u = 0;
    naglowek(o, m, T("Przeglądarka"));
    if (n == 0) {
        k1_tekst(o, K1_CZ_TEKST, TRESC_X, seg_y() + 16, pr.znane ? T("Ta wersja K1 nie ma przeglądarki.") : T("Czekam na K1…"),
                 k1_kolor(m->tekst2, 255), 0);
        return;
    }
    zakladki(o, m, nr, n);
    karta(o, m, ta);
    if (pr.znane && !pr.wirtualizacja)
        uwaga(o, m, u++, k1_maszyna_wirtualna()
                             ? T("Sesje nie ruszą: włącz wirtualizację w ustawieniach maszyny.")
                             : T("Wirtualizacja wyłączona, sesje nie ruszą. Włącz ją w BIOS-ie."));
    else if (dziala(ta))
        uwaga(o, m, u++, T("Sesja jest otwarta. Zmiany zadziałają od następnego otwarcia."));
    if (wiadomosc[0])
        uwaga(o, m, u, wiadomosc);
    if (pytana) {
        struct k1_menu q;
        int32_t x, y;
        pytanie(&q, &x, &y);
        k1_cien(o, (float)x, (float)y, (float)q.szer, (float)k1_menu_wys(&q), 12, 4, 16, 60);
        k1_menu_rysuj(o, m, &q, x, y, najechany);
    }
}

/* The name typed: zero padded, checked as nadzorca will check it. */
static void zapisz_nazwe(void)
{
    const struct k1_strefa_opis *z = k1_strefa(edytowana);
    char t[K1_STREFA_NAZWA_MAKS] = { 0 };
    int32_t p[5];
    memcpy(t, nowa, dl_nowej);
    if (strncmp(t, k1_t(z->sesja), sizeof t) == 0) { /* K1's own name left as it was: it stays its name in both languages */
        memset(t, 0, sizeof t);
        memcpy(t, z->sesja, strnlen(z->sesja, sizeof t)); /* k1: bez tłumaczenia — the table's own */
    }
    if (!k1_strefa_nazwa_dobra(t)) {
        snprintf(wiadomosc, sizeof wiadomosc, T("Takiej nazwy nie można użyć (bez spacji na początku i końcu)."));
        return;
    }
    memcpy(p, t, sizeof p);
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_NAZWA, (uint32_t)edytowana, p[0], p[1], p[2], p[3], p[4]));
    memcpy(pr.nazwy[edytowana], t, sizeof t); /* at once; nadzorca sends it back */
    k1_log(TAG, "przeglądarka: nowa nazwa sesji %d", edytowana);
    edytowana = 0;
    wiadomosc[0] = '\0';
}

/* A click while the question is open: its rows, or anywhere else — "Anuluj". */
static int klik_pytania(int32_t x, int32_t y)
{
    struct k1_menu q;
    int32_t qx, qy;
    int w;
    pytanie(&q, &qx, &qy);
    w = k1_menu_pod(&q, x - qx, y - qy);
    if (w >= 0 && q.p[w].akcja == PY_WYCZYSC) {
        k1_log(TAG, "przeglądarka: wyczyść dane sesji %d", pytana);
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_WYCZYSC, (uint32_t)pytana, 0, 0, 0, 0, 0));
    } else {
        k1_log(TAG, "przeglądarka: pytanie — Anuluj");
    }
    pytana = 0, najechany = -1;
    k1_apl_odswiez(&apl);
    return 1;
}

static void loguj_pytanie(void)
{
    struct k1_menu q;
    char buf[200];
    int32_t x, y;
    pytanie(&q, &x, &y);
    k1_menu_opis(&q, x, y, buf, sizeof buf); /* the rows only: the title with the session's name is not one */
    k1_log(TAG, "przeglądarka: pytanie o sesję %d: %s", pytana, buf);
}

/* A switch of session z clicked: at once here; nadzorca sends it back. */
static void przelacz(int z, int ktory, int32_t *bity, const char *log)
{
    int g = !((*bity >> (z - 1)) & 1);
    k1_log(TAG, "przeglądarka: sesja %d — %s: %d", z, log, g);
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_GRAFIKA, (uint32_t)z, g, ktory, 0, 0, 0));
    *bity = g ? *bity | 1 << (z - 1) : *bity & ~(1 << (z - 1));
}

/* A click anywhere in row w of the card. */
static int w_wierszu(int w, int32_t x, int32_t y)
{
    return x >= TRESC_X && x < apl.szer - 24 && y >= KARTA_Y + w * WIERSZ_H && y < KARTA_Y + (w + 1) * WIERSZ_H;
}

/* A click on the card of session z: 1 = handled. */
static int klik_karty(int z, int32_t x, int32_t y)
{
    struct k1_przycisk p[P_LICZBA];
    int s;
    uklad(p);
    if (edytowana == z) {
        if (k1_przycisk_pod(&p[P_ZAPISZ], 1, x, y) == 0 && dl_nowej > 0)
            return zapisz_nazwe(), 1;
        if (k1_przycisk_pod(&p[P_ANULUJ], 1, x, y) == 0)
            return edytowana = 0, 1;
    } else if (k1_przycisk_pod(&p[P_NAZWA], 1, x, y) == 0) {
        edytowana = z;
        dl_nowej = strnlen(przegladarka_nazwa(z), K1_STREFA_NAZWA_MAKS);
        memcpy(nowa, przegladarka_nazwa(z), dl_nowej);
        nowa[dl_nowej] = '\0';
        return 1;
    }
    if (pr.dysk && !dziala(z) && k1_przycisk_pod(&p[P_WYCZYSC], 1, x, y) == 0) {
        pytana = z, najechany = -1;
        wiadomosc[0] = '\0';
        k1_apl_odswiez(&apl);
        loguj_pytanie();
        return 1;
    }
    if (karta_umie() && w_wierszu(W_GRAFIKA, x, y))
        return przelacz(z, K1_PRZEL_GRAFIKA, &pr.grafika, "szybka grafika"), 1; /* k1: napis do logu */
    if (w_wierszu(W_MIKROFON, x, y))
        return przelacz(z, K1_PRZEL_MIKROFON, &pr.mikrofon, "mikrofon"), 1; /* k1: napis do logu */
    if (pamieta(z) && w_wierszu(W_POBRANE, x, y))
        return przelacz(z, K1_PRZEL_POBRANE, &pr.pobrane, "pobrane od razu w Plikach"), 1; /* k1: napis do logu */
    if ((s = k1_segment_trafienie(p[P_SEGMENT].x, p[P_SEGMENT].y, SEG_PW, SEG_PH, 2, x, y)) >= 0 && pr.dysk) {
        int t = s == 0 ? K1_STALA : K1_JEDNORAZOWA;
        k1_log(TAG, "przeglądarka: sesja %d %s", z, t == K1_STALA ? "pamięta" : "zapomina");
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_TRWALOSC, (uint32_t)z, t, 0, 0, 0, 0));
        pr.pamietaja = t == K1_STALA ? pr.pamietaja | 1 << (z - 1) : pr.pamietaja & ~(1 << (z - 1));
        return 1;
    }
    return 0;
}

/* The tab under (x, y): its place, or -1. */
static int zakladka_pod(int n, int32_t x, int32_t y)
{
    for (int i = 0; i < n; i++) {
        const struct k1_przycisk z = zakladka(i, n);
        if (k1_przycisk_pod(&z, 1, x, y) == 0)
            return i;
    }
    return -1;
}

int przegladarka_klik(int32_t x, int32_t y)
{
    int nr[K1_STREFY_MAKS], n = sesje(nr), i;
    if (pytana)
        return klik_pytania(x, y);
    if (n == 0)
        return 0;
    if ((i = zakladka_pod(n, x, y)) >= 0) {
        edytowana = 0; /* a name half typed goes, as with Anuluj */
        wiadomosc[0] = '\0';
        wybrana = nr[i];
        k1_log(TAG, "przeglądarka: zakładka sesji %d", wybrana);
    } else if (!klik_karty(pokazana(), x, y)) {
        return 0;
    }
    return k1_apl_odswiez(&apl), 1;
}

/* What lights up under (x, y): P_NAZWA, P_WYCZYSC, a tab not chosen (P_LICZBA + its place), or -1. */
static int pod_wskaznikiem(int32_t x, int32_t y)
{
    int nr[K1_STREFY_MAKS], n = sesje(nr), i;
    struct k1_przycisk p[P_LICZBA];
    uklad(p);
    if (n == 0)
        return -1;
    if ((i = zakladka_pod(n, x, y)) >= 0)
        return nr[i] == pokazana() ? -1 : P_LICZBA + i;
    if (edytowana == 0 && k1_przycisk_pod(&p[P_NAZWA], 1, x, y) == 0)
        return P_NAZWA;
    return pr.dysk && !dziala(pokazana()) && k1_przycisk_pod(&p[P_WYCZYSC], 1, x, y) == 0 ? P_WYCZYSC : -1;
}

/* The pointer over the question (its row lights up), a tab or a button of the card; 1 = redraw. */
int przegladarka_najechanie(int32_t x, int32_t y)
{
    struct k1_menu q;
    int32_t qx, qy;
    int w = -1;
    if (pytana) {
        pytanie(&q, &qx, &qy);
        w = x < 0 ? -1 : k1_menu_pod(&q, x - qx, y - qy);
    }
    int b = pytana || x < 0 ? -1 : pod_wskaznikiem(x, y);
    if (w == najechany && b == najechany_p)
        return 0;
    najechany = w;
    najechany_p = b;
    return 1;
}

int przegladarka_klawisz(unsigned kod, int wartosc, unsigned mody)
{
    if (wartosc == 0 || (edytowana == 0 && pytana == 0))
        return 0;
    if (pytana && kod == KEY_ESC)
        pytana = 0, najechany = -1;
    else if (pytana)
        return 0;
    else if (kod == KEY_ESC)
        edytowana = 0;
    else if (kod == KEY_ENTER || kod == KEY_KPENTER)
        zapisz_nazwe();
    else if (!k1_pole_klawisz(nowa, &dl_nowej, K1_STREFA_NAZWA_MAKS, kod, mody))
        return 0;
    k1_apl_odswiez(&apl);
    return 1;
}

void przegladarka_zamknij(void)
{
    edytowana = pytana = 0;
    najechany = -1;
    wiadomosc[0] = '\0';
}

/* For the tests (never the names: the user's text); the tabs, buttons and switches are in the screen's description. */
void przegladarka_loguj(void)
{
    int nr[K1_STREFY_MAKS], n = sesje(nr);
    char buf[400];
    size_t d = 0;
    for (int i = 0; i < n && d < sizeof buf - 80; i++) {
        /* k1: napis do logu */
        d += (size_t)snprintf(buf + d, sizeof buf - d, "%s%d %s, grafika %d, mikrofon %d, pobrane %d", i ? "; " : "", nr[i],
                              pamieta(nr[i]) ? "pamięta" : "zapomina", z_grafika(nr[i]), z_mikrofonem(nr[i]), od_razu(nr[i]));
    }
    k1_log(TAG,
           "przeglądarka: sesje %d (dane na dysku %d, wirtualizacja %d, karta a filmy: stan %d, kodeki 0x%x, kod %d, "
           "szybka grafika: stan %d, kod %d): %s",
           n, (int)pr.dysk, (int)pr.wirtualizacja, filmy.typ ? (int)filmy.b : -1, (unsigned)filmy.a, (int)filmy.c,
           grafika.typ ? (int)grafika.a : -1, (int)grafika.b, n ? buf : "brak");
}

/* Ctrl+V into a session's new name */
int przegladarka_wklej(const char *t, size_t n)
{
    if (edytowana == 0)
        return 0;
    k1_pole_wklej(nowa, &dl_nowej, K1_STREFA_NAZWA_MAKS, t, n);
    k1_apl_odswiez(&apl);
    return 1;
}
