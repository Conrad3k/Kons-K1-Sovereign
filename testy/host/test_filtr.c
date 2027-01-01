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
#include "k1_uslugi.h"
#include "wywolania.h"
#include "k1_test_host.h"

#define N(t) ((unsigned)(sizeof(t) / sizeof((t)[0])))

extern const struct k1_profil profile[K1_PROFIL_MAKS + 1]; /* src/nadzorca/profile.c */
void klatka_posrednika(struct k1_profil *p, int rodzina);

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
    /* a family's broker cannot make a call of another family (0.31.5): what the profile's list has only for the others */
    static const uint32_t nie_i915[] = { DRM_IOCTL_AMDGPU_CS, DRM_IOCTL_AMDGPU_GEM_VA, DRM_IOCTL_SYNCOBJ_CREATE,
                                         DRM_IOCTL_PRIME_FD_TO_HANDLE };
    static const uint32_t nie_amd[] = { DRM_IOCTL_I915_GEM_EXECBUFFER2_WR, DRM_IOCTL_I915_GEM_CREATE_EXT,
                                        DRM_IOCTL_I915_REG_READ };
    lista_karty(wa_posrednik, N(wa_posrednik), nie_posr, N(nie_posr));
    lista_karty(wa_posrednik_I915, N(wa_posrednik_I915), nie_i915, N(nie_i915));
    lista_karty(wa_posrednik_AMDGPU, N(wa_posrednik_AMDGPU), nie_amd, N(nie_amd));
    lista_karty(wa_posrednik_wspolne, N(wa_posrednik_wspolne), nie_i915, N(nie_i915));
    for (int r = 0; r <= K1_POSR_RODZINA_MAKS + 1; r++) { /* klatka_posrednika: every list is part of the profile's one */
        struct k1_profil p = profile[K1_PROFIL_POSREDNIK];
        EXPECT(p.warunki != NULL && p.n_warunkow == N(wa_posrednik));
        klatka_posrednika(&p, r);
        EXPECT(p.n_warunkow >= N(wa_posrednik_wspolne) &&
               (k1_rodzina_kart(r)->most ? p.n_warunkow > N(wa_posrednik_wspolne) : p.n_warunkow == N(wa_posrednik_wspolne)));
        for (unsigned i = 0; i < p.n_warunkow; i++) {
            unsigned j = 0;
            while (j < N(wa_posrednik) && wa_posrednik[j].wartosc != p.warunki[i].wartosc)
                j++;
            EXPECT(j < N(wa_posrednik));
        }
    }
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
    p.n_warunkow = 240;
    EXPECT(k1_filtr_profilu(&f, &p) == 0);
    WOLNO(&f, SYS_ioctl, 1, 240, 0);
    NIE_WOLNO(&f, SYS_ioctl, 1, 241, 0);
    p.n_warunkow = 300; /* more than a jump goes: never a filter cut short */
    EXPECT(k1_filtr_profilu(&f, &p) == -1);
    for (unsigned i = 0; i < N(w); i++)
        w[i].nr = SYS_getsockopt; /* six instructions each: more than the filter holds */
    p.n_warunkow = 100;
    EXPECT(k1_filtr_profilu(&f, &p) == -1);
    k1_filtr_bez_execve(&f);
    WOLNO(&f, SYS_read, 0, 0, 0);
    WOLNO(&f, SYS_ioctl, 0, 0, 0);
    NIE_WOLNO(&f, SYS_execve, 0, 0, 0);
    NIE_WOLNO(&f, SYS_execveat, 0, 0, 0);
}

/* 0.31.5 (ADR 0127): listen and accept4 are there since Bluetooth — nadzorca opens the three listening channels, the service in
 * its sandbox takes what comes to them; accept4 by a filter's sum only. */
/* 0.29.5 (ADR 0112): the filter of nadzorca, which every process it starts inherits. A call of a service that it refused
 * would end that service on the computer that needs it — so each call and each condition of every profile is tried. */
static void suma(void)
{
    static const struct k1_profil wlasny = { .nazwa = "nadzorca", .wywolania = sc_nadzorca, .n_wywolan = N(sc_nadzorca),
                                             .warunki = wa_nadzorca, .n_warunkow = N(wa_nadzorca) };
    static const long nigdy[] = { SYS_mount, SYS_umount2, SYS_move_mount, SYS_open_tree, SYS_mount_setattr, SYS_fsopen,
                                  SYS_fsconfig, SYS_fsmount, SYS_pivot_root, SYS_chroot, SYS_unshare, SYS_setns, SYS_ptrace,
                                  SYS_process_vm_readv, SYS_process_vm_writev, SYS_init_module, SYS_finit_module,
                                  SYS_delete_module, SYS_kexec_load, SYS_kexec_file_load, SYS_bpf, SYS_perf_event_open,
                                  SYS_reboot, SYS_mknod, SYS_mknodat, SYS_chmod, SYS_fchmodat, SYS_chown, SYS_fchownat,
                                  SYS_link, SYS_symlink, SYS_rename, SYS_accept, SYS_capset,
                                  SYS_keyctl, SYS_add_key, SYS_userfaultfd, SYS_io_uring_setup, SYS_iopl, SYS_ioperm,
                                  SYS_swapon, SYS_execveat, SYS_personality, SYS_open_by_handle_at, SYS_clone3 };
    const struct seccomp_data kvm = { .nr = SYS_ioctl, .arch = AUDIT_ARCH_X86_64, .args = { 5, 0xae80 } }; /* KVM_RUN */
    static struct k1_filtr_suma s, mala;
    static struct k1_filtr f;
    static struct k1_warunek w[K1_SUMA_WARUNKOW + 1];
    const struct k1_profil duzy = { .nazwa = "test", .warunki = w, .n_warunkow = N(w) };
    unsigned kroki, sprawdzone = 0;
    EXPECT(k1_filtr_suma(&s, &wlasny, profile, K1_PROFIL_MAKS + 1) == 0);
    EXPECT(k1_filtr_profilu(&f, &s.p) == 0);
    for (unsigned i = 0; i <= K1_PROFIL_MAKS; i++) {
        for (unsigned j = 0; j < profile[i].n_wywolan; j++, sprawdzone++)
            WOLNO(&f, profile[i].wywolania[j], 0, 0, 0);
        for (unsigned j = 0; j < profile[i].n_warunkow; j++, sprawdzone++) {
            const struct k1_warunek *m = &profile[i].warunki[j];
            struct seccomp_data d = { .nr = (int)m->nr, .arch = AUDIT_ARCH_X86_64 };
            d.args[m->arg] = m->wartosc;
            EXPECT(uruchom(&f, &d, &kroki) == SECCOMP_RET_ALLOW);
        }
    }
    EXPECT(sprawdzone > 500);
    for (unsigned i = 0; i < N(sc_nadzorca); i++)
        WOLNO(&f, sc_nadzorca[i], 0, 0, 0);
    for (unsigned i = 0; i < N(nigdy); i++)
        NIE_WOLNO(&f, nigdy[i], 0, 0, 0);
    for (unsigned i = 0; i <= K1_PROFIL_MAKS; i++) /* no service opens a door of its own, one takes what comes to nadzorca's */
        for (unsigned j = 0; j < profile[i].n_wywolan; j++)
            EXPECT(profile[i].wywolania[j] != SYS_listen && (profile[i].wywolania[j] != SYS_accept4 || i == K1_PROFIL_BLUETOOTH));
    /* absolute whatever the profiles say */
    NIE_WOLNO(&f, SYS_mmap, 0, 4096, PROT_READ | PROT_EXEC);
    NIE_WOLNO(&f, SYS_mprotect, 0, 4096, PROT_EXEC);
    /* one family of sockets, one option, one action beside the ones on the list */
    WOLNO(&f, SYS_socket, AF_NETLINK, 0, 0);
    NIE_WOLNO(&f, SYS_socket, AF_UNIX, 0, 0);
    NIE_WOLNO(&f, SYS_socket, AF_INET6, 0, 0);
    NIE_WOLNO(&f, SYS_syslog, 5 /* CLEAR */, 0, 0);
    NIE_WOLNO(&f, SYS_prctl, PR_SET_SECCOMP, 0, 0);
    NIE_WOLNO(&f, SYS_ioctl, 5, 0x5412 /* TIOCSTI */, 0);
    NIE_WOLNO(&f, SYS_ioctl, 5, 0x1261 + 0x100 /* past BLKFLSBUF */, 0);
    EXPECT(uruchom(&f, &kvm, &kroki) == SECCOMP_RET_ALLOW && kroki <= 16); /* beside the VMM's own filter, at each exit */
    /* more than it holds: said, never cut short */
    for (unsigned i = 0; i < N(w); i++)
        w[i] = (struct k1_warunek){ SYS_ioctl, 1, 0xffffffffu, i };
    EXPECT(k1_filtr_suma(&mala, &wlasny, &duzy, 1) == -1);
}

#include "../ladowacz/wywolania.h"

static void ladowacz_filtr(void)
{
    static const struct k1_profil p = { .nazwa = "ladowacz", .wywolania = sc_ladowacz, .n_wywolan = K1_LAD_N_WYWOLAN,
                                        .warunki = wa_ladowacz, .n_warunkow = N(wa_ladowacz) };
    struct k1_filtr f, bez;
    EXPECT(k1_filtr_profilu(&f, &p) == 0);
    k1_filtr_bez_execve(&bez);
    WOLNO(&f, SYS_read, 0, 0, 0);
    NIE_WOLNO(&f, SYS_mmap, 0, 4096, PROT_READ | PROT_EXEC);
    NIE_WOLNO(&f, SYS_mprotect, 0, 4096, PROT_EXEC);
    NIE_WOLNO(&f, 0x40000000 | SYS_read, 0, 0, 0);
    WOLNO(&f, SYS_openat, 5, 0, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    NIE_WOLNO(&f, SYS_openat, 5, 0, O_WRONLY | O_CLOEXEC);
    NIE_WOLNO(&f, SYS_openat, 5, 0, O_RDWR | O_CLOEXEC);
    NIE_WOLNO(&f, SYS_openat, 5, 0, O_RDONLY | O_CREAT);
    NIE_WOLNO(&f, SYS_openat, 5, 0, O_RDONLY | O_TRUNC);
    NIE_WOLNO(&f, SYS_openat, 5, 0, O_RDONLY | O_APPEND);
    WOLNO(&f, SYS_finit_module, 5, 0, 0);
    NIE_WOLNO(&f, SYS_finit_module, 5, 0, 1); /* MODULE_INIT_IGNORE_MODVERSIONS */
    NIE_WOLNO(&f, SYS_finit_module, 5, 0, 2); /* MODULE_INIT_IGNORE_VERMAGIC */
    NIE_WOLNO(&f, SYS_init_module, 0, 0, 0);
    NIE_WOLNO(&f, SYS_delete_module, 0, 0, 0);
    NIE_WOLNO(&f, SYS_mount, 0, 0, 0);
    NIE_WOLNO(&f, SYS_umount2, 0, 0, 0);
    NIE_WOLNO(&f, SYS_fsopen, 0, 0, 0);
    NIE_WOLNO(&f, SYS_fsconfig, 0, 0, 0);
    NIE_WOLNO(&f, SYS_fsmount, 0, 0, 0);
    NIE_WOLNO(&f, SYS_capset, 0, 0, 0);
    NIE_WOLNO(&f, SYS_socket, AF_INET, 0, 0);
    NIE_WOLNO(&f, SYS_ioctl, 5, 0, 0);
    WOLNO(&f, SYS_fork, 0, 0, 0); /* ADR 0138: a worker and the one that watches it */
    WOLNO(&f, SYS_prctl, PR_SET_PDEATHSIG, 0, 0);
    NIE_WOLNO(&f, SYS_prctl, PR_SET_SECUREBITS, 0, 0);
    NIE_WOLNO(&f, SYS_clone, 0, 0, 0);
    NIE_WOLNO(&f, SYS_ptrace, 0, 0, 0);
    NIE_WOLNO(&bez, SYS_execve, 0, 0, 0);
    NIE_WOLNO(&bez, SYS_execveat, 0, 0, 0);
}

int main(void)
{
    karty();
    mieszany();
    brzegi();
    suma();
    ladowacz_filtr();
    return K1_TEST_KONIEC("test_filtr");
}
