/* K1 — the English texts as the build makes them (scripts/jezyki.py → build/gen/k1_jezyk_dane.c): the hashes of the Polish
 * texts in order, each with the place of its English one in one block of NUL-ended texts. Read only by k1_jezyk.c. */
#ifndef K1_JEZYK_DANE_H
#define K1_JEZYK_DANE_H

#include <stdint.h>

struct k1_tekst_en {
    uint32_t skrot; /* FNV-1a of the Polish text's bytes (with a context: context, byte 4, text) */
    uint32_t gdzie; /* its English text in k1_angielski_teksty */
};
extern const uint32_t k1_angielski_n;
extern const struct k1_tekst_en k1_angielski[];
extern const char k1_angielski_teksty[];

#endif
