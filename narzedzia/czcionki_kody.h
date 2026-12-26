/* Build-time tools (host only): which characters the fonts compiled into every program have (czcionki.c); the others come from
 * the file of spare characters (znaki.c, ADR 0123). */
#ifndef CZCIONKI_KODY_H
#define CZCIONKI_KODY_H

/* ASCII, Polish letters and a few typographic signs used by the interface. */
static const unsigned dodatkowe[] = { 0x104, 0x105, 0x106, 0x107, 0x118, 0x119, 0x141, 0x142, 0x143, 0x144, 0xd3, 0xf3,
                                      0x15a, 0x15b, 0x179, 0x17a, 0x17b, 0x17c, 0xb0, 0xb7, 0xd7, 0x2013, 0x2014, 0x2026,
                                      0x201e, 0x201d, 0x201c /* “ (English, 0.28.0) */, 0x2022, 0x2190, 0x2192, 0x203a /* › (the path in Pliki) */,
                                      0xf7, 0xb1, 0x2212 /* Kalkulator: ÷ ± − */ };

#endif
