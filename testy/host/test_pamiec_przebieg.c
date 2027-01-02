/* K1 — host test (ADR 0137): the rozdzielacz in time. Two zones and a computer with 8 GiB as a small model — a guest's memory is
 * what its programs use, its page cache and its free pages (reported back to K1) — and the real pamiec_rozdziel() once a second.
 * The situations are those of the audit before 0.34.0, in which the focused session got nothing for a minute. */
#include <stdio.h>

#include "k1_test_host.h"
#include "pamiec_stref.h"

#define KOMPUTER 8192
#define REZERWA 1024
#define GRANICA 7168

struct gosc {
    int klasa, uzyte, podreczna, balon, cel;
    int granica, start;  /* 0: GRANICA, 1536 */
    int czyta;           /* MiB of files it reads a second, into its free memory */
    int zram;            /* squeezed out of `uzyte`, a third of it stays */
    int statystyki, co_ile, wiek; /* what it said last, how often it says it */
    int uparty;          /* its balloon never moves */
    struct pamiec_obietnica o;
};

static int w_k1(const struct gosc *g)
{
    return g->uzyte + g->podreczna;
}

static int granica(const struct gosc *g)
{
    return g->granica ? g->granica : GRANICA;
}

static int wolne(const struct gosc *g)
{
    return granica(g) - g->balon - g->uzyte;
}

/* The balloon takes the free pages, then the page cache, then squeezes the programs (3 : 1). */
static void balon(struct gosc *g)
{
    int brak;
    if (!g->uparty || g->cel < g->balon)
        g->balon = g->cel;
    brak = -wolne(g);
    if (brak > 0) {
        int s = brak * 3 / 2 + 1;
        g->uzyte -= s, g->uzyte += s / 3, g->zram += s;
    }
    if (g->podreczna > wolne(g))
        g->podreczna = wolne(g) > 0 ? wolne(g) : 0;
}

struct wynik {
    int dostala, po_ilu_s, najmniej, malo;
};

/* A wants `chce` MiB more, at most `tempo` a second; `reszta`: what K1 itself uses. 60 seconds. */
static struct wynik przebieg(struct gosc a, struct gosc b, int reszta, int chce, int tempo)
{
    struct wynik w = { 0, -1, KOMPUTER, 0 };
    struct gosc *g[2] = { &a, &b };
    for (int t = 0; t < 60; t++) {
        int k1 = KOMPUTER - reszta - w_k1(&a) - w_k1(&b), d = chce - w.dostala, zamknij, r;
        struct pamiec_strefy s[2];
        w.najmniej = k1 < w.najmniej ? k1 : w.najmniej;
        for (int i = 0; i < 2; i++) {
            if (g[i]->wiek-- <= 0)
                g[i]->statystyki = wolne(g[i]), g[i]->wiek = g[i]->co_ile - 1;
            if (pamiec_obietnica(&g[i]->o, g[i]->cel, g[i]->balon, t + 1))
                g[i]->cel = g[i]->balon;
            s[i] = (struct pamiec_strefy){ .klasa = g[i]->klasa, .granica = GRANICA, .start = 1536, .w_k1 = w_k1(g[i]),
                                           .dostepna = g[i]->statystyki, .balon = g[i]->balon, .cel = g[i]->cel,
                                           .nie_oddaje = g[i]->o.zla_do > t + 1 };
        }
        r = pamiec_rozdziel(k1, REZERWA, s, 2, &zamknij);
        w.malo += r != PAMIEC_DOBRZE;
        for (int i = 0; i < 2; i++) {
            if (s[i].cel != g[i]->cel)
                g[i]->wiek = 0; /* a balloon that moves: fresh numbers (waznosc.c) */
            g[i]->cel = s[i].cel, balon(g[i]);
        }
        d = d < tempo ? d : tempo;
        d = d < wolne(&a) ? d : wolne(&a);
        k1 = KOMPUTER - reszta - w_k1(&a) - w_k1(&b);
        d = d < k1 ? d : k1; /* more than the computer has: the real one would end a zone */
        if (d > 0)
            a.uzyte += d, w.dostala += d;
        balon(&a);
        if (w.dostala >= chce && w.po_ilu_s < 0)
            w.po_ilu_s = t + 1;
    }
    return w;
}

static void powiedz(const char *co, struct wynik w, int chce)
{
    printf("  %-58s %4d z %d MiB, komplet po %2d s, najmniej wolnego %d, „mało” %d s\n", co, w.dostala, chce, w.po_ilu_s, w.najmniej,
           w.malo);
}

/* Nobody wants anything: the targets must come to rest, also when memory is short (CI of 0.33.7: a guest squeezed as far as it
 * goes got its free memory back the next second, and lost it again, for ever). How many times a target still moves between the
 * second `od` and `od` + 30; *r: what the rozdzielacz says at the end. */
static int niespokojne(struct gosc *g, int n, int k1, int od, int *r)
{
    int ruchy = 0;
    for (int t = 0; t < od + 30; t++) {
        struct pamiec_strefy s[PAMIEC_STREF_MAKS];
        int zamknij;
        for (int i = 0; i < n; i++)
            s[i] = (struct pamiec_strefy){ .klasa = g[i].klasa, .granica = (uint32_t)granica(&g[i]), .start = (uint32_t)g[i].start,
                                           .w_k1 = w_k1(&g[i]), .dostepna = wolne(&g[i]), .balon = g[i].balon, .cel = g[i].cel };
        *r = pamiec_rozdziel(k1, 768, s, n, &zamknij);
        for (int i = 0; i < n; i++) {
            int bylo = w_k1(&g[i]);
            ruchy += t >= od && s[i].cel != g[i].cel;
            g[i].cel = s[i].cel, balon(&g[i]);
            g[i].podreczna += g[i].czyta < wolne(&g[i]) - g[i].podreczna ? g[i].czyta : wolne(&g[i]) - g[i].podreczna;
            k1 += bylo - w_k1(&g[i]);
        }
    }
    return ruchy;
}

static int los(int n)
{
    static uint32_t x = 337;
    x = x * 1103515245u + 12345u;
    return (int)((x >> 8) % (uint32_t)n);
}

static void spokoj(void)
{
    /* the zone of the CI run: 174 MiB, K1 with 416 MiB */
    struct gosc z = { .klasa = PAMIEC_WIDOCZNA, .uzyte = 40, .podreczna = 60, .granica = 174, .start = 128, .czyta = 20 };
    int r, zle = 0;
    EXPECT(niespokojne(&z, 1, 416, 10, &r) == 0 && r == PAMIEC_DOBRZE);
    z.cel = z.balon = 0;
    EXPECT(niespokojne(&z, 1, 300, 10, &r) == 0 && r == PAMIEC_MALO); /* the window comes */
    for (int k = 0; k < 5000; k++) {
        struct gosc g[3], b[3];
        int n = 1 + los(3), k1 = 100 + los(2500), ile;
        for (int i = 0; i < n; i++) {
            g[i] = (struct gosc){ .klasa = los(4), .granica = 1000 + los(2200), .start = 256 + los(700), .uzyte = 150 + los(700) };
            g[i].podreczna = los(wolne(&g[i])), g[i].czyta = los(2) ? los(200) : 0, b[i] = g[i];
        }
        ile = niespokojne(g, n, k1, 60, &r);
        if (ile > n && zle++ < 5) /* one that still reads files may bring K1 to its reserve: one move */
            printf("  układ %d: K1 %d, stref %d (pierwsza: klasa %d, granica %d, start %d, programy %d, pliki %d) — %d ruchów\n", k, k1, n,
                   b[0].klasa, b[0].granica, b[0].start, b[0].uzyte, b[0].podreczna, ile);
    }
    printf("  niespokojnych układów: %d z 5000\n", zle);
    EXPECT(zle == 0);
}

int main(void)
{
    spokoj();
    /* A was hidden and squeezed to 1300 MiB, now it has the focus and wants 1500 more at once; the hidden B has 2400 MiB of
     * page cache. Whatever K1 had free, A must not wait. */
    for (int k1 = 1040; k1 <= 1900; k1 += 215) {
        struct gosc a = { .klasa = PAMIEC_FOKUS, .uzyte = 1000, .podreczna = 250, .balon = 5878, .cel = 5878, .co_ile = 5 };
        struct gosc b = { .klasa = PAMIEC_UKRYTA, .uzyte = 1000, .podreczna = 2400, .balon = 1000, .cel = 1000, .co_ile = 15 };
        struct wynik w = przebieg(a, b, KOMPUTER - k1 - w_k1(&a) - w_k1(&b), 1500, 1500);
        powiedz("zmiana okna, sesja chce dużo naraz", w, 1500);
        EXPECT(w.dostala == 1500 && w.po_ilu_s >= 0 && w.po_ilu_s <= 6);
        EXPECT(w.najmniej >= REZERWA / 2 && w.malo == 0);
    }
    { /* A grows 60 MiB a second without a balloon: B gives its cache before K1 reaches its reserve */
        struct gosc a = { .klasa = PAMIEC_FOKUS, .uzyte = 1500, .podreczna = 200, .co_ile = 5 };
        struct gosc b = { .klasa = PAMIEC_UKRYTA, .uzyte = 1000, .podreczna = 2000, .co_ile = 15 };
        int reszta = KOMPUTER - 1700 - w_k1(&a) - w_k1(&b);
        struct wynik w = przebieg(a, b, reszta, 1800, 60);
        powiedz("sesja rośnie, ukryta oddaje", w, 1800);
        EXPECT(w.dostala == 1800 && w.po_ilu_s == 30 && w.najmniej >= REZERWA - 60 && w.malo == 0);
        /* the same with a guest that never moves its balloon: K1 must notice and say that memory is short, not wait for a
         * promise while its own memory runs out */
        b.uparty = 1;
        w = przebieg(a, b, reszta, 1800, 60);
        powiedz("sesja rośnie, ukryta nie rusza balonu", w, 1800);
        EXPECT(w.malo > 0);
    }
    { /* no cache anywhere: the hidden one's programs are squeezed, the focused one gets its memory */
        struct gosc a = { .klasa = PAMIEC_FOKUS, .uzyte = 2500, .podreczna = 200, .co_ile = 5 };
        struct gosc b = { .klasa = PAMIEC_UKRYTA, .uzyte = 2600, .podreczna = 100, .co_ile = 15 };
        struct wynik w = przebieg(a, b, KOMPUTER - 1100 - w_k1(&a) - w_k1(&b), 800, 100);
        powiedz("bez pamięci podręcznej, ukryta ściśnięta", w, 800);
        EXPECT(w.dostala == 800 && w.po_ilu_s <= 12 && w.malo == 0);
    }
    { /* quiet: nobody wants anything — no balloon moves back and forth */
        struct gosc a = { .klasa = PAMIEC_FOKUS, .uzyte = 1500, .podreczna = 700, .co_ile = 5 };
        struct gosc b = { .klasa = PAMIEC_UKRYTA, .uzyte = 1000, .podreczna = 900, .co_ile = 15 };
        struct wynik w = przebieg(a, b, KOMPUTER - 1300 - w_k1(&a) - w_k1(&b), 0, 0);
        EXPECT(w.najmniej >= 1300 && w.malo == 0);
    }
    return K1_TEST_KONIEC("test_pamiec_przebieg");
}
