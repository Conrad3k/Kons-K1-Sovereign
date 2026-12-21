/* K1 — the numbers of the graphics card in Zasoby (k1_karta_pomiar.h). */
#include "k1_karta_pomiar.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* The files of each reading, the first that exists wins (k1_karta_pomiar.h). */
static const char *const K1_KARTA_PLIKI[K1_KARTA_ODCZYTY][2] = {
    [K1_KARTA_SEN] = { "gt/gt0/rc6_residency_ms", "power/rc6_residency_ms" },
    [K1_KARTA_SEN_P] = { "gt/gt0/rc6p_residency_ms", "power/rc6p_residency_ms" },
    [K1_KARTA_SEN_PP] = { "gt/gt0/rc6pp_residency_ms", "power/rc6pp_residency_ms" },
    [K1_KARTA_TAKT] = { "gt/gt0/rps_act_freq_mhz", "gt_act_freq_mhz" },
    [K1_KARTA_TAKT_NAJW] = { "gt/gt0/rps_RP0_freq_mhz", "gt_RP0_freq_mhz" },
};

int k1_karta_czytaj(int katalog, enum k1_karta_odczyt co, uint64_t *v)
{
    if (katalog < 0 || (unsigned)co >= K1_KARTA_ODCZYTY)
        return -1;
    for (int i = 0; i < 2; i++) {
        char b[32], *k;
        ssize_t n;
        int fd = openat(katalog, K1_KARTA_PLIKI[co][i], O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
        if (fd < 0)
            continue;
        n = read(fd, b, sizeof b - 1);
        close(fd);
        if (n <= 0)
            return -1;
        b[n] = '\0';
        *v = strtoull(b, &k, 10);
        return k != b && (*k == '\n' || *k == '\0') ? 0 : -1;
    }
    return -1;
}

int k1_karta_sen(int katalog, uint64_t *v)
{
    uint64_t glebszy;
    if (k1_karta_czytaj(katalog, K1_KARTA_SEN, v) != 0)
        return -1;
    if (k1_karta_czytaj(katalog, K1_KARTA_SEN_P, &glebszy) == 0)
        *v += glebszy;
    if (k1_karta_czytaj(katalog, K1_KARTA_SEN_PP, &glebszy) == 0)
        *v += glebszy;
    return 0;
}

int32_t k1_karta_obciazenie(uint64_t rc6_ms0, uint64_t rc6_ms1, double dt_s)
{
    double spi, ms = dt_s * 1000.0;
    if (!(ms >= 1.0) || rc6_ms1 < rc6_ms0)
        return -1;
    spi = (double)(rc6_ms1 - rc6_ms0); /* the counter's steps and our clock are not one: never below 0 % */
    if (spi > ms)
        spi = ms;
    return (int32_t)(1000.0 - spi * 1000.0 / ms + 0.5);
}

int32_t k1_karta_moc_mw(uint64_t e0_uj, uint64_t e1_uj, uint64_t zakres_uj, double dt_s)
{
    uint64_t d;
    double mw;
    if (!(dt_s >= 0.001))
        return -1;
    if (e1_uj >= e0_uj)
        d = e1_uj - e0_uj;
    else if (zakres_uj > 0 && e0_uj <= zakres_uj)
        d = zakres_uj - e0_uj + e1_uj; /* the counter wrapped */
    else
        return -1;
    mw = (double)d / 1000.0 / dt_s;
    return mw > (double)K1_MOC_MAKS_MW ? -1 : (int32_t)(mw + 0.5);
}

int k1_karta_amd_takt(const char *tekst, uint64_t *akt, uint64_t *najw)
{
    int jest = 0, wiersze = 0;
    *najw = 0;
    while (tekst != NULL && *tekst != '\0') {
        char *k;
        uint64_t mhz;
        strtoull(tekst, &k, 10); /* the level's number */
        if (k == tekst || k[0] != ':' || k[1] != ' ')
            return -1;
        tekst = k + 2;
        mhz = strtoull(tekst, &k, 10);
        if (k == tekst || mhz > K1_KARTA_MHZ_MAKS || (k[0] != 'M' && k[0] != 'm') || k[1] != 'h' || k[2] != 'z')
            return -1;
        k += 3;
        while (*k == ' ')
            k++;
        if (*k == '*') {
            *akt = mhz, jest = 1;
            k++;
        }
        if (*k != '\n' && *k != '\0')
            return -1;
        if (mhz > *najw)
            *najw = mhz;
        wiersze++;
        tekst = *k == '\n' ? k + 1 : k;
    }
    return jest && wiersze > 0 ? 0 : -1;
}

int k1_karta_uspiona(int katalog)
{
    char b[32];
    int fd;
    ssize_t n;
    if (katalog < 0)
        return 0;
    fd = openat(katalog, "device/power/runtime_status", O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return 0;
    n = read(fd, b, sizeof b - 1);
    close(fd);
    if (n <= 0)
        return 0;
    b[n] = '\0';
    return strncmp(b, "suspended", 9) == 0 && (b[9] == '\n' || b[9] == '\0');
}

/* The parts of an amdgpu card as its fdinfo names them (amdgpu_ip_name); UVD and VCN both say "dec" — added together. */
static const char *const K1_KARTA_SILNIKI_NAZWY[K1_KARTA_SILNIKI] = { "gfx", "compute", "dma", "dec",
                                                                       "enc", "enc_1", "jpeg", "vpe" };

/* The value of key `klucz` in the text ("<klucz>:<tabs or spaces><value>"), or NULL. */
static const char *wartosc(const char *tekst, const char *klucz)
{
    size_t d = strlen(klucz);
    for (const char *w = tekst; w != NULL && *w; w = strchr(w, '\n'), w = w ? w + 1 : NULL)
        if (strncmp(w, klucz, d) == 0 && w[d] == ':') {
            w += d + 1;
            while (*w == ' ' || *w == '\t')
                w++;
            return w;
        }
    return NULL;
}

int k1_karta_fdinfo(const char *tekst, const char *pdev, struct k1_karta_praca *p)
{
    const char *v = wartosc(tekst, "drm-pdev"), *id_t = wartosc(tekst, "drm-client-id");
    size_t d = strlen(pdev);
    char *k;
    uint64_t id;
    if (v == NULL || id_t == NULL || d == 0 || strncmp(v, pdev, d) != 0 || (v[d] != '\n' && v[d] != '\0'))
        return 0;
    id = strtoull(id_t, &k, 10);
    if (k == id_t || p->n >= K1_KARTA_KLIENCI)
        return 0;
    for (int i = 0; i < p->n; i++)
        if (p->k[i].id == id) /* the same open file in two places (a dup): once */
            return 0;
    memset(&p->k[p->n], 0, sizeof p->k[p->n]);
    p->k[p->n].id = id;
    for (int s = 0; s < K1_KARTA_SILNIKI; s++) {
        char klucz[32];
        uint64_t ns;
        snprintf(klucz, sizeof klucz, "drm-engine-%s", K1_KARTA_SILNIKI_NAZWY[s]);
        for (const char *w = tekst; (w = strstr(w, klucz)) != NULL; w += strlen(klucz)) {
            const char *x = w + strlen(klucz);
            if ((w != tekst && w[-1] != '\n') || *x != ':')
                continue;
            while (*++x == ' ' || *x == '\t')
                ;
            ns = strtoull(x, &k, 10);
            if (k != x && strncmp(k, " ns", 3) == 0)
                p->k[p->n].ns[s] += ns;
        }
    }
    p->n++;
    return 1;
}

int32_t k1_karta_obciazenie_pracy(const struct k1_karta_praca *p0, const struct k1_karta_praca *p1, double dt_s)
{
    double najw = 0;
    if (!(dt_s > 0))
        return -1;
    for (int s = 0; s < K1_KARTA_SILNIKI; s++) {
        uint64_t suma = 0;
        for (int i = 0; i < p1->n; i++) {
            uint64_t przed = 0;
            for (int j = 0; j < p0->n; j++)
                if (p0->k[j].id == p1->k[i].id)
                    przed = p0->k[j].ns[s];
            if (p1->k[i].ns[s] > przed)
                suma += p1->k[i].ns[s] - przed;
        }
        if ((double)suma > najw)
            najw = (double)suma;
    }
    najw = najw / (dt_s * 1e9) * 1000.0 + 0.5;
    return najw >= 1000.0 ? 1000 : (int32_t)najw;
}
