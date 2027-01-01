/* K1 ladowacz — the system calls of the module loader once sterowniki.img is mounted (0.33.0, ADR 0134).
 *
 * Compared with the built binary at every build by scripts/sprawdz-wywolania.py (like init and nadzorca, ADR 0112).
 * After mounting /rdzen/jadro/sterowniki and dropping to UID 116 with CAP_SYS_MODULE alone, ladowacz may use only the
 * base calls (without execve/execveat), read-only openat (constrained by Landlock to /rdzen/jadro/sterowniki), and
 * finit_module with flags == 0. Any other call ends it with SIGSYS (code 159). */
#ifndef K1_LADOWACZ_WYWOLANIA_H
#define K1_LADOWACZ_WYWOLANIA_H

#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/syscall.h>

#include "k1_klatka.h"

/* Beyond the base (k1_filtr_baza): a worker and the one that watches it (ADR 0138). execve stays refused. */
static const long sc_ladowacz[] = { SYS_fork, SYS_wait4, SYS_pipe2, SYS_kill };
#define K1_LAD_N_WYWOLAN (sizeof sc_ladowacz / sizeof sc_ladowacz[0])

static const struct k1_warunek wa_ladowacz[] = {
    /* Read-only opens only (Landlock further confines paths to /rdzen/jadro/sterowniki). */
    { SYS_openat, 2, (uint32_t)(O_ACCMODE | O_CREAT | O_TRUNC | O_APPEND), 0 },
    /* Signed modules from a file descriptor only; never ignore vermagic/modversions. */
    { SYS_finit_module, 2, 0xffffffffu, 0 },
    /* A worker ends with the one that watches it. */
    { SYS_prctl, 0, 0xffffffffu, PR_SET_PDEATHSIG },
};

/* Startup (mount / modules_disabled lock + self-sandbox) only; refused once the filter is loaded. */
static const long sc_ladowacz_przed[] = {
    SYS_stat, SYS_mount, SYS_fsopen, SYS_fsconfig, SYS_fsmount, SYS_setrlimit, SYS_prlimit64, SYS_setgroups,
    SYS_setresgid, SYS_setresuid, SYS_tkill, SYS_capget, SYS_capset, SYS_landlock_create_ruleset,
    SYS_landlock_add_rule, SYS_landlock_restrict_self,
};

/* Code linked from musl / k1_kanal / k1_memfd / k1_uprawnienia / k1_log that is never reached after lockdown. */
static const long sc_ladowacz_nigdy[] = {
    SYS_open, SYS_syslog, SYS_ioctl, SYS_futex, SYS_lstat, SYS_gettimeofday, SYS_socketpair, SYS_setsockopt, SYS_sync,
    SYS_umount2, SYS_memfd_create, SYS_pipe,
};

#endif
