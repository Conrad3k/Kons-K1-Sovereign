/* K1 przybornik — a date for people, in the language in force (k1_jezyk.h): "10.11.2026 14:03" in Polish,
 * "10 Nov 2026, 14:03" in English — the date of a file (Pliki, Podgląd). The names of days and months: k1_czas.h. */
#ifndef K1_DATA_H
#define K1_DATA_H

#include <stddef.h>
#include <stdint.h>

void k1_data_tekst(int64_t utc, char *buf, size_t n); /* local time */

#endif
