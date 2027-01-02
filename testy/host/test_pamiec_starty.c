/* K1 — host test (ADR 0139): sessions that open at the same time. A small model of a computer and its zones in steps of 0.25 s with
 * the real rozdzielacz: a guest is its kernel, its programs (they grow while the application starts) and its page cache (everything
 * it reads, as long as it has room — a guest never drops it by itself), its balloon needs time, its numbers are old; what its VMM and
 * the card's buffers take is not in them. The owner's case on the IdeaPad with 0.33.6: Discord and the browser opened together took
 * all of its 4 GB, and the computer stood. */
#include <stdio.h>

#include "k1_test_host.h"
#include "pamiec_stref.h"

#define KROK 0.25
#define SEKUNDA 4
#define JADRO_GOSCIA 90 /* the guest's kernel: its table of pages, its own programs */
#define VMM 180         /* the VMM and the buffers of its card: nobody can take them back */

struct gosc {
    const char *nazwa;
    double od;                   /* its session is opened then */
    int start, maks;             /* its row of K1_STREFY */
    int programy, rosna_s;       /* what its programs need, reached so many seconds after the kernel (2 s) */
    int pliki, tempo;            /* how much it reads while it starts, MiB a second */
    int klasa[2];                /* its class; from `zmiana` on */
    double zmiana;
    /* the state */
    double uzyte, zram, podreczna, balon, przeczytane, glod, glod_razem;
    int granica, cel, statystyki, balon_wtedy;
    double stat_t;
    struct pamiec_obietnica o;
    struct pamiec_trend trend;
    double bolalo;
};

static double wolne(const struct gosc *g)
{
    return g->granica - g->balon - g->uzyte;
}

static double w_k1(const struct gosc *g)
{
    return g->uzyte + g->podreczna;
}

static double mniejsze(double a, double b)
{
    return a < b ? a : b;
}

static double wieksze(double a, double b)
{
    return a > b ? a : b;
}

static int dziala(const struct gosc *g, double t)
{
    return t >= g->od;
}

/* The balloon: over free pages fast, over page cache slower (it must be dropped), over the programs' memory slowest — their
 * kernel presses it into zram, a third of it stays. */
static void balon(struct gosc *g)
{
    double chce = g->cel - g->balon, d = mniejsze(chce, 4000 * KROK), s;
    if (chce <= 0) {
        g->balon -= mniejsze(-chce, 4000 * KROK);
        return;
    }
    d = mniejsze(d, wieksze(wolne(g) - g->podreczna, 0) + mniejsze(g->podreczna, 800 * KROK));
    g->balon += d;
    g->podreczna = mniejsze(g->podreczna, wieksze(wolne(g), 0));
    s = mniejsze(mniejsze(chce - d, 200 * KROK) * 1.5, g->uzyte / 2);
    if (d < chce && s > 0)
        g->uzyte -= s * 2 / 3, g->zram += s, g->balon += mniejsze(s * 2 / 3, wieksze(wolne(g), 0));
}

/* What one zone does in a step; `k1`: what the computer has for it. */
static double pracuj(struct gosc *g, double t, double k1)
{
    double w = t - g->od - 2, bylo = w_k1(g), chce, d, pracuje;
    if (w < 0)
        return 0;
    balon(g);
    /* the programs: what they need now, less what lies pressed and is not missed — half of it; the rest comes back */
    pracuje = g->programy * mniejsze(w / g->rosna_s, 1);
    d = wieksze(g->zram - pracuje / 2, 0);
    d = mniejsze(d, wieksze(wolne(g), 0) * 1.5);
    g->zram -= d, g->uzyte += d * 2 / 3;
    chce = JADRO_GOSCIA + pracuje - g->uzyte - g->zram * 2 / 3;
    d = wieksze(mniejsze(chce, wolne(g)), 0);
    d = mniejsze(d, wieksze(k1, 0) + mniejsze(d, g->podreczna)); /* page cache turns into programs' memory for free */
    g->glod = wieksze(chce - d, 0) + wieksze(g->zram - pracuje / 2, 0), g->glod_razem += g->glod * KROK;
    g->uzyte += d;
    g->podreczna = mniejsze(g->podreczna, wieksze(wolne(g), 0));
    k1 -= w_k1(g) - bylo;
    d = mniejsze(g->tempo * KROK, g->pliki - g->przeczytane);
    g->przeczytane += d;
    d = mniejsze(d, wieksze(wolne(g) - g->podreczna, 0));
    g->podreczna += mniejsze(d, wieksze(k1, 0));
    return w_k1(g) - bylo;
}

static void statystyki(struct gosc *g, double t)
{
    double co = g->cel != (int)g->balon || t - g->od < 60 ? 1 : 5;
    if (t - g->od < 2.5 || (g->stat_t > 0 && t - g->stat_t < co))
        return;
    g->statystyki = (int)wolne(g), g->balon_wtedy = (int)g->balon, g->stat_t = t;
}

static struct pamiec_strefy widok(struct gosc *g, double t)
{
    int znane = g->stat_t > 0, d = g->statystyki + g->balon_wtedy - (int)g->balon;
    struct pamiec_strefy s = { .klasa = g->klasa[t >= g->zmiana], .granica = (uint32_t)g->granica, .start = (uint32_t)g->start,
                               .w_k1 = (int)w_k1(g), .dostepna = znane ? (d > 0 ? d : 0) : -1, .balon = (int)g->balon, .cel = g->cel,
                               .nacisk = g->glod > 20 ? 300 : 0, .startuje = t - g->od < 45, .nie_oddaje = g->o.zla_do > t };
    s.przyrost = pamiec_trend(&g->trend, pamiec_potrzeba(&s), t), s.boli = pamiec_boli(&g->bolalo, s.nacisk, t);
    return s;
}

struct wynik {
    double najmniej; /* K1 had at least this much free */
    double stoi;     /* seconds with less than 150 MiB: K1's own programs are read from the disk again and again — it stands */
    double malo;     /* seconds of "memory is short" */
    int uciete;      /* the most a share lost in a second of what its guest held, in percent */
    double razem;    /* the most all of it took */
    double glod[2];  /* what each waited for, GiB s */
};

static struct wynik przebieg(int ram, int k1_sam, struct gosc *g, int n, double ile_s, int pokaz)
{
    struct wynik w = { ram, 0, 0, 0, 0, { 0, 0 } };
    uint32_t rezerwa = pamiec_rezerwa_k1((uint64_t)ram);
    for (int i = 0; i < n; i++)
        g[i].granica = (int)pamiec_granica((uint64_t)ram, (uint32_t)g[i].start, (uint32_t)g[i].maks);
    for (int k = 0; k * KROK < ile_s; k++) {
        double t = k * KROK, k1 = ram - k1_sam;
        struct pamiec_strefy s[4];
        int kto[4], m = 0, zamknij, r, nowa = 0;
        for (int i = 0; i < n; i++)
            k1 -= dziala(&g[i], t) ? w_k1(&g[i]) + VMM * mniejsze((t - g[i].od) / 10, 1) : 0;
        for (int i = 0; i < n; i++) {
            nowa |= dziala(&g[i], t) && !dziala(&g[i], t - KROK);
            if (dziala(&g[i], t))
                statystyki(&g[i], t);
        }
        if (k % SEKUNDA == 0 || nowa) { /* once a second, and when a session opens */
            for (int i = 0; i < n; i++)
                if (dziala(&g[i], t)) {
                    if (pamiec_obietnica(&g[i].o, g[i].cel, (int)g[i].balon, t + 1))
                        g[i].cel = (int)g[i].balon;
                    s[m] = widok(&g[i], t), kto[m++] = i;
                }
            r = pamiec_rozdziel((int64_t)k1, rezerwa, s, m, &zamknij);
            w.malo += r != PAMIEC_DOBRZE;
            for (int i = 0; i < m; i++) {
                int ma = s[i].w_k1, zostaje = s[i].w_k1 < (int)s[i].granica - s[i].cel ? s[i].w_k1 : (int)s[i].granica - s[i].cel;
                if (ma > 512 && (ma - zostaje) * 100 / ma > w.uciete)
                    w.uciete = (ma - zostaje) * 100 / ma;
                g[kto[i]].cel = s[i].cel;
            }
        }
        for (int i = 0; i < n; i++)
            if (dziala(&g[i], t))
                k1 -= pracuj(&g[i], t, k1);
        w.najmniej = mniejsze(w.najmniej, k1);
        w.razem = wieksze(w.razem, ram - k1);
        w.stoi += k1 < 150 ? KROK : 0;
        if (pokaz && k % (pokaz * SEKUNDA) == 0) {
            printf("    %5.1f s: K1 ma %4.0f", t, k1);
            for (int i = 0; i < n; i++)
                printf(" | %s: przydział %4d, w K1 %4.0f (programy %4.0f, pliki %4.0f)", g[i].nazwa, g[i].granica - g[i].cel, w_k1(&g[i]),
                       g[i].uzyte, g[i].podreczna);
            printf("\n");
        }
    }
    for (int i = 0; i < n && i < 2; i++)
        w.glod[i] = g[i].glod_razem / 1024;
    return w;
}

static void powiedz(const char *co, struct wynik w)
{
    printf("  %-62s najmniej wolnego %4.0f MiB, stoi %4.1f s, „mało” %2.0f s, naraz najwyżej %2d %%, czekanie %.1f i %.1f GiB·s\n", co,
           w.najmniej, w.stoi, w.malo, w.uciete, w.glod[0], w.glod[1]);
}

/* A browser and Discord as they start: 0.33.6's case — the second one two seconds after the first, on top of it. */
static void dwie(struct gosc *g, double druga)
{
    g[0] = (struct gosc){ .nazwa = "Discord", .od = 0, .start = 768, .maks = 4096, .programy = 750, .rosna_s = 30, .pliki = 1400,
                          .tempo = 90, .klasa = { PAMIEC_FOKUS, PAMIEC_UKRYTA }, .zmiana = druga };
    g[1] = (struct gosc){ .nazwa = "przeglądarka", .od = druga, .start = 1536, .maks = 16384, .programy = 1150, .rosna_s = 30,
                          .pliki = 1500, .tempo = 110, .klasa = { PAMIEC_FOKUS, PAMIEC_FOKUS }, .zmiana = 0 };
}

int main(int argc, char **argv)
{
    int pokaz = argc > 1 ? 5 : 0;
    struct gosc g[3];
    struct wynik w;
    (void)argv;
    dwie(g, 2); /* the IdeaPad: 4 GB, its graphics takes some */
    w = przebieg(3790, 420, g, 2, 120, pokaz);
    powiedz("4 GB: Discord i przeglądarka naraz", w);
    EXPECT(w.stoi == 0 && w.najmniej >= 384 && w.malo == 0 && w.uciete <= 26);
    dwie(g, 2); /* side by side: both seen */
    g[0].klasa[1] = PAMIEC_WIDOCZNA;
    w = przebieg(3790, 420, g, 2, 120, pokaz);
    powiedz("4 GB: obie obok siebie", w);
    EXPECT(w.stoi == 0 && w.najmniej >= 384 && w.uciete <= 26);
    dwie(g, 2); /* the X230 */
    w = przebieg(7800, 450, g, 2, 120, pokaz);
    powiedz("8 GB: Discord i przeglądarka naraz", w);
    EXPECT(w.stoi == 0 && w.najmniej >= 1024 && w.malo == 0 && w.glod[0] + w.glod[1] < 0.1);
    dwie(g, 90); /* the browser opens when Discord is settled and has filled its page cache */
    w = przebieg(3790, 420, g, 2, 200, pokaz);
    powiedz("4 GB: przeglądarka, gdy Discord już działa", w);
    EXPECT(w.stoi == 0 && w.najmniej >= 384 && w.malo == 0 && w.uciete <= 26);
    return K1_TEST_KONIEC("test_pamiec_starty");
}
