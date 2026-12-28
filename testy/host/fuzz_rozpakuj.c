/* libFuzzer harness for the reader of an application's package (src/strefa/gosc/rozpakuj.c, gzip.c, rozpakuj_deb.c;
 * 0.14.0 step 3, ADR 0070 T7; 0.32.6, ADR 0132): the package comes from its maker's site — arbitrary bytes. The input's
 * first byte chooses: 0 — the rest is a tar, packed here (so that the fuzzer reaches the tar's rules), 1 — the same for
 * a Debian package's rules, 2 — the rest is the file itself, a .tar.gz, 3 — the file itself, a .deb. Whatever the bytes:
 * no read outside them, every entry given to the receiver has a name the rules allow, a file's pieces come in order and
 * make its whole size, the room asked for is enough for them, and a package is either read whole or not at all. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gzip_proby.h"
#include "rozpakuj.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

struct granice {
    int ile, pytane;
    uint64_t poz, rozmiar, bajty, miejsce; /* the file that comes: how much came, its whole size; all the files */
};

static int miejsce(void *u, uint64_t bajty)
{
    struct granice *g = u;
    if (g->ile != 0 || g->pytane++)
        abort();
    g->miejsce = bajty;
    return 0;
}
static int sprawdz(void *u, const struct rozp_wpis *w)
{
    struct granice *g = u;
    uint8_t s = 0;
    if ((w->nazwa[0] != '\0' && !rozpakuj_nazwa_dobra(w->nazwa)) || (w->katalog && (w->dane != NULL || w->rozmiar != 0)))
        abort();
    if (w->poz == 0 ? g->poz != g->rozmiar : w->poz != g->poz || w->rozmiar != g->rozmiar)
        abort(); /* the file before did not end, or its next piece is from another place */
    if (w->dl > w->rozmiar - w->poz || (w->dl == 0 && w->rozmiar != 0))
        abort();
    for (size_t i = 0; i < w->dl; i++) /* ASan: they are there */
        s ^= w->dane[i];
    g->ile += 1 + (s == 1 && w->dl == 0);
    g->poz = w->poz + w->dl;
    g->rozmiar = w->rozmiar;
    g->bajty += w->dl;
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct granice g = { 0 };
    struct rozp_odbior o = { miejsce, sprawdz, &g };
    struct pamiec_proby m = { NULL, 0, 4096 };
    struct rozp_paczka p = { { z_pamieci, &m, 0 }, ROZP_TAR_GZ, "Discord", 1u << 20 };
    uint8_t *gz = NULL;
    int r;
    if (size < 1)
        return 0;
    if (data[0] & 1) {
        p.rodzaj = ROZP_DEB;
        p.katalog = "usr/share/spotify";
    }
    m.b = data + 1;
    m.n = size - 1;
    if ((data[0] & 2) == 0) {
        size_t n = m.n - m.n % 512, od = p.rodzaj == ROZP_DEB ? 8 + 64 + 60 : 0;
        if ((gz = calloc(1, od + n + GZIP_PROBY_DODATEK(n))) == NULL)
            return 0;
        m.n = gzip_proby(data + 1, n, gz + od);
        if (od > 0) { /* the ar around it */
            static const char nagl[] = "!<arch>\ndebian-binary   0           0     0     100644  4         `\n2.0\n"
                                       "data.tar.gz     0           0     0     100644  ";
            _Static_assert(sizeof nagl - 1 == 8 + 64 + 48, "the headers");
            memcpy(gz, nagl, sizeof nagl - 1);
            memset(gz + od - 12, ' ', 10);
            for (size_t v = m.n, c = 1000000, i = 0; c > 0; c /= 10)
                gz[od - 12 + i++] = (uint8_t)('0' + v / c % 10);
            memcpy(gz + od - 2, "`\n", 2);
            m.n += od;
        }
        m.b = gz;
    }
    p.z.n = m.n;
    r = rozpakuj(&p, &o);
    if (r != ROZP_OK && g.ile != 0) /* a bad package: nothing given */
        abort();
    if (r == ROZP_OK && (g.poz != g.rozmiar || g.pytane != 1 || g.miejsce < g.bajty))
        abort();
    free(gz);
    return 0;
}
