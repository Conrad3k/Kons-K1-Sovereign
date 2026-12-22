/* K1 nadzorca — the welcome screen (0.28.0, #114, ADR 0101): what K1 started from, told to gui before its first frame;
 * the Instalator in the welcome screen's place. Part of nadzorca (see main.c).
 *
 * gui shows it when K1 started from a K1 stick or from its disc (the ISO, a virtual machine) and the vault has no desktop
 * arrangement yet — a stick used before, or a computer with K1 on its disk, starts as always. Never on the test copy (its
 * tests click the desktop at once), unless the test asks with the disk-mark "k1-test-powitanie". */
#include "nadzorca.h"

#define ZNAK_TESTU "k1-test-powitanie"
#define ISO_ETYKIETA (16 * 2048 + 40) /* ISO 9660: the volume's name in the first descriptor, 32 characters with spaces */

/* A disc of K1 in a drive (scripts/zbuduj-iso.sh names the volume "K1"). */
static int plyta_k1(void)
{
    for (int i = 0; i < 4; i++) {
        char p[32], b[4];
        int fd, tak;
        snprintf(p, sizeof p, DEV "/sr%d", i);
        fd = open(p, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
        if (fd < 0)
            continue;
        tak = pread(fd, b, sizeof b, ISO_ETYKIETA) == (ssize_t)sizeof b && memcmp(b, "K1  ", sizeof b) == 0;
        close(fd);
        if (tak)
            return 1;
    }
    return 0;
}

/* K1_POWIT_*: a stick; the disc only when no medium with this very K1 is there at all (a disc left in the drive of a
 * computer with K1 on its disk is not what it started from). */
static int nosnik_startu(void)
{
    struct k1_efi e;
    const char *nazwa;
    if (start_z_pendrive())
        return K1_POWIT_PENDRIVE;
    return ratunek_nosnik(0, &e, &nazwa) < 0 && plyta_k1() ? K1_POWIT_PLYTA : K1_POWIT_NIE;
}

/* gui's fd 5 has just been made (zasoby.c) and nothing went to it yet: gui waits for this message before it draws. */
void powitanie_nowy_gui(void)
{
    static int nosnik = -1; /* once: the medium of the start does not change */
    struct k1_komunikat k;
    if (bateria_kanal < 0 || gui_kanal_uid != K1_UID_GUI)
        return;
    if (nosnik < 0) {
        nosnik = nosnik_startu();
        k1_log(TAG, "K1 wystartował z: %s", nosnik == K1_POWIT_PENDRIVE ? "pendrive'a" : nosnik == K1_POWIT_PLYTA ? "płyty"
                                                                                                                   : "dysku");
        if (kopia_testowa())
            nosnik = dysk_ze_znakiem(ZNAK_TESTU) ? K1_POWIT_PENDRIVE : K1_POWIT_NIE;
    }
    k = k1_komunikat_nowy(K1_KOM_POWITANIE, 0, nosnik, nosnik != K1_POWIT_NIE && stan_skarbca == K1_SKARB_TRWALY, 0, 0, 0);
    if (k1_kanal_wyslij(bateria_kanal, &k, sizeof k, -1) != 0)
        k1_log(TAG, "powitanie: gui nie przyjęło wiadomości");
}

/* gui asks for the Instalator (prosby_pulpitu.c): in the welcome screen its window knows it from its argument. */
void powitanie_instalator(int w_powitaniu)
{
    struct usluga *u = usluga_profilu(k1_apl_profil(K1_APL_INSTALACJA));
    if (u != NULL && u->pid <= 0)
        snprintf(u->argument, sizeof u->argument, "%s", w_powitaniu ? "powitanie" : "");
}
