/* K1 — samples of one rate made samples of another (0.17.5, ADR 0084; 0.30.0, ADR 0118: any rate → any, shared by the
 * music decoder and the sound service). Two channels of float (±1.0 the full scale): a polyphase windowed sinc (Kaiser,
 * about −100 dB beyond the band; the exact ratio in lowest terms — every phase computed, never an interpolated one).
 * Floats out: no rounding, no dither (the sound service quantizes once, for the card). The same rate on both sides: the
 * samples as they are, bit for bit. Pure: testy/host/test_muzyka_przelicz.c, fuzz_muzyka.c, fuzz_dzwiek.c. */
#ifndef K1_PRZELICZ_H
#define K1_PRZELICZ_H

#include <stddef.h>
#include <stdint.h>

#define K1_PRZELICZ_HZ_MIN 8000
#define K1_PRZELICZ_HZ_MAKS 384000

struct k1_przelicz;
/* `z` Hz in, `na` Hz out: NULL for a rate outside MIN..MAKS or without memory. */
struct k1_przelicz *k1_przelicz_nowe(uint32_t z, uint32_t na);
void k1_przelicz_usun(struct k1_przelicz *p); /* NULL: nothing */
/* `ile` frames of `wej` in; what came out into `wyj` (room for `miejsce` frames; what does not fit stays inside): its
 * frames. */
size_t k1_przelicz(struct k1_przelicz *p, const float *wej, size_t ile, float *wyj, size_t miejsce);
/* The end of the input: what is still inside comes out — the frames the whole input makes, no more. Fewer than
 * `miejsce`: that was all of it. */
size_t k1_przelicz_koncz(struct k1_przelicz *p, float *wyj, size_t miejsce);
/* The most frames that come out after `ile` more go in. */
size_t k1_przelicz_maks(const struct k1_przelicz *p, size_t ile);
/* The frames that must go in for the next `n` to come out. */
size_t k1_przelicz_potrzeba(const struct k1_przelicz *p, size_t n);

#endif
