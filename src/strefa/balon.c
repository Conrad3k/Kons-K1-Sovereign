/* K1 strefa — virtio-balloon (virtio 1.2, section 5.5; 0.10.1 step 2, ADR 0044): the guest's memory is no longer
 * fixed. The guest has all of its upper limit from the start (the balloon is empty — a sudden page does not wait for
 * K1), and memory it no longer uses goes back to K1:
 *   - reporting (VIRTIO_BALLOON_F_REPORTING, queue 3): the guest kernel reports free blocks (2 MiB, about 2 s after they
 *     are freed — mm/page_reporting.c) and waits; each is punched out of the memfd of its memory
 *     (fallocate PUNCH_HOLE | KEEP_SIZE — the pages go back to K1, the guest gets zeros when it touches them again,
 *     counted in the VMM's sandbox once more). MADV_DONTNEED would only unmap shared memfd pages (ADR 0044 T2);
 *   - inflating (queue 0): K1 asks (num_pages, from nadzorca: STREFA_BALON) — the guest gives pages, punched out too;
 *     deflating (queue 1): it takes them back (nothing to do: a page punched out reads as zeros) — counted only;
 *   - statistics (STATS_VQ, queue 2): the guest's own numbers (available, caches) every few seconds — a hint for
 *     nadzorca, never the truth (a hostile guest only harms itself: its sandbox's memory.max is fixed — T4);
 *   - DEFLATE_ON_OOM: before its kernel kills a process, the guest takes pages back from the balloon (1 MiB a time).
 * No FREE_PAGE_HINT (for migration), PAGE_POISON, MUST_TELL_HOST. Every page number and block: strony.c.
 * ADR 0137: the balloon has a thread of its own — the queues and the state under mz.zamek, the pages go back to K1 without it:
 * a gigabyte taken at once must not hold the picture, the sound and the network of the zone. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stddef.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <linux/falloc.h>
#include <linux/virtio_balloon.h>
#include <linux/virtio_ids.h>

#include "k1_log.h"
#include "k1_teraz.h"
#include "strefa.h"
#include "strony.h"

enum { K_POMPUJ = 0, K_SPUSC = 1, K_STATY = 2, K_ZGLOS = 3 };
#define RUCH_S 5.0 /* a balloon that moved this lately: its guest's statistics are old within a second */

struct balon {
    uint32_t cel, jest;     /* num_pages (ours), actual (the guest's), in 4 KiB pages */
    uint64_t oddane;        /* bytes handed back to K1: inflated + reported */
    int glowa_staty;        /* the statistics' buffer we hold (its head), -1: none */
    double staty_t;
    uint64_t st[STRONY_STAT_MAKS];
    uint32_t st_jest;
    uint32_t jest_przy_statach; /* `jest` when the statistics came: they are older than the balloon (0.10.1 step 3) */
    double ruch_t;          /* when the balloon's size or its target last changed */
    unsigned gen;           /* resets so far: a chain taken before one is not given back after it */
};
static int budzik = -1;     /* eventfd: a queue was notified */
static struct balon balony[2] = { { .glowa_staty = -1 }, { .glowa_staty = -1 } }; /* [1]: a hostile test's slot */

static struct balon *stan(struct mmio_urz *u)
{
    return u == &mz.urz[URZ_BALON] ? &balony[0] : &balony[1];
}

/* What one chain asks for: runs of pages for K1 (none: an emptied list, statistics). */
struct praca {
    struct strony_zakres z[STRONY_LISTA_MAKS];
    int n;
    uint64_t bajty;
};
_Static_assert(STRONY_LISTA_MAKS >= VQ_MAKS, "a reported block a descriptor");

/* Runs of pages back to K1, without the lock; -1 when the kernel refuses (the machine ends: its memory is not what we think). */
static int oddaj(struct praca *p, const char **powod)
{
    p->bajty = 0;
    for (int i = 0; i < p->n; i++) {
        if (fallocate(mz.pamiec_fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, (off_t)p->z[i].od, (off_t)p->z[i].dl) != 0) {
            k1_log(TAG, "balon: oddanie pamięci nieudane: %s", strerror(errno));
            *powod = "balon: oddanie pamięci nieudane";
            return -1;
        }
        p->bajty += p->z[i].dl;
    }
    return 0;
}

static int lista(struct praca *p, const struct vq_lancuch *l, int pompuj, const char **powod)
{
    uint8_t buf[4 * STRONY_LISTA_MAKS];
    if (l->n_odczyt != l->n || l->dl_odczyt > sizeof buf) {
        *powod = "balon: lista stron nie do odczytu albo za długa";
        return -1;
    }
    vq_czytaj(l, 0, buf, l->dl_odczyt);
    p->n = strony_lista(buf, l->dl_odczyt, &mz.pamiec, p->z, powod);
    if (p->n < 0)
        return -1;
    if (!pompuj)
        p->n = 0; /* pages taken back: a page punched out reads as zeros, nothing to do */
    return 0;
}

static int zgloszenie(struct praca *p, const struct vq_lancuch *l, const char **powod)
{
    if (l->n_odczyt != 0) {
        *powod = "balon: zgłoszenie z częścią do odczytu";
        return -1;
    }
    for (p->n = 0; p->n < l->n; p->n++)
        if (strony_blok(&mz.pamiec, l->k[p->n].p, l->k[p->n].dl, &p->z[p->n], powod) != 0)
            return -1;
    return 0;
}

static int staty(struct balon *b, struct mmio_urz *u, const struct vq_lancuch *l, const char **powod)
{
    uint8_t buf[STRONY_STAT_DL * STRONY_STAT_MAKS];
    if (l->n_odczyt != l->n || l->dl_odczyt > sizeof buf) {
        *powod = "balon: statystyki nie do odczytu albo za długie";
        return -1;
    }
    vq_czytaj(l, 0, buf, l->dl_odczyt);
    if (strony_statystyki(buf, l->dl_odczyt, b->st, &b->st_jest, powod) != 0)
        return -1;
    if (b->glowa_staty >= 0) /* only one is ever ours to hold: the older back */
        vq_oddaj(&u->q[K_STATY], u->pamiec, (uint16_t)b->glowa_staty, 0);
    b->glowa_staty = l->glowa;
    b->staty_t = k1_teraz();
    b->jest_przy_statach = b->jest;
    return 0;
}

/* One chain of queue k, if there is one: taken under the lock, its pages given to K1 without it, given back to the guest under
 * the lock again. 1: done, 0: none, -1: the machine must end. */
static int jeden(struct mmio_urz *u, int k, const char **powod)
{
    static struct praca p; /* the balloon's thread only */
    struct balon *b = stan(u);
    struct vq_lancuch l;
    unsigned gen;
    int w;
    p.n = 0;
    zamek_wez("balon: kolejka");
    gen = b->gen;
    w = mmio_dziala(u, k) ? vq_wez(&u->q[k], u->pamiec, &l, powod) : 0;
    if (w > 0 && (k == K_ZGLOS ? zgloszenie(&p, &l, powod) : k == K_STATY ? staty(b, u, &l, powod)
                                                           : lista(&p, &l, k == K_POMPUJ, powod)) != 0)
        w = -1;
    zamek_oddaj();
    if (w <= 0 || k == K_STATY) /* the statistics' buffer stays ours until we want a new copy */
        return w;
    if (oddaj(&p, powod) != 0)
        return -1;
    zamek_wez("balon: wynik");
    b->oddane += p.bajty;
    if (gen == b->gen) {
        vq_oddaj(&u->q[k], u->pamiec, l.glowa, 0);
        mmio_uzyte(u, k);
    }
    zamek_oddaj();
    return 1;
}

static void *watek(void *arg)
{
    struct mmio_urz *u = &mz.urz[URZ_BALON];
    (void)arg;
    while (!mz.koniec) {
        struct pollfd p = { budzik, POLLIN, 0 };
        uint64_t v;
        int bylo = 1;
        if (poll(&p, 1, 1000) > 0 && read(budzik, &v, sizeof v) < 0)
            mz.nieznane++;
        while (bylo && !mz.koniec) {
            bylo = 0;
            for (int k = 0; k < balon_ops.n_kolejek; k++) {
                const char *powod = NULL;
                int w = jeden(u, k, &powod);
                if (w < 0) {
                    koniec(powod);
                    return NULL;
                }
                bylo |= w;
            }
        }
    }
    return NULL;
}

int balon_start(void)
{
    pthread_t w;
    budzik = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (budzik < 0 || pthread_create(&w, NULL, watek, NULL) != 0) {
        k1_log(TAG, "balon: wątek nieudany: %s", strerror(errno));
        return -1;
    }
    pthread_detach(w);
    return 0;
}

static int budzik_urzadzenia(const struct mmio_urz *u, int k)
{
    (void)k;
    return u == &mz.urz[URZ_BALON] ? budzik : -1;
}

/* The common thread, under mz.zamek: a hostile test's balloon (it has no thread), and a notification of ours that KVM did not
 * signal by itself (a processor's exit: mmio.c). */
static int powiadom(struct mmio_urz *u, int k, const char **powod)
{
    static struct praca p;
    struct vq_lancuch l;
    uint64_t jeden_raz = 1;
    int w, bylo = 0;
    if (u == &mz.urz[URZ_BALON])
        return write(budzik, &jeden_raz, sizeof jeden_raz) < 0 && errno != EAGAIN ? -1 : 0;
    while ((w = vq_wez(&u->q[k], u->pamiec, &l, powod)) > 0) {
        p.n = 0;
        if ((k == K_ZGLOS ? zgloszenie(&p, &l, powod) : k == K_STATY ? staty(stan(u), u, &l, powod)
                                                      : lista(&p, &l, k == K_POMPUJ, powod)) != 0 || oddaj(&p, powod) != 0)
            return -1;
        if (k != K_STATY)
            vq_oddaj(&u->q[k], u->pamiec, l.glowa, 0);
        bylo = 1;
    }
    if (bylo)
        mmio_uzyte(u, k);
    return w;
}

static void konfig(struct mmio_urz *u, uint32_t od, uint8_t *dst, uint32_t n)
{
    struct balon *b = stan(u);
    struct virtio_balloon_config c;
    memset(&c, 0, sizeof c);
    c.num_pages = b->cel;
    c.actual = b->jest;
    memcpy(dst, (const uint8_t *)&c + od, n);
}

/* The driver writes only `actual` (how many pages it holds); a write anywhere else is not the Linux driver's. */
static int konfig_pisz(struct mmio_urz *u, uint32_t od, const uint8_t *src, uint32_t n, const char **powod)
{
    struct balon *b = stan(u);
    uint32_t v;
    if (od != offsetof(struct virtio_balloon_config, actual) || n != 4) {
        *powod = "balon: zapis konfiguracji poza „actual”";
        return -1;
    }
    memcpy(&v, src, 4);
    if ((uint64_t)v * STRONA > mz.pamiec.rozmiar) {
        *powod = "balon: „actual” większe niż pamięć gościa";
        return -1;
    }
    if (v == b->cel && v != b->jest && u == &mz.urz[URZ_BALON]) /* the guest got to K1's target */
        k1_log(TAG, "balon: gość ma w nim %u MiB (cel)", v >> 8);
    if (v != b->jest)
        b->ruch_t = k1_teraz();
    b->jest = v;
    return 0;
}

static void reset(struct mmio_urz *u)
{
    struct balon *b = stan(u);
    b->jest = 0;
    b->glowa_staty = -1;
    b->st_jest = 0;
    b->jest_przy_statach = 0;
    b->gen++;
}

const struct mmio_ops balon_ops = {
    .id = VIRTIO_ID_BALLOON,
    .cechy = (1ull << VIRTIO_BALLOON_F_STATS_VQ) | (1ull << VIRTIO_BALLOON_F_DEFLATE_ON_OOM) |
             (1ull << VIRTIO_BALLOON_F_REPORTING),
    .n_kolejek = 4,
    .rozmiar_konfig = sizeof(struct virtio_balloon_config),
    .konfig_czytaj = konfig,
    .konfig_pisz = konfig_pisz,
    .powiadom = powiadom,
    .budzik = budzik_urzadzenia,
    .reset = reset,
};

/* ---- the main thread (main.c, under mz.zamek) ---- */

void balon_cel(uint32_t mib)
{
    uint64_t strony = (uint64_t)mib << 8;
    struct balon *b = &balony[0];
    if (strony > mz.pamiec.rozmiar / STRONA)
        strony = mz.pamiec.rozmiar / STRONA;
    if ((uint32_t)strony == b->cel)
        return;
    b->cel = (uint32_t)strony;
    b->ruch_t = k1_teraz();
    k1_log(TAG, "balon: cel %u MiB (gość ma w nim %u MiB)", mib, b->jest >> 8);
    mmio_konfig_zmiana(&mz.urz[URZ_BALON]);
}

int balon_pracuje(void)
{
    return balony[0].cel != balony[0].jest || (balony[0].ruch_t > 0 && k1_teraz() - balony[0].ruch_t < RUCH_S);
}

void balon_krok(double staty_co_s)
{
    struct balon *b = &balony[0];
    struct mmio_urz *u = &mz.urz[URZ_BALON];
    if (b->glowa_staty >= 0 && k1_teraz() - b->staty_t >= staty_co_s && mmio_dziala(u, K_STATY)) {
        vq_oddaj(&u->q[K_STATY], u->pamiec, (uint16_t)b->glowa_staty, 0); /* "a new copy, please" */
        b->glowa_staty = -1;
        mmio_uzyte(u, K_STATY);
    }
}

void balon_stan(struct balon_stan *s)
{
    const struct balon *b = &balony[0];
    struct stat st;
    s->w_k1_mib = fstat(mz.pamiec_fd, &st) == 0 ? (uint32_t)(((uint64_t)st.st_blocks * 512) >> 20) : 0;
    s->dostepna_mib = (b->st_jest & (1u << VIRTIO_BALLOON_S_AVAIL)) ? (int64_t)(b->st[VIRTIO_BALLOON_S_AVAIL] >> 20) : -1;
    /* the statistics come every few seconds, the balloon's size at once: what it took since then is not free any more
     * (0.10.1 step 3, CI run 156: K1's target ran past the guest's whole memory on numbers 5 s old), what it gave back is */
    if (s->dostepna_mib >= 0) {
        int64_t d = s->dostepna_mib + ((int64_t)b->jest_przy_statach - (int64_t)b->jest) / 256;
        s->dostepna_mib = d > 0 ? d : 0;
    }
    s->balon_mib = b->jest >> 8;
    s->cel_mib = b->cel >> 8;
    s->oddane_mib = (uint32_t)(b->oddane >> 20);
}
