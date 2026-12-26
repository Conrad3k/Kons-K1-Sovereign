/* K1 dzwiek — one client's stream: its ring and its rate (0.30.0, ADR 0118; the ring from klienci.c).
 *
 * The service counts the ring's frames itself (k1_dzw_pierscien) and copies them out before use: the client may write at
 * any time. A stream at the card's rate goes into the sum as it is, sample for sample. Another is brought to the card's
 * rate by the filter of the music decoder (k1_przelicz.c), a period at a time: exactly as many frames are taken from the
 * ring as the next period of the card needs. When the card's rate changes, the filter starts anew. */
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "dzwiek.h"
#include "k1_dzw_tor.h"
#include "k1_log.h"
#include "k1_przelicz.h"

/* The most frames one period can need: 192 kHz to a period of 1024 at 48 kHz, and the filter's first half beside them */
#define WEJSCIE_MAKS (K1_DZW_OKRES_MAKS + 1024u)

/* Exactly the ring's size in its format and rate, sealed against shrinking and growing (a shrunk ring would end us with
 * SIGBUS). */
int strumien_otworz(struct strumien *s, int fd, int format, int hz)
{
    size_t bajty = k1_dzw_pierscien_bajty(format, hz);
    struct stat st;
    int pieczecie = fcntl(fd, F_GET_SEALS);
    void *m;
    if (s->pierscien != NULL || fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || bajty == 0 ||
        (uint64_t)st.st_size != bajty || pieczecie < 0 ||
        (pieczecie & (F_SEAL_SHRINK | F_SEAL_GROW)) != (F_SEAL_SHRINK | F_SEAL_GROW))
        return -1;
    m = mmap(NULL, bajty, PROT_READ, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED)
        return -1;
    memset(s, 0, sizeof *s);
    s->pierscien = m;
    s->format = format;
    s->hz = hz;
    k1_dzw_pierscien_start(&s->p, hz);
    return 0;
}

void strumien_zamknij(struct strumien *s)
{
    if (s->pierscien != NULL)
        munmap((void *)(uintptr_t)s->pierscien, k1_dzw_pierscien_bajty(s->format, s->hz));
    k1_przelicz_usun(s->prz);
    memset(s, 0, sizeof *s);
}

/* The filter to the card's rate: the one there is, or a new one (the card changed). */
static struct k1_przelicz *przelicznik(struct strumien *s, int hz)
{
    if (s->prz != NULL && s->prz_hz == hz)
        return s->prz;
    k1_przelicz_usun(s->prz);
    s->prz = s->hz == hz ? NULL : k1_przelicz_nowe((uint32_t)s->hz, (uint32_t)hz);
    s->prz_hz = hz;
    if (s->prz == NULL && s->hz != hz)
        k1_log(TAG, "strumień %d Hz na karcie %d Hz: brak pamięci — cisza", s->hz, hz);
    return s->prz;
}

uint32_t strumien_okres(struct strumien *s, float *suma, uint32_t ramki, int hz, float wzm, unsigned long *zle)
{
    static uint8_t kopia[WEJSCIE_MAKS * K1_DZW_RAMKA_MAKS];
    static float wej[WEJSCIE_MAKS * K1_DZW_KANALY], wyj[K1_DZW_OKRES_MAKS * K1_DZW_KANALY];
    struct k1_przelicz *prz = przelicznik(s, hz);
    uint32_t ramka = k1_dzw_ramka_bajty(s->format), n;
    size_t potrzeba = ramki, dalo;
    if (s->hz == hz) {
        n = k1_dzw_pobierz(&s->p, s->pierscien, ramka, kopia, ramki);
        *zle += k1_dzw_dodaj(suma, kopia, s->format, n, wzm);
        s->dograny = s->zamyka && k1_dzw_czeka(&s->p) == 0;
        return n;
    }
    if (prz != NULL)
        potrzeba = k1_przelicz_potrzeba(prz, ramki);
    if (potrzeba > WEJSCIE_MAKS)
        potrzeba = WEJSCIE_MAKS;
    n = k1_dzw_pobierz(&s->p, s->pierscien, ramka, kopia, (uint32_t)potrzeba);
    if (prz == NULL) { /* no memory for the filter: silence, at about its pace */
        s->dograny = s->zamyka && k1_dzw_czeka(&s->p) == 0;
        return n;
    }
    memset(wej, 0, (size_t)n * K1_DZW_KANALY * sizeof *wej);
    *zle += k1_dzw_dodaj(wej, kopia, s->format, n, 1.0f); /* checked before the filter: finite, within ±1.0 */
    dalo = k1_przelicz(prz, wej, n, wyj, ramki);
    if (s->zamyka && k1_dzw_czeka(&s->p) == 0 && dalo < ramki) {
        dalo += k1_przelicz_koncz(prz, wyj + dalo * K1_DZW_KANALY, ramki - dalo);
        s->dograny = dalo < ramki;
    }
    for (size_t i = 0; i < dalo * K1_DZW_KANALY; i++)
        suma[i] += wyj[i] * wzm;
    return n;
}
