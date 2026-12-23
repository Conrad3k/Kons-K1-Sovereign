/* K1 nadzorca — the welcome screen (0.28.0, #114, ADR 0101): what K1 started from, told to gui before its first frame;
 * the Instalator in the welcome screen's place. Part of nadzorca (see main.c).
 *
 * gui shows it when K1 started from a K1 stick or from its disc (the ISO, a virtual machine) and the vault has no desktop
 * arrangement yet — a stick used before starts as always, and so does any start of a stick with the vault of the
 * computer's disk. A computer with K1 on its disk (0.28.5, ADR 0106): on the stick's first start — its K1-DANE was never
 * used — skarbiec gets the stick's partition and not the disk's, so the welcome screen comes at once, without the password
 * of the disk's vault; it says that there is a K1 here, and "Użyj K1 z tego komputera" closes the session and opens it
 * again on the disk's vault, as every later start of the stick does.
 * Never on the test copy (its tests click the desktop at once), unless the test asks with the disk-mark
 * "k1-test-powitanie". */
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

static int k1_na_dysku; /* this start is the stick's first one and the disk's vault is closed */

static int wolno(void)
{
    return !kopia_testowa() || dysk_ze_znakiem(ZNAK_TESTU);
}

/* skarbiec's first start, one K1-DANE on the computer's disk and one on a stick, `usb` (urzadzenia.c). */
int powitanie_na_k1(const char *usb)
{
    if (!start_z_pendrive() || !dane_puste(usb) || !wolno())
        return 0;
    k1_na_dysku = 1;
    k1_log(TAG, "powitanie: pierwszy start tego pendrive'a, a K1 jest też na dysku — magazyn na dysku zostaje zamknięty");
    return 1;
}

/* POWITANIE_DYSK from gui (prosby_pulpitu.c). */
void powitanie_dysk(void)
{
    if (!k1_na_dysku) {
        k1_log(TAG, "powitanie: odrzucono prośbę o K1 z dysku");
        return;
    }
    k1_log(TAG, "powitanie: K1 z tego komputera — sesja zamyka się i otwiera z magazynem na dysku");
    k1_na_dysku = 0;
    dane_z_dysku();
    zamknij_sesje();
}

/* gui's fd 5 has just been made (zasoby.c) and nothing went to it yet: gui waits for this message before it draws. */
void powitanie_nowy_gui(void)
{
    static int nosnik = -1; /* once: the medium of the start does not change */
    struct k1_komunikat k;
    komputer_prosba(0); /* the last gui asked, not this one */
    if (bateria_kanal < 0)
        return;
    if (nosnik < 0) {
        nosnik = nosnik_startu();
        k1_log(TAG, "K1 wystartował z: %s", nosnik == K1_POWIT_PENDRIVE ? "pendrive'a" : nosnik == K1_POWIT_PLYTA ? "płyty"
                                                                                                                   : "dysku");
        if (kopia_testowa())
            nosnik = wolno() ? K1_POWIT_PENDRIVE : K1_POWIT_NIE;
    }
    if (start_z_pendrive() && dane_na_dysku()) /* the computer's own K1, also when its desktop was never changed */
        nosnik = K1_POWIT_NIE;
    k = k1_komunikat_nowy(K1_KOM_POWITANIE, 0, nosnik, nosnik != K1_POWIT_NIE && stan_skarbca == K1_SKARB_TRWALY,
                          nosnik == K1_POWIT_PENDRIVE && k1_na_dysku, 0, 0);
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
