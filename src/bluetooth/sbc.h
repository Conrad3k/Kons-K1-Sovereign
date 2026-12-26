/* K1 bluetooth — the SBC encoder (A2DP 1.4, appendix B): the one sound format every pair of headphones takes. K1's own, for
 * the one shape it sends: 48 kHz, joint stereo, 16 blocks of 8 subbands, the loudness way of giving out the bits. Pure
 * functions (test_bluetooth_dzwiek: the frames read back by FFmpeg's decoder). */
#ifndef K1_BLUETOOTH_SBC_H
#define K1_BLUETOOTH_SBC_H

#include <stddef.h>
#include <stdint.h>

#define SBC_PASMA 8
#define SBC_BLOKI 16
#define SBC_PROBKI (SBC_BLOKI * SBC_PASMA) /* of each channel in a frame: 2.67 ms */
#define SBC_PULA_MIN 2
#define SBC_PULA_MAKS 53                   /* bits given out in each block; 51 at 48 kHz is A2DP's "high quality" */
#define SBC_RAMKA_MAKS 120

struct sbc {
    int pula;
    float x[2][10 * SBC_PASMA]; /* the filter's memory: the last 80 samples of each channel, the newest first */
};
void sbc_start(struct sbc *s, int pula);
size_t sbc_dlugosc(int pula); /* bytes of a frame */
/* SBC_PROBKI frames of stereo (left, right; ±1.0) → one SBC frame into `b` (SBC_RAMKA_MAKS): its length. */
size_t sbc_koduj(struct sbc *s, const float *lr, uint8_t *b);

#endif
