/* K1 Notatki — the text of a note in memory (0.30.0): as large as the note needs, always UTF-8. A file in an encoding of
 * old programs (Windows-1250, ISO 8859-2, UTF-16: k1_tekst_kod.h) becomes UTF-8 here and is saved so after a change; a file
 * in none of them stays byte for byte as it is. Of a long file only the start is kept until it is opened (the list shows
 * two lines of it), and again after another one is. Part of Notatki (notatki.h). */
#include <stdlib.h>
#include <string.h>

#include "notatki.h"

uint32_t wersja_tekstu;

int tresc_miejsce(struct notatka *n, uint32_t dl)
{
    uint32_t m = n->miejsce > 0 ? n->miejsce : 256;
    char *t;
    if (dl > MAKS_TEKST)
        return -1;
    if (dl < n->miejsce)
        return 0;
    while (m <= dl)
        m *= 2;
    if ((t = malloc(m)) == NULL)
        return -1;
    if (n->dl > 0)
        memcpy(t, n->tekst, n->dl);
    t[n->dl] = '\0';
    free(n->tekst);
    n->tekst = t;
    n->miejsce = m;
    return 0;
}

void tresc_wyrzuc(struct notatka *n)
{
    free(n->tekst);
    n->tekst = NULL;
    n->miejsce = n->dl = 0;
    wersja_tekstu++;
}

int tresc_ustaw(struct notatka *n, const uint8_t *p, size_t dl, uint64_t calosc)
{
    int cala = calosc <= dl;
    enum k1_kod kod = k1_kod_tekstu(p, dl, calosc);
    size_t miejsce = kod > K1_KOD_UTF8 ? dl * 3 : dl; /* one byte of Windows-1250 is at most three of UTF-8 */
    tresc_wyrzuc(n);
    if (tresc_miejsce(n, (uint32_t)(miejsce < MAKS_TEKST ? miejsce : MAKS_TEKST)) != 0)
        return -1;
    if (kod == K1_KOD_INNY) {
        memcpy(n->tekst, p, dl);
    } else if ((dl = k1_na_utf8(kod, p, dl, n->tekst, n->miejsce - 1)) > MAKS_TEKST) { /* SIZE_MAX too */
        tresc_wyrzuc(n);
        return -1;
    }
    n->kod = kod;
    n->dl = (uint32_t)dl;
    n->tekst[dl] = '\0';
    n->wczytana = cala;
    n->poczatek = !cala;
    return 0;
}

void tresc_skroc(struct notatka *n)
{
    char *t;
    uint32_t dl;
    if (!n->wczytana || n->dl <= POCZATEK || n->id == 0 || n->zapisywana > 0 || n->tworzona || n->do_zapisu ||
        (t = malloc(POCZATEK + 1)) == NULL)
        return;
    dl = (uint32_t)k1_utf8_poczatek(n->tekst, POCZATEK);
    memcpy(t, n->tekst, dl);
    t[dl] = '\0';
    free(n->tekst);
    n->tekst = t;
    n->miejsce = POCZATEK + 1;
    n->dl = dl;
    n->wczytana = 0;
    n->poczatek = 1;
    wersja_tekstu++;
}
