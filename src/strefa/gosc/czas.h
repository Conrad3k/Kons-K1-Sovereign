/* K1 gosc — "czas S MS" from the VMM (czas.c); its own header: the host test needs nothing else of gosc. */
#ifndef K1_GOSC_CZAS_H
#define K1_GOSC_CZAS_H

#include <time.h>

int czas_z_linii(const char *b, struct timespec *t); /* 1: the last such line of b, its time */

#endif
