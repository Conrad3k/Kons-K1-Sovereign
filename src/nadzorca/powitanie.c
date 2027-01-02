/* K1 nadzorca — the welcome screen (0.28.0, #114, ADR 0101): what K1 started from, told to gui before its first frame;
 * the Instalator in the welcome screen's place. Part of nadzorca (see main.c).
 *
 * gui shows it when K1 started from a K1 stick or from its disc (the ISO, a virtual machine) and the vault has no desktop
 * arrangement yet — a stick used before starts as always, and so does any start of a stick with the vault of the
 * computer's disk. A computer with K1 on its disk (0.28.5, ADR 0106): on the stick's first start — its K1-DANE was never
 * used — skarbiec gets the stick's partition and not the disk's, so the welcome screen comes at once, without the password
 * of the disk's vault; it says that there is a K1 here, and "Użyj K1 z tego komputera" closes the session and opens it
 * again on the disk's vault, as every later start of the stick does. The disc (0.33.8): K1 just installed on the disk and the
 * disc still in the drive — the same words, and "Użyj K1 z tego komputera" starts the computer again, from the disk.
 * Never on the test copy (its tests click the desktop at once), unless the test asks with the disk-mark
 * "k1-test-powitanie" (as a stick) or "k1-test-plyta" (what it really started from). */
#include "nadzorca.h"

#include "dyski.h"

#define ZNAK_TESTU "k1-test-powitanie"
#define ZNAK_PLYTY "k1-test-plyta"

static int z_systemem; /* the disc: its whole system is at hand (plyta.c) — the Instalator, the drivers and the zones have it */

/* K1_POWIT_*: a stick (also one with the ISO written onto it); else a medium with this very K1; else the disc — what is left:
 * the system runs, and neither its K1-EFI nor the disk the firmware started from is anywhere. */
static int nosnik_startu(void)
{
    struct k1_efi e;
    const char *nazwa;
    char dysk[32];
    if (start_z_pendrive())
        return K1_POWIT_PENDRIVE;
    if (ratunek_nosnik(0, &e, &nazwa) >= 0 || efi_dysk_startu(dysk) >= 0)
        return K1_POWIT_NIE;
    nazwa = plyta_wezel();
    if (nazwa != NULL && !plyta_to_naped(nazwa))
        return K1_POWIT_PENDRIVE;
    z_systemem = nazwa != NULL;
    return K1_POWIT_PLYTA;
}

static int k1_na_dysku; /* this start is the stick's first one and the disk's vault is closed */
static char k1_obok_plyty[32]; /* started from the disc: the K1-EFI of the K1 on the disk, whose vault is open; "" none */
static int sam_na_dysku;       /* …and nothing else is on that disk */

/* How many partitions the kernel knows on `dysk`. */
static int ile_partycji(const char *dysk)
{
    char p[96];
    struct dirent *e;
    struct k1_czesc c;
    DIR *d;
    int n = 0;
    snprintf(p, sizeof p, SYS "/class/block/%s", dysk);
    d = opendir(p);
    while (d != NULL && (e = readdir(d)) != NULL)
        n += e->d_name[0] != '.' && strlen(e->d_name) < 32 && k1_czesc_opis(SYS, e->d_name, &c) == 0;
    if (d != NULL)
        closedir(d);
    return n;
}

/* The disc and a K1 on the computer's disk. Without UEFI that one cannot start: the Instalator says so (inst_bez_uefi). */
static void k1_na_dysku_przy_plycie(void)
{
    struct k1_dyski l;
    if (inst_bez_uefi() || !dane_na_dysku() || k1_dyski_skanuj(SYS, &l) != 0)
        return;
    for (int i = 0; i < l.n && !k1_obok_plyty[0]; i++)
        if (l.d[i].efi[0] && strcmp(l.d[i].dane, skarb_dane) == 0) {
            snprintf(k1_obok_plyty, sizeof k1_obok_plyty, "%s", l.d[i].efi);
            sam_na_dysku = ile_partycji(l.d[i].nazwa) == 2; /* K1-EFI and K1-DANE: as after an install on a whole disk */
        }
}

static int wolno(void)
{
    return !kopia_testowa() || dysk_ze_znakiem(ZNAK_TESTU) || dysk_ze_znakiem(ZNAK_PLYTY);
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
    if (k1_obok_plyty[0]) {
        k1_log(TAG, "powitanie: K1 z tego komputera — uruchamiam komputer ponownie, z dysku");
        if (efi_wpis_nastepny(k1_obok_plyty, sam_na_dysku) != 0) /* the card says that the disc may be taken out */
            k1_log(TAG, "powitanie: firmware nie przyjął startu z dysku (%s)", strerror(errno));
        wylacz(1);
        return;
    }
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
        k1_log(TAG, "K1 wystartował z: %s", nosnik == K1_POWIT_PENDRIVE ? "pendrive'a"
                                            : nosnik != K1_POWIT_PLYTA  ? "dysku"
                                            : z_systemem                ? "płyty (z całym systemem)"
                                                                        : "płyty");
        if (kopia_testowa() && !dysk_ze_znakiem(ZNAK_PLYTY))
            nosnik = wolno() ? K1_POWIT_PENDRIVE : K1_POWIT_NIE;
        if (nosnik == K1_POWIT_PLYTA)
            k1_na_dysku_przy_plycie();
    }
    if (start_z_pendrive() && dane_na_dysku()) /* the computer's own K1, also when its desktop was never changed */
        nosnik = K1_POWIT_NIE;
    k = k1_komunikat_nowy(K1_KOM_POWITANIE, 0, nosnik, nosnik != K1_POWIT_NIE && stan_skarbca == K1_SKARB_TRWALY,
                          nosnik == K1_POWIT_PENDRIVE ? k1_na_dysku : k1_obok_plyty[0] != 0, nosnik == K1_POWIT_PLYTA && z_systemem, 0);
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
