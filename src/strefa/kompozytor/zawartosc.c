/* K1 kompozytor — the picture of a surface (kompozytor.h): what a committed buffer becomes. A wl_shm buffer is copied
 * at once into the surface's own pixels (only its damage when the size is the same) and released, so the scene never
 * reads the client's memory later; a pool the client shrinks under us (SIGBUS) ends that client.
 * A buffer of the card (0.10.11 step 1, plan P1, T2) is not copied: the scene reads it where it is (the mapping of
 * dmabuf.c, the card's memory the VMM gives the guest) and it is released only when another buffer replaces it — as
 * every compositor does; Mesa draws the next frames into its other buffers meanwhile. One copy of every frame less.
 * Its memory cannot shrink under us (a virtio-gpu buffer has a fixed size, our mapping holds it); a client that draws
 * into it before its release only spoils its own picture. */
#include <setjmp.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kompozytor.h"

static sigjmp_buf skok;
static volatile sig_atomic_t kopiuje;

static void sigbus(int s)
{
    (void)s;
    if (kopiuje)
        siglongjmp(skok, 1);
    _exit(1);
}

static void nasluch_sigbus(void)
{
    static int jest;
    struct sigaction a;
    if (jest)
        return;
    memset(&a, 0, sizeof a);
    a.sa_handler = sigbus;
    sigaction(SIGBUS, &a, NULL);
    jest = 1;
}

/* Rows from the client's pool into our copy; -1 when the pool went away under us (SIGBUS). */
static int wiersze(uint32_t *d, size_t d_krok, const uint8_t *z, size_t z_krok, size_t bajty, size_t n)
{
    size_t y;
    nasluch_sigbus();
    if (sigsetjmp(skok, 1) != 0) {
        kopiuje = 0;
        return -1;
    }
    kopiuje = 1;
    for (y = 0; y < n; y++)
        memcpy(d + y * d_krok, z + y * z_krok, bajty);
    kopiuje = 0;
    return 0;
}

/* Copies the buffer's pixels (the damage only, unless the size changed); 0, or -1 (the pool went away: SIGBUS). */
static int kopiuj(struct powierzchnia *p, const struct bufor *b, int32_t ux0, int32_t uy0, int32_t ux1, int32_t uy1)
{
    if (b->pula->mapa == NULL && dmabuf_mapuj(b->pula) != 0) /* 0.20.0 (O2): a buffer of the card, first read — */
        return 0;                                               /* not mapped: this frame shows nothing new */
    int32_t x0 = 0, y0 = 0, x1 = b->szer, y1 = b->wys;
    if (p->piksele == NULL || p->szer != b->szer || p->wys != b->wys) {
        uint32_t *n = malloc((size_t)b->szer * (size_t)b->wys * 4u);
        if (n == NULL)
            return -1;
        free(p->piksele);
        p->piksele = n;
        scena_zmiana_powierzchni(p); /* the old size */
        p->szer = b->szer;
        p->wys = b->wys;
        p->obraz = n;
        p->krok = b->szer;
    } else if (ux1 > ux0) {
        x0 = ux0 < b->szer ? ux0 : b->szer;
        y0 = uy0 < b->wys ? uy0 : b->wys;
        x1 = ux1 < b->szer ? ux1 : b->szer;
        y1 = uy1 < b->wys ? uy1 : b->wys;
    } else {
        return 0;
    }
    if (wiersze(p->piksele + (size_t)y0 * (size_t)p->szer + (size_t)x0, (size_t)p->szer,
                b->pula->mapa + (size_t)b->przes + (size_t)y0 * (size_t)b->krok + (size_t)x0 * 4u, (size_t)b->krok,
                (size_t)(x1 - x0) * 4u, (size_t)(y1 - y0)) != 0)
        return -1;
    p->alfa = b->format == 0;
    {
        int32_t sx, sy;
        if (scena_pozycja(p, &sx, &sy))
            scena_zmiana(sx + x0, sy + y0, x1 - x0, y1 - y0);
    }
    return 0;
}


/* A held buffer goes: released (zwolnij, when it still exists), our mapping's reference dropped. */
static void pusc(struct obiekt **bo, struct pula **pula, int zwolnij)
{
    if (*bo != NULL && zwolnij)
        zdarzenie(*bo, 0, ""); /* wl_buffer.release */
    *bo = NULL;
    if (*pula != NULL)
        pula_pusc(*pula);
    *pula = NULL;
}

#define CZEKA_MAKS_MS 1000u /* 0.20.17: a replaced display buffer K1 never confirmed goes back after this anyway */

/* The i-th replaced buffer of p goes back to its client; the ones after it move up. */
static void oddaj(struct powierzchnia *p, unsigned i)
{
    pusc(&p->czeka[i].bo, &p->czeka[i].pula, 1);
    for (; i + 1 < p->n_czeka; i++)
        p->czeka[i] = p->czeka[i + 1];
    p->n_czeka--;
    memset(&p->czeka[p->n_czeka], 0, sizeof p->czeka[p->n_czeka]);
}

static void pusc_trzymany(struct powierzchnia *p, int zwolnij)
{
    for (unsigned i = 0; i < p->n_czeka; i++)
        pusc(&p->czeka[i].bo, &p->czeka[i].pula, zwolnij);
    memset(p->czeka, 0, sizeof p->czeka);
    p->n_czeka = 0;
    pusc(&p->trzymany, &p->pula, zwolnij);
    p->pokazany = ZAW_NIE;
}

/* `trzymany` leaves: back at once when nothing read it yet, else it waits (the oldest goes when the list is full). */
static void odsun(struct powierzchnia *p)
{
    struct czekajacy *c;
    if (p->pokazany == ZAW_NIE) {
        pusc(&p->trzymany, &p->pula, 1);
        return;
    }
    if (p->n_czeka == CZEKAJACE)
        oddaj(p, 0);
    c = &p->czeka[p->n_czeka++];
    c->bo = p->trzymany;
    c->pula = p->pula;
    c->zasob = p->trzymany != NULL ? ((const struct bufor *)p->trzymany->dane)->zasob : 0;
    c->gdzie = p->pokazany;
    c->od_ms = teraz_ms();
    p->trzymany = NULL;
    p->pula = NULL;
}

void zawartosc_pokazany(struct powierzchnia *p, int gdzie)
{
    if ((p->trzymany != NULL || p->pula != NULL) && gdzie > p->pokazany)
        p->pokazany = gdzie;
}

/* Every surface of every client, one by one. */
static struct powierzchnia *nastepna(unsigned *i, unsigned *j)
{
    for (; *i < KLIENCI_MAKS; (*i)++, *j = 0)
        while (klienci[*i] != NULL && ++(*j) < OBIEKTY_MAKS)
            if (klienci[*i]->obiekty[*j].typ == IF_SURFACE && klienci[*i]->obiekty[*j].dane != NULL)
                return klienci[*i]->obiekty[*j].dane;
    return NULL;
}

void zawartosc_po_flipie(void)
{
    unsigned i = 0, j = 0;
    struct powierzchnia *p;
    while ((p = nastepna(&i, &j)) != NULL)
        for (unsigned k = 0; k < p->n_czeka;)
            if (p->czeka[k].gdzie == ZAW_SCENA)
                oddaj(p, k);
            else
                k++;
}

/* 0.20.17 (#28, #32): K1's screen shows the buffer with resource `zasob` (0: our own pixels, not a buffer). Every
 * replaced display buffer older than it goes back; it itself stays (it is what K1 shows). One K1 does not show at all
 * (another surface's, 0, or the held one) — every replaced display buffer goes back. */
void zawartosc_k1_pokazuje(uint32_t zasob)
{
    unsigned i = 0, j = 0;
    struct powierzchnia *p;
    while ((p = nastepna(&i, &j)) != NULL) {
        int ten = -1;
        for (unsigned k = 0; zasob != 0 && k < p->n_czeka; k++)
            if (p->czeka[k].gdzie == ZAW_EKRAN && p->czeka[k].zasob == zasob)
                ten = (int)k;
        for (unsigned k = 0; k < p->n_czeka && (ten < 0 || k < (unsigned)ten);)
            if (p->czeka[k].gdzie == ZAW_EKRAN)
                oddaj(p, k), ten -= ten > 0;
            else
                k++;
    }
}

/* ms until the oldest waiting display buffer goes back anyway (-1: none waits). */
int zawartosc_czekaj(void)
{
    unsigned i = 0, j = 0;
    struct powierzchnia *p;
    uint32_t t = teraz_ms();
    int r = -1;
    while ((p = nastepna(&i, &j)) != NULL)
        for (unsigned k = 0; k < p->n_czeka; k++) {
            uint32_t minelo = t - p->czeka[k].od_ms;
            int zostalo = p->czeka[k].gdzie != ZAW_EKRAN ? -1
                          : minelo >= CZEKA_MAKS_MS       ? 0
                                                          : (int)(CZEKA_MAKS_MS - minelo);
            if (zostalo >= 0 && (r < 0 || zostalo < r))
                r = zostalo;
        }
    return r;
}

void zawartosc_czas(void)
{
    static unsigned long po_czasie;
    unsigned i = 0, j = 0;
    struct powierzchnia *p;
    uint32_t t = teraz_ms();
    while ((p = nastepna(&i, &j)) != NULL)
        for (unsigned k = 0; k < p->n_czeka;)
            if (p->czeka[k].gdzie == ZAW_EKRAN && t - p->czeka[k].od_ms >= CZEKA_MAKS_MS) {
                oddaj(p, k);
                if (po_czasie++ % 256 == 0)
                    kloguj("bufor wyświetlacza oddany bez potwierdzenia K1 (%lu razy)", po_czasie);
            } else {
                k++;
            }
}

void zawartosc_pusc(struct powierzchnia *p, int zwolnij)
{
    pusc_trzymany(p, zwolnij);
    free(p->piksele);
    p->piksele = NULL;
    p->obraz = NULL;
    p->plot = 0;
    p->szer = p->wys = p->krok = 0;
}

void zawartosc_bufor_znika(struct obiekt *bo)
{
    unsigned j;
    for (j = 1; j < OBIEKTY_MAKS; j++) {
        struct obiekt *x = &bo->klient->obiekty[j];
        struct powierzchnia *p = x->typ == IF_SURFACE ? x->dane : NULL;
        if (p != NULL && p->trzymany == bo)
            p->trzymany = NULL, p->plot = 0; /* nothing to release or wait for (its handle goes); the mapping (p->pula)
                                              * stays until another buffer */
        for (unsigned i = 0; p != NULL && i < p->n_czeka; i++)
            if (p->czeka[i].bo == bo)
                p->czeka[i].bo = NULL; /* its mapping's reference goes with the entry */
    }
}

/* Buffer b of the card shown where it is (the damage only, unless the size or the buffer changed). */
/* 0.20.0 (the GPU report, O2): the picture of a held buffer of the card not mapped yet — "there is a picture" for
 * everyone who asks, its pixels only through zawartosc_obraz. */
static const uint32_t NIEZMAPOWANY[1];

const uint32_t *zawartosc_obraz(struct powierzchnia *p)
{
    if (p->plot != 0) { /* 0.20.11: the card drew it to the end before the processor reads it (0.10.9 step 6) */
        uint64_t t0 = k1_pomiar_teraz_us();
        dmabuf_czekaj(p->plot);
        k1_pomiar_dodaj(&pomiar_czekanie, k1_pomiar_teraz_us() - t0);
        p->plot = 0;
    }
    if (p->obraz != NIEZMAPOWANY)
        return p->obraz;
    if (p->pula == NULL || dmabuf_mapuj(p->pula) != 0)
        return NULL;
    p->obraz = (const uint32_t *)(const void *)(p->pula->mapa + (size_t)p->obraz_przes);
    return p->obraz;
}

static void trzymaj(struct powierzchnia *p, struct obiekt *bo, const struct bufor *b, int32_t ux0, int32_t uy0,
                    int32_t ux1, int32_t uy1)
{
    int32_t x0 = 0, y0 = 0, x1 = b->szer, y1 = b->wys, sx, sy;
    int caly = p->obraz == NULL || p->szer != b->szer || p->wys != b->wys;
    if (caly)
        scena_zmiana_powierzchni(p); /* the old size */
    if (p->trzymany != bo || p->pula != b->pula) {
        if (p->trzymany != NULL || p->pula != NULL)
            odsun(p);
        p->trzymany = bo;
        p->pula = b->pula;
        b->pula->odwolania++;
        p->pokazany = ZAW_NIE;
    }
    free(p->piksele);
    p->piksele = NULL;
    p->obraz_przes = b->przes;
    p->plot = b->uchwyt;
    p->obraz = b->pula->mapa != NULL ? (const uint32_t *)(const void *)(b->pula->mapa + (size_t)b->przes)
                                     : NIEZMAPOWANY; /* 0.20.0 (O2): mapped when the scene reads it */
    p->krok = b->krok / 4;
    p->szer = b->szer;
    p->wys = b->wys;
    p->alfa = b->format == 0;
    if (!caly) {
        if (ux1 <= ux0)
            return;
        x0 = ux0 < b->szer ? ux0 : b->szer;
        y0 = uy0 < b->wys ? uy0 : b->wys;
        x1 = ux1 < b->szer ? ux1 : b->szer;
        y1 = uy1 < b->wys ? uy1 : b->wys;
    }
    if (scena_pozycja(p, &sx, &sy))
        scena_zmiana(sx + x0, sy + y0, x1 - x0, y1 - y0);
}

/* 0.25.1: what the session draws with (rysowanie.c in the VMM) — its program's windows only: a cursor is always in memory,
 * and the browser of its links draws with the processor on purpose. */
static unsigned w_pomiarze(const struct powierzchnia *p, const struct obiekt *bo)
{
    return p->rola != ROLA_KURSOR && !bo->klient->poza_pomiarem;
}

int zawartosc_pokaz(struct powierzchnia *p, struct obiekt *bo, int32_t ux0, int32_t uy0, int32_t ux1, int32_t uy1)
{
    const struct bufor *b = bo->dane;
    uint64_t t0;
    int r;
    if (b->pula == NULL) /* a buffer of the card that could not be imported: it shows nothing */
        return 0;
    if (b->uchwyt != 0 && b->przes % 4 == 0 && b->krok % 4 == 0) { /* dmabuf.c checked it lies inside its buffer */
        trzymaj(p, bo, b, ux0, uy0, ux1, uy1);
        pomiar_bufory_karty += w_pomiarze(p, bo);
        return 1;
    }
    if (p->obraz != NULL && p->obraz != p->piksele) { /* it showed a held buffer: the copy of this one starts whole */
        scena_zmiana_powierzchni(p);
        p->obraz = NULL;
    }
    pusc_trzymany(p, 1);
    p->plot = 0;
    if (b->uchwyt != 0) /* 0.20.11: a buffer of the card copied at once (its layout odd): drawn to the end first */
        dmabuf_czekaj(b->uchwyt);
    t0 = k1_pomiar_teraz_us();
    r = kopiuj(p, b, ux0, uy0, ux1, uy1);
    k1_pomiar_dodaj(&pomiar_kopia, k1_pomiar_teraz_us() - t0);
    pomiar_bufory_pamieci += b->uchwyt == 0 && w_pomiarze(p, bo);
    return r;
}
