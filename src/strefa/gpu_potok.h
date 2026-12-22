/* K1 strefa — the pipeline of requests to the graphics broker (ADR 0099): the streams of SUBMIT_3D that the broker has not
 * answered yet, in the order they were sent, and their places in the shared window (K1_POSR_OKNO bytes, a ring: a stream
 * lies in one piece). The broker answers in the same order, so its next POSR_WYNIK is for the oldest one, whose place is
 * free then. Before, one stream at a time: the VMM slept until the broker did it, two switches of processes for each.
 * Pure (no system calls), tested on the host (test_gpu_potok). */
#ifndef K1_STREFA_GPU_POTOK_H
#define K1_STREFA_GPU_POTOK_H

#include <stdint.h>

#define POTOK_MAKS 64u      /* streams on their way at once */
#define POTOK_WYROWNANIE 64u /* a place starts at a multiple of it (a cache line; POSR_PROSBY e: a multiple of 8) */

struct potok_prosba {
    uint32_t od, dl;     /* its place in the window */
    uint32_t gosc;       /* the guest context (POSR_WYNIK says it again) */
    int czeka;           /* the chain that waits for its answer (gpu_lacze.c: gl.czeka), -1: none */
    unsigned gen;        /* the device's resets when its chain was taken */
    uint64_t t0;         /* when it was sent (µs) */
};

struct potok {
    struct potok_prosba p[POTOK_MAKS];
    uint32_t od, n;      /* the oldest, how many */
};

/* Where a stream of dl bytes (1..rozmiar) may go in a window of `rozmiar` bytes now: its offset, or -1 — no room until
 * the oldest ones are answered (an empty pipeline always has it). */
int64_t potok_miejsce(const struct potok *k, uint32_t dl, uint32_t rozmiar);
/* The stream was sent (at the place potok_miejsce said): its entry, to be filled. */
struct potok_prosba *potok_dodaj(struct potok *k, uint32_t od, uint32_t dl);
/* The oldest one was answered: 1 (*p), or 0 — nothing was on its way (the broker answered out of turn). */
int potok_zdejmij(struct potok *k, struct potok_prosba *p);

#endif
