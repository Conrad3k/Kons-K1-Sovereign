/* K1 ekran — the trusted frame of a zone's window (0.10.0, ADR 0042 T6; ADR 0020 p. 3). A full title bar like every
 * K1 window — the zone's icon, "<title> · ● <session>" (one-off: "· zapomina"), minimise, maximise and close —
 * K1_STREFA_TYTUL px above the zone's picture, and a 3 px outline around both. 0.10.7 step 4 (ADR 0048,
 * D1: sketch A): the frame in the window's background with a hairline; 0.17.0 (ADR 0082): the session's colour only
 * in the dot before its name. Grabbing the bar moves the window. Everything here
 * lies OUTSIDE the zone's rectangle and is drawn before it: the zone only ever has its own rectangle, so it can neither
 * cover nor draw the frame (RYZYKA R26), and the pointer on the frame never reaches the zone. Without focus the
 * colour is mixed with the theme's background and the title is muted, as in K1 windows. 0.10.9 step 6 (D7, the owner's
 * choice: a chip): a zone that runs with its graphics broker (STREFY_GRAFIKA b from nadzorca — weaker isolation, so it
 * shows: ADR 0020 p. 3) has a small chip right after its session's name. 0.10.5 step 4 (D8): maximise
 * (a square) / restore (two squares); a maximized window has no outline (its bar right under the top bar, its picture
 * to the bottom bar); the grips of the edges: rozmiar.c. Part of ekran (ekran.h). */
#include <stdio.h>
#include <string.h>

#include "ekran.h"
#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_okno.h"
#include "k1_ramka.h"
#include "k1_rysuj.h"

#define OBWODKA 3   /* the outline */
#define PROMIEN 10  /* the frame's corners: the picture's corners (3 px in) stay inside them */
#define PRZYCISK 28 /* minimise / maximise / close */
#define ODSTEP 32   /* from one button to the next */
#define MARGINES 8  /* the close button from the right edge */

int okno_strefy(const struct pow *p)
{
    return p->uzyta && p->rodzaj == K1_POW_OKNO && s.kl[p->kl].rola == K1_ROLA_STREFA;
}

static const struct k1_strefa_opis *opis(const struct pow *p)
{
    return k1_strefa(s.kl[p->kl].apl);
}

/* The sessions as the user set them (nadzorca, 0.10.0 step 5): the names, which zones remember. Until nadzorca says,
 * the names of the rows. */
static char nazwy[K1_STREFY_MAKS + 1][K1_STREFA_NAZWA_MAKS + 1];
static int32_t pamietaja, z_karta;

void strefy_sesje(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_STREFY_STAN) {
        pamietaja = k->a;
        return;
    }
    if (k->typ == K1_KOM_STREFY_GRAFIKA) { /* 0.10.9 step 6: which zones run with their graphics broker */
        if (k->b != z_karta)
            uszkodz(0, 0, s.W, s.H);
        z_karta = k->b;
        return;
    }
    const int32_t p[5] = { k->a, k->b, k->c, k->d, k->e }; /* checked: k1_strefa_nazwa_dobra */
    memcpy(nazwy[k->obiekt], p, K1_STREFA_NAZWA_MAKS);
    nazwy[k->obiekt][K1_STREFA_NAZWA_MAKS] = '\0';
}

int strefa_pamieta(int nr)
{
    return nr >= 1 && nr <= K1_STREFY_MAKS && (pamietaja >> (nr - 1) & 1);
}

/* The title in three parts around the session's dot and the mark of fast graphics: "<title> · ", "<session>" and, for a
 * one-off zone, " · zapomina"; without a session the dot stands right after the title. 0.15.0 (the owner's decision): no
 * "osobna maszyna" — the frame, the zone's icon and its colour mark the window; the words stay in Ustawienia. */
const char *strefa_sesja(const struct pow *p)
{
    const struct k1_strefa_opis *z = opis(p);
    return k1_t_nazwa(nazwy[z->nr], z->sesja);
}

static void tekst(const struct pow *p, char *przed, size_t n1, char *sesja_t, size_t n2, char *po, size_t n3)
{
    const struct k1_strefa_opis *z = opis(p);
    const char *sesja = strefa_sesja(p);
    snprintf(przed, n1, sesja[0] ? "%s · " : "%s ", k1_t(z->tytul));
    snprintf(sesja_t, n2, "%s", sesja);
    int z_ = schowek_notka(p); /* 0.11.0 step 5 (D5: A): text pasted from another session */
    if (z_ != 0)
        snprintf(po, n3, T(" · Wklejono z: %s"), k1_t_nazwa(nazwy[z_], k1_strefa(z_)->sesja));
    else
        snprintf(po, n3, "%s", s.kl[p->kl].pamieta ? "" : sesja[0] ? T(" · zapomina") : T("zapomina"));
}

static int z_karta_strefa(const struct pow *p)
{
    int nr = opis(p)->nr;
    return nr >= 1 && nr <= K1_STREFY_MAKS && (z_karta >> (nr - 1) & 1);
}

/* The outline in screen px (0.21.0 step 6: the frame's sizes are interface px, at the screen's scale — skala.c). */
static int32_t obwodka(const struct pow *p)
{
    return p->maks ? 0 : na_ekran(OBWODKA);
}

struct prost strefa_obszar(const struct pow *p)
{
    int32_t o = obwodka(p), t = na_ekran(K1_STREFA_TYTUL);
    if (pelny_jest(p)) /* 0.11.0 step 1: full screen — the picture only, no K1 frame */
        return (struct prost){ p->x, p->y, p->w, p->h };
    struct prost r = { p->x - o, p->y - t - o, p->w + 2 * o, p->h + t + 2 * o };
    return r;
}

int32_t strefa_nad(void)
{
    return na_ekran(K1_STREFA_TYTUL) + na_ekran(OBWODKA);
}

/* The button `co` (STREFA_MINIMALIZUJ / _MAKSYMALIZUJ / _ZAMKNIJ) of window p, in screen coordinates — an element of
 * its own, whose origin is its corner (its icon lands on the same pixels wherever the frame is). */
static struct prost przycisk(const struct pow *p, int co)
{
    int32_t k = co == STREFA_MINIMALIZUJ ? 2 : co == STREFA_MAKSYMALIZUJ ? 1 : 0, bok = na_ekran(PRZYCISK);
    struct prost r = { p->x + p->w + obwodka(p) - na_ekran(MARGINES + PRZYCISK + k * ODSTEP),
                       p->y - na_ekran(K1_STREFA_TYTUL) + na_ekran((K1_STREFA_TYTUL - PRZYCISK) / 2), bok, bok };
    return r;
}

static int w(const struct prost *r, int32_t x, int32_t y)
{
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

static uint32_t mieszaj(uint32_t a, uint32_t b, unsigned t) /* a·(255−t) + b·t, 0xRRGGBB */
{
    uint32_t wy = 0;
    int k;
    for (k = 0; k < 24; k += 8)
        wy |= ((((a >> k) & 255) * (255 - t) + ((b >> k) & 255) * t) / 255) << k;
    return wy;
}

/* The session's colour (the dot); without focus mixed with the theme's background. */
static uint32_t kolor(const struct pow *p)
{
    const struct k1_motyw *m = k1_motyw(s.ust[K1_UST_MOTYW]);
    return (int)(p - s.p) == s.fokus ? opis(p)->kolor : mieszaj(opis(p)->kolor, m->tlo, 115);
}

/* What a part of the frame is drawn with (element_rysuj, skala.c). */
struct rysunek {
    const struct pow *p;
    struct k1_motyw m;
    int fokus, kolorowy, co;
    float w, h; /* the frame's size in interface px */
};

static void rysuj_przycisk(struct k1_obraz *o, int32_t x, int32_t y, const void *d)
{
    const struct rysunek *r = d;
    const struct pow *p = r->p;
    enum k1_ikona ik = r->co == STREFA_ZAMKNIJ ? K1_IK_ZAMKNIJ : r->co == STREFA_MINIMALIZUJ ? K1_IK_MINIMALIZUJ
                     : p->maks ? K1_IK_PRZYWROC : K1_IK_MAKSYMALIZUJ;
    if ((int)(p - s.p) == s.strefa_okno && s.strefa_przycisk == r->co)
        k1_zaokraglony(o, (float)x, (float)y, PRZYCISK, PRZYCISK, 8, k1_kolor(r->m.najechanie, 255));
    k1_ikona(o, ik, (float)x + 6, (float)y + 6, 16, k1_kolor(r->m.tekst2, 255));
}

/* 0.20.0 (ADR 0086): the colours of the bar — the colour of the app's top edge (strefy_kolor.c; without focus a little
 * towards the theme's background), and on it the text, icons and buttons of the light or the dark theme, whichever
 * reads better on it; before the first sample the theme's own. 1: the bar has the app's colour. */
static int barwy(const struct pow *p, int fokus, struct k1_motyw *mk)
{
    const struct k1_motyw *motyw = k1_motyw(s.ust[K1_UST_MOTYW]);
    uint32_t pasek;
    *mk = *motyw;
    if (!strefy_kolor((int)(p - s.p), &pasek))
        return 0;
    if (!fokus)
        pasek = mieszaj(pasek, motyw->tlo, 60);
    *mk = *k1_motyw(!k1_ramka_jasna(pasek));
    mk->tlo = pasek;
    mk->najechanie = mieszaj(pasek, mk->tekst, 28);
    return 1;
}

/* The title "<title> · ● <session>[ ▣][ 🔈][ · zapomina]" from tx on the baseline ty, before `kon`. */
static void rysuj_tytul(struct k1_obraz *o, const struct rysunek *r, int32_t x0, int32_t y0, int32_t tx, int32_t ty,
                        int32_t kon)
{
    const struct pow *p = r->p;
    const struct k1_motyw *m = &r->m;
    uint32_t k = kolor(p), napis = k1_kolor(r->fokus ? m->tekst : m->tekst3, 255);
    char przed[64], sesja[K1_STREFA_NAZWA_MAKS + 1], po[K1_STREFA_NAZWA_MAKS + 32];
    tekst(p, przed, sizeof przed, sesja, sizeof sesja, po, sizeof po);
    tx += k1_tekst(o, K1_CZ_TEKST_MOCNA, tx, ty, przed, napis, kon - tx);
    if (tx + 16 >= kon)
        return;
    if (r->kolorowy) /* the ring: the dot stays visible on a bar of the session's own colour */
        k1_kolo(o, (float)tx + 5, (float)ty - 5, 6.5f, k1_kolor(m->tekst, 140));
    k1_kolo(o, (float)tx + 5, (float)ty - 5, 5, k1_kolor(k, 255));
    tx += 16;
    tx += k1_tekst(o, K1_CZ_TEKST_MOCNA, tx, ty, sesja, napis, kon - tx);
    if (z_karta_strefa(p) && tx + 22 < kon) { /* the mark of fast graphics (D7) */
        k1_ikona(o, K1_IK_KARTA, (float)tx + 5, (float)ty - 13, 16, k1_kolor(r->fokus ? m->tekst2 : m->tekst3, 255));
        tx += 22;
    }
    tx = strefa_glosnik_rysuj(o, p, x0, y0, tx, ty, kon, m, r->fokus); /* 0.12.0 step 3 (D6: A): it plays; 0.13.5: hears */
    if (tx < kon)
        k1_tekst(o, K1_CZ_TEKST_MOCNA, tx, ty, po, napis, kon - tx);
}

/* The frame but its buttons, its corner at (x, y) of o. */
static void rysuj_ramke(struct k1_obraz *o, int32_t x, int32_t y, const void *d)
{
    const struct rysunek *r = d;
    const struct pow *p = r->p;
    int32_t ob = p->maks ? 0 : OBWODKA, tx = x + ob + 36,
            szer = na_interfejs(p->w) - 36 - 3 * ODSTEP - MARGINES - 8, lewa = strefa_pliki_lewa(p) - ob - 36;
    float promien = p->maks ? 0 : PROMIEN;
    szer = szer > lewa ? lewa : szer; /* 0.28.5: the title ends before the button "Pliki" */
    k1_zaokraglony(o, (float)x, (float)y, r->w, r->h, promien, k1_kolor(r->m.tlo, 255));
    if (!p->maks)
        k1_obrys(o, (float)x, (float)y, r->w, r->h, promien, 1.0f, k1_kolor(r->m.tekst, 26));
    k1_ikona(o, (enum k1_ikona)opis(p)->ikona, (float)(x + ob + 10), (float)(y + ob) + (K1_STREFA_TYTUL - 18) / 2.0f, 18,
             k1_kolor(r->fokus ? r->m.tekst2 : r->m.tekst3, 255));
    rysuj_tytul(o, r, x, y, tx, y + ob + K1_STREFA_TYTUL / 2 + 5, tx + szer);
}

/* 0.10.7 step 4 (ADR 0048, the owner's D1: sketch A): the frame of a K1 window — the theme's background, a hairline,
 * the title in the colours of text — and the session's colour in one place: a 10 px dot before the session's name
 * (0.17.0, ADR 0082: no coloured line under the bar any more — the bar looks exactly like a K1 window's). The outline
 * keeps its 3 px, in the window's background (the edges' grips and the sizes the VMM counts on stay as they were).
 * 0.20.0 (ADR 0086): the background in the colour of the app (barwy), the dot with a thin ring in the text's colour.
 * 0.21.0 step 6: in interface px at the screen's scale, in four strips around the picture (under it nothing shows). */
void strefa_ramka(const struct pow *p, const struct prost *r)
{
    static const int przyciski[] = { STREFA_MINIMALIZUJ, STREFA_MAKSYMALIZUJ, STREFA_ZAMKNIJ };
    struct prost f = strefa_obszar(p), b;
    struct rysunek d = { .p = p, .fokus = (int)(p - s.p) == s.fokus };
    float skala = (float)s.ust[K1_UST_SKALA_EKRANU] / 100.0f;
    size_t i;
    if (pelny_jest(p)) /* 0.11.0 step 1: full screen — K1's pill and bar instead (pelny.c) */
        return;
    d.kolorowy = barwy(p, d.fokus, &d.m);
    d.w = (float)f.w / skala;
    d.h = (float)f.h / skala;
    element_pasy(r, f, (struct prost){ p->x, p->y, p->w, p->h }, f.x, f.y, rysuj_ramke, &d);
    for (i = 0; i < sizeof przyciski / sizeof przyciski[0]; i++) {
        d.co = przyciski[i];
        b = przycisk(p, d.co);
        element_rysuj(r, b, b.x, b.y, rysuj_przycisk, &d);
    }
    strefa_pliki_rysuj(p, r, &d.m); /* 0.28.5 (ADR 0104): "Pliki" in the middle */
}

int strefa_trafienie(const struct pow *p, int32_t x, int32_t y)
{
    static const int przyciski[] = { STREFA_ZAMKNIJ, STREFA_MAKSYMALIZUJ, STREFA_MINIMALIZUJ };
    struct prost f = strefa_obszar(p), tresc = { p->x, p->y, p->w, p->h }, b;
    int kraw = pelny_jest(p) ? 0 : rozmiar_brzeg(p, x, y); /* 0.10.5 step 4: a grip — also 3 px outside the frame */
    if (pelny_jest(p))
        return 0;
    if (kraw != 0)
        return STREFA_BRZEG | kraw;
    if (!w(&f, x, y) || w(&tresc, x, y))
        return 0;
    if ((kraw = strefa_glosnik_pod((int)(p - s.p), x, y)) != 0) /* the speaker or (0.13.5) the microphone */
        return kraw;
    for (size_t i = 0; i < sizeof przyciski / sizeof przyciski[0]; i++) {
        b = przycisk(p, przyciski[i]);
        if (w(&b, x, y))
            return przyciski[i];
    }
    if (strefa_pliki_pod(p, x, y))
        return STREFA_PLIKI;
    return y < p->y ? STREFA_TYTUL : STREFA_RAMKA;
}

/* The title bar of window i must be drawn again (a button lit or dimmed). */
static void uszkodz_pasek(int i)
{
    if (i >= 0 && s.p[i].uzyta) {
        struct prost f = strefa_obszar(&s.p[i]);
        uszkodz(f.x, f.y, f.w, strefa_nad());
    }
}

/* The pointer is over part `co` (STREFA_*, 0: none) of the frame of window i (-1: of none): a button lights up. The
 * first time the pointer comes to a window's bar, its buttons' places go to the log (the tests click by it). */
void strefa_najechanie(int i, int co)
{
    int przyc = co == STREFA_MINIMALIZUJ || co == STREFA_ZAMKNIJ || co == STREFA_MAKSYMALIZUJ || co == STREFA_GLOSNIK ||
                        co == STREFA_MIKROFON || co == STREFA_PLIKI
                    ? co : 0,
        stary = s.strefa_okno;
    s.ksztalt = (co & STREFA_BRZEG) ? rozmiar_ksztalt(co & ~STREFA_BRZEG) : K1_KURSOR_STRZALKA;
    if (i == stary && przyc == s.strefa_przycisk)
        return;
    if (i >= 0 && i != stary) {
        struct prost mi = przycisk(&s.p[i], STREFA_MINIMALIZUJ), ma = przycisk(&s.p[i], STREFA_MAKSYMALIZUJ),
                     za = przycisk(&s.p[i], STREFA_ZAMKNIJ);
        k1_log(TAG, "strefa: pasek okna %u (minimalizuj %d,%d, maksymalizuj %d,%d, zamknij %d,%d)", s.p[i].okno,
               (int)(mi.x + mi.w / 2), (int)(mi.y + mi.h / 2), (int)(ma.x + ma.w / 2), (int)(ma.y + ma.h / 2),
               (int)(za.x + za.w / 2), (int)(za.y + za.h / 2));
    }
    s.strefa_okno = i;
    s.strefa_przycisk = przyc;
    uszkodz_pasek(stary);
    uszkodz_pasek(i);
}

/* A press on the frame of window i (STREFA_*): K1's own buttons and moving the window. */
void strefa_wcisniecie(int i, int co)
{
    struct pow *p = &s.p[i];
    if (co & STREFA_BRZEG) {
        rozmiar_start(i, co & ~STREFA_BRZEG); /* 0.10.5 step 4: rozmiar.c */
    } else if (co == STREFA_MINIMALIZUJ) {
        minimalizuj(i);
    } else if (co == STREFA_ZAMKNIJ) {
        zamknij_okno(i);
    } else if (co == STREFA_MAKSYMALIZUJ) {
        rozmiar_przelacz(i);
    } else if (co == STREFA_GLOSNIK || co == STREFA_MIKROFON) {
        strefa_glosnik_klik(i, co); /* 0.12.0 step 3; 0.13.5 step 2: the microphone */
    } else if (co == STREFA_PLIKI) {
        strefa_pliki_klik(i); /* 0.28.5 */
    } else if (co == STREFA_TYTUL && !rozmiar_tytul(i) && !p->maks) { /* a maximized window does not move */
        s.ciagniete = i;
        s.ciag_dx = s.x - p->x;
        s.ciag_dy = s.y - p->y;
        s.ciag_klatki = s.klatki;
        s.ciag_cpu = czas_procesora();
    }
}
