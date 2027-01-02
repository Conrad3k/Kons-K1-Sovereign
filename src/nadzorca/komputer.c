/* K1 nadzorca — the computer K1 has started on, for "Twój komputer" of the welcome screen (0.29.0, ADR 0111): what a user
 * wants to know before the installation. Part of nadzorca (see main.c).
 *
 * gui asks (KOMPUTER a=1) while its welcome screen shows; nadzorca looks every 2 s and sends what changed: the graphics
 * cards (ZASOBY_KARTY, as for Zasoby), the network card (ZASOBY_SPRZET) and the rest in KOMPUTER — the memory,
 * virtualization, Secure Boot, the TPM, the disks inside and whether the card serves fast graphics (the graphics broker's
 * answer, a few seconds after the start). Numbers only: no text from the firmware, no name of a disk; the names of the
 * cards are gui's tables, the processor says its own (CPUID). */
#include "nadzorca.h"

#include <sys/sysinfo.h>

#include "dyski.h"

#define CO_S 2.0

_Static_assert(K1_KOMP_DYSKI_MAKS == K1_DYSKI_MAKS, "KOMPUTER d: every disk dyski.c lists");

static int pyta; /* gui's welcome screen shows it */
static double nastepny;
static struct k1_komunikat wyslane[K1_ZASOBY_KARTY_MAKS + 2]; /* the last set gui got: the cards, the network, the rest */

void komputer_prosba(int a)
{
    pyta = a;
    nastepny = 0;
    memset(wyslane, 0, sizeof wyslane);
}

static struct k1_komunikat reszta(void)
{
    static int secure_boot = -1; /* once: it does not change while K1 runs, and the EFI variables are slow to read */
    struct sysinfo si;
    struct k1_dyski d;
    uint64_t mib = 1, gb = 0;
    int n = k1_dyski_skanuj(SYS, &d) == 0 ? d.n : 0, bity = 0;
    if (secure_boot < 0)
        secure_boot = sb_komunikat().a == K1_SB_WL;
    if (sysinfo(&si) == 0)
        mib = (uint64_t)si.totalram * si.mem_unit >> 20;
    for (int i = 0; i < n; i++)
        if ((d.d[i].bajty + 500000000) / 1000000000 > gb)
            gb = (d.d[i].bajty + 500000000) / 1000000000;
    bity |= access(DEV "/kvm", F_OK) == 0 ? K1_KOMP_WIRTUALIZACJA : 0;
    bity |= secure_boot ? K1_KOMP_SECURE_BOOT : 0;
    bity |= tpm_2() ? K1_KOMP_TPM : 0;
    bity |= inst_bez_uefi() ? 0 : K1_KOMP_UEFI;
    return k1_komunikat_nowy(K1_KOM_KOMPUTER, 0, (int32_t)(mib < 1 ? 1 : mib > K1_KOMP_MIB_MAKS ? K1_KOMP_MIB_MAKS : mib), bity,
                             posrednik_stan_karty(), n, (int32_t)(gb > K1_KOMP_GB_MAKS ? K1_KOMP_GB_MAKS : gb));
}

void komputer_okresowe(double t)
{
    struct k1_komunikat k[K1_ZASOBY_KARTY_MAKS + 2];
    int n = 0, zmiana = 0;
    if (!pyta || bateria_kanal < 0 || t < nastepny)
        return;
    nastepny = t + CO_S;
    memset(k, 0, sizeof k);
    for (int i = 0; i < karta_pomiar_ile() && i < K1_ZASOBY_KARTY_MAKS; i++)
        k[n++] = karta_pomiar_opis(i);
    k[n++] = siec_sprzet();
    k[n++] = reszta();
    for (int i = 0; i < n; i++)
        zmiana |= memcmp(&k[i], &wyslane[i], sizeof k[i]) != 0;
    if (!zmiana)
        return;
    for (int i = 0; i < n; i++) /* the whole set: KOMPUTER, the last one, closes it */
        if (k1_kanal_wyslij(bateria_kanal, &k[i], sizeof k[i], -1) != 0)
            return; /* the channel is full: the next look sends it again */
    memcpy(wyslane, k, sizeof wyslane);
}
