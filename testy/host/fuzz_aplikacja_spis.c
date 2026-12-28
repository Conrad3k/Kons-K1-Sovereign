/* libFuzzer harness for the list of a maker's APT repository (src/strefa/gosc/aplikacja_spis.c; 0.32.6, ADR 0132): it
 * comes from the maker's site — arbitrary bytes. Whatever they are: no read outside them, and what is taken from them is
 * a version, a path and a size K1 may use. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "aplikacja_spis.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct spis_paczka w;
    char *b = malloc(size + 1), a[33], c[33];
    if (b == NULL)
        return 0;
    if (size > 0)
        memcpy(b, data, size);
    if (spis_najnowsza(b, size, "spotify-client", &w)) {
        size_t dl = strlen(w.plik);
        if (!spis_wersja_dobra(w.wersja, sizeof w.wersja - 1) || dl < 5 || strcmp(w.plik + dl - 4, ".deb") != 0 ||
            w.plik[0] == '/' || strstr(w.plik, "..") == w.plik || strstr(w.plik, "/.") != NULL || strstr(w.plik, "//") != NULL ||
            strpbrk(w.plik, " %?#:@\\\"'\n\r\t") != NULL || w.rozmiar == 0 || w.rozmiar > 999999999999u)
            abort();
    }
    free(b);
    if (size >= 64) { /* the order of two versions: the same both ways */
        memcpy(a, data, 32), memcpy(c, data + 32, 32);
        a[32] = c[32] = '\0';
        int x = spis_porownaj(a, c), y = spis_porownaj(c, a);
        if ((x < 0) != (y > 0) || (x == 0) != (y == 0) || spis_porownaj(a, a) != 0)
            abort();
    }
    return 0;
}
