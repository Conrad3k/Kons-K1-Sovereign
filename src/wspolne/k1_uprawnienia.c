/* K1 — capabilities, Landlock, seccomp: see k1_uprawnienia.h. */
#include "k1_uprawnienia.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <linux/capability.h>
#include <linux/landlock.h>
#include <linux/seccomp.h>
#include <linux/securebits.h>

#define LL_FS_WSZYSTKO ((LANDLOCK_ACCESS_FS_IOCTL_DEV << 1) - 1) /* all 16 rights of ABI >= 5 */
#define LL_ABI 6                                                  /* the scopes */

int k1_uprawnienia_granica(uint64_t zostaja)
{
    if (prctl(PR_SET_SECUREBITS, SECBIT_NOROOT | SECBIT_NOROOT_LOCKED | SECBIT_KEEP_CAPS_LOCKED |
                                     SECBIT_NO_CAP_AMBIENT_RAISE | SECBIT_NO_CAP_AMBIENT_RAISE_LOCKED,
              0, 0, 0) != 0 ||
        prctl(PR_CAP_AMBIENT, PR_CAP_AMBIENT_CLEAR_ALL, 0, 0, 0) != 0)
        return -1;
    for (unsigned c = 0; c <= 63; c++) {
        if (zostaja >> c & 1 || prctl(PR_CAPBSET_DROP, (unsigned long)c, 0, 0, 0) == 0)
            continue;
        return errno == EINVAL ? 0 : -1; /* EINVAL: past CAP_LAST_CAP */
    }
    return 0;
}

int k1_uprawnienia_zostaw(uint64_t zostaja)
{
    struct __user_cap_header_struct h = { .version = _LINUX_CAPABILITY_VERSION_3, .pid = 0 };
    struct __user_cap_data_struct d[2], jest[2];
    if (k1_uprawnienia_granica(zostaja) != 0)
        return -1;
    memset(d, 0, sizeof d);
    memset(jest, 0, sizeof jest);
    d[0].permitted = d[0].effective = (uint32_t)zostaja;
    d[1].permitted = d[1].effective = (uint32_t)(zostaja >> 32);
    if (syscall(SYS_capset, &h, d) != 0 || syscall(SYS_capget, &h, jest) != 0)
        return -1;
    if (memcmp(d, jest, sizeof d) != 0) { /* verify, do not assume */
        errno = EPERM;
        return -1;
    }
    return 0;
}

static int dodaj(int zbior, const struct k1_regula *r)
{
    struct landlock_path_beneath_attr a;
    int fd = r->fd >= 0 ? r->fd : open(r->sciezka, O_PATH | O_CLOEXEC), w, e;
    if (fd < 0)
        return -1;
    memset(&a, 0, sizeof a);
    a.allowed_access = r->prawa;
    a.parent_fd = fd;
    w = (int)syscall(SYS_landlock_add_rule, zbior, LANDLOCK_RULE_PATH_BENEATH, &a, 0);
    e = errno;
    if (fd != r->fd)
        close(fd);
    errno = e;
    return w;
}

int k1_landlock(const struct k1_regula *r, unsigned n, uint64_t siec, uint64_t zakres)
{
    struct landlock_ruleset_attr attr;
    int zbior;
    if (syscall(SYS_landlock_create_ruleset, NULL, 0, LANDLOCK_CREATE_RULESET_VERSION) < LL_ABI) {
        errno = ENOSYS;
        return -1;
    }
    memset(&attr, 0, sizeof attr);
    attr.handled_access_fs = LL_FS_WSZYSTKO;
    attr.handled_access_net = siec;
    attr.scoped = zakres;
    zbior = (int)syscall(SYS_landlock_create_ruleset, &attr, sizeof attr, 0);
    if (zbior < 0)
        return -1;
    for (unsigned i = 0; i < n; i++)
        if (dodaj(zbior, &r[i]) != 0)
            return -1; /* the caller ends: the set closes with it */
    if (syscall(SYS_landlock_restrict_self, zbior, 0) != 0)
        return -1;
    close(zbior);
    return 0;
}

int k1_filtr_zaladuj(struct k1_filtr *f)
{
    struct sock_fprog prog = { .len = (unsigned short)f->n, .filter = f->k };
    return f->za_dlugi ? -1 : (int)syscall(SYS_seccomp, SECCOMP_SET_MODE_FILTER, 0, &prog);
}
