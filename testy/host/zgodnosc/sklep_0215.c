/* K1 — FROZEN: the Sklep catalog's reader exactly as K1 0.21.5 has it (git show k1-v0.21.5:src/wspolne/k1_sklep.c,
 * names prefixed ogl0215 / OGL0215 / sklep0215 / SKLEP0215), for the test of compatibility of the Beta branch (0.22.0 step 3,
 * ADR 0090 pkt 8): K1 up to 0.21.x must refuse every announcement and catalog of the Beta branch, or a laptop that never
 * chose Beta could take one. Never changed — only removed when no K1 older than 0.22 is supported. */
/* K1 — the catalog of the Sklep. See k1_sklep.h. */
#include "sklep_0215.h"

#include <string.h>

#include "k1_bajty.h"
#include "k1_komunikat.h"
#include "k1_ogloszenie.h"

static int zera(const uint8_t *b, size_t od, size_t do_)
{
    for (; od < do_; od++)
        if (b[od] != 0)
            return 0;
    return 1;
}

/* One entry's rules (both ways): its number after the one before, a line K1 reads as an image line with nothing after
 * it in a slot (an image in skarbiec stands alone), no NUL inside. */
static int wpis_dobry(struct sklep0215_wpis *w, uint32_t poprzedni)
{
    if (w->nr == 0 || w->nr > 255 || w->nr <= poprzedni || w->dl == 0 || w->dl > SKLEP0215_LINIA_MAKS ||
        memchr(w->linia, '\0', w->dl) != NULL)
        return 0;
    w->linia[w->dl] = '\0';
    return k1_obraz_strefy_czytaj(w->linia, w->dl, &w->o) == 0 && w->o.za == 0;
}

int sklep0215_czytaj(const uint8_t *b, size_t n, struct sklep0215 *s)
{
    uint32_t i;
    memset(s, 0, sizeof *s);
    if (n < SKLEP0215_NAGLOWEK + 64 || n > SKLEP0215_BAJTY_MAKS || memcmp(b, "K1K1", 4) != 0 || k1_c32(b + 4) != 1)
        goto zle;
    s->wersja = k1_c32(b + 8);
    s->n = k1_c32(b + 12);
    s->podpisano = k1_c64(b + 16);
    memcpy(s->klucz_id, b + 24, 8);
    memcpy(s->baza, b + 32, 32);
    s->dl = k1_c32(b + 64);
    if (s->wersja == 0 || s->wersja > 0xffffffu || s->n > SKLEP0215_MAKS || s->podpisano == 0 ||
        s->dl != SKLEP0215_NAGLOWEK + s->n * SKLEP0215_WPIS || (size_t)s->dl + 64 != n || !zera(b, 68, SKLEP0215_NAGLOWEK))
        goto zle;
    for (i = 0; i < s->n; i++) {
        const uint8_t *p = b + SKLEP0215_NAGLOWEK + (size_t)i * SKLEP0215_WPIS;
        struct sklep0215_wpis *w = &s->w[i];
        w->nr = k1_c32(p);
        w->dl = k1_c32(p + 4);
        if (w->dl == 0 || w->dl > SKLEP0215_LINIA_MAKS)
            goto zle;
        memcpy(w->linia, p + 8, w->dl);
        if (!wpis_dobry(w, i > 0 ? s->w[i - 1].nr : 0) || !zera(p, 8 + w->dl, SKLEP0215_WPIS))
            goto zle;
    }
    return 0;
zle:
    memset(s, 0, sizeof *s);
    return -1;
}

size_t sklep0215_zbuduj(struct sklep0215 *s, uint8_t *b, size_t maks)
{
    uint32_t i;
    size_t dl = SKLEP0215_NAGLOWEK + (size_t)s->n * SKLEP0215_WPIS;
    if (s->wersja == 0 || s->wersja > 0xffffffu || s->n > SKLEP0215_MAKS || s->podpisano == 0 || maks < dl + 64)
        return 0;
    for (i = 0; i < s->n; i++)
        if (!wpis_dobry(&s->w[i], i > 0 ? s->w[i - 1].nr : 0))
            return 0;
    memset(b, 0, dl);
    memcpy(b, "K1K1", 4);
    k1_z32(b + 4, 1);
    k1_z32(b + 8, s->wersja);
    k1_z32(b + 12, s->n);
    k1_z64(b + 16, s->podpisano);
    memcpy(b + 24, s->klucz_id, 8);
    memcpy(b + 32, s->baza, 32);
    k1_z32(b + 64, (uint32_t)dl);
    for (i = 0; i < s->n; i++) {
        uint8_t *p = b + SKLEP0215_NAGLOWEK + (size_t)i * SKLEP0215_WPIS;
        k1_z32(p, s->w[i].nr);
        k1_z32(p + 4, s->w[i].dl);
        memcpy(p + 8, s->w[i].linia, s->w[i].dl);
    }
    s->dl = (uint32_t)dl;
    return dl;
}

int sklep0215_swiezy(const struct sklep0215 *s, uint64_t teraz)
{
    return s->podpisano != 0 && teraz != 0 && s->podpisano <= teraz + K1_OGL_PRZED && /* as k1_ogl_swieze (N4) */
           (teraz <= s->podpisano || teraz - s->podpisano <= K1_OGL_WAZNE);
}

const struct sklep0215_wpis *sklep0215_wpis(const struct sklep0215 *s, uint32_t nr)
{
    uint32_t i;
    for (i = 0; i < s->n && i < SKLEP0215_MAKS; i++)
        if (s->w[i].nr == nr)
            return &s->w[i];
    return NULL;
}

static int cyfra(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

int sklep0215_ta_sama_baza(const char *hex, const uint8_t b[32])
{
    int i;
    for (i = 0; i < 32; i++) {
        int g = cyfra(hex[2 * i]), d = g < 0 ? -1 : cyfra(hex[2 * i + 1]);
        if (d < 0 || (uint8_t)(g << 4 | d) != b[i])
            return 0;
    }
    return 1;
}

/* The order of the jobs (nadzorca's sklep.c) makes every stop readable: an update writes the mark first, then the new
 * place's line last; the switch deletes the old line first, then the mark; a rollback the new line first. */
void sklep0215_miejsca(const int linia[2], int nowy, struct sklep0215_miejsca *m)
{
    *m = (struct sklep0215_miejsca){ -1, -1, { 0, 0 }, 0 };
    if (nowy == 0 || nowy == 1) {
        int s = 1 - nowy;
        if (linia[nowy] && linia[s]) { /* downloaded, waits for its first start */
            m->biezace = s, m->nowe = nowy;
            return;
        }
        m->znacznik = 1;
        if (linia[nowy]) /* the switch stopped after the old line went: the new image is the one */
            m->biezace = nowy, m->sprzatac[s] = 1;
        else if (linia[s]) /* the download stopped (or a rollback after the new line went): the old one stays */
            m->biezace = s, m->sprzatac[nowy] = 1;
        else
            m->sprzatac[0] = m->sprzatac[1] = 1;
        return;
    }
    m->znacznik = nowy >= 0; /* a mark of no place: wrong, deleted */
    if (linia[0] || linia[1]) {
        m->biezace = linia[0] ? 0 : 1; /* both without a mark cannot happen: the place 0's stays */
        m->sprzatac[1 - m->biezace] = 1; /* what a switch left of the old place */
    } else {
        m->sprzatac[0] = m->sprzatac[1] = 1;
    }
}

int sklep0215_spis_mozna(int stan)
{
    return stan == K1_SKARB_TRWALY || stan == K1_SKARB_RAM;
}
