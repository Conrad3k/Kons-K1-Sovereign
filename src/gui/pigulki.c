/* K1 gui — the notifications on the screen (0.32.0, ADR 0128; the owner's choice: sketch C): pills at the top right under
 * the bar — the source's icon, the session's dot, the title. Under the pointer a pill becomes the card: where it is from
 * and when, the title, two lines, × — and for a new version of K1 "Później" and "Zainstaluj". The older one stands higher,
 * so a new one moves none of them; while the pointer is there nothing comes, goes or closes. One surface for all, only
 * while there is something: its empty pixels let clicks through (ekran). It never ends a session's full screen and is
 * never over the password screen: what comes then waits under the bell. While a popover of the bar is open they hide. */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_menu.h"
#include "k1_teraz.h"
#include "powiadomienia.h"

#define SZER 360
#define PIG_H 34
#define PRZERWA 10
#define PAD 16
#define LINIA 18
#define KARTA_MAKS 148
#define WYS (POWIAD_PIGULEK * KARTA_MAKS + (POWIAD_PIGULEK - 1) * PRZERWA)
#define Y_EKRANU (K1_PASEK_GORNY + 8)
#define PO_WYJSCIU_S 4.0

struct k1_powierzchnia pigulki;
static int jest;      /* the surface is there */
static int nad;       /* the pointer is over a pill or a card */
static int zaslonione; /* a popover of the bar is open */
static int naj = -1, naj_przycisk = -1; /* the one under the pointer (its place on the list); the button of its card */

enum { C_ZAMKNIJ = 0, C_GLOWNY, C_DRUGI, C_PRZYCISKOW };

static struct miejsce {
    int i;              /* its place on the list */
    int32_t x, y, w, h; /* in the surface without its margin */
} m_na[POWIAD_PIGULEK];
static int n_na;

static int linii_tresci(const struct powiad_slowa *s)
{
    int n = s->tresc[0] ? k1_zawin(s->tresc, SZER - 2 * PAD, K1_CZ_MALA, NULL, NULL) : 0;
    return s->druga[0] ? (n > 0) + 1 : n > 2 ? 2 : n;
}

static int32_t wys_karty(const struct powiad *p, const struct powiad_slowa *s)
{
    return 68 + LINIA * linii_tresci(s) + (p->skad == POWIAD_OD_K1 ? 44 : 0);
}

static int32_t szer_pigulki(const struct powiad_slowa *s)
{
    int32_t w = 14 + 16 + 8 + (s->kropka ? 13 : 0) + k1_tekst_szer(K1_CZ_MALA_MOCNA, s->tytul) + PAD;
    return w > SZER ? SZER : w;
}

/* Where each one stands: the older the higher, at the right edge. */
static void uloz(void)
{
    int idx[POWIAD_PIGULEK];
    int32_t y = 0;
    n_na = powiad_na_ekranie(&powiadomienia, idx);
    for (int j = 0; j < n_na; j++) {
        const struct powiad *p = &powiadomienia.p[idx[n_na - 1 - j]];
        struct powiad_slowa s;
        powiad_slowa(p, &s);
        m_na[j].i = idx[n_na - 1 - j];
        m_na[j].w = p->karta ? SZER : szer_pigulki(&s);
        m_na[j].h = p->karta ? wys_karty(p, &s) : PIG_H;
        m_na[j].x = SZER - m_na[j].w;
        m_na[j].y = y;
        y += m_na[j].h + PRZERWA;
    }
}

/* The buttons of the card at m (surface coordinates): × for all, "Zainstaluj" and "Później" for K1's. */
static void przyciski(const struct miejsce *m, struct k1_przycisk p[C_PRZYCISKOW])
{
    int k1 = powiadomienia.p[m->i].skad == POWIAD_OD_K1;
    int32_t x = MARG + m->x, dol = MARG + m->y + m->h - 44;
    p[C_ZAMKNIJ] = (struct k1_przycisk){ x + SZER - 36, MARG + m->y + 8, 28, 28, "", K1_PRZ_CICHY };
    p[C_GLOWNY] = (struct k1_przycisk){ 0, dol, 0, k1 ? 32 : 0, T("Zainstaluj"), K1_PRZ_GLOWNY };
    p[C_DRUGI] = (struct k1_przycisk){ 0, dol, 0, k1 ? 32 : 0, T("Później"), K1_PRZ_CICHY };
    for (int i = C_GLOWNY; i <= C_DRUGI; i++)
        p[i].w = k1_tekst_szer(K1_CZ_MALA_MOCNA, p[i].etykieta) + 24;
    p[C_GLOWNY].x = x + SZER - PAD - p[C_GLOWNY].w;
    p[C_DRUGI].x = p[C_GLOWNY].x - 8 - p[C_DRUGI].w;
}

/* ---- drawing ---- */

static void tlo(struct k1_obraz *o, const struct k1_motyw *m, const struct miejsce *z, float r)
{
    const float x = (float)(MARG + z->x), y = (float)(MARG + z->y), w = (float)z->w, h = (float)z->h;
    k1_cien(o, x, y, w, h, r, 4, 16, 60);
    k1_zaokraglony(o, x, y, w, h, r, k1_kolor(m->tlo, m->panel_alfa));
    k1_obrys(o, x, y, w, h, r, 1.0f, k1_kolor(m->tekst, 22));
}

void powiad_naglowek(struct k1_obraz *o, const struct k1_motyw *m, const struct powiad_slowa *s, int32_t x, int32_t y,
                     int32_t prawa)
{
    int32_t tx = x + 24, cw = s->czas[0] ? k1_tekst_szer(K1_CZ_MALA, s->czas) : 0;
    k1_ikona(o, s->ikona, (float)x, (float)y - 12, 16, k1_kolor(s->kropka ? m->tekst2 : m->akcent_tekst, 255));
    if (s->kropka) {
        k1_kolo(o, (float)tx + 3.5f, (float)y - 4, 3.5f, k1_kolor(s->kropka, 255));
        tx += 13;
    }
    k1_tekst(o, K1_CZ_MALA, tx, y, s->skad, k1_kolor(m->tekst2, 255), prawa - cw - 8 - tx);
    k1_tekst(o, K1_CZ_MALA, prawa - cw, y, s->czas, k1_kolor(m->tekst3, 255), 0);
    if (cw > 0)
        k1_el(K1_EL_ZMIENNE, "Czas", prawa - 48, y - 14, 48, 20, 0); /* k1: opis ekranu */
}

struct tresc {
    struct k1_obraz *o;
    int32_t x, y;
    int linii;       /* the last of them takes the rest of the text, cut with "…" */
    uint32_t kolor;
    const char *reszta;
};

static void linia(const char *t, int nr, void *v)
{
    struct tresc *r = v;
    if (nr >= r->linii)
        return;
    if (nr == r->linii - 1) {
        k1_tekst(r->o, K1_CZ_MALA, r->x, r->y + nr * LINIA, r->reszta, r->kolor, SZER - 2 * PAD);
        return;
    }
    k1_tekst(r->o, K1_CZ_MALA, r->x, r->y + nr * LINIA, t, r->kolor, SZER - 2 * PAD);
    r->reszta += strlen(t);
    while (*r->reszta == ' ')
        r->reszta++;
}

static void karta(struct k1_obraz *o, const struct k1_motyw *m, const struct miejsce *z, const struct powiad_slowa *s)
{
    struct k1_przycisk p[C_PRZYCISKOW];
    int32_t x = MARG + z->x + PAD, y = MARG + z->y;
    struct tresc t = { o, x, y + 70, s->druga[0] ? 1 : 2, k1_kolor(m->tekst2, 255), s->tresc };
    int ja = naj == z->i;
    tlo(o, m, z, 14);
    powiad_naglowek(o, m, s, x, y + 26, MARG + SZER - 40);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x, y + 50, s->tytul, k1_kolor(m->tekst, 255), SZER - 2 * PAD);
    k1_zawin(s->tresc, SZER - 2 * PAD, K1_CZ_MALA, linia, &t);
    if (s->druga[0])
        k1_tekst(o, K1_CZ_MALA, x, y + 70 + (s->tresc[0] ? LINIA : 0), s->druga, k1_kolor(m->tekst2, 255), SZER - 2 * PAD);
    przyciski(z, p);
    if (ja && naj_przycisk == C_ZAMKNIJ)
        k1_zaokraglony(o, (float)p[C_ZAMKNIJ].x, (float)p[C_ZAMKNIJ].y, 28, 28, 8, k1_kolor(m->najechanie, 255));
    k1_ikona(o, K1_IK_ZAMKNIJ, (float)p[C_ZAMKNIJ].x + 6, (float)p[C_ZAMKNIJ].y + 6, 16, k1_kolor(m->tekst2, 255));
    k1_el(K1_EL_PRZYCISK, "Zamknij", p[C_ZAMKNIJ].x, p[C_ZAMKNIJ].y, 28, 28, 0); /* k1: opis ekranu */
    for (int i = C_GLOWNY; i <= C_DRUGI && p[i].h > 0; i++)
        k1_przycisk(o, m, &p[i], K1_CZ_MALA_MOCNA, ja && naj_przycisk == i, 1);
}

static void pigulka(struct k1_obraz *o, const struct k1_motyw *m, const struct miejsce *z, const struct powiad_slowa *s)
{
    int32_t x = MARG + z->x, y = MARG + z->y, tx = x + 38;
    tlo(o, m, z, PIG_H / 2.0f);
    k1_ikona(o, s->ikona, (float)x + 14, (float)y + 9, 16, k1_kolor(s->kropka ? m->tekst2 : m->akcent_tekst, 255));
    if (s->kropka) {
        k1_kolo(o, (float)tx + 3.5f, (float)y + 17, 3.5f, k1_kolor(s->kropka, 255));
        tx += 13;
    }
    k1_tekst(o, K1_CZ_MALA_MOCNA, tx, y + 21, s->tytul, k1_kolor(m->tekst, 255), x + z->w - PAD - tx);
}

void rysuj_pigulki(void)
{
    struct k1_obraz *o = jest ? k1_pow_rysuj(&pigulki) : NULL;
    if (o == NULL)
        return;
    k1_el_od_nowa(&pigulki, "Powiadomienia"); /* k1: opis ekranu — never their text */
    k1_wyczysc(o, 0);
    uloz();
    for (int j = 0; j < n_na; j++) {
        const struct powiad *p = &powiadomienia.p[m_na[j].i];
        struct powiad_slowa s;
        char el[24];
        powiad_slowa(p, &s);
        snprintf(el, sizeof el, "Powiadomienie %d", j + 1); /* k1: opis ekranu */
        k1_el(K1_EL_PRZYCISK, el, MARG + m_na[j].x, MARG + m_na[j].y, m_na[j].w, m_na[j].h, p->karta ? K1_EL_WYBRANY : 0);
        (p->karta ? karta : pigulka)(o, motyw(), &m_na[j], &s);
    }
    k1_pow_zatwierdz(&k, &pigulki);
}

/* ---- the surface: there only while something shows ---- */

/* For the tests that see no description of the screen: where the pill of a new version stands, its card's buttons. */
static void loguj_wersje(void)
{
    static int32_t byl_y;
    static int byla_karta = -1;
    const int32_t x0 = k.szer_ekranu - 12 - SZER - MARG, y0 = Y_EKRANU - MARG;
    int widac = 0;
    uloz();
    for (int j = 0; j < n_na && jest; j++) {
        const struct powiad *p = &powiadomienia.p[m_na[j].i];
        struct k1_przycisk b[C_PRZYCISKOW];
        if (p->skad != POWIAD_OD_K1)
            continue;
        widac = 1;
        if (byla_karta == p->karta && byl_y == m_na[j].y)
            break;
        przyciski(&m_na[j], b);
        if (p->karta)
            k1_log(TAG, "powiadomienie (nowa wersja): karta — Zainstaluj %d,%d; Później %d,%d", x0 + b[C_GLOWNY].x + b[C_GLOWNY].w / 2,
                   y0 + b[C_GLOWNY].y + 16, x0 + b[C_DRUGI].x + b[C_DRUGI].w / 2, y0 + b[C_DRUGI].y + 16);
        else
            k1_log(TAG, "powiadomienie (nowa wersja): pigułka w %d,%d", x0 + MARG + m_na[j].x + m_na[j].w / 2,
                   y0 + MARG + m_na[j].y + PIG_H / 2);
        byla_karta = p->karta, byl_y = m_na[j].y;
    }
    if (!widac)
        byla_karta = -1;
}

void pigulki_zmiana(void)
{
    int idx[POWIAD_PIGULEK], n = powiad_na_ekranie(&powiadomienia, idx);
    int32_t wys = WYS + 2 * MARG, miejsce = k.wys_ekranu - Y_EKRANU + MARG;
    if (jest && (n == 0 || zaslonione)) {
        k1_pow_usun(&k, &pigulki);
        jest = nad = 0;
    } else if (!jest && n > 0 && !zaslonione) {
        k1_pow_utworz(&k, &pigulki, P_POWIADOMIENIA, SZER + 2 * MARG, wys > miejsce ? miejsce : wys, K1_POW_PANEL,
                      k.szer_ekranu - 12 - SZER - MARG, Y_EKRANU - MARG);
        jest = 1;
    }
    if (naj >= 0) /* the places on the list moved: what is under the pointer comes with its next move */
        naj = naj_przycisk = -1;
    pigulki.brudna = jest;
    loguj_wersje();
}

/* The screen changed (its size, the scale): made anew when there is something to show. */
void pigulki_od_nowa(void)
{
    if (jest)
        k1_pow_usun(&k, &pigulki);
    jest = nad = 0;
    pigulki_zmiana();
}

/* A popover of the bar opened over their place, or closed. */
void pigulki_zaslon(int tak)
{
    if (zaslonione == tak)
        return;
    zaslonione = tak;
    if (!tak)
        powiad_przedluz(&powiadomienia, k1_teraz() + PO_WYJSCIU_S);
    pigulki_zmiana();
}

static void zwin(void) /* the cards are pills again */
{
    for (int i = 0; i < powiadomienia.n; i++)
        powiadomienia.p[i].karta = 0;
}

/* How soon the loop must come back (ms, -1: nothing shows); takes away what is over. */
int pigulki_czas_ms(double teraz)
{
    double d;
    if (nad || zaslonione)
        return -1;
    if (powiad_po_czasie(&powiadomienia, teraz))
        pigulki_zmiana();
    d = powiad_nastepny(&powiadomienia);
    return d <= 0 ? -1 : (int)((d - teraz) * 1000.0) + 1;
}

/* ---- the pointer ---- */

int pigulki_pelne(void)
{
    int idx[POWIAD_PIGULEK];
    return nad && powiad_na_ekranie(&powiadomienia, idx) == POWIAD_PIGULEK;
}

static void najedz(int32_t x, int32_t y)
{
    int n = -1, b = -1;
    uloz();
    for (int j = 0; j < n_na && n < 0; j++) {
        const struct miejsce *z = &m_na[j];
        if (x < MARG + z->x || x >= MARG + z->x + z->w || y < MARG + z->y || y >= MARG + z->y + z->h)
            continue;
        n = z->i;
        if (powiadomienia.p[n].karta) {
            struct k1_przycisk p[C_PRZYCISKOW];
            przyciski(z, p);
            b = k1_przycisk_pod(p, C_PRZYCISKOW, x, y);
        }
    }
    if (n == naj && b == naj_przycisk)
        return;
    naj = n, naj_przycisk = b;
    if (n >= 0 && !powiadomienia.p[n].karta) {
        powiadomienia.p[n].karta = 1;
        loguj_wersje();
    }
    pigulki.brudna = 1;
}

void wskaznik_pigulki(const struct k1_komunikat *m)
{
    int i, b;
    if (!jest)
        return;
    if (m->c == K1_WSK_WYJSCIE) {
        nad = 0;
        naj = naj_przycisk = -1;
        zwin();
        powiad_przedluz(&powiadomienia, k1_teraz() + PO_WYJSCIU_S);
        pigulki.brudna = 1;
        return;
    }
    nad = 1;
    najedz(m->a, m->b);
    if (m->c != K1_WSK_PUSZCZENIE || m->d != K1_PRZYCISK_LEWY || naj < 0)
        return;
    i = naj, b = naj_przycisk;
    if (b == C_ZAMKNIJ) {
        powiad_zamknij(i);
    } else if (b == C_GLOWNY) {
        powiadomienia.p[i].do_kiedy = 0;
        akt_zainstaluj();
        pigulki_zmiana();
    } else if (b == C_DRUGI) { /* it waits under the bell */
        k1_log(TAG, "powiadomienie (nowa wersja): Później");
        powiadomienia.p[i].do_kiedy = 0;
        pigulki_zmiana();
    } else {
        powiad_kliknij(i);
    }
}
