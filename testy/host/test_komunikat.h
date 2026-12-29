/* K1 — host test of the service protocol, split into files like the checking itself (src/wspolne/k1_kom_*.c; 0.9.0
 * step 9): test_komunikat.c (header, ekran, Zasoby, skarbiec, main), test_komunikat_pliki.c (nadzorca, the channel
 * helpers, Pliki, opening files, the USB stick, dekoder), test_komunikat_strefy.c (the sessions of the zones and their
 * disks, 0.10.0 step 5). What the parts share. */
#ifndef K1_TEST_KOMUNIKAT_H
#define K1_TEST_KOMUNIKAT_H

#include <errno.h>
#include <stdint.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "k1_dokument.h"
#include "k1_kanal.h"
#include "k1_komunikat.h"
#include "k1_uslugi.h"
#include "k1_test_host.h"
#if !defined K1_TEST_GLOWNY && !defined K1_TEST_CZESC
#error "K1_TEST_CZESC first: without it the failures of this file are not counted"
#endif

int ok(struct k1_komunikat k, enum k1_kanal_kierunek kier);  /* checked, and the same comes out */
int zle(struct k1_komunikat k, enum k1_kanal_kierunek kier); /* refused, and nothing comes out */
#define K(t, o, a, b, c, d, e) k1_komunikat_nowy(t, o, a, b, c, d, e)

/* test_komunikat_pliki.c */
void do_nadzorcy(void);
void kanal(void);
void pliki(void);
void otwieranie(void);
void pendrive(void);
void dekoder(void);
void raport(void); /* 0.13.0 step 4 */
void mapa(void);   /* 0.14.8 step 1 */
/* test_komunikat_strefy.c (0.10.0 step 5) */
void strefy(void);
void przeciaganie(void); /* 0.11.0 step 4 */
/* test_komunikat_pobrane.c */
void pobrane(void);     /* 0.11.0 step 2 (ADR 0052) */
void pliki_stref(void); /* 0.28.5 (ADR 0104) */
/* test_komunikat_ochrona.c (0.13.0 steps 2, 3, 5) */
void ochrona(void);
void stan_magazynu(void); /* 0.21.5 */
/* test_komunikat_muzyka.c (0.17.5) */
void muzyka(void);
/* test_komunikat_skala.c (0.21.0 step 3) */
void skala(void);
/* test_komunikat_jasnosc.c (0.23.0) */
void jasnosc(void);
/* test_komunikat_gladzik.c (0.30.0) */
void gladzik(void);
/* test_komunikat_pisarz.c (0.30.0) */
void pisarz(void);
/* test_komunikat_jezyk.c (0.28.0) */
void jezyk(void);
/* test_komunikat_zasoby.c (0.24.0) */
void zasoby_siec(void);
/* test_komunikat_sen.c (0.29.0) */
void sen(void);
/* test_komunikat_powiad.c (0.32.0) */
void powiad(void);
/* test_komunikat_ladowacz.c (0.33.0) */
void ladowacz(void);

#endif
