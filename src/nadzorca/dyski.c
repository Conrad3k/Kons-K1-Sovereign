/* K1 nadzorca — disks for the installer. See dyski.h. */
#include "dyski.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "k1_io.h"
#include "k1_komunikat.h"

static int liczba(const char *sciezka, unsigned long long *v)
{
    char buf[32], *e;
    if (k1_czytaj_plik(AT_FDCWD, sciezka, buf, sizeof buf) < 0 || buf[0] < '0' || buf[0] > '9')
        return -1;
    *v = strtoull(buf, &e, 10);
    return *e == '\0' || *e == '\n' ? 0 : -1;
}

static int dobra_nazwa(const char *n)
{
    size_t i, l = strlen(n);
    if (l == 0 || l >= 32)
        return 0;
    for (i = 0; i < l; i++)
        if (!((n[i] >= 'a' && n[i] <= 'z') || (n[i] >= '0' && n[i] <= '9')))
            return 0;
    return 1;
}

/* An SD card, whole or its partition: the kernel says what kind of card "mmcblk0" is — "SD", or "MMC" for eMMC. */
static int karta_sd(const char *sys, const char *nazwa)
{
    char p[320], b[16];
    if (strncmp(nazwa, "mmcblk", 6) != 0)
        return 0;
    snprintf(p, sizeof p, "%s/class/block/%s/device/type", sys, nazwa);
    if (k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) <= 0) {
        snprintf(p, sizeof p, "%s/class/block/%s/../device/type", sys, nazwa); /* a partition: its disk is above it */
        if (k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) <= 0)
            return 0;
    }
    return strncmp(b, "SD", 2) == 0;
}

int k1_dysk_wymienny(const char *sys, const char *nazwa)
{
    char sciezka[320], cel[512];
    ssize_t n;
    snprintf(sciezka, sizeof sciezka, "%s/class/block/%s", sys, nazwa);
    n = readlink(sciezka, cel, sizeof cel - 1);
    if (n <= 0)
        return 0;
    cel[n] = '\0';
    return strstr(cel, "/usb") != NULL || karta_sd(sys, nazwa);
}

/* The disk a partition belongs to: the directory above it in its sysfs path. */
static int rodzic(const char *sys, const char *nazwa, char *out, size_t n)
{
    char sciezka[320], cel[512], *k, *p;
    ssize_t r;
    snprintf(sciezka, sizeof sciezka, "%s/class/block/%s", sys, nazwa);
    r = readlink(sciezka, cel, sizeof cel - 1);
    if (r <= 0)
        return -1;
    cel[r] = '\0';
    k = strrchr(cel, '/');
    if (k == NULL)
        return -1;
    *k = '\0';
    p = strrchr(cel, '/');
    p = p ? p + 1 : cel;
    if (!dobra_nazwa(p) || strlen(p) >= n)
        return -1;
    memcpy(out, p, strlen(p) + 1); /* checked: shorter than n */
    return 0;
}

static int porownaj(const void *a, const void *b)
{
    return strcmp(((const struct k1_dysk *)a)->nazwa, ((const struct k1_dysk *)b)->nazwa);
}

/* Not a disk of the computer: K1's own images (loop, dm), memory, an optical drive. */
static int nie_dysk(const char *n)
{
    static const char *const poza[] = { "loop", "ram", "zram", "sr", "md", "dm" };
    for (size_t i = 0; i < sizeof poza / sizeof poza[0]; i++)
        if (strncmp(n, poza[i], strlen(poza[i])) == 0)
            return 1;
    return !dobra_nazwa(n);
}

int k1_dyski_skanuj(const char *sys, struct k1_dyski *w)
{
    char katalog[256];
    DIR *d;
    struct dirent *de;
    int zrodel = 0, i;

    memset(w, 0, sizeof *w);
    snprintf(katalog, sizeof katalog, "%s/class/block", sys);
    d = opendir(katalog);
    if (d == NULL)
        return -1;
    /* 1. whole disks */
    while ((de = readdir(d)) != NULL && w->n < K1_DYSKI_MAKS) {
        char sciezka[600];
        unsigned long long sektory, sektor;
        struct k1_dysk *k = &w->d[w->n];
        const char *n = de->d_name;
        if (nie_dysk(n))
            continue;
        snprintf(sciezka, sizeof sciezka, "%s/%s/partition", katalog, n);
        if (access(sciezka, F_OK) == 0 || k1_dysk_wymienny(sys, n))
            continue;
        snprintf(sciezka, sizeof sciezka, "%s/%s/size", katalog, n);
        if (liczba(sciezka, &sektory) != 0 || sektory * 512ull < (1ull << 30))
            continue;
        snprintf(sciezka, sizeof sciezka, "%s/%s/queue/logical_block_size", katalog, n);
        if (liczba(sciezka, &sektor) != 0 || (sektor != 512 && sektor != 4096))
            continue;
        snprintf(k->nazwa, sizeof k->nazwa, "%.31s", n);
        k->bajty = sektory * 512ull; /* sysfs "size" is always in 512-byte units */
        k->sektor = (int)sektor;
        k->rodzaj = strncmp(n, "sd", 2) == 0     ? K1_DYSK_SATA
                    : strncmp(n, "nvme", 4) == 0 ? K1_DYSK_NVME
                    : strncmp(n, "vd", 2) == 0   ? K1_DYSK_VIRTIO
                                                 : K1_DYSK_INNY;
        w->n++;
    }
    /* 2. partitions named K1-EFI / K1-DANE: on our disks, or the system on a USB stick */
    rewinddir(d);
    while ((de = readdir(d)) != NULL) {
        char sciezka[600], buf[512], dysk[32];
        int efi, dane;
        if (!dobra_nazwa(de->d_name))
            continue;
        snprintf(sciezka, sizeof sciezka, "%s/%s/uevent", katalog, de->d_name);
        if (k1_czytaj_plik(AT_FDCWD, sciezka, buf, sizeof buf) < 0)
            continue;
        efi = strstr(buf, "\nPARTNAME=K1-EFI\n") != NULL;
        dane = strstr(buf, "\nPARTNAME=K1-DANE\n") != NULL;
        if (!efi && !dane)
            continue;
        if (efi && k1_dysk_wymienny(sys, de->d_name)) {
            if (zrodel < K1_ZRODLA_MAKS)
                snprintf(w->zrodla[zrodel], sizeof w->zrodla[0], "%.31s", de->d_name);
            zrodel++;
            continue;
        }
        if (rodzic(sys, de->d_name, dysk, sizeof dysk) != 0)
            continue;
        for (i = 0; i < w->n; i++)
            if (strcmp(w->d[i].nazwa, dysk) == 0)
                snprintf(efi ? w->d[i].efi : w->d[i].dane, sizeof w->d[i].efi, "%.31s", de->d_name);
    }
    closedir(d);
    w->zrodel = zrodel;
    if (zrodel == 1) /* two K1 sticks: which one to copy says inst_skanuj (inst_dyski.c) */
        memcpy(w->zrodlo, w->zrodla[0], sizeof w->zrodlo);
    qsort(w->d, (size_t)w->n, sizeof w->d[0], porownaj);
    return 0;
}

uint64_t k1_dyski_znak(const char *sys)
{
    char katalog[256];
    DIR *d;
    struct dirent *de;
    uint64_t znak = 0;
    snprintf(katalog, sizeof katalog, "%s/class/block", sys);
    d = opendir(katalog);
    while (d != NULL && (de = readdir(d)) != NULL) {
        static const char *const pliki[] = { "uevent", "size" };
        uint64_t h = 0xcbf29ce484222325ull; /* FNV-1a; the sum does not depend on readdir's order */
        if (nie_dysk(de->d_name))
            continue;
        for (size_t i = 0; i < 2; i++) {
            char p[600], b[512] = "";
            snprintf(p, sizeof p, "%s/%s/%s", katalog, de->d_name, pliki[i]);
            if (k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) < 0)
                b[0] = '\0';
            for (const char *c = b; *c != '\0'; c++)
                h = (h ^ (unsigned char)*c) * 0x100000001b3ull;
        }
        znak += h;
    }
    if (d != NULL)
        closedir(d);
    return znak;
}

/* Whether a partition of disk `dysk` is named K1-EFI or K1-DANE. */
static int ma_partycje_k1(const char *sys, const char *dysk)
{
    char katalog[256];
    DIR *d;
    struct dirent *de;
    int jest = 0;
    snprintf(katalog, sizeof katalog, "%s/class/block", sys);
    d = opendir(katalog);
    while (d != NULL && !jest && (de = readdir(d)) != NULL) {
        char sciezka[600], buf[512], r[32];
        if (!dobra_nazwa(de->d_name) || rodzic(sys, de->d_name, r, sizeof r) != 0 || strcmp(r, dysk) != 0)
            continue;
        snprintf(sciezka, sizeof sciezka, "%s/%s/uevent", katalog, de->d_name);
        if (k1_czytaj_plik(AT_FDCWD, sciezka, buf, sizeof buf) > 0 &&
            (strstr(buf, "\nPARTNAME=K1-EFI\n") != NULL || strstr(buf, "\nPARTNAME=K1-DANE\n") != NULL))
            jest = 1;
    }
    if (d != NULL)
        closedir(d);
    return jest || d == NULL;
}

static int wczesniejszy(const void *a, const void *b)
{
    return strcmp(((const struct k1_pendrive *)a)->nazwa, ((const struct k1_pendrive *)b)->nazwa);
}

int k1_pendrive_spis(const char *sys, struct k1_pendrive *w, int maks)
{
    char katalog[256];
    struct k1_pendrive jeden;
    DIR *d;
    struct dirent *de;
    int n = 0;
    snprintf(katalog, sizeof katalog, "%s/class/block", sys);
    d = opendir(katalog);
    while (d != NULL && (de = readdir(d)) != NULL) {
        char sciezka[600];
        unsigned long long sektory, kolejny = 0;
        const char *nazwa = de->d_name;
        if (!dobra_nazwa(nazwa) || (strncmp(nazwa, "sd", 2) != 0 && strncmp(nazwa, "mmcblk", 6) != 0) ||
            !k1_dysk_wymienny(sys, nazwa))
            continue;
        snprintf(sciezka, sizeof sciezka, "%s/%s/partition", katalog, nazwa);
        if (access(sciezka, F_OK) == 0)
            continue; /* a partition: czytnik gets the whole stick and reads its table itself */
        snprintf(sciezka, sizeof sciezka, "%s/%s/size", katalog, nazwa);
        if (liczba(sciezka, &sektory) != 0 || sektory == 0 || ma_partycje_k1(sys, nazwa))
            continue; /* a card reader without a card; a K1 stick */
        snprintf(sciezka, sizeof sciezka, "%s/%s/diskseq", katalog, nazwa);
        if (liczba(sciezka, &kolejny) != 0)
            kolejny = 0;
        jeden = (struct k1_pendrive){ "", sektory * 512, kolejny };
        snprintf(jeden.nazwa, sizeof jeden.nazwa, "%.31s", nazwa);
        if (n < maks)
            w[n++] = jeden;
        else if (maks > 0 && wczesniejszy(&jeden, &w[maks - 1]) < 0)
            w[maks - 1] = jeden; /* readdir has no order: the first ones by name stay */
        else
            continue;
        qsort(w, (size_t)n, sizeof *w, wczesniejszy);
    }
    if (d != NULL)
        closedir(d);
    return n;
}

int k1_pendrive_znajdz(const char *sys, char out[32])
{
    struct k1_pendrive p;
    int n = k1_pendrive_spis(sys, &p, 1);
    memset(out, 0, 32);
    if (n > 0)
        memcpy(out, p.nazwa, sizeof p.nazwa);
    return n > 0;
}

int k1_czesc_opis(const char *sys, const char *czesc, struct k1_czesc *c)
{
    char p[320];
    unsigned long long numer, od, dl, dysk, sektor;
    memset(c, 0, sizeof *c);
    if (!dobra_nazwa(czesc) || rodzic(sys, czesc, c->dysk, sizeof c->dysk) != 0)
        return -1;
    snprintf(p, sizeof p, "%s/class/block/%s/partition", sys, czesc);
    if (liczba(p, &numer) != 0)
        return -1;
    snprintf(p, sizeof p, "%s/class/block/%s/start", sys, czesc);
    if (liczba(p, &od) != 0)
        return -1;
    snprintf(p, sizeof p, "%s/class/block/%s/size", sys, czesc);
    if (liczba(p, &dl) != 0)
        return -1;
    snprintf(p, sizeof p, "%s/class/block/%s/size", sys, c->dysk);
    if (liczba(p, &dysk) != 0)
        return -1;
    snprintf(p, sizeof p, "%s/class/block/%s/queue/logical_block_size", sys, c->dysk);
    if (liczba(p, &sektor) != 0 || (sektor != 512 && sektor != 4096) || numer < 1 || numer > 128 || dl == 0 ||
        od > dysk || dl > dysk - od || (od * 512) % sektor != 0 || (dl * 512) % sektor != 0 || (dysk * 512) % sektor != 0)
        return -1;
    c->numer = (int)numer;
    c->sektor = (int)sektor;
    c->od_512 = od;
    c->dl_512 = dl;
    c->dysk_512 = dysk;
    return 0;
}
