/* K1 nadzorca — the memory of the zones (pamiec_stref.h). Part of nadzorca. A zone has a balloon (ADR 0044): its guest has its
 * whole upper limit from the start, but K1 holds only what it really uses — the rest goes back (src/strefa/balon.c). The VMM's
 * sandbox gets the limit plus the VMM's own room (strefy.c) — fixed for the zone's whole life (T4).
 * The rozdzielacz (T6, the owner's D3; ADR 0137: by classes, at once) gets from strefy_balon.c what K1 has free and what each zone
 * said of itself; it answers the balloons' targets and whether memory is short. Pure: no system calls. */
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
    int32_t zapas;   /* free memory its guest keeps when K1 takes, at most a quarter of its limit */
    int32_t chce;    /* under a balloon: with less free than this it gets some back */
    int32_t krok;    /* a balloon grows at most this much a second */
    int32_t wczesniej; /* K1 takes already when it has less than its reserve and this */
} KLASY[] = {
    [PAMIEC_UKRYTA] = { 128, 128, 1024, 512 },
    [PAMIEC_GRA] = { 256, 256, 512, 0 },
    [PAMIEC_WIDOCZNA] = { 256, 384, 256, 0 },
    [PAMIEC_FOKUS] = { 256, 768, 256, 0 },
};

static const struct {
    int32_t oddaj;       /* a balloon shrinks at most this much a second when K1 has plenty; at least this at once for a guest that waits */
    int32_t histereza;   /* plenty: K1 has this much more than its reserve (and, for the hidden ones, than `wczesniej`) */
    int32_t krytyczna_z; /* critical: K1 has less than this part of its reserve (1/krytyczna_z) */
    int32_t scisk;       /* a hidden guest is squeezed at most this much a second */
    int32_t boli;        /* ms of a second its programs wait: a hidden guest is squeezed no more; an important one gets memory */
    double termin_s, przerwa_s; /* a balloon that does not move this long broke its word; asked again after this */
} PROGI = { 256, 128, 4, 192, 150, 5.0, 10.0 };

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

static int32_t zapas(const struct pamiec_strefy *z)
{
    return mniej(z->granica / 4, KLASY[z->klasa].zapas);
}

/* What K1 gets back when the balloon reaches `cel`: the guest is then granica - cel big, and K1 can hold no more of it
 * than that. The free pages the guest already reported are not in w_k1 — a balloon over them gives K1 nothing (it takes
 * them first): only the memory the guest holds and does not need (its page cache) comes back. */
static int32_t oddaje(const struct pamiec_strefy *z, int32_t cel)
{
    int32_t r = z->w_k1 - ((int32_t)z->granica - cel);
    return r > 0 ? r : 0;
}

/* The target that gives K1 `d` MiB more than the one it has. */
static int32_t cel_po(const struct pamiec_strefy *z, int32_t d)
{
    return (int32_t)z->granica - (z->w_k1 - oddaje(z, z->cel) - d);
}

/* The largest target: the guest keeps the free memory of its class; the focused one never gets below its memory at the
 * start either (D3: "the focused session's balloon to its minimum" — the others give all they can). */
static int32_t cel_maks(const struct pamiec_strefy *z)
{
    int32_t a = z->balon + z->dostepna - zapas(z), b = (int32_t)z->granica - (int32_t)z->start;
    int32_t m = z->klasa == PAMIEC_FOKUS ? mniej(a, b) : a;
    m = mniej(m, (int32_t)z->granica - 2 * zapas(z)); /* whatever the guest says, it keeps at least two zapasy */
    return m > z->cel ? m : z->cel;
}

/* Asked of the balloon, not given yet — while it keeps its word. */
static int32_t w_drodze(const struct pamiec_strefy *z)
{
    return z->cel > z->balon && !z->nie_oddaje ? oddaje(z, z->cel) : 0;
}

int32_t pamiec_moze_oddac(const struct pamiec_strefy *z)
{
    if (z->dostepna < 0 || z->nie_oddaje)
        return 0;
    return oddaje(z, cel_maks(z)) - oddaje(z, z->cel);
}

/* How much a hidden guest may still be squeezed: down to half of its memory at the start, above what its kernel needs for a
 * guest this big; not while it hurts. Its programs' memory goes to its zram — a third of its size or less. */
static int32_t moze_scisnac(const struct pamiec_strefy *z)
{
    int32_t dno = (int32_t)(z->start / 2 + z->granica / 32), r;
    if (z->klasa != PAMIEC_UKRYTA || z->dostepna < 0 || z->nie_oddaje || z->nacisk >= PROGI.boli)
        return 0;
    r = z->w_k1 - oddaje(z, z->cel) - dno;
    return r > 0 ? r : 0;
}

/* Zone a goes before zone b. Growing the balloons: the less important first, among equals the one with the most to
 * give. Shrinking: the most important first, then the one with the least free memory. */
static int przed(const struct pamiec_strefy *a, const struct pamiec_strefy *b, int rosnie)
{
    if (a->klasa != b->klasa)
        return rosnie ? a->klasa < b->klasa : a->klasa > b->klasa;
    return rosnie ? pamiec_moze_oddac(a) > pamiec_moze_oddac(b) : a->dostepna < b->dostepna;
}

/* The next zone in that order not taken yet (bit i of *wziete); -1: none left. */
static int nastepna(const struct pamiec_strefy *s, int n, unsigned *wziete, int rosnie)
{
    int b = -1;
    for (int i = 0; i < n; i++)
        if (!(*wziete & 1u << i) && (b < 0 || przed(&s[i], &s[b], rosnie)))
            b = i;
    if (b >= 0)
        *wziete |= 1u << b;
    return b;
}

/* Step 1: the zones without room under their balloons. What they get is free memory in the guest — K1 pays when its programs
 * use it, so K1 must have as much above its reserve, or the less important ones must be able to give it. *dostaly: bits of these
 * zones. Returns how much K1 must have beyond its reserve. */
static int32_t oddaj_waznym(int64_t ma, uint32_t rezerwa, struct pamiec_strefy *s, int n, unsigned *dostaly)
{
    unsigned wziete = 0;
    int32_t razem = 0;
    int i;
    while ((i = nastepna(s, n, &wziete, 0)) >= 0) {
        struct pamiec_strefy *z = &s[i];
        int32_t wraca = z->cel < z->balon ? z->balon - z->cel : 0, d = KLASY[z->klasa].chce - z->dostepna - wraca;
        int64_t budzet = ma - rezerwa - razem;
        if (z->nacisk >= PROGI.boli && d < PROGI.oddaj)
            d = PROGI.oddaj;
        if (z->cel <= 0 || z->dostepna < 0 || d <= 0)
            continue;
        for (int j = 0; j < n; j++)
            if (s[j].klasa < z->klasa)
                budzet += pamiec_moze_oddac(&s[j]) + moze_scisnac(&s[j]);
        d = mniej(mniej(d, z->cel), budzet);
        if (d <= 0)
            continue;
        z->cel -= d, razem += d;
        *dostaly |= 1u << i;
    }
    return razem;
}

/* Steps 2 and 3: takes what K1 misses; returns what is on its way with what it had. */
static int64_t wez(int64_t ma, int64_t ile_trzeba, struct pamiec_strefy *s, int n, unsigned dostaly)
{
    unsigned wziete = dostaly;
    int i;
    while ((i = nastepna(s, n, &wziete, 1)) >= 0) {
        int64_t brak = ile_trzeba + KLASY[s[i].klasa].wczesniej - ma;
        int32_t d = mniej(mniej(pamiec_moze_oddac(&s[i]), KLASY[s[i].klasa].krok), brak);
        if (d <= 0)
            continue;
        s[i].cel = cel_po(&s[i], d);
        ma += d;
    }
    for (i = 0; i < n && ma < ile_trzeba; i++) {
        int32_t d = mniej(mniej(moze_scisnac(&s[i]), PROGI.scisk), ile_trzeba - ma);
        if ((dostaly & 1u << i) || d <= 0 || pamiec_moze_oddac(&s[i]) > 0)
            continue;
        s[i].cel = cel_po(&s[i], d);
        ma += d;
    }
    return ma;
}

/* Step 4: enough memory — the balloons shrink. */
static void zwolnij(int64_t nadmiar, struct pamiec_strefy *s, int n)
{
    unsigned wziete = 0;
    int i;
    while ((i = nastepna(s, n, &wziete, 0)) >= 0) {
        int32_t d = mniej(mniej(s[i].cel, PROGI.oddaj), nadmiar - KLASY[s[i].klasa].wczesniej);
        if (d > 0)
            s[i].cel -= d, nadmiar -= d;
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
    int64_t ma = dostepna_mib, reszta = 0, trzeba;
    unsigned dostaly = 0;
    *zamknij = -1;
    if (n <= 0 || n > PAMIEC_STREF_MAKS)
        return PAMIEC_DOBRZE;
    for (int i = 0; i < n; i++)
        ma += w_drodze(&s[i]);
    trzeba = (int64_t)rezerwa_mib + oddaj_waznym(ma, rezerwa_mib, s, n, &dostaly);
    if (ma > trzeba + PROGI.histereza)
        zwolnij(ma - trzeba - PROGI.histereza, s, n);
    ma = wez(ma, trzeba, s, n, dostaly);
    if (ma >= rezerwa_mib)
        return PAMIEC_DOBRZE;
    for (int i = 0; i < n; i++)
        reszta += pamiec_moze_oddac(&s[i]) + moze_scisnac(&s[i]);
    if (reszta > 0) /* more next second */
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
