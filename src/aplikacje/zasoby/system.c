/* K1 Zasoby — the processor, memory and battery panels (0.24.0: each its own badge; before, one tab "Procesor
 * i pamięć"): the use of the whole system over the last minute and of every service; every running session's memory —
 * what it uses of what it may get (0.10.1 step 3, the owner's D3: sketch B "paski sesji"); the battery with the power
 * draw and the time left (0.6.3). From nadzorca once a second: ZASOBY_SYSTEM, ZASOBY_USLUGA, BATERIA_POMIAR,
 * STREFA_PRZYDZIAL, STREFA_NAZWA (all checked field by field before main.c hands them here). Part of Zasoby (zasoby.h). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "zasoby.h"

#define WIERSZ 22
/* rows of services at most (0.8.2: with Podgląd a row for each would not fit 1024 × 768) */
#define WIERSZE_MAKS 10
#define SESJA_H 46

static int32_t cpu[PROBKI], pam[PROBKI]; /* ‰ of all CPUs, ‰ of the memory */
static int probek;                        /* how many are valid (≤ PROBKI) */
static int32_t pam_uzyta, pam_calk, procesory, czas_pracy;
static struct {
    int32_t cpu, kib, dziala;
} uslugi[K1_PROFIL_MAKS + 1];
static struct {
    int32_t znana, obecna, procent, stan, moc_mw, minuty;
} bat;
struct zasoby_strefa strefy[K1_STREFY_MAKS + 1];
static int pierwsze = 1;

static void probka(int32_t *tab, int32_t v)
{
    memmove(tab, tab + 1, (PROBKI - 1) * sizeof *tab);
    tab[PROBKI - 1] = v;
}

int32_t procesor_promile(void) { return probek ? cpu[PROBKI - 1] : -1; }
int32_t pamiec_promile(void) { return probek ? pam[PROBKI - 1] : -1; }
int bateria_jest(void) { return bat.znana && bat.obecna; }
int32_t bateria_promile(void) { return bateria_jest() && bat.procent >= 0 ? bat.procent * 10 : -1; }
int32_t bateria_laptop_mw(void) { return bat.obecna && bat.stan == K1_BAT_ROZLADOWANIE ? bat.moc_mw : -1; }
int32_t system_czas_pracy(void) { return czas_pracy; }

static const char *rdzenie(int32_t n)
{
    return k1_odmiana(n, TS("rdzeń"), TS("rdzenie"), TS("rdzeni"));
}

void procesor_opis(char *buf, size_t n)
{
    snprintf(buf, n, "%d %s", (int)procesory, rdzenie(procesory));
}

void pamiec_opis(char *buf, size_t n)
{
    char a[24], b[24];
    k1_pamiec_tekst(a, sizeof a, pam_uzyta);
    k1_pamiec_tekst(b, sizeof b, pam_calk);
    snprintf(buf, n, T("%s z %s"), a, b);
}

void pamiec_model(char *buf, size_t n)
{
    buf[0] = '\0';
    if (pam_calk > 0)
        k1_pamiec_tekst(buf, n, pam_calk);
}

void bateria_model(char *buf, size_t n)
{
    if (n > 0)
        buf[0] = '\0';
}

/* What the battery does now (the same words as Ustawienia → Bateria). */
void bateria_opis(char *buf, size_t n)
{
    char w[24], c[32];
    const char *s = k1_bateria_stan(bat.stan);
    int laduje = bat.stan == K1_BAT_LADOWANIE;
    k1_dziesietne(w, sizeof w, ((long)bat.moc_mw + 50) / 100);
    k1_minuty(c, sizeof c, bat.minuty);
    if (!bat.obecna) {
        snprintf(buf, n, T("Brak baterii, zasilanie z sieci"));
    } else if ((laduje || bat.stan == K1_BAT_ROZLADOWANIE) && bat.moc_mw >= 0) {
        if (bat.minuty < 0)
            snprintf(buf, n, "%s · %s W", s, w);
        else
            snprintf(buf, n, T("%s · %s W · %s ok. %s"), s, w, laduje ? T("do pełna") : T("zostało"), c);
    } else {
        snprintf(buf, n, "%s", s);
    }
}

/* The running zones nadzorca told us about (their VMM's profile runs). */
static int sesje(int *nr)
{
    int n = 0;
    for (int z = 1; z <= K1_STREFY_MAKS; z++)
        if (strefy[z].znana && uslugi[k1_strefa(z)->profil].dziala)
            nr[n++] = z;
    return n;
}

/* The sessions: a bar each in its colour — what it uses of what it may get; returns the new y. */
static int32_t rysuj_sesje(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    int nr[K1_STREFY_MAKS], n = sesje(nr), przegladarka = 1;
    int32_t x = PANEL_X, w = PANEL_W;
    char a[24], b[24], buf[64];
    for (int i = 0; i < n; i++)
        przegladarka &= strefy[nr[i]].nazwa[0] != '\0';
    if (n == 0)
        return y;
    zmienna(x, y, w, 28 + n * SESJA_H + 24, "Sesje teraz"); /* which run and how much memory each uses */
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x, y + 16, przegladarka ? T("Sesje przeglądarki") : T("Strefy"), k1_kolor(m->tekst, 255), 0);
    y += 28;
    for (int i = 0; i < n; i++, y += SESJA_H) {
        const struct k1_strefa_opis *z = k1_strefa(nr[i]);
        int32_t moze = strefy[nr[i]].moze > 0 ? strefy[nr[i]].moze : 1, u = strefy[nr[i]].uzywa;
        k1_kolo(o, (float)x + 5, (float)y + 8, 4, k1_kolor(z->kolor, 255));
        k1_tekst(o, K1_CZ_MALA_MOCNA, x + 16, y + 13, strefy[nr[i]].nazwa[0] ? k1_t_nazwa(strefy[nr[i]].nazwa, z->sesja) : k1_t(z->tytul),
                 k1_kolor(m->tekst, 255), w / 2);
        k1_pamiec_tekst(a, sizeof a, u);
        k1_pamiec_tekst(b, sizeof b, strefy[nr[i]].moze);
        snprintf(buf, sizeof buf, T("%s z %s"), a, b);
        k1_tekst(o, K1_CZ_MALA, x + w - k1_tekst_szer(K1_CZ_MALA, buf), y + 13, buf, k1_kolor(m->tekst2, 255), 0);
        k1_zaokraglony(o, (float)x, (float)y + 22, (float)w, 10, 5, k1_kolor(m->tekst, 22));
        k1_zaokraglony(o, (float)x, (float)y + 22, (float)w * (float)(u < moze ? u : moze) / (float)moze, 10, 5,
                       k1_kolor(z->kolor, 255));
    }
    return y + 24;
}

/* Services: name, processor, memory — as many rows as fit above the window's bottom. */
static void rysuj_uslugi(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    char a[40], buf[96];
    int32_t x = PANEL_X, w = PANEL_W, p, dzialaja, wiersz, maks = (apl.wys - 20 - y - 24) / WIERSZ;
    if (maks > WIERSZE_MAKS)
        maks = WIERSZE_MAKS;
    if (maks < 3)
        maks = 3;
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x, y + 16, T("Usługi i aplikacje"), k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, x + w - 200, y + 16, T("procesor"), k1_kolor(m->tekst3, 255), 0);
    k1_tekst(o, K1_CZ_MALA, x + w - 72, y + 16, T("pamięć"), k1_kolor(m->tekst3, 255), 0);
    y += 24;
    zmienna(x, y, w, apl.wys - y, "Usługi i aplikacje teraz"); /* which run and their numbers */
    k1_prostokat(o, x, y, w, 1, k1_kolor(m->tekst, 20));
    for (p = 1, dzialaja = 0; p <= K1_PROFIL_MAKS; p++)
        dzialaja += uslugi[p].dziala != 0;
    for (p = 1, wiersz = 0; p <= K1_PROFIL_MAKS; p++) {
        if (!uslugi[p].dziala)
            continue;
        if (++wiersz == maks && dzialaja > maks) { /* the last row says how many more */
            snprintf(buf, sizeof buf, T("… i jeszcze %d"), dzialaja - maks + 1);
            k1_tekst(o, K1_CZ_MALA, x, y + 16, buf, k1_kolor(m->tekst3, 255), 0);
            break;
        }
        k1_tekst(o, K1_CZ_MALA, x, y + 16, k1_t(k1_profil_nazwa(p)), k1_kolor(m->tekst, 255), 0);
        k1_dziesietne(a, sizeof a, uslugi[p].cpu);
        snprintf(buf, sizeof buf, "%s %%", a);
        k1_tekst(o, K1_CZ_MALA, x + w - 136 - k1_tekst_szer(K1_CZ_MALA, buf), y + 16, buf, k1_kolor(m->tekst2, 255), 0);
        k1_dziesietne(a, sizeof a, ((long)uslugi[p].kib * 10 + 512) / 1024);
        snprintf(buf, sizeof buf, "%s MB", a);
        k1_tekst(o, K1_CZ_MALA, x + w - k1_tekst_szer(K1_CZ_MALA, buf), y + 16, buf, k1_kolor(m->tekst2, 255), 0);
        y += WIERSZ;
    }
}

void rysuj_procesor(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    char a[24], buf[64];
    k1_dziesietne(a, sizeof a, probek ? cpu[PROBKI - 1] : 0);
    snprintf(buf, sizeof buf, "%s %%", a);
    naglowek(o, m, y, T("Wykorzystanie"), buf);
    snprintf(buf, sizeof buf, T("%d %s, ostatnia minuta"), (int)procesory, rdzenie(procesory));
    k1_tekst(o, K1_CZ_MALA, PANEL_X + k1_tekst_szer(K1_CZ_TEKST_MOCNA, T("Wykorzystanie")) + 10, y + 16, procesory ? buf : "",
             k1_kolor(m->tekst3, 255), 0);
    wykres(o, m, PANEL_X, y + 26, PANEL_W, WYKRES_H, cpu, probek);
    zmienna(PANEL_X + 260, y, PANEL_W - 260, 22, "Procesor teraz"); /* 0.10.2 step 3: the numbers and charts change */
    zmienna(PANEL_X, y + 24, PANEL_W, WYKRES_H + 4, "Wykres procesora");
    rysuj_uslugi(o, m, y + 26 + WYKRES_H + 20);
}

void rysuj_pamiec(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    char buf[64];
    pamiec_opis(buf, sizeof buf);
    naglowek(o, m, y, T("W użyciu"), pam_calk > 0 ? buf : "");
    k1_tekst(o, K1_CZ_MALA, PANEL_X + k1_tekst_szer(K1_CZ_TEKST_MOCNA, T("W użyciu")) + 10, y + 16, T("ostatnia minuta"),
             k1_kolor(m->tekst3, 255), 0);
    wykres(o, m, PANEL_X, y + 26, PANEL_W, WYKRES_H, pam, probek);
    zmienna(PANEL_X + 200, y, PANEL_W - 200, 22, "Pamięć teraz");
    zmienna(PANEL_X, y + 24, PANEL_W, WYKRES_H + 4, "Wykres pamięci");
    rysuj_uslugi(o, m, rysuj_sesje(o, m, y + 26 + WYKRES_H + 20)); /* 0.10.1 step 3: the sessions above the services */
}

/* The battery (0.6.3): how full, a bar, what it does now, the power draw and the time left at that rate. */
void rysuj_baterie(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    char a[24], buf[96];
    int32_t p = bat.procent < 0 ? 0 : bat.procent > 100 ? 100 : bat.procent;
    procent_tekst(a, sizeof a, bateria_promile());
    naglowek(o, m, y, T("Naładowanie"), a);
    zmienna(PANEL_X + 120, y, PANEL_W - 120, 22, "Bateria teraz");
    y += 30;
    k1_zaokraglony(o, (float)PANEL_X, (float)y, (float)PANEL_W, 12, 6, k1_kolor(m->tekst, 22));
    k1_zaokraglony(o, (float)PANEL_X, (float)y, (float)PANEL_W * (float)p / 100.0f, 12, 6, k1_kolor(m->akcent, 255));
    zmienna(PANEL_X, y - 2, PANEL_W, 16, "Pasek baterii");
    y += 24;
    zmienna(PANEL_X, y, PANEL_W, 3 * 24, "Bateria szczegóły");
    wiersz_opisu(o, m, y, T("Stan"), k1_bateria_stan(bat.stan));
    y += 24;
    k1_dziesietne(a, sizeof a, ((long)bat.moc_mw + 50) / 100);
    snprintf(buf, sizeof buf, "%s W", a);
    wiersz_opisu(o, m, y, T("Pobór mocy"), bat.moc_mw >= 0 ? buf : T("nieznany"));
    y += 24;
    k1_minuty(a, sizeof a, bat.minuty);
    snprintf(buf, sizeof buf, T("ok. %s"), a);
    wiersz_opisu(o, m, y, bat.stan == K1_BAT_LADOWANIE ? T("Do pełna") : T("Zostało"), bat.minuty >= 0 ? buf : T("nieznane"));
}

/* A message from nadzorca (already checked: k1_komunikat_sprawdz). */
void system_dane(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_ZASOBY_SYSTEM) {
        pam_uzyta = k->b, pam_calk = k->c, procesory = k->d, czas_pracy = k->e;
        probka(cpu, k->a);
        probka(pam, (int32_t)((long long)k->b * 1000 / k->c));
        if (probek < PROBKI)
            probek++;
        if (pierwsze) {
            pierwsze = 0;
            k1_log(TAG, "dane od nadzorcy: procesor %d‰, pamięć %d z %d MiB, %d CPU", (int)k->a, (int)k->b, (int)k->c,
                   (int)k->d);
        }
    } else if (k->typ == K1_KOM_BATERIA_POMIAR) {
        char opis[96];
        int nowa = !bat.znana || bat.obecna != k->a || bat.stan != k->c;
        bat.znana = 1, bat.obecna = k->a, bat.procent = k->b, bat.stan = k->c, bat.moc_mw = k->d, bat.minuty = k->e;
        bateria_opis(opis, sizeof opis);
        if (nowa) /* once per state, not every second */
            k1_log(TAG, "bateria: %s", opis);
    } else if (k->typ == K1_KOM_STREFA_PRZYDZIAL) { /* 0.10.1 step 3: a running zone's share */
        if (!strefy[k->obiekt].znana) /* once a zone: the tests read it */
            k1_log(TAG, "strefa %u: używa %d MiB z %d MiB", k->obiekt, (int)k->a, (int)k->b);
        strefy[k->obiekt].uzywa = k->a, strefy[k->obiekt].moze = k->b, strefy[k->obiekt].znana = 1;
    } else if (k->typ == K1_KOM_STREFA_NAZWA) {
        const int32_t n[5] = { k->a, k->b, k->c, k->d, k->e }; /* checked: k1_strefa_nazwa_dobra */
        memcpy(strefy[k->obiekt].nazwa, n, K1_STREFA_NAZWA_MAKS);
    } else if (k->typ == K1_KOM_ZASOBY_USLUGA) {
        uslugi[k->obiekt].cpu = k->a, uslugi[k->obiekt].kib = k->b, uslugi[k->obiekt].dziala = k->c;
    }
}
