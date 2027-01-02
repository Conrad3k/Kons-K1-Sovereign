/* K1 nadzorca — what the Instalator's list of disks needs besides sysfs (0.28.0, ADR 0102). Part of nadzorca (see main.c).
 *  - two K1 sticks at once: the one to copy is a stick with this very release (the same system on both is the same
 *    copy); only when neither has it the window asks to unplug one;
 *  - no such stick, but K1's disc (the ISO: plyta.c, ADR 0136): that one;
 *  - no disk at all, but a storage controller in RAID mode (Intel RST: the disk hides behind it; ADR 0129: the kernel also
 *    counts the NVMe disks it sees hidden behind a SATA controller): the window says what to change in the firmware's settings;
 *  - a disk or a stick plugged in or taken away: the window asks for the list again (INST_ZMIANA). */
#include "nadzorca.h"

#define ZMIANA_PO_S 0.8 /* a disk comes with its partitions, one event each */
#define KLASA_RAID 0x0104ul

static double zmiana_o;
static uint64_t znak; /* the disks the window knows (k1_dyski_znak) */

/* Whether K1-EFI `nazwa` starts this very release (on a disc nothing is ever written: the slot it offers). */
static int ma_te_wersje(const char *nazwa, int plyta)
{
    struct k1_efi e;
    int fd, nr;
    if (k1efi_otworz(nazwa, 0, &e, &fd) != 0)
        return 0;
    close(fd);
    nr = plyta ? e.dziala : k1_slot_nr(e.env.start);
    return nr >= 0 && rozruch_to_wydanie(&e.slot[nr]);
}

/* 0.33.6 (ADR 0136): K1's disc when no stick has a K1, or none has this release and the disc does (K1 runs from it). */
static void moze_plyta(struct k1_dyski *l)
{
    const char *p = l->zrodel == 1 && ma_te_wersje(l->zrodlo, 0) ? NULL : plyta_wezel();
    if (p == NULL || (l->zrodel > 0 && !ma_te_wersje(p, 1)))
        return;
    snprintf(l->zrodlo, sizeof l->zrodlo, "%s", p);
    l->zrodel = 1;
}

int inst_skanuj(struct k1_dyski *l)
{
    if (k1_dyski_skanuj(SYS, l) != 0)
        return -1;
    for (int i = 0; l->zrodel > 1 && i < l->zrodel && i < K1_ZRODLA_MAKS; i++)
        if (ma_te_wersje(l->zrodla[i], 0)) {
            snprintf(l->zrodlo, sizeof l->zrodlo, "%s", l->zrodla[i]);
            k1_log(TAG, "instalator: pendrive'y z K1: %d — kopiowany będzie %s (ta wersja)", l->zrodel, l->zrodlo);
            l->zrodel = 1;
        }
    moze_plyta(l);
    return 0;
}

int inst_kontroler_raid(void)
{
    DIR *d = opendir(SYS "/bus/pci/devices");
    struct dirent *de;
    int jest = 0;
    while (d != NULL && !jest && (de = readdir(d)) != NULL) {
        char p[128], b[16];
        if (de->d_name[0] == '.')
            continue;
        snprintf(p, sizeof p, SYS "/bus/pci/devices/%.40s/class", de->d_name);
        jest = k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) > 0 && strtoul(b, NULL, 16) >> 8 == KLASA_RAID;
        snprintf(p, sizeof p, SYS "/bus/pci/devices/%.40s/remapped_nvme", de->d_name);
        jest |= k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) > 0 && strtoul(b, NULL, 10) > 0;
    }
    if (d != NULL)
        closedir(d);
    return jest;
}

/* The ISO starts through a plain BIOS too (a virtual machine with EFI off), the disk K1 is installed on does not: its room
 * would be wiped for a system nobody can start. The kernel of the tests, started without k1.efi, is no such start. */
int inst_bez_uefi(void)
{
    struct stat st;
    return stat(SYS "/firmware/efi", &st) != 0 && rdzen_wbudowany();
}

void inst_dyski_znane(void)
{
    znak = k1_dyski_znak(SYS);
}

/* Something may have changed: nadzorca also looks every 10 s by itself, and an app from Sklep brings its own dm device —
 * the window hears only of disks that did change (its list, and a click on it, must not go away for nothing). */
void inst_dyski_zmiana(double t)
{
    zmiana_o = t + ZMIANA_PO_S;
}

void inst_dyski_okresowe(double t)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_INST_ZMIANA, 0, 0, 0, 0, 0, 0);
    uint64_t teraz;
    if (zmiana_o <= 0 || t < zmiana_o)
        return;
    zmiana_o = 0;
    if (inst_kanal < 0 || (teraz = k1_dyski_znak(SYS)) == znak)
        return;
    znak = teraz;
    k1_log(TAG, "instalator: dyski się zmieniły — okno pyta o listę od nowa");
    k1_kanal_wyslij(inst_kanal, &k, sizeof k, -1);
}
