/* K1 — the seccomp filters of the sandbox (k1_filtr.h).
 *
 * The kernel keeps, for each number, whether the filters allow it whatever its arguments (kernel/seccomp.c, the action
 * cache): such a call costs one bit. Only calls allowed under a condition run the program each time — and among those the
 * ones that repeat are ioctls: KVM_RUN of a zone's processors, the card's batches, the sound card's frames. So the
 * profile's ioctls stand first, one instruction for each exact number (0.26.0, ADR 0097; before: after the whole list,
 * six for each), and K1 has no JIT for BPF (jadro/k1.config), which would hide the difference. */
#include "k1_filtr.h"

#include <stddef.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/syscall.h>

#include <linux/audit.h>
#include <linux/seccomp.h>

#define ARCH_SET_FS_K1 0x1002 /* asm/prctl.h: ARCH_SET_FS */
#define SKOK_MAKS 255u        /* the farthest a conditional jump of classic BPF goes */
#define DOKLADNIE 0xffffffffu /* the mask of a condition on the whole value */

/* System calls every K1 program needs (musl startup, memory, signals, time, its channels, log).
 * Not here, on purpose: open/openat (no file system), socket/connect/bind (channels are inherited),
 * clone/fork (pids.max = 1 anyway; a profile with threads gets clone with CLONE_THREAD only), kill, ptrace, mount, setuid & co., perf_event_open, bpf. */
const long k1_filtr_baza[] = {
    SYS_read,       SYS_write,          SYS_close,        SYS_exit,        SYS_exit_group,  SYS_rt_sigreturn,
    SYS_rt_sigprocmask, SYS_rt_sigaction, SYS_brk,       SYS_munmap,      SYS_mremap,      SYS_madvise,
    SYS_clock_gettime, SYS_clock_nanosleep, SYS_nanosleep, SYS_poll,      SYS_ppoll,       SYS_fcntl,
    SYS_fstat,      SYS_newfstatat,     SYS_lseek,        SYS_getpid,      SYS_gettid,      SYS_sendmsg,
    SYS_recvmsg,    SYS_sendto,         SYS_recvfrom,     SYS_seccomp,     SYS_set_tid_address,
    SYS_restart_syscall, SYS_execve, /* execve: only to start the service; k1_klatka_w_usludze forbids it */
};
const unsigned k1_filtr_baza_ile = sizeof k1_filtr_baza / sizeof k1_filtr_baza[0];

/* Absolute: no profile can allow what these refuse. */
static const struct k1_warunek baza_zakazy[] = {
    { SYS_mmap, 2, PROT_EXEC, 0 }, /* never executable memory */
    { SYS_mprotect, 2, PROT_EXEC, 0 },
};
static const struct k1_warunek baza_warunki[] = {
    { SYS_arch_prctl, 0, 0xffffffffu, ARCH_SET_FS_K1 }, /* musl: thread pointer */
    { SYS_prctl, 0, 0xffffffffu, PR_SET_DUMPABLE },
};

static void emituj(struct k1_filtr *f, uint16_t kod, uint8_t jt, uint8_t jf, uint32_t k)
{
    if (f->n >= K1_FILTR_MAKS) {
        f->za_dlugi = 1;
        return;
    }
    f->k[f->n++] = (struct sock_filter){ .code = kod, .jt = jt, .jf = jf, .k = k };
}

static void wczytaj_nr(struct k1_filtr *f)
{
    emituj(f, BPF_LD | BPF_W | BPF_ABS, 0, 0, offsetof(struct seccomp_data, nr));
}

static void wczytaj_arg(struct k1_filtr *f, unsigned arg)
{
    emituj(f, BPF_LD | BPF_W | BPF_ABS, 0, 0, (uint32_t)(offsetof(struct seccomp_data, args) + 8u * arg));
}

/* Header: wrong architecture → kill; x32 numbers → trap; A = syscall number. */
static void naglowek(struct k1_filtr *f)
{
    f->n = 0;
    f->za_dlugi = 0;
    emituj(f, BPF_LD | BPF_W | BPF_ABS, 0, 0, offsetof(struct seccomp_data, arch));
    emituj(f, BPF_JMP | BPF_JEQ | BPF_K, 1, 0, AUDIT_ARCH_X86_64);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_KILL_PROCESS);
    wczytaj_nr(f);
    emituj(f, BPF_JMP | BPF_JGE | BPF_K, 0, 1, 0x40000000u);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_TRAP);
}

static void pozwol(struct k1_filtr *f, long nr)
{
    emituj(f, BPF_JMP | BPF_JEQ | BPF_K, 0, 1, (uint32_t)nr);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_ALLOW);
}

/* nr matches → check (args[arg] & maska) == wartosc → allow, else trap (baza_zakazy) — or, for any other condition
 * (alternatywa), on to the next block with A = the number again; the filter ends in a trap, so a call no block allows is
 * still refused. A keeps the number on the "no match" path, so blocks can follow each other. */
static void pozwol_warunkowo(struct k1_filtr *f, const struct k1_warunek *w, int alternatywa)
{
    emituj(f, BPF_JMP | BPF_JEQ | BPF_K, 0, 5, (uint32_t)w->nr);
    wczytaj_arg(f, w->arg);
    emituj(f, BPF_ALU | BPF_AND | BPF_K, 0, 0, w->maska);
    emituj(f, BPF_JMP | BPF_JEQ | BPF_K, 0, 1, w->wartosc);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_ALLOW);
    if (alternatywa)
        wczytaj_nr(f);
    else
        emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_TRAP);
}

/* A condition on an ioctl's number (its second argument): these stand together in ioctle(). */
static int to_ioctl(const struct k1_warunek *w)
{
    return w->nr == SYS_ioctl && w->arg == 1;
}

/* The profile's ioctls, right after the header: "is it ioctl" (else past the group), then A = its number: a type (a mask)
 * by two instructions and the number again, an exact number by one — each of them jumps to the group's end, "allow";
 * nothing matched: "trap". No ioctl in the profile: no group, and the end of the filter refuses ioctl like any other. */
static void ioctle(struct k1_filtr *f, const struct k1_profil *p)
{
    unsigned i, dokladne = 0, typy = 0, reszta;
    for (i = 0; i < p->n_warunkow; i++)
        if (to_ioctl(&p->warunki[i]))
            p->warunki[i].maska == DOKLADNIE ? dokladne++ : typy++;
    if (dokladne + typy == 0)
        return;
    reszta = 1 + 3 * typy + dokladne + 2; /* what is left of the group after the instruction just written */
    if (reszta > SKOK_MAKS) {
        f->za_dlugi = 1;
        return;
    }
    emituj(f, BPF_JMP | BPF_JEQ | BPF_K, 0, (uint8_t)reszta, SYS_ioctl);
    wczytaj_arg(f, 1);
    reszta--;
    for (i = 0; i < p->n_warunkow; i++)
        if (to_ioctl(&p->warunki[i]) && p->warunki[i].maska != DOKLADNIE) {
            emituj(f, BPF_ALU | BPF_AND | BPF_K, 0, 0, p->warunki[i].maska);
            reszta -= 2;
            emituj(f, BPF_JMP | BPF_JEQ | BPF_K, (uint8_t)(reszta - 1), 0, p->warunki[i].wartosc);
            wczytaj_arg(f, 1);
            reszta--;
        }
    for (i = 0; i < p->n_warunkow; i++)
        if (to_ioctl(&p->warunki[i]) && p->warunki[i].maska == DOKLADNIE)
            emituj(f, BPF_JMP | BPF_JEQ | BPF_K, (uint8_t)(--reszta - 1), 0, p->warunki[i].wartosc);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_TRAP);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_ALLOW);
}

int k1_filtr_profilu(struct k1_filtr *f, const struct k1_profil *p)
{
    unsigned i;
    naglowek(f);
    ioctle(f, p);
    for (i = 0; i < k1_filtr_baza_ile; i++)
        pozwol(f, k1_filtr_baza[i]);
    for (i = 0; i < p->n_wywolan; i++)
        pozwol(f, p->wywolania[i]);
    for (i = 0; i < sizeof baza_zakazy / sizeof baza_zakazy[0]; i++)
        pozwol_warunkowo(f, &baza_zakazy[i], 0);
    for (i = 0; i < sizeof baza_warunki / sizeof baza_warunki[0]; i++)
        pozwol_warunkowo(f, &baza_warunki[i], 1);
    for (i = 0; i < p->n_warunkow; i++)
        if (!to_ioctl(&p->warunki[i]))
            pozwol_warunkowo(f, &p->warunki[i], 1);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_TRAP);
    return f->za_dlugi ? -1 : 0;
}

static int dodaj_wywolanie(struct k1_filtr_suma *s, long nr)
{
    unsigned i;
    for (i = 0; i < s->p.n_wywolan; i++)
        if (s->wywolania[i] == nr)
            return 0;
    if (i == K1_SUMA_WYWOLAN)
        return -1;
    s->wywolania[s->p.n_wywolan++] = nr;
    return 0;
}

static int dodaj_warunek(struct k1_filtr_suma *s, const struct k1_warunek *w)
{
    unsigned i;
    for (i = 0; i < s->p.n_warunkow; i++) {
        const struct k1_warunek *m = &s->warunki[i];
        if (m->nr == w->nr && m->arg == w->arg && m->maska == w->maska && m->wartosc == w->wartosc)
            return 0;
    }
    if (i == K1_SUMA_WARUNKOW)
        return -1;
    s->warunki[s->p.n_warunkow++] = *w;
    return 0;
}

static int dodaj_profil(struct k1_filtr_suma *s, const struct k1_profil *p)
{
    int zle = 0;
    for (unsigned i = 0; i < p->n_wywolan; i++)
        zle |= dodaj_wywolanie(s, p->wywolania[i]);
    for (unsigned i = 0; i < p->n_warunkow; i++)
        zle |= dodaj_warunek(s, &p->warunki[i]);
    return zle;
}

int k1_filtr_suma(struct k1_filtr_suma *s, const struct k1_profil *wlasny, const struct k1_profil *profile, unsigned n)
{
    int zle = 0;
    s->p = (struct k1_profil){ .nazwa = wlasny->nazwa, .wywolania = s->wywolania, .warunki = s->warunki };
    for (unsigned i = 0; i < n; i++)
        zle |= dodaj_profil(s, &profile[i]);
    return zle | dodaj_profil(s, wlasny);
}

void k1_filtr_bez_execve(struct k1_filtr *f)
{
    naglowek(f);
    emituj(f, BPF_JMP | BPF_JEQ | BPF_K, 2, 0, SYS_execve);
    emituj(f, BPF_JMP | BPF_JEQ | BPF_K, 1, 0, SYS_execveat);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_ALLOW);
    emituj(f, BPF_RET | BPF_K, 0, 0, SECCOMP_RET_TRAP);
}
