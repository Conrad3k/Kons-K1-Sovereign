/* K1 — host tests of the zones' virtio (0.10.0 step 1, ADR 0042): the split virtqueue (src/strefa/virtq.c) and the
 * virtio-mmio transport (src/strefa/mmio.c), under ASan/UBSan. What a driver does (Linux's order of registers, chains
 * of readable then writable descriptors) works; what a broken or hostile driver does is refused: descriptors outside
 * guest memory, loops, indirect descriptors, readable after writable, the available index jumping, queues outside
 * memory or misaligned, registers read in bytes, FEATURES_OK without VERSION_1. */
#include <stdlib.h>
#include <string.h>

#include <linux/virtio_config.h>
#include <linux/virtio_mmio.h>
#include <linux/virtio_ring.h>

#include "k1_test_host.h"
#include "linia.h"
#include "mmio.h"
#include "virtq.h"

#define PAMIEC 0x10000u
#define DESC 0x1000u
#define AVAIL 0x2000u
#define USED 0x3000u

static uint8_t pam[PAMIEC];
static const struct gosc_pamiec m = { pam, PAMIEC, 0 };

static void opis(int i, uint64_t adres, uint32_t dl, uint16_t flagi, uint16_t nast)
{
    uint8_t *d = pam + DESC + 16 * i;
    memcpy(d, &adres, 8);
    memcpy(d + 8, &dl, 4);
    memcpy(d + 12, &flagi, 2);
    memcpy(d + 14, &nast, 2);
}

/* Makes chain `glowa` available as entry `idx - 1` of the ring and sets the ring's index to idx. */
static void udostepnij(uint16_t glowa, uint16_t idx, uint16_t rozmiar)
{
    uint16_t i = (uint16_t)(idx - 1);
    memcpy(pam + AVAIL + 4 + 2 * (i % rozmiar), &glowa, 2);
    memcpy(pam + AVAIL + 2, &idx, 2);
}

static struct virtq kolejka(uint16_t rozmiar)
{
    struct virtq q = { .rozmiar = rozmiar, .gotowa = 1, .desc = DESC, .avail = AVAIL, .used = USED };
    memset(pam, 0, sizeof pam);
    return q;
}

static void t_lancuchy(void)
{
    struct virtq q = kolejka(8);
    struct vq_lancuch l;
    const char *powod = NULL;
    uint8_t b[64];
    uint16_t used_idx;
    uint32_t id, dl;

    EXPECT(vq_sprawdz(&q, &m) == NULL);
    EXPECT(vq_wez(&q, &m, &l, &powod) == 0); /* nothing yet */
    /* a request: 16 bytes to read, 100 + 1 to write */
    memcpy(pam + 0x8000, "naglowek-prosby!", 16);
    opis(0, 0x8000, 16, VRING_DESC_F_NEXT, 3);
    opis(3, 0x9000, 100, VRING_DESC_F_NEXT | VRING_DESC_F_WRITE, 5);
    opis(5, 0x9100, 1, VRING_DESC_F_WRITE, 0);
    udostepnij(0, 1, 8);
    EXPECT(vq_wez(&q, &m, &l, &powod) == 1);
    EXPECT(l.glowa == 0 && l.n == 3 && l.n_odczyt == 1 && l.dl_odczyt == 16 && l.dl_zapis == 101);
    EXPECT(vq_czytaj(&l, 0, b, sizeof b) == 16 && memcmp(b, "naglowek-prosby!", 16) == 0);
    EXPECT(vq_czytaj(&l, 8, b, 4) == 4 && memcmp(b, "-pro", 4) == 0);
    EXPECT(vq_zapisz(&l, 98, "xyz", 3) == 3 && pam[0x9000 + 98] == 'x' && pam[0x9000 + 99] == 'y' && pam[0x9100] == 'z');
    EXPECT(vq_zapisz(&l, 100, "abc", 3) == 1); /* only 101 writable bytes */
    vq_oddaj(&q, &m, l.glowa, 101);
    memcpy(&used_idx, pam + USED + 2, 2);
    memcpy(&id, pam + USED + 4, 4);
    memcpy(&dl, pam + USED + 8, 4);
    EXPECT(used_idx == 1 && id == 0 && dl == 101);
    EXPECT(vq_wez(&q, &m, &l, &powod) == 0);
    /* a zero-length descriptor is allowed; the ring wraps around */
    q = kolejka(2);
    opis(1, 0x8000, 0, 0, 0);
    for (uint16_t i = 1; i <= 5; i++) {
        udostepnij(1, i, 2);
        EXPECT(vq_wez(&q, &m, &l, &powod) == 1 && l.glowa == 1 && l.dl_odczyt == 0);
        vq_oddaj(&q, &m, l.glowa, 0);
    }
    memcpy(&used_idx, pam + USED + 2, 2);
    EXPECT(used_idx == 5);
    /* audit V1: the guest stopped the queue (QUEUE_READY 0) and set its size to 0 before a late answer: dropped,
     * no division by zero, nothing written */
    q.gotowa = 0;
    q.rozmiar = 0;
    vq_oddaj(&q, &m, 1, 0);
    EXPECT(vq_wez(&q, &m, &l, &powod) == 0);
    memcpy(&used_idx, pam + USED + 2, 2);
    EXPECT(used_idx == 5);
}

/* One chain from descriptor 0, available once: what vq_wez says. */
static int wez(struct virtq *q, const char **powod)
{
    struct vq_lancuch l;
    udostepnij(0, 1, q->rozmiar);
    *powod = NULL;
    return vq_wez(q, &m, &l, powod);
}

static void t_wrogie(void)
{
    struct virtq q;
    const char *p;

    q = kolejka(8); /* outside guest memory: beyond the end, wrapping around 2^64 */
    opis(0, PAMIEC - 8, 16, 0, 0);
    EXPECT(wez(&q, &p) == -1 && p != NULL);
    q = kolejka(8);
    opis(0, 0xfffffffffffffff0ull, 0x20, 0, 0);
    EXPECT(wez(&q, &p) == -1);
    q = kolejka(8); /* a loop, and a loop through the whole queue */
    opis(0, 0x8000, 16, VRING_DESC_F_NEXT, 0);
    EXPECT(wez(&q, &p) == -1 && strstr(p, "pętla") != NULL);
    q = kolejka(8);
    for (int i = 0; i < 8; i++)
        opis(i, 0x8000, 16, VRING_DESC_F_NEXT, (uint16_t)((i + 1) % 8));
    EXPECT(wez(&q, &p) == -1);
    q = kolejka(8); /* next outside the queue */
    opis(0, 0x8000, 16, VRING_DESC_F_NEXT, 8);
    EXPECT(wez(&q, &p) == -1);
    q = kolejka(8); /* indirect (not offered), unknown flags */
    opis(0, 0x8000, 16, VRING_DESC_F_INDIRECT, 0);
    EXPECT(wez(&q, &p) == -1);
    q = kolejka(8);
    opis(0, 0x8000, 16, 0x80, 0);
    EXPECT(wez(&q, &p) == -1);
    q = kolejka(8); /* readable after writable */
    opis(0, 0x8000, 16, VRING_DESC_F_NEXT | VRING_DESC_F_WRITE, 1);
    opis(1, 0x9000, 16, 0, 0);
    EXPECT(wez(&q, &p) == -1);
    q = kolejka(8); /* the head outside the queue */
    udostepnij(9, 1, 8);
    {
        struct vq_lancuch l;
        EXPECT(vq_wez(&q, &m, &l, &p) == -1);
    }
    q = kolejka(8); /* the available index jumping further than the queue */
    {
        struct vq_lancuch l;
        uint16_t idx = 9;
        opis(0, 0x8000, 16, 0, 0);
        memcpy(pam + AVAIL + 2, &idx, 2);
        EXPECT(vq_wez(&q, &m, &l, &p) == -1);
    }
    q = kolejka(8); /* not ready: nothing taken */
    q.gotowa = 0;
    opis(0, 0x8000, 16, 0, 0);
    EXPECT(wez(&q, &p) == 0);
}

/* An indirect table (0.27.0, ADR 0099): the chain is in guest memory outside the queue; every rule of a chain holds
 * there too, and a table is refused when not agreed on, in the middle of a chain, inside a table, of a wrong size. */
#define TABLICA 0xa000u
static void w_tablicy(int i, uint64_t adres, uint32_t dl, uint16_t flagi, uint16_t nast)
{
    struct vring_desc d = { adres, dl, flagi, nast };
    memcpy(pam + TABLICA + 16 * i, &d, sizeof d);
}

static struct virtq z_tablica(uint32_t wpisy)
{
    struct virtq q = kolejka(8);
    q.posrednie = 1;
    opis(0, TABLICA, wpisy * 16, VRING_DESC_F_INDIRECT, 0);
    w_tablicy(0, 0x8000, 16, VRING_DESC_F_NEXT, 1);
    w_tablicy(1, 0x9000, 100, VRING_DESC_F_NEXT | VRING_DESC_F_WRITE, 2);
    w_tablicy(2, 0x9100, 1, VRING_DESC_F_WRITE, 0);
    return q;
}

static void t_posrednie(void)
{
    struct virtq q = z_tablica(3);
    struct vq_lancuch l;
    const char *p = NULL;
    udostepnij(0, 1, 8);
    EXPECT(vq_wez(&q, &m, &l, &p) == 1);
    EXPECT(l.glowa == 0 && l.n == 3 && l.n_odczyt == 1 && l.dl_odczyt == 16 && l.dl_zapis == 101);
    q = z_tablica(3);
    q.posrednie = 0; /* not agreed on */
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(3); /* its next beyond the table (the queue has 8, the table 3) */
    w_tablicy(1, 0x9000, 100, VRING_DESC_F_NEXT | VRING_DESC_F_WRITE, 3);
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(3); /* a loop */
    w_tablicy(2, 0x9100, 1, VRING_DESC_F_NEXT | VRING_DESC_F_WRITE, 1);
    EXPECT(wez(&q, &p) == -1 && strstr(p, "pętla") != NULL);
    q = z_tablica(3); /* a table in a table */
    w_tablicy(1, TABLICA, 48, VRING_DESC_F_INDIRECT, 0);
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(3); /* in the middle of a chain */
    opis(0, 0x8000, 16, VRING_DESC_F_NEXT, 1);
    opis(1, TABLICA, 48, VRING_DESC_F_INDIRECT, 0);
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(3); /* with NEXT, with WRITE, empty, not whole descriptors, too long, outside memory */
    opis(0, TABLICA, 48, VRING_DESC_F_INDIRECT | VRING_DESC_F_NEXT, 1);
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(3);
    opis(0, TABLICA, 48, VRING_DESC_F_INDIRECT | VRING_DESC_F_WRITE, 0);
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(0);
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(3);
    opis(0, TABLICA, 47, VRING_DESC_F_INDIRECT, 0);
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(VQ_MAKS + 1);
    EXPECT(wez(&q, &p) == -1);
    q = z_tablica(3);
    opis(0, PAMIEC - 16, 48, VRING_DESC_F_INDIRECT, 0);
    EXPECT(wez(&q, &p) == -1);
}

static uint16_t pole16(uint32_t adres)
{
    uint16_t v;
    memcpy(&v, pam + adres, 2);
    return v;
}

/* EVENT_IDX (virtio 1.2, 2.7.7 and 2.7.10): the driver hears about the buffer it waits for, once; we ask for a
 * notification only when nothing waits. */
static void t_zdarzenia(void)
{
    struct virtq q = kolejka(8);
    struct vq_lancuch l;
    const char *p = NULL;
    const uint32_t used_event = AVAIL + 4 + 2 * 8, avail_event = USED + 4 + 8 * 8;
    uint16_t v;
    q.zdarzenia = 1;
    opis(0, 0x8000, 16, 0, 0);
    /* two chains made available: taken with avail_event behind (no notification of the second wanted), then asked for */
    udostepnij(0, 1, 8);
    udostepnij(0, 2, 8);
    EXPECT(vq_wez(&q, &m, &l, &p) == 1 && pole16(avail_event) == 0);
    EXPECT(vq_wez(&q, &m, &l, &p) == 1 && pole16(avail_event) == 0);
    EXPECT(vq_wez(&q, &m, &l, &p) == 0 && pole16(avail_event) == 2);
    udostepnij(0, 3, 8);
    EXPECT(vq_czekaja(&q, &m) && pole16(avail_event) == 2);
    EXPECT(vq_wez(&q, &m, &l, &p) == 1 && !vq_czekaja(&q, &m) && pole16(avail_event) == 3);
    /* the driver waits for the first buffer: told once; for the third: only when it is there */
    vq_oddaj(&q, &m, 0, 0);
    EXPECT(vq_przerwac(&q, &m) && !vq_przerwac(&q, &m));
    v = 2;
    memcpy(pam + used_event, &v, 2);
    vq_oddaj(&q, &m, 0, 0);
    EXPECT(!vq_przerwac(&q, &m));
    vq_oddaj(&q, &m, 0, 0);
    EXPECT(vq_przerwac(&q, &m) && !vq_przerwac(&q, &m));
    /* the old flag means nothing now; around the end of 16 bits it works the same */
    v = VRING_AVAIL_F_NO_INTERRUPT;
    memcpy(pam + AVAIL, &v, 2);
    q.used_idx = q.sygnal_idx = 0xffff;
    v = 0;
    memcpy(pam + used_event, &v, 2);
    vq_oddaj(&q, &m, 0, 0);
    EXPECT(q.used_idx == 0 && !vq_przerwac(&q, &m));
    vq_oddaj(&q, &m, 0, 0);
    EXPECT(q.used_idx == 1 && vq_przerwac(&q, &m));
    /* what went back and what the driver took: its index (0) is behind ours (1), then it takes the buffer */
    EXPECT(!vq_zabrane(&q, &m));
    v = 1;
    memcpy(pam + used_event, &v, 2);
    EXPECT(vq_zabrane(&q, &m));
    vq_oddaj(&q, &m, 0, 0);
    EXPECT(!vq_zabrane(&q, &m));
    q.zdarzenia = 0; /* without EVENT_IDX the driver does not say */
    EXPECT(vq_zabrane(&q, &m));
}

static void t_sprawdz(void)
{
    struct virtq q = { .rozmiar = 8, .desc = DESC, .avail = AVAIL, .used = USED };
    EXPECT(vq_sprawdz(&q, &m) == NULL);
    q.rozmiar = 0;
    EXPECT(vq_sprawdz(&q, &m) != NULL);
    q.rozmiar = 6;
    EXPECT(vq_sprawdz(&q, &m) != NULL);
    q.rozmiar = 256;
    EXPECT(vq_sprawdz(&q, &m) != NULL);
    q.rozmiar = 8;
    q.desc = DESC + 8;
    EXPECT(vq_sprawdz(&q, &m) != NULL);
    q.desc = DESC;
    q.avail = AVAIL + 1;
    EXPECT(vq_sprawdz(&q, &m) != NULL);
    q.avail = AVAIL;
    q.used = USED + 2;
    EXPECT(vq_sprawdz(&q, &m) != NULL);
    q.used = PAMIEC - 16;
    EXPECT(vq_sprawdz(&q, &m) != NULL);
    q.used = USED;
    q.desc = 0xfffffffffffffff0ull;
    EXPECT(vq_sprawdz(&q, &m) != NULL);
}

/* ---- the transport ---- */

static int powiadomienia, przerwania, resety, konfig_zapisy;
static uint8_t konfig[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

static void k_czytaj(struct mmio_urz *u, uint32_t od, uint8_t *dst, uint32_t n)
{
    (void)u;
    memcpy(dst, konfig + od, n);
}
static int k_pisz(struct mmio_urz *u, uint32_t od, const uint8_t *src, uint32_t n, const char **powod)
{
    (void)u;
    (void)powod;
    memcpy(konfig + od, src, n);
    konfig_zapisy++;
    return 0;
}
static int powiadom(struct mmio_urz *u, int k, const char **powod)
{
    (void)powod;
    powiadomienia++;
    mmio_uzyte(u, k);
    return k == 1 ? -1 : 0;
}
static void reset(struct mmio_urz *u)
{
    (void)u;
    resety++;
}
static void przerwij(struct mmio_urz *u)
{
    (void)u;
    przerwania++;
}

static const struct mmio_ops ops = { .id = 4, .cechy = 1ull << 5, .n_kolejek = 2, .rozmiar_konfig = sizeof konfig,
                                     .konfig_czytaj = k_czytaj, .konfig_pisz = k_pisz, .powiadom = powiadom,
                                     .reset = reset };

/* What the guest reads: the shadow of the registers (KVM gives it without us). */
static uint8_t cien[2][MMIO_ROZMIAR] __attribute__((aligned(4096)));

static uint32_t czytaj(struct mmio_urz *u, uint64_t od)
{
    uint32_t v;
    memcpy(&v, u->cien + od, 4);
    return v;
}

static int pisz(struct mmio_urz *u, uint64_t od, uint32_t v)
{
    const char *p = NULL;
    return mmio_pisz(u, od, (const uint8_t *)&v, 4, &p);
}

/* Linux's virtio_mmio probe and setup of queue 0 (8 entries); 0, or the first refusal. */
static int sterownik(struct mmio_urz *u, uint32_t cechy_wysokie)
{
    EXPECT(czytaj(u, VIRTIO_MMIO_MAGIC_VALUE) == 0x74726976 && czytaj(u, VIRTIO_MMIO_VERSION) == 2 &&
           czytaj(u, VIRTIO_MMIO_DEVICE_ID) == 4);
    pisz(u, VIRTIO_MMIO_STATUS, 0);
    pisz(u, VIRTIO_MMIO_STATUS, VIRTIO_CONFIG_S_ACKNOWLEDGE | VIRTIO_CONFIG_S_DRIVER);
    pisz(u, VIRTIO_MMIO_DEVICE_FEATURES_SEL, 1);
    EXPECT(czytaj(u, VIRTIO_MMIO_DEVICE_FEATURES) == 1); /* VERSION_1 */
    pisz(u, VIRTIO_MMIO_DEVICE_FEATURES_SEL, 0);
    EXPECT(czytaj(u, VIRTIO_MMIO_DEVICE_FEATURES) == (1u << 5 | 1u << VIRTIO_RING_F_EVENT_IDX));
    pisz(u, VIRTIO_MMIO_DRIVER_FEATURES_SEL, 1);
    pisz(u, VIRTIO_MMIO_DRIVER_FEATURES, cechy_wysokie);
    pisz(u, VIRTIO_MMIO_DRIVER_FEATURES_SEL, 0);
    pisz(u, VIRTIO_MMIO_DRIVER_FEATURES, 1u << 5);
    pisz(u, VIRTIO_MMIO_STATUS, 11);
    if (!(czytaj(u, VIRTIO_MMIO_STATUS) & VIRTIO_CONFIG_S_FEATURES_OK))
        return -1;
    pisz(u, VIRTIO_MMIO_QUEUE_SEL, 0);
    EXPECT(czytaj(u, VIRTIO_MMIO_QUEUE_NUM_MAX) == VQ_MAKS && czytaj(u, VIRTIO_MMIO_QUEUE_READY) == 0);
    pisz(u, VIRTIO_MMIO_QUEUE_NUM, 8);
    pisz(u, VIRTIO_MMIO_QUEUE_DESC_LOW, DESC);
    pisz(u, VIRTIO_MMIO_QUEUE_AVAIL_LOW, AVAIL);
    pisz(u, VIRTIO_MMIO_QUEUE_USED_LOW, USED);
    if (pisz(u, VIRTIO_MMIO_QUEUE_READY, 1) != 0)
        return -2;
    pisz(u, VIRTIO_MMIO_STATUS, 15);
    return 0;
}

static void t_transport(void)
{
    struct mmio_urz u;
    uint8_t b[8] = { 0 };
    const char *p = NULL;
    memset(pam, 0, sizeof pam);
    mmio_start(&u, &ops, NULL, &m, przerwij, cien[0]);
    EXPECT(resety == 1 && czytaj(&u, VIRTIO_MMIO_INTERRUPT_STATUS) == 0);
    EXPECT(sterownik(&u, 1) == 0 && mmio_dziala(&u, 0) && !mmio_dziala(&u, 1));
    EXPECT(czytaj(&u, VIRTIO_MMIO_QUEUE_READY) == 1);
    /* DRIVER_OK: the device looks into the ready queue once — a notification sent before it was dropped (0.10.1 step 3:
     * Linux's balloon notifies its statistics queue before DRIVER_OK) */
    EXPECT(powiadomienia == 1 && przerwania == 1);
    pisz(&u, VIRTIO_MMIO_STATUS, 15);
    EXPECT(powiadomienia == 1); /* only when DRIVER_OK is new */
    pisz(&u, VIRTIO_MMIO_INTERRUPT_ACK, VIRTIO_MMIO_INT_VRING);
    /* the queue's address cannot change while it is ready */
    pisz(&u, VIRTIO_MMIO_QUEUE_DESC_LOW, 0x5000);
    EXPECT(u.q[0].desc == DESC);
    /* notify: the device's handler, the interrupt; acknowledged */
    EXPECT(pisz(&u, VIRTIO_MMIO_QUEUE_NOTIFY, 0) == 0 && powiadomienia == 2 && przerwania == 2);
    EXPECT(czytaj(&u, VIRTIO_MMIO_INTERRUPT_STATUS) == VIRTIO_MMIO_INT_VRING);
    pisz(&u, VIRTIO_MMIO_INTERRUPT_ACK, VIRTIO_MMIO_INT_VRING);
    EXPECT(czytaj(&u, VIRTIO_MMIO_INTERRUPT_STATUS) == VIRTIO_MMIO_INT_VRING); /* always, while the driver works */
    /* 0.26.0: the driver wants no interrupt now (it is taking used buffers) — the device works, no interrupt; it wants
     * them again: the next one comes */
    {
        uint16_t flagi = VRING_AVAIL_F_NO_INTERRUPT, idx = 1;
        memcpy(pam + AVAIL, &flagi, 2);
        EXPECT(mmio_powiadomienie(&u, 0, &p) == 0 && powiadomienia == 3 && przerwania == 2 && u.zbedne == 1);
        flagi = 0;
        memcpy(pam + AVAIL, &flagi, 2);
        EXPECT(mmio_powiadomienie(&u, 0, &p) == 0 && powiadomienia == 4 && przerwania == 3 && u.przerwania == 3);
        pisz(&u, VIRTIO_MMIO_INTERRUPT_ACK, VIRTIO_MMIO_INT_VRING);
        mmio_uzyte(&u, 1); /* a queue not ready, a queue that does not exist: nobody waits for it */
        mmio_uzyte(&u, 5);
        EXPECT(przerwania == 3);
        EXPECT(!vq_czekaja(&u.q[0], &m) && !vq_czekaja(&u.q[1], &m));
        memcpy(pam + AVAIL + 2, &idx, 2);
        EXPECT(vq_czekaja(&u.q[0], &m));
        memset(pam + AVAIL + 2, 0, 2);
        powiadomienia = 2, przerwania = 2;
    }
    /* a queue that is not ready, a queue that does not exist: nothing */
    EXPECT(pisz(&u, VIRTIO_MMIO_QUEUE_NOTIFY, 1) == 0 && pisz(&u, VIRTIO_MMIO_QUEUE_NOTIFY, 7) == 0 && powiadomienia == 2);
    /* 0.11.2: the eventfd KVM signals for a queue (powiadomienia.c) — the same as the register: the ready queue goes to
     * the device, the rest (not ready, does not exist, a huge number) is ignored */
    EXPECT(mmio_powiadomienie(&u, 0, &p) == 0 && powiadomienia == 3 && przerwania == 3);
    pisz(&u, VIRTIO_MMIO_INTERRUPT_ACK, VIRTIO_MMIO_INT_VRING);
    EXPECT(mmio_powiadomienie(&u, 1, &p) == 0 && mmio_powiadomienie(&u, 7, &p) == 0 &&
           mmio_powiadomienie(&u, 0x80000000u, &p) == 0 && powiadomienia == 3);
    /* configuration: what the device says is in the shadow at once, zeros behind its end, writes out of range ignored */
    EXPECT(memcmp(u.cien + VIRTIO_MMIO_CONFIG, konfig, sizeof konfig) == 0 && czytaj(&u, VIRTIO_MMIO_CONFIG + 8) == 0);
    EXPECT(mmio_pisz(&u, VIRTIO_MMIO_CONFIG + 7, (const uint8_t *)"\x09", 1, &p) == 0 && konfig[7] == 9);
    EXPECT(u.cien[VIRTIO_MMIO_CONFIG + 7] == 9);
    EXPECT(mmio_pisz(&u, VIRTIO_MMIO_CONFIG + 7, (const uint8_t *)"\x09\x09", 2, &p) == 0 && konfig_zapisy == 1);
    /* the device changes it: two steps of the generation, status bit 1 until the driver acknowledges it */
    {
        uint32_t gen = czytaj(&u, VIRTIO_MMIO_CONFIG_GENERATION);
        int bylo = przerwania;
        konfig[0] = 77;
        mmio_konfig_zmiana(&u);
        EXPECT(u.cien[VIRTIO_MMIO_CONFIG] == 77 && czytaj(&u, VIRTIO_MMIO_CONFIG_GENERATION) == gen + 2);
        EXPECT(czytaj(&u, VIRTIO_MMIO_INTERRUPT_STATUS) == (VIRTIO_MMIO_INT_VRING | VIRTIO_MMIO_INT_CONFIG));
        EXPECT(przerwania == bylo + 1);
        pisz(&u, VIRTIO_MMIO_INTERRUPT_ACK, VIRTIO_MMIO_INT_VRING | VIRTIO_MMIO_INT_CONFIG);
        EXPECT(czytaj(&u, VIRTIO_MMIO_INTERRUPT_STATUS) == VIRTIO_MMIO_INT_VRING);
        konfig[0] = 78;
        mmio_odswiez(&u); /* learned late, before the guest runs: no interrupt, no generation */
        EXPECT(u.cien[VIRTIO_MMIO_CONFIG] == 78 && czytaj(&u, VIRTIO_MMIO_CONFIG_GENERATION) == gen + 2);
        przerwania = bylo;
    }
    /* registers only in 4 bytes, aligned */
    EXPECT(mmio_pisz(&u, VIRTIO_MMIO_STATUS, b, 1, &p) == -1 && p != NULL);
    EXPECT(mmio_pisz(&u, VIRTIO_MMIO_STATUS + 2, b, 4, &p) == -1);
    /* reset (the start and the driver's own reset were 1 and 2) */
    pisz(&u, VIRTIO_MMIO_STATUS, 0);
    EXPECT(resety == 3 && !mmio_dziala(&u, 0) && czytaj(&u, VIRTIO_MMIO_STATUS) == 0);
    /* the device's handler refuses: the machine ends (-1 up) */
    EXPECT(sterownik(&u, 1) == 0);
    pisz(&u, VIRTIO_MMIO_QUEUE_SEL, 1);
    pisz(&u, VIRTIO_MMIO_QUEUE_NUM, 8);
    pisz(&u, VIRTIO_MMIO_QUEUE_DESC_LOW, DESC + 0x100);
    pisz(&u, VIRTIO_MMIO_QUEUE_AVAIL_LOW, AVAIL + 0x100);
    pisz(&u, VIRTIO_MMIO_QUEUE_USED_LOW, USED + 0x100);
    EXPECT(pisz(&u, VIRTIO_MMIO_QUEUE_READY, 1) == 0 && pisz(&u, VIRTIO_MMIO_QUEUE_NOTIFY, 1) == -1);
    /* without VERSION_1, or with a feature not offered: no FEATURES_OK */
    pisz(&u, VIRTIO_MMIO_STATUS, 0);
    EXPECT(sterownik(&u, 0) == -1);
    pisz(&u, VIRTIO_MMIO_STATUS, 0);
    EXPECT(sterownik(&u, 1 | 2) == -1);
    /* a queue outside memory refused when it becomes ready */
    pisz(&u, VIRTIO_MMIO_STATUS, 0);
    pisz(&u, VIRTIO_MMIO_QUEUE_SEL, 0);
    pisz(&u, VIRTIO_MMIO_QUEUE_NUM, 8);
    pisz(&u, VIRTIO_MMIO_QUEUE_DESC_LOW, PAMIEC);
    EXPECT(pisz(&u, VIRTIO_MMIO_QUEUE_READY, 1) == -1);
    pisz(&u, VIRTIO_MMIO_QUEUE_NUM, 1000); /* above the maximum: 0, refused at ready */
    pisz(&u, VIRTIO_MMIO_QUEUE_DESC_LOW, DESC);
    EXPECT(pisz(&u, VIRTIO_MMIO_QUEUE_READY, 1) == -1);
    /* 0.25.10: device with deeper queue (VQ_GPU_MAKS = 512) accepts 512 slots, still rejects chains > VQ_MAKS */
    {
        struct mmio_ops duze = ops;
        struct mmio_urz g;
        struct vq_lancuch l;
        duze.kolejka_maks = VQ_GPU_MAKS;
        memset(pam, 0, sizeof pam);
        mmio_start(&g, &duze, NULL, &m, przerwij, cien[1]);
        pisz(&g, VIRTIO_MMIO_QUEUE_SEL, 0);
        EXPECT(czytaj(&g, VIRTIO_MMIO_QUEUE_NUM_MAX) == VQ_GPU_MAKS);
        pisz(&g, VIRTIO_MMIO_QUEUE_NUM, VQ_GPU_MAKS);
        pisz(&g, VIRTIO_MMIO_QUEUE_DESC_LOW, 0x1000);
        pisz(&g, VIRTIO_MMIO_QUEUE_AVAIL_LOW, 0x4000);
        pisz(&g, VIRTIO_MMIO_QUEUE_USED_LOW, 0x5000);
        EXPECT(pisz(&g, VIRTIO_MMIO_QUEUE_READY, 1) == 0 && g.q[0].rozmiar == VQ_GPU_MAKS);
        for (int i = 0; i <= VQ_MAKS; i++)
            opis(i, 0x8000, 16, i < VQ_MAKS ? VRING_DESC_F_NEXT : 0, (uint16_t)(i + 1));
        {
            uint16_t glowa = 0, idx = 1;
            memcpy(pam + 0x4000 + 4, &glowa, 2);
            memcpy(pam + 0x4000 + 2, &idx, 2);
        }
        EXPECT(vq_wez(&g.q[0], &m, &l, &p) == -1 && p != NULL);
    }
}

/* 0.10.1 step 1: the guest's lines with numbers on the control channel (linia.c) — only the exact form passes */
static void t_linie(void)
{
    uint32_t w[3];
    EXPECT(linia_liczby("liczniki 812 3 0", "liczniki", w, 3, 1u << 24) == 1 && w[0] == 812 && w[1] == 3 && w[2] == 0);
    EXPECT(linia_liczby("kto 1 128 28", "kto", w, 3, 999) == 1 && w[1] == 128 && w[2] == 28);
    EXPECT(linia_liczby("kto 1 2", "kto", w, 3, 999) == 0);            /* too few */
    EXPECT(linia_liczby("kto 1 2 3 4", "kto", w, 3, 999) == 0);        /* too many */
    EXPECT(linia_liczby("kto 1 2 1000", "kto", w, 3, 999) == 0);       /* above the limit */
    EXPECT(linia_liczby("kto 1 2 99999999999999999999", "kto", w, 3, 999) == 0); /* no overflow */
    EXPECT(linia_liczby("kto 1  2 3", "kto", w, 3, 999) == 0);         /* two spaces */
    EXPECT(linia_liczby("kto 1 -2 3", "kto", w, 3, 999) == 0);         /* a sign */
    EXPECT(linia_liczby("kto 1 02 3", "kto", w, 3, 999) == 0);         /* a leading zero */
    EXPECT(linia_liczby("kto 1 2 3 ", "kto", w, 3, 999) == 0);         /* trailing */
    EXPECT(linia_liczby("kto 1 2 3x", "kto", w, 3, 999) == 0);
    EXPECT(linia_liczby("ktoś 1 2 3", "kto", w, 3, 999) == 0);         /* another word */
    EXPECT(linia_liczby("kto", "kto", w, 3, 999) == 0);
    EXPECT(linia_liczby("kto 4294967295", "kto", w, 1, 0xffffffffu) == 1 && w[0] == 0xffffffffu);
    EXPECT(linia_liczby("kto 4294967296", "kto", w, 1, 0xffffffffu) == 0);
}

int main(void)
{
    t_linie();
    t_lancuchy();
    t_wrogie();
    t_posrednie();
    t_zdarzenia();
    t_sprawdz();
    t_transport();
    return K1_TEST_KONIEC("test_virtio");
}
