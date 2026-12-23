/* K1 — the parts of k1_dok_typ (k1_dokument.h) that know the formats of office programs (0.28.7): packages and binary
 * files in k1_dok_biuro.c, formats written as text in k1_dok_tekst.c. Every one gets the first `n` bytes of the content
 * and reads nothing past them; K1_TYP_* or 0 for "not one of mine". */
#ifndef K1_DOK_ROZP_H
#define K1_DOK_ROZP_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* 1 when the `n` bytes at `p` start with the text `t`. */
static inline int k1_zaczyna(const uint8_t *p, size_t n, const char *t)
{
    size_t d = strlen(t);
    return n >= d && memcmp(p, t, d) == 0;
}

/* A ZIP: OpenDocument, Office Open XML, OpenOffice 1.x, iWork, CorelDRAW, EPUB; else K1_TYP_ZIP. */
int k1_dok_zip(const uint8_t *p, size_t n);
/* A file system in a file (OLE2): Word, Excel, PowerPoint 97–2003, Visio, Publisher, Works, StarOffice. */
int k1_dok_ole(const uint8_t *p, size_t n);
/* The other binary formats LibreOffice reads: WordPerfect, Lotus 1-2-3, Quattro Pro, dBase, EMF, WMF, Photoshop, TIFF… */
int k1_dok_binarny(const uint8_t *p, size_t n);
/* A format written as text: HTML, SVG and other XML, CSV, DIF, SYLK, DXF, EPS. `calosc`: the size of the whole file. */
int k1_dok_tekstowy(const uint8_t *p, size_t n, uint64_t calosc);

#endif
