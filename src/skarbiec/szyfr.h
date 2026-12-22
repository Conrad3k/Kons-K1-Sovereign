/* K1 — the vault's cipher, fast (0.27.0, ADR 0099): XChaCha20-Poly1305 exactly as Monocypher's crypto_aead_lock and
 * crypto_aead_unlock — the same bytes on the disk — but with the processor's vector instructions for ChaCha20 (AVX2, or
 * SSE2, which every 64-bit processor has) and 64-bit arithmetic for Poly1305. A piece of a zone's disk is 1 MiB, so the
 * cipher was most of the time of every read and write of skarbiec.
 * Monocypher stays the reference: it derives the keys, seals the header, and testy/host/test_szyfr.c compares every
 * length and every variant with it. No secret-dependent branch or table (as Monocypher). */
#ifndef SZYFR_H
#define SZYFR_H

#include <stddef.h>
#include <stdint.h>

/* Seals n bytes of `jawne` into `tajne` (the same place, or places that do not overlap) with the 16-byte `mac`; `ad`
 * (n_ad bytes) is authenticated only. The key 32 bytes, the nonce 24. */
void szyfr_zamknij(uint8_t *tajne, uint8_t mac[16], const uint8_t klucz[32], const uint8_t nonce[24], const uint8_t *ad,
                   size_t n_ad, const uint8_t *jawne, size_t n);
/* Opens it: 0, or -1 (not authentic: nothing is written to `jawne`). */
int szyfr_otworz(uint8_t *jawne, const uint8_t mac[16], const uint8_t klucz[32], const uint8_t nonce[24],
                 const uint8_t *ad, size_t n_ad, const uint8_t *tajne, size_t n);

/* The variants, for the test: 0 — the best of this processor (the default), 1 — SSE2 only. */
void szyfr_wariant(int wariant);
/* "AVX2" or "SSE2": what works now (the log of skarbiec). */
const char *szyfr_nazwa(void);

#endif
