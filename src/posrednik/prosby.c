/* K1 posrednik — the stream of requests of the bridge, the same for every family of cards (0.10.9 step 5; the rules:
 * k1_posrednik.h). A stream from the window is copied first, then each request is checked and only then done — by the
 * card's family (struct rodzina: i915.c, amdgpu.c). A reply is built in our memory and copied into the shared memory at
 * its place, at most the size the guest gave it there (vdrm_ccmd_rsp). */
#include <stdlib.h>
#include <string.h>

#include <drm/drm.h>

#include "posrednik.h"

static uint8_t *strumien;                     /* our copy of the stream */
uint8_t posr_odp[K1_POSR_ODP_MAKS];           /* the reply being built */
uint32_t posr_biezacy;                        /* the guest context of the stream being done (step 6) */
uint32_t posr_odrzucona;                      /* the request (cmd) of the last stream's first refusal (for the log) */
uint32_t posr_zgloszenia;                     /* draw submissions (not video) executed in the last stream */
uint32_t posr_filmy;                          /* 0.25.5: video submissions (VCN) executed in the last stream */
void posr_zapisz32(volatile uint8_t *gdzie, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        gdzie[i] = (uint8_t)(v >> (8 * i)); /* native order: little-endian (x86-64) */
}

/* 0.16.5 (the GPU report P1, S4): a word the guest reads while the broker works — the last request done (seqno), the
 * banned contexts, amdgpu's async_error — goes in one store (release: what came before it, the reply, is seen first),
 * never byte by byte (a guest could read a half-written seqno and take a request for done). Its place is aligned:
 * the shared memory is mapped from a page, the words of every family sit at offsets 0, 4 or 8. */
void posr_zapisz32_naraz(volatile uint8_t *gdzie, uint32_t v)
{
    __atomic_store_n((volatile uint32_t *)(volatile void *)gdzie, v, __ATOMIC_RELEASE);
}

uint32_t posr_czytaj32(const volatile uint8_t *skad)
{
    return (uint32_t)skad[0] | (uint32_t)skad[1] << 8 | (uint32_t)skad[2] << 16 | (uint32_t)skad[3] << 24;
}

/* The reply into the shared memory at its place: at most what the guest's `len` there allows (it may be smaller). */
void posr_odpowiedz(const struct k1_posr_prosba_ok *ok)
{
    volatile uint8_t *cel = wspolna[posr_biezacy] + rodzina->naglowek + ok->rsp_off;
    uint32_t n = posr_czytaj32(cel);
    n = n < ok->odp ? n : ok->odp;
    posr_zapisz32(posr_odp, n);
    for (uint32_t i = 4; i < n; i++)
        cel[i] = posr_odp[i];
    posr_zapisz32(cel, n);
}

/* A refused request whose header is sound (nothing of it was done): the guest gets the kernel's kind of answer — the
 * family's refusal (EINVAL) in the fixed part of the reply, if the request has one and it fits — and the caller writes
 * its seqno and goes on with the next request. 0.15.5 left a refusal unanswered: Mesa waits for every request with a
 * reply, so the zone's program (Firefox) waited for ever. */
static void odmowa(const struct k1_posr_prosba_ok *ok, uint32_t gosc, uint32_t miejsce)
{
    struct k1_posr_prosba_ok o = *ok;
    if (ok->odp == 0 || wspolna[gosc] == NULL)
        return;
    o.odp = rodzina->odmowa(ok->cmd);
    if (ok->rsp_off <= miejsce && o.odp <= miejsce - ok->rsp_off)
        posr_odpowiedz(&o);
}

int posr_prosby(const volatile uint8_t *okno, uint32_t dl, uint32_t gosc, int32_t *zrobione)
{
    uint32_t o = 0;
    int pierwszy = 0; /* the first refusal: the answer to the whole stream */
    posr_biezacy = gosc; /* checked: 1..K1_POSR_GOSCIE */
    posr_zgloszenia = 0, posr_filmy = 0;
    if (strumien == NULL && (strumien = malloc(K1_POSR_PROSBY_BAJTY)) == NULL)
        return K1_POSR_BLAD_PAMIEC;
    /* first a copy: the client may change the window while we look. One memcpy (0.15.5, audit #7: it was a loop of
     * volatile bytes — one load per byte for every request): every byte is still read once, and only the copy is
     * checked and used. */
    memcpy(strumien, (const void *)(uintptr_t)okno, dl);
    while (o < dl) {
        struct k1_posr_prosba_ok ok;
        uint32_t miejsce = wspolna[gosc] != NULL ? wspolna_rozmiar[gosc] - rodzina->naglowek : 0;
        int r = rodzina->sprawdz(strumien + o, dl - o, miejsce, &ok);
        if (r == 0)
            r = rodzina->wykonaj(&ok, strumien + o);
        if (r != 0 && ok.len == 0)
            return r; /* the header itself is wrong: where the next request starts is not known */
        if (r != 0)
            odmowa(&ok, gosc, miejsce);
        if (r != 0 && pierwszy == 0)
            pierwszy = r, posr_odrzucona = ok.cmd;
        if (wspolna[gosc] != NULL)
            posr_zapisz32_naraz(wspolna[gosc], ok.seqno); /* the last request done (or answered with a refusal) */
        o += ok.len;
        *zrobione += r == 0;
        if (zawieszona)
            break;
    }
    return pierwszy;
}
