/* K1 gosc — "czas S MS" from the VMM (czas.c); its own header: the host test needs only a loguj() of its own. */
#ifndef K1_GOSC_CZAS_H
#define K1_GOSC_CZAS_H

#include <time.h>

int czas_z_linii(const char *b, struct timespec *t); /* 1: the last such line of b, its time */
void czas_od_k1(const char *b);                      /* the lines of the VMM in b: the clock set when one of them says so */

#endif
