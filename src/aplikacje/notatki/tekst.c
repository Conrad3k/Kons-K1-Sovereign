/* K1 Notatki — the open note as text: greedy word wrap into lines, cursor movement, insert and delete
 * (UTF-8, whole characters only). */
#include <stdlib.h>
#include <string.h>

#include "k1_teraz.h"
#include "notatki.h"

#define TABULATOR 4 /* spaces */

static struct linia jedna;
struct linia *linie = &jedna;
uint32_t n_linii;
static uint32_t miejsce_linii = 1;

static int32_t krok(uint32_t kod)
{
    if (kod == '\t')
        return TABULATOR * k1_znak_krok(K1_CZ_TEKST, ' ');
    return kod < ' ' ? 0 : k1_znak_krok(K1_CZ_TEKST, kod);
}

/* Room for two more lines (0: no memory — the rest of the text stays in the last line). */
static int wiecej_linii(void)
{
    struct linia *n;
    if (n_linii + 2 <= miejsce_linii)
        return 1;
    if ((n = malloc((size_t)miejsce_linii * 4 * sizeof *n)) == NULL)
        return 0;
    memcpy(n, linie, n_linii * sizeof *n);
    if (linie != &jedna)
        free(linie);
    linie = n;
    miejsce_linii *= 4;
    return 1;
}

/* Greedy word wrap of the open note into lines of at most `szer` px; laid out already — nothing to do. */
void uloz(int32_t szer)
{
    static uint32_t nr, wersja;
    static int32_t szer_byla;
    static int skala;
    uint32_t i = 0, start = 0, koniec = 0, dalej = 0, byl = 0; /* where the line could end last, and the next one start */
    int32_t w = 0;
    if (n_linii > 0 && nr == b->nr && wersja == wersja_tekstu && szer_byla == szer && skala == k1_skala())
        return;
    nr = b->nr, wersja = wersja_tekstu, szer_byla = szer, skala = k1_skala();
    n_linii = 0;
    while (i < b->dl && wiecej_linii()) {
        uint32_t kod;
        int l = k1_utf8(b->tekst + i, b->dl - i, &kod);
        if (kod == '\n') {
            linie[n_linii].od = start;
            linie[n_linii++].do_ = i > start && b->tekst[i - 1] == '\r' ? i - 1 : i; /* the line of Windows ends before "\r" */
            start = i + (uint32_t)l;
            i = start;
            w = 0;
            byl = 0;
            continue;
        }
        if (byl != 0 && k1_mozna_lamac(byl, kod)) /* 0.31.0: Chinese and Japanese have no spaces */
            koniec = dalej = i;
        w += krok(kod);
        if (w > szer * 64 && i > start) {
            if (koniec <= start) /* one long word */
                koniec = dalej = i;
            linie[n_linii].od = start;
            linie[n_linii++].do_ = koniec;
            start = dalej;
            i = start;
            w = 0;
            byl = 0;
            continue;
        }
        if (kod == ' ')
            koniec = i, dalej = i + 1;
        byl = kod;
        i += (uint32_t)l;
    }
    linie[n_linii].od = start;
    linie[n_linii++].do_ = b->dl;
}

uint32_t linia_kursora(void)
{
    uint32_t od = 0, do_ = n_linii - 1; /* the last line that starts at the cursor or before it */
    while (od < do_) {
        uint32_t s = (od + do_ + 1) / 2;
        if (linie[s].od <= kursor)
            od = s;
        else
            do_ = s - 1;
    }
    return od;
}

void linia_na_ekran(uint32_t ln, char *c, size_t miejsce)
{
    size_t d = 0;
    for (uint32_t i = linie[ln].od; i < linie[ln].do_ && d + TABULATOR < miejsce; i++) {
        if (b->tekst[i] == '\t') {
            memset(c + d, ' ', TABULATOR);
            d += TABULATOR;
        } else if ((unsigned char)b->tekst[i] >= ' ') {
            c[d++] = b->tekst[i];
        }
    }
    c[d] = '\0';
}

/* The width of bytes `i` to `do_`, 1/64 px. */
static int32_t x_od_do(uint32_t i, uint32_t do_)
{
    int32_t x = 0;
    while (i < do_) {
        uint32_t kod;
        int l = k1_utf8(b->tekst + i, b->dl - i, &kod);
        x += krok(kod);
        i += (uint32_t)l;
    }
    return x;
}

int32_t x_w_linii(uint32_t ln, uint32_t pos)
{
    return (x_od_do(linie[ln].od, pos < linie[ln].do_ ? pos : linie[ln].do_) + 32) / 64;
}

uint32_t pozycja_w_linii(uint32_t ln, int32_t x)
{
    uint32_t i = linie[ln].od;
    int32_t px = 0;
    while (i < linie[ln].do_) {
        uint32_t za = (uint32_t)k1_znak_koniec(b->tekst, linie[ln].do_, i); /* whole signs: a click never lands inside one */
        int32_t a = x_od_do(i, za);
        if ((px + a / 2 + 32) / 64 > x)
            break;
        px += a;
        i = za;
    }
    return i;
}

uint32_t poprzedni(uint32_t p)
{
    if (p > 1 && b->tekst[p - 1] == '\n' && b->tekst[p - 2] == '\r') /* one end of a line */
        return p - 2;
    return (uint32_t)k1_znak_poczatek(b->tekst, p);
}

uint32_t nastepny(uint32_t p)
{
    if (p + 1 < b->dl && b->tekst[p] == '\r' && b->tekst[p + 1] == '\n')
        return p + 2;
    return (uint32_t)k1_znak_koniec(b->tekst, b->dl, p);
}

void wstaw(const char *s, uint32_t n)
{
    if (n > MAKS_TEKST - b->dl || tresc_miejsce(b, b->dl + n) != 0)
        return;
    memmove(b->tekst + kursor + n, b->tekst + kursor, b->dl - kursor);
    memcpy(b->tekst + kursor, s, n);
    b->dl += n;
    kursor += n;
    b->tekst[b->dl] = '\0';
    wersja_tekstu++;
    zmiana = k1_teraz();
    pytanie = 0;
    komunikat = NULL;
}

void usun(uint32_t od, uint32_t do_)
{
    memmove(b->tekst + od, b->tekst + do_, b->dl - do_);
    b->dl -= do_ - od;
    b->tekst[b->dl] = '\0';
    wersja_tekstu++;
    kursor = od;
    zmiana = k1_teraz();
    pytanie = 0;
    komunikat = NULL;
}
