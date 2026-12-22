/* K1 — the seccomp filters of the sandbox (k1_klatka.h) as classic BPF programs: made from a profile, loaded by
 * k1_klatka.c. Pure: no system call here, so a host test runs the programs (testy/host/test_filtr.c). */
#ifndef K1_FILTR_H
#define K1_FILTR_H

#include <linux/filter.h>

#include "k1_klatka.h"

#define K1_FILTR_MAKS 256

struct k1_filtr {
    struct sock_filter k[K1_FILTR_MAKS];
    unsigned n;
    int za_dlugi; /* it did not fit: never loaded */
};

/* The allow list of a profile: the calls every program needs, the profile's own, both with their conditions; any other
 * call ends in SIGSYS. 0, or -1 when it does not fit. */
int k1_filtr_profilu(struct k1_filtr *f, const struct k1_profil *p);
/* The second filter, of a running service: everything the first one allows but execve and execveat. */
void k1_filtr_bez_execve(struct k1_filtr *f);

#endif
