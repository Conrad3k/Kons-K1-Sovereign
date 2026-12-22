/* K1 strefa — the virtio-mmio transport (virtio 1.2, section 4.2.2; version 2, no legacy): the registers of one device
 * at a 4 KiB window of guest addresses.
 *
 * The guest reads the registers without leaving to the VMM (ADR 0099): the window is a page of memory the guest may only
 * read (kvm.c: KVM_MEM_READONLY) — the "shadow" (cien) — and this file writes into it what each register and the
 * device's configuration say now, after everything that changes them. A write leaves the guest: KVM itself takes the two
 * frequent ones, QueueNotify and the acknowledgement of a used buffer (powiadomienia.c); the rest (the start of a
 * device, its configuration) comes here from the processor threads under the VMM's lock. A device gets "notify queue n",
 * "config write" and "reset". Pure (no system calls but the interrupt callback), tested on the host (test_virtio.c). */
#ifndef K1_STREFA_MMIO_H
#define K1_STREFA_MMIO_H

#include <stdint.h>

#include "virtq.h"

#define MMIO_ROZMIAR 0x1000u  /* each device's window */
#define MMIO_KOLEJKI_MAKS 4   /* queues of one device (gpu, vsock, input: 2–3) */
#define MMIO_KONFIG_MAKS 512u /* bytes of a device's configuration space, at most */

struct mmio_urz;

/* What one device type does. Each returns 0, or -1 when the guest did something only a broken or hostile driver does
 * (*powod, a constant text, says what) — the machine ends then. */
struct mmio_ops {
    uint32_t id;                   /* virtio device id (VIRTIO_ID_*) */
    uint64_t cechy;                /* the device's feature bits (VIRTIO_F_VERSION_1 is added by the transport) */
    int n_kolejek;
    uint16_t kolejka_maks;         /* max QueueNum offered for queues (0: VQ_MAKS) */
    uint32_t rozmiar_konfig;       /* bytes of its configuration space, up to MMIO_KONFIG_MAKS */
    void (*konfig_czytaj)(struct mmio_urz *u, uint32_t od, uint8_t *dst, uint32_t n);
    int (*konfig_pisz)(struct mmio_urz *u, uint32_t od, const uint8_t *src, uint32_t n, const char **powod);
    int (*powiadom)(struct mmio_urz *u, int kolejka, const char **powod); /* the driver notified queue `kolejka` */
    /* optional (ADR 0099): the eventfd of the device's own thread that takes queue `kolejka` — KVM signals it straight,
     * without the notifications' thread between them; -1: that thread calls powiadom (powiadomienia.c) */
    int (*budzik)(const struct mmio_urz *u, int kolejka);
    void (*reset)(struct mmio_urz *u);                                     /* status 0, or the start */
    /* optional (0.10.9 step 6): feature bits offered on top of `cechy` only in this machine (virtio-gpu with the
     * graphics broker), and the device's shared memory region `id` (virtio 1.2, 2.10): 0 and its guest address and
     * length, or -1 (none) */
    uint64_t (*cechy_dodatkowe)(const struct mmio_urz *u);
    int (*pamiec_dzielona)(const struct mmio_urz *u, uint32_t id, uint64_t *baza, uint64_t *dl);
};

struct mmio_urz {
    const struct mmio_ops *ops;
    void *stan;                    /* the device's own state */
    const struct gosc_pamiec *pamiec;
    void (*przerwij)(struct mmio_urz *u); /* raise the device's interrupt line (kvm.c: its irqfd) */
    uint8_t *cien;                 /* its window as the guest reads it: MMIO_ROZMIAR bytes */
    uint32_t status;               /* Status */
    uint32_t przerwanie;           /* InterruptStatus bit 1 (the configuration changed) — bit 0: rejestr() */
    uint32_t cechy_sel, cechy_ster_sel, kolejka_sel, konfig_gen, shm_sel;
    uint64_t cechy_ster;           /* what the driver accepted */
    struct virtq q[MMIO_KOLEJKI_MAKS];
    unsigned long powiadomienia;   /* notifications handled (Zasoby/log) */
    unsigned long przerwania, zbedne; /* 0.26.0: interrupts raised; the ones the driver did not want (the log) */
};

void mmio_start(struct mmio_urz *u, const struct mmio_ops *ops, void *stan, const struct gosc_pamiec *m,
                void (*przerwij)(struct mmio_urz *u), uint8_t *cien);
/* The shadow again, whole: something in the configuration was learned after mmio_start (before the guest runs). */
void mmio_odswiez(struct mmio_urz *u);

/* A write of `dl` bytes (1, 2, 4, 8; registers: 4 only) at `od` in the window: 0, or -1 (the access is invalid — the
 * machine ends, *powod). */
int mmio_pisz(struct mmio_urz *u, uint64_t od, const uint8_t *src, uint32_t dl, const char **powod);
/* The driver notified queue `kolejka` (QueueNotify): a write of that register, or — since 0.11.2 — the eventfd KVM
 * signals for it (powiadomienia.c). A queue that does not exist or is not ready yet: ignored (0). */
int mmio_powiadomienie(struct mmio_urz *u, uint32_t kolejka, const char **powod);

/* The device used buffers of queue `k`: the interrupt — unless the driver waits for none now (vq_przerwac). */
void mmio_uzyte(struct mmio_urz *u, int k);
/* Its configuration changed: the shadow between two steps of the generation counter, InterruptStatus bit 1, the
 * interrupt. */
void mmio_konfig_zmiana(struct mmio_urz *u);
/* The driver is ready (DRIVER_OK) and queue `k` too. */
int mmio_dziala(const struct mmio_urz *u, int k);

#endif
