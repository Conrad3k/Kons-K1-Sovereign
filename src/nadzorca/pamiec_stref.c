/* K1 nadzorca — the memory of the zones (pamiec_stref.h; docs/komponenty/pamiec.md). Part of nadzorca. A zone has a balloon (ADR
 * 0044): its guest has its whole upper limit from the start, but its balloon leaves it only its share (przydział), and K1 holds
 * only what it really uses — the rest goes back (src/strefa/balon.c). The VMM's sandbox gets the limit plus the VMM's own room
 * (strefy.c) — fixed for the zone's whole life (T4).
 * The rozdzielacz (T6, the owner's D3; ADR 0137: by classes, at once; ADR 0139: by a plan) gets from strefy_balon.c what K1 has
 * free and what each zone said of itself; it answers the balloons' targets and whether memory is short. Pure: no system calls. */
#include "pamiec_stref.h"

/* K1's reserve: from `od_mib` of the computer's memory on (the last row that fits counts). */
static const struct {
    uint64_t od_mib;
    uint32_t rezerwa_mib;
} REZERWA[] = {
    { 0, 768 },     /* 4 GB (IdeaPad 110) */
    { 6144, 1024 }, /* 8 GB (X230) and more */
};

/* What each class gets (one table, AGENTS.md rule 5; MiB). */
static const struct {
    int32_t zapas;  /* free memory its guest keeps when K1 is short, at most a quarter of its limit */
    int32_t wygoda; /* …and when it is not: everybody has it before anybody gets more */
    int32_t krok;   /* at most this much of what it holds goes back in a second */
    int32_t waga;   /* its part of what is left then */
    int32_t scisk;  /* too little for what everybody needs: squeezed at most this much a second */
} KLASY[] = {
    [PAMIEC_UKRYTA] = { 128, 192, 1024, 1, 192 },
    [PAMIEC_GRA] = { 256, 320, 512, 2, 64 },
    [PAMIEC_WIDOCZNA] = { 256, 512, 256, 4, 64 },
    [PAMIEC_FOKUS] = { 256, 768, 256, 6, 0 },
};

static const struct {
    int32_t drobne;      /* a target moves by at least this much: no balloon back and forth */
    int32_t wolne_k1;    /* K1 keeps this much above its reserve before anybody gets more than its comfort */
    int32_t naraz_z, naraz_min; /* never more than 1/naraz_z of what a guest holds at a time (but at least naraz_min) */
    int32_t luz;         /* this much above its comfort: no balloon at all */
    int32_t czeka;       /* programs that wait: their guest gets this much more at once */
    int32_t naprzod_s, naprzod_maks; /* the plan looks this far ahead on a zone's trend, at most this much */
    int32_t malo_z, krytyczna_z; /* short, critical: K1 has less than this part of its reserve — which is there to be used */
    int32_t boli;        /* ms of a second its programs wait: squeezed no more, more memory at once */
    double spokoj_s;     /* …and not squeezed again for so long */
    double termin_s, przerwa_s; /* a balloon that does not move this long broke its word; asked again after this */
} PROGI = { .drobne = 64, .wolne_k1 = 128, .naraz_z = 4, .naraz_min = 128, .luz = 2048, .czeka = 256, .naprzod_s = 3,
            .naprzod_maks = 512, .malo_z = 2, .krytyczna_z = 4, .boli = 150, .spokoj_s = 30.0,
            .termin_s = 5.0, .przerwa_s = 10.0 };

uint32_t pamiec_rezerwa_k1(uint64_t ram_mib)
{
    uint32_t r = REZERWA[0].rezerwa_mib;
    for (unsigned i = 0; i < sizeof REZERWA / sizeof REZERWA[0]; i++)
        if (ram_mib >= REZERWA[i].od_mib)
            r = REZERWA[i].rezerwa_mib;
    return r;
}

uint32_t pamiec_granica(uint64_t ram_mib, uint32_t start_mib, uint32_t maks_mib)
{
    uint64_t r = pamiec_rezerwa_k1(ram_mib), g = ram_mib > r ? ram_mib - r : 0;
    if (maks_mib != 0 && g > maks_mib)
        g = maks_mib;
    g &= ~(uint64_t)1;
    if (g > PAMIEC_STREFY_MAKS)
        g = PAMIEC_STREFY_MAKS;
    return g > start_mib ? (uint32_t)g : start_mib;
}

static int32_t mniej(int64_t a, int64_t b)
{
    return (int32_t)(a < b ? a : b);
}

static int32_t wiecej(int64_t a, int64_t b)
{
    return (int32_t)(a > b ? a : b);
}

static int32_t zapas(const struct pamiec_strefy *z)
{
    return mniej(z->granica / 4, KLASY[z->klasa].zapas);
}

int32_t pamiec_potrzeba(const struct pamiec_strefy *z)
{
    return z->dostepna < 0 ? -1 : wiecej((int64_t)z->granica - z->balon - z->dostepna, 0);
}

/* How big its guest may be now: its share. */
static int32_t przydzial(const struct pamiec_strefy *z)
{
    return (int32_t)z->granica - z->cel;
}

/* What K1 holds of it once its balloon is where it was asked to be: the free pages the guest already reported are not in
 * w_k1 — a balloon over them gives K1 nothing but the certainty that the guest does not take them. */
static int32_t trzyma(const struct pamiec_strefy *z)
{
    return mniej(z->w_k1, przydzial(z));
}

/* The least it may be: what it needs and the free memory of its class. The focused one and one that opens — not below its memory
 * at the start (D3: "the focused session's balloon to its minimum" — the others give all they can). */
static int32_t podloga(const struct pamiec_strefy *z)
{
    int32_t p = z->dostepna < 0 ? (int32_t)z->start
                                : wiecej(pamiec_potrzeba(z) + zapas(z), 2 * zapas(z)); /* whatever the guest says */
    if (z->klasa == PAMIEC_FOKUS || z->startuje)
        p = wiecej(p, z->start);
    return mniej(p, z->granica);
}

/* What it should have: also what its programs will need in a few seconds; programs that wait get a whole step at once. */
static int32_t wygoda(const struct pamiec_strefy *z)
{
    int32_t p = podloga(z), chce = mniej(z->granica / 4, KLASY[z->klasa].wygoda);
    if (z->dostepna >= 0)
        p = wiecej(p, pamiec_potrzeba(z) + mniej((int64_t)z->przyrost * PROGI.naprzod_s, PROGI.naprzod_maks) + chce);
    if (z->nacisk >= PROGI.boli)
        p = wiecej(p, przydzial(z) + PROGI.czeka);
    return mniej(p, z->granica);
}

int32_t pamiec_moze_oddac(const struct pamiec_strefy *z)
{
    if (z->dostepna < 0 || z->nie_oddaje)
        return 0;
    return wiecej(trzyma(z) - podloga(z), 0);
}

int64_t pamiec_na_nowa(int64_t dostepna_mib, const struct pamiec_strefy *s, int n)
{
    for (int i = 0; i < n; i++) {
        dostepna_mib += pamiec_moze_oddac(&s[i]);
        if (s[i].startuje)
            dostepna_mib -= wiecej(mniej(s[i].start, przydzial(&s[i])) - s[i].w_k1, 0);
    }
    return dostepna_mib;
}

/* How small a guest may be squeezed: half of its memory at the start, above what its kernel needs for a guest this big. */
static int32_t dno(const struct pamiec_strefy *z)
{
    return (int32_t)(z->start / 2 + z->granica / 32);
}

/* May it be squeezed: never the one with the focus nor one that opens, not while it hurts. */
static int sciskana(const struct pamiec_strefy *z)
{
    return KLASY[z->klasa].scisk != 0 && z->dostepna >= 0 && !z->nie_oddaje && !z->startuje && !z->boli;
}

/* How much more it may be squeezed. The memory its programs do not touch goes to its zram — a third of its size or less. */
static int32_t moze_scisnac(const struct pamiec_strefy *z)
{
    return sciskana(z) ? wiecej(trzyma(z) - dno(z), 0) : 0;
}

/* The next zone not taken yet (bit i of *wziete): the most important, then the one with the least free memory; -1: none left. */
static int nastepna(const struct pamiec_strefy *s, int n, unsigned *wziete)
{
    int b = -1;
    for (int i = 0; i < n; i++)
        if (!(*wziete & 1u << i) &&
            (b < 0 || s[i].klasa > s[b].klasa || (s[i].klasa == s[b].klasa && s[i].dostepna < s[b].dostepna)))
            b = i;
    if (b >= 0)
        *wziete |= 1u << b;
    return b;
}

/* The comfort: the most important class first; the zones of one class by what each of them lacks — not "first the one with the
 * least free memory": what it got would put the other one first the next second, and so on for ever. What is left of `pula`. */
static int64_t rozdaj_wygode(int64_t pula, const struct pamiec_strefy *s, int n, int32_t *plan)
{
    for (int k = PAMIEC_FOKUS; k >= PAMIEC_UKRYTA && pula > 0; k--) {
        int64_t brak = 0, ma = pula;
        for (int i = 0; i < n; i++)
            brak += s[i].klasa == k && !s[i].nie_oddaje ? wygoda(&s[i]) - plan[i] : 0;
        for (int i = 0; i < n && brak > 0; i++) {
            int64_t d = s[i].klasa == k && !s[i].nie_oddaje ? wygoda(&s[i]) - plan[i] : 0;
            d = brak > ma ? d * ma / brak : d;
            plan[i] += (int32_t)d, pula -= d;
        }
    }
    return pula;
}

/* What is left when everybody has its comfort: by the classes' weights, to each up to its limit. */
static void rozdaj_reszte(int64_t reszta, const struct pamiec_strefy *s, int n, int32_t *plan)
{
    for (int runda = 0; runda < n && reszta > 0; runda++) {
        int64_t dane = 0;
        int32_t wagi = 0;
        for (int i = 0; i < n; i++)
            wagi += !s[i].nie_oddaje && plan[i] < (int32_t)s[i].granica ? KLASY[s[i].klasa].waga : 0;
        for (int i = 0; i < n && wagi > 0; i++) {
            int32_t d = s[i].nie_oddaje ? 0 : mniej(reszta * KLASY[s[i].klasa].waga / wagi, (int64_t)s[i].granica - plan[i]);
            plan[i] += d, dane += d;
        }
        reszta -= dane;
    }
    for (int i = 0; i < n; i++) /* so much that the guest would never fill it: no balloon to move about */
        if (!s[i].nie_oddaje && plan[i] - wygoda(&s[i]) >= PROGI.luz)
            plan[i] = (int32_t)s[i].granica;
}

/* Steps 1 and 2: how big every guest should be; `pula`: what the computer has for all of them. */
static void zaplanuj(int64_t pula, const struct pamiec_strefy *s, int n, int32_t *plan)
{
    int i;
    for (i = 0; i < n; i++) { /* a balloon that broke its word: as it is */
        plan[i] = s[i].nie_oddaje ? przydzial(&s[i]) : podloga(&s[i]);
        pula -= s[i].nie_oddaje ? trzyma(&s[i]) : plan[i];
    }
    for (int k = PAMIEC_UKRYTA; k < PAMIEC_FOKUS; k++) /* the least important first */
        for (i = 0; i < n && pula < 0; i++) {
            int32_t p = wiecej(trzyma(&s[i]) - mniej(moze_scisnac(&s[i]), KLASY[k].scisk), plan[i] + pula);
            p = wiecej(p, dno(&s[i])); /* one that is there already stays there, while memory is short: no back and forth */
            if (s[i].klasa == k && sciskana(&s[i]) && p < plan[i])
                pula += plan[i] - p, plan[i] = p;
        }
    rozdaj_reszte(rozdaj_wygode(pula, s, n, plan) - PROGI.wolne_k1, s, n, plan);
}

/* Step 3. Memory K1 promised and a guest does not hold yet is no longer K1's to give: `wolne` counts it. */
static void cele(int64_t dostepna, uint32_t rezerwa, struct pamiec_strefy *s, int n, const int32_t *plan)
{
    int64_t wolne = dostepna - rezerwa / 2;
    unsigned wziete = 0;
    int i;
    for (i = 0; i < n; i++) {
        struct pamiec_strefy *z = &s[i];
        int32_t krok = mniej(KLASY[z->klasa].krok, wiecej(z->w_k1 / PROGI.naraz_z, PROGI.naraz_min));
        int32_t nowy = wiecej(plan[i], trzyma(z) - krok);
        if (przydzial(z) - nowy >= (dostepna < rezerwa ? 1 : PROGI.drobne))
            z->cel = (int32_t)z->granica - nowy;
        wolne -= wiecej(przydzial(z) - z->w_k1, 0);
    }
    while ((i = nastepna(s, n, &wziete)) >= 0) {
        struct pamiec_strefy *z = &s[i];
        int32_t jest = przydzial(z), za_darmo = wiecej(z->w_k1 - jest, 0); /* it holds more still: that costs nothing */
        int32_t d = mniej(plan[i] - jest, wiecej(wolne, 0) + za_darmo);
        if (d <= 0 || (d < PROGI.drobne && jest >= podloga(z) && plan[i] < (int32_t)z->granica))
            continue;
        z->cel -= d, wolne -= wiecej(d - za_darmo, 0);
    }
}

/* D3 (3): never the session the user works in; the least important, of these the one with the most memory. */
static int do_zamkniecia(const struct pamiec_strefy *s, int n)
{
    int w = -1;
    for (int i = 0; i < n; i++)
        if (s[i].klasa != PAMIEC_FOKUS &&
            (w < 0 || s[i].klasa < s[w].klasa || (s[i].klasa == s[w].klasa && s[i].w_k1 + s[i].filmy > s[w].w_k1 + s[w].filmy)))
            w = i;
    return w;
}

int pamiec_rozdziel(int64_t dostepna_mib, uint32_t rezerwa_mib, struct pamiec_strefy *s, int n, int *zamknij)
{
    int64_t pula = dostepna_mib - rezerwa_mib, ma = dostepna_mib, reszta = 0;
    int32_t plan[PAMIEC_STREF_MAKS];
    int glodna = 0; /* one that is seen or heard has less than it needs */
    *zamknij = -1;
    if (n <= 0 || n > PAMIEC_STREF_MAKS)
        return PAMIEC_DOBRZE;
    for (int i = 0; i < n; i++)
        pula += s[i].w_k1;
    zaplanuj(pula, s, n, plan);
    cele(dostepna_mib, rezerwa_mib, s, n, plan);
    for (int i = 0; i < n; i++) {
        ma += s[i].nie_oddaje ? 0 : s[i].w_k1 - trzyma(&s[i]); /* asked of the balloon, not given yet */
        reszta += pamiec_moze_oddac(&s[i]) + moze_scisnac(&s[i]);
        glodna |= s[i].klasa > PAMIEC_UKRYTA && podloga(&s[i]) - przydzial(&s[i]) >= PROGI.drobne;
    }
    if ((ma >= (int64_t)rezerwa_mib / PROGI.malo_z && !glodna) || reszta > 0) /* reszta: more next second */
        return PAMIEC_DOBRZE;
    if (dostepna_mib >= (int64_t)rezerwa_mib / PROGI.krytyczna_z)
        return PAMIEC_MALO;
    *zamknij = do_zamkniecia(s, n);
    return PAMIEC_KRYTYCZNIE;
}

int pamiec_obietnica(struct pamiec_obietnica *o, int32_t cel, int32_t balon, double t)
{
    if (t < o->zla_do)
        return 0;
    if (cel <= balon) {
        *o = (struct pamiec_obietnica){ 0, 0, balon };
        return 0;
    }
    if (o->od <= 0 || balon > o->balon) {
        *o = (struct pamiec_obietnica){ t, 0, balon };
        return 0;
    }
    if (t - o->od < PROGI.termin_s)
        return 0;
    *o = (struct pamiec_obietnica){ 0, t + PROGI.przerwa_s, balon };
    return 1;
}

int pamiec_boli(double *kiedy, int32_t nacisk, double t)
{
    if (nacisk >= PROGI.boli)
        *kiedy = t;
    return *kiedy > 0 && t - *kiedy < PROGI.spokoj_s;
}

int32_t pamiec_trend(struct pamiec_trend *w, int32_t potrzeba, double t)
{
    enum { ILE = sizeof w->t / sizeof w->t[0] };
    double dt;
    if (potrzeba < 0)
        w->ile = 0;
    if (potrzeba < 0 || (w->ile > 0 && t - w->t[w->ile - 1] < 0.5))
        return 0;
    if (w->ile == ILE) {
        for (int i = 1; i < ILE; i++)
            w->t[i - 1] = w->t[i], w->potrzeba[i - 1] = w->potrzeba[i];
        w->ile--;
    }
    w->t[w->ile] = t, w->potrzeba[w->ile++] = potrzeba;
    dt = t - w->t[0];
    return dt < 0.5 ? 0 : wiecej((int64_t)((potrzeba - w->potrzeba[0]) / dt), 0);
}
