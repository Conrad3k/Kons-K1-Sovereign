/* K1 strefa — virtio-blk (virtio 1.2, section 5.2) for the disk of a zone that remembers (0.10.0 step 5, ADR 0042 T11):
 * the guest's second disk (/dev/vdb), written and read through the cache of dysk.c; its pieces live in skarbiec as
 * objects of the zone's owner (fd 8 from nadzorca: a channel to skarbiec, the zone's profile the owner), a piece never
 * written comes from the zone's empty disk (fd 9: /rdzen/strefy/dysk.img, read only), one behind its end is zeros: the
 * disk is bigger than the file system on it, which grows when the guest needs it (ADR 0131). A zone that forgets (or one
 * started without them: no K1-DANE) gets neither: the disk has 0 sectors and the guest keeps its data in memory.
 *
 * Skarbiec answers in milliseconds to seconds (a USB stick, its compaction), so the requests are done by a thread of
 * their own: the processor thread only wakes it (under mz.zamek, as every device), the disk thread takes the chains
 * under the lock, does them without it and gives them back under it — a slow disk never stops the window or the input.
 * Every request is checked by blk_prosba.c; one no honest driver sends ends the machine. At the end the dirty pieces are saved (main.c: dane_koniec) — the guest synced before, normally. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <linux/virtio_blk.h>
#include <linux/virtio_ids.h>
#include <linux/virtio_ring.h>

#include "blk_prosba.h"
#include "dysk.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_teraz.h"
#include "strefa.h"

#define CZEKAJ_S 30.0           /* one answer of skarbiec, at most (it may be compacting a segment) */
#define KONIEC_S 20.0           /* saving the dirty pieces at the end, at most */

static struct {
    int jest;                /* the zone remembers: fd 8 and 9 are there */
    struct dysk d;
    uint32_t wzor;           /* pieces of the empty disk */
    int budzik;              /* eventfd: the queue was notified, or the end */
    pthread_t watek;
    volatile int koniec;
    unsigned gen;            /* resets of the device (a chain taken before one is not given back) */
    struct mmio_urz *u;
    double do_kiedy;         /* the end: skarbiec's answers no later than this */
    int bez_klucza;          /* skarbiec's key is gone (sleep, the password screen after it): its answers come later */
    int zapisz_teraz;        /* …and what waits here should be saved before it goes */
    int skarb_padl;          /* the channel to skarbiec closed: logged once */
} dn = { .budzik = -1 };

static uint8_t bufor[BLK_ZADANIE_MAKS];
static struct vq_lancuch lancuchy[VQ_MAKS];

/* ---- the source of the pieces: skarbiec, and the empty disk ---- */

int skarb_przerwij(void)
{
    return mz.prosba_nadzorcy && __atomic_load_n(&dn.bez_klucza, __ATOMIC_ACQUIRE);
}

int skarb_dalej(double *koniec, int *czekal)
{
    int spi = __atomic_load_n(&dn.bez_klucza, __ATOMIC_ACQUIRE);
    if (skarb_przerwij())
        return 0;
    if (!spi && !*czekal)
        return 0;
    *czekal = spi;
    *koniec = k1_teraz() + CZEKAJ_S;
    return 1;
}

/* skarbiec's next answer to a request of type `typ`, its object in *id: 1 = DANE (a piece in the memfd *fd),
 * 0 = WYNIK (*wynik), -1: none in time, or the channel closed. */
static int odpowiedz(int typ, uint32_t *id, int *fd, int *wynik)
{
    double koniec = k1_teraz() + CZEKAJ_S;
    int czekal = 0;
    if (dn.do_kiedy > 0 && dn.do_kiedy < koniec)
        koniec = dn.do_kiedy;
    for (;;) {
        struct k1_komunikat k;
        struct pollfd p = { FD_SKARB, POLLIN, 0 };
        double zostalo = koniec - k1_teraz();
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_SKARB, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, fd);
        if (w == K1_ODB_KONIEC) {
            if (!dn.skarb_padl++)
                k1_log(TAG, "dysk strefy: kanał do skarbca zamknięty — zapis i odczyt niemożliwe");
            return -1;
        }
        if (w == K1_ODB_PUSTO && (skarb_przerwij() || (zostalo <= 0 && (dn.do_kiedy > 0 || !skarb_dalej(&koniec, &czekal)))))
            return -1;
        if (w == K1_ODB_PUSTO && zostalo > 0 && poll(&p, 1, zostalo > 1 ? 1000 : (int)(zostalo * 1000.0) + 1) < 0 && errno != EINTR)
            return -1;
        if (w != K1_ODB_JEST)
            continue;
        *id = k.obiekt;
        if (k.typ == K1_KOM_SKARB_DANE && typ == K1_KOM_SKARB_CZYTAJ && k.a == (int32_t)DYSK_KAWALEK)
            return 1;
        if (*fd >= 0)
            close(*fd);
        *wynik = k.typ == K1_KOM_SKARB_WYNIK ? k.b : -1; /* a piece of another size: never its content guessed */
        if ((k.typ == K1_KOM_SKARB_WYNIK && k.a == typ) || (k.typ == K1_KOM_SKARB_DANE && typ == K1_KOM_SKARB_CZYTAJ))
            return 0;
    }
}

static int wczytaj(void *ctx, uint32_t nr, uint8_t *buf)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKARB_CZYTAJ, K1_OB_DYSK + nr, 0, 0, 0, 0, 0);
    uint32_t id = 0;
    int fd = -1, wynik = 0, r;
    (void)ctx;
    if (k1_kanal_wyslij(FD_SKARB, &k, sizeof k, -1) != 0)
        return -1;
    while ((r = odpowiedz(K1_KOM_SKARB_CZYTAJ, &id, &fd, &wynik)) >= 0 && id != K1_OB_DYSK + nr)
        if (r == 1) /* an answer we stopped waiting for */
            close(fd);
    if (r < 0)
        return -1;
    if (r == 1) {
        r = k1_memfd_czytaj(fd, buf, DYSK_KAWALEK);
        close(fd);
        return r == 0 ? 0 : -1;
    }
    if (wynik != K1_SKARB_BRAK) /* a locked or failing vault: never the empty disk instead of the data */
        return -1;
    if (nr >= dn.wzor) {
        memset(buf, 0, DYSK_KAWALEK);
        return 1;
    }
    return pread(FD_WZOR, buf, DYSK_KAWALEK, (off_t)nr * DYSK_KAWALEK) == (ssize_t)DYSK_KAWALEK ? 1 : -1;
}

/* All the pieces go at once (skarbiec commits what waits in our channel together), then their answers in any order. */
static void zapisz(void *ctx, struct dysk_zapis *z, int n)
{
    uint8_t czeka[DYSK_PACZKA] = { 0 };
    int ile = 0;
    (void)ctx;
    for (int i = 0; i < n; i++) {
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKARB_ZAPISZ, K1_OB_DYSK + z[i].nr, (int32_t)DYSK_KAWALEK, 0, 0, 0, 0);
        int m = k1_memfd_z_danymi("k1-dysk", z[i].dane, DYSK_KAWALEK);
        z[i].wynik = -1;
        if (m < 0)
            continue;
        czeka[i] = k1_kanal_wyslij(FD_SKARB, &k, sizeof k, m) == 0;
        ile += czeka[i];
        close(m);
    }
    while (ile > 0) {
        uint32_t id = 0;
        int fd = -1, wynik = -1;
        if (odpowiedz(K1_KOM_SKARB_ZAPISZ, &id, &fd, &wynik) != 0)
            return; /* those without an answer stay dirty */
        for (int i = 0; i < n; i++)
            if (czeka[i] && id == K1_OB_DYSK + z[i].nr)
                czeka[i] = 0, ile--, z[i].wynik = wynik == 0 ? 0 : -1;
    }
}

/* ADR 0099: the pieces the guest freed — deleted in skarbiec, together as the writes; one it does not have is as good. */
static int usun(void *ctx, const uint32_t *nr, int n)
{
    int ile = 0, wynik = 0;
    (void)ctx;
    for (int i = 0; i < n; i++) {
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKARB_USUN, K1_OB_DYSK + nr[i], 0, 0, 0, 0, 0);
        if (k1_kanal_wyslij(FD_SKARB, &k, sizeof k, -1) == 0)
            ile++;
        else
            wynik = -1;
    }
    while (ile > 0) {
        uint32_t id = 0;
        int fd = -1, w = -1;
        if (odpowiedz(K1_KOM_SKARB_USUN, &id, &fd, &w) != 0)
            return -1;
        for (int i = 0; i < n; i++)
            if (id == K1_OB_DYSK + nr[i]) {
                ile--;
                if (w != 0 && w != K1_SKARB_BRAK)
                    wynik = -1;
                break;
            }
    }
    return wynik;
}

/* ---- the requests ---- */

static int d_czytaj(void *ctx, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl, const char **powod)
{
    (void)ctx;
    (void)powod;
    if (!dn.jest || dysk_czytaj(&dn.d, sektor, bufor, dl) != 0)
        return BLK_BLAD;
    vq_zapisz(l, 0, bufor, dl);
    return 0;
}

static int d_pisz(void *ctx, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl)
{
    (void)ctx;
    if (!dn.jest || vq_czytaj(l, BLK_NAGLOWEK, bufor, dl) != dl)
        return BLK_BLAD;
    return dysk_pisz(&dn.d, sektor, bufor, dl) == 0 ? 0 : BLK_BLAD;
}

static int d_oproznij(void *ctx) /* what the guest wrote so far is in skarbiec before it hears "done" */
{
    (void)ctx;
    return !dn.jest || dysk_oproznij(&dn.d) == 0 ? 0 : BLK_BLAD;
}

static int d_zwolnij(void *ctx, uint64_t sektor, uint64_t n)
{
    (void)ctx;
    return !dn.jest || dysk_zwolnij(&dn.d, sektor, n) == 0 ? 0 : BLK_BLAD;
}

/* The chains the guest made available, done; 0, or -1 when the machine must end. */
static int obsluz(void)
{
    const struct blk_dysk b = { .id = "k1-strefa-dane", .sektory = dn.jest ? dn.d.sektory : 0, .czytaj = d_czytaj,
                                .pisz = d_pisz, .oproznij = d_oproznij, .zwolnij = d_zwolnij };
    uint32_t zapisane[VQ_MAKS];
    const char *powod = NULL;
    unsigned gen;
    int n = 0, w = 0;
    zamek_wez("dysk strefy: kolejka");
    gen = dn.gen;
    while (dn.u != NULL && mmio_dziala(dn.u, 0) && n < VQ_MAKS &&
           (w = vq_wez(&dn.u->q[0], dn.u->pamiec, &lancuchy[n], &powod)) > 0)
        n++;
    zamek_oddaj();
    if (w < 0) {
        koniec(powod);
        return -1;
    }
    for (int i = 0; i < n; i++)
        if (blk_prosba(&b, &lancuchy[i], &zapisane[i], &powod) != 0) {
            koniec(powod);
            return -1;
        }
    zamek_wez("dysk strefy: wynik");
    if (gen == dn.gen && n > 0) {
        for (int i = 0; i < n; i++)
            vq_oddaj(&dn.u->q[0], dn.u->pamiec, lancuchy[i].glowa, zapisane[i]);
        mmio_uzyte(dn.u, 0);
    }
    zamek_oddaj();
    return n == VQ_MAKS ? 1 : 0; /* a full batch: maybe more waiting */
}

static void *watek(void *arg)
{
    (void)arg;
    while (!dn.koniec) {
        struct pollfd p = { dn.budzik, POLLIN, 0 };
        uint64_t v;
        if (poll(&p, 1, 1000) > 0 && read(dn.budzik, &v, sizeof v) < 0)
            mz.nieznane++;
        if (__atomic_exchange_n(&dn.zapisz_teraz, 0, __ATOMIC_ACQ_REL) && dn.jest)
            k1_log(TAG, "dysk strefy: przed snem kawałki do zapisu %d%s", dysk_brudne(&dn.d),
                   dysk_oproznij(&dn.d) == 0 ? "" : " — nie wszystkie zapisane");
        while (!dn.koniec && obsluz() > 0)
            ;
    }
    return NULL;
}

static void obudz_watek(void)
{
    uint64_t jeden = 1;
    if (write(dn.budzik, &jeden, sizeof jeden) < 0)
        mz.nieznane++;
}

void dane_klucz(int bez_klucza)
{
    __atomic_store_n(&dn.bez_klucza, bez_klucza, __ATOMIC_RELEASE);
    if (bez_klucza)
        __atomic_store_n(&dn.zapisz_teraz, 1, __ATOMIC_RELEASE), obudz_watek();
}

static int powiadom(struct mmio_urz *u, int k, const char **powod)
{
    (void)k;
    (void)powod;
    dn.u = u;
    obudz_watek();
    return 0;
}

static int budzik(const struct mmio_urz *u, int k)
{
    (void)u;
    (void)k;
    return dn.budzik;
}

static void reset(struct mmio_urz *u)
{
    dn.u = u;
    dn.gen++;
}

static void konfig(struct mmio_urz *u, uint32_t od, uint8_t *dst, uint32_t n)
{
    struct virtio_blk_config c;
    (void)u;
    memset(&c, 0, sizeof c);
    c.capacity = dn.jest ? dn.d.sektory : 0;
    c.seg_max = VQ_MAKS - 2;
    /* DISCARD: whole pieces; 128 of them at most in a range, so a read never waits long for the deleting */
    c.max_discard_sectors = 128u * (DYSK_KAWALEK / DYSK_SEKTOR);
    c.max_discard_seg = BLK_ZWOLNIENIA;
    c.discard_sector_alignment = DYSK_KAWALEK / DYSK_SEKTOR;
    memcpy(dst, (const uint8_t *)&c + od, n);
}

const struct mmio_ops dane_ops = {
    .id = VIRTIO_ID_BLOCK,
    .cechy = (1ull << VIRTIO_BLK_F_SEG_MAX) | (1ull << VIRTIO_BLK_F_FLUSH) | (1ull << VIRTIO_BLK_F_DISCARD) |
             (1ull << VIRTIO_RING_F_INDIRECT_DESC),
    .n_kolejek = 1,
    .rozmiar_konfig = sizeof(struct virtio_blk_config),
    .konfig_czytaj = konfig,
    .powiadom = powiadom,
    .budzik = budzik,
    .reset = reset,
};

int dane_start(void)
{
    struct dysk_zrodlo z = { NULL, wczytaj, zapisz, usun };
    off_t rozmiar = lseek(FD_WZOR, 0, SEEK_END);
    int jest = fcntl(FD_SKARB, F_GETFD) >= 0 && rozmiar >= (off_t)DYSK_KAWALEK;
    dn.budzik = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (dn.budzik < 0)
        return -1;
    if (jest && dysk_start(&dn.d, K1_STREFA_DYSK_KAWALKI, z) != 0)
        return -1;
    dn.wzor = jest ? (uint32_t)((uint64_t)rozmiar / DYSK_KAWALEK) : 0;
    dn.jest = jest;
    if (pthread_create(&dn.watek, NULL, watek, NULL) != 0)
        return -1;
    k1_log(TAG, "dysk strefy: %s", jest ? "pamięta (dane w skarbcu)" : "brak — strefa zapomina po zamknięciu");
    if (jest)
        k1_log(TAG, "dysk strefy: %u kawałków po %u KiB, pusty dysk %u", dn.d.kawalki, DYSK_KAWALEK >> 10, dn.wzor);
    return 0;
}

void dane_koniec(void)
{
    int brudne, r = 0;
    dn.koniec = 1;
    obudz_watek();
    pthread_join(dn.watek, NULL);
    if (!dn.jest)
        return;
    brudne = dysk_brudne(&dn.d);
    dn.do_kiedy = k1_teraz() + KONIEC_S;
    if (brudne > 0)
        r = dysk_oproznij(&dn.d);
    k1_log(TAG, "dysk strefy: kawałki wczytane %lu, zapisane %lu, zwolnione %lu, błędy %lu; na końcu do zapisu %d%s",
           dn.d.wczytane, dn.d.zapisane, dn.d.zwolnione, dn.d.bledy, brudne, r == 0 ? "" : " — nie wszystkie zapisane");
}
