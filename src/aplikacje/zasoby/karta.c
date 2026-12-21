/* K1 Zasoby — the panels of the graphics cards (0.10.10 step 2 as a tab, a badge since 0.24.0; the owner's choice of
 * 2026-11-20: tabs with charts, the power draw of the card and of the whole laptop). 0.24.2 (the owner's wish of
 * 2026-12-19: "pokazywane są oba GPU, jeśli są dwa", as Windows shows GPU 0 and GPU 1): a badge per card — "Karta
 * graficzna" with one card, "Karta graficzna 1" and "2" with two; each named from its PCI numbers (ZASOBY_KARTY, the
 * tables of modele.c).
 * The first card is the one the zones draw with — from nadzorca's ZASOBY_KARTA once a second (k1_karta_pomiar.h): how
 * busy it is (the time it did not sleep — i915's RC6, amdgpu's gpu_busy_percent), its clock, its power draw (RAPL
 * "uncore") and which sessions draw with it (their graphics broker runs); the laptop's power draw from the battery (only
 * on the battery — on mains power the battery says nothing about it). The other card — ZASOBY_KARTA_INNA: how busy and
 * its clock (a sleeping amdgpu card says neither). 0.25.5 (the owner: "wciąż nie wiadomo, czy ta akceleracja działa"):
 * per session what it really draws with — STREFA_KARTA, the work its broker sent to the card in the compositor's last
 * 10 s (before: the sessions whose broker merely ran). Part of Zasoby (zasoby.h). */
#include <stdio.h>
#include <string.h>

#include "k1_energia.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "modele.h"
#include "zasoby.h"

static struct karta_stan {
    int32_t obciazenie[PROBKI], moc_karty[PROBKI], moc_laptopa[PROBKI]; /* ‰, mW; -1: unknown */
    int32_t mhz, mhz_maks, rysuja;
    int probek, znana, zalogowane;
    int32_t producent, urzadzenie, rewizja; /* ZASOBY_KARTY; producent 0: not yet */
    int stan, powod, control_on;            /* ZASOBY_KARTA_STAN */
} karty[K1_ZASOBY_KARTY_MAKS] = { { .mhz = -1, .mhz_maks = -1 }, { .mhz = -1, .mhz_maks = -1 } };
static int ile = 1; /* how many cards (ZASOBY_KARTY e) */
/* 0.25.5: STREFA_KARTA of this second (nowe) and of the one shown (sesje) — ZASOBY_KARTA closes a second */
static struct k1_komunikat nowe[K1_STREFY_MAKS + 1], sesje[K1_STREFY_MAKS + 1];

static const char *powod_krotko(int powod)
{
    if (powod == K1_KARTA_POW_EKRAN)
        return "obsługuje ekran";
    if (powod == K1_KARTA_POW_SESJE)
        return "rysuje sesje";
    if (powod == K1_KARTA_POW_OSZCZEDZANIE)
        return "nieużywana, oszczędzanie energii";
    if (powod == K1_KARTA_POW_PLAN)
        return "utrzymana w gotowości przez plan zasilania";
    if (powod == K1_KARTA_POW_BRAK_STER)
        return "widoczna na magistrali PCI, bez sterownika";
    return "brak dodatkowych danych";
}

static void probka(int32_t *tab, int32_t v)
{
    memmove(tab, tab + 1, (PROBKI - 1) * sizeof *tab);
    tab[PROBKI - 1] = v;
}

/* One sample of card `nr`: busy ‰, clock now, highest; the power draw mW of the card and of the laptop. */
static void dane(int nr, int32_t obc, int32_t mhz, int32_t mhz_maks, int32_t moc_k, int32_t moc_l)
{
    struct karta_stan *s = &karty[nr];
    probka(s->obciazenie, obc);
    probka(s->moc_karty, moc_k);
    probka(s->moc_laptopa, moc_l);
    if (s->probek < PROBKI)
        s->probek++;
    s->mhz = mhz, s->mhz_maks = mhz_maks, s->znana = 1;
    if (!s->zalogowane) { /* once: the tests read it */
        s->zalogowane = 1;
        k1_log(TAG, "karta %d: obciążenie %d‰, taktowanie %d z %d MHz, moc karty %d mW, laptop %d mW, sesje kartą 0x%x", nr,
               (int)obc, (int)mhz, (int)mhz_maks, (int)moc_k, (int)moc_l, (unsigned)s->rysuja);
    }
}

void karta_sesja_dane(const struct k1_komunikat *k)
{
    nowe[k->obiekt] = *k; /* the checks: a zone 1..K1_STREFY_MAKS */
}

void karta_dane(const struct k1_komunikat *k, int32_t laptop_mw)
{
    memcpy(sesje, nowe, sizeof sesje);
    memset(nowe, 0, sizeof nowe);
    karty[0].rysuja = k->e;
    dane(0, k->a, k->b, k->c, k->d, laptop_mw);
}

void karta_inna_dane(const struct k1_komunikat *k)
{
    if (k->a < ile) /* the checks: 1..K1_ZASOBY_KARTY_MAKS-1 */
        dane(k->a, k->b, k->c, k->d, -1, -1);
}

void karta_stan_dane(const struct k1_komunikat *k)
{
    if (k->a >= 0 && k->a < K1_ZASOBY_KARTY_MAKS) {
        karty[k->a].stan = k->b;
        karty[k->a].powod = k->c;
        karty[k->a].control_on = k->d;
    }
}

void karty_dane(const struct k1_komunikat *k)
{
    struct karta_stan *s = &karty[k->a];
    if (s->producent != k->b || s->urzadzenie != k->c || s->rewizja != k->d || ile != k->e) {
        char nazwa[96];
        model_karty(nazwa, sizeof nazwa, (uint16_t)k->b, (uint16_t)k->c, (uint8_t)k->d);
        k1_log(TAG, "karta %d z %d: %04x:%04x rew. %02x — %s", (int)k->a, (int)k->e, (unsigned)k->b, (unsigned)k->c,
               (unsigned)k->d, nazwa); /* once per change: a device, no secret */
    }
    s->producent = k->b, s->urzadzenie = k->c, s->rewizja = k->d, ile = k->e;
}

int karty_ile(void)
{
    return ile;
}

static int32_t promile(int nr)
{
    return karty[nr].probek ? karty[nr].obciazenie[PROBKI - 1] : -1;
}

static void takt(char *buf, size_t n, const struct karta_stan *s, const char *nieznane)
{
    if (s->stan == K1_KARTA_STAN_D3COLD)
        snprintf(buf, n, "uśpiona (D3cold)");
    else if (s->stan == K1_KARTA_STAN_D3HOT)
        snprintf(buf, n, "uśpiona (D3hot)");
    else if (s->stan == K1_KARTA_STAN_BEZ_STEROWNIKA)
        snprintf(buf, n, "bez sterownika");
    else if (s->mhz < 0)
        snprintf(buf, n, "%s", nieznane);
    else if (s->mhz_maks > 0)
        snprintf(buf, n, "%d z %d MHz", (int)s->mhz, (int)s->mhz_maks);
    else
        snprintf(buf, n, "%d MHz", (int)s->mhz);
}

/* The badge's line: sleep/unbound status when sleeping, otherwise clock now. */
static void opis(int nr, char *buf, size_t n)
{
    const struct karta_stan *s = &karty[nr];
    if (s->stan == K1_KARTA_STAN_D3COLD)
        snprintf(buf, n, "Uśpiona (D3cold)");
    else if (s->stan == K1_KARTA_STAN_D3HOT)
        snprintf(buf, n, "Uśpiona (D3hot)");
    else if (s->stan == K1_KARTA_STAN_BEZ_STEROWNIKA)
        snprintf(buf, n, "Bez sterownika");
    else if (!s->znana)
        snprintf(buf, n, "Zbieram dane…");
    else
        takt(buf, n, s, "Taktowanie nieznane");
}

static void model(int nr, char *buf, size_t n)
{
    model_karty(buf, n, (uint16_t)karty[nr].producent, (uint16_t)karty[nr].urzadzenie, (uint8_t)karty[nr].rewizja);
}

int32_t karta_promile(void) { return promile(0); }
void karta_opis(char *buf, size_t n) { opis(0, buf, n); }
void karta_model(char *buf, size_t n) { model(0, buf, n); }
int druga_jest(void) { return ile >= 2; }
int32_t druga_promile(void) { return promile(1); }
void druga_opis(char *buf, size_t n) { opis(1, buf, n); }
void druga_model(char *buf, size_t n) { model(1, buf, n); }

static int jest(const struct karta_stan *s, const int32_t *v)
{
    for (int i = PROBKI - s->probek; i < PROBKI; i++)
        if (v[i] >= 0)
            return 1;
    return 0;
}

static void waty(char *buf, size_t n, int32_t mw)
{
    char w[24];
    k1_dziesietne(w, sizeof w, ((long)mw + 50) / 100);
    snprintf(buf, n, "%s W", w);
}

static int32_t rysuj_moc(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    const struct karta_stan *s = &karty[0];
    char a[24], b[24], buf[64];
    int32_t maks = 5000, k = s->moc_karty[PROBKI - 1], l = s->moc_laptopa[PROBKI - 1];
    for (int i = PROBKI - s->probek; i < PROBKI; i++)
        maks = s->moc_karty[i] > maks ? s->moc_karty[i] : s->moc_laptopa[i] > maks ? s->moc_laptopa[i] : maks;
    maks = (maks + 999) / 1000 * 1000;
    waty(a, sizeof a, k);
    waty(b, sizeof b, l);
    snprintf(buf, sizeof buf, "%s%s%s%s", k >= 0 ? "karta " : "", k >= 0 ? a : "", k >= 0 && l >= 0 ? " · " : "",
             l >= 0 ? b : "");
    naglowek(o, m, y, "Pobór mocy", buf);
    zmienna(PANEL_X + 120, y, PANEL_W - 120, 22, "Pobór mocy teraz");
    k1_kolo(o, (float)PANEL_X + 4, (float)y + 34, 4, k1_kolor(m->akcent, 255));
    k1_tekst(o, K1_CZ_MALA, PANEL_X + 14, y + 39, "karta graficzna", k1_kolor(m->tekst2, 255), 0);
    k1_kolo(o, (float)PANEL_X + 134, (float)y + 34, 4, k1_kolor(m->tekst2, 255));
    k1_tekst(o, K1_CZ_MALA, PANEL_X + 144, y + 39, "cały laptop, gdy działa na baterii", k1_kolor(m->tekst2, 255), 0);
    y += 48;
    ramka_wykresu(o, m, PANEL_X, y, PANEL_W, WYKRES_H);
    zmienna(PANEL_X, y - 2, PANEL_W, WYKRES_H + 4, "Wykres poboru mocy");
    if (!jest(s, s->moc_karty) && !jest(s, s->moc_laptopa)) {
        brak(o, m, PANEL_X, y, WYKRES_H, s->znana ? "Pobór mocy nieznany: ta karta go nie podaje, laptop jest na zasilaczu"
                                               : "Zbieram dane…");
    } else {
        linia(o, PANEL_X, y, PANEL_W, WYKRES_H, s->moc_laptopa, s->probek, maks, m->tekst2, 0);
        linia(o, PANEL_X, y, PANEL_W, WYKRES_H, s->moc_karty, s->probek, maks, m->akcent, 1);
        waty(a, sizeof a, maks);
        k1_tekst(o, K1_CZ_MALA, PANEL_X + PANEL_W - 8 - k1_tekst_szer(K1_CZ_MALA, a), y + 18, a, k1_kolor(m->tekst3, 255), 0);
    }
    return y + WYKRES_H + 20;
}

static void sesja_opis(const struct k1_komunikat *k, char *buf, size_t n)
{
    char zgl[48], fil[48];
    if (!(k->e & K1_STREFA_KARTA_FL_MOST)) {
        snprintf(buf, n, "procesorem: karta nie dała szybkiej grafiki przy starcie");
        return;
    }
    if (k->e & K1_STREFA_KARTA_FL_PADL) {
        snprintf(buf, n, "procesorem: pośrednik grafiki się zakończył");
        return;
    }
    if (k->a > 0 || k->b > 0) {
        snprintf(zgl, sizeof zgl, "%d %s", k->a, k1_odmiana(k->a, "zgłoszenie", "zgłoszenia", "zgłoszeń"));
        snprintf(fil, sizeof fil, ", filmy: %d", k->b);
        snprintf(buf, n, "kartą · w 10 s %s pracy karty%s", zgl, k->b > 0 ? fil : "");
        return;
    }
    if ((k->e & K1_STREFA_KARTA_FL_STARE) || (k->c == 0 && k->d == 0)) {
        snprintf(buf, n, "nic teraz: okno się nie zmienia");
        return;
    }
    snprintf(buf, n, "procesorem · w 10 s 0 zgłoszeń karty, %d %s okna", k->c + k->d,
             k1_odmiana(k->c + k->d, "obraz", "obrazy", "obrazów"));
}

static void rysuj_sesje_karta(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    int n = 0;
    char buf[128];
    k1_tekst(o, K1_CZ_TEKST_MOCNA, PANEL_X, y + 16, "Czym rysują sesje", k1_kolor(m->tekst, 255), 0);
    zmienna(PANEL_X, y + 24, PANEL_W, 4 * 22, "Sesje kartą teraz");
    y += 28;
    for (int nr = 1; nr <= K1_STREFY_MAKS && n < 4; nr++) {
        const struct k1_strefa_opis *z = k1_strefa(nr);
        const char *nazwa = strefy[nr].nazwa[0] ? strefy[nr].nazwa : z->tytul;
        int32_t w;
        if (sesje[nr].typ != K1_KOM_STREFA_KARTA)
            continue;
        k1_kolo(o, (float)PANEL_X + 5, (float)y + 8, 4, k1_kolor(z->kolor, 255));
        w = k1_tekst_szer(K1_CZ_MALA_MOCNA, nazwa);
        w = w > 160 ? 160 : w;
        k1_tekst(o, K1_CZ_MALA_MOCNA, PANEL_X + 16, y + 13, nazwa, k1_kolor(m->tekst, 255), 160);
        sesja_opis(&sesje[nr], buf, sizeof buf);
        k1_tekst(o, K1_CZ_MALA, PANEL_X + 16 + w + 8, y + 13, buf, k1_kolor(m->tekst2, 255), PANEL_W - 24 - w);
        y += 22, n++;
    }
    if (n == 0)
        k1_tekst(o, K1_CZ_MALA, PANEL_X, y + 13, "Żadna sesja z szybką grafiką nie jest otwarta.", k1_kolor(m->tekst3, 255), 0);
}

static int32_t rysuj_obciazenie(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, int nr)
{
    const struct karta_stan *s = &karty[nr];
    char a[24], buf[128];
    int32_t z = s->obciazenie[PROBKI - 1];
    k1_dziesietne(a, sizeof a, z);
    snprintf(buf, sizeof buf, "%s %%", a);
    naglowek(o, m, y, "Obciążenie", s->probek && z >= 0 ? buf : "");
    k1_tekst(o, K1_CZ_MALA, PANEL_X + k1_tekst_szer(K1_CZ_TEKST_MOCNA, "Obciążenie") + 10, y + 16, "ostatnia minuta", k1_kolor(m->tekst3, 255), 0);
    zmienna(PANEL_X + 260, y, PANEL_W - 260, 22, "Obciążenie karty teraz");
    ramka_wykresu(o, m, PANEL_X, y + 26, PANEL_W, WYKRES_H);
    zmienna(PANEL_X, y + 24, PANEL_W, WYKRES_H + 4, "Wykres obciążenia karty");
    if (!jest(s, s->obciazenie)) {
        if (s->stan == K1_KARTA_STAN_D3COLD || s->stan == K1_KARTA_STAN_D3HOT)
            snprintf(buf, sizeof buf, "Karta jest uśpiona (%s) · %s",
                     s->stan == K1_KARTA_STAN_D3COLD ? "D3cold" : "D3hot", powod_krotko(s->powod));
        else if (s->stan == K1_KARTA_STAN_BEZ_STEROWNIKA)
            snprintf(buf, sizeof buf, "Karta widoczna na magistrali PCI, bez sterownika");
        else if (!s->znana)
            snprintf(buf, sizeof buf, "Zbieram dane…");
        else
            snprintf(buf, sizeof buf, "%s",
                     nr == 0 ? "Ta karta graficzna nie podaje swojego obciążenia"
                             : "Karta jest uśpiona albo nie podaje obciążenia");
        brak(o, m, PANEL_X, y + 26, WYKRES_H, buf);
    } else {
        linia(o, PANEL_X, y + 26, PANEL_W, WYKRES_H, s->obciazenie, s->probek, 1000, m->akcent, 1);
    }
    y += 26 + WYKRES_H + 16;
    takt(buf, sizeof buf, s, "nieznane");
    naglowek(o, m, y, "Taktowanie", s->znana ? buf : "");
    zmienna(PANEL_X + 120, y, PANEL_W - 120, 22, "Taktowanie teraz");
    return y + 36;
}

void rysuj_karte(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    y = rysuj_obciazenie(o, m, y, 0);
    y = rysuj_moc(o, m, y);
    rysuj_sesje_karta(o, m, y);
}

void rysuj_druga(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    const struct karta_stan *s = &karty[1];
    char buf[160];
    const char *st = s->stan == K1_KARTA_STAN_D3COLD        ? "Uśpiona (D3cold)"
                     : s->stan == K1_KARTA_STAN_D3HOT       ? "Uśpiona (D3hot)"
                     : s->stan == K1_KARTA_STAN_AKTYWNA     ? "Aktywna (D0)"
                     : s->stan == K1_KARTA_STAN_BEZ_STEROWNIKA ? "Bez sterownika"
                                                               : "Nieznany";
    y = rysuj_obciazenie(o, m, y, 1);
    snprintf(buf, sizeof buf, "%s · %s", st, powod_krotko(s->powod));
    wiersz_opisu(o, m, y + 8, "Stan zasilania", buf);
    k1_tekst(o, K1_CZ_MALA, PANEL_X, y + 38, "Sesje K1 nie rysują tą kartą. Zmiana w Ustawieniach → Bateria → Zasilanie.",
             k1_kolor(m->tekst3, 255), PANEL_W);
}
