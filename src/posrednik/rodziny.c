/* K1 posrednik — the card's families the broker serves: the rows MOST of K1_RODZINY_KART (k1_rodziny_kart.h), each with
 * its file here (<driver>.c: struct rodzina rodzina_<NAME>). A row BEZ has no file yet: NULL. */
#include "posrednik.h"

#define X_ADRES_MOST(n) &rodzina_##n
#define X_ADRES_BEZ(n) NULL
#define X_WIERSZ(n, nr, sterownik, producent, pci, most, ...) [nr] = X_ADRES_##most(n),

const struct rodzina *const posr_rodziny[K1_POSR_RODZINA_MAKS + 1] = { K1_RODZINY_KART(X_WIERSZ) };
