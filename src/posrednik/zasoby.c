/* K1 posrednik — what a zone holds on the card, the same for every family (0.31.5: out of main.c): the shared memory of
 * each guest context, the buffers shared with the VMM and released, the end of a guest context. */
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <drm/drm.h>

#include "posrednik.h"

struct k1_posr_obiekty obiekty;
volatile uint8_t *wspolna[K1_POSR_GOSCIE + 1];
uint32_t wspolna_rozmiar[K1_POSR_GOSCIE + 1];

/* A memfd of exactly `rozmiar` bytes that cannot shrink or grow (shrunk under us it would end us with SIGBUS). */
volatile uint8_t *posr_mapuj(int fd, uint32_t rozmiar)
{
    struct stat st;
    int pieczecie = fcntl(fd, F_GET_SEALS);
    void *m;
    if (fd < 0 || fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || (uint64_t)st.st_size != rozmiar || pieczecie < 0 ||
        (pieczecie & (F_SEAL_SHRINK | F_SEAL_GROW)) != (F_SEAL_SHRINK | F_SEAL_GROW))
        return NULL;
    m = mmap(NULL, rozmiar, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    return m == MAP_FAILED ? NULL : m;
}

/* The family's header of the shared memory: zeros (the last request, the counters), then where the replies start. */
int posr_wspolna(uint32_t g, int fd, uint32_t rozmiar)
{
    if (wspolna[g] != NULL || (wspolna[g] = posr_mapuj(fd, rozmiar)) == NULL)
        return K1_POSR_BLAD_OKNO;
    wspolna_rozmiar[g] = rozmiar;
    for (uint32_t i = 0; i < rodzina->naglowek; i++)
        wspolna[g][i] = 0;
    posr_zapisz32(wspolna[g] + K1_POSR_WSPOLNA_ODP, rodzina->naglowek);
    return 0;
}

/* POSR_GOSC_KONIEC: a process of the zone closed the card — what its guest context made goes: the family's part (its
 * contexts), its buffers without a resource number, its fences, its shared memory. Its resources stay: they are the
 * zone's until POSR_ZWOLNIJ. */
void posr_gosc_koniec(uint32_t g)
{
    uint32_t u;
    uint8_t gdzie = 0;
    rodzina->gosc_koniec(g);
    while ((u = k1_posr_ob_usun_czekajacy(&obiekty, g, &gdzie)) != 0) {
        struct drm_gem_close z = { .handle = u };
        posr_ioctl(gdzie, DRM_IOCTL_GEM_CLOSE, &z);
    }
    plot_gosc_koniec(g);
    if (wspolna[g] != NULL)
        munmap((void *)wspolna[g], wspolna_rozmiar[g]);
    wspolna[g] = NULL, wspolna_rozmiar[g] = 0;
}

/* POSR_BUFOR: the buffer as a dma-buf for the VMM (read-write, never executable: the VMM maps it so). */
int posr_bufor(uint32_t res)
{
    struct k1_posr_obiekt *o = k1_posr_ob(&obiekty, res);
    struct drm_prime_handle p = { .fd = -1 };
    int err;
    if (o == NULL)
        return K1_POSR_BLAD_ZASOB;
    p.handle = o->uchwyt, p.flags = DRM_CLOEXEC | DRM_RDWR;
    err = posr_ioctl(o->gdzie, DRM_IOCTL_PRIME_HANDLE_TO_FD, &p);
    if (err != 0 || p.fd < 0)
        return K1_POSR_BLAD_KARTA;
    wyslij(k1_komunikat_nowy(K1_KOM_POSR_DMABUF, res, o->mapa, k1_kom_niskie(o->rozmiar), k1_kom_wysokie(o->rozmiar), 0,
                             0),
           p.fd);
    close(p.fd);
    return 0;
}

int posr_zwolnij(uint32_t res)
{
    struct k1_posr_obiekt *o = k1_posr_ob(&obiekty, res);
    struct drm_gem_close z = { 0 };
    uint8_t gdzie;
    if (o == NULL)
        return K1_POSR_BLAD_ZASOB;
    gdzie = o->gdzie;
    if (rodzina->zwolnij != NULL)
        rodzina->zwolnij(res);
    z.handle = k1_posr_ob_usun(&obiekty, res);
    posr_ioctl(gdzie, DRM_IOCTL_GEM_CLOSE, &z);
    return 0;
}
