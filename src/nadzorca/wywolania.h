/* K1 nadzorca — the system calls and ioctls of nadzorca itself (0.29.5, ADR 0112): what klatka_nadzorcy.c lets through
 * beside the base (k1_filtr.c) and what the services' sandboxes need (profile.c) — a child of nadzorca lives under this
 * list too, from its fork to the program of its service.
 *
 * Only what the program really has: scripts/sprawdz-wywolania.py reads the numbers out of the built nadzorca at every
 * build — one missing here (it would switch the computer off, perhaps only on a laptop with a card that QEMU does not
 * have) or left here for nothing stops the build. Not here, on purpose: mount, umount2, move_mount, open_tree, fsopen and
 * the rest that mounts, unshare, setns, clone of anything but a thread of a zone's VMM, ptrace, init_module, kexec, bpf,
 * perf_event_open, reboot, mknod, chmod, chown, accept, executable memory (the base). */
#ifndef K1_NADZORCA_WYWOLANIA_H
#define K1_NADZORCA_WYWOLANIA_H

#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <termios.h>

#include <linux/blkpg.h>
#include <linux/cdrom.h>
#include <linux/dm-ioctl.h>
#include <linux/fs.h>
#include <linux/input.h>
#include <linux/loop.h>
#include <linux/netlink.h>
#include <linux/rtc.h>
#include <linux/usbdevice_fs.h>

#include "k1_bt.h"
#include "k1_klatka.h"

/* Done before the sandbox closes (main.c: przygotuj, klatka_nadzorcy.c), refused afterwards. */
static const long sc_przed[] = {
    SYS_open_tree, SYS_mount_setattr, SYS_fsopen, SYS_fsconfig, SYS_fsmount, SYS_capset, SYS_signalfd4,
    SYS_chmod,
};

/* In the program, on a path nadzorca never takes, so not on its list: musl's ways for kernels without the newer call
 * (pipe2, clock_gettime, prlimit64, epoll_create1, epoll_pwait, signalfd4), its locks between threads, k1_awaria. */
static const long sc_nigdy[] = {
    SYS_pipe, SYS_gettimeofday, SYS_getrlimit, SYS_setrlimit, SYS_epoll_create, SYS_epoll_wait, SYS_signalfd, SYS_tkill,
    SYS_futex, SYS_sync,
};

static const long sc_nadzorca[] = {
    /* devices, the kernel's files, the disks */
    SYS_open, SYS_openat, SYS_access, SYS_stat, SYS_lstat, SYS_readlink, SYS_readlinkat, SYS_getdents64, SYS_pread64,
    SYS_pwrite64, SYS_fdatasync, SYS_mkdir, SYS_unlinkat, SYS_memfd_create, SYS_ftruncate,
    /* its channels, the sockets it opens for the services and the zones */
    SYS_bind, SYS_connect, SYS_listen, SYS_shutdown, SYS_epoll_create1, SYS_epoll_ctl, SYS_epoll_pwait,
    /* the services: a new process and what turns it into one (uslugi.c, k1_klatka.c); its end */
    SYS_fork, SYS_wait4, SYS_kill, SYS_pipe2, SYS_dup, SYS_dup2, SYS_close_range, SYS_umask, SYS_chdir, SYS_prlimit64,
    SYS_sched_setattr, SYS_setgroups, SYS_setresgid, SYS_setresuid, SYS_capget, SYS_landlock_create_ruleset,
    SYS_landlock_add_rule, SYS_landlock_restrict_self,
    /* the computer: its memory, its processors, the clock */
    SYS_sysinfo, SYS_sched_getaffinity, SYS_clock_settime,
};

#define K1_ARG(nr, arg, wartosc) { nr, arg, 0xffffffffu, (uint32_t)(wartosc) }
#define K1_IOCTL_N(nr) { SYS_ioctl, 1, 0xffffffffu, (uint32_t)(nr) }

static const struct k1_warunek wa_nadzorca[] = {
    /* sockets: the kernel's channels (uevent, addresses, Wi-Fi), time servers and the zones' connections, DHCP and EAPOL;
     * pairs only of its own channels; options of the socket itself and of netlink — not of IP, TCP or packets */
    K1_ARG(SYS_socket, 0, AF_NETLINK), K1_ARG(SYS_socket, 0, AF_INET), K1_ARG(SYS_socket, 0, AF_PACKET),
    K1_ARG(SYS_socketpair, 0, AF_UNIX), K1_ARG(SYS_socket, 0, AF_BLUETOOTH), /* 0.31.5: bluetooth.c (listen: only there) */
    K1_ARG(SYS_setsockopt, 1, SOL_SOCKET), K1_ARG(SYS_setsockopt, 1, SOL_NETLINK), K1_ARG(SYS_setsockopt, 1, K1_BT_SOL_BLUETOOTH),
    /* the kernel's log: only reading it (SYSLOG_ACTION_READ_ALL) */
    K1_ARG(SYS_syslog, 0, 3),
    /* what the child gives up on its way to a service */
    K1_ARG(SYS_prctl, 0, PR_SET_SECUREBITS), K1_ARG(SYS_prctl, 0, PR_CAP_AMBIENT), K1_ARG(SYS_prctl, 0, PR_CAPBSET_DROP),
    K1_ARG(SYS_prctl, 0, PR_SET_PDEATHSIG), K1_ARG(SYS_prctl, 0, PR_SET_NO_NEW_PRIVS),
    /* the zones' images (k1_verity.c), a new partition table (efi_wpis.c, powieksz.c) */
    K1_IOCTL_N(LOOP_CTL_GET_FREE), K1_IOCTL_N(LOOP_CONFIGURE), K1_IOCTL_N(DM_DEV_CREATE), K1_IOCTL_N(DM_TABLE_LOAD),
    K1_IOCTL_N(DM_DEV_SUSPEND), K1_IOCTL_N(DM_DEV_REMOVE), K1_IOCTL_N(BLKFLSBUF), K1_IOCTL_N(BLKRRPART), K1_IOCTL_N(BLKPG),
    /* the clock's hardware and its alarm (siec_zegar.c, sen.c), the lid (przyciski.c) */
    K1_IOCTL_N(RTC_RD_TIME), K1_IOCTL_N(RTC_SET_TIME), K1_IOCTL_N(RTC_WKALM_SET), K1_IOCTL_N(EVIOCGBIT(EV_SW, sizeof(long))),
    K1_IOCTL_N(EVIOCGSW(sizeof(long))),
    /* a USB Wi-Fi card that says it is a CD of drivers: "eject" (siec_usb.c, ADR 0130) */
    K1_IOCTL_N(USBDEVFS_DISCONNECT_CLAIM), K1_IOCTL_N(USBDEVFS_BULK),
    /* whether a disc lies in the drive (plyta.c, ADR 0136) */
    K1_IOCTL_N(CDROM_DRIVE_STATUS),
};

#endif
