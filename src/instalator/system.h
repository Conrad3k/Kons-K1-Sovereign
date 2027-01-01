/* K1 instalator — the system onto a K1-EFI: an install's whole partition, an update's slot, a lost grubenv (system.c;
 * 0.33.6: out of main.c). */
#ifndef K1_INST_SYSTEM_H
#define K1_INST_SYSTEM_H

#include <stdint.h>

#include "k1_efi.h"
#include "k1_manifest.h"
#include "k1_uklad.h"

/* Two manifests as they lie in a slot: the system's, the boot files'. */
#define SYSTEM_MANIFESTY (2u * K1_MANIFEST_BAJTY)

/* The source's K1-EFI (layout `zr`, its checked slot manifest `m`) to byte `cel_off` of the target. Progress od..do_ %.
 * 0 or K1_INST_BLAD_*. */
int zapisz_efi(const struct k1_uklad *zr, const struct k1_manifest *m, uint64_t cel_off, int od, int do_);

/* A checked system — `m->fat_bajty` bytes from `zr_off` of `fd_zrodla` and its manifests `man` — into the slot that begins at
 * byte `slot` of the target. Progress od..do_ %. 0 or K1_INST_BLAD_*. */
int system_do_slotu(int fd_zrodla, uint64_t zr_off, const struct k1_manifest *m, const uint8_t man[SYSTEM_MANIFESTY],
                    uint64_t slot, uint64_t slot_bajty, int od, int do_);

/* The update of the K1-EFI on fd 5 from the checked stick on fd 4; *nowy_slot = 1: a slot waits to be tried. */
int aktualizuj(const struct k1_uklad *zr, const struct k1_manifest *m, int *nowy_slot);

#endif
