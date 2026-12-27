/* libFuzzer harness for the text of a zone's notification (0.32.0): any bytes read as what came from a zone — what passes
 * is written back the same; the same bytes as a program's own text — made one that passes, or nothing. */
#include <stdlib.h>
#include <string.h>

#include "k1_powiad.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static char t[2048], r[2048];
    struct k1_powiad p, q;
    uint8_t b[K1_POWIAD_MAKS];
    size_t n, pol = size / 3;
    if (k1_powiad_czytaj(data, size, &p) == 0 && (k1_powiad_zapisz(&p, b, sizeof b) != size || memcmp(b, data, size) != 0))
        abort();
    if (size >= sizeof t)
        return 0;
    memcpy(t, data, pol), t[pol] = '\0';
    memcpy(r, data + pol, size - pol), r[size - pol] = '\0';
    if (k1_powiad_popraw(t, r, &p) != 0)
        return 0;
    n = k1_powiad_zapisz(&p, b, sizeof b);
    if (n == 0 || k1_powiad_czytaj(b, n, &q) != 0 || memcmp(&p, &q, sizeof p) != 0)
        abort();
    return 0;
}
