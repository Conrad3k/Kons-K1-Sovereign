/* libFuzzer harness for the block of K1's disc (0.33.6, ADR 0136): any bytes with a right digest — refused, or every part lies
 * inside the partition and the medium, in order, and the block built from it is the same. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "k1_plyta.h"
#include "monocypher.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    uint8_t b[K1_PLYTA_BAJTY] = { 0 }, c[K1_PLYTA_BAJTY];
    struct k1_plyta p;
    uint64_t nosnik = 300ull << 20, koniec = 0;
    memcpy(b, data, size < 496 ? size : 496);
    if (size > 0 && data[size - 1] % 8 != 0)
        memcpy(b, "K1P1", 4);
    crypto_blake2b(b + 496, 16, b, 496);
    if (k1_plyta_czytaj(b, nosnik, &p) != 0) {
        for (size_t i = 0; i < sizeof p; i++)
            if (((const uint8_t *)&p)[i] != 0)
                abort();
        return 0;
    }
    for (uint32_t i = 0; i < p.n; i++) {
        if (p.c[i].od < koniec || p.c[i].od + p.c[i].dl > p.bajty || p.c[i].poz + p.c[i].dl > nosnik || p.c[i].dl == 0)
            abort();
        koniec = p.c[i].od + p.c[i].dl;
    }
    k1_plyta_zbuduj(&p, c);
    if (memcmp(b, c, sizeof b) != 0)
        abort();
    return 0;
}
