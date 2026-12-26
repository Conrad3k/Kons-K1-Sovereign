/* K1 strefa — fast graphics: the bridge between the guest's virtio-gpu and its graphics broker (0.10.9 step 6, ADR 0049
 * pkt 4, 7; plan T12, S40, S44). A session with fast graphics on gets the channel to its broker on fd 10 (nadzorca:
 * strefy.c); without it, or when the broker says the card cannot keep the zones apart, virtio-gpu stays 2D.
 *  - At the start: the broker's POSR_UMIE (the card's family, PCI id, revision, the driver's version; amdgpu: then
 *    POSR_CECHY with its family's numbers — the capset DRM for the
 *    guest's Mesa), the window (a memfd of K1_POSR_OKNO bytes, sealed against shrinking and growing) → POSR_OKNO.
 *  - The control queue is this file's thread's: the broker answers in milliseconds and a fence waits for the card, so KVM
 *    only wakes it (gpu.c). Each chain: a 2D command under mz.zamek (gpu.c), a 3D one without it (gpu_most.c: checked
 *    field by field, then the broker — gpu_kanal.c); the answer under the lock. A SUBMIT_3D goes to the broker without
 *    waiting for the one before (ADR 0099): its chain goes back with the broker's POSR_WYNIK, or, with a fence, with its
 *    POSR_PLOT_GOTOWY (virtio lets the device answer out of order). Any other command but the end of a resource waits
 *    until every stream before it was done, as if they went one by one.
 *  - A buffer the guest maps: its dma-buf from the broker (or the memfd of a guest context's shared memory) mapped here
 *    read-write — never executable (niezmiennik 1) — into its place of the host-visible region (gl.m.okno_baza —
 *    MOST_OKNO_BAZA or right above a large guest's memory — + the place the guest kernel chose); since 0.20.11 the
 *    region is one KVM slot for the machine's whole life (gpu_mapy.c, ADR 0088).
 *  - The broker ends (its crash, a hang of the card — T15): every 3D command fails, waiting fences are answered, the
 *    machine lives — the guest's Mesa fails and Firefox draws with the processor until the session opens again.
 * The broker's messages are checked field by field (k1_kom_posrednik.c) with its UID (K1_UID_POSREDNIK_STREF + zone). */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <linux/kvm.h>
#include <linux/virtio_gpu.h>

#include "filmy_lacze.h"
#include "gpu_lacze_wew.h"
#include "gpu_mapy.h"
#include "k1_log.h"
#include "k1_pomiar.h"
#include "k1_teraz.h"
#include "rysowanie.h"

#define PARTIA 64 /* chains drained per lock round (compact stack/BSS even with a 512-slot GPU queue) */

static uint8_t polecenie[MOST_POLECENIE_MAKS];
static volatile int do_resetu; /* the device was reset: the thread (the broker's owner) lets everything go */
static struct vq_lancuch lancuchy[PARTIA];
struct gpu_lacze_stan gl = { .budzik = -1 };

/* --- the queue ---------------------------------------------------------------------------------------------------- */

/* A chain answered: its reply under the lock (unless the device was reset since). */
static void oddaj(const struct vq_lancuch *l, unsigned gen, const void *odp, uint32_t dl)
{
    zamek_wez("szybka grafika: wynik");
    if (gen == gl.gen && gl.u != NULL && l->dl_zapis >= dl) {
        vq_zapisz(l, 0, odp, dl);
        vq_oddaj(&gl.u->q[0], gl.u->pamiec, l->glowa, dl);
        mmio_uzyte(gl.u, 0);
    }
    zamek_oddaj();
}

static void zapamietaj_zapis(struct czeka *cz, const struct vq_lancuch *l, uint32_t dl)
{
    uint32_t zebrane = 0;
    cz->glowa = l->glowa, cz->n_zapis = 0;
    for (int i = 0; i < l->n && zebrane < dl; i++)
        if (l->k[i].zapis && l->k[i].dl > 0) {
            uint32_t ile = l->k[i].dl > dl - zebrane ? dl - zebrane : l->k[i].dl;
            cz->zapis[cz->n_zapis].p = l->k[i].p, cz->zapis[cz->n_zapis].dl = ile;
            cz->n_zapis++, zebrane += ile;
        }
}

static void oddaj_czeka(const struct czeka *c)
{
    zamek_wez("szybka grafika: wynik");
    if (c->gen == gl.gen && gl.u != NULL) {
        uint32_t od = 0;
        for (uint8_t i = 0; i < c->n_zapis; i++)
            memcpy(c->zapis[i].p, c->odp + od, c->zapis[i].dl), od += c->zapis[i].dl;
        vq_oddaj(&gl.u->q[0], gl.u->pamiec, c->glowa, c->dl);
        mmio_uzyte(gl.u, 0);
    }
    zamek_oddaj();
}

/* A free place for a chain that waits: its number, or -1. */
static int czeka_miejsce(void)
{
    for (int i = 0; i < CZEKAJACE; i++)
        if (gl.czeka[i].jest == CZEKA_WOLNE) {
            gl.czeka_do = i >= gl.czeka_do ? i + 1 : gl.czeka_do;
            return i;
        }
    return -1;
}

static void czeka_koniec(struct czeka *c)
{
    c->jest = CZEKA_WOLNE;
    oddaj_czeka(c);
    while (gl.czeka_do > 0 && gl.czeka[gl.czeka_do - 1].jest == CZEKA_WOLNE)
        gl.czeka_do--;
}

void gpu_plot_gotowy(uint32_t g, uint32_t pierscien, uint64_t nr)
{
    for (int i = 0; i < gl.czeka_do; i++) {
        struct czeka *c = &gl.czeka[i];
        if (c->jest == CZEKA_PLOT && c->c.gosc == g && c->c.pierscien == pierscien && c->c.plot == nr)
            czeka_koniec(c);
    }
}

static void odpowiedz_blad(struct czeka *c)
{
    uint32_t typ = VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER;
    memcpy(c->odp + offsetof(struct virtio_gpu_ctrl_hdr, type), &typ, sizeof typ);
}

/* The broker did stream p: its chain goes back, or waits for the card. A reset since: the chain is not ours any more. */
void gpu_prosba_gotowa(const struct potok_prosba *p, int blad)
{
    struct czeka *c = p->czeka >= 0 ? &gl.czeka[p->czeka] : NULL;
    gl.m.bledy += blad != 0;
    if (c == NULL || c->jest != CZEKA_WYNIK || c->gen != p->gen)
        return;
    if (blad)
        odpowiedz_blad(c);
    if (c->c.z_plotem)
        c->jest = CZEKA_PLOT; /* also a refused one: the broker answers its fence after what was sent before */
    else
        czeka_koniec(c);
}

/* The broker is gone: every waiting fence is done (the guest must not wait for a card that will not answer). */
static void padl(void)
{
    if (!gl.padl_w_logu) /* once — also when a request saw it first (most_padl in gpu_most.c) */
        k1_log(TAG, "szybka grafika: pośrednik grafiki się zakończył — strefa rysuje dalej procesorem");
    gl.padl_w_logu = 1;
    most_padl(&gl.m);
    memset(&gl.potok, 0, sizeof gl.potok);
    for (int i = 0; i < CZEKAJACE; i++) {
        if (gl.czeka[i].jest == CZEKA_WYNIK) /* it was never done */
            odpowiedz_blad(&gl.czeka[i]);
        if (gl.czeka[i].jest != CZEKA_WOLNE)
            czeka_koniec(&gl.czeka[i]);
    }
}

/* The reply of chain l waits for the answer to the stream sent just now: 0, or -1 (*powod). */
static int zaczekaj(const struct vq_lancuch *l, unsigned gen, const struct most_czeka *c, const uint8_t *odp, uint32_t dl,
                    const char **powod)
{
    int i = czeka_miejsce();
    struct czeka *cz = &gl.czeka[i >= 0 ? i : 0];
    struct potok_prosba *p = &gl.potok.p[(gl.potok.od + gl.potok.n - 1) % POTOK_MAKS];
    if (i < 0 || dl > sizeof cz->odp) {
        *powod = i < 0 ? "virtio-gpu: za dużo poleceń czeka na kartę" /* more than the queue holds: impossible honestly */
                       : "virtio-gpu: za długa odpowiedź na płot";
        return -1;
    }
    cz->gen = gen, cz->c = *c, cz->dl = dl;
    zapamietaj_zapis(cz, l, dl);
    memcpy(cz->odp, odp, dl);
    cz->jest = CZEKA_WYNIK;
    p->czeka = i, p->gen = gen;
    return 0;
}

/* Whether the command needs no wait for the streams on their way: it goes to the broker behind them (another stream, a
 * resource's end; a new buffer — the answer to its question comes after theirs). */
static int bez_czekania(const struct virtio_gpu_ctrl_hdr *h)
{
    return (h->type == VIRTIO_GPU_CMD_SUBMIT_3D && most_filmy_kontekst(&gl.m, h->ctx_id) == 0) ||
           h->type == VIRTIO_GPU_CMD_RESOURCE_UNREF || h->type == VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB;
}

/* One chain: 0, or -1 when the machine must end (*powod). */
static int jeden(const struct vq_lancuch *l, unsigned gen, const char **powod)
{
    struct virtio_gpu_ctrl_hdr h;
    union gpu_odp info;
    uint8_t odp[MOST_ODP_MAKS > sizeof(union gpu_odp) ? MOST_ODP_MAKS : sizeof(union gpu_odp)];
    struct most_czeka c;
    uint32_t dl = sizeof h, wynik = VIRTIO_GPU_RESP_OK_NODATA, id = 0;
    uint64_t n = l->dl_odczyt;
    int w = 0;
    if (vq_czytaj(l, 0, &h, sizeof h) != sizeof h || n > sizeof polecenie) {
        *powod = n > sizeof polecenie ? "virtio-gpu: polecenie dłuższe niż limit" : "virtio-gpu: polecenie bez nagłówka";
        return -1;
    }
    vq_czytaj(l, sizeof h, &id, sizeof id); /* most commands of one resource have its id right after the header */
    memset(&info, 0, sizeof info);
    if (!gl.m.padl && gl.potok.n > 0 && !bez_czekania(&h) && gpu_oproznij() != 0)
        padl();
    zamek_wez("szybka grafika: 2D");
    if (gpu_jest_2d(h.type, id)) {
        w = gpu_2d(l, h.type, &wynik, &info);
        zamek_oddaj();
        if (w != 0) {
            *powod = "virtio-gpu: polecenie krótsze niż jego struktura";
            return -1;
        }
        info.hdr.type = wynik;
        dl = gpu_odp_dl(wynik);
        memcpy(odp, &info, dl);
    } else {
        zamek_oddaj();
        vq_czytaj(l, 0, polecenie, n);
        w = most_polecenie(&gl.m, polecenie, n, odp, &dl, &c, powod);
        if (w < 0)
            return -1;
    }
    memcpy(&info.hdr, odp, sizeof info.hdr); /* the fence's fields as the request's */
    info.hdr.flags = h.flags & VIRTIO_GPU_FLAG_FENCE;
    info.hdr.fence_id = h.fence_id, info.hdr.ctx_id = h.ctx_id, info.hdr.ring_idx = h.ring_idx;
    memcpy(odp, &info.hdr, sizeof info.hdr);
    if (l->dl_zapis < dl) {
        *powod = "virtio-gpu: brak miejsca na odpowiedź";
        return -1;
    }
    if (w == 1)
        return zaczekaj(l, gen, &c, odp, dl, powod);
    oddaj(l, gen, odp, dl);
    return 0;
}

static int kolejka(void)
{
    const char *powod = NULL;
    unsigned gen;
    int n = 0, w = 0;
    zamek_wez("szybka grafika: kolejka");
    gen = gl.gen;
    while (gl.u != NULL && mmio_dziala(gl.u, 0) && n < PARTIA && (w = vq_wez(&gl.u->q[0], gl.u->pamiec, &lancuchy[n], &powod)) > 0)
        n++;
    zamek_oddaj();
    if (w < 0) {
        koniec(powod);
        return -1;
    }
    for (int i = 0; i < n; i++)
        if (jeden(&lancuchy[i], gen, &powod) != 0) {
            koniec(powod);
            return -1;
        }
    return n == PARTIA ? 1 : 0;
}

static void *watek(void *arg)
{
    (void)arg;
    while (!gl.koniec) {
        struct pollfd p[2] = { { gl.budzik, POLLIN, 0 }, { FD_POSREDNIK, POLLIN, 0 } };
        uint64_t v;
        if (poll(p, gl.m.padl ? 1 : 2, gl.potok.n > 0 ? 1000 : -1) < 0)
            continue;
        if ((p[0].revents & POLLIN) && read(gl.budzik, &v, sizeof v) < 0)
            mz.nieznane++;
        if (!gl.m.padl && (p[1].revents & (POLLIN | POLLHUP | POLLERR))) {
            struct k1_komunikat k;
            int fd, r;
            while ((r = gpu_odbierz(&k, &fd, 0)) != 0) {
                if (fd >= 0)
                    close(fd);
                if (r < 0) {
                    padl();
                    break;
                }
                gl.odrzucone += r == 1; /* nothing was asked: an answer out of turn */
            }
        }
        if (gl.potok.n > 0 && (double)(k1_pomiar_teraz_us() - gl.potok.p[gl.potok.od].t0) > CZEKAJ_S * 1e6)
            padl(); /* the oldest stream has no answer for CZEKAJ_S: the broker does not work any more */
        if (gl.m.padl)
            padl(); /* (once more: fences that came to wait after the end) */
        if (do_resetu) {
            do_resetu = 0;
            most_reset(&gl.m);
        }
        while (!gl.koniec && kolejka() > 0)
            ;
        if (gl.m.padl && gl.potok.n > 0) /* gone while the queue was being done: nobody will answer these */
            padl();
    }
    return NULL;
}

/* --- for gpu.c and main.c ----------------------------------------------------------------------------------------- */

int gpu_lacze_jest(void) { return gl.jest; }
uint32_t gpu_lacze_filmy(void) { return gl.jest ? __atomic_load_n(&gl.filmy, __ATOMIC_RELAXED) : 0; }
uint32_t gpu_lacze_capsety(void) { return gl.jest ? most_capsety(&gl.m) : 0; }

enum k1_droga_filmow gpu_lacze_droga_filmow(void)
{
    if (!gl.jest)
        return K1_DROGA_PROCESOR;
    if (most_capsety(&gl.m) == 2) /* K1's film decoder answered for this card */
        return K1_DROGA_DEKODER;
    return gl.rodzina->filmy == K1_DROGA_MOST ? K1_DROGA_MOST : K1_DROGA_PROCESOR;
}

int gpu_lacze_zasob(uint32_t id) { return gl.jest && most_zasob_jest(&gl.m, id); }

/* 0.25.1 (rysowanie.c, sterowanie.c): what the VMM knows of the card — the guest's contexts are this file's thread's,
 * so read with __atomic (gpu_most.c writes them so). 0: the session's fast graphics is off (no fd 10). */
int gpu_lacze_karta(struct rysowanie_karta *k)
{
    k->most = gl.jest;
    k->padl = gl.jest && __atomic_load_n(&gl.m.padl, __ATOMIC_RELAXED);
    k->zywe = gl.jest ? __atomic_load_n(&gl.m.zywe, __ATOMIC_RELAXED) : 0;
    k->utworzone = gl.jest ? __atomic_load_n(&gl.m.utworzone, __ATOMIC_RELAXED) : 0;
    k->zgloszenia = gl.jest ? __atomic_load_n(&gl.zgloszenia, __ATOMIC_RELAXED) : 0;
    return gl.wlaczona;
}

int gpu_lacze_budzik(void)
{
    return gl.jest ? gl.budzik : -1;
}

void gpu_lacze_obudz(struct mmio_urz *u)
{
    uint64_t jeden = 1;
    gl.u = u;
    if (write(gl.budzik, &jeden, sizeof jeden) < 0)
        mz.nieznane++;
}

/* The device's reset (under mz.zamek): chains taken before are not answered; the contexts and resources go — by the
 * thread, which owns the broker (the next notification wakes it). */
void gpu_lacze_reset(struct mmio_urz *u)
{
    if (!gl.jest)
        return;
    gl.u = u;
    gl.gen++;
    for (int i = 0; i < CZEKAJACE; i++)
        gl.czeka[i].jest = 0;
    do_resetu = 1;
    gpu_lacze_obudz(u);
}

uint64_t gpu_lacze_cechy(const struct mmio_urz *u)
{
    (void)u;
    return gl.jest ? (1ull << VIRTIO_GPU_F_VIRGL) | (1ull << VIRTIO_GPU_F_RESOURCE_BLOB) |
                         (1ull << VIRTIO_GPU_F_CONTEXT_INIT)
                   : 0;
}

int gpu_lacze_okno(const struct mmio_urz *u, uint32_t id, uint64_t *baza, uint64_t *dl)
{
    (void)u;
    if (!gl.jest || id != VIRTIO_GPU_SHM_ID_HOST_VISIBLE)
        return -1;
    *baza = gl.m.okno_baza, *dl = MOST_OKNO_DL;
    return 0;
}

/* The broker's second word when the card's family has numbers of its own for the capset (POSR_CECHY — amdgpu: the upper
 * 32 bits of its 32-bit addresses); 0, or -1: it did not come. */
static int cechy_karty(struct most_karta *karta)
{
    struct k1_komunikat k;
    int fd = -1, r = 0;
    double do_kiedy = k1_teraz() + CZEKAJ_S;
    while (r == 0 && k1_teraz() < do_kiedy)
        r = gpu_odbierz(&k, &fd, 200);
    if (fd >= 0)
        close(fd);
    if (r <= 0 || k.typ != K1_KOM_POSR_CECHY || (int)k.obiekt != karta->rodzina)
        return -1;
    memcpy(karta->cechy, (int32_t[]){ k.a, k.b, k.c, k.d, k.e }, sizeof karta->cechy);
    return 0;
}

/* The broker's first word: whether the card can (and its family); then the window. 0 with or without fast graphics; -1 only when a
 * memfd cannot be made (the machine would not start anyway). */
int gpu_lacze_start(void)
{
    struct k1_komunikat k;
    int fd = -1, r = 0, okno;
    double do_kiedy = k1_teraz() + CZEKAJ_S;
    struct k1_filmy_zbior filmy;
    struct stat st;
    struct most_karta karta = { 0 };
    const struct k1_rodzina_kart *rodzina;
    if (fstat(FD_POSREDNIK, &st) != 0 || !S_ISSOCK(st.st_mode))
        return 0; /* the session draws with the processor (main.c calls this before it opens a descriptor itself) */
    gl.wlaczona = 1;
    gl.uid = (uid_t)(K1_UID_POSREDNIK_STREF + mz.opis->nr);
    while (r == 0 && k1_teraz() < do_kiedy)
        r = gpu_odbierz(&k, &fd, 200);
    if (fd >= 0)
        close(fd);
    if (r <= 0 || k.typ != K1_KOM_POSR_UMIE || k.a != K1_POSR_KARTA_UMIE) {
        k1_log(TAG, "szybka grafika: pośrednik grafiki %s — strefa rysuje procesorem",
               r <= 0 ? "nie odpowiedział" : "mówi, że karta nie oddziela stref");
        return 0;
    }
    karta = (struct most_karta){ .rodzina = k.b, .pci = (uint32_t)k.c, .rewizja = (uint32_t)k.d, .wersja = (uint32_t)k.e };
    rodzina = k1_rodzina_kart(karta.rodzina);
    if (rodzina->cechy > 0 && cechy_karty(&karta) != 0) {
        k1_log(TAG, "szybka grafika: pośrednik grafiki nie podał cech karty %s — strefa rysuje procesorem", rodzina->producent);
        return 0;
    }
    gl.l = gpu_kanal_lacze;
    gl.okno = MAP_FAILED;
    okno = gpu_memfd(K1_POSR_OKNO);
    if (okno >= 0)
        gl.okno = mmap(NULL, K1_POSR_OKNO, PROT_READ | PROT_WRITE, MAP_SHARED, okno, 0);
    gl.budzik = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (gl.okno == MAP_FAILED || gl.budzik < 0 ||
        gpu_wynik(k1_komunikat_nowy(K1_KOM_POSR_OKNO, 0, 0, 0, 0, 0, 0), okno) != 0) {
        k1_log(TAG, "szybka grafika: okno mostu nieudane — strefa rysuje procesorem");
        if (okno >= 0)
            close(okno);
        return gl.budzik < 0 ? -1 : 0;
    }
    close(okno);
    most_start(&gl.m, &gl.l, &karta);
    gl.m.okno_baza = most_okno_baza(strefa_koniec_pamieci()); /* 0.11.3: above a large guest's memory */
    if (gpu_okno_rezerwuj(gl.m.okno_baza, MOST_OKNO_DL) != 0) { /* 0.20.11 (ADR 0088, O1); in KVM: kvm.c */
        k1_log(TAG, "szybka grafika: rezerwa okna buforów karty nieudana (%s) — strefa rysuje procesorem", strerror(errno));
        return 0;
    }
    if (filmy_lacze_start(&filmy) == 0) /* 0.13.2 step 3 (ADR 0063): the film context, when the card decodes */
        most_filmy(&gl.m, &filmy);
    if (pthread_create(&gl.watek, NULL, watek, NULL) != 0)
        return -1;
    gl.rodzina = rodzina;
    gl.jest = 1;
    k1_log(TAG, "szybka grafika: most do karty %s 0x%04x (rewizja %d) — virtio-gpu z kontekstami DRM",
           rodzina->producent, karta.pci, (int)karta.rewizja);
    return 0;
}

void gpu_lacze_koniec(void)
{
    if (!gl.jest)
        return;
    gl.koniec = 1;
    gpu_lacze_obudz(gl.u);
    pthread_join(gl.watek, NULL);
    k1_log(TAG, "szybka grafika: polecenia 3D %lu (błędy %lu), płoty %lu, mapowania %lu, odrzucone komunikaty %lu, "
           "czekania na miejsce w kanale %lu, strumienie próśb %lu (naraz do %lu)%s", gl.m.polecenia, gl.m.bledy, gl.plotki,
           gpu_mapowania, gl.odrzucone, gl.pelny, gl.prosby, gl.naraz, gl.m.padl ? ", pośrednik zakończony" : "");
    filmy_lacze_podsumowanie();
}
