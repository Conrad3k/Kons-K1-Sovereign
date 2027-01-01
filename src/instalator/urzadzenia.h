/* K1 instalator — its two devices (fd 4 the source, fd 5 the target) as zapis.c writes them, and what failed (0.33.6,
 * ADR 0135; urzadzenia.c). */
#ifndef K1_INST_URZADZENIA_H
#define K1_INST_URZADZENIA_H

#include <stddef.h>
#include <stdint.h>

#include "k1_okno_zapisu.h"
#include "zapis.h"

extern const struct k1_okno *okno_zapisu; /* set: every write of the target is checked against it (pisz_cel) */
int pisz_cel(const void *b, size_t n, uint64_t off);

/* The disk's logical sector, 512 or 4096. */
void urz_sektor(uint32_t sektor);

/* The source is fd 4, or — the package of an update through the network waits on the same disk — fd 5. */
const struct zapis_urz *urz_kopia(int fd_zrodla);

/* zapis.c with the progress in percent (writing od..srodek, checking srodek..do_) and the log; 0 or K1_INST_BLAD_*. */
int kopiuj(int fd_zrodla, const struct zapis_zakres *z, int n, int od, int srodek, int do_);
/* `n` bytes `b` (NULL: zeros) to byte `off` of the target, read back; `co` names them in the log. 0 or K1_INST_BLAD_*. */
int zapisz_maly(const void *b, size_t n, uint64_t off, const char *co);
/* Before anything is wiped: the target takes writes at these places and gives them back. 0 or K1_INST_BLAD_*. */
int proba_dysku(const uint64_t *gdzie, int n);

/* What failed last, for INST_GOTOWE: the medium (enum zapis_nosnik), the MiB, errno. */
void awaria(enum zapis_nosnik nosnik, uint64_t gdzie, int blad);
void awaria_daj(int *nosnik, int *mib, int *blad);

#endif
