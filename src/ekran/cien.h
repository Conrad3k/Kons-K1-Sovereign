/* K1 ekran — the soft shadow under a window (cien.c). Pure: host test test_cien. */
#ifndef K1_CIEN_H
#define K1_CIEN_H

#include <stddef.h>
#include <stdint.h>

#include "prost.h"

#define CIEN 28 /* shadow margin around windows */

/* The shadow of window `o` into the scene (`krok` pixels a row) inside `k`, which lies in the scene: everywhere but under the
 * opaque middle of the window. `mocny`: the window with the focus. */
void cien_okna(uint32_t *px, size_t krok, const struct prost *o, int mocny, const struct prost *k);

#endif
