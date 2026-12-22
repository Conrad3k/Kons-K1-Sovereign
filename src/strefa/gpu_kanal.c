/* K1 strefa — fast graphics: the channel to the zone's graphics broker (split from gpu_lacze.c with ADR 0099): its messages
 * checked field by field (k1_kom_posrednik.c) with its UID, and what the bridge (gpu_most.c) needs from it.
 *  - The streams of SUBMIT_3D go one after another without waiting (gpu_potok.h): the guest's next ones are already in
 *    the window while the broker does the first; the answers come in order and each finds its chain.
 *  - Everything else is a question and its answer: the broker works in the order of the messages, so the answer comes
 *    after those of all the streams sent before (they are taken care of on the way). */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "gpu_lacze_wew.h"
#include "gpu_mapy.h"
#include "filmy_lacze.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_pomiar.h"
#include "k1_teraz.h"
#include "okno.h"
#include "pomiar.h"

/* The answer to the oldest stream on its way (they come in the order of sending): its counters, its chain. */
static int prosba_gotowa(const struct k1_komunikat *k)
{
    struct potok_prosba p;
    if (!potok_zdejmij(&gl.potok, &p) || p.gosc != k->obiekt)
        return -1; /* an answer to nothing we asked: a broker that lost its order is as good as gone */
    if (k->d > 0)
        __atomic_fetch_add(&gl.zgloszenia, (uint32_t)k->d, __ATOMIC_RELAXED);
    if (k->e > 0)
        __atomic_fetch_add(&gl.filmy, (uint32_t)k->e, __ATOMIC_RELAXED);
    pomiar_most(k1_pomiar_teraz_us() - p.t0); /* 0.10.11 step 1: there and back (plan P6) */
    gpu_prosba_gotowa(&p, k->b != 0);
    return 2;
}

int gpu_odbierz(struct k1_komunikat *k, int *fd, int ms)
{
    struct pollfd p = { FD_POSREDNIK, POLLIN, 0 };
    enum k1_odbior_wynik w;
    *fd = -1;
    w = k1_odbierz_komunikat(FD_POSREDNIK, gl.uid, K1_KIER_OD_POSREDNIKA, k, fd);
    if (w == K1_ODB_PUSTO && ms != 0 && poll(&p, 1, ms) > 0)
        w = k1_odbierz_komunikat(FD_POSREDNIK, gl.uid, K1_KIER_OD_POSREDNIKA, k, fd);
    if (w == K1_ODB_KONIEC)
        return -1;
    if (w != K1_ODB_JEST) {
        gl.odrzucone += w != K1_ODB_PUSTO;
        return 0;
    }
    if (k->typ == K1_KOM_POSR_PLOT_GOTOWY) {
        gpu_plot_gotowy((uint32_t)k->c, k->obiekt, k1_kom_u64(k->a, k->b));
        return 2;
    }
    if (k->typ == K1_KOM_POSR_WYNIK && k->a == K1_KOM_POSR_PROSBY)
        return prosba_gotowa(k);
    if (k->typ == K1_KOM_POSR_WYNIK && k->a == K1_KOM_POSR_ZWOLNIJ)
        return 2; /* nobody waits for it (l_zwolnij) */
    return 1;
}

/* Sends k (with fd) to the broker (0.16.5, the GPU report K1): a full socket is not the broker's end — the VMM waits for
 * room and reads the broker meanwhile (a fence done is answered at once; the broker may wait for us to read before it
 * reads again). 0, or -1: the broker is gone, or took nothing for CZEKAJ_S. */
static int do_posrednika(const struct k1_komunikat *k, int fd)
{
    double do_kiedy = 0;
    while (k1_kanal_wyslij(FD_POSREDNIK, k, sizeof *k, fd) != 0) {
        struct pollfd p = { FD_POSREDNIK, POLLOUT | POLLIN, 0 };
        struct k1_komunikat o;
        int f = -1;
        if (errno != EAGAIN && errno != EWOULDBLOCK && errno != ENOBUFS)
            return -1;
        if (do_kiedy == 0)
            do_kiedy = k1_teraz() + CZEKAJ_S, gl.pelny++;
        else if (k1_teraz() > do_kiedy)
            return -1;
        if (poll(&p, 1, 100) > 0 && (p.revents & (POLLIN | POLLHUP | POLLERR)) && gpu_odbierz(&o, &f, 0) < 0)
            return -1;
        if (f >= 0) /* nothing else is awaited before this message went (pytaj sends first) */
            close(f);
    }
    return 0;
}

/* Sends k (with fd) and waits for the answer of type `typ` (POSR_WYNIK of this request, or POSR_DMABUF): its b, the
 * descriptor in *fd; MOST_PADL when the broker is gone or silent. */
static int pytaj(struct k1_komunikat k, int fd_wyslij, int typ, struct k1_komunikat *odp, int *fd)
{
    double do_kiedy = k1_teraz() + CZEKAJ_S;
    if (gl.m.padl || do_posrednika(&k, fd_wyslij) != 0)
        return MOST_PADL;
    while (k1_teraz() < do_kiedy) {
        int r = gpu_odbierz(odp, fd, 100);
        if (r < 0)
            return MOST_PADL;
        if (r != 1)
            continue;
        if (odp->typ == typ && (typ != K1_KOM_POSR_WYNIK || odp->a == k.typ))
            return typ == K1_KOM_POSR_WYNIK ? odp->b : 0;
        if (odp->typ == K1_KOM_POSR_WYNIK && odp->a == k.typ) /* POSR_BUFOR refused */
            return odp->b != 0 ? odp->b : K1_POSR_BLAD_KARTA;
        if (*fd >= 0)
            close(*fd), *fd = -1;
    }
    return MOST_PADL;
}

int gpu_wynik(struct k1_komunikat k, int fd)
{
    struct k1_komunikat o;
    int f = -1, r = pytaj(k, fd, K1_KOM_POSR_WYNIK, &o, &f);
    if (f >= 0)
        close(f);
    return r;
}

/* The oldest streams on their way answered until `gotowe` says so: 0, or MOST_PADL — the broker is gone, or said nothing
 * for CZEKAJ_S. */
static int czekaj_na_potok(int (*gotowe)(uint32_t dl), uint32_t dl)
{
    double do_kiedy = k1_teraz() + CZEKAJ_S;
    while (!gotowe(dl)) {
        struct k1_komunikat k;
        int fd = -1, r = gpu_odbierz(&k, &fd, 100);
        if (fd >= 0)
            close(fd);
        if (r < 0 || (r == 0 && k1_teraz() > do_kiedy))
            return MOST_PADL;
        if (r == 2)
            do_kiedy = k1_teraz() + CZEKAJ_S;
        gl.odrzucone += r == 1; /* nothing else was asked: an answer out of turn */
    }
    return 0;
}

static int potok_pusty(uint32_t dl)
{
    (void)dl;
    return gl.potok.n == 0;
}

static int potok_ma_miejsce(uint32_t dl)
{
    return potok_miejsce(&gl.potok, dl, K1_POSR_OKNO) >= 0;
}

int gpu_oproznij(void)
{
    return gl.m.padl ? MOST_PADL : czekaj_na_potok(potok_pusty, 0);
}

/* The stream into its place in the window and to the broker; its answer comes to gpu_prosba_gotowa (the chain that waits
 * for it: gpu_lacze.c, right after this returns). */
static int l_prosby(void *ja, uint32_t g, const uint8_t *strumien, uint32_t dl, const struct most_czeka *plot)
{
    struct k1_komunikat k;
    struct potok_prosba *p;
    uint32_t od;
    (void)ja;
    if (czekaj_na_potok(potok_ma_miejsce, dl) != 0)
        return MOST_PADL;
    od = (uint32_t)potok_miejsce(&gl.potok, dl, K1_POSR_OKNO);
    memcpy(gl.okno + od, strumien, dl);
    k = k1_komunikat_nowy(K1_KOM_POSR_PROSBY, g, (int32_t)dl, plot != NULL ? (int32_t)(1u + plot->pierscien) : 0,
                          plot != NULL ? k1_kom_niskie(plot->plot) : 0, plot != NULL ? k1_kom_wysokie(plot->plot) : 0,
                          (int32_t)od);
    p = potok_dodaj(&gl.potok, od, dl); /* before it is sent: with a full socket the older ones are answered meanwhile */
    p->gosc = g, p->t0 = k1_pomiar_teraz_us();
    gl.plotki += plot != NULL;
    gl.prosby++;
    gl.naraz = gl.potok.n > gl.naraz ? gl.potok.n : gl.naraz;
    return do_posrednika(&k, -1) == 0 ? 0 : MOST_PADL;
}

/* (the broker maps it: a shrunk one would end it) */
int gpu_memfd(uint64_t rozmiar)
{
    int fd = k1_memfd_nowy("strefa-most");
    if (fd >= 0 && (ftruncate(fd, (off_t)rozmiar) != 0 || fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW) != 0))
        close(fd), fd = -1;
    return fd;
}

static int l_wspolna(void *ja, uint32_t g, uint64_t rozmiar, int *fd)
{
    int r;
    (void)ja;
    *fd = gpu_memfd(rozmiar);
    if (*fd < 0)
        return K1_POSR_BLAD_PAMIEC;
    r = gpu_wynik(k1_komunikat_nowy(K1_KOM_POSR_WSPOLNA, g, (int32_t)rozmiar, 0, 0, 0, 0), *fd);
    if (r != 0)
        close(*fd), *fd = -1;
    return r;
}

static int l_blob(void *ja, uint32_t g, uint32_t res, uint64_t blob, uint64_t rozmiar)
{
    (void)ja;
    return gpu_wynik(k1_komunikat_nowy(K1_KOM_POSR_BLOB, res, (int32_t)blob, k1_kom_niskie(rozmiar),
                                       k1_kom_wysokie(rozmiar), (int32_t)g, 0),
                     -1);
}

static int l_bufor(void *ja, uint32_t res, int *fd, uint32_t *mapa)
{
    struct k1_komunikat o;
    int r = pytaj(k1_komunikat_nowy(K1_KOM_POSR_BUFOR, res, 0, 0, 0, 0, 0), -1, K1_KOM_POSR_DMABUF, &o, fd);
    (void)ja;
    if (r == 0 && (o.obiekt != res || *fd < 0)) {
        if (*fd >= 0)
            close(*fd), *fd = -1;
        return K1_POSR_BLAD_KARTA;
    }
    if (r == 0) {
        *mapa = (uint32_t)o.a; /* K1_POSR_MAPA_* = VIRTIO_GPU_MAP_CACHE_* (checked: 1..3) */
        pomiar_mapa(*mapa);    /* 0.10.11 step 1, plan P3: how the guest maps the card's buffers */
    }
    return r;
}

/* Sent, not waited for: the broker does everything in the order of sending, so the number may be given to a new buffer
 * at once, and a refusal would change nothing here. A broker that is gone is seen by the next question. */
static void l_zwolnij(void *ja, uint32_t res)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_POSR_ZWOLNIJ, res, 0, 0, 0, 0, 0);
    (void)ja;
    if (!gl.m.padl)
        (void)do_posrednika(&k, -1);
}

static void l_gosc_koniec(void *ja, uint32_t g)
{
    (void)ja;
    (void)gpu_wynik(k1_komunikat_nowy(K1_KOM_POSR_GOSC_KONIEC, g, 0, 0, 0, 0, 0), -1);
}

static void l_zamknij(void *ja, int fd)
{
    (void)ja;
    close(fd);
}

const struct most_lacze gpu_kanal_lacze = { NULL, l_prosby, l_wspolna, l_blob, l_bufor, l_zwolnij, l_gosc_koniec,
                                            l_zamknij, gpu_mapuj, gpu_odmapuj, gpu_wyswietlacz, gpu_wyswietlacz_koniec,
                                            gpu_filmy_wspolna, gpu_filmy, gpu_filmy_koniec };
