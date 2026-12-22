/* K1 Ustawienia — Bateria → Zasilanie (ADR 0096, #123): the power plan and whether the second graphics card may sleep,
 * each chosen from a dropdown list (k1_lista, as in Ekran), and what every graphics card does now — a sleeping one too.
 * nadzorca sends the state (ENERGIA_STAN, ZASOBY_KARTY, ZASOBY_KARTA_STAN) and does the work (energia.c); a choice goes
 * to it as ENERGIA_USTAW. A computer without a battery shows the same content as the section "Zasilanie" (bateria.c).
 * Part of Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "../zasoby/modele.h"
#include "k1_energia.h"
#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_lista.h"
#include "k1_log.h"
#include "ustawienia.h"

#define POLE_W 340 /* "Automatyczny (zrównoważony)" with "zalecany" beside it */
#define PODPIS_Y 14
#define POLE_Y 24
#define WSKAZOWKA_Y (POLE_Y + K1_LISTA_POLE_H + 22)
#define PLAN_H 116 /* the plan: a caption, the list, two lines of hint and the gap */
#define DRUGA_H 98 /* the second card: one line of hint */
#define KARTA_H 40 /* a card: its name, what it does */

static struct k1_lista plan, druga;
static struct k1_komunikat stan; /* ENERGIA_STAN; typ 0: not yet */
static struct {
    int32_t producent, urzadzenie, rewizja;
    int stan, powod;
} karty[K1_ZASOBY_KARTY_MAKS];
static int ile_kart;

static const char *nazwa_planu(int p)
{
    return p == K1_PLAN_OSZCZEDNY    ? T("Oszczędzanie energii")
           : p == K1_PLAN_WYDAJNOSC ? T("Wysoka wydajność")
                                    : T("Zrównoważony");
}

void bateria_zasilanie_odbierz(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_ENERGIA_STAN) {
        if (stan.typ == 0 || stan.a != k->a || stan.b != k->b || stan.c != k->c || stan.d != k->d || stan.e != k->e)
            k1_log(TAG, "zasilanie: plan %d, w mocy %d, usypianie drugiej karty %d, kart %d, możliwości %d", (int)k->a,
                   (int)k->b, (int)k->c, (int)k->d, (int)k->e);
        stan = *k;
    } else if (k->typ == K1_KOM_ZASOBY_KARTY) {
        karty[k->a].producent = k->b, karty[k->a].urzadzenie = k->c, karty[k->a].rewizja = k->d;
        ile_kart = k->e;
    } else {
        karty[k->a].stan = k->b, karty[k->a].powod = k->c;
    }
}

/* What the plan in force does on this computer, in two lines. */
static void opis_planu(char *a, size_t na, char *b, size_t nb)
{
    int fl = stan.e, proc = (fl & (K1_ENERGIA_FL_CPU | K1_ENERGIA_FL_TURBO)) != 0, p = stan.b;
    b[0] = '\0';
    if (!proc && !(fl & K1_ENERGIA_FL_PROFIL)) {
        snprintf(a, na, T("Ten komputer nie daje sterować procesorem ani wentylatorami."));
        snprintf(b, nb, T("Plan „Oszczędzanie energii” ogranicza okna sesji do 60 klatek na sekundę."));
    } else if (p == K1_PLAN_OSZCZEDNY) {
        snprintf(a, na, "%s%s.",
                 fl & K1_ENERGIA_FL_TURBO ? T("Procesor nie przyspiesza ponad zwykłą prędkość")
                 : proc                   ? T("Procesor oszczędza prąd")
                                          : T("Laptop pracuje cicho"),
                 proc && (fl & K1_ENERGIA_FL_PROFIL) ? T(", laptop pracuje ciszej") : "");
        snprintf(b, nb, T("Okna sesji rysują najwyżej 60 klatek na sekundę."));
    } else if (p == K1_PLAN_WYDAJNOSC) {
        snprintf(a, na, T("Procesor jest zawsze gotowy na pełną prędkość."));
        snprintf(b, nb, T("Komputer jest cieplejszy i głośniejszy, a bateria starcza na krócej."));
    } else {
        snprintf(a, na, T("Procesor przyspiesza, gdy trzeba, i zwalnia, gdy nic się nie dzieje."));
    }
}

static void przygotuj_listy(int32_t y)
{
    char t[sizeof plan.p[0].tekst];
    if (plan.nazwa == NULL) {
        k1_lista_zacznij(&plan, T("Plan zasilania"), TRESC_X, 0, POLE_W);
        k1_lista_zacznij(&druga, T("Druga karta graficzna"), TRESC_X, 0, POLE_W);
    }
    plan.y = y + POLE_Y;
    druga.y = y + PLAN_H + POLE_Y;
    k1_lista_wiersze(&plan);
    if (stan.a == K1_PLAN_AUTO)
        snprintf(t, sizeof t, T("Automatyczny (%s)"), stan.b == K1_PLAN_OSZCZEDNY ? T("oszczędza") : T("zrównoważony"));
    else
        snprintf(t, sizeof t, T("Automatyczny"));
    snprintf(k1_lista_dodaj(&plan, t, K1_PLAN_AUTO)->dopisek, sizeof plan.p[0].dopisek, T("zalecany"));
    for (int p = K1_PLAN_OSZCZEDNY; p <= K1_PLAN_MAKS; p++)
        k1_lista_dodaj(&plan, nazwa_planu(p), p);
    k1_lista_wybierz(&plan, stan.a);
    k1_lista_wiersze(&druga);
    k1_lista_dodaj(&druga, T("Śpi, gdy nie jest potrzebna"), K1_GPU_SEN_AUTO);
    k1_lista_dodaj(&druga, T("Zawsze gotowa"), K1_GPU_SEN_AKTYWNA);
    k1_lista_wybierz(&druga, stan.c);
}

static void rysuj_karty(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    int32_t szer = apl.szer - TRESC_X - 24;
    int n = ile_kart;
    char nazwa[96];
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + PODPIS_Y, n > 1 ? T("Karty graficzne") : T("Karta graficzna"), k1_kolor(m->tekst2, 255), 0);
    zmienne("Karty graficzne teraz", y + PODPIS_Y + 6, (n + 1) * KARTA_H);
    y += PODPIS_Y + 24;
    for (int i = 0; i < n; i++, y += KARTA_H) {
        if (!model_karty(nazwa, sizeof nazwa, (uint16_t)karty[i].producent, (uint16_t)karty[i].urzadzenie,
                         (uint8_t)karty[i].rewizja))
            snprintf(nazwa, sizeof nazwa, T("Karta graficzna"));
        k1_tekst(o, K1_CZ_TEKST, TRESC_X, y, nazwa, k1_kolor(m->tekst, 255), szer);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 18, karta_opis_stanu(karty[i].stan, karty[i].powod), k1_kolor(m->tekst2, 255), szer);
    }
    if (stan.e & K1_ENERGIA_FL_ECO) {
        k1_tekst(o, K1_CZ_TEKST, TRESC_X, y, T("Druga karta graficzna"), k1_kolor(m->tekst, 255), szer);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 18, T("Odłączona: Windows włączył tryb „Eco” laptopa i tylko on może go wyłączyć"),
                 k1_kolor(m->tekst2, 255), szer);
    }
}

void bateria_zasilanie_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    char a[128], b[128];
    if (stan.typ == 0) {
        k1_tekst(o, K1_CZ_TEKST, TRESC_X, y + 16, T("Czekam na dane…"), k1_kolor(m->tekst2, 255), 0);
        return;
    }
    przygotuj_listy(y);
    opis_planu(a, sizeof a, b, sizeof b);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + PODPIS_Y, T("Plan zasilania"), k1_kolor(m->tekst2, 255), 0);
    k1_lista_pole(o, m, &plan);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + WSKAZOWKA_Y, a, k1_kolor(m->tekst3, 255), 0);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + WSKAZOWKA_Y + 18, b, k1_kolor(m->tekst3, 255), 0);
    y += PLAN_H;
    if (stan.d >= 2) {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + PODPIS_Y, T("Druga karta graficzna"), k1_kolor(m->tekst2, 255), 0);
        k1_lista_pole(o, m, &druga);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + WSKAZOWKA_Y, T("Śpiąca karta prawie nie bierze prądu i budzi się sama."),
                 k1_kolor(m->tekst3, 255), 0);
        y += DRUGA_H;
    }
    rysuj_karty(o, m, y);
    k1_lista_panel(o, m, &plan, apl.wys);
    if (stan.d >= 2)
        k1_lista_panel(o, m, &druga, apl.wys);
}

int bateria_zasilanie_otwarta(void)
{
    return plan.otwarta || druga.otwarta;
}

int bateria_zasilanie_najechanie(int32_t x, int32_t y)
{
    int r;
    if (stan.typ == 0 || plan.nazwa == NULL)
        return 0;
    r = k1_lista_najechanie(&plan, x, y, apl.wys) != K1_LW_NIC;
    return (stan.d >= 2 && k1_lista_najechanie(&druga, x, y, apl.wys) != K1_LW_NIC) || r;
}

/* A click for list `l`, whose choice changes `co` (K1_ENERGIA_CO_*); 1 = taken. */
static int klik_listy(struct k1_lista *l, int co, int32_t teraz, int32_t x, int32_t y)
{
    int nowa = 0;
    enum k1_lista_wynik w = k1_lista_klik(l, x, y, apl.wys, &nowa);
    if (w == K1_LW_NIC)
        return 0;
    if (w == K1_LW_WYBRANA && nowa != teraz) { /* the field changes when nadzorca answers with a new state */
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_ENERGIA_USTAW, 0, co, nowa, 0, 0, 0);
        if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) == 0)
            k1_log(TAG, "zasilanie: %s → %d", l->nazwa, nowa);
    }
    k1_apl_odswiez(&apl);
    return 1;
}

int bateria_zasilanie_klik(int32_t x, int32_t y)
{
    if (stan.typ == 0 || plan.nazwa == NULL)
        return 0;
    if (druga.otwarta)
        return klik_listy(&druga, K1_ENERGIA_CO_GPU, stan.c, x, y);
    return klik_listy(&plan, K1_ENERGIA_CO_PLAN, stan.a, x, y) ||
           (stan.d >= 2 && klik_listy(&druga, K1_ENERGIA_CO_GPU, stan.c, x, y));
}

int bateria_zasilanie_przewin(int32_t x, int32_t y, int wiersze)
{
    struct k1_lista *l = plan.otwarta ? &plan : &druga;
    return l->otwarta && k1_lista_przewin(l, x, y, wiersze, apl.wys) != K1_LW_NIC;
}

int bateria_zasilanie_zamknij(void)
{
    int a = k1_lista_zamknij(&plan) != K1_LW_NIC, b = k1_lista_zamknij(&druga) != K1_LW_NIC;
    return a || b;
}
