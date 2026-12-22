/* K1 strefa — the inside of the bridge of fast graphics: what gpu_lacze.c (the control queue and its thread) and
 * gpu_kanal.c (the channel to the graphics broker) share. All of it is the thread's, but what gpu_lacze.c says is read
 * by others or changed by the device's reset (under mz.zamek). */
#ifndef K1_STREFA_GPU_LACZE_WEW_H
#define K1_STREFA_GPU_LACZE_WEW_H

#include <pthread.h>

#include "gpu_most.h"
#include "gpu_potok.h"
#include "strefa.h"

#define CZEKAJ_S 10.0 /* one answer of the broker, at most (then: it is gone) */
#define CZEKAJACE VQ_GPU_MAKS

/* A chain whose 24-byte reply waits: for the broker's answer to its stream (CZEKA_WYNIK), then, when it has a fence, for
 * the card (CZEKA_PLOT). */
enum { CZEKA_WOLNE = 0, CZEKA_WYNIK, CZEKA_PLOT };
struct czeka {
    int jest; /* CZEKA_* */
    unsigned gen;
    uint16_t glowa;
    uint8_t n_zapis;
    struct {
        uint8_t *p;
        uint32_t dl;
    } zapis[sizeof(struct virtio_gpu_ctrl_hdr)];
    struct most_czeka c;
    uint32_t dl;
    uint8_t odp[sizeof(struct virtio_gpu_ctrl_hdr)];
};

struct gpu_lacze_stan {
    int jest;              /* the broker said UMIE: the device offers 3D */
    int amd;               /* 0.24.0 (#68): the card is AMD's (its video engines decode films in the zone) */
    int budzik;            /* eventfd: the queue was notified, or the end */
    int padl_w_logu;       /* the broker's end is in the log */
    int wlaczona;          /* 0.25.1: the session's fast graphics is on (fd 10 is the broker's channel) */
    pthread_t watek;
    volatile int koniec;
    unsigned gen;          /* resets of the device */
    struct mmio_urz *u;
    uid_t uid;             /* the broker's */
    struct most m;
    struct most_lacze l;
    uint8_t *okno;         /* K1_POSR_OKNO bytes shared with the broker: the streams on their way (potok) */
    struct potok potok;
    struct czeka czeka[CZEKAJACE];
    int czeka_do;          /* the taken places of czeka are below it */
    unsigned long plotki, odrzucone, pelny; /* pelny: the broker's socket was full (do_posrednika waited) */
    unsigned long prosby, naraz;            /* streams sent, the most on their way at once */
    uint32_t zgloszenia;                    /* draw submissions (not video) reported by POSR_WYNIK.d */
    uint32_t filmy;                         /* 0.25.5: video submissions (VCN) reported by POSR_WYNIK.e */
};
extern struct gpu_lacze_stan gl;

/* gpu_kanal.c */
/* One message from the broker within the time left: 1 (*k, *fd), 0 (none yet), 2 (done here: a fence, the answer to a
 * stream on its way), -1 (gone). */
int gpu_odbierz(struct k1_komunikat *k, int *fd, int ms);
/* Sends k (with fd) and waits for its POSR_WYNIK: its b, or MOST_PADL. */
int gpu_wynik(struct k1_komunikat k, int fd);
/* Waits until every stream on its way is answered: 0, or MOST_PADL. */
int gpu_oproznij(void);
int gpu_memfd(uint64_t rozmiar); /* a memfd sealed against shrinking and growing, or -1 */
extern const struct most_lacze gpu_kanal_lacze;

/* gpu_lacze.c, for gpu_kanal.c */
void gpu_plot_gotowy(uint32_t g, uint32_t pierscien, uint64_t nr);
void gpu_prosba_gotowa(const struct potok_prosba *p, int blad); /* the broker's answer to a stream */

#endif
