/* K1 ekran — a zone window's title bar in the colour of the app (0.20.0, ADR 0086; ekran.h). The bar takes the colour
 * of the top edge of the zone's picture: 64 pixels of rows 0 and 2, read from what ekran holds anyway (the window's
 * own pixels or its buffer of the card), the colour most of them show (k1_ramka_kolor — a logo or a button at the edge
 * does not colour it). Sparingly: a sample at most every PROBKA_S and only after a new frame of that window; nothing is
 * counted in the zone or its VMM, no message. A new colour does not jump: the bar goes over to it in PRZEJSCIE_S (an
 * eased curve), redrawn alone each frame meanwhile; a change under K1_RAMKA_PROG does not move it. The frame stays K1's:
 * the zone gives one background colour, everything that marks the window is drawn by strefy.c in contrasting colours. */
#include <string.h>

#include "ekran.h"
#include "k1_log.h"
#include "k1_okno.h"
#include "k1_ramka.h"
#include "odczyt.h"

#define PROBKA_S 0.25     /* at most this often a sample of one window */
#define PRZEJSCIE_S 0.20  /* the way from one colour to the next */
#define KLATKA_MS 16      /* while a bar changes colour: a frame this often */

static struct {
    uint32_t okno;        /* the window these are of (another one in the place: everything anew) */
    int jest;             /* a colour was sampled */
    int nowa;             /* a frame came since the last sample */
    uint32_t od, cel;     /* the transition: from, to (0xRRGGBB) */
    double t0, probka_t;  /* when the transition started; when the last sample was taken */
} k[MAKS_POW];

static unsigned long probki; /* for the log at the first one */

void strefy_kolor_klatka(int i)
{
    if (i < 0 || i >= MAKS_POW)
        return;
    if (k[i].okno != s.p[i].okno)
        memset(&k[i], 0, sizeof k[i]), k[i].okno = s.p[i].okno;
    k[i].nowa = 1;
}

/* The pixels of the top edge (rows 0 and 2, 32 of each, spread evenly) into px; how many there are (0: no picture). */
static unsigned probka(int i, uint32_t *px)
{
    const struct pow *p = &s.p[i];
    const struct bufor_strefy *b = strefa_bufor(i);
    const uint8_t *obraz;
    int32_t w, h, krok;
    unsigned n = 0;
    int strumien = 0;
    if (b != NULL && b->mapa != NULL) {
        obraz = b->mapa + b->przes, w = b->w < p->w ? b->w : p->w, h = b->h, krok = b->krok;
        strumien = s.karta->odczyt == K1_ODCZYT_PLOT;
    } else if (b == NULL && p->polowa >= 0 && p->mem != NULL) {
        obraz = (const uint8_t *)(p->mem + (size_t)p->polowa * (size_t)p->w * (size_t)p->h);
        w = p->w, h = p->h, krok = p->w * 4;
    } else {
        return 0;
    }
    if (w < 1 || h < 1)
        return 0;
    for (int32_t y = 0; y <= 2 && y < h; y += 2) {
        const uint32_t *wiersz = (const uint32_t *)(const void *)(obraz + (size_t)y * (size_t)krok);
        if (strumien)
            wiersz = odczyt_strumieniem(wiersz, w);
        for (int32_t j = 0; j < K1_RAMKA_PROBKI / 2; j++) {
            int32_t x = (int32_t)(((int64_t)(2 * j + 1) * w) / K1_RAMKA_PROBKI);
            px[n++] = wiersz[x];
        }
    }
    return n;
}

static int pasek_widac(const struct pow *p)
{
    return okno_strefy(p) && p->widoczna && !p->zmin && !pelny_jest(p);
}

/* The frame around the picture — the bar and the outline on the other three sides — never the picture itself. */
static void uszkodz_pasek(const struct pow *p)
{
    struct prost f = strefa_obszar(p);
    int32_t lewa = p->x - f.x, prawa = f.x + f.w - (p->x + p->w), dol = f.y + f.h - (p->y + p->h);
    uszkodz(f.x, f.y, f.w, p->y - f.y);
    if (lewa > 0)
        uszkodz(f.x, p->y, lewa, p->h);
    if (prawa > 0)
        uszkodz(p->x + p->w, p->y, prawa, p->h);
    if (dol > 0)
        uszkodz(f.x, p->y + p->h, f.w, dol);
}

int strefy_kolor(int i, uint32_t *kolor)
{
    double t;
    if (i < 0 || i >= MAKS_POW || !k[i].jest || k[i].okno != s.p[i].okno)
        return 0;
    t = (k1_teraz() - k[i].t0) / PRZEJSCIE_S;
    *kolor = k1_ramka_przejscie(k[i].od, k[i].cel, t >= 1.0 ? 1000u : t <= 0.0 ? 0u : (unsigned)(t * 1000.0));
    return 1;
}

/* One window: a sample when one is due, the bar redrawn while its colour moves; how soon it needs us again (-1: not). */
static int krok_okna(int i, double teraz)
{
    const struct pow *p = &s.p[i];
    uint32_t px[K1_RAMKA_PROBKI], kolor;
    unsigned n;
    if (!pasek_widac(p) || k[i].okno != p->okno)
        return -1;
    if (k[i].jest && teraz - k[i].t0 < PRZEJSCIE_S + 0.05) { /* the transition: the bar each frame (and its end) */
        uszkodz_pasek(p);
        return KLATKA_MS;
    }
    if (!k[i].nowa)
        return -1;
    if (teraz - k[i].probka_t < PROBKA_S)
        return (int)((PROBKA_S - (teraz - k[i].probka_t)) * 1000.0) + 1;
    k[i].nowa = 0, k[i].probka_t = teraz;
    n = probka(i, px);
    if (n == 0)
        return -1;
    kolor = k1_ramka_kolor(px, n);
    if (!k[i].jest) { /* the first colour: from the theme's window colour, with the same transition */
        k[i].od = k1_motyw(s.ust[K1_UST_MOTYW])->tlo, k[i].cel = kolor, k[i].t0 = teraz, k[i].jest = 1;
        if (probki++ == 0)
            k1_log(TAG, "okno %u: pasek tytułu w kolorze aplikacji", p->okno);
    } else if (k1_ramka_rozne(kolor, k[i].cel)) {
        strefy_kolor(i, &k[i].od); /* from where it is now, also in the middle of a transition */
        k[i].cel = kolor, k[i].t0 = teraz;
    } else {
        return -1;
    }
    uszkodz_pasek(p);
    return KLATKA_MS;
}

int strefy_kolor_czas_ms(void)
{
    double teraz = k1_teraz();
    int najmniej = -1;
    for (int i = 0; i < MAKS_POW; i++) {
        int ms = s.p[i].uzyta ? krok_okna(i, teraz) : -1;
        if (ms >= 0 && (najmniej < 0 || ms < najmniej))
            najmniej = ms;
    }
    return najmniej;
}
