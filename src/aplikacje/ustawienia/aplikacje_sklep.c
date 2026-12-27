/* K1 Ustawienia — Aplikacje → "Ze Sklepu" (0.14.0 step 2b, ADR 0066 pkt 6; ADR 0020 pkt 2): every application from the
 * Sklep installed on this computer, a card each (as the sessions of Przeglądarka): its colour and name, what it takes on
 * the disk and what its row in K1 lets it use (only to read: the row sets it, never the image), whether it remembers or
 * forgets when closed (its disk in skarbiec), "Szybka grafika i filmy" (only where the card serves it), "Mikrofon" (0.14.0
 * step 4, ADR 0071: only a row that may hear it; on after installing — the owner's D5), "Pobrane od razu w Plikach"
 * (0.28.5, ADR 0104: only a row that saves files, and only while it remembers — else K1 asks each time) and "Usuń…" —
 * asked on the card, with "Usuń też dane aplikacji" unticked (as in the Sklep: the owner's D3: A). nadzorca keeps the
 * choices (fd 4: SKLEP_STAN, SKLEP_WERSJA (its own version, 0.25.0 — ADR 0094), STREFY_STAN, STREFY_GRAFIKA (c: the
 * microphones, d: the downloads), POSR_KARTA in; STREFA_TRWALOSC, STREFA_GRAFIKA (b = K1_PRZEL_*: which switch) and
 * URUCHOM_STREFE c = USUN out); a change works from the application's next start. The tabs "Ze Sklepu | Otwieranie
 * plików" are there only while one is installed: without it the section is as before (aplikacje.c). The names are the
 * rows' titles (code, not the user's text). Part of Ustawienia (ustawienia.h). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_manifest.h"
#include "k1_menu.h"
#include "k1_posrednik.h"
#include "k1_przewijane.h"
#include "k1_uslugi.h"
#include "ustawienia.h"

#define KARTA_H 166   /* the size, OPIS_WIERSZY of what it may use; three switches on the right (0.28.5) */
#define KARTA_KROK 172
#define OPIS_W 218    /* the left column under the title: beside the switches */
#define OPIS_WIERSZY 3 /* all of Discord's permissions, in both languages (0.32.4) */
#define KARTY_Y (SIEC_Y - 4)
#define KARTY_WYS (apl.wys - KARTY_Y - 48) /* above the line at the bottom; more applications: the cards scroll */
#define SEG_PW 184 /* "Pamięta | Zapomina" */
#define SEG_PH 28
#define PRZ_H 26
#define PRZEL_W 36
#define PRZEL_H 20
#define GRAFIKA_NAPIS T("Szybka grafika i filmy")
#define MIKROFON_NAPIS T("Mikrofon") /* as on the browser's sessions (przegladarka.c) */

static struct {
    int zainstalowana[K1_STREFY_MAKS + 1];
    int32_t mib[K1_STREFY_MAKS + 1];
    uint32_t wersja[K1_STREFY_MAKS + 1]; /* SKLEP_WERSJA b: the installed one, 0 — unknown */
    int32_t pamietaja, dysk, dzialaja, grafika, mikrofon, pobrane; /* STREFY_GRAFIKA a, c, d */
    int karta; /* POSR_KARTA a == UMIE */
} sa;
static int zakladka; /* 0 "Ze Sklepu", 1 "Otwieranie plików" */
static int pytana, z_danymi, najechany = -1;

void sklep_ust_odbierz(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_SKLEP_STAN && k->a >= 1 && k->a <= K1_STREFY_MAKS) {
        int bylo = sa.zainstalowana[k->a];
        sa.zainstalowana[k->a] = k->b == K1_SKLEP_ZAINSTALOWANA;
        sa.mib[k->a] = k->c;
        if (bylo != sa.zainstalowana[k->a])
            k1_log(TAG, "aplikacje: %s %s", k1_strefa(k->a)->tytul, bylo ? "usunięta" : "zainstalowana");
        if (!sa.zainstalowana[k->a] && pytana == k->a)
            pytana = 0;
    } else if (k->typ == K1_KOM_SKLEP_WERSJA) { /* a zone from the Sklep (checked) */
        sa.wersja[k->a] = (uint32_t)k->b;
    } else if (k->typ == K1_KOM_STREFY_STAN) {
        sa.pamietaja = k->a, sa.dysk = k->c, sa.dzialaja = k->d;
    } else if (k->typ == K1_KOM_STREFY_GRAFIKA) {
        sa.grafika = k->a, sa.mikrofon = k->c, sa.pobrane = k->d;
    } else if (k->typ == K1_KOM_POSR_KARTA) {
        sa.karta = k->a == K1_POSR_KARTA_UMIE;
    }
}

/* The installed applications in table order; how many. */
static int zainstalowane(int *nr)
{
    int n = 0;
    for (int z = 1; z <= K1_STREFY_MAKS; z++)
        if (sa.zainstalowana[z])
            nr[n++] = z;
    return n;
}

int sklep_ust_jest(int nr)
{
    return sa.zainstalowana[nr];
}

int sklep_ust_zakladki(void)
{
    int nr[K1_STREFY_MAKS];
    return zainstalowane(nr) > 0;
}

int sklep_ust_pliki(void)
{
    return !sklep_ust_zakladki() || zakladka == 1;
}

static int bit(int32_t b, int nr)
{
    return (b >> (nr - 1)) & 1;
}

static void do_nadzorcy(struct k1_komunikat k)
{
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        k1_log(TAG, "aplikacje: prośba do nadzorcy nie wysłana");
}

/* The cards in their part of the window (k1_przewijane.h), as many as are installed now. */
static struct k1_przewijane *karty(int n)
{
    static struct k1_przewijane p;
    k1_przewijane_ustaw(&p, TRESC_X, KARTY_Y, apl.szer - TRESC_X - 24, KARTY_WYS, n * KARTA_KROK - (KARTA_KROK - KARTA_H));
    return &p;
}

/* Where everything of the card whose top is at y is: the only layout of the tab. */
enum { P_KARTA, P_SEGMENT, P_USUN, P_GRAFIKA, P_POBRANE, P_MIKROFON, P_DANE, P_TAK, P_NIE, P_LICZBA };
static void uklad(int32_t y, struct k1_przycisk p[P_LICZBA])
{
    int32_t w = apl.szer - TRESC_X - 24, d = y + KARTA_H - 34;
    p[P_KARTA] = (struct k1_przycisk){ TRESC_X, y, w, KARTA_H, NULL, K1_PRZ_ZWYKLY };
    p[P_SEGMENT] = (struct k1_przycisk){ TRESC_X + w - 16 - SEG_PW, d - 2, SEG_PW, SEG_PH, NULL, K1_PRZ_ZWYKLY };
    p[P_USUN] = (struct k1_przycisk){ TRESC_X + 28, d, 80, PRZ_H, T("Usuń…"), K1_PRZ_NA_KARCIE };
    p[P_GRAFIKA] = (struct k1_przycisk){ TRESC_X + w - 16 - PRZEL_W, y + 12, PRZEL_W, PRZEL_H, NULL, K1_PRZ_ZWYKLY };
    p[P_POBRANE] = (struct k1_przycisk){ TRESC_X + w - 16 - PRZEL_W, y + 40, PRZEL_W, PRZEL_H, NULL, K1_PRZ_ZWYKLY };
    p[P_MIKROFON] = (struct k1_przycisk){ TRESC_X + w - 16 - PRZEL_W, y + 68, PRZEL_W, PRZEL_H, NULL, K1_PRZ_ZWYKLY };
    p[P_DANE] = (struct k1_przycisk){ TRESC_X + 28, d, 200, PRZ_H, NULL, K1_PRZ_ZWYKLY };
    p[P_TAK] = (struct k1_przycisk){ TRESC_X + w - 16 - 176, d, 84, PRZ_H, T("Usuń"), K1_PRZ_GLOWNY };
    p[P_NIE] = (struct k1_przycisk){ TRESC_X + w - 16 - 84, d, 84, PRZ_H, T("Anuluj"), K1_PRZ_ZWYKLY };
}

/* "Ma dostęp do: internetu, głośników." (the line under "Zajmuje ok. 3 MB.") */
static void opis(int nr, char *t, size_t n)
{
    const char *slowa[8];
    size_t d = 0;
    int ile = k1_zgody_slowa(nr, slowa, 8);
    for (int i = 0; i < ile && d < n; i++)
        d += (size_t)snprintf(t + d, n - d, "%s%s", i ? ", " : T("Ma dostęp do: "), slowa[i]);
    if (d < n)
        snprintf(t + d, n - d, "%s", ile ? "." : T("Ma dostęp tylko do swojego okna."));
}

static int z_mikrofonem(int nr)
{
    return k1_strefa_moze(k1_strefa(nr), K1_ZGODA_MIKROFON);
}

void przelacznik_rysuj(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_przycisk *g, const char *napis,
                       const char *nazwa, int nr, int wlaczony, int dostepny)
{
    int32_t tw = k1_tekst_szer(K1_CZ_MALA, napis);
    char el[40];
    k1_tekst(o, K1_CZ_MALA, g->x - 10 - tw, g->y + 15, napis, k1_kolor(dostepny ? m->tekst2 : m->tekst3, 255), 0);
    k1_przelacznik(o, m, g->x, g->y, dostepny && wlaczony, !dostepny);
    snprintf(el, sizeof el, "%s %d", nazwa, nr); /* k1: opis ekranu */
    k1_el(K1_EL_PRZYCISK, el, g->x - 10 - tw, g->y, tw + 10 + g->w, g->h,
          (dostepny && wlaczony ? K1_EL_WYBRANY : 0) | (dostepny ? 0 : K1_EL_NIEDOSTEPNY));
}

int przelacznik_pod(const struct k1_przycisk *g, const char *napis, int32_t x, int32_t y)
{
    return x >= g->x - 10 - k1_tekst_szer(K1_CZ_MALA, napis) && x < g->x + g->w && y >= g->y && y < g->y + g->h;
}

struct akapit {
    struct k1_obraz *o;
    int32_t x, y;
    uint32_t kolor;
};

static void linia_opisu(const char *t, int nr, void *kontekst)
{
    const struct akapit *a = kontekst;
    if (nr < OPIS_WIERSZY)
        k1_tekst(a->o, K1_CZ_MALA, a->x, a->y + nr * 18, t, a->kolor, OPIS_W);
}

static void pole_wyboru(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_przycisk *p)
{
    float x = (float)p->x, y = (float)p->y + 5;
    if (z_danymi)
        k1_zaokraglony(o, x, y, 16, 16, 4, k1_kolor(m->akcent, 255)),
            k1_kreska(o, x + 4, y + 8, x + 7, y + 11, 1.6f, k1_kolor(m->na_akcencie, 255)),
            k1_kreska(o, x + 7, y + 11, x + 12, y + 4, 1.6f, k1_kolor(m->na_akcencie, 255));
    k1_obrys(o, x, y, 16, 16, 4, 1, k1_kolor(z_danymi ? m->akcent : m->tekst3, 255));
    k1_tekst(o, K1_CZ_MALA, p->x + 26, p->y + 18, T("Usuń też dane aplikacji"), k1_kolor(m->tekst, 255), 0);
    k1_el(K1_EL_PRZYCISK, "Usuń też dane aplikacji", p->x, p->y, p->w, p->h, z_danymi ? K1_EL_WYBRANY : 0);
}

static void karta(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, int i, int nr)
{
    static const char *const etykiety[] = { TS("Pamięta"), TS("Zapomina") };
    struct k1_przycisk p[P_LICZBA];
    const struct k1_przycisk *k = &p[P_KARTA], *s = &p[P_SEGMENT];
    struct akapit a = { .o = o, .kolor = k1_kolor(m->tekst2, 255) };
    char t[160];
    uklad(y, p);
    a.x = k->x + 38, a.y = k->y + 72;
    k1_zaokraglony(o, (float)k->x, (float)k->y, (float)k->w, (float)k->h, 10, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)k->x, (float)k->y, (float)k->w, (float)k->h, 10, 1.0f, k1_kolor(m->tekst, 20));
    k1_ikona_w_kole(o, (enum k1_ikona)k1_strefa(nr)->ikona, (float)k->x + 12, (float)k->y + 12, 22,
                    k1_kolor(k1_strefa(nr)->kolor, 255)); /* its icon, as in the Start menu (2026-12-03) */
    k1_tekst(o, K1_CZ_TEKST_MOCNA, k->x + 38, k->y + 28, k1_t(k1_strefa(nr)->tytul), k1_kolor(m->tekst, 255), k->w - 260);
    if (pytana == nr) {
        k1_tekst(o, K1_CZ_MALA, k->x + 38, k->y + 50, T("Usunąć tę aplikację z komputera?"), k1_kolor(m->tekst, 255), 0);
        pole_wyboru(o, m, &p[P_DANE]);
        k1_przycisk(o, m, &p[P_TAK], K1_CZ_MALA_MOCNA, najechany == i * P_LICZBA + P_TAK, 1);
        k1_przycisk(o, m, &p[P_NIE], K1_CZ_MALA, najechany == i * P_LICZBA + P_NIE, 1);
        return;
    }
    if (sa.wersja[nr] != 0) {
        char w[16];
        k1_wersja_tekst(sa.wersja[nr], w, sizeof w);
        snprintf(t, sizeof t, T("Wersja %s, zajmuje ok. %d MB."), w, (int)sa.mib[nr]);
    } else {
        snprintf(t, sizeof t, T("Zajmuje ok. %d MB."), (int)sa.mib[nr]);
    }
    k1_tekst(o, K1_CZ_MALA, k->x + 38, k->y + 50, t, k1_kolor(m->tekst2, 255), OPIS_W);
    zmienne("Miejsce aplikacji", k->y + 36, 20); /* the version and the MB change with an update */
    opis(nr, t, sizeof t);
    k1_zawin(t, OPIS_W, K1_CZ_MALA, linia_opisu, &a);
    k1_przycisk(o, m, &p[P_USUN], K1_CZ_MALA, najechany == i * P_LICZBA + P_USUN, !bit(sa.dzialaja, nr));
    /* k1: opis ekranu */
    przelacznik_rysuj(o, m, &p[P_GRAFIKA], GRAFIKA_NAPIS, "Szybka grafika", nr, bit(sa.grafika, nr), sa.karta);
    if (k1_strefa_z_plikami(nr))
        /* k1: opis ekranu */
        przelacznik_rysuj(o, m, &p[P_POBRANE], POBRANE_NAPIS, "Pobrane", nr, bit(sa.pobrane, nr), bit(sa.pamietaja, nr));
    if (z_mikrofonem(nr))
        przelacznik_rysuj(o, m, &p[P_MIKROFON], MIKROFON_NAPIS, "Mikrofon", nr, bit(sa.mikrofon, nr), 1); /* k1: opis ekranu */
    k1_segment(o, m, s->x, s->y, s->w, s->h, etykiety, 2, sa.dysk && bit(sa.pamietaja, nr) ? 0 : 1, -1);
    if (!sa.dysk) /* without K1-DANE every application forgets: muted */
        k1_zaokraglony(o, (float)s->x, (float)s->y, (float)s->w, (float)s->h, 8, k1_kolor(m->pole, 130));
}

void sklep_ust_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    static const char *const zakladki[] = { TS("Ze Sklepu"), TS("Otwieranie plików") };
    int nr[K1_STREFY_MAKS], n = zainstalowane(nr);
    struct k1_przewijane *p = karty(n);
    struct k1_obraz l;
    k1_segment(o, m, TRESC_X, ZAKLADKI_Y, ZAKLADKI_W + 60, ZAKLADKI_H, zakladki, 2, zakladka, -1);
    if (zakladka != 0)
        return;
    l = k1_przewijane_poczatek(o, p);
    for (int i = 0; i < n; i++) {
        int32_t y = i * KARTA_KROK - p->przes;
        if (y + KARTA_H > 0 && y < p->wys)
            karta(&l, m, y, i, nr[i]);
    }
    k1_przewijane_koniec(o, m, p);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, apl.wys - 24, T("Nowe wersje aplikacji K1 pobiera sam, w tle, niezależnie od wersji K1."),
             k1_kolor(m->tekst3, 255), apl.szer - TRESC_X - 24);
}

/* The card's button under (x, y): card * P_LICZBA + P_*, or -1. */
static int pod(int32_t x, int32_t y)
{
    int nr[K1_STREFY_MAKS], n = zainstalowane(nr);
    y = k1_przewijane_y(karty(n), y);
    for (int i = 0; i < n && zakladka == 0 && y >= 0; i++) {
        struct k1_przycisk p[P_LICZBA];
        uklad(i * KARTA_KROK, p);
        for (int j = P_SEGMENT; j < P_LICZBA; j++) {
            int pytanie = j == P_DANE || j == P_TAK || j == P_NIE;
            const char *napis = j == P_GRAFIKA ? GRAFIKA_NAPIS : j == P_POBRANE ? POBRANE_NAPIS
                                : j == P_MIKROFON ? MIKROFON_NAPIS : NULL;
            if (pytanie != (pytana == nr[i]) || (pytana == nr[i] && j == P_SEGMENT) ||
                (j == P_MIKROFON && !z_mikrofonem(nr[i])) || (j == P_POBRANE && !k1_strefa_z_plikami(nr[i])))
                continue;
            if (napis ? przelacznik_pod(&p[j], napis, x, y) : k1_przycisk_pod(&p[j], 1, x, y) == 0)
                return i * P_LICZBA + j;
        }
    }
    return -1;
}

int sklep_ust_najechanie(int32_t x, int32_t y)
{
    int b = x < 0 ? -1 : pod(x, y);
    if (b == najechany)
        return 0;
    najechany = b;
    return 1;
}

int sklep_ust_przewin(int32_t x, int32_t y, int32_t d)
{
    int nr[K1_STREFY_MAKS], n = zainstalowane(nr);
    if (n == 0 || zakladka != 0 || x < TRESC_X || k1_przewijane_y(karty(n), y) < 0 ||
        !k1_przewijane_ruch(karty(n), d, KARTA_KROK / 2))
        return 0;
    najechany = pod(x, y);
    return 1;
}

static void klik_karty(int nr, int j, int32_t x)
{
    struct k1_przycisk p[P_LICZBA];
    switch (j) {
    case P_SEGMENT: {
        int s;
        uklad(0, p);
        s = x < p[P_SEGMENT].x + SEG_PW / 2 ? K1_STALA : K1_JEDNORAZOWA;
        if (sa.dysk)
            do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_TRWALOSC, (uint32_t)nr, s, 0, 0, 0, 0));
        break;
    }
    case P_GRAFIKA:
        if (sa.karta)
            do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_GRAFIKA, (uint32_t)nr, !bit(sa.grafika, nr), 0, 0, 0, 0));
        break;
    case P_MIKROFON: { /* 0.14.0 step 4: from the application's next start */
        int g = !bit(sa.mikrofon, nr);
        k1_log(TAG, "aplikacje: %s — mikrofon %s", k1_strefa(nr)->tytul, g ? "włączony" : "wyłączony");
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_GRAFIKA, (uint32_t)nr, g, K1_PRZEL_MIKROFON, 0, 0, 0));
        sa.mikrofon = g ? sa.mikrofon | 1 << (nr - 1) : sa.mikrofon & ~(1 << (nr - 1));
        break;
    }
    case P_POBRANE: { /* 0.28.5: at once, also in the application running now */
        int g = !bit(sa.pobrane, nr);
        if (!bit(sa.pamietaja, nr))
            break;
        k1_log(TAG, "aplikacje: %s — pobrane %s", k1_strefa(nr)->tytul, g ? "od razu w Plikach" : "po pytaniu");
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_GRAFIKA, (uint32_t)nr, g, K1_PRZEL_POBRANE, 0, 0, 0));
        sa.pobrane = g ? sa.pobrane | 1 << (nr - 1) : sa.pobrane & ~(1 << (nr - 1));
        break;
    }
    case P_USUN:
        if (!bit(sa.dzialaja, nr))
            pytana = nr, z_danymi = 0;
        break;
    case P_DANE:
        z_danymi = !z_danymi;
        break;
    case P_TAK:
        k1_log(TAG, "aplikacje: usuń %s%s", k1_strefa(nr)->tytul, z_danymi ? " (z danymi)" : "");
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, nr, 0, K1_STREFA_USUN, z_danymi, 0));
        pytana = 0;
        break;
    default: /* P_NIE */
        pytana = 0;
    }
}

int sklep_ust_klik(int32_t x, int32_t y)
{
    int nr[K1_STREFY_MAKS], b;
    if (!sklep_ust_zakladki())
        return 0;
    b = k1_segment_trafienie(TRESC_X, ZAKLADKI_Y, ZAKLADKI_W + 60, ZAKLADKI_H, 2, x, y);
    if (b >= 0) {
        if (b != zakladka)
            aplikacje_od_gory();
        zakladka = b;
        pytana = 0;
        k1_log(TAG, "aplikacje: zakładka %s", b == 0 ? "Ze Sklepu" : "Otwieranie plików");
        if (b == 1)
            aplikacje_loguj();
        k1_apl_odswiez(&apl);
        return 1;
    }
    if (zakladka != 0 || (b = pod(x, y)) < 0)
        return 0;
    zainstalowane(nr);
    klik_karty(nr[b / P_LICZBA], b % P_LICZBA, x);
    k1_apl_odswiez(&apl); /* the question, the box: drawn now (a setting comes back from nadzorca anyway) */
    return 1;
}

void sklep_ust_zamknij(void)
{
    pytana = 0;
}
