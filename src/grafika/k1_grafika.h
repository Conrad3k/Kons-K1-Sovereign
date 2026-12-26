/* K1 — software renderer for the screen process (SPEC §7: own software renderer in C).
 *
 * Draws the wallpapers, the K1 mark and the mouse cursor into plain pixel buffers.
 * Shapes are described by signed distance functions (SDF), which gives anti-aliased edges with
 * very little code. Pure functions without syscalls or allocation: the same code runs in the
 * `ekran` process and in host tests/previews (testy/host/podglad_grafiki.c).
 * Visual design (colours, wallpapers, mark): docs/WYGLAD.md. */
#ifndef K1_GRAFIKA_H
#define K1_GRAFIKA_H

#include <stdint.h>

#include "k1_komunikat.h" /* K1_TAPETY */
#include "k1_skala.h"

/* The K1 colours (docs/WYGLAD.md): the mark's three terracottas (the middle one is the accent of the dark
 * theme and of everything drawn over the wallpaper), cream, and the evening brown of the top bar and the
 * password screen. The window themes are in k1_okno.c. */
#define K1_TERAKOTA_CIEMNA 0xb55c3eu
#define K1_TERAKOTA 0xd97757u
#define K1_TERAKOTA_JASNA 0xe9a88bu
#define K1_KREM 0xf3ede2u
#define K1_NOC 0x0e0c0bu

/* An XRGB8888 image: `krok` = pixels per row (>= szer). */
struct k1_obraz {
    uint32_t *px;
    uint32_t szer, wys, krok; /* screen px */
};

/* The size of an image in interface px (ADR 0089): how far the drawing functions reach across it — what a window
 * lays itself out in. At 100 % the same as szer, wys. */
static inline int32_t k1_obraz_szer(const struct k1_obraz *o) { return k1_na_interfejs((int32_t)o->szer); }
static inline int32_t k1_obraz_wys(const struct k1_obraz *o) { return k1_na_interfejs((int32_t)o->wys); }

/* Cursor sprite: premultiplied ARGB8888, 24 × 32 interface px, hotspot (tip of the arrow) at (2, 2). In screen px at
 * the process's scale (ADR 0089): k1_kursor_wymiary; at most K1_KURSOR_MAKS_SZER × K1_KURSOR_MAKS_WYS (150 %). */
#define K1_KURSOR_SZER 24
#define K1_KURSOR_WYS 32
#define K1_KURSOR_HOT_X 2
#define K1_KURSOR_HOT_Y 2
#define K1_KURSOR_MAKS_SZER 36
#define K1_KURSOR_MAKS_WYS 48

/* The shell's top bar: gui draws it this tall, ekran keeps windows below it. */
#define K1_PASEK_GORNY 32
#define K1_PASEK_DOLNY 64 /* the bottom bar with the gap under it (gui.h: DOK_WYS + DOK_DOL) */

/* Wallpaper `wariant` (0..K1_TAPETY-1, docs/WYGLAD.md) for the whole image. Deterministic (same size
 * and variant → same pixels). */
void k1_rysuj_tlo(struct k1_obraz *o, int wariant);

/* The cursor sprites at the process's scale, in screen px: size, the arrow's hotspot, the middle (the resize shapes'
 * hotspot). At 100 %: 24 × 32, (2, 2), (12, 16). */
struct k1_kursor_wymiary {
    uint32_t szer, wys;
    int32_t hot_x, hot_y, srod_x, srod_y;
};
struct k1_kursor_wymiary k1_kursor_wymiary(void);

/* Renders the cursor sprite (k1_kursor_wymiary: szer × wys). `wcisniety` = mouse button held. */
void k1_rysuj_kursor(uint32_t *sprite, int wcisniety);
/* 0.10.5 step 4 (D8): the cursor over a grip of a window's frame — a double-headed arrow in the same style, its hotspot
 * in the middle of the sprite (K1_KURSOR_SROD_X, _Y). */
enum { K1_KURSOR_STRZALKA = 0, K1_KURSOR_POZIOMO, K1_KURSOR_PIONOWO, K1_KURSOR_UKOS_LG /* ↖↘ */, K1_KURSOR_UKOS_PG /* ↗↙ */ };
#define K1_KURSOR_SROD_X 12
#define K1_KURSOR_SROD_Y 16
void k1_rysuj_kursor_rozmiar(uint32_t *sprite, int ksztalt);

/* Blends a premultiplied ARGB sprite onto `o` with its top-left corner at (x, y); clipped. */
void k1_naloz_sprite(struct k1_obraz *o, const uint32_t *sprite, uint32_t sw, uint32_t sh,
                     int32_t x, int32_t y);

/* The K1 mark („Warstwy”: three sheets of paper) over a premultiplied ARGB image, wys × wys interface px (exactly
 * scaled, ADR 0089). */
void k1_rysuj_znak(struct k1_obraz *o, float cx, float cy, float wys);
/* The same mark in other colours: the back sheet, the middle one, the front one (0xRRGGBB; 0.10.7 step 3: grey in an
 * empty folder of Pliki). */
void k1_rysuj_znak_barwy(struct k1_obraz *o, float cx, float cy, float wys, const uint32_t kolory[3]);

/* Blends a premultiplied ARGB image (`src`, its own size) onto `dst` at (x, y), clipped to the
 * rectangle (kx, ky, kw, kh) of `dst`. Used by the screen process to compose surfaces. */
void k1_skladaj(struct k1_obraz *dst, const struct k1_obraz *src, int32_t x, int32_t y, int32_t kx, int32_t ky,
                int32_t kw, int32_t kh);

#endif
