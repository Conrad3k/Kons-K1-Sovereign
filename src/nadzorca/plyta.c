/* K1 nadzorca — K1's disc as a source of the system (0.33.6, ADR 0136, #205). Part of nadzorca (see main.c).
 *
 * The ISO carries the whole system like the stick's image does, but a disc has no partitions: the ISO says where the parts of its
 * K1-EFI lie (k1_plyta.h; zwiadowca reads the block in its cage, the answer is checked here field by field). Here they become
 * one read-only block device with device-mapper — "linear" over the parts, "zero" between them — which everything that
 * reads the K1-EFI of a stick reads in the same way: the Instalator and Ustawienia → Aktualizacje as their source, ladowacz's
 * sterowniki.img and the zone images (obraz_strefy.c). Nothing in it is trusted more than on a stick: manifests, digests, dm-verity.
 * Media: a CD/DVD drive (also the virtual one of a virtual machine) and a stick or card onto which the ISO was written. A drive
 * is asked first whether a disc lies in it, so that an open one is not pulled in.
 * The device stays until its medium goes: the zones started from it read it all the time. */
#include "nadzorca.h"
#include "dyski.h"
#include "k1_plyta.h"
#include "k1_verity.h"

#include <linux/cdrom.h>
#include <sys/ioctl.h>
#include <sys/sysmacros.h>

static struct {
    char dysk[32], wezel[32], nazwa_dm[32]; /* the medium, its K1-EFI ("dm-N") and that one's name in device-mapper */
    uint64_t kolejny;                       /* the kernel's number of the medium: another one under the same name differs */
} plyta;
static unsigned licznik;

static uint64_t kolejny(const char *dysk)
{
    char p[128], b[32];
    snprintf(p, sizeof p, SYS "/class/block/%s/diskseq", dysk);
    return k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) > 0 ? strtoull(b, NULL, 10) + 1 : 0; /* 0: no such disk */
}

/* 1: a disc lies in the drive and it is ready. O_NONBLOCK: a question to the drive, the disc is not touched. */
static int plyta_w_napedzie(const char *naped)
{
    int fd = otworz_urzadzenie(naped, O_RDONLY | O_NONBLOCK), stan;
    if (fd < 0)
        return 0;
    stan = ioctl(fd, CDROM_DRIVE_STATUS, CDSL_CURRENT);
    close(fd);
    return stan == CDS_DISC_OK || stan == CDS_NO_INFO;
}

/* The device over the parts `p` of medium `dysk`: 0, or -1 (logged). */
static int zloz(const char *dysk, const struct k1_plyta *p)
{
    struct k1_dm_cel c[2 * K1_PLYTA_CZESCI + 1];
    char sciezka[96], wezel[64];
    const char *pref = DEV "/";
    struct stat st;
    uint64_t poz = 0;
    int k = 0;
    snprintf(sciezka, sizeof sciezka, DEV "/%s", dysk);
    if (stat(sciezka, &st) != 0 || !S_ISBLK(st.st_mode))
        return -1;
    for (uint32_t i = 0; i < p->n; i++) {
        uint64_t od = p->c[i].od / 512, dl = p->c[i].dl / 512;
        if (od > poz)
            c[k++] = (struct k1_dm_cel){ poz, od - poz, "zero", "" };
        c[k] = (struct k1_dm_cel){ od, dl, "linear", "" };
        snprintf(c[k].parametry, sizeof c[k].parametry, "%u:%u %llu", major(st.st_rdev), minor(st.st_rdev),
                 (unsigned long long)(p->c[i].poz / 512));
        k++;
        poz = od + dl;
    }
    if (poz < p->bajty / 512)
        c[k++] = (struct k1_dm_cel){ poz, p->bajty / 512 - poz, "zero", "" };
    snprintf(plyta.nazwa_dm, sizeof plyta.nazwa_dm, "k1-plyta-%u", licznik++);
    if (k1_dm_utworz(DEV, plyta.nazwa_dm, c, k, 1, wezel, sizeof wezel) != 0) {
        k1_log(TAG, "płyta z K1 (%s): urządzenie nieudane (%s)", dysk, strerror(errno));
        return -1;
    }
    snprintf(plyta.wezel, sizeof plyta.wezel, "%.31s", wezel + strlen(pref));
    snprintf(plyta.dysk, sizeof plyta.dysk, "%.31s", dysk);
    plyta.kolejny = kolejny(dysk);
    return 0;
}

/* Whether medium `dysk` is K1's disc; then the device over it. */
static int sprobuj(const char *dysk)
{
    const struct k1_plyta *p = zwiad_plyta(dysk);
    struct k1_efi e;
    if (p == NULL || zloz(dysk, p) != 0)
        return 0;
    if (zwiad_efi(plyta.wezel, &e) == 0) {
        k1_log(TAG, "płyta z K1: %s — system z niej na %s (%u części, %llu MiB)", dysk, plyta.wezel, (unsigned)p->n,
               (unsigned long long)(p->bajty >> 20));
        return 1;
    }
    k1_log(TAG, "płyta z K1: na %s nie ma partycji K1-EFI, choć opis o niej mówi — pominięta", dysk);
    plyta_zwolnij();
    return 0;
}

void plyta_zwolnij(void)
{
    if (plyta.wezel[0])
        k1_dm_usun(DEV, plyta.nazwa_dm, 1); /* when its last user lets go of it */
    memset(&plyta, 0, sizeof plyta);
}

const char *plyta_wezel(void)
{
    struct k1_pendrive s[K1_PENDRIVE_MAKS];
    DIR *d;
    struct dirent *de;
    int n, i;
    if (plyta.wezel[0]) {
        if (kolejny(plyta.dysk) == plyta.kolejny && (strncmp(plyta.dysk, "sr", 2) != 0 || plyta_w_napedzie(plyta.dysk)))
            return plyta.wezel;
        k1_log(TAG, "płyta z K1: %s — nośnika już nie ma", plyta.dysk);
        plyta_zwolnij();
    }
    d = opendir(SYS "/class/block");
    while (d != NULL && !plyta.wezel[0] && (de = readdir(d)) != NULL)
        if (strncmp(de->d_name, "sr", 2) == 0 && strlen(de->d_name) < 32 && plyta_w_napedzie(de->d_name))
            sprobuj(de->d_name);
    if (d != NULL)
        closedir(d);
    n = plyta.wezel[0] ? 0 : k1_pendrive_spis(SYS, s, K1_PENDRIVE_MAKS);
    for (i = 0; i < n && !plyta.wezel[0]; i++)
        sprobuj(s[i].nazwa);
    return plyta.wezel[0] ? plyta.wezel : NULL;
}

int plyta_to_naped(const char *wezel)
{
    return plyta.wezel[0] && strcmp(wezel, plyta.wezel) == 0 && strncmp(plyta.dysk, "sr", 2) == 0;
}

int plyta_na_dysku(const char *dysk)
{
    return plyta.wezel[0] && strcmp(plyta.dysk, dysk) == 0;
}

int pendrive_spis(struct k1_pendrive *w, int maks)
{
    int n = k1_pendrive_spis(SYS, w, maks), i, k = 0;
    for (i = 0; i < n; i++)
        if (!plyta_na_dysku(w[i].nazwa))
            w[k++] = w[i];
    return k;
}
