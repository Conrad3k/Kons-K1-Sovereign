/* K1 — the colour of a zone window's title bar from the top of its picture (0.20.0, ADR 0086). Pure rules for ekran
 * (src/ekran/strefy_kolor.c): which colour the samples show, whether a new one differs enough to move the bar, the
 * colour on the way from one to the other, and whether the bar is light (the text of the light theme on it). */
#ifndef K1_RAMKA_H
#define K1_RAMKA_H

#include <stdint.h>

#define K1_RAMKA_PROBKI 64     /* samples of the picture's top edge (two rows) */
#define K1_RAMKA_PROG 6        /* a new colour moves the bar when a channel differs by more (of 255) */

/* The colour most of `n` samples (0x..RRGGBB, the top byte ignored) show: the samples go into buckets of 4 bits a channel,
 * the fullest bucket wins (the first of equals), its samples' average is the colour. n 0: 0. */
uint32_t k1_ramka_kolor(const uint32_t *px, unsigned n);
/* 1: a and b differ by more than K1_RAMKA_PROG in some channel. */
int k1_ramka_rozne(uint32_t a, uint32_t b);
/* The colour at `t` of the way from `od` to `cel` (0..1000, an eased curve: slow at both ends). */
uint32_t k1_ramka_przejscie(uint32_t od, uint32_t cel, unsigned t);
/* 1: a light bar — dark text on it (relative luminance at least 0.179, where black and white text have the same
 * contrast); 0: dark — light text. */
int k1_ramka_jasna(uint32_t kolor);

#endif
