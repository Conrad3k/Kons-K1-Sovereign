/* K1 posrednik — the graphics broker's parts. The same for every card: main.c (the channel), zasoby.c (the shared memory
 * and the buffers), prosby.c (the stream of requests), karta.c (the card's files and which family it is), rodziny.c (the table of
 * the families here), plot.c (the fences — when the card finished a batch, hangs), wysylka.c, praca.c. A family of cards
 * — its own file by its driver's name (i915.c; amdgpu.c + amdgpu_cs.c): struct rodzina below. testowy.c: a card that is
 * not there, for the tests. 0.10.9 step 5, ADR 0049 pkt 7, ADR 0126; the formats: src/wspolne/k1_posrednik.h and
 * k1_posr_<driver>.h; documentation: docs/komponenty/posrednik.md. */
#ifndef K1_POSREDNIK_USLUGA_H
#define K1_POSREDNIK_USLUGA_H

#include <poll.h>
#include <stdint.h>

#include "k1_komunikat.h"
#include "k1_posrednik.h"

#define TAG "K1-POSREDNIK"
#define FD_KLIENT 3 /* the channel to the client (a zone's VMM, nadzorca's question, the test program) */
#define FD_KARTA 4  /* the render node of the card from nadzorca, or /dev/null (no card, the test engine) */
/* fd 4 + n — the same card's render node opened once more for guest context n (1..K1_POSR_GOSCIE), for a family that gives
 * each its own address space of the card (NA_GOSCIA: k1_rodziny_kart.h). */
#define FD_KARTA_GOSCIA(g) (FD_KARTA + (int)(g))

/* What does the work: the card (karta.c) or, in the test image on request of the test program, nothing (testowy.c); a host
 * test has its own (test_rodziny_kart). ioctl(): the DRM ioctl `nr` with argument `arg` on the card's file `fd` — 0 or the
 * kernel's errno (> 0). Every argument it gets was checked and holds only pointers into the broker's own memory. */
struct silnik {
    const char *nazwa;
    int (*ioctl)(int fd, unsigned long nr, void *arg);
};
extern const struct silnik silnik_karty;   /* karta.c */
extern const struct silnik silnik_testowy; /* testowy.c */
extern const struct silnik *silnik;        /* main.c */
/* The ioctl on file `plik` of the card: 0 — the common one (fd 4), g — guest context g's own (karta.c). */
int posr_ioctl(uint32_t plik, unsigned long nr, void *arg);

/* What the card can do: stan K1_POSR_KARTA_BRAK / NIE (powod: K1_POSR_NIE_*) / UMIE (pci, rewizja; wersja: the driver's,
 * major << 16 | minor << 8 | patch; cechy: the family's numbers for the zone's capset — POSR_CECHY). */
struct posr_karta {
    int stan, powod, pci, rewizja, wersja;
    int32_t cechy[K1_POSR_CECHY_MAKS];
};
/* karta.c: asks the card (strefa > 0: a zone's broker — with every file its family needs) and sets `rodzina`. */
struct posr_karta posr_karta(int strefa);

/* A family of cards — everything the common part asks of it. A new one: its row in K1_RODZINY_KART (k1_rodziny_kart.h),
 * its requests' format and checks in src/wspolne/k1_posr_<driver>.[ch], this structure in <driver>.c. The contract below
 * is a host test (test_rodziny_kart): every family passes it, none is ever special-cased in the common part.
 *  - naglowek: the bytes of its shared memory before the replies (i915_shmem 16, amdvgpu_shmem 88); its first two words
 *    are the same everywhere (K1_POSR_WSPOLNA_*);
 *  - karta: can this card keep the zones apart (k->wersja is set): 0 with k->pci, k->rewizja, k->cechy, or K1_POSR_NIE_*;
 *  - sprawdz: the check of one request (pure, src/wspolne);
 *  - wykonaj: one checked request — 0 (its reply, if it has one, written) or K1_POSR_BLAD_* (nothing of it was done);
 *  - odmowa: a refusal in posr_odp (the reply's fixed part): its length;
 *  - gosc_koniec: what guest context g made on the card goes (its contexts, its handles in its file);
 *  - zwolnij: resource res is about to go — what the family keeps of it besides its handle (NULL: nothing);
 *  - winny: did context ctx of guest context g hang the card; zawieszony: tell guest context g its context is lost. */
struct rodzina {
    int nr; /* K1_POSR_RODZINA_* */
    uint32_t naglowek;
    int (*karta)(struct posr_karta *k);
    int (*sprawdz)(const uint8_t *p, size_t n, uint32_t odp_miejsce, struct k1_posr_prosba_ok *ok);
    int (*wykonaj)(const struct k1_posr_prosba_ok *ok, const uint8_t *p);
    uint32_t (*odmowa)(uint32_t cmd);
    void (*gosc_koniec)(uint32_t g);
    void (*zwolnij)(uint32_t res);
    int (*winny)(uint32_t g, uint32_t ctx);
    void (*zawieszony)(uint32_t g, uint32_t ctx);
};
#define K1_X_RODZINA_MOST(n) extern const struct rodzina rodzina_##n;
#define K1_X_RODZINA_BEZ(n)
#define K1_X_RODZINA(n, nr, sterownik, producent, pci, most, ...) K1_X_RODZINA_##most(n)
K1_RODZINY_KART(K1_X_RODZINA)
extern const struct rodzina *const posr_rodziny[K1_POSR_RODZINA_MAKS + 1]; /* rodziny.c; NULL: no bridge */
extern const struct rodzina *rodzina;                                      /* the card's (karta.c) */

/* wysylka.c (0.16.5): what goes to the client — what its full socket does not take waits in order (never dropped). */
void wyslij(struct k1_komunikat k, int fd); /* fd: copied when it has to wait (the caller keeps its own) */
void wysylka_pchnij(int czekaj);            /* send what waits; czekaj: until all of it went */
int wysylka_czeka(void);                    /* something waits for room (main.c polls POLLOUT) */
extern unsigned long wysylka_czekala, wysylka_najwiecej; /* for the log at the end */
extern unsigned long plot_pelno;                         /* plot.c: waits for room among the fences */

/* praca.c (0.24.4, #45, #68): the zone's submissions counted by the card's engine, in the log every 10 s while there are
 * any and the total at the end — does the card draw and decode films. The family says which engine (praca_dodaj);
 * praca_koniec: the total. */
enum posr_praca { POSR_PRACA_GRAFIKA, POSR_PRACA_OBLICZENIA, POSR_PRACA_KOPIOWANIE, POSR_PRACA_FILMY, POSR_PRACA_RODZAJE };
void praca_dodaj(enum posr_praca r);
void praca_koniec(void);

/* zasoby.c: what the zone holds on the card */
extern struct k1_posr_obiekty obiekty;
/* The shared memory of each guest context's bridge (step 6: one per process of the zone with the card open); [0] unused,
 * NULL: not yet. */
extern volatile uint8_t *wspolna[K1_POSR_GOSCIE + 1];
extern uint32_t wspolna_rozmiar[K1_POSR_GOSCIE + 1];
volatile uint8_t *posr_mapuj(int fd, uint32_t rozmiar);         /* a sealed memfd of exactly that size, or NULL */
int posr_wspolna(uint32_t g, int fd, uint32_t rozmiar);         /* these: 0 or K1_POSR_BLAD_* */
int posr_bufor(uint32_t res);                                   /* 0: POSR_DMABUF went to the client */
int posr_zwolnij(uint32_t res);
void posr_gosc_koniec(uint32_t g);
/* main.c */
extern int zawieszona;            /* a context of ours hung the card: the broker ends (K1_POSR_KONIEC_ZAWIESZENIE) */

/* prosby.c: the stream of `dl` bytes in the window `okno` of guest context `gosc` — copied, then checked and done
 * request by request. Returns 0 or the K1_POSR_BLAD_* of the first request that failed; *zrobione: how many were done. */
int posr_prosby(const volatile uint8_t *okno, uint32_t dl, uint32_t gosc, int32_t *zrobione);
extern uint32_t posr_biezacy;     /* the guest context of the stream being done */
extern uint32_t posr_odrzucona;   /* the request (cmd) of the last stream's first refusal (prosby.c; for the log) */
extern uint32_t posr_zgloszenia;  /* draw submissions (not video) executed in the last posr_prosby() stream */
extern uint32_t posr_filmy;       /* 0.25.5: video submissions (VCN) executed in that stream */
extern uint8_t posr_odp[];        /* the reply being built (its length: ok->odp) */
void posr_odpowiedz(const struct k1_posr_prosba_ok *ok); /* posr_odp → the shared memory at the reply's place */
void posr_zapisz32(volatile uint8_t *gdzie, uint32_t v);
void posr_zapisz32_naraz(volatile uint8_t *gdzie, uint32_t v); /* aligned, one store: a word the guest reads now */
uint32_t posr_czytaj32(const volatile uint8_t *skad);

/* plot.c: the fences (each guest context has its own timelines). */
void plot_nowy(uint32_t gosc, uint32_t pierscien, int fd, uint32_t ctx); /* a batch's out-fence (fd: ours from now on) */
void plot_czekaj(uint32_t gosc, uint32_t pierscien, uint64_t nr);        /* POSR_PLOT: answered when done, in order */
void plot_gosc_koniec(uint32_t gosc);                                    /* its last fences go (waiting ones answered) */
int plot_deskryptory(struct pollfd *p, int maks);         /* the waiting fences for poll() */
void plot_gotowe(const struct pollfd *p, int n);          /* after poll(): the done ones answered */

#endif
