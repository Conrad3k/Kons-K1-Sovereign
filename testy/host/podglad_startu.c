/* K1 — the start screen of a session's window (src/strefa/ekran_startu.c) as the VMM draws it, on the host: a PPM on stdout.
 *   podglad_startu W H strefa ciemny skala czas_ms pobieranie bez_sieci [angielski]
 * Also a check: the ring drawn again in place (as every next frame) is the ring drawn with the whole window. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ekran_startu.h"
#include "k1_jezyk.h"
#include "k1_uslugi.h"

int main(int argc, char **argv)
{
    long a[9] = { 1024, 640, 2, 0, 100, 300, -1, 0, 0 };
    for (int i = 1; i < argc && i < 10; i++)
        a[i - 1] = strtol(argv[i], NULL, 10);
    const struct k1_strefa_opis *z = k1_strefa((int)a[2]);
    size_t n = (size_t)a[0] * (size_t)a[1];
    uint32_t *caly = calloc(n, 4), *dalej = calloc(n, 4);
    int32_t zm[4];
    if (z == NULL || caly == NULL || dalej == NULL)
        return 1;
    k1_jezyk_ustaw((int)a[8]);
    struct k1_obraz o = { caly, (uint32_t)a[0], (uint32_t)a[1], (uint32_t)a[0] }, d = o;
    struct ekran_startu e = { .ciemny = (int)a[3], .ikona = z->ikona, .kolor = z->kolor, .tytul = k1_t(z->tytul),
                              .sesja = k1_t(z->sesja), .pobieranie = (int)a[6], .bez_sieci = (int)a[7],
                              .t = 0.1, .skala = (int)a[4] };
    d.px = dalej;
    ekran_startu_rysuj(&d, &e, 1, zm);
    e.t = (double)a[5] / 1000.0;
    ekran_startu_rysuj(&o, &e, 1, zm);
    ekran_startu_rysuj(&d, &e, 0, zm);
    if (memcmp(caly, dalej, n * 4) != 0 || zm[0] < 0 || zm[1] < 0 || zm[2] <= 0 || zm[3] <= 0) {
        fprintf(stderr, "podglad_startu: następna klatka różni się od całej\n");
        return 1;
    }
    printf("P6\n%ld %ld\n255\n", a[0], a[1]);
    for (size_t i = 0; i < n; i++) {
        unsigned char rgb[3] = { (unsigned char)(caly[i] >> 16), (unsigned char)(caly[i] >> 8), (unsigned char)caly[i] };
        fwrite(rgb, 1, 3, stdout);
    }
    free(caly);
    free(dalej);
    return 0;
}
