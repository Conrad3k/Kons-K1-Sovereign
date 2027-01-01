#include "k1_klatka.h"

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <linux/capability.h>
#include <linux/landlock.h>
#include <linux/sched/types.h>

#include "k1_filtr.h"
#include "k1_log.h"
#include "k1_uprawnienia.h"
#include "k1_uslugi.h"

#define TAG "K1-KLATKA"
#define CGROUP "/rdzen/jadro/sys/fs/cgroup"
#define PROC "/rdzen/jadro/proc"

static int zapisz_plik(const char *sciezka, const char *tresc)
{
    size_t len = strlen(tresc);
    ssize_t n;
    int fd = open(sciezka, O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return -1;
    do {
        n = write(fd, tresc, len);
    } while (n < 0 && errno == EINTR);
    close(fd);
    return n == (ssize_t)len ? 0 : -1;
}

int k1_klatka_cgroupy(void)
{
    /* the kernel makes the root of cgroup2 with 0555: a root without CAP_DAC_OVERRIDE (ADR 0112) makes no group in it */
    if (chmod(CGROUP, 0755) != 0)
        return -1;
    return zapisz_plik(CGROUP "/cgroup.subtree_control", "+memory +pids");
}

int k1_klatka_grupa(const struct k1_profil *p)
{
    char sciezka[128], wartosc[32];
    if (snprintf(sciezka, sizeof sciezka, CGROUP "/%s", p->nazwa) >= (int)sizeof sciezka)
        return -1;
    if (mkdir(sciezka, 0755) != 0 && errno != EEXIST)
        return -1;
    snprintf(sciezka, sizeof sciezka, CGROUP "/%s/memory.max", p->nazwa);
    snprintf(wartosc, sizeof wartosc, "%llu", (unsigned long long)p->pamiec);
    if (zapisz_plik(sciezka, wartosc) != 0)
        return -1;
    snprintf(sciezka, sizeof sciezka, CGROUP "/%s/memory.min", p->nazwa);
    snprintf(wartosc, sizeof wartosc, "%llu", (unsigned long long)p->chronione);
    if (zapisz_plik(sciezka, wartosc) != 0)
        return -1;
    snprintf(sciezka, sizeof sciezka, CGROUP "/%s/memory.oom.group", p->nazwa);
    if (zapisz_plik(sciezka, "1") != 0)
        return -1;
    snprintf(sciezka, sizeof sciezka, CGROUP "/%s/pids.max", p->nazwa);
    snprintf(wartosc, sizeof wartosc, "%u", 1 + p->watki);
    return zapisz_plik(sciezka, wartosc);
}

/* ---- the last step: the program's own files (Landlock) and system calls (seccomp) ---- */

static void zamknij_klatke(const struct k1_profil *p, const char *program)
{
    static struct k1_filtr f;
    const struct k1_regula r = { program, -1, LANDLOCK_ACCESS_FS_EXECUTE | LANDLOCK_ACCESS_FS_READ_FILE };
    if (k1_landlock(&r, 1, LANDLOCK_ACCESS_NET_BIND_TCP | LANDLOCK_ACCESS_NET_CONNECT_TCP,
                    LANDLOCK_SCOPE_ABSTRACT_UNIX_SOCKET | LANDLOCK_SCOPE_SIGNAL) != 0) {
        k1_log(TAG, "%s: Landlock: %s", p->nazwa, strerror(errno));
        _exit(126);
    }
    if (k1_filtr_profilu(&f, p) != 0)
        k1_koniec(TAG, "%s: filtr seccomp za długi", p->nazwa);
    if (k1_filtr_zaladuj(&f) != 0) {
        k1_log(TAG, "%s: seccomp: %s", p->nazwa, strerror(errno));
        _exit(126);
    }
}

/* ---- credentials and capabilities ---- */

static void porzuc_uprawnienia(const struct k1_profil *p)
{
    struct __user_cap_header_struct h = { .version = _LINUX_CAPABILITY_VERSION_3, .pid = 0 };
    struct __user_cap_data_struct d[2];

    /* Root inside the service would not regain capabilities, keep_caps stays off for good. */
    if (k1_uprawnienia_granica(0) != 0) {
        k1_log(TAG, "%s: uprawnienia: %s", p->nazwa, strerror(errno));
        _exit(126);
    }
    if (setgroups(0, NULL) != 0 || setresgid(p->uid, p->uid, p->uid) != 0 || setresuid(p->uid, p->uid, p->uid) != 0) {
        k1_log(TAG, "%s: zmiana UID/GID: %s", p->nazwa, strerror(errno));
        _exit(126);
    }
    /* A non-root UID without keep_caps has an empty permitted set — verify, do not assume. */
    memset(d, 0, sizeof d);
    if (syscall(SYS_capget, &h, d) != 0 || d[0].permitted || d[0].effective || d[0].inheritable || d[1].permitted ||
        d[1].effective || d[1].inheritable) {
        k1_log(TAG, "%s: capabilities nie zostały usunięte", p->nazwa);
        _exit(126);
    }
}

static void limit(int zasob, rlim_t v, const char *nazwa)
{
    struct rlimit r = { v, v };
    if (setrlimit(zasob, &r) != 0) {
        k1_log(TAG, "%s: setrlimit: %s", nazwa, strerror(errno));
        _exit(126);
    }
}

/* Still the ordinary scheduling class (no real-time one: a service that loops must not take a processor whole), only its
 * weight and its slice. Fail closed as every other step. */
static void pierwszenstwo(const struct k1_profil *p)
{
    struct sched_attr a = { .size = sizeof a, .sched_nice = p->pierwszenstwo,
                            .sched_runtime = (uint64_t)p->odcinek_us * 1000u };
    if (p->pierwszenstwo == 0 && p->odcinek_us == 0)
        return;
    if (syscall(SYS_sched_setattr, 0, &a, 0) != 0) {
        k1_log(TAG, "%s: sched_setattr: %s", p->nazwa, strerror(errno));
        _exit(126);
    }
}

/* Now, while /proc/self is still root's: from outside nadzorca could not write it before the service made itself
 * non-dumpable (the entry belongs to the service's UID, and nadzorca has no CAP_DAC_OVERRIDE: ADR 0112). */
static void kolej_oom(const struct k1_profil *p)
{
    char v[12];
    if (p->oom == 0)
        return;
    snprintf(v, sizeof v, "%d", p->oom);
    if (zapisz_plik(PROC "/self/oom_score_adj", v) != 0) {
        k1_log(TAG, "%s: oom_score_adj: %s", p->nazwa, strerror(errno));
        _exit(126);
    }
}

void k1_klatka_uruchom(const struct k1_profil *p, const char *program, char *const argv[], int ostatni_fd)
{
    char *const envp[] = { NULL };

    {
        char sciezka[128];
        snprintf(sciezka, sizeof sciezka, CGROUP "/%s/cgroup.procs", p->nazwa);
        if (zapisz_plik(sciezka, "0") != 0) {
            k1_log(TAG, "%s: cgroup: %s", p->nazwa, strerror(errno));
            _exit(126);
        }
    }
    /* Every descriptor above the ones set up for the service, whatever its number. */
    if (syscall(SYS_close_range, (unsigned)ostatni_fd + 1u, ~0u, 0u) != 0) {
        k1_log(TAG, "%s: close_range: %s", p->nazwa, strerror(errno));
        _exit(126);
    }
    umask(0077);
    if (chdir("/") != 0)
        _exit(126);
    limit(RLIMIT_NOFILE, p->pliki, p->nazwa);
    limit(RLIMIT_CORE, 0, p->nazwa);
    limit(RLIMIT_MEMLOCK, 0, p->nazwa);
    limit(RLIMIT_NICE, p->wraca ? 20 : 0, p->nazwa); /* 20: the ordinary nice 0 (can_nice, kernel/sched/syscalls.c) */
    limit(RLIMIT_FSIZE, (rlim_t)p->rozmiar_pliku, p->nazwa);
    if (p->czas_cpu > 0)
        limit(RLIMIT_CPU, (rlim_t)p->czas_cpu, p->nazwa);
    if (p->przestrzen > 0)
        limit(RLIMIT_AS, (rlim_t)p->przestrzen, p->nazwa);

    pierwszenstwo(p);
    kolej_oom(p);
    porzuc_uprawnienia(p);
    if (prctl(PR_SET_PDEATHSIG, SIGKILL, 0, 0, 0) != 0 || prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0) {
        k1_log(TAG, "%s: prctl: %s", p->nazwa, strerror(errno));
        _exit(126);
    }
    zamknij_klatke(p, program);
    execve(program, argv, envp);
    k1_log(TAG, "%s: execve %s: %s", p->nazwa, program, strerror(errno));
    _exit(127);
}

/* ---- inside the service ---- */

static const char *tag_uslugi = "K1";

static void sigsys(int sig, siginfo_t *si, void *ctx)
{
    (void)sig;
    (void)ctx;
    k1_log(tag_uslugi, "zabronione wywołanie systemowe nr %d — koniec (seccomp)", si->si_syscall);
    _exit(K1_KOD_SECCOMP);
}

void k1_klatka_w_usludze(const char *tag)
{
    static struct k1_filtr f;
    struct sigaction sa;

    tag_uslugi = tag;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = sigsys;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGSYS, &sa, NULL) != 0)
        k1_koniec(tag, "sigaction(SIGSYS): %s", strerror(errno));
    /* Not dumpable: /proc/<pid> of the service belongs to root, no core dumps, no ptrace by its UID. */
    if (prctl(PR_SET_DUMPABLE, 0, 0, 0, 0) != 0)
        k1_koniec(tag, "PR_SET_DUMPABLE: %s", strerror(errno));
    k1_filtr_bez_execve(&f);
    if (k1_filtr_zaladuj(&f) != 0)
        k1_koniec(tag, "seccomp (bez execve): %s", strerror(errno));
}
