/* K1 nadzorca — the screen's backlight for ekran (0.23.0, ADR 0092). Part of nadzorca (see main.c).
 *
 * The screen's brightness is a file of the kernel's backlight class: class/backlight/<name>/brightness. K1 mounts
 * sysfs read only (init), so every service sees it read only; to write it, nadzorca clones the sysfs mount
 * (open_tree, a mount in no directory and no other process), makes only the clone writable (mount_setattr), opens the
 * one file for writing and drops the clone. ekran, the only owner of the picture, gets that fd with the backlight's
 * levels on its control channel (PODSWIETLENIE) — it writes a level as decimal text and has no path to anything else.
 * Which backlight: the pure rule k1_podsw_lepszy (firmware, platform, raw; then the name).
 *
 * The test image with the disk-mark "k1-test-opis-jasnosc" (QEMU has no backlight; scripts/test-jasnosc.sh): ekran
 * gets a memfd as the brightness file instead, 1000 levels, now at 400. */
#include "nadzorca.h"

#include "k1_jasnosc.h"

#define PODSW SYS "/class/backlight"
#define ZNAK_JASNOSCI "k1-test-opis-jasnosc"

/* struct mount_attr and the flags of include/uapi/linux/mount.h (that header redefines musl's MS_*) */
struct atrybuty_montowania {
    uint64_t attr_set, attr_clr, propagation, userns_fd;
};
#define K1_OPEN_TREE_CLONE 1u        /* OPEN_TREE_CLONE */
#define K1_MOUNT_ATTR_RDONLY 0x1u    /* MOUNT_ATTR_RDONLY */
#ifndef SYS_open_tree
#define SYS_open_tree 428            /* arch/x86/entry/syscalls/syscall_64.tbl */
#endif
#ifndef SYS_mount_setattr
#define SYS_mount_setattr 442
#endif

struct podswietlenie {
    char nazwa[64];
    enum k1_podsw_rodzaj rodzaj;
    int32_t maks, poziom;
};

static int32_t liczba(const char *nazwa, const char *plik, int32_t gora)
{
    char p[160], b[24];
    long v;
    snprintf(p, sizeof p, PODSW "/%s/%s", nazwa, plik);
    if (k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) <= 0)
        return -1;
    v = strtol(b, NULL, 10);
    return v >= 0 && v <= gora ? (int32_t)v : -1;
}

/* The backlight to drive (k1_podsw_lepszy), with its levels; 0 or -1 when there is none. */
static int wybierz(struct podswietlenie *w)
{
    DIR *d = opendir(PODSW);
    struct dirent *de;
    memset(w, 0, sizeof *w);
    if (d == NULL)
        return -1;
    while ((de = readdir(d)) != NULL) {
        char p[160], typ[24];
        enum k1_podsw_rodzaj r;
        int32_t maks, poziom;
        if (de->d_name[0] == '.' || strlen(de->d_name) >= sizeof w->nazwa)
            continue;
        snprintf(p, sizeof p, PODSW "/%s/type", de->d_name);
        r = k1_czytaj_plik(AT_FDCWD, p, typ, sizeof typ) > 0 ? k1_podsw_rodzaj(typ) : K1_PODSW_NIEZNANY;
        maks = liczba(de->d_name, "max_brightness", K1_PODSW_MAKS);
        poziom = liczba(de->d_name, "brightness", K1_PODSW_MAKS);
        if (maks < 1 || poziom < 0 || !k1_podsw_lepszy(r, de->d_name, w->rodzaj, w->nazwa))
            continue;
        snprintf(w->nazwa, sizeof w->nazwa, "%s", de->d_name);
        w->rodzaj = r;
        w->maks = maks;
        w->poziom = poziom > maks ? maks : poziom;
    }
    closedir(d);
    return w->rodzaj != K1_PODSW_NIEZNANY ? 0 : -1;
}

/* The backlight's "brightness" for writing, through a writable clone of the sysfs mount that lives for this call. */
static int otworz_do_zapisu(const char *nazwa)
{
    struct atrybuty_montowania a = { .attr_clr = K1_MOUNT_ATTR_RDONLY };
    char p[96];
    int drzewo, fd = -1;
    drzewo = (int)syscall(SYS_open_tree, AT_FDCWD, SYS, K1_OPEN_TREE_CLONE | O_CLOEXEC);
    if (drzewo < 0) {
        k1_log(TAG, "jasność: open_tree: %s", strerror(errno));
        return -1;
    }
    snprintf(p, sizeof p, "class/backlight/%s/brightness", nazwa);
    if (syscall(SYS_mount_setattr, drzewo, "", AT_EMPTY_PATH, &a, sizeof a) != 0)
        k1_log(TAG, "jasność: mount_setattr: %s", strerror(errno));
    else if ((fd = openat(drzewo, p, O_WRONLY | O_CLOEXEC | O_NOFOLLOW)) < 0) /* <name>: a link to the device */
        k1_log(TAG, "jasność: otwarcie: %s", strerror(errno));
    close(drzewo); /* the clone goes with its last fd: the file stays open */
    return fd;
}

/* The fake backlight of the test (QEMU has none). */
static int testowe(struct podswietlenie *w)
{
    if (access(TEST, X_OK) != 0 || !dysk_ze_znakiem(ZNAK_JASNOSCI))
        return -1;
    snprintf(w->nazwa, sizeof w->nazwa, "test");
    w->rodzaj = K1_PODSW_RAW;
    w->maks = 1000;
    w->poziom = 400;
    return k1_memfd_nowy("k1-podswietlenie");
}

static int wyslano_podsw;

/* ekran started: its backlight, when the screen has one. A screen without (a desktop monitor, QEMU) — nothing: ekran
 * says "no backlight" (K1_UST_JASNOSC 0) and nobody shows a brightness. */
void jasnosc_dla_ekranu(void)
{
    struct podswietlenie w;
    struct k1_komunikat k;
    int fd = testowe(&w);
    wyslano_podsw = 0;
    if (fd < 0) {
        if (wybierz(&w) != 0) {
            k1_log(TAG, "jasność: brak podświetlenia ekranu");
            return;
        }
        fd = otworz_do_zapisu(w.nazwa);
    }
    if (fd < 0)
        return;
    k = k1_komunikat_nowy(K1_KOM_PODSWIETLENIE, 0, w.maks, w.poziom, 0, 0, 0);
    if (do_ekranu_fd() < 0 || k1_kanal_wyslij(do_ekranu_fd(), &k, sizeof k, fd) != 0)
        k1_log(TAG, "jasność: przekazanie do ekranu: %s", strerror(errno));
    else { /* the name is the kernel's (acpi_video0, intel_backlight, amdgpu_bl1…): nothing of the user's */
        wyslano_podsw = 1;
        k1_log(TAG, "jasność: podświetlenie %s (%d poziomów, teraz %d)", w.nazwa, (int)w.maks, (int)w.poziom);
    }
    close(fd);
}

/* 0.25.12 (#123): if amdgpu_bl* registered after simpledrm handoff, send it to ekran once it appears. */
void jasnosc_sprawdz_pozno(void)
{
    if (!wyslano_podsw && do_ekranu_fd() >= 0)
        jasnosc_dla_ekranu();
}
