/* K1 nadzorca — the memory of the zones (ADR 0044, 0137, 0139; docs/komponenty/pamiec.md): how much a zone may get and the
 * rozdzielacz that shares the computer's memory between K1 and the zones by how much each one matters now. Pure
 * (test_pamiec_stref, test_pamiec_przebieg). */
#ifndef K1_PAMIEC_STREF_H
#define K1_PAMIEC_STREF_H

#include <stdint.h>

#include "k1_uslugi.h"

/* What K1 keeps for itself, by the computer's memory (D3's recommendation; one table: pamiec_stref.c). */
uint32_t pamiec_rezerwa_k1(uint64_t ram_mib);

/* A zone's upper limit in MiB: the computer's memory minus K1's reserve (D2, the owner 2026-11-16), at most its own
 * (`maks_mib`, its row of K1_STREFY; 0: none — ADR 0137), never below its memory at the start, whole 2 MiB. */
#define PAMIEC_STREFY_MAKS 262144u /* = K1_STREFA_PAMIEC_MAKS (k1_komunikat.h) */
uint32_t pamiec_granica(uint64_t ram_mib, uint32_t start_mib, uint32_t maks_mib);

/* How much a zone matters now (ADR 0137): the focus is gui's word; seen and heard — its VMM's (STREFA_WAZNOSC), a hint that
 * only orders the zones among themselves. */
enum pamiec_klasa { PAMIEC_UKRYTA = 0, PAMIEC_GRA = 1, PAMIEC_WIDOCZNA = 2, PAMIEC_FOKUS = 3 };

/* One running zone as the rozdzielacz sees it (MiB). What the VMM said (STREFA_PAMIEC) is a hint, never the truth:
 * the twarda granica is the sandbox's memory.max (ADR 0044 T3, T4). Its **przydział** (share) is how big its guest may be now:
 * granica - cel. */
struct pamiec_strefy {
    int klasa;               /* enum pamiec_klasa */
    uint32_t granica, start; /* its upper limit, its memory at the start */
    int32_t w_k1;            /* the guest's memory K1 holds now */
    int32_t dostepna;        /* available in the guest by its own statistics; -1: not known yet (it starts) */
    int32_t balon, cel;      /* in the balloon now; K1's target (the rozdzielacz changes it) */
    int32_t filmy;           /* what else it holds: its film decoder, its graphics broker, its VMM beyond w_k1 (the kernel's
                              * count) — no balloon gives them back, but they count when K1 chooses the zone to close */
    int32_t nacisk;          /* ms of a second its programs wait for memory (its kernel's count), 0..1000 */
    int boli;                /* they wait, or did not long ago: it is not squeezed (pamiec_boli) */
    int32_t przyrost;        /* its programs' memory grows by this much a second (pamiec_trend), >= 0 */
    int startuje;            /* it opens: not less than its memory at the start, whatever it uses yet */
    int nie_oddaje;          /* its balloon broke its word (pamiec_obietnica): nothing is expected of it for a while */
};
#define PAMIEC_STREF_MAKS K1_STREFY_GRANICA /* zones at once */

/* What its programs and its kernel use and cannot drop (MiB); -1: not known yet. The rest K1 holds is its page cache. */
int32_t pamiec_potrzeba(const struct pamiec_strefy *z);

/* How much more K1 gets back without hurting it: the memory K1 holds of the guest above what it needs and the free memory its
 * class keeps (MiB); 0 while its statistics are not known. The free pages the guest already reported are K1's anyway. */
int32_t pamiec_moze_oddac(const struct pamiec_strefy *z);

/* Once a second, and at once when something changed (another window, a session that opens, memory short): K1 has `dostepna_mib`
 * free (and droppable), keeps `rezerwa_mib`. The rule (ADR 0139): **the shares together are never more than the computer has for
 * the zones** — no guest can take memory K1 does not have. In one call:
 *  1. the plan: everybody what it needs; then the free memory its class should have (and what it will need in a few seconds),
 *     the most important first; what is left — by the classes' weights, for page cache;
 *  2. too little even for what they need: the guests are squeezed — they press the memory their programs do not touch (zram) —
 *     the hidden ones first, never the one with the focus, until it hurts;
 *  3. the targets: a share grows at once (when K1 has the memory now); it shrinks at once over memory the guest does not hold,
 *     and a step a second over what it holds: never more than a quarter at a time.
 * Returns PAMIEC_DOBRZE; PAMIEC_MALO when no balloon can take more, and K1 stays below half of its reserve or a session that is
 * seen or heard has less than it needs (D3 (2): the window);
 * PAMIEC_KRYTYCZNIE when it has also less than a quarter of the reserve — *zamknij is then the zone to close: the least
 * important, of these the one with the most memory (D3 (3)), -1: none (only the focused one: the kernel's OOM killer decides). */
enum { PAMIEC_DOBRZE = 0, PAMIEC_MALO = 1, PAMIEC_KRYTYCZNIE = 2 };
int pamiec_rozdziel(int64_t dostepna_mib, uint32_t rezerwa_mib, struct pamiec_strefy *s, int n, int *zamknij);

/* What a session that opens now can count on: what K1 has and the others can give, less what those that still open were
 * promised and did not use yet (MiB). */
int64_t pamiec_na_nowa(int64_t dostepna_mib, const struct pamiec_strefy *s, int n);

/* A balloon's promise (ADR 0137): what was asked of it counts as on its way only while it moves. */
struct pamiec_obietnica {
    double od;     /* when it last moved, or was asked first; 0: nothing asked */
    double zla_do; /* until then nothing is expected of it */
    int32_t balon; /* how big it was then */
};
/* `t` now; the target and the size of the balloon. 1: its time is over (the caller gives up the rest of the target), 0: not. */
int pamiec_obietnica(struct pamiec_obietnica *o, int32_t cel, int32_t balon, double t);

/* `boli` of a zone: its programs wait now (`nacisk` ms), or did in the last half a minute; *kiedy: its own, 0 at the start. */
int pamiec_boli(double *kiedy, int32_t nacisk, double t);

/* How fast the memory its programs need grows: the numbers of its last few seconds (one a second at most). */
struct pamiec_trend {
    double t[4];
    int32_t potrzeba[4];
    int ile;
};
/* The newest number (-1: not known — forgets the old ones); returns MiB a second, >= 0. */
int32_t pamiec_trend(struct pamiec_trend *w, int32_t potrzeba, double t);

#endif
