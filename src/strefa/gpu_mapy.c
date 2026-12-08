/* K1 strefa — fast graphics: what the bridge (gpu_lacze.c) does with KVM and the window (split out of gpu_lacze.c in
 * 0.16.5): the host-visible region is one memory slot of the machine, the guest's display from a buffer of the card goes
 * to the window (okno_bufor.c), the film contexts to filmy_lacze.c. The functions of struct most_lacze (gpu_most.h);
 * `ja` unused.
 * 0.20.11 (ADR 0088, O1): the region is reserved once — inaccessible memory (PROT_NONE) of its whole length — when the
 * bridge starts, and given to KVM as ONE slot as soon as the machine exists. A buffer the guest maps is put into its
 * place of that reservation (MAP_FIXED, read-write, never executable — niezmiennik 1); unmapped, its place becomes
 * inaccessible again. KVM sees the change through the kernel's notifiers and drops only those pages. Before, each buffer was its own slot: every MAP_BLOB
 * and UNMAP_BLOB changed the machine's slots (a wait for all processors of the guest — SRCU — and, at removal, the whole
 * guest's second-level page tables thrown away: Linux 7.3 KVM_X86_QUIRK_SLOT_ZAP_ALL, on by default). A guest that
 * touches a place without a buffer gets no memory of the VMM: KVM_RUN fails (EFAULT) and the machine ends (kvm.c). */
#include <sys/ioctl.h>
#include <sys/mman.h>

#include <linux/kvm.h>

#include "filmy_lacze.h"
#include "gpu_mapy.h"
#include "okno.h"
#include "strefa.h"

static uint8_t *okno = MAP_FAILED; /* the reservation: guest address `baza` here */
static uint64_t baza, dlugosc;
unsigned long gpu_mapowania;

/* The place of [gpa, gpa + rozmiar) in the reservation, or NULL (outside it — gpu_most.c never asks for that). */
static uint8_t *miejsce(uint64_t gpa, uint64_t rozmiar)
{
    if (okno == MAP_FAILED || gpa < baza || gpa - baza > dlugosc || rozmiar > dlugosc - (gpa - baza))
        return NULL;
    return okno + (gpa - baza);
}

/* Inaccessible memory over [p, p + n) again (the reservation's own kind). 0, or -1. */
static int zarezerwuj(uint8_t *p, uint64_t n)
{
    void *r = mmap(p, n, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0);
    return r == (void *)p ? 0 : -1;
}

int gpu_okno_rezerwuj(uint64_t b, uint64_t n)
{
    void *p = mmap(NULL, n, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED)
        return -1;
    okno = p, baza = b, dlugosc = n;
    return 0;
}

/* The reservation as one slot of the machine — right after KVM_CREATE_VM (kvm.c), which the bridge's start precedes
 * (main.c: fd 10 is read before the VMM opens anything). Nothing reserved — 0 (the session draws with the processor). */
int gpu_okno_kvm(void)
{
    struct kvm_userspace_memory_region r = { .slot = MOST_SLOT_OKNA, .guest_phys_addr = baza, .memory_size = dlugosc };
    if (okno == MAP_FAILED)
        return 0;
    r.userspace_addr = (uint64_t)(uintptr_t)okno;
    return ioctl(mz.vm, (int)KVM_SET_USER_MEMORY_REGION, &r) == 0 ? 0 : -1;
}

/* The buffer at guest address gpa: mapped read-write (never PROT_EXEC — the sandbox forbids it anyway) into its place.
 * The dma-buf is tried at a place of the kernel's choice first: a MAP_FIXED that fails may leave a hole in the
 * reservation (mm/vma.c, vms_abort_munmap_vmas), and memory the VMM gets later must never land there. */
int gpu_mapuj(void *ja, uint32_t nr, uint64_t gpa, int fd, uint64_t rozmiar)
{
    uint8_t *m = miejsce(gpa, rozmiar);
    void *p;
    (void)ja, (void)nr;
    if (m == NULL)
        return -1;
    p = mmap(NULL, rozmiar, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED)
        return -1;
    munmap(p, rozmiar);
    p = mmap(m, rozmiar, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0);
    if (p != (void *)m) {
        if (p != MAP_FAILED || zarezerwuj(m, rozmiar) != 0)
            koniec("szybka grafika: miejsce okna karty nie wróciło do rezerwy");
        return -1;
    }
    gpu_mapowania++;
    return 0;
}

/* 0.10.11 step 2: the guest's display is a buffer of the card — the window hands it to ekran (okno_bufor.c) */
int gpu_wyswietlacz(void *ja, const struct most_obraz *o, int fd)
{
    uint32_t w, h;
    int r;
    (void)ja;
    zamek_wez("szybka grafika: obraz");
    okno_rozmiar(&w, &h);
    r = okno_bufor_obraz(o, fd, w, h);
    zamek_oddaj();
    return r;
}

void gpu_wyswietlacz_koniec(void *ja, uint32_t res)
{
    (void)ja;
    zamek_wez("szybka grafika: obraz koniec");
    okno_bufor_koniec(res);
    zamek_oddaj();
}

/* 0.13.2 step 3: the film contexts (filmy_lacze.c) */
int gpu_filmy_wspolna(void *ja, uint32_t k, uint64_t rozmiar, int *fd)
{
    (void)ja;
    return filmy_lacze_wspolna(k, rozmiar, fd);
}

void gpu_filmy(void *ja, uint32_t k, const struct k1_kf_polecenie *p, int fd, int blad)
{
    (void)ja;
    filmy_lacze_polecenie(k, p, fd, blad);
}

void gpu_filmy_koniec(void *ja, uint32_t k)
{
    (void)ja;
    filmy_lacze_koniec(k);
}

void gpu_odmapuj(void *ja, uint32_t nr, uint64_t gpa, uint64_t rozmiar)
{
    uint8_t *m = miejsce(gpa, rozmiar);
    (void)ja, (void)nr;
    if (m == NULL || zarezerwuj(m, rozmiar) != 0)
        koniec("szybka grafika: bufor karty nie opuścił okna");
}
