/* K1 nadzorca — its own sandbox (0.29.5, ADR 0112; RYZYKA R23). Part of nadzorca (see main.c).
 *
 * nadzorca stays root: it opens the devices, sets the address and the clock, starts and ends every service. What it does
 * not need for that it gives up here for good, before it reads the first device, file or message:
 *   1. the two places it writes through a mount are made now and kept as descriptors — a writable clone of sysfs and
 *      efivarfs, both in no directory: no other process has a path to them. Afterwards no call that mounts is left;
 *   2. capabilities: the ones of `ZOSTAJA`, each with its reason, out of all 41;
 *   3. no_new_privs, not dumpable (its /proc entries stay root's, no core dump);
 *   4. Landlock: the kernel's own file systems and the read-only core — nothing else can be opened, only the programs of
 *      the core can be executed, no TCP port can be opened to the outside;
 *   5. seccomp: the calls of wywolania.h. Any other ends nadzorca (code 159) and init switches the computer off.
 * 3–5 are inherited by everything nadzorca starts, so the list of 5 is a sum: its own calls and those of every sandbox in
 * profile.c (k1_filtr_suma) — each service then takes its own, much shorter list on top (k1_klatka.c).
 * The test program (test image only) is started before: it plays the attacker and the outside world (test.c). */
#include "nadzorca.h"

#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <linux/capability.h>
#include <linux/landlock.h>

#include "k1_uprawnienia.h"
#include "wywolania.h"

int sysfs_zapis = -1; /* the root of a writable clone of sysfs */
int efi_katalog = -1; /* the root of efivarfs, -1: no UEFI variables */

/* include/uapi/linux/mount.h (that header redefines musl's MS_*) */
struct atrybuty_montowania {
    uint64_t attr_set, attr_clr, propagation, userns_fd;
};
#define K1_OPEN_TREE_CLONE 1u
#define K1_FSOPEN_CLOEXEC 1u
#define K1_FSCONFIG_CREATE 6u /* FSCONFIG_CMD_CREATE */
#define K1_FSMOUNT_CLOEXEC 1u
#define K1_ATR_RDONLY 0x1u
#define K1_ATR_NOSUID 0x2u
#define K1_ATR_NODEV 0x4u
#define K1_ATR_NOEXEC 0x8u

/* sysfs is mounted read only for everyone (init); only this clone of the mount can be written (ADR 0092). */
static void otworz_sysfs(void)
{
    struct atrybuty_montowania a = { .attr_clr = K1_ATR_RDONLY };
    int d = (int)syscall(SYS_open_tree, AT_FDCWD, SYS, K1_OPEN_TREE_CLONE | O_CLOEXEC);
    if (d < 0 || syscall(SYS_mount_setattr, d, "", AT_EMPTY_PATH, &a, sizeof a) != 0) {
        k1_log(TAG, "sysfs do zapisu: %s — bez jasności, oszczędzania energii i uśpienia", strerror(errno));
        if (d >= 0)
            close(d);
        return;
    }
    sysfs_zapis = d;
}

static void otworz_efivarfs(void)
{
    struct stat st;
    int fs, d = -1;
    if (stat(SYS "/firmware/efi/efivars", &st) != 0)
        return; /* no UEFI runtime variables (BIOS start, or the firmware does not give them) */
    fs = (int)syscall(SYS_fsopen, "efivarfs", K1_FSOPEN_CLOEXEC);
    if (fs >= 0 && syscall(SYS_fsconfig, fs, K1_FSCONFIG_CREATE, NULL, NULL, 0) == 0)
        d = (int)syscall(SYS_fsmount, fs, K1_FSMOUNT_CLOEXEC, K1_ATR_NOSUID | K1_ATR_NODEV | K1_ATR_NOEXEC);
    if (d < 0)
        k1_log(TAG, "efivarfs: %s", strerror(errno));
    if (fs >= 0)
        close(fs);
    efi_katalog = d;
}

/* Every capability nadzorca keeps. Where the kernel asks for it: ADR 0112. */
#define ZOSTAJA (K1_UPR(CAP_SETUID) | K1_UPR(CAP_SETGID) | K1_UPR(CAP_SETPCAP) /* a service: its UID, no capabilities */ | \
                 K1_UPR(CAP_SYS_NICE)     /* …its share of the processor (ADR 0099) */ |                                   \
                 K1_UPR(CAP_KILL)         /* ending services: other UIDs */ |                                              \
                 K1_UPR(CAP_SYS_PTRACE)   /* /proc/<pid>/fdinfo of the brokers: what the card does (Zasoby) */ |           \
                 K1_UPR(CAP_NET_ADMIN)    /* addresses, routes, Wi-Fi, the radio */ |                                      \
                 K1_UPR(CAP_NET_RAW)      /* the packet sockets for DHCP and EAPOL */ |                                    \
                 K1_UPR(CAP_NET_BIND_SERVICE) /* listening for keyboards and headphones (Bluetooth: ADR 0127; TCP: Landlock) */ | \
                 K1_UPR(CAP_SYS_TIME)     /* the clock */ |                                                                \
                 K1_UPR(CAP_SYSLOG)       /* the kernel's log for the report */ |                                          \
                 K1_UPR(CAP_SYS_ADMIN)    /* device-mapper, loop, a disk's partitions read again */)

#define LL_CZYTAJ (LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR)
#define LL_PISZ (LANDLOCK_ACCESS_FS_WRITE_FILE | LANDLOCK_ACCESS_FS_TRUNCATE)

static int landlock_nadzorcy(void)
{
    const struct k1_regula r[] = {
        { "/rdzen", -1, LL_CZYTAJ },
        { "/rdzen/system", -1, LL_CZYTAJ | LANDLOCK_ACCESS_FS_EXECUTE },
        { "/rdzen/aplikacje", -1, LL_CZYTAJ | LANDLOCK_ACCESS_FS_EXECUTE },
        { DEV, -1, LL_CZYTAJ | LL_PISZ | LANDLOCK_ACCESS_FS_IOCTL_DEV },
        { "/rdzen/jadro/proc", -1, LL_CZYTAJ | LL_PISZ },
        { SYS, -1, LL_CZYTAJ | LL_PISZ }, /* the inode of the clone's root too: writing only through sysfs_zapis */
        { K1_CGROUP, -1, LL_CZYTAJ | LL_PISZ | LANDLOCK_ACCESS_FS_MAKE_DIR },
        { "efivarfs", efi_katalog, LL_CZYTAJ | LL_PISZ | LANDLOCK_ACCESS_FS_MAKE_REG | LANDLOCK_ACCESS_FS_REMOVE_FILE },
    };
    /* no LANDLOCK_SCOPE_SIGNAL: "Wyłącz" is a signal to init (prosby_pulpitu.c) */
    return k1_landlock(r, N(r) - (efi_katalog < 0), LANDLOCK_ACCESS_NET_BIND_TCP, LANDLOCK_SCOPE_ABSTRACT_UNIX_SOCKET);
}

/* A call that is not on the list. In a child that is not yet its service, too: it ends with the same code. */
static void zabronione(int sig, siginfo_t *si, void *ctx)
{
    (void)sig;
    (void)ctx;
    k1_log(TAG, "zabronione wywołanie systemowe nr %d — koniec (klatka nadzorcy)", si->si_syscall);
    _exit(K1_KOD_SECCOMP);
}

static int seccomp_nadzorcy(void)
{
    static const struct k1_profil wlasny = { .nazwa = "nadzorca", .wywolania = sc_nadzorca, .n_wywolan = N(sc_nadzorca),
                                             .warunki = wa_nadzorca, .n_warunkow = N(wa_nadzorca) };
    static struct k1_filtr_suma suma;
    static struct k1_filtr f;
    struct sigaction sa = { .sa_sigaction = zabronione, .sa_flags = SA_SIGINFO };
    sigemptyset(&sa.sa_mask);
    if (k1_filtr_suma(&suma, &wlasny, profile, N(profile)) != 0 || k1_filtr_profilu(&f, &suma.p) != 0) {
        errno = E2BIG;
        return -1;
    }
    return sigaction(SIGSYS, &sa, NULL) != 0 ? -1 : k1_filtr_zaladuj(&f);
}

void klatka_nadzorcy(void)
{
    static const struct rlimit zero_core = { 0, 0 };
    /* ADR 0139: the most a zone's VMM may keep (k1_klatka.c: `wraca`; 20 is the ordinary nice 0). Raised here, while nadzorca has
     * CAP_SYS_RESOURCE: afterwards nobody can, and every other service gets 0. */
    static const struct rlimit wraca = { 20, 20 };
    otworz_sysfs();
    otworz_efivarfs();
    if (setrlimit(RLIMIT_NICE, &wraca) != 0)
        k1_koniec(TAG, "klatka nadzorcy: RLIMIT_NICE: %s", strerror(errno));
    if (k1_uprawnienia_zostaw(ZOSTAJA) != 0)
        k1_koniec(TAG, "klatka nadzorcy: uprawnienia: %s", strerror(errno));
    if (setrlimit(RLIMIT_CORE, &zero_core) != 0 || prctl(PR_SET_DUMPABLE, 0, 0, 0, 0) != 0 ||
        prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0)
        k1_koniec(TAG, "klatka nadzorcy: %s", strerror(errno));
    if (landlock_nadzorcy() != 0)
        k1_koniec(TAG, "klatka nadzorcy: Landlock: %s", strerror(errno));
    if (seccomp_nadzorcy() != 0)
        k1_koniec(TAG, "klatka nadzorcy: seccomp: %s", strerror(errno));
    k1_log(TAG, "klatka nadzorcy zamknięta: %d z %d uprawnień roota, pliki tylko jądra i rdzenia, lista wywołań jądra",
           __builtin_popcountll(ZOSTAJA), CAP_LAST_CAP + 1);
}
