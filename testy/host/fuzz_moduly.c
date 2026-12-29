/* libFuzzer harness for K1M1 binary module index parser, glob matcher, and planner (src/wspolne/k1_moduly.c). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "k1_moduly.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct k1_mod_indeks idx;
    if (size >= 2) {
        size_t pol = size / 2;
        char w[256], t[256];
        size_t lw = pol < sizeof w - 1 ? pol : sizeof w - 1;
        size_t lt = (size - pol) < sizeof t - 1 ? (size - pol) : sizeof t - 1;
        memcpy(w, data, lw);
        w[lw] = '\0';
        memcpy(t, data + pol, lt);
        t[lt] = '\0';
        (void)k1_moduly_wzorzec(w, t);
    }
    /* Copy into an aligned buffer so k1_moduly_otworz parses past the alignment check. */
    void *kopia = size > 0 ? malloc(size) : NULL;
    if (kopia != NULL) {
        memcpy(kopia, data, size);
        if (k1_moduly_otworz(kopia, size, &idx) == 0) {
            uint32_t cele[K1_MOD_MAKS], plan[K1_MOD_MAKS];
            unsigned nc = k1_moduly_dopasuj(&idx, "pci:v00008086d00000166sv000017AAsd000021FAbc03sc00i00", cele, 0,
                                            K1_MOD_MAKS);
            if (nc == 0 && idx.n_modulow > 0) {
                cele[0] = 0;
                nc = 1;
            }
            unsigned np = k1_moduly_plan(&idx, cele, nc, NULL, plan, K1_MOD_MAKS);
            for (unsigned i = 0; i < np; i++) {
                if (plan[i] >= idx.n_modulow)
                    abort();
                if (k1_moduly_nazwa(&idx, plan[i])[0] == '\0' || k1_moduly_sciezka(&idx, plan[i])[0] == '\0')
                    abort();
            }
            (void)k1_moduly_znajdz_nazwe(&idx, "iwlwifi");
        }
        free(kopia);
    }
    return 0;
}
