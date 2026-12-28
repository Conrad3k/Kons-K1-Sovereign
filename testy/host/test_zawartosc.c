/* Host test for src/strefa/kompozytor/zawartosc.c (0.20.15 #28, 0.20.17 #32): a replaced buffer of the card nothing
 * read goes back at once; one the scene read goes back after the next flip; one that was the display goes back only
 * once K1 says its screen shows a newer one ("pokazany", zawartosc_k1_pokazuje) — or after the time limit; a buffer
 * the client destroyed gets no release; the surface's end gives every pool reference back. */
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

static uint32_t zegar_ms;

uint32_t teraz_ms(void)
{
    return zegar_ms;
}

void kloguj(const char *fmt, ...)
{
    (void)fmt;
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
    b->zasob = 100 + id; /* its resource of virtio-gpu */
    o->id = id;
    o->typ = IF_BUFFER;
    o->klient = k;
    o->dane = b;
    *out = o;
}

static int zwolniony(const struct obiekt *o)
{
    for (unsigned i = 0; i < n_zwolnionych; i++)
        if (zwolnione[i] == o)
            return 1;
    return 0;
}

/* 11 (0.32.8). What the session draws with: its program's windows, of the card and of memory — not a cursor, and not the
 * browser of the application's links, which draws with the processor on purpose. */
static void pomiar_okien(struct klient *k, struct powierzchnia *p, struct obiekt **bo)
{
    struct bufor *b = bo[1]->dane;
    unsigned char *pamiec = calloc(480, 640 * 4);
    b->uchwyt = b->pula->uchwyt = 0; /* bo[1]: of memory, bo[0]: of the card */
    b->pula->mapa = pamiec;
    b->pula->rozmiar = 480 * 640 * 4;
    pomiar_bufory_karty = pomiar_bufory_pamieci = 0;
    EXPECT(zawartosc_pokaz(p, bo[0], 0, 0, 640, 480) == 1 && zawartosc_pokaz(p, bo[1], 0, 0, 640, 480) == 0);
    EXPECT(pomiar_bufory_karty == 1 && pomiar_bufory_pamieci == 1);
    k->poza_pomiarem = 1;
    EXPECT(zawartosc_pokaz(p, bo[0], 0, 0, 640, 480) == 1 && zawartosc_pokaz(p, bo[1], 0, 0, 640, 480) == 0);
    EXPECT(pomiar_bufory_karty == 1 && pomiar_bufory_pamieci == 1);
    k->poza_pomiarem = 0;
    p->rola = ROLA_KURSOR;
    EXPECT(zawartosc_pokaz(p, bo[1], 0, 0, 640, 480) == 0);
    EXPECT(pomiar_bufory_karty == 1 && pomiar_bufory_pamieci == 1);
    zawartosc_pusc(p, 1);
    free(p->piksele);
    free(pamiec);
}

int main(void)
{
    struct klient *k = calloc(1, sizeof *k);
    struct powierzchnia p = { 0 };
    struct pula pul[8];
    struct bufor buf[8];
    struct obiekt *bo[8];

    EXPECT(k != NULL);
    klienci[0] = k;
    k->obiekty[1] = (struct obiekt){ .id = 1, .typ = IF_SURFACE, .klient = k, .dane = &p };
    p.o = &k->obiekty[1];
    for (unsigned i = 0; i < 8; i++)
        przygotuj_bufor(k, 10 + i, &pul[i], &buf[i], &bo[i]);

    /* 1. First commit: held, nothing read it yet, nothing released, no wait. */
    EXPECT(zawartosc_pokaz(&p, bo[0], 0, 0, 640, 480) == 1);
    EXPECT(p.trzymany == bo[0] && p.pokazany == ZAW_NIE && p.n_czeka == 0);
    EXPECT(n_zwolnionych == 0 && pul[0].odwolania == 2);
    EXPECT(zawartosc_czekaj() == -1);

    /* 2. Replaced before anything read it: back at once. */
    EXPECT(zawartosc_pokaz(&p, bo[1], 0, 0, 640, 480) == 1);
    EXPECT(n_zwolnionych == 1 && zwolnione[0] == bo[0] && pul[0].odwolania == 1);
    EXPECT(p.trzymany == bo[1] && p.n_czeka == 0);

    /* 3. bo[1] read by the scene, replaced: waits for the next flip, not for K1. */
    zawartosc_pokazany(&p, ZAW_SCENA);
    EXPECT(zawartosc_pokaz(&p, bo[2], 0, 0, 640, 480) == 1);
    EXPECT(p.n_czeka == 1 && p.czeka[0].bo == bo[1] && p.czeka[0].gdzie == ZAW_SCENA && !zwolniony(bo[1]));
    EXPECT(zawartosc_czekaj() == -1);
    zawartosc_k1_pokazuje(0); /* K1 shows something else: a scene buffer does not care */
    EXPECT(!zwolniony(bo[1]));
    zawartosc_po_flipie();
    EXPECT(zwolniony(bo[1]) && pul[1].odwolania == 1 && p.n_czeka == 0);

    /* 4. bo[2] the display, replaced by bo[3] (display too), by bo[4]: the flip does not give them back. */
    zawartosc_pokazany(&p, ZAW_SCENA);
    zawartosc_pokazany(&p, ZAW_EKRAN); /* the higher one wins */
    EXPECT(p.pokazany == ZAW_EKRAN);
    EXPECT(zawartosc_pokaz(&p, bo[3], 0, 0, 640, 480) == 1);
    zawartosc_pokazany(&p, ZAW_EKRAN);
    EXPECT(zawartosc_pokaz(&p, bo[4], 0, 0, 640, 480) == 1);
    zawartosc_pokazany(&p, ZAW_EKRAN);
    EXPECT(p.n_czeka == 2 && p.czeka[0].bo == bo[2] && p.czeka[1].bo == bo[3]);
    EXPECT(p.czeka[0].zasob == 112 && p.czeka[1].zasob == 113);
    zawartosc_po_flipie();
    EXPECT(!zwolniony(bo[2]) && !zwolniony(bo[3]));
    EXPECT(zawartosc_czekaj() == 1000);

    /* 5. K1 shows bo[2]: nothing older — nothing goes back; K1 shows bo[3]: bo[2] goes, bo[3] stays. */
    zawartosc_k1_pokazuje(112);
    EXPECT(p.n_czeka == 2 && !zwolniony(bo[2]));
    zawartosc_k1_pokazuje(113);
    EXPECT(zwolniony(bo[2]) && !zwolniony(bo[3]) && p.n_czeka == 1 && p.czeka[0].bo == bo[3]);
    EXPECT(pul[2].odwolania == 1);

    /* 6. K1 shows the held one (bo[4]): every replaced display buffer goes back. */
    zawartosc_k1_pokazuje(114);
    EXPECT(zwolniony(bo[3]) && p.n_czeka == 0 && p.trzymany == bo[4] && !zwolniony(bo[4]));

    /* 7. Not confirmed: back after the time limit (and the wait says how long). */
    EXPECT(zawartosc_pokaz(&p, bo[5], 0, 0, 640, 480) == 1); /* bo[4] waits */
    zawartosc_pokazany(&p, ZAW_EKRAN);
    zegar_ms += 400;
    EXPECT(zawartosc_czekaj() == 600);
    zawartosc_czas();
    EXPECT(!zwolniony(bo[4]));
    zegar_ms += 600;
    EXPECT(zawartosc_czekaj() == 0);
    zawartosc_czas();
    EXPECT(zwolniony(bo[4]) && p.n_czeka == 0 && zawartosc_czekaj() == -1);

    /* 8. The client destroys a waiting buffer: no release for it, its pool reference still goes back. */
    EXPECT(zawartosc_pokaz(&p, bo[6], 0, 0, 640, 480) == 1); /* bo[5] (display) waits */
    zawartosc_pokazany(&p, ZAW_EKRAN);
    zawartosc_bufor_znika(bo[5]);
    unsigned przed = n_zwolnionych;
    zawartosc_k1_pokazuje(0); /* K1 shows its own pixels */
    EXPECT(n_zwolnionych == przed && pul[5].odwolania == 1 && p.n_czeka == 0);

    /* 9. A full list: the oldest goes back first. */
    for (unsigned i = 0; i < CZEKAJACE + 1; i++) {
        EXPECT(zawartosc_pokaz(&p, bo[i % 2 ? 7 : 6], 0, 0, 640, 480) == 1);
        zawartosc_pokazany(&p, ZAW_EKRAN);
    }
    EXPECT(p.n_czeka == CZEKAJACE);

    /* 10. Surface teardown releases what remains and restores every pool refcount. */
    zawartosc_pusc(&p, 1);
    for (unsigned i = 0; i < 8; i++)
        EXPECT(pul[i].odwolania == 1);
    EXPECT(p.trzymany == NULL && p.n_czeka == 0 && p.pokazany == ZAW_NIE);

    pomiar_okien(k, &p, bo);
    klienci[0] = NULL;
    free(k);
    return K1_TEST_KONIEC("test_zawartosc");
}
