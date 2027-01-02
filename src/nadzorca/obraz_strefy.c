/* K1 nadzorca — the zone images outside the core (0.10.9 step 4, ADR 0050). The browser's zone image lies in the
 * system slot of its build (k1_obraz_strefy.h), the core holds only its line /rdzen/strefy/<image>.skrot. Here: the
 * image found, put under dm-verity with that root hash and handed to the VMMs (fd 6) — read only, every block checked
 * by the kernel; a changed byte is an I/O error in the zone, never different data.
 * Where it is looked for, in this order:
 *   1. every K1-EFI partition (format 2) — the internal disks first, then USB sticks: a slot whose manifest names this
 *      very build (/rdzen/system/wydanie), the slot GRUB started first; the image ends where the slot's image ends;
 *   2. K1's disc (the ISO in a drive or on a stick: plyta.c, 0.33.6, ADR 0136);
 *   3. a whole virtio disk of exactly the image's size (the QEMU tests with the core on /dev/vda: scripts/uruchom-qemu.sh).
 * Wherever it is found, only bytes that verify against the core's root hash are used: the place is no trust.
 * The device is made once and kept (the kernel's page cache of the checked blocks makes the next start of a zone
 * quicker); before every start its first block is read again — when that fails (the stick was pulled out), it is
 * dropped and looked for anew. Each device is marked for removal at once (DM_DEFERRED_REMOVE): it goes away by itself
 * when nadzorca and the last VMM let go of it, and its loop device with it (LO_FLAGS_AUTOCLEAR).
 * An image in the core (<image>.img: the test zone of the test image) is opened as before.
 * 0.14.0 step 1 (ADR 0066): the slot holds the base image, then the browser's layer — each found and checked the same way
 * (its line says how many bytes of images follow it: k1_obraz_strefy.h); the loop devices read the slot past the page
 * cache and the VMMs read the dm-verity devices so too (T3), the guest keeps its own cache. Part of nadzorca. */
#include "nadzorca.h"
#include "dyski.h"
#include "k1_cmdline.h"
#include "k1_obraz_strefy.h"
#include "k1_verity.h"

#define STREFY "/rdzen/strefy"
#define OBRAZY_MAKS 4 /* 0.14.0 step 1: the base image and the browser's layer (2 more for the next step) */

static struct {
    char nazwa[32];
    int fd; /* the dm-verity device, -1: none */
} obrazy[OBRAZY_MAKS];
static char sterowniki_dysk[32]; /* parent disk backing /rdzen/jadro/sterowniki, "" if none */
static unsigned licznik; /* device names are never reused: a removed one may still be held by a VMM */

/* Aligned: the VMMs read the device with O_DIRECT (0.14.0 step 1, T3 — src/strefa/blk.c), and the flag is the open
 * file's, shared with nadzorca's copy. */
static int pierwszy_blok(int fd)
{
    static uint8_t b[K1_VERITY_BLOK] __attribute__((aligned(K1_VERITY_BLOK)));
    return pread(fd, b, sizeof b, 0) == (ssize_t)sizeof b ? 0 : -1;
}

struct obraz_cel {
    const char *nazwa;
    const char *prefiks_dm;
    int bez_pamieci;
    int zostaw_dm;
    int nosnik_startu; /* 1: prefer the boot medium (sterowniki.img) */
    int *dm_minor;
    char *nazwa_dm;
    size_t nazwa_dm_n;
    char *dysk_out; /* optional: parent disk name (size 32) */
};

/* The image `o` from byte `od` of the block device `urz` under dm-verity; its fd, or -1 (logged by the caller). */
static int ustaw(const struct obraz_cel *cel, const struct k1_obraz_strefy *o, const char *urz, uint64_t od)
{
    char sciezka[96], petla[64], dm[64], nazwa_dm[48];
    const char *pref = DEV "/dm-";
    int fd, loop, wynik;
    snprintf(sciezka, sizeof sciezka, DEV "/%s", urz);
    fd = open(sciezka, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return -1;
    loop = k1_loop_podlacz(DEV, fd, od, o->bajty, cel->bez_pamieci, petla, sizeof petla);
    close(fd);
    if (loop < 0) {
        k1_log(TAG, "obraz %s: urządzenie loop nieudane (%s)", cel->nazwa, strerror(errno));
        return -1;
    }
    snprintf(nazwa_dm, sizeof nazwa_dm, "%s-%u", cel->prefiks_dm, licznik++);
    wynik = k1_verity_utworz(DEV, nazwa_dm, petla, o->bloki, o->skrot, dm, sizeof dm);
    close(loop); /* dm-verity holds it now — or nobody, and it goes */
    if (wynik != 0) {
        k1_log(TAG, "obraz %s: dm-verity nieudane (%s)", cel->nazwa, strerror(errno));
        return -1;
    }
    fd = open(dm, O_RDONLY | O_CLOEXEC);
    if (!cel->zostaw_dm)
        k1_verity_usun(DEV, nazwa_dm); /* deferred: it lives while fd (and the VMMs' copies) do */
    if (fd < 0 || pierwszy_blok(fd) != 0 || strncmp(dm, pref, strlen(pref)) != 0) {
        if (cel->zostaw_dm)
            k1_verity_usun(DEV, nazwa_dm);
        if (fd >= 0)
            close(fd);
        return -1;
    }
    if (cel->dm_minor != NULL)
        *cel->dm_minor = atoi(dm + strlen(pref));
    if (cel->nazwa_dm != NULL && cel->nazwa_dm_n > 0)
        snprintf(cel->nazwa_dm, cel->nazwa_dm_n, "%s", nazwa_dm);
    return fd;
}

/* 1: K1-EFI partition `czesc` holds a slot of this build with the image verified in it (*fd set). */
static int z_k1_efi(const struct obraz_cel *cel, const struct k1_obraz_strefy *o, const char *czesc, int *fd)
{
    struct k1_efi e;
    int kolejnosc[2] = { 0, 1 };
    if (zwiad_efi(czesc, &e) != 0)
        return 0;
    if (k1_slot_nr(e.env.start) == 1) /* the slot GRUB started this time first */
        kolejnosc[0] = 1, kolejnosc[1] = 0;
    for (int k = 0; k < 2; k++) {
        int i = kolejnosc[k];
        const struct k1_manifest *m = &e.slot[i];
        int64_t od = rozruch_to_wydanie(m) ? k1_obraz_strefy_w_miejscu(o, m->fat_bajty, e.uklad.slot_bajty) : -1;
        const char *urz = czesc;
        uint64_t off;
        struct k1_czesc c;
        if (od < 0)
            continue;
        off = e.uklad.slot_off[i] + (uint64_t)od;
        /* A persistent mount (sterowniki.img) opens the whole parent disk read-only at the partition's byte offset so
         * disk->open_partitions stays 0 and BLKRRPART during reinstall / removal (od_nowa.c) never gets EBUSY. */
        if (cel->zostaw_dm && k1_czesc_opis(SYS, czesc, &c) == 0 && c.od_512 <= UINT64_MAX / 512 &&
            c.dl_512 <= UINT64_MAX / 512 && off <= c.dl_512 * 512 && o->bajty <= c.dl_512 * 512 - off) {
            urz = c.dysk;
            off += c.od_512 * 512;
        }
        *fd = ustaw(cel, o, urz, off);
        if (*fd >= 0) {
            if (cel->dysk_out != NULL)
                snprintf(cel->dysk_out, 32, "%s", urz);
            k1_log(TAG, "obraz %s: miejsce %c na %s (%llu MiB), sprawdzony (dm-verity)", cel->nazwa, "ab"[i], czesc,
                   (unsigned long long)(o->bajty >> 20));
            return 1;
        }
        k1_log(TAG, "obraz %s w miejscu %c na %s jest zmieniony albo uszkodzony — pominięty", cel->nazwa, "ab"[i], czesc);
    }
    return 0;
}

/* 1: the whole virtio disk `dysk` has exactly the image's size and the image verifies (*fd set). */
static int z_dysku(const struct obraz_cel *cel, const struct k1_obraz_strefy *o, const char *dysk, int *fd)
{
    int urz = otworz_urzadzenie(dysk, O_RDONLY);
    off_t rozm = urz < 0 ? -1 : lseek(urz, 0, SEEK_END);
    if (urz >= 0)
        close(urz);
    if (rozm != (off_t)o->bajty)
        return 0;
    *fd = ustaw(cel, o, dysk, 0);
    if (*fd < 0) {
        k1_log(TAG, "obraz %s na dysku %s jest zmieniony albo uszkodzony — pominięty", cel->nazwa, dysk);
        return 0;
    }
    if (cel->dysk_out != NULL)
        snprintf(cel->dysk_out, 32, "%s", dysk);
    k1_log(TAG, "obraz %s: dysk %s (%llu MiB), sprawdzony (dm-verity)", cel->nazwa, dysk,
           (unsigned long long)(o->bajty >> 20));
    return 1;
}

static int szukaj_efi(const struct obraz_cel *cel, const struct k1_obraz_strefy *o, int wymienny,
                      const char *dysk_tak, const char *dysk_nie)
{
    DIR *d = opendir(SYS "/class/block");
    struct dirent *de;
    int fd = -1;
    while (d != NULL && (de = readdir(d)) != NULL) {
        char sciezka[320], buf[512];
        struct k1_czesc c;
        const char *n = de->d_name;
        if (n[0] == '.' || strlen(n) >= 32)
            continue;
        snprintf(sciezka, sizeof sciezka, SYS "/class/block/%s/uevent", n);
        if (k1_czytaj_plik(AT_FDCWD, sciezka, buf, sizeof buf) < 0 || strstr(buf, "\nPARTNAME=K1-EFI\n") == NULL)
            continue;
        if (dysk_tak != NULL) {
            if (k1_czesc_opis(SYS, n, &c) != 0 || strcmp(c.dysk, dysk_tak) != 0)
                continue;
        } else {
            if (k1_dysk_wymienny(SYS, n) != wymienny)
                continue;
            if (dysk_nie != NULL && k1_czesc_opis(SYS, n, &c) == 0 && strcmp(c.dysk, dysk_nie) == 0)
                continue;
        }
        if (z_k1_efi(cel, o, n, &fd))
            break;
    }
    if (d != NULL)
        closedir(d);
    return fd;
}

static int szukaj_virtio(const struct obraz_cel *cel, const struct k1_obraz_strefy *o)
{
    DIR *d = opendir(SYS "/class/block");
    struct dirent *de;
    int fd = -1;
    while (d != NULL && (de = readdir(d)) != NULL) {
        char sciezka[320];
        const char *n = de->d_name;
        if (n[0] == '.' || strlen(n) >= 32 || strncmp(n, "vd", 2) != 0)
            continue;
        snprintf(sciezka, sizeof sciezka, SYS "/class/block/%s/partition", n);
        if (access(sciezka, F_OK) != 0 && z_dysku(cel, o, n, &fd))
            break;
    }
    if (d != NULL)
        closedir(d);
    return fd;
}

/* Looks through SYS/class/block: K1-EFI (boot medium first for sterowniki.img, else internal then USB), then whole virtio disks. */
static int znajdz_cel(const struct obraz_cel *cel, const struct k1_obraz_strefy *o)
{
    char dysk[32];
    const char *pomin = NULL, *plyta;
    int fd = -1, pierwszy = 0;
    if (!rozruch_wydanie_jest()) {
        k1_log(TAG, "obraz %s: brak identyfikatora wydania", cel->nazwa);
        return -1;
    }
    if (cel->nosnik_startu) {
        if (efi_dysk_startu(dysk) == 0) {
            if ((fd = szukaj_efi(cel, o, 0, dysk, NULL)) >= 0)
                return fd;
            pomin = dysk;
        }
        pierwszy = efi_start_usb() ? 1 : 0;
    }
    if ((fd = szukaj_efi(cel, o, pierwszy, NULL, pomin)) >= 0)
        return fd;
    if ((fd = szukaj_efi(cel, o, 1 - pierwszy, NULL, pomin)) >= 0)
        return fd;
    if ((plyta = plyta_wezel()) != NULL && z_k1_efi(cel, o, plyta, &fd))
        return fd;
    return szukaj_virtio(cel, o);
}

static int znajdz(const char *nazwa, const struct k1_obraz_strefy *o)
{
    char opis[48], pref[48];
    snprintf(opis, sizeof opis, "strefy %s", nazwa);
    snprintf(pref, sizeof pref, "k1-strefa-%s", nazwa);
    struct obraz_cel cel = { .nazwa = opis, .prefiks_dm = pref, .bez_pamieci = 1 };
    return znajdz_cel(&cel, o);
}

/* 0.33.0 (ADR 0134): sterowniki.img from the active K1-EFI slot (boot medium first) or a QEMU virtio disk, verified by
 * dm-verity. Leaves the dm-verity device alive until ladowacz mounts it (caller then calls k1_verity_usun). */
int obraz_sterownikow_otworz(int *dm_minor, char *nazwa_dm, size_t nazwa_dm_n)
{
    char t[160];
    struct k1_obraz_strefy o;
    ssize_t n = k1_czytaj_plik(AT_FDCWD, "/rdzen/jadro/sterowniki.skrot", t, sizeof t);
    struct obraz_cel cel = { .nazwa = "sterowników", .prefiks_dm = "k1-sterowniki", .bez_pamieci = 0,
                             .zostaw_dm = 1, .nosnik_startu = 1, .dm_minor = dm_minor,
                             .nazwa_dm = nazwa_dm, .nazwa_dm_n = nazwa_dm_n, .dysk_out = sterowniki_dysk };
    sterowniki_dysk[0] = '\0';
    if (n <= 0 || k1_obraz_strefy_czytaj(t, (size_t)n, &o) != 0)
        return -1;
    return znajdz_cel(&cel, &o);
}

int obraz_sterownikow_na_dysku(const char *dysk)
{
    return sterowniki_dysk[0] != '\0' && dysk != NULL && strcmp(sterowniki_dysk, dysk) == 0;
}

int obraz_strefy_otworz(const char *nazwa)
{
    char sciezka[96], t[160];
    struct k1_obraz_strefy o;
    ssize_t n;
    int i, wolne = -1;
    snprintf(sciezka, sizeof sciezka, STREFY "/%s.img", nazwa); /* in the core: the test zone */
    if (access(sciezka, F_OK) == 0)
        return open(sciezka, O_RDONLY | O_CLOEXEC);
    snprintf(sciezka, sizeof sciezka, STREFY "/%s.skrot", nazwa);
    n = k1_czytaj_plik(AT_FDCWD, sciezka, t, sizeof t);
    if (n <= 0 || k1_obraz_strefy_czytaj(t, (size_t)n, &o) != 0) {
        k1_log(TAG, "obraz strefy %s: brak skrótu obrazu w rdzeniu", nazwa);
        return -1;
    }
    for (i = 0; i < OBRAZY_MAKS; i++) {
        if (obrazy[i].nazwa[0] == '\0' && wolne < 0)
            wolne = i;
        if (strcmp(obrazy[i].nazwa, nazwa) != 0)
            continue;
        if (obrazy[i].fd >= 0 && pierwszy_blok(obrazy[i].fd) == 0)
            return fcntl(obrazy[i].fd, F_DUPFD_CLOEXEC, 0);
        if (obrazy[i].fd >= 0) {
            k1_log(TAG, "obraz strefy %s przestał być czytelny (nośnik odłączony?) — szukam go od nowa", nazwa);
            close(obrazy[i].fd);
        }
        obrazy[i].fd = znajdz(nazwa, &o);
        return obrazy[i].fd < 0 ? -1 : fcntl(obrazy[i].fd, F_DUPFD_CLOEXEC, 0);
    }
    if (wolne < 0)
        return -1;
    snprintf(obrazy[wolne].nazwa, sizeof obrazy[wolne].nazwa, "%s", nazwa);
    obrazy[wolne].fd = znajdz(nazwa, &o);
    if (obrazy[wolne].fd < 0) {
        k1_log(TAG, "obraz strefy %s: nie znaleziono (ani w miejscu A/B tej wersji, ani na dysku testowym)", nazwa);
        return -1;
    }
    return fcntl(obrazy[wolne].fd, F_DUPFD_CLOEXEC, 0);
}

/* 0.10.10 step 1 (od_nowa.c): every device let go — it goes when the last VMM lets go of it (DM_DEFERRED_REMOVE). */
void obrazy_stref_zwolnij(void)
{
    for (int i = 0; i < OBRAZY_MAKS; i++) {
        if (obrazy[i].fd >= 0 && obrazy[i].nazwa[0])
            close(obrazy[i].fd);
        obrazy[i].fd = -1;
        obrazy[i].nazwa[0] = '\0';
    }
}

static void przygotuj(const char *nazwa)
{
    char sciezka[96];
    int fd;
    if (nazwa[0] == '\0') /* 0.14.0 step 1: no base image, or no layer */
        return;
    snprintf(sciezka, sizeof sciezka, STREFY "/%s.skrot", nazwa);
    if (access(sciezka, F_OK) != 0) /* in the core, or not in this image at all (the test zone) */
        return;
    fd = obraz_strefy_otworz(nazwa);
    if (fd >= 0)
        close(fd);
}

/* Once, after the desktop (or the password screen) is up: the images of K1_STREFY looked for now, so the log says
 * where they are and the first zone starts without the search. */
void obrazy_stref_po_starcie(void)
{
    static int zrobione;
    if (zrobione || (etap_startu() != E_PULPIT && etap_startu() != E_HASLO))
        return;
    zrobione = 1;
#define X_Z(n_, nr_, profil_, uid_, obraz_, tytul_, sesja_, pamiec_, procesory_, kolor_, trwalosc_, ikona_, log_, menu_, \
            okno_, grafika_, poch_, baza_, zgody_, zrodlo_, ...)                                                       \
    przygotuj(baza_);                                                                                                  \
    if (K1_OBRAZ_##zrodlo_ == K1_OBRAZ_WYDANIE) /* 0.14.0 step 1b: a layer from the Sklep is in skarbiec */          \
        przygotuj(obraz_);
    K1_STREFY(X_Z)
#undef X_Z
}
