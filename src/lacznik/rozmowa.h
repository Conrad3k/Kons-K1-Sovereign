/* K1 lacznik — what the connections say (rozmowa.c; 0.31.0, ADR 0124): the VMM's questions in, answers out through
 * rozmowa_odpowiedz() (main.c sends them; the host test and the fuzzers take them). The names that wait for DNS are kept here. */
#ifndef K1_LACZNIK_ROZMOWA_H
#define K1_LACZNIK_ROZMOWA_H

#include <stddef.h>
#include <stdint.h>

#include "k1_komunikat.h"

/* At the start: what the zone may reach (K1_ZGODA_* of its row; `test`: the test of updates — protokoly.h). */
void rozmowa_start(unsigned zgody, int test);
/* Question `pytanie` of connection `nr` (1..K1_STREFA_POLACZENIA_MAKS): n bytes of its greeting or request. */
void rozmowa_bajty(uint32_t nr, int32_t pytanie, int etap, const uint8_t *b, size_t n);
/* The socket to the DNS server (it is ours now), or -1: K1 has none. */
void rozmowa_dns(int fd);
int rozmowa_dns_fd(void);      /* for poll; -1: none */
void rozmowa_dns_czytaj(void); /* its answers */
/* The time runs: a name asked again, given up. How long poll may wait: ms, -1 as long as it likes. */
int rozmowa_czas(void);
void rozmowa_podsumowanie(void); /* counts to the log */

void rozmowa_odpowiedz(const struct k1_komunikat *k); /* main.c */

#endif
