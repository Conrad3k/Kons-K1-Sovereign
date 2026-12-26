/* K1 dekoder — the preview a document keeps in itself (0.30.0, ADR 0117): ODF files have Thumbnails/thumbnail.png, the files
 * of Microsoft Office docProps/thumbnail.jpeg. Both are ZIP archives. Nothing of the document itself is read: no text, no
 * drawing of pages. Pure functions on memory, also built on the host (test_dekoder.c, fuzz_dekoder.c). */
#ifndef K1_DEKODER_DOKUMENT_H
#define K1_DEKODER_DOKUMENT_H

#include <stddef.h>
#include <stdint.h>

#define DOKUMENT_PODGLAD_MAKS (8u << 20) /* a preview larger than this (unpacked) is not one */

/* The preview in the document `d` (n bytes, a type of k1_typ_z_podgladem): 0 and *plik (a picture file, *dl bytes; free() it), or K1_DEK_BLAD_* —
 * K1_DEK_BLAD_FORMAT: it has none. */
int dokument_podglad(const uint8_t *d, size_t n, uint8_t **plik, size_t *dl);

/* wuffs.c: raw DEFLATE data (zn bytes) that must give exactly `cn` bytes: 0 or K1_DEK_BLAD_*. */
int wuffs_rozpakuj(const uint8_t *z, size_t zn, uint8_t *c, size_t cn);
/* wuffs.c: CRC-32 as ZIP counts it. */
uint32_t wuffs_crc32(const uint8_t *d, size_t n);

#endif
