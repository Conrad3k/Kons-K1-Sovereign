/* libFuzzer harness for the Sklep's catalog (0.14.0 step 2a, ADR 0066 pkt 5; format 2: 0.25.0, ADR 0094): arbitrary
 * bytes from the network — the parser, the lookups, the address of an image, the signature check. Nothing accepted may
 * break a rule of its format, and it builds back the same. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "k1_bajty.h"
#include "k1_sklep.h"
#include "k1_sklep_podpis.h"
#include "k1_uslugi.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

/* entry i keeps the rules of its format */
static int wpis_dobry(const struct k1_sklep *s, uint32_t i)
{
    const struct k1_sklep_wpis *w = &s->w[i];
    if (w->nr == 0 || w->nr > 255 || strlen(w->linia) != w->dl || w->o.za != 0 || w->o.bajty > K1_OBRAZ_STREFY_MAKS)
        return 0;
    if (s->format == 1)
        return (i == 0 || w->nr > s->w[i - 1].nr) && w->wersja == 0 && w->min_k1 == 0 && memcmp(w->baza, s->baza, 32) == 0;
    for (uint32_t j = 0; j < i; j++)
        if (s->w[j].nr == w->nr && memcmp(s->w[j].baza, w->baza, 32) == 0)
            return 0; /* one entry for a zone and a base */
    return (i == 0 || w->nr >= s->w[i - 1].nr) && w->wersja != 0 && w->wersja <= 0xffffffu && w->min_k1 <= 0xffffffu;
}

/* the lookup finds each entry of format 2 for its own base and K1, and its address fits the zone of downloads */
static void szukaj(const struct k1_sklep *s, uint32_t i)
{
    const struct k1_sklep_wpis *w = &s->w[i];
    char t[K1_STREFA_CEL_MAKS + 1];
    int inna;
    if (k1_sklep_dla(s, w->nr, w->baza, w->min_k1, &inna) != w || inna != 0)
        abort();
    if (w->min_k1 > 0 && (k1_sklep_dla(s, w->nr, w->baza, w->min_k1 - 1, &inna) == w || inna != 1))
        abort(); /* an older K1 never gets it, and hears an update brings it */
    if (k1_sklep_cel_obrazu(t, sizeof t, "aplikacja-probna", w) != strlen(t) || strlen(t) == 0)
        abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const uint8_t klucz[32] = { 1, 2, 3 };
    static struct k1_sklep s;
    static uint8_t b[K1_SKLEP_BAJTY_MAKS];
    uint32_t i;
    if (k1_sklep_czytaj(data, size, &s) == 0) {
        if ((s.format == 1 && (s.wersja == 0 || s.n > K1_SKLEP_MAKS1)) ||
            (s.format == 2 && (s.wersja != 0 || s.n > K1_SKLEP_MAKS || !k1_same_zera(s.baza, 32))) ||
            (s.format != 1 && s.format != 2) || (size_t)s.dl + 64 != size || s.podpisano == 0 ||
            (s.flagi & ~K1_SKLEP_FLAGI) != 0) /* 0.22.0 (ADR 0090): known flags only */
            abort();
        for (i = 0; i < s.n; i++) {
            if (!wpis_dobry(&s, i))
                abort();
            if (s.format == 2)
                szukaj(&s, i);
        }
        if (k1_sklep_zbuduj(&s, b, sizeof b) != (size_t)s.dl || memcmp(b, data, s.dl) != 0)
            abort(); /* accepted only what builds back the same */
    }
    if (size >= 64)
        (void)k1_sklep_ta_sama_baza((const char *)data, data); /* 64 hex digits against 32 bytes */
    (void)k1_sklep_sprawdz_podpis(data, size, klucz);
    return 0;
}
