/* K1 — test of the sandbox's seccomp filters (src/wspolne/k1_filtr.c, 0.26.0, ADR 0097): the programs are run here by a
 * small interpreter of the classic BPF they use, for calls that must pass and calls that must not — on the lists of the
 * graphics card's ioctls (src/nadzorca/ioctle_karty.h) and on a profile with a type and other conditions. */
#include <linux/audit.h>
#include <linux/seccomp.h>
#include <stddef.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>

#include "ioctle_karty.h"
#include "k1_filtr.h"
#include "k1_test_host.h"

#define N(t) ((unsigned)(sizeof(t) / sizeof((t)[0])))

/* The filter's answer for one call; *kroki: how many instructions it took. */
static uint32_t uruchom(const struct k1_filtr *f, const struct seccomp_data *d, unsigned *kroki)
{
    uint32_t a = 0;
    *kroki = 0;
    for (unsigned i = 0; i < f->n; i++) {
        const struct sock_filter *k = &f->k[i];
        (*kroki)++;
        switch (k->code) {
        case BPF_LD | BPF_W | BPF_ABS:
            EXPECT(k->k + 4 <= sizeof *d);
            memcpy(&a, (const uint8_t *)d + k->k, 4);
            break;
        case BPF_ALU | BPF_AND | BPF_K:
            a &= k->k;
            break;
        case BPF_JMP | BPF_JEQ | BPF_K:
            i += a == k->k ? k->jt : k->jf;
            break;
        case BPF_JMP | BPF_JGE | BPF_K:
            i += a >= k->k ? k->jt : k->jf;
            break;
        case BPF_RET | BPF_K:
            return k->k;
        default:
            EXPECT(!"an instruction the filters do not use");
        }
    }
    EXPECT(!"the end without an answer");
    return 0;
}

static uint32_t wywolanie(const struct k1_filtr *f, long nr, uint64_t a0, uint64_t a1, uint64_t a2)
{
    struct seccomp_data d = { .nr = (int)nr, .arch = AUDIT_ARCH_X86_64, .args = { a0, a1, a2 } };
    unsigned kroki;
    return uruchom(f, &d, &kroki);
}
#define WOLNO(...) EXPECT(wywolanie(__VA_ARGS__) == SECCOMP_RET_ALLOW)
#define NIE_WOLNO(...) EXPECT(wywolanie(__VA_ARGS__) == SECCOMP_RET_TRAP)

/* What no profile changes: the base, no executable memory, another architecture. */
static void baza(const struct k1_filtr *f)
{
    struct seccomp_data d = { .nr = SYS_read, .arch = AUDIT_ARCH_I386 };
    unsigned kroki;
    EXPECT(uruchom(f, &d, &kroki) == SECCOMP_RET_KILL_PROCESS);
    WOLNO(f, SYS_read, 0, 0, 0);
    WOLNO(f, SYS_execve, 0, 0, 0);
    WOLNO(f, SYS_mmap, 0, 4096, PROT_READ | PROT_WRITE);
    NIE_WOLNO(f, SYS_mmap, 0, 4096, PROT_READ | PROT_EXEC);
    NIE_WOLNO(f, SYS_mprotect, 0, 4096, PROT_EXEC);
    WOLNO(f, SYS_prctl, PR_SET_DUMPABLE, 0, 0);
    NIE_WOLNO(f, SYS_prctl, PR_SET_NAME, 0, 0);
    NIE_WOLNO(f, SYS_openat, 0, 0, 0);
    NIE_WOLNO(f, SYS_socket, 0, 0, 0);
    NIE_WOLNO(f, SYS_execveat, 0, 0, 0);
    NIE_WOLNO(f, 0x40000000 | SYS_read, 0, 0, 0); /* x32 */
}

/* A card's list: every number on it passes, each of its neighbours — the same call with another size or direction, the
 * next numbers of the type — only when it is on the list too; `nie`: calls that must not be there. */
static void lista_karty(const struct k1_warunek *w, unsigned n, const uint32_t *nie, unsigned n_nie)
{
    const struct k1_profil p = { .nazwa = "test", .warunki = w, .n_warunkow = n };
    struct k1_filtr f;
    EXPECT(k1_filtr_profilu(&f, &p) == 0);
    baza(&f);
    for (unsigned i = 0; i < n; i++) {
        WOLNO(&f, SYS_ioctl, 4, w[i].wartosc, 0);
        for (unsigned j = 0; j < i; j++)
            EXPECT(w[i].wartosc != w[j].wartosc); /* nothing twice */
    }
    for (uint32_t nr = 0; nr < 256; nr++) /* the whole type 'd' as a plain _IO: none of the lists has one */
        NIE_WOLNO(&f, SYS_ioctl, 4, 'd' << 8 | nr, 0);
    for (unsigned i = 0; i < n_nie; i++)
        NIE_WOLNO(&f, SYS_ioctl, 4, nie[i], 0);
    NIE_WOLNO(&f, SYS_ioctl, 1, 0x5412 /* TIOCSTI */, 0);
}

static void karty(void)
{
    static const uint32_t nie_ekran[] = { DRM_IOCTL_SET_MASTER, DRM_IOCTL_DROP_MASTER, DRM_IOCTL_MODE_CURSOR,
                                          DRM_IOCTL_MODE_CREATE_LEASE, DRM_IOCTL_PRIME_HANDLE_TO_FD, DRM_IOCTL_GEM_FLINK,
                                          DRM_IOCTL_I915_GEM_EXECBUFFER2_WR, DRM_IOCTL_AMDGPU_CS };
    static const uint32_t nie_filmy[] = { DRM_IOCTL_GEM_OPEN, DRM_IOCTL_GEM_FLINK, DRM_IOCTL_AUTH_MAGIC,
                                          DRM_IOCTL_I915_PERF_OPEN, DRM_IOCTL_MODE_GETRESOURCES, DRM_IOCTL_AMDGPU_CS };
    static const uint32_t nie_posr[] = { DRM_IOCTL_GEM_OPEN, DRM_IOCTL_I915_GEM_USERPTR, DRM_IOCTL_I915_PERF_OPEN,
                                         DRM_IOCTL_AMDGPU_GEM_USERPTR, DRM_IOCTL_AMDGPU_SCHED, DRM_IOCTL_AMDGPU_VM,
                                         DRM_IOCTL_MODE_GETRESOURCES, DRM_IOCTL_MODE_SETCRTC, DMA_BUF_IOCTL_SYNC };
    lista_karty(wa_ekran, N(wa_ekran), nie_ekran, N(nie_ekran));
    lista_karty(wa_filmy, N(wa_filmy), nie_filmy, N(nie_filmy));
    lista_karty(wa_posrednik, N(wa_posrednik), nie_posr, N(nie_posr));
}

/* A type and exact numbers together, a condition on another call, a call of the profile's own list. */
static void mieszany(void)
{
    static const long sc[] = { SYS_futex };
    static const struct k1_warunek w[] = { { SYS_ioctl, 1, 0xff00u, 0xae00u },
                                           { SYS_getsockopt, 2, 0xffffffffu, 4 },
                                           { SYS_ioctl, 1, 0xffffffffu, 0x1234u },
                                           { SYS_getsockopt, 2, 0xffffffffu, 9 },
                                           { SYS_mmap, 2, PROT_EXEC, PROT_EXEC } }; /* the base refused it before */
    const struct k1_profil p = { .nazwa = "test", .wywolania = sc, .n_wywolan = N(sc), .warunki = w, .n_warunkow = N(w) };
    const struct seccomp_data kvm = { .nr = SYS_ioctl, .arch = AUDIT_ARCH_X86_64, .args = { 5, 0xae80 } }; /* KVM_RUN */
    struct k1_filtr f;
    unsigned kroki;
    EXPECT(k1_filtr_profilu(&f, &p) == 0);
    baza(&f);
    WOLNO(&f, SYS_futex, 0, 0, 0);
    WOLNO(&f, SYS_ioctl, 5, 0xae80, 0);
    WOLNO(&f, SYS_ioctl, 5, 0xffffffff0000ae80ull, 0); /* the kernel takes the low half of the number as well */
    WOLNO(&f, SYS_ioctl, 5, 0x1234, 0);
    NIE_WOLNO(&f, SYS_ioctl, 5, 0x1235, 0);
    NIE_WOLNO(&f, SYS_ioctl, 5, 0xaf80, 0);
    WOLNO(&f, SYS_getsockopt, 0, 0, 4);
    WOLNO(&f, SYS_getsockopt, 0, 0, 9);
    NIE_WOLNO(&f, SYS_getsockopt, 0, 0, 5);
    EXPECT(uruchom(&f, &kvm, &kroki) == SECCOMP_RET_ALLOW && kroki <= 10); /* short: it runs at each exit of a zone */
}

static void brzegi(void)
{
    static struct k1_warunek w[300];
    struct k1_profil p = { .nazwa = "test", .warunki = w };
    struct k1_filtr f;
    EXPECT(k1_filtr_profilu(&f, &p) == 0); /* no condition: ioctl refused like any other call */
    baza(&f);
    NIE_WOLNO(&f, SYS_ioctl, 1, 0xae80, 0);
    for (unsigned i = 0; i < N(w); i++)
        w[i] = (struct k1_warunek){ SYS_ioctl, 1, 0xffffffffu, i + 1 };
    p.n_warunkow = 100;
    EXPECT(k1_filtr_profilu(&f, &p) == 0);
    WOLNO(&f, SYS_ioctl, 1, 100, 0);
    NIE_WOLNO(&f, SYS_ioctl, 1, 101, 0);
    p.n_warunkow = 200; /* more than fits: never a filter cut short */
    EXPECT(k1_filtr_profilu(&f, &p) == -1);
    p.n_warunkow = 300;
    EXPECT(k1_filtr_profilu(&f, &p) == -1);
    k1_filtr_bez_execve(&f);
    WOLNO(&f, SYS_read, 0, 0, 0);
    WOLNO(&f, SYS_ioctl, 0, 0, 0);
    NIE_WOLNO(&f, SYS_execve, 0, 0, 0);
    NIE_WOLNO(&f, SYS_execveat, 0, 0, 0);
}

int main(void)
{
    karty();
    mieszany();
    brzegi();
    return K1_TEST_KONIEC("test_filtr");
}
