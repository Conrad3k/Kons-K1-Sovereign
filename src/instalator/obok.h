/* K1 instalator — K1 beside another system (0.14.8 step 2, ADR 0076): the modes K1_INST_OBOK and K1_INST_USUN (obok.c), */
#ifndef K1_INST_OBOK_H
#define K1_INST_OBOK_H

#include <stdint.h>

#include "k1_manifest.h"
#include "k1_uklad.h"

/* K1 (the stick's K1-EFI `zr`) into the space of the disk's map that begins at MiB `mib`: a free space (no K1 on the disk
 * yet), or K1's own place with the free space next to it (K1 anew — its old data go). A K1_INST_* result. */
int obok_instaluj(int sektor, uint64_t mib, const struct k1_uklad *zr, const struct k1_manifest *m);

/* K1 away from the disk: the starts of its two partitions zeroed (the vault's keys with them), its two entries out of
 * the table. A K1_INST_* result. */
int obok_usun(int sektor);

#endif
