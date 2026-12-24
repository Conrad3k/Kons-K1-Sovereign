/* K1 init — the system calls of PID 1 once nadzorca runs (0.29.5, ADR 0112): wait for signals and children, end the
 * processes, switch the computer off. Beside them only the base (k1_filtr.c); compared with the built program at every
 * build (scripts/sprawdz-wywolania.py). Any other call ends PID 1 — a kernel panic, with its screen and a restart. */
#ifndef K1_INIT_WYWOLANIA_H
#define K1_INIT_WYWOLANIA_H

#include <sys/syscall.h>

static const long sc_init[] = {
    SYS_rt_sigtimedwait, SYS_wait4, SYS_kill, SYS_sync, SYS_reboot,
};

/* The start (main.c, up to start_supervisor) and the sandbox itself: refused afterwards. */
static const long sc_init_przed[] = {
    SYS_open, SYS_mount, SYS_umount2, SYS_chdir, SYS_umask, SYS_stat, SYS_fork, SYS_setsid, SYS_capget, SYS_capset,
    SYS_landlock_create_ruleset, SYS_landlock_add_rule, SYS_landlock_restrict_self,
};

/* k1_awaria's screen (k1_log.c) and what musl brings (its locks, its ways for older kernels): after the start only a
 * reboot() the kernel refused leads there, and then PID 1 ends either way. */
static const long sc_init_nigdy[] = {
    SYS_syslog, SYS_ioctl, SYS_futex, SYS_lstat, SYS_gettimeofday,
};

#endif
