/* K1 — host test of the threads that read a zone's images (0.26.0, ADR 0097 pkt 6, src/strefa/blk.c) with the VMM's own
 * virtqueues and transport: a driver keeps both queues full of reads of random places and sizes — every byte that comes
 * back is the file's, every chain comes back once, no interrupt is lost (a driver that sleeps until one comes gets all of
 * its answers), a chain taken before a reset of the device never comes back after it. The image's driver works as Linux
 * does with VIRTIO_RING_F_EVENT_IDX (ADR 0099) and signals the threads' eventfd itself, as KVM does; the layer's one
 * uses the older flags and the device's handler. ASan/UBSan. */
#define _FILE_OFFSET_BITS 64
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <linux/virtio_blk.h>
#include <linux/virtio_config.h>
#include <linux/virtio_ring.h>

#include "k1_test_host.h"
#include "strefa.h"

#define PLIK (24u << 20)       /* bytes of an image */
#define NARAZ 32u              /* requests waiting at once in one queue (4 descriptors each) */
#define KAWALEK_MAKS (192u << 10)
#define MIEJSCE 0x40000u       /* guest memory of one request: its header, status and data */
#define KOLEJKA(q) ((unsigned)(q) * 0x4000u)
#define PROSBA(q, i) (0x10000u + ((unsigned)(q) * NARAZ + (i)) * MIEJSCE)
#define PAMIEC PROSBA(2, 0)

/* EXPECT counts without a lock: what the threads check ends the test at once. */
#define MUSI(warunek)                                                                       \
    do {                                                                                    \
        if (!(warunek)) {                                                                   \
            fprintf(stderr, "BŁĄD %s:%d: %s\n", __FILE__, __LINE__, #warunek);              \
            abort();                                                                        \
        }                                                                                   \
    } while (0)

struct maszyna mz;
const struct mmio_ops konsola_ops, rng_ops, klawiatura_ops, mysz_ops, gpu_ops, vsock_ops, dane_ops, balon_ops, dzwiek_ops;
static pthread_mutex_t zamek = PTHREAD_MUTEX_INITIALIZER;
static int przerwanie[2];
static uint8_t *pam, *plik[2];
static struct gosc_pamiec pamiec;

void zamek_wez(const char *kto) { (void)kto; pthread_mutex_lock(&zamek); }
void zamek_oddaj(void) { pthread_mutex_unlock(&zamek); }
void koniec(const char *powod) { fprintf(stderr, "koniec: %s\n", powod); abort(); }
int warstwa_skarb(void) { return 0; }
void warstwa_skarb_powiadom(struct mmio_urz *u) { (void)u; abort(); }
void warstwa_skarb_reset(struct mmio_urz *u) { (void)u; abort(); }
int warstwa_skarb_budzik(void) { abort(); }

static void przerwij(struct mmio_urz *u)
{
    uint64_t jeden = 1;
    MUSI(write(przerwanie[u == &mz.urz[URZ_WARSTWA]], &jeden, 8) == 8);
}

struct prosba {
    uint64_t sektor;
    uint32_t dl;
    int czeka;
};

struct sterownik {
    int q;                    /* 0 the image, 1 the layer */
    struct mmio_urz *u;
    struct prosba p[NARAZ];
    uint16_t avail, used;
    unsigned long zrobione, spanie, sygnaly;
    unsigned ziarno;
};

static uint8_t *w_pam(uint64_t a) { return pam + a; }

static void deskryptor(struct sterownik *s, unsigned i, uint64_t adres, uint32_t dl, uint16_t flagi)
{
    struct vring_desc d = { adres, dl, flagi, (uint16_t)(i + 1) };
    memcpy(w_pam(KOLEJKA(s->q)) + i * sizeof d, &d, sizeof d);
}

/* A new read in place i: a random place and size, the data in two pieces that meet in the middle of a page. */
static void popros(struct sterownik *s, unsigned i)
{
    struct prosba *p = &s->p[i];
    uint64_t a = PROSBA(s->q, i);
    struct virtio_blk_outhdr h = { .type = VIRTIO_BLK_T_IN };
    uint32_t pol;
    uint16_t glowa = (uint16_t)(4 * i), idx = (uint16_t)(s->avail + 1);
    p->dl = ((unsigned)rand_r(&s->ziarno) % (KAWALEK_MAKS / 512) + 1) * 512;
    p->sektor = ((unsigned)rand_r(&s->ziarno) * 7919ull) % ((PLIK - p->dl) / 512 + 1);
    p->czeka = 1;
    pol = p->dl / 2 + 100;
    h.sector = p->sektor;
    memcpy(w_pam(a), &h, sizeof h);
    memset(w_pam(a + 0x1000), 0xee, p->dl);
    w_pam(a + 64)[0] = 0xee;
    deskryptor(s, glowa, a, sizeof h, VRING_DESC_F_NEXT);
    deskryptor(s, glowa + 1u, a + 0x1000, pol, VRING_DESC_F_NEXT | VRING_DESC_F_WRITE);
    deskryptor(s, glowa + 2u, a + 0x1000 + pol, p->dl - pol, VRING_DESC_F_NEXT | VRING_DESC_F_WRITE);
    deskryptor(s, glowa + 3u, a + 64, 1, VRING_DESC_F_WRITE);
    memcpy(w_pam(KOLEJKA(s->q) + 0x1000) + 4 + 2 * (s->avail % VQ_MAKS), &glowa, 2);
    __atomic_store_n((uint16_t *)(void *)w_pam(KOLEJKA(s->q) + 0x1002), idx, __ATOMIC_SEQ_CST);
    s->avail = idx;
}

#define UZYTE_ZD(s) (KOLEJKA((s)->q) + 0x1000 + 4 + 2 * VQ_MAKS)    /* used_event */
#define DOSTEPNE_ZD(s) (KOLEJKA((s)->q) + 0x2000 + 4 + 8 * VQ_MAKS) /* avail_event */

/* `n` new requests are in the ring: the device told — with EVENT_IDX only when it asked for it (virtqueue_kick). */
static void powiadom(struct sterownik *s, unsigned n)
{
    const char *powod = NULL;
    if (s->u->q[0].zdarzenia) {
        uint64_t jeden = 1;
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        if (vring_need_event(__atomic_load_n((const uint16_t *)(const void *)w_pam(DOSTEPNE_ZD(s)), __ATOMIC_SEQ_CST), s->avail,
                             (uint16_t)(s->avail - n))) {
            s->sygnaly++;
            MUSI(write(s->u->ops->budzik(s->u, 0), &jeden, 8) == 8);
        }
        return;
    }
    s->sygnaly++;
    zamek_wez("test");
    MUSI(mmio_powiadomienie(s->u, 0, &powod) == 0);
    zamek_oddaj();
}

static uint16_t uzyte(const struct sterownik *s)
{
    return __atomic_load_n((const uint16_t *)(const void *)w_pam(KOLEJKA(s->q) + 0x2002), __ATOMIC_SEQ_CST);
}

static void bez_przerwan(const struct sterownik *s, uint16_t flagi) /* as virtqueue_disable_cb, _enable_cb */
{
    if (s->u->q[0].zdarzenia) { /* nothing to turn off: used_event stays behind */
        if (flagi == 0)
            __atomic_store_n((uint16_t *)(void *)w_pam(UZYTE_ZD(s)), s->used, __ATOMIC_SEQ_CST);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        return;
    }
    __atomic_store_n((uint16_t *)(void *)w_pam(KOLEJKA(s->q) + 0x1000), flagi, __ATOMIC_SEQ_CST);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

/* The answers that came: checked, and new requests in their places while `nowe` lasts. */
static void odbierz(struct sterownik *s, long *nowe)
{
    while (s->used != uzyte(s)) {
        struct vring_used_elem e;
        struct prosba *p;
        uint64_t a;
        memcpy(&e, w_pam(KOLEJKA(s->q) + 0x2004) + 8 * (s->used % VQ_MAKS), 8);
        s->used++;
        MUSI(e.id % 4 == 0 && e.id / 4 < NARAZ);
        p = &s->p[e.id / 4 % NARAZ];
        a = PROSBA(s->q, e.id / 4 % NARAZ);
        MUSI(p->czeka && e.len == p->dl + 1 && w_pam(a + 64)[0] == VIRTIO_BLK_S_OK);
        MUSI(memcmp(w_pam(a + 0x1000), plik[s->q] + p->sektor * 512, p->dl) == 0);
        p->czeka = 0;
        s->zrobione++;
        if ((*nowe)-- > 0)
            popros(s, e.id / 4 % NARAZ), powiadom(s, 1);
    }
}

/* Linux's virtblk_done: no interrupts while it takes answers, then a sleep until the next one. */
static void *kierowca(void *arg)
{
    struct sterownik *s = arg;
    long nowe = 3000;
    for (unsigned i = 0; i < NARAZ; i++)
        popros(s, i);
    powiadom(s, NARAZ);
    while (s->zrobione < 3000 + NARAZ) {
        struct pollfd p = { przerwanie[s->q], POLLIN, 0 };
        uint64_t v;
        int r;
        bez_przerwan(s, VRING_AVAIL_F_NO_INTERRUPT);
        odbierz(s, &nowe);
        bez_przerwan(s, 0);
        if (s->used != uzyte(s) || s->zrobione == 3000 + NARAZ)
            continue;
        s->spanie++;
        r = poll(&p, 1, 20000);
        MUSI(r == 1 && read(przerwanie[s->q], &v, 8) == 8); /* else: asleep with answers waiting — a lost interrupt */
    }
    return NULL;
}

static void uruchom(struct sterownik *s)
{
    s->u->status = VIRTIO_CONFIG_S_DRIVER_OK;
    s->u->q[0] = (struct virtq){ .rozmiar = VQ_MAKS, .gotowa = 1, .desc = KOLEJKA(s->q), .avail = KOLEJKA(s->q) + 0x1000,
                                 .used = KOLEJKA(s->q) + 0x2000, .maks = VQ_MAKS, .zdarzenia = s->q == 0 };
    memset(w_pam(KOLEJKA(s->q)), 0, 0x4000);
    s->avail = s->used = 0;
}

/* The guest resets the device with every request waiting: none of them is given back into the new queue. */
static void t_reset(struct sterownik *s)
{
    for (int proba = 0; proba < 200; proba++) {
        const char *powod = NULL;
        uint32_t zero = 0;
        for (unsigned i = 0; i < NARAZ; i++)
            popros(s, i);
        powiadom(s, NARAZ);
        zamek_wez("test");
        MUSI(mmio_pisz(s->u, 0x70 /* STATUS */, (const uint8_t *)&zero, 4, &powod) == 0);
        uruchom(s);
        zamek_oddaj();
        poll(NULL, 0, 1);
        MUSI(uzyte(s) == 0);
    }
}

int main(void)
{
    static struct sterownik s[2];
    static uint8_t cien[2][MMIO_ROZMIAR] __attribute__((aligned(4096)));
    static const int fd_obrazu[2] = { FD_OBRAZ, FD_WARSTWA };
    pthread_t t[2];
    pam = aligned_alloc(4096, PAMIEC);
    pamiec = (struct gosc_pamiec){ pam, PAMIEC, 0 };
    for (int q = 0; q < 2; q++) {
        char nazwa[] = "/tmp/k1-test-blk-XXXXXX";
        int fd = mkstemp(nazwa);
        plik[q] = malloc(PLIK);
        for (size_t i = 0; i < PLIK / 4; i++)
            ((uint32_t *)(void *)plik[q])[i] = (uint32_t)i * 2654435761u + (uint32_t)q;
        EXPECT(fd >= 0 && write(fd, plik[q], PLIK) == (ssize_t)PLIK && unlink(nazwa) == 0);
        EXPECT(dup2(fd, fd_obrazu[q]) == fd_obrazu[q]);
    }
    for (int q = 0; q < 2; q++)
        przerwanie[q] = fcntl(eventfd(0, EFD_CLOEXEC), F_DUPFD_CLOEXEC, 32);
    mz.obraz_sektory = mz.warstwa_sektory = PLIK / 512;
    for (int i = 0; i < URZ_LICZBA; i++)
        mz.urz[i].ops = &rng_ops;
    mmio_start(&mz.urz[URZ_OBRAZ], &blk_ops, NULL, &pamiec, przerwij, cien[0]);
    mmio_start(&mz.urz[URZ_WARSTWA], &warstwa_ops, NULL, &pamiec, przerwij, cien[1]);
    EXPECT(blk_start() == 0);
    for (int q = 0; q < 2; q++) {
        s[q] = (struct sterownik){ .q = q, .u = &mz.urz[q ? URZ_WARSTWA : URZ_OBRAZ], .ziarno = 7u + (unsigned)q };
        uruchom(&s[q]);
    }
    for (int q = 0; q < 2; q++)
        EXPECT(pthread_create(&t[q], NULL, kierowca, &s[q]) == 0);
    for (int q = 0; q < 2; q++)
        pthread_join(t[q], NULL);
    for (int q = 0; q < 2; q++) {
        printf("test_blk_watki: %s: odczyty %lu, powiadomienia %lu, przerwania %lu (zbędne %lu), sterownik zasypiał %lu razy\n",
               q == 0 ? "EVENT_IDX" : "flagi", s[q].zrobione, s[q].sygnaly, s[q].u->przerwania, s[q].u->zbedne, s[q].spanie);
        EXPECT(s[q].u->zbedne > 0);
    }
    EXPECT(s[0].sygnaly < s[1].sygnaly);
    t_reset(&s[0]);
    return K1_TEST_KONIEC("test_blk_watki");
}
