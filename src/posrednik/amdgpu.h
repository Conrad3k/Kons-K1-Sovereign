/* K1 posrednik — what the two files of the family amdgpu share (amdgpu.c: the buffers, the contexts, the questions;
 * amdgpu_cs.c: the submissions). */
#ifndef K1_POSREDNIK_AMDGPU_H
#define K1_POSREDNIK_AMDGPU_H

#include "k1_posr_amdgpu.h"
#include "posrednik.h"

/* amdgpu_cs.c: CS_SUBMIT of guest context g (checked; its ctx_id one of g's contexts) — the kernel's errno or 0 (the
 * out-fence given to plot.c). */
int32_t amd_zgloszenie(uint32_t g, const uint8_t *p);
void amd_cs_gosc_koniec(uint32_t g); /* 0.20.11: guest context g ended — its out-fences' syncobjs go */
/* amdgpu.c */
uint32_t amd_uchwyt(uint32_t g, uint32_t res);    /* resource res in g's file (0: none, the kernel refuses it) */
int amd_kontekst_goscia(uint32_t g, uint32_t id); /* its place in the table of the card's contexts, -1: not g's */
int amd_winny(uint32_t g, uint32_t ctx);
void amd_blad_asynchroniczny(uint32_t g, const char *co, int blad); /* async_error + 1: the guest's context is lost */

#endif
