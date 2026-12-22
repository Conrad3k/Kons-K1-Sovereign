/* K1 strefa — the writes a guest's processor makes all the time, taken by KVM without an exit to the VMM (an exit costs
 * the processor's protections on the way back: VMSCAPE, L1D, MDS):
 *  - QueueNotify (0.11.2): KVM signals an eventfd for each queue (KVM_IOEVENTFD with datamatch: the guest writes the
 *    queue's number, 4 bytes — virtio 1.2, 4.2.2.2; Linux's virtio_mmio vm_notify) and the processor goes straight back
 *    to the guest. A queue a device's own thread takes (the images, the disk, the card's bridge) signals that thread's
 *    eventfd (ADR 0099: mmio_ops.budzik); for the others this thread waits on all of them and hands each notification
 *    to its device under mz.zamek (mmio_powiadomienie);
 *  - InterruptACK of a used buffer (ADR 0099), the value 1: nothing to do (mmio.c: stan_przerwan), so KVM signals an
 *    eventfd nobody reads. With InterruptStatus read from the shadow an interrupt costs the guest no exit to the VMM.
 * A write of any other value still exits to the VMM (mmio.c: a queue that does not exist is ignored). The guest is
 * hostile as before: the device checks every chain (virtq.c), a wrong one ends the machine (koniec). */
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <linux/kvm.h>
#include <linux/virtio_mmio.h>

#include "k1_log.h"
#include "strefa.h"

#define POWIADOMIENIA_MAKS (URZ_LICZBA * MMIO_KOLEJKI_MAKS)

static struct {
    int fd;
    int urz, kolejka;
} pw[POWIADOMIENIA_MAKS];
static int n_pw;
static int koniec_fd = -1;
static pthread_t watek;
static unsigned long obsluzone;

void powiadomienia_obudz(void)
{
    uint64_t jeden = 1;
    if (koniec_fd >= 0 && write(koniec_fd, &jeden, sizeof jeden) < 0)
        mz.nieznane++;
}

static void *petla(void *arg)
{
    struct pollfd p[POWIADOMIENIA_MAKS + 1];
    (void)arg;
    for (int i = 0; i < n_pw; i++)
        p[i] = (struct pollfd){ pw[i].fd, POLLIN, 0 };
    p[n_pw] = (struct pollfd){ koniec_fd, POLLIN, 0 };
    while (!mz.koniec) {
        int r = poll(p, (nfds_t)(n_pw + 1), -1);
        if (r < 0 && errno != EINTR) {
            koniec("powiadomienia: poll nieudane");
            break;
        }
        if (r > 0 && (p[n_pw].revents & POLLIN)) {
            uint64_t v;
            if (read(koniec_fd, &v, sizeof v) < 0)
                mz.nieznane++;
        }
        for (int i = 0; r > 0 && i < n_pw; i++) {
            const char *powod = NULL;
            uint64_t v;
            if (!(p[i].revents & POLLIN) || read(pw[i].fd, &v, sizeof v) != (ssize_t)sizeof v)
                continue;
            zamek_wez("powiadomienie urządzenia");
            if (mmio_powiadomienie(&mz.urz[pw[i].urz], (uint32_t)pw[i].kolejka, &powod) != 0)
                koniec(powod != NULL ? powod : "błąd urządzenia");
            obsluzone++;
            zamek_oddaj();
        }
    }
    return NULL;
}

/* A write of `v` (4 bytes) to register `rejestr` of device `i` signals `fd` in KVM: 0, or -1 (logged). */
static int w_kvm(int i, uint32_t rejestr, uint32_t v, int fd)
{
    struct kvm_ioeventfd e = { .addr = MMIO_BAZA + (uint64_t)i * MMIO_ROZMIAR + rejestr, .len = 4, .datamatch = v,
                               .fd = fd, .flags = KVM_IOEVENTFD_FLAG_DATAMATCH };
    if (fd >= 0 && ioctl(mz.vm, (int)KVM_IOEVENTFD, &e) == 0)
        return 0;
    k1_log(TAG, "powiadomienia urządzenia %d: %s", i, strerror(errno));
    return -1;
}

int powiadomienia_start(void)
{
    int nikt = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK); /* the acknowledgements: nobody reads it */
    koniec_fd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (koniec_fd < 0 || nikt < 0) {
        k1_log(TAG, "powiadomienia: eventfd: %s", strerror(errno));
        return -1;
    }
    for (int i = 0; i < URZ_LICZBA; i++) {
        const struct mmio_urz *u = &mz.urz[i];
        if (w_kvm(i, VIRTIO_MMIO_INTERRUPT_ACK, VIRTIO_MMIO_INT_VRING, nikt) != 0)
            return -1;
        for (int k = 0; k < u->ops->n_kolejek && k < MMIO_KOLEJKI_MAKS; k++) {
            int wprost = u->ops->budzik != NULL ? u->ops->budzik(u, k) : -1;
            int fd = wprost >= 0 ? wprost : eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
            if (w_kvm(i, VIRTIO_MMIO_QUEUE_NOTIFY, (uint32_t)k, fd) != 0)
                return -1;
            if (wprost >= 0)
                continue;
            pw[n_pw].fd = fd, pw[n_pw].urz = i, pw[n_pw].kolejka = k;
            n_pw++;
        }
    }
    if (pthread_create(&watek, NULL, petla, NULL) != 0) {
        k1_log(TAG, "wątek powiadomień nieudany");
        return -1;
    }
    return 0;
}

unsigned long powiadomienia_obsluzone(void)
{
    return obsluzone;
}

void powiadomienia_podsumowanie(void)
{
    unsigned long wyslane = 0, zbedne = 0;
    zamek_wez("przerwania: podsumowanie");
    for (int i = 0; i < URZ_LICZBA; i++)
        wyslane += mz.urz[i].przerwania, zbedne += mz.urz[i].zbedne;
    zamek_oddaj();
    k1_log(TAG, "przerwania urządzeń: %lu wysłane, %lu zbędne (gość ich nie chciał)", wyslane, zbedne);
}
