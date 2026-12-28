/* K1 strefa — virtio-blk (virtio 1.2, section 5.2): the zone's images, READ ONLY (VIRTIO_BLK_F_RO). Up to three devices, each a
 * file nadzorca opened for us (read only): OBRAZ — the base image (0.14.0 step 1, ADR 0066: "baza") or the whole image
 * (the test zone), FD_OBRAZ; WARSTWA — the application's own layer on the base (the browser's), FD_WARSTWA, only when
 * the zone has one (the guest finds it by its id "k1-strefa-warstwa" and lays it over the base: gosc/warstwa.c); the
 * layer of an application from the Sklep comes from skarbiec instead (warstwa_skarb.c serves it). Such a zone may get a
 * third one (0.32.7, ADR 0133): PRZEGLADARKA — the browser's layer of this K1, FD_PRZEGLADARKA, for the application's links.
 *
 * T3 (ADR 0066): a read goes past K1's page cache (O_DIRECT, through an aligned buffer; the dm-verity device's loop
 * reads its partition directly too — nadzorca's obraz_strefy.c), so a block of an image is in memory once: in the
 * guest's own cache. A file that cannot (the test zone's image in the core) is read as before.
 *
 * 0.26.0 (ADR 0097 pkt 6): the disk answers in fractions of a millisecond to tens of them (a USB stick), so
 * K1_STREFA_WATKI_OBRAZU threads read — the notification only wakes one (ADR 0099: KVM signals `budzik` itself). A thread
 * takes one chain under mz.zamek, reads without it and gives the chain back under it: the window, the input and the sound
 * never wait for the disk, and the guest's reads go to it several at a time. A thread that sees more chains waiting wakes
 * the next one. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stddef.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <linux/virtio_blk.h>
#include <linux/virtio_ids.h>
#include <linux/virtio_ring.h>

#include "blk_prosba.h"
#include "k1_log.h"
#include "strefa.h"

#define BLOK 4096u         /* the logical block the guest is told (dm-verity's data block) */
#define WATKI K1_STREFA_WATKI_OBRAZU
#define CZESC (1u << 20)   /* bytes of one read of the disk: a longer request in parts */

struct dysk_ro {
    int fd;
    uint64_t *sektory;
    const char *id;       /* what the guest reads with GET_ID */
    int bezposrednio;     /* 1: O_DIRECT is on (blk_start) */
    unsigned long odczyty; /* requests done (the log at the end); under mz.zamek */
};
enum { D_OBRAZ, D_WARSTWA, D_PRZEGLADARKA, D_LICZBA };
static struct dysk_ro dyski[D_LICZBA] = {
    [D_OBRAZ] = { .fd = FD_OBRAZ, .sektory = &mz.obraz_sektory, .id = "k1-strefa-obraz" },
    [D_WARSTWA] = { .fd = FD_WARSTWA, .sektory = &mz.warstwa_sektory, .id = "k1-strefa-warstwa" },
    [D_PRZEGLADARKA] = { .fd = FD_PRZEGLADARKA, .sektory = &mz.przegladarka_sektory, .id = "k1-strefa-przegl" },
};

static unsigned resety[URZ_LICZBA]; /* of each device: a chain taken before one is not given back; under mz.zamek */

/* One reading thread: the chain it took and where from. */
struct czytelnik {
    struct vq_lancuch l;
    struct dysk_ro *d;
    struct mmio_urz *u;
    unsigned resety;
    uint8_t *bufor;
};
static uint8_t bufory[WATKI][CZESC + 2 * BLOK] __attribute__((aligned(BLOK)));

/* One idle thread at a time waits for `budzik` (chains may be waiting), the others for their turn to wait: one signal
 * wakes one thread. */
static pthread_mutex_t kolej = PTHREAD_MUTEX_INITIALIZER;
static int budzik = -1;

static void obudz_czytelnika(void)
{
    uint64_t jeden = 1;
    if (write(budzik, &jeden, sizeof jeden) < 0)
        mz.nieznane++;
}

static void czekaj_na_prosbe(void)
{
    uint64_t v;
    pthread_mutex_lock(&kolej);
    while (read(budzik, &v, sizeof v) < 0 && errno == EINTR)
        ;
    pthread_mutex_unlock(&kolej);
}

/* `dl` bytes from sector `sektor` into the chain, through the thread's buffer (O_DIRECT: rounded out to whole blocks). */
static int czytaj(void *ctx, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl, const char **powod)
{
    const struct czytelnik *c = ctx;
    uint64_t maska = c->d->bezposrednio ? BLOK - 1 : 0, od = sektor * BLK_SEKTOR, zrobione = 0;
    (void)powod;
    while (zrobione < dl) {
        uint64_t ile = dl - zrobione < CZESC ? dl - zrobione : CZESC, p = od + zrobione;
        uint64_t a = p & ~maska, b = (p + ile + maska) & ~maska;
        if (pread(c->d->fd, c->bufor, (size_t)(b - a), (off_t)a) != (ssize_t)(b - a))
            return BLK_BLAD;
        vq_zapisz(l, zrobione, c->bufor + (p - a), ile);
        zrobione += ile;
    }
    return 0;
}

/* The file a device reads; NULL: another device, or the layer from skarbiec. */
static struct dysk_ro *dysk(const struct mmio_urz *u)
{
    if (u->ops == &blk_ops)
        return &dyski[D_OBRAZ];
    if (u->ops == &przegladarka_ops)
        return &dyski[D_PRZEGLADARKA];
    return u->ops == &warstwa_ops && !warstwa_skarb() ? &dyski[D_WARSTWA] : NULL;
}

/* The next waiting chain of any image into c: 1, 0 none, -1 refused (*powod). */
static int wez(struct czytelnik *c, const char **powod)
{
    int w = 0, wiecej = 0;
    zamek_wez("obraz strefy: kolejka");
    for (int i = 0; i < URZ_LICZBA; i++) {
        struct mmio_urz *u = &mz.urz[i];
        if (dysk(u) == NULL || !mmio_dziala(u, 0))
            continue;
        if (w != 0) { /* taken from an earlier one: does this one wait too? */
            wiecej |= vq_czekaja(&u->q[0], u->pamiec);
            continue;
        }
        if ((w = vq_wez(&u->q[0], u->pamiec, &c->l, powod)) < 0)
            break;
        if (w > 0)
            c->u = u, c->d = dysk(u), c->resety = resety[i], wiecej = vq_czekaja(&u->q[0], u->pamiec);
    }
    zamek_oddaj();
    if (wiecej)
        obudz_czytelnika();
    return w;
}

/* One waiting chain, done: 1; 0 when there is none; -1 when the machine must end. */
static int obsluz(struct czytelnik *c, const char **powod)
{
    struct blk_dysk b;
    uint32_t zapisane = 0;
    int w = wez(c, powod);
    if (w <= 0)
        return w;
    b = (struct blk_dysk){ .id = c->d->id, .sektory = *c->d->sektory, .czytaj = czytaj, .ctx = c };
    if (blk_prosba(&b, &c->l, &zapisane, powod) != 0)
        return -1;
    zamek_wez("obraz strefy: wynik");
    if (c->resety == resety[c->u - mz.urz]) {
        vq_oddaj(&c->u->q[0], c->u->pamiec, c->l.glowa, zapisane);
        mmio_uzyte(c->u, 0);
        c->d->odczyty++;
    }
    zamek_oddaj();
    return 1;
}

static void *watek(void *arg)
{
    struct czytelnik *c = arg;
    while (!mz.koniec) {
        const char *powod = NULL;
        int w;
        czekaj_na_prosbe();
        while (!mz.koniec && (w = obsluz(c, &powod)) != 0)
            if (w < 0) {
                koniec(powod);
                return NULL;
            }
    }
    return NULL;
}

/* O_DIRECT on the images' descriptors (the log says which), and the threads (they live until the process ends). */
int blk_start(void)
{
    static struct czytelnik c[WATKI];
    budzik = eventfd(0, EFD_CLOEXEC);
    if (budzik < 0) {
        k1_log(TAG, "wątki obrazu: eventfd: %s", strerror(errno));
        return -1;
    }
    for (int i = 0; i < D_LICZBA; i++) {
        struct dysk_ro *d = &dyski[i];
        if (i == D_WARSTWA && warstwa_skarb()) /* 0.14.0 step 1b: a layer from skarbiec is not a file */
            continue;
        int fl = *d->sektory ? fcntl(d->fd, F_GETFL) : -1;
        d->bezposrednio = fl >= 0 && fcntl(d->fd, F_SETFL, fl | O_DIRECT) == 0;
        if (*d->sektory)
            k1_log(TAG, "obraz %s: %s", d->id + 10,
                   d->bezposrednio ? "czytany z pominięciem pamięci podręcznej K1" : "czytany przez pamięć podręczną");
    }
    for (int i = 0; i < WATKI; i++) {
        pthread_t t;
        c[i].bufor = bufory[i];
        if (pthread_create(&t, NULL, watek, &c[i]) != 0) {
            k1_log(TAG, "wątek odczytu obrazu nieudany");
            return -1;
        }
        pthread_detach(t);
    }
    return 0;
}

void blk_podsumowanie(void)
{
    k1_log(TAG, "obrazy strefy: odczyty %lu z obrazu, %lu z warstwy, %lu z przeglądarki", dyski[D_OBRAZ].odczyty,
           dyski[D_WARSTWA].odczyty, dyski[D_PRZEGLADARKA].odczyty);
}

static void konfig(struct mmio_urz *u, uint32_t od, uint8_t *dst, uint32_t n)
{
    struct virtio_blk_config c;
    memset(&c, 0, sizeof c);
    c.capacity = u->ops == &warstwa_ops ? mz.warstwa_sektory
                 : u->ops == &przegladarka_ops ? mz.przegladarka_sektory : mz.obraz_sektory;
    c.seg_max = VQ_MAKS - 2; /* the header and the status take two descriptors */
    c.blk_size = BLOK;
    memcpy(dst, (const uint8_t *)&c + od, n);
}

static int powiadom(struct mmio_urz *u, int k, const char **powod)
{
    (void)k;
    (void)powod;
    if (dysk(u) == NULL) /* 0.14.0 step 1b: its own thread reads skarbiec (warstwa_skarb.c) */
        warstwa_skarb_powiadom(u);
    else
        obudz_czytelnika();
    return 0;
}

static int budzik_urzadzenia(const struct mmio_urz *u, int k)
{
    (void)k;
    return dysk(u) == NULL ? warstwa_skarb_budzik() : budzik;
}

static void reset(struct mmio_urz *u)
{
    resety[u - mz.urz]++;
    if (dysk(u) == NULL)
        warstwa_skarb_reset(u);
}

#define URZADZENIE                                                                                                     \
    {                                                                                                                  \
        .id = VIRTIO_ID_BLOCK,                                                                                         \
        .cechy = (1ull << VIRTIO_BLK_F_RO) | (1ull << VIRTIO_BLK_F_SEG_MAX) | (1ull << VIRTIO_BLK_F_BLK_SIZE) |        \
                 (1ull << VIRTIO_RING_F_INDIRECT_DESC), /* a request takes one place of the queue, not up to 128 */    \
        .n_kolejek = 1, .rozmiar_konfig = sizeof(struct virtio_blk_config), .konfig_czytaj = konfig,                   \
        .powiadom = powiadom, .budzik = budzik_urzadzenia, .reset = reset,                                             \
    }
const struct mmio_ops blk_ops = URZADZENIE;
const struct mmio_ops warstwa_ops = URZADZENIE;
const struct mmio_ops przegladarka_ops = URZADZENIE;
