/* K1 — what a process gives up for good: capabilities, files, system calls (0.29.5, ADR 0112). The one place with these
 * steps: the sandbox of the services (k1_klatka.c), of nadzorca (nadzorca/klatka_nadzorcy.c) and PID 1 (init/main.c).
 * Every function: 0, or -1 with errno — the caller ends (fail closed), it never goes on with more than it asked for. */
#ifndef K1_UPRAWNIENIA_H
#define K1_UPRAWNIENIA_H

#include <stdint.h>

#include "k1_filtr.h"

#define K1_UPR(cap) (UINT64_C(1) << (cap)) /* CAP_* of linux/capability.h as a bit */

/* Root without the powers of root: an exec by UID 0 gives no capability back (SECBIT_NOROOT, locked), nothing ambient,
 * and only `zostaja` stay in the bounding set. The process keeps what it has now. */
int k1_uprawnienia_granica(uint64_t zostaja);
/* The same, and the process itself keeps only `zostaja` (permitted and effective; nothing inheritable) — read back from
 * the kernel. */
int k1_uprawnienia_zostaw(uint64_t zostaja);

/* Landlock: what each rule allows below its file or directory (`fd` when >= 0, else the path); any other access of the
 * file system is refused, and so is every (re|u)mount (security/landlock/fs.c). `siec`: the LANDLOCK_ACCESS_NET_* refused
 * for every port, `zakres`: the LANDLOCK_SCOPE_*. Needs no_new_privs. */
struct k1_regula {
    const char *sciezka;
    int fd;
    uint64_t prawa;
};
int k1_landlock(const struct k1_regula *r, unsigned n, uint64_t siec, uint64_t zakres);

/* Loads a filter (k1_filtr.h) for this process and everything it starts. Needs no_new_privs. */
int k1_filtr_zaladuj(struct k1_filtr *f);

#endif
