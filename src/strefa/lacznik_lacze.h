/* K1 strefa — the link to the zone's connector (lacznik_lacze.c; 0.31.0, ADR 0124): the process that reads what a page's
 * connection asks for and what the DNS server answers. Everything here under mz.zamek. */
#ifndef K1_STREFA_LACZNIK_LACZE_H
#define K1_STREFA_LACZNIK_LACZE_H

#include <stddef.h>
#include <stdint.h>

#include "k1_komunikat.h"

/* The process is needed: asked for at nadzorca, unless it runs or is asked for already. */
void lacznik_potrzebny(void);
/* The first n bytes connection `nr` sent (at most K1_LACZNIK_BAJTY go): the question's number; 0: the process is not there yet
 * (asked for; pol_lacznik_jest or pol_lacznik_brak follows); -1: it takes no more questions now. */
int32_t lacznik_zapytaj(uint32_t nr, int etap, const uint8_t *b, size_t n);
int lacznik_fd(void);       /* its channel for poll, -1: none */
void lacznik_odbierz(void); /* its answers: pol_lacznik_odp for each */
void lacznik_zly(const char *powod); /* it stays silent or answers wrongly: the channel closed (the next question: a new one) */
/* nadzorca's answer about the zone's connector or its DNS socket (obiekt 0); the descriptor stays the caller's */
void lacznik_od_nadzorcy(const struct k1_komunikat *k, int fd);
int lacznik_czas_ms(void);  /* until nadzorca is asked again (the one before still ends); -1: nothing waits */
void lacznik_czas(void);

/* polaczenia.c */
void pol_lacznik_odp(const struct k1_komunikat *k);
void pol_lacznik_jest(void);          /* it runs: the questions that waited */
void pol_lacznik_brak(int odmowa);    /* it ended (its questions fail), odmowa: nadzorca gives none (those that waited too) */

#endif
