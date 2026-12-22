/* K1 nadzorca — one line of the kernel's log for the report (#123, #127): is it about the hardware a report is asked for
 * (graphics, network and sound cards, their firmware), and the line without what must not be in a report (niezmiennik 8):
 * no address of a network card or of a computer. Pure; host test: test_linia_jadra. */
#ifndef K1_LINIA_JADRA_H
#define K1_LINIA_JADRA_H

#include <stddef.h>

/* 1 when the report wants the line `in` (NUL-terminated). */
int k1_linia_jadra_chciana(const char *in);

/* `in` into `out` (n bytes, NUL-terminated, cut to fit): printable ASCII, every other byte '?'; a MAC address becomes
 * "[mac]", an IPv4 address "[ip]". */
void k1_linia_jadra_oczysc(const char *in, char *out, size_t n);

#endif
