/* Host test for src/strefa/kompozytor/zawartosc.c (0.20.15, #28): held card buffers shift only after presentation,
 * unpresented overwrites release immediately without evicting scanout history, and displaced oldest buffers wait
 * until zawartosc_po_flipie() so ekran's overlay plane is never overwritten mid-scanout. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_test_host.h"
#include "kompozytor.h"

struct klient *klienci[KLIENCI_MAKS];
struct k1_pomiar pomiar_czekanie, pomiar_kopia, pomiar_scena, pomiar_pokaz;
unsigned long pomiar_klatki, pomiar_bufory_karty, pomiar_bufory_pamieci, pomiar_bezposrednie;

static struct obiekt *zwolnione[32];
static unsigned n_zwolnionych;
static unsigned pula_pusc_n;

void zdarzenie(struct obiekt *o, uint16_t opkod, const char *syg, ...)
{
    (void)opkod, (void)syg;
    if (n_zwolnionych < sizeof zwolnione / sizeof zwolnione[0])
        zwolnione[n_zwolnionych++] = o;
}

void pula_pusc(struct pula *p)
{
    p->odwolania--;
    pula_pusc_n++;
}

int dmabuf_mapuj(struct pula *p)
{
    (void)p;
    return -1;
}

void dmabuf_czekaj(uint32_t uchwyt)
{
    (void)uchwyt;
}

void scena_zmiana_powierzchni(const struct powierzchnia *p)
{
    (void)p;
}

int scena_pozycja(const struct powierzchnia *p, int32_t *x, int32_t *y)
{
    (void)p;
    *x = 0;
    *y = 0;
    return 1;
}

void scena_zmiana(int32_t x, int32_t y, int32_t w, int32_t h)
{
    (void)x, (void)y, (void)w, (void)h;
}

static void przygotuj_bufor(struct klient *k, unsigned id, struct pula *pula, struct bufor *b, struct obiekt **out)
{
    struct obiekt *o = &k->obiekty[id];
    memset(o, 0, sizeof *o);
    memset(pula, 0, sizeof *pula);
    memset(b, 0, sizeof *b);
    pula->odwolania = 1;
    pula->uchwyt = id;
    b->pula = pula;
    b->szer = 640;
    b->wys = 480;
    b->krok = 640 * 4;
    b->format = 1;
    b->o = o;
    b->uchwyt = id;
    b->dmabuf = -1;
    o->id = id;
    o->typ = IF_BUFFER;
    o->klient = k;
    o->dane = b;
    *out = o;
}

int main(void)
{
    struct klient *k = calloc(1, sizeof *k);
    struct powierzchnia p = { 0 };
    struct pula pul[6];
    struct bufor buf[6];
    struct obiekt *bo[6];

    EXPECT(k != NULL);
    klienci[0] = k;
    k->obiekty[1] = (struct obiekt){ .id = 1, .typ = IF_SURFACE, .klient = k, .dane = &p };
    p.o = &k->obiekty[1];
    for (unsigned i = 0; i < 6; i++)
        przygotuj_bufor(k, 10 + i, &pul[i], &buf[i], &bo[i]);

    /* 1. First commit: held in trzymany, not yet presented, nothing released. */
    EXPECT(zawartosc_pokaz(&p, bo[0], 0, 0, 640, 480) == 1);
    EXPECT(p.trzymany == bo[0]);
    EXPECT(p.pokazany == 0);
    EXPECT(p.poprzedni[0] == NULL && p.poprzedni[1] == NULL && p.do_zwolnienia == NULL);
    EXPECT(n_zwolnionych == 0);
    EXPECT(pul[0].odwolania == 2);

    /* 2. Overwrite before presentation: bo[0] released immediately, scanout history stays empty. */
    EXPECT(zawartosc_pokaz(&p, bo[1], 0, 0, 640, 480) == 1);
    EXPECT(n_zwolnionych == 1 && zwolnione[0] == bo[0]);
    EXPECT(pul[0].odwolania == 1);
    EXPECT(p.trzymany == bo[1] && p.pokazany == 0);
    EXPECT(p.poprzedni[0] == NULL && p.poprzedni[1] == NULL && p.do_zwolnienia == NULL);

    /* 3. Present bo[1], commit bo[2] -> bo[1] moves to poprzedni[0], nothing released. */
    zawartosc_pokazany(&p);
    EXPECT(p.pokazany == 1);
    EXPECT(zawartosc_pokaz(&p, bo[2], 0, 0, 640, 480) == 1);
    EXPECT(n_zwolnionych == 1);
    EXPECT(p.trzymany == bo[2] && p.poprzedni[0] == bo[1] && p.poprzedni[1] == NULL && p.do_zwolnienia == NULL);

    /* 4. Present bo[2], commit bo[3] -> bo[2] -> poprzedni[0], bo[1] -> poprzedni[1], nothing released. */
    zawartosc_pokazany(&p);
    EXPECT(zawartosc_pokaz(&p, bo[3], 0, 0, 640, 480) == 1);
    EXPECT(n_zwolnionych == 1);
    EXPECT(p.trzymany == bo[3] && p.poprzedni[0] == bo[2] && p.poprzedni[1] == bo[1] && p.do_zwolnienia == NULL);

    /* 5. Present bo[3], commit bo[4] -> bo[1] displaced to do_zwolnienia (still NOT released before flip). */
    zawartosc_pokazany(&p);
    EXPECT(zawartosc_pokaz(&p, bo[4], 0, 0, 640, 480) == 1);
    EXPECT(n_zwolnionych == 1);
    EXPECT(p.trzymany == bo[4] && p.poprzedni[0] == bo[3] && p.poprzedni[1] == bo[2] && p.do_zwolnienia == bo[1]);
    EXPECT(pul[1].odwolania == 2);

    /* 6. Unpresented burst commit bo[5] while bo[4] was not shown -> bo[4] released, scanout history untouched. */
    EXPECT(zawartosc_pokaz(&p, bo[5], 0, 0, 640, 480) == 1);
    EXPECT(n_zwolnionych == 2 && zwolnione[1] == bo[4]);
    EXPECT(pul[4].odwolania == 1);
    EXPECT(p.trzymany == bo[5] && p.poprzedni[0] == bo[3] && p.poprzedni[1] == bo[2] && p.do_zwolnienia == bo[1]);

    /* 7. Flip completes -> bo[1] released and its pool ref dropped; bo[5], bo[3], bo[2] remain held. */
    zawartosc_po_flipie();
    EXPECT(n_zwolnionych == 3 && zwolnione[2] == bo[1]);
    EXPECT(pul[1].odwolania == 1);
    EXPECT(p.do_zwolnienia == NULL && p.pula_do_zwolnienia == NULL);
    EXPECT(p.trzymany == bo[5] && p.poprzedni[0] == bo[3] && p.poprzedni[1] == bo[2]);

    /* 8. Client destroys wl_buffer waiting in do_zwolnienia: no release event sent, pool ref still dropped at flip. */
    zawartosc_pokazany(&p);
    EXPECT(zawartosc_pokaz(&p, bo[0], 0, 0, 640, 480) == 1);
    EXPECT(p.do_zwolnienia == bo[2] && p.pula_do_zwolnienia == &pul[2]);
    zawartosc_bufor_znika(bo[2]);
    EXPECT(p.do_zwolnienia == NULL && p.pula_do_zwolnienia == &pul[2]);
    EXPECT(pul[2].odwolania == 2);
    zawartosc_po_flipie();
    EXPECT(n_zwolnionych == 3); /* destroyed object must not receive wl_buffer.release */
    EXPECT(pul[2].odwolania == 1 && p.pula_do_zwolnienia == NULL);

    /* 9. Surface teardown releases remaining held buffers and restores every pool refcount. */
    zawartosc_pusc(&p, 1);
    EXPECT(n_zwolnionych == 6);
    for (unsigned i = 0; i < 6; i++)
        EXPECT(pul[i].odwolania == 1);
    EXPECT(p.trzymany == NULL && p.poprzedni[0] == NULL && p.poprzedni[1] == NULL && p.do_zwolnienia == NULL);
    EXPECT(p.pokazany == 0);

    klienci[0] = NULL;
    free(k);
    return K1_TEST_KONIEC("test_zawartosc");
}
