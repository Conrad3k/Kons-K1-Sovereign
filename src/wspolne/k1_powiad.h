/* K1 — the text of a notification from a program in a zone (0.32.0, ADR 0128): a title and a body, UTF-8, on the way from
 * the zone's agent to gui (k1_pliki_strefy.h, STREFA_POWIAD). Written by whoever made the page: every side that takes it
 * checks it with k1_powiad_czytaj; it is only shown, never kept on a disk nor in a log. The zone's agent makes a text
 * that passes (k1_powiad_popraw). Pure: host test test_powiad.c, fuzzing fuzz_powiad.c. */
#ifndef K1_POWIAD_H
#define K1_POWIAD_H

#include <stddef.h>
#include <stdint.h>

#define K1_POWIAD_TYTUL 120 /* bytes at most, without the end */
#define K1_POWIAD_TRESC 400
#define K1_POWIAD_MIN 2     /* bytes on the way: a title of one, its end */
#define K1_POWIAD_MAKS (K1_POWIAD_TYTUL + 1 + K1_POWIAD_TRESC)

struct k1_powiad {
    char tytul[K1_POWIAD_TYTUL + 1]; /* never empty */
    char tresc[K1_POWIAD_TRESC + 1]; /* may be */
};

/* What came: the title, one NUL, the body (nothing after it). Both of the characters k1_napis_dobry lets through, no
 * space at either end. 0, or -1 and p as it was. */
int k1_powiad_czytaj(const uint8_t *b, size_t n, struct k1_powiad *p);
/* The same bytes out of p; how many, 0 when they do not fit or p is not good. */
size_t k1_powiad_zapisz(const struct k1_powiad *p, uint8_t *b, size_t maks);
/* A program's own text (NULL: none) as a good one: other characters go, every run of spaces and new lines is one space,
 * what is too long ends with "…". Without a title the body is the title. 0, or -1: there is nothing to say. */
int k1_powiad_popraw(const char *tytul, const char *tresc, struct k1_powiad *p);

#endif
