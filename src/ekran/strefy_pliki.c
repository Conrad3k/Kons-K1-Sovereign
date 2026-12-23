/* K1 ekran — the button "Pliki" in the middle of a zone window's bar (0.28.5, ADR 0104 p. 6; the owner's sketch A). For a
 * zone whose program takes files (K1_ZGODA_PLIKI). It says one of three things, all of them from the shell
 * (STREFA_PLIKI_STAN) — never from the zone: "Pliki"; "Zapisano w Plikach" for ZAPISANO_S after a file of the zone was
 * saved; "2 pliki do zapisania" while files are only in its program. A click asks the shell to open its panel under the
 * button (STREFA_PLIKI_KLIK). The bar is ekran's own (outside the zone's picture), so a page can neither cover the button
 * nor fake it (RYZYKA R26).
 * Here too: when the user last clicked or pressed a key in a zone's window (STREFA_GEST) — the shell saves a download at
 * once only soon after it; and a file the user picked in K1 for the program dropped in the middle of its window
 * (STREFA_UPUSC). For the tests: the element "Pliki" of the window in the screen's description. Part of ekran (ekran.h). */
#include <stdio.h>

#include "ekran.h"
#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "k1_okno.h"
#include "k1_opis.h"
#include "k1_ramka.h"
#include "k1_rysuj.h"

#define WYS 28
#define PAD 12        /* from the pill's end to the icon and from the text to its other end */
#define IKONA 16
#define ODSTEP 8      /* from the icon to the text; from the title to the pill */
#define ZAPISANO_S 3.0
#define ZIELEN 0x2f6b4fu        /* saved: the green of the sign of a copy (k1_przeciaganie) */
#define ZIELEN_CIEMNY 0x7fc4a0u /* on a dark bar */

static struct {
    int do_zapisania, panel; /* files only in the program; its panel is open */
    double zapisano;         /* "Zapisano w Plikach" until then (0: no) */
    double gest;             /* the user's last click or key in its window (0: none) */
} z[K1_STREFY_MAKS + 1];

/* The zone of window p when its bar has the button, else 0. */
static int numer(const struct pow *p)
{
    const struct k1_strefa_opis *o = okno_strefy(p) ? k1_strefa(s.kl[p->kl].apl) : NULL;
    return o != NULL && k1_strefa_z_plikami(o->nr) ? o->nr : 0;
}

/* The zone's window (at most one), or -1. */
static int okno(int nr)
{
    for (int i = 0; i < MAKS_POW; i++)
        if (okno_strefy(&s.p[i]) && s.kl[s.p[i].kl].apl == nr)
            return i;
    return -1;
}

static const char *napis(int nr, char *b, size_t n)
{
    if (z[nr].zapisano > 0)
        return T("Zapisano w Plikach");
    if (z[nr].do_zapisania == 0)
        return T("Pliki");
    snprintf(b, n, "%d %s", z[nr].do_zapisania,
             k1_odmiana(z[nr].do_zapisania, TS("plik do zapisania"), TS("pliki do zapisania"), TS("plików do zapisania")));
    return b;
}

/* The button of window p in screen px, in the middle of its bar (w 0: the bar has none). */
static struct prost miejsce(const struct pow *p)
{
    struct prost f = strefa_obszar(p), r = { 0, 0, 0, 0 };
    char b[64];
    int nr = numer(p);
    if (nr == 0 || pelny_jest(p))
        return r;
    r.w = na_ekran(2 * PAD + IKONA + ODSTEP + szer_tekstu(K1_CZ_MALA_MOCNA, napis(nr, b, sizeof b)));
    r.h = na_ekran(WYS);
    r.x = f.x + (f.w - r.w) / 2;
    r.y = p->y - na_ekran(K1_STREFA_TYTUL) + na_ekran((K1_STREFA_TYTUL - WYS) / 2);
    return r;
}

int32_t strefa_pliki_lewa(const struct pow *p)
{
    struct prost r = miejsce(p);
    return r.w > 0 ? na_interfejs(r.x - strefa_obszar(p).x) - ODSTEP : INT32_MAX;
}

struct rysunek {
    const struct k1_motyw *m; /* the bar's colours (strefy.c: barwy) */
    int nr, najechany, fokus;
};

static void rysuj(struct k1_obraz *o, int32_t x, int32_t y, const void *d)
{
    const struct rysunek *r = d;
    const struct k1_motyw *m = r->m;
    int jasny = k1_ramka_jasna(m->tlo), zapisany = z[r->nr].zapisano > 0, czeka = !zapisany && z[r->nr].do_zapisania > 0;
    uint32_t tekst = k1_kolor(r->fokus ? m->tekst : m->tekst2, 255);
    char b[64];
    const char *t = napis(r->nr, b, sizeof b);
    int32_t w = 2 * PAD + IKONA + ODSTEP + k1_tekst_szer(K1_CZ_MALA_MOCNA, t);
    float fx = (float)x, fy = (float)y;
    unsigned alfa = z[r->nr].panel ? 255 : r->najechany ? 210 : 130; /* white over a light bar, a little light over a dark one */
    k1_zaokraglony(o, fx, fy, (float)w, WYS, WYS / 2.0f, k1_kolor(0xffffff, jasny ? alfa : alfa / 7));
    k1_obrys(o, fx, fy, (float)w, WYS, WYS / 2.0f, 1.0f, k1_kolor(m->tekst, 34));
    if (zapisany) {
        uint32_t k = k1_kolor(jasny ? ZIELEN : ZIELEN_CIEMNY, 255);
        k1_kreska(o, fx + PAD + 2, fy + 14.5f, fx + PAD + 6, fy + 18.5f, 1.75f, k);
        k1_kreska(o, fx + PAD + 6, fy + 18.5f, fx + PAD + 14, fy + 9.5f, 1.75f, k);
    } else {
        k1_ikona(o, K1_IK_FOLDER, fx + PAD, fy + (WYS - IKONA) / 2.0f, IKONA, czeka ? k1_kolor(m->akcent_tekst, 255) : tekst);
    }
    k1_tekst(o, K1_CZ_MALA_MOCNA, x + PAD + IKONA + ODSTEP, y + WYS / 2 + 5, t, tekst, 0);
}

void strefa_pliki_rysuj(const struct pow *p, const struct prost *k, const struct k1_motyw *m)
{
    int i = (int)(p - s.p);
    struct prost r = miejsce(p);
    struct rysunek d = { m, numer(p), s.strefa_okno == i && s.strefa_przycisk == STREFA_PLIKI, s.fokus == i };
    if (r.w > 0)
        element_rysuj(k, r, r.x, r.y, rysuj, &d);
}

int strefa_pliki_pod(const struct pow *p, int32_t x, int32_t y)
{
    struct prost r = miejsce(p);
    return r.w > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

void strefa_pliki_klik(int i)
{
    struct prost r = miejsce(&s.p[i]);
    int sh = powloka();
    if (sh < 0 || r.w == 0)
        return;
    k1_log(TAG, "strefa %d: przycisk „Pliki” na pasku", numer(&s.p[i]));
    wyslij(sh, k1_komunikat_nowy(K1_KOM_STREFA_PLIKI_KLIK, 0, numer(&s.p[i]), r.x + r.w / 2, r.y + r.h, 0, 0));
}

int strefa_pliki_opis(struct k1_opis_el *el, int n, int i)
{
    struct prost r = miejsce(&s.p[i]);
    int nr = numer(&s.p[i]);
    if (n < 1 || r.w == 0)
        return 0;
    return opis_rekord(el, K1_EL_PRZYCISK, z[nr].panel || z[nr].do_zapisania > 0 ? K1_EL_WYBRANY : 0, s.p[i].okno, r.x, r.y,
                       r.w, r.h, z[nr].zapisano > 0 ? "Zapisano w Plikach" : "Pliki"); /* k1: opis ekranu */
}

static void uszkodz_pasek(int nr)
{
    int i = okno(nr);
    if (i >= 0) {
        struct prost f = strefa_obszar(&s.p[i]);
        uszkodz(f.x, f.y, f.w, strefa_nad());
    }
}

void strefa_pliki_gest(int i)
{
    if (i >= 0 && okno_strefy(&s.p[i]))
        z[s.kl[s.p[i].kl].apl].gest = k1_teraz();
}

/* The shell's messages about the files of zone m->a. */
void strefa_pliki_komunikat(int kl, const struct k1_komunikat *m)
{
    int nr = m->a, i = okno(nr);
    if (m->typ == K1_KOM_STREFA_GEST) {
        double temu = k1_teraz() - z[nr].gest;
        wyslij(kl, k1_komunikat_nowy(K1_KOM_STREFA_GEST, 0, nr,
                                     i < 0 || z[nr].gest <= 0 ? -1 : temu > K1_GEST_MAKS_S ? K1_GEST_MAKS_S : (int32_t)temu,
                                     i >= 0 && i == s.fokus, 0, 0));
    } else if (m->typ == K1_KOM_STREFA_UPUSC) {
        if (i >= 0)
            wyslij(s.p[i].kl, k1_komunikat_nowy(K1_KOM_UPUSC_STREFA, s.p[i].id, s.p[i].w / 2, s.p[i].h / 2, 1, 0, 0));
    } else {
        if (m->c)
            z[nr].zapisano = k1_teraz() + ZAPISANO_S;
        if (m->b != z[nr].do_zapisania || m->c)
            k1_log(TAG, "strefa %d: przycisk „Pliki” — %s, do zapisania %d", nr, m->c ? "zapisano" : "zmiana", (int)m->b);
        z[nr].do_zapisania = m->b;
        z[nr].panel = m->d;
        uszkodz_pasek(nr);
    }
}

int strefa_pliki_czas_ms(void)
{
    double teraz = k1_teraz();
    int najmniej = -1;
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++) {
        int ms = (int)((z[nr].zapisano - teraz) * 1000.0) + 1;
        if (z[nr].zapisano <= 0)
            continue;
        if (z[nr].zapisano <= teraz) {
            z[nr].zapisano = 0;
            uszkodz_pasek(nr);
        } else if (najmniej < 0 || ms < najmniej) {
            najmniej = ms;
        }
    }
    return najmniej;
}

void strefa_pliki_koniec(int nr)
{
    z[nr].do_zapisania = z[nr].panel = 0;
    z[nr].zapisano = z[nr].gest = 0;
}
