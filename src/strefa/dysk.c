/* K1 strefa — the disk of a zone that remembers: its cache of pieces (dysk.h). Pure: no system calls but malloc. */
#include "dysk.h"

#include <stdlib.h>
#include <string.h>

int dysk_start(struct dysk *d, uint32_t kawalki, struct dysk_zrodlo z)
{
    memset(d, 0, sizeof *d);
    if (kawalki == 0 || kawalki > K1_STREFA_DYSK_KAWALKI)
        return -1;
    d->kawalki = kawalki;
    d->sektory = (uint64_t)kawalki * (DYSK_KAWALEK / DYSK_SEKTOR);
    d->z = z;
    for (int i = 0; i < DYSK_PAMIEC; i++)
        if ((d->m[i].dane = malloc(DYSK_KAWALEK)) == NULL) {
            dysk_koniec(d);
            return -1;
        }
    return 0;
}

static void oznacz(struct dysk *d, uint32_t nr, int pusty)
{
    if (pusty)
        d->puste[nr / 8] |= (uint8_t)(1u << nr % 8);
    else
        d->puste[nr / 8] &= (uint8_t)~(1u << nr % 8);
}

void dysk_koniec(struct dysk *d)
{
    for (int i = 0; i < DYSK_PAMIEC; i++) {
        free(d->m[i].dane);
        d->m[i].dane = NULL;
        d->m[i].zajete = 0;
    }
}

/* `n` dirty pieces saved together: 0, or -1 (those that failed stay dirty). */
static int zapisz(struct dysk *d, struct dysk_miejsce *const *m, int n)
{
    struct dysk_zapis z[DYSK_PACZKA];
    int wynik = 0;
    for (int i = 0; i < n; i++) {
        z[i] = (struct dysk_zapis){ m[i]->nr, m[i]->dane, -1 };
        oznacz(d, m[i]->nr, 0); /* before the answer: a save that "failed" may still be kept */
    }
    d->z.zapisz(d->z.ctx, z, n);
    for (int i = 0; i < n; i++) {
        if (z[i].wynik != 0) {
            d->bledy++;
            wynik = -1;
            continue;
        }
        m[i]->brudne = 0;
        d->zapisane++;
    }
    return wynik;
}

/* The oldest clean place, or NULL. */
static struct dysk_miejsce *najstarsze_czyste(struct dysk *d)
{
    struct dysk_miejsce *czyste = NULL;
    for (int i = 0; i < DYSK_PAMIEC; i++)
        if (!d->m[i].brudne && (czyste == NULL || d->m[i].uzyte < czyste->uzyte))
            czyste = &d->m[i];
    return czyste;
}

/* The place to take for a piece: an empty one, else the oldest clean one; when all are dirty, the DYSK_PACZKA oldest
 * are saved first (the next pieces find a clean place). NULL when none can be freed (the saves failed). */
static struct dysk_miejsce *wolne(struct dysk *d)
{
    struct dysk_miejsce *czyste, *brudne[DYSK_PACZKA];
    uint64_t ostatnie = 0;
    int n;
    for (int i = 0; i < DYSK_PAMIEC; i++)
        if (!d->m[i].zajete)
            return &d->m[i];
    if ((czyste = najstarsze_czyste(d)) != NULL)
        return czyste;
    for (n = 0; n < DYSK_PACZKA; n++) { /* every place is dirty here, each used at another time */
        brudne[n] = NULL;
        for (int i = 0; i < DYSK_PAMIEC; i++)
            if (d->m[i].uzyte > ostatnie && (brudne[n] == NULL || d->m[i].uzyte < brudne[n]->uzyte))
                brudne[n] = &d->m[i];
        ostatnie = brudne[n]->uzyte;
    }
    zapisz(d, brudne, n);
    return najstarsze_czyste(d);
}

/* Piece `nr` in the cache; `caly`: it will be written whole, its old content is not needed. NULL: an error. */
static struct dysk_miejsce *kawalek(struct dysk *d, uint32_t nr, int caly)
{
    struct dysk_miejsce *m;
    for (int i = 0; i < DYSK_PAMIEC; i++)
        if (d->m[i].zajete && d->m[i].nr == nr) {
            d->m[i].uzyte = ++d->zegar;
            return &d->m[i];
        }
    if ((m = wolne(d)) == NULL)
        return NULL;
    m->zajete = 0;
    if (!caly) {
        int r = d->z.wczytaj(d->z.ctx, nr, m->dane);
        if (r < 0) {
            d->bledy++;
            return NULL;
        }
        if (r == 1)
            oznacz(d, nr, 1);
        d->wczytane++;
    }
    m->nr = nr;
    m->zajete = 1;
    m->brudne = 0;
    m->uzyte = ++d->zegar;
    return m;
}

/* Inside the disk: [sektor, sektor + dl) with dl a multiple of the sector. */
static int w_dysku(const struct dysk *d, uint64_t sektor, uint64_t dl)
{
    return dl % DYSK_SEKTOR == 0 && sektor <= d->sektory && dl / DYSK_SEKTOR <= d->sektory - sektor;
}

int dysk_czytaj(struct dysk *d, uint64_t sektor, void *dst, uint64_t dl)
{
    uint64_t od = sektor * DYSK_SEKTOR, zrobione = 0;
    if (!w_dysku(d, sektor, dl))
        return -1;
    while (zrobione < dl) {
        uint64_t p = od + zrobione, w = p % DYSK_KAWALEK, ile = DYSK_KAWALEK - w;
        struct dysk_miejsce *m = kawalek(d, (uint32_t)(p / DYSK_KAWALEK), 0);
        if (m == NULL)
            return -1;
        if (ile > dl - zrobione)
            ile = dl - zrobione;
        memcpy((uint8_t *)dst + zrobione, m->dane + w, (size_t)ile);
        zrobione += ile;
    }
    return 0;
}

int dysk_pisz(struct dysk *d, uint64_t sektor, const void *src, uint64_t dl)
{
    uint64_t od = sektor * DYSK_SEKTOR, zrobione = 0;
    if (!w_dysku(d, sektor, dl))
        return -1;
    while (zrobione < dl) {
        uint64_t p = od + zrobione, w = p % DYSK_KAWALEK, ile = DYSK_KAWALEK - w;
        struct dysk_miejsce *m;
        if (ile > dl - zrobione)
            ile = dl - zrobione;
        m = kawalek(d, (uint32_t)(p / DYSK_KAWALEK), w == 0 && ile == DYSK_KAWALEK);
        if (m == NULL)
            return -1;
        memcpy(m->dane + w, (const uint8_t *)src + zrobione, (size_t)ile);
        m->brudne = 1;
        zrobione += ile;
    }
    return 0;
}

/* `n` pieces deleted at the source, known empty from now on: 0, or -1. */
static int usun(struct dysk *d, const uint32_t *nr, int n)
{
    if (n == 0)
        return 0;
    if (d->z.usun(d->z.ctx, nr, n) != 0) {
        d->bledy++;
        return -1;
    }
    for (int i = 0; i < n; i++)
        oznacz(d, nr[i], 1);
    d->zwolnione += (unsigned long)n;
    return 0;
}

int dysk_zwolnij(struct dysk *d, uint64_t sektor, uint64_t n)
{
    const uint64_t na = DYSK_KAWALEK / DYSK_SEKTOR;
    uint32_t paczka[DYSK_PACZKA], od, za;
    int ile = 0, wynik = 0;
    if (sektor > d->sektory || n > d->sektory - sektor)
        return -1;
    od = (uint32_t)((sektor + na - 1) / na), za = (uint32_t)((sektor + n) / na);
    for (int i = 0; i < DYSK_PAMIEC; i++)
        if (d->m[i].zajete && d->m[i].nr >= od && d->m[i].nr < za)
            d->m[i].zajete = d->m[i].brudne = 0;
    for (uint32_t nr = od; nr < za; nr++) {
        if (d->puste[nr / 8] >> nr % 8 & 1)
            continue;
        paczka[ile++] = nr;
        if (ile == DYSK_PACZKA)
            wynik |= usun(d, paczka, ile), ile = 0;
    }
    return usun(d, paczka, ile) | wynik;
}

int dysk_oproznij(struct dysk *d)
{
    struct dysk_miejsce *paczka[DYSK_PACZKA], *nast;
    int wynik = 0, n = 0;
    int64_t ostatni = -1;
    do { /* in the order of the pieces' numbers (the log, the journal: near ones together); each once */
        nast = NULL;
        for (int i = 0; i < DYSK_PAMIEC; i++)
            if (d->m[i].zajete && d->m[i].brudne && (int64_t)d->m[i].nr > ostatni && (nast == NULL || d->m[i].nr < nast->nr))
                nast = &d->m[i];
        if (nast != NULL)
            ostatni = nast->nr, paczka[n++] = nast;
        if (n == DYSK_PACZKA || (nast == NULL && n > 0)) {
            if (zapisz(d, paczka, n) != 0)
                wynik = -1; /* those stay dirty */
            n = 0;
        }
    } while (nast != NULL);
    return wynik;
}

int dysk_brudne(const struct dysk *d)
{
    int n = 0;
    for (int i = 0; i < DYSK_PAMIEC; i++)
        n += d->m[i].zajete && d->m[i].brudne;
    return n;
}
