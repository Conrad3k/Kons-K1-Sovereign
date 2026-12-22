/* K1 gui — a file from a zone (0.11.0 step 2, ADR 0052; since 0.28.5 ADR 0104). nadzorca says that a zone has a file
 * for Pliki (POBRANIE: the zone, its number, size, a name of K1 in a sealed memfd — read again here and checked) and
 * what to do with it:
 *   ZMIANA   a changed version of a file opened from Pliki: nadzorca writes it into the original already
 *   OD_RAZU  a download: saved in Pobrane at once when the user clicked or pressed a key in that window in the last
 *            GEST_S (ekran counts it: STREFA_GEST) — else, as below
 *   PYTAJ    the window asks: the session (its dot in the session's colour), the name, the size, "Zapisz w Pobranych",
 *            "Zapisz i otwórz w…", "Zostaw w …" (it stays on the list of the window's panel: pliki_okna.c)
 * The answer goes to nadzorca (POBRANIE_DECYZJA); how it ended comes back (POBRANIE_WYNIK): the panel and its button hear
 * it, a download saved by itself shows the short message (wiadomosc.c), one that could not be saved — this window says
 * why. A file too big for Pliki: "OK" only. Several files: one window after another.
 * The window does not go on a click beside it (the answer is the user's gesture in K1's window, ADR 0027 p. 2); a menu
 * opened over it shows it again when the menu closes. Drawn on the panel of the right-click menu (kontekst.c), like
 * "Mało pamięci". The log never has a name: "sesja N, plik M". */
#include <stdio.h>
#include <string.h>

#include "gui.h"
#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "k1_memfd.h"

#define SZER_MIN 440
#define WYS 212
#define PAD 20
#define PRZ_Y (WYS - 52)
#define KOLEJKA 16   /* files of all zones: asked about, or being saved */
#define GEST_S 600
_Static_assert(SZER_MIN <= KONT_SZER && WYS <= KONT_WYS, "okienko w panelu");

enum { O_PYTANIE = 0, O_ZA_DUZY, O_BLAD }; /* what the window says */
enum { PO_NIC = 0, PO_WIADOMOSC, PO_OTWORZ }; /* once it is saved: the button on the bar says it, a short message, "Otwórz w…" */
#define ODP_OTWORZ 100 /* the button "Zapisz i otwórz w…": ZAPISZ, then PO_OTWORZ */
/* The buttons of each kind, the main one first (at the right) — its label and the answer to nadzorca (K1_POB_*). */
static const struct {
    const char *etykieta;
    int odp;
} przyciski_rodzaju[][3] = {
    [O_PYTANIE] = { { TS("Zapisz w Pobranych"), K1_POB_ZAPISZ }, { TS("Zapisz i otwórz w…"), ODP_OTWORZ },
                    { TS("Zostaw w programie"), K1_POB_ZOSTAW } },
    [O_ZA_DUZY] = { { "OK", K1_POB_ZOSTAW } },
    [O_BLAD] = { { "OK", -1 } },
};

struct plik {
    int strefa, rodzaj, wynik; /* rodzaj: O_*; wynik: K1_PS_W_* of O_BLAD */
    int po;                    /* PO_* */
    struct plik_okna p;
};
static struct plik kol[KOLEJKA];        /* the windows, one after another */
static int n, hover = -1;
static struct plik zapisywane[KOLEJKA]; /* files being saved (strefa 0: a free place): their result comes */
static struct plik pytane[KOLEJKA];     /* downloads waiting for ekran's word about the user's gesture (strefa 0: free) */

/* Into a free place of `t`; 0 when there is none (never: nadzorca lets a zone have K1_PS_CZEKA files). */
static int wstaw(struct plik *t, const struct plik *f)
{
    for (int i = 0; i < KOLEJKA; i++)
        if (t[i].strefa == 0) {
            t[i] = *f;
            return 1;
        }
    return 0;
}

static struct plik *znajdz(struct plik *t, int strefa, int32_t nr)
{
    for (int i = 0; i < KOLEJKA; i++)
        if (t[i].strefa == strefa && t[i].p.nr == nr)
            return &t[i];
    return NULL;
}

static const char *nazwa_okna(int z) /* "Przeglądarka · Ogólna": the title and the session's name */
{
    static char b[64];
    snprintf(b, sizeof b, "%s%s%s", k1_t(k1_strefa(z)->tytul), nazwa_sesji(z)[0] ? " · " : "", nazwa_sesji(z));
    return b;
}

static const char *etykieta(int rodzaj, int i)
{
    if (przyciski_rodzaju[rodzaj][i].odp == K1_POB_ZOSTAW && rodzaj == O_PYTANIE && n > 0 &&
        k1_strefa(kol[0].strefa)->zrodlo != K1_OBRAZ_SKLEP)
        return T("Zostaw w przeglądarce");
    return k1_t(przyciski_rodzaju[rodzaj][i].etykieta);
}

/* The width of the window shown: its buttons in one row. */
static int32_t szer(void)
{
    int r = n > 0 ? kol[0].rodzaj : O_BLAD;
    int32_t w = 2 * PAD - 8;
    for (int i = 0; i < 3 && przyciski_rodzaju[r][i].etykieta != NULL; i++)
        w += k1_tekst_szer(K1_CZ_TEKST_MOCNA, etykieta(r, i)) + 32 + 8;
    return w < SZER_MIN ? SZER_MIN : w > KONT_SZER ? KONT_SZER : w;
}

/* The buttons of the window shown (przyciski_rodzaju), from the right; how many. */
static int przyciski(struct k1_przycisk p[3])
{
    int r = n > 0 ? kol[0].rodzaj : O_BLAD, ile = 0;
    for (int i = 0; i < 3 && przyciski_rodzaju[r][i].etykieta != NULL; i++, ile++) {
        p[i].etykieta = etykieta(r, i);
        p[i].w = k1_tekst_szer(K1_CZ_TEKST_MOCNA, p[i].etykieta) + 32;
        p[i].h = 36;
        p[i].y = PRZ_Y;
        p[i].styl = i == 0 ? K1_PRZ_GLOWNY : i == 1 && r == O_PYTANIE ? K1_PRZ_ZWYKLY : K1_PRZ_CICHY;
        p[i].x = i == 0 ? szer() - PAD - p[i].w : p[i - 1].x - 8 - p[i].w;
    }
    return ile;
}

/* What the window says under the name: one line, or two (the second: *dalej, else NULL). */
static const char *pytanie(const struct plik *f, const char **dalej)
{
    *dalej = f->rodzaj == O_PYTANIE ? NULL : T("Plik zostaje tylko w programie.");
    if (f->rodzaj == O_PYTANIE)
        return T("Zapisać go w Plikach → Pobrane?");
    if (f->rodzaj == O_ZA_DUZY)
        return T("Jest za duży dla Plików (najwyżej 4 GB).");
    return f->wynik == K1_PS_W_MIEJSCE ? T("Za mało miejsca na dysku.") : T("Zapis się nie udał.");
}

static void rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y)
{
    const struct plik *f = &kol[0];
    struct k1_przycisk p[3];
    char t[96], r[24];
    const char *dalej;
    int32_t w = szer();
    int ile, i;
    if (n == 0)
        return;
    k1_cien(o, (float)x, (float)y, (float)w, WYS, 16, 4, 16, 60);
    k1_zaokraglony(o, (float)x, (float)y, (float)w, WYS, 16, k1_kolor(m->tlo, m->panel_alfa));
    k1_obrys(o, (float)x, (float)y, (float)w, WYS, 16, 1.0f, k1_kolor(m->tekst, 22));
    k1_kolo(o, (float)x + PAD + 5, (float)y + 29, 5, k1_kolor(k1_strefa(f->strefa)->kolor, 255));
    snprintf(t, sizeof t, "%s %s", nazwa_okna(f->strefa), f->rodzaj == O_BLAD ? T("· nie zapisano pliku") : T("pobrała plik"));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x + PAD + 18, y + 34, t, k1_kolor(m->tekst, 255), w - 2 * PAD - 18);
    k1_tekst(o, K1_CZ_TEKST, x + PAD, y + 72, f->p.nazwa, k1_kolor(m->tekst, 255), w - 2 * PAD);
    k1_rozmiar_tekst(f->p.rozmiar, r, sizeof r);
    k1_tekst(o, K1_CZ_MALA, x + PAD, y + 92, r, k1_kolor(m->tekst2, 255), 0);
    k1_tekst(o, K1_CZ_MALA, x + PAD, y + 122, pytanie(f, &dalej), k1_kolor(m->tekst2, 255), w - 2 * PAD);
    if (dalej != NULL)
        k1_tekst(o, K1_CZ_MALA, x + PAD, y + 140, dalej, k1_kolor(m->tekst2, 255), w - 2 * PAD);
    k1_prostokat(o, x + 16, y + PRZ_Y - 12, w - 32, 1, k1_kolor(m->tekst, 22));
    ile = przyciski(p);
    for (i = 0; i < ile; i++) {
        p[i].x += x, p[i].y += y;
        k1_przycisk(o, m, &p[i], K1_CZ_TEKST_MOCNA, hover == i, 1);
    }
}

static const char *rodzaj_logu(void)
{
    /* k1: napis do logu */
    static const char *const r[] = { [O_PYTANIE] = "pobranie", [O_ZA_DUZY] = "pobranie za duże", [O_BLAD] = "nie zapisano" };
    return r[kol[0].rodzaj];
}

/* The tests click by this line. */
static void loguj(int32_t x, int32_t y)
{
    struct k1_przycisk p[3];
    char b[200];
    size_t d = 0;
    int ile = przyciski(p);
    for (int i = 0; i < ile && d < sizeof b; i++)
        d += (size_t)snprintf(b + d, sizeof b - d, "; %s %d,%d", p[i].etykieta, x + p[i].x + p[i].w / 2,
                              y + p[i].y + p[i].h / 2);
    k1_log(TAG, "okienko (%s): sesja %d, plik %d%s", rodzaj_logu(), kol[0].strefa, (int)kol[0].p.nr, b);
}

static void pokaz(void);

static void usun_z_kolejki(int i)
{
    memmove(kol + i, kol + i + 1, (size_t)(n - i - 1) * sizeof kol[0]);
    n--;
    if (i > 0)
        return;
    hover = -1;
    kontekst_zamknij();
    if (n > 0)
        pokaz();
}

/* The decision to nadzorca; a file to save waits for its result, one left in the zone is on the list of its window. */
static void decyzja(struct plik *f, int odp)
{
    if (odp != K1_POB_ZOSTAW) {
        f->p.zapisuje = 1;
        wstaw(zapisywane, f);
    }
    if (f->rodzaj != O_ZA_DUZY)
        okno_plik(f->strefa, &f->p);
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_POBRANIE_DECYZJA, (uint32_t)f->strefa, f->p.nr, odp, 0, 0, 0));
}

/* "Zapisz w Plikach" on the panel of the zone's window. */
void pobranie_zapisz(int strefa, const struct plik_okna *p)
{
    struct plik f = { .strefa = strefa, .po = PO_NIC, .p = *p };
    decyzja(&f, K1_POB_ZAPISZ);
}

static void wskaznik(int rodzaj, int przycisk, int32_t x, int32_t y)
{
    struct k1_przycisk p[3];
    int ile = przyciski(p), w = rodzaj == K1_WSK_WYJSCIE ? -1 : k1_przycisk_pod(p, ile, x, y);
    if (w != hover) {
        hover = w;
        kontekst.brudna = 1;
    }
    if (rodzaj != K1_WSK_PUSZCZENIE || przycisk != K1_PRZYCISK_LEWY || w < 0 || n == 0)
        return; /* a click beside the window: it stays (the answer is the user's) */
    k1_log(TAG, "okienko (%s): sesja %d, plik %d: %s", rodzaj_logu(), kol[0].strefa, (int)kol[0].p.nr, p[w].etykieta);
    if (kol[0].rodzaj != O_BLAD) {
        int odp = przyciski_rodzaju[kol[0].rodzaj][w].odp;
        kol[0].po = odp == ODP_OTWORZ ? PO_OTWORZ : PO_NIC;
        decyzja(&kol[0], odp == ODP_OTWORZ ? K1_POB_ZAPISZ : odp);
    }
    usun_z_kolejki(0);
}

/* k1: opis ekranu */
static const struct okienko_wlasne okienko = { rysuj, loguj, wskaznik, "Pobrany plik", 0 };

static void pokaz(void)
{
    hover = -1;
    kontekst_wlasne(&okienko, 0, (k.szer_ekranu - szer()) / 2, k.wys_ekranu / 3);
}

/* The window for file f: now, or after the ones before it (or a menu) — pobranie_okresowe. */
static void okienko_dla(const struct plik *f, int rodzaj)
{
    if (n == KOLEJKA)
        return;
    kol[n] = *f;
    kol[n++].rodzaj = rodzaj;
    k1_log(TAG, "pobranie: sesja %d, plik %d — okienko", f->strefa, (int)f->p.nr);
    if (n == 1 && !kontekst_otwarte)
        pokaz();
}

/* POBRANIE: a file of zone m->obiekt (its name in fd). */
static void nowy_plik(const struct k1_komunikat *m, int fd)
{
    struct plik f;
    int32_t dl = m->d;
    memset(&f, 0, sizeof f);
    f.strefa = (int)m->obiekt, f.p.nr = m->a;
    f.p.rozmiar = k1_kom_u64(m->b, m->c);
    f.p.typ = K1_TYP_INNY; /* skarbiec knows it once it has the content */
    if (fd < 0 || k1_memfd_czytaj(fd, f.p.nazwa, (size_t)dl) != 0 || !k1_dok_nazwa_poprawna(f.p.nazwa, (size_t)dl) ||
        !k1_strefa(f.strefa)->okno || n == KOLEJKA) {
        k1_log(TAG, "pobranie: sesja %d, plik %d odrzucony", f.strefa, (int)f.p.nr);
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_POBRANIE_DECYZJA, (uint32_t)f.strefa, f.p.nr, K1_POB_ZOSTAW, 0, 0, 0));
        return;
    }
    if (f.p.rozmiar > K1_DOK_MAKS_BAJTY) {
        okienko_dla(&f, O_ZA_DUZY);
    } else if (m->e == K1_POB_ROD_ZMIANA) { /* nadzorca saves it already */
        wstaw(zapisywane, &f);
    } else if (m->e == K1_POB_ROD_OD_RAZU && wstaw(pytane, &f)) {
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_STREFA_GEST, 0, f.strefa, 0, 0, 0, 0));
    } else {
        okienko_dla(&f, O_PYTANIE);
    }
}

/* STREFA_GEST from ekran: how long ago the user clicked or pressed a key in the window of zone m->a. */
void pobranie_gest(const struct k1_komunikat *m)
{
    for (int i = 0; i < KOLEJKA; i++) {
        struct plik *f = &pytane[i];
        if (f->strefa != m->a)
            continue;
        k1_log(TAG, "pobranie: sesja %d, plik %d — gest %d s temu: %s", f->strefa, (int)f->p.nr, (int)m->b,
               m->b >= 0 && m->b <= GEST_S ? "zapisuję w Pobranych" : "pytam");
        f->po = PO_WIADOMOSC;
        if (m->b >= 0 && m->b <= GEST_S)
            decyzja(f, K1_POB_ZAPISZ);
        else
            okienko_dla(f, O_PYTANIE);
        f->strefa = 0;
    }
}

/* File f is in Pliki (POBRANIE_WYNIK m). */
static void zapisany(struct plik *f, const struct k1_komunikat *m)
{
    f->p.zapisuje = 0;
    f->p.gdzie = m->c, f->p.id = (uint32_t)m->d, f->p.typ = m->e;
    okno_plik(f->strefa, &f->p);
    if (m->c == K1_POB_GDZIE_OBOK || f->po == PO_WIADOMOSC)
        wiadomosc_plik(&f->p);
    else if (f->po == PO_OTWORZ)
        okno_otworz_w(f->p.id, f->p.typ, k.szer_ekranu / 2 - 100, k.wys_ekranu / 3);
}

/* POBRANIE_WYNIK: the end of a file — the user's answer was awaited, it was being saved, or it lay in the zone. */
static void koniec_pliku(const struct k1_komunikat *m)
{
    int strefa = (int)m->obiekt;
    struct plik *f = znajdz(zapisywane, strefa, m->a), *g = znajdz(pytane, strefa, m->a);
    if (g != NULL)
        g->strefa = 0;
    for (int i = n - 1; i >= 0; i--) /* it ended before the user answered (the session closed): its window goes */
        if (kol[i].strefa == strefa && kol[i].p.nr == m->a && kol[i].rodzaj != O_BLAD)
            usun_z_kolejki(i);
    if (m->b != K1_PS_W_ZAPISANY)
        okno_plik_zniknal(strefa, m->a);
    if (f == NULL)
        return;
    k1_log(TAG, "pobranie: sesja %d, plik %d — %s", strefa, (int)m->a,
           m->b != K1_PS_W_ZAPISANY ? "nie zapisany" : m->c == K1_POB_GDZIE_POBRANE ? "zapisany w Pobranych"
           : m->c == K1_POB_GDZIE_OBOK ? "zapisany obok oryginału"
           : m->c == K1_POB_GDZIE_WYBRANE ? "zapisany w wybranym miejscu" : "zapisany w oryginale");
    if (m->b == K1_PS_W_ZAPISANY) {
        zapisany(f, m);
    } else if (m->b != K1_PS_W_ZOSTAWIONY) {
        f->wynik = m->b;
        okienko_dla(f, O_BLAD);
    }
    f->strefa = 0;
}

/* POBRANIE (with the name's memfd) and POBRANIE_WYNIK from nadzorca (pasek_gorny.c reads fd 5). */
void pobranie_komunikat(const struct k1_komunikat *m, int fd)
{
    if (m->typ == K1_KOM_POBRANIE)
        nowy_plik(m, fd);
    else
        koniec_pliku(m);
}

/* Every loop of gui: a window covered by a menu comes back when the menu closes. */
void pobranie_okresowe(void)
{
    if (n > 0 && !kontekst_otwarte)
        pokaz();
}
