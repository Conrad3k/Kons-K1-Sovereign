/* K1 strefa — the EDID of the zone's display (0.11.0 step 1, T9): one detailed timing of exactly the window's size.
 * Without it the zone's kernel makes its mode with drm_cvt_mode, which rounds the width down to a multiple of 8
 * (drivers/gpu/drm/virtio/virtgpu_display.c, drm_modes.c CVT_H_GRANULARITY) — the browser's picture was up to 7 px
 * narrower than its window (1366 → 1360 on the X230). With VIRTIO_GPU_F_EDID the kernel takes the modes of the EDID
 * only (drm_edid_connector_add_modes), and a detailed timing keeps its width as it is (drm_edid.c, drm_mode_detailed).
 * Pure: tested on the host (testy/host/test_edid.c). */
#ifndef K1_STREFA_EDID_H
#define K1_STREFA_EDID_H

#include <stdint.h>

#define EDID_DL 128u
#define EDID_BOK_MAKS 4095u /* 12 bits of a detailed timing's active pixels */
#define EDID_BOK_MIN 64u    /* drm_mode_detailed ignores smaller ones */
#define EDID_HZ_MIN 30u     /* 0.20.11 (ADR 0088): the refresh of the zone's display follows K1's screen within these */
#define EDID_HZ_MAKS 240u   /* (more: the emulated vblank of the zone's kernel wakes it more often than it is worth) */
#define EDID_HZ_PROCESOR 60u /* 0.24.4 (#45): the most for a zone the processor draws (no fast graphics) */

/* EDID 1.4 of one block for a display of w × h (EDID_BOK_MIN..EDID_BOK_MAKS each) refreshed hz times a second (K1's
 * screen; 0 unknown — 60): 0, or -1 for another size (the zone's kernel then makes its mode from the display info as
 * before). edid_hz: the refresh the timing aims at for hz. */
int edid_zbuduj(uint8_t e[EDID_DL], uint32_t w, uint32_t h, uint32_t hz);
uint32_t edid_hz(uint32_t hz);
/* 0.24.4 (#45): the refresh to give a zone whose K1 screen refreshes hz times a second (0 unknown) — with fast graphics
 * (karta ≠ 0) K1's screen's; drawn by the processor at most EDID_HZ_PROCESOR: every frame of its animations is the
 * processor's work (Firefox's software WebRender, Discord's Chromium), and at 120 Hz it did twice the work of 60 for
 * the same picture. Then edid_zbuduj takes it as hz. */
uint32_t edid_hz_strefy(uint32_t hz, int karta);

#endif
