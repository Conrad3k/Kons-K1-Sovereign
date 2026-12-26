/* K1 przybornik — the spare characters (0.31.0, ADR 0123): see k1_znaki.h. */
#include "k1_znaki_rys.h"

#include <math.h>
#include <sys/mman.h>
#include <sys/stat.h>

#include "k1_rysuj_wew.h"

static const uint8_t *plik;
static size_t dl_pliku;

static int tablica_dobra(const struct k1_znaki_tablica *t, size_t n)
{
    return t->od % 4 == 0 && t->od <= n && t->n <= (n - t->od) / sizeof(struct k1_znak);
}

int k1_znaki_sprawdz(const uint8_t *p, size_t n)
{
    const struct k1_znaki_nagl *g = (const void *)p;
    if (n < sizeof *g || n > K1_ZNAKI_MAKS || (uintptr_t)p % 4 != 0 || g->znak != K1_ZNAKI_ZNAK || g->rozmiar != n)
        return 0;
    for (int s = 0; s < K1_SKALE_LICZBA; s++)
        for (int c = 0; c < K1_ZNAKI_STYLE; c++)
            if (!tablica_dobra(&g->dokladne[s][c], n))
                return 0;
    return tablica_dobra(&g->wspolne, n);
}

void k1_znaki_ustaw(const uint8_t *p, size_t n)
{
    plik = p;
    dl_pliku = p != NULL ? n : 0;
}

int k1_znaki_z_fd(int fd)
{
    struct stat st;
    void *p = MAP_FAILED;
    if (fstat(fd, &st) == 0 && st.st_size > 0 && st.st_size <= (off_t)K1_ZNAKI_MAKS)
        p = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (p == MAP_FAILED)
        return -1;
    if (!k1_znaki_sprawdz(p, (size_t)st.st_size)) {
        munmap(p, (size_t)st.st_size);
        return -1;
    }
    if (plik != NULL) /* the same file once more (a restarted ekran) */
        munmap((void *)(uintptr_t)plik, dl_pliku);
    k1_znaki_ustaw(p, (size_t)st.st_size);
    return 0;
}

/* The bytes of a row of the picture. */
static size_t bajty_wiersza(const struct k1_znak *z)
{
    return z->rodzaj == K1_ZN_KOLOR ? z->szer * 4u : z->rodzaj == K1_ZN_WZOR ? (z->szer + 1u) / 2 : z->szer;
}

static const struct k1_znak *w_tablicy(const struct k1_znaki_tablica *t, uint32_t kod)
{
    const struct k1_znak *z = (const void *)(plik + t->od);
    uint32_t lo = 0, hi = t->n;
    while (lo < hi) {
        uint32_t m = lo + (hi - lo) / 2;
        if (z[m].kod == kod) {
            z += m;
            return z->rodzaj <= K1_ZN_KOLOR && z->dane <= dl_pliku && bajty_wiersza(z) * z->wys <= dl_pliku - z->dane ? z : NULL;
        }
        if (z[m].kod < kod)
            lo = m + 1;
        else
            hi = m;
    }
    return NULL;
}

const struct k1_znak *k1_znaki_szukaj(int skala, enum k1_cz cz, uint32_t kod)
{
    const struct k1_znaki_nagl *g = (const void *)plik;
    const struct k1_znak *z;
    if (plik == NULL || skala < 0 || skala >= K1_SKALE_LICZBA || cz >= K1_ZNAKI_STYLE)
        return NULL;
    z = w_tablicy(&g->dokladne[skala][cz], kod);
    if (z != NULL)
        return z->rodzaj == K1_ZN_DOKLADNY ? z : NULL;
    z = w_tablicy(&g->wspolne, kod);
    return z != NULL && z->rodzaj != K1_ZN_DOKLADNY ? z : NULL;
}

/* A picture made for this size: as the letters of the fonts. */
static void dokladny(struct k1_obraz *o, const struct k1_znak *z, int32_t x, int32_t y, uint32_t kolor)
{
    for (int32_t j = 0; j < z->wys; j++) {
        int32_t py = y - z->gora + j;
        if (py < 0 || py >= (int32_t)o->wys)
            continue;
        for (int32_t i = 0; i < z->szer; i++) {
            int32_t px = x + z->lewo + i;
            uint32_t a, *d;
            if (px < 0 || px >= (int32_t)o->szer)
                continue;
            a = plik[z->dane + (uint32_t)j * z->szer + (uint32_t)i];
            d = &o->px[(size_t)py * o->krok + (size_t)px];
            if (a)
                *d = mieszaj(*d, kolor, a + (a >> 7));
        }
    }
}

/* What a drawn pixel takes from a line of the pattern: `ile` of its pixels from `od`, each with its share of the drawn one. */
#define UDZIALY 16
struct udzial {
    int32_t od, ile;
    float w[UDZIALY];
};

/* The drawn pixel `i` of a line whose pattern (n px, `skala` drawn px each) starts at `start`. */
static struct udzial udzial(int32_t i, float start, float skala, int32_t n)
{
    struct udzial u = { 0, 0, { 0 } };
    float a = ((float)i - start) / skala, b = ((float)i + 1 - start) / skala;
    a = a < 0 ? 0 : a;
    b = b > (float)n ? (float)n : b;
    if (b <= a)
        return u;
    u.od = (int32_t)a;
    for (int32_t k = u.od; k < n && (float)k < b && u.ile < UDZIALY; k++)
        u.w[u.ile++] = (fminf(b, (float)k + 1) - fmaxf(a, (float)k)) * skala;
    return u;
}

/* The pattern's pixels under a drawn one, by their shares: premultiplied ARGB, or the coverage in every channel. */
static uint32_t probka(const struct k1_znak *z, const struct udzial *ux, const struct udzial *uy)
{
    size_t krok = bajty_wiersza(z);
    float s[4] = { 0, 0, 0, 0 };
    uint32_t w = 0;
    for (int32_t j = 0; j < uy->ile; j++) {
        const uint8_t *r = plik + z->dane + (size_t)(uy->od + j) * krok;
        for (int32_t i = 0; i < ux->ile; i++) {
            int32_t k = ux->od + i;
            float u = ux->w[i] * uy->w[j];
            if (z->rodzaj == K1_ZN_WZOR) {
                s[0] += u * 17.0f * (float)(k % 2 == 0 ? r[k / 2] >> 4 : r[k / 2] & 15);
                continue;
            }
            for (int c = 0; c < 4; c++)
                s[c] += u * (float)r[k * 4 + c];
        }
    }
    if (z->rodzaj == K1_ZN_WZOR)
        return (uint32_t)ogr(s[0] + 0.5f, 0, 255);
    for (int c = 3; c >= 0; c--) /* the bytes B, G, R, A */
        w = w << 8 | (uint32_t)ogr(s[c] + 0.5f, 0, 255);
    return w;
}

void k1_znaki_rysuj(struct k1_obraz *o, const struct k1_znak *z, int32_t x, int32_t y, float em, uint32_t kolor)
{
    float skala = em / K1_ZNAKI_EM, x0 = (float)x + (float)z->lewo * skala, y0 = (float)y - (float)z->gora * skala;
    struct udzial ux[128];
    int32_t a, b, c, d;
    if (z->rodzaj == K1_ZN_DOKLADNY) {
        dokladny(o, z, x, y, kolor);
        return;
    }
    if (skala < 0.2f || skala > 4 || !k1_rw_ramka(o, x0, y0, x0 + (float)z->szer * skala, y0 + (float)z->wys * skala, &a, &b, &c, &d))
        return;
    if (c - a > 128)
        c = a + 128;
    for (int32_t i = a; i < c; i++)
        ux[i - a] = udzial(i, x0, skala, z->szer);
    for (int32_t j = b; j < d; j++) {
        struct udzial uy = udzial(j, y0, skala, z->wys);
        uint32_t *r = o->px + (size_t)j * o->krok, alfa = kolor >> 24;
        for (int32_t i = a; i < c; i++) {
            uint32_t p = probka(z, &ux[i - a], &uy);
            if (p == 0)
                continue;
            r[i] = z->rodzaj == K1_ZN_WZOR ? mieszaj(r[i], kolor, p + (p >> 7)) : mieszaj(r[i], p, alfa + (alfa >> 7));
        }
    }
}
