/* K1 — binary kernel module index parser, glob matcher, and dependency planner (k1_moduly.h). */
#include "k1_moduly.h"

#include "k1_rodziny_kart.h"

#include <string.h>

static int napis_ok(const char *tekst, uint32_t bajty, uint32_t off)
{
    return off < bajty && tekst[off] != '\0';
}

/* Safe relative path inside sterowniki.img: "moduly/<name>.ko", ASCII [A-Za-z0-9_-], no "..", no extra '/'. */
static int sciezka_ok(const char *p)
{
    size_t n = strlen(p);
    if (n <= 10 || n > 128 || memcmp(p, "moduly/", 7) != 0 || memcmp(p + n - 3, ".ko", 3) != 0)
        return 0;
    for (size_t i = 7; i < n - 3; i++) {
        char c = p[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok)
            return 0;
    }
    return 1;
}

static int nazwa_ok(const char *s)
{
    size_t n = strlen(s);
    if (n == 0 || n > 64)
        return 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok)
            return 0;
    }
    return 1;
}

static int sprawdz_wpisy(const struct k1_mod_indeks *idx)
{
    for (uint32_t i = 0; i < idx->n_modulow; i++) {
        const struct k1_mod_wpis *w = &idx->moduly[i];
        uint64_t koniec = (uint64_t)w->dep_od + w->dep_ile + w->pre_ile + w->post_ile;
        if (w->flagi != 0 || w->zastrz != 0 || koniec > idx->n_zal)
            return -1;
        if (!napis_ok(idx->tekst, idx->tekst_bajty, w->nazwa_off) ||
            !napis_ok(idx->tekst, idx->tekst_bajty, w->sciezka_off))
            return -1;
        if (!nazwa_ok(idx->tekst + w->nazwa_off) || !sciezka_ok(idx->tekst + w->sciezka_off))
            return -1;
    }
    for (uint32_t i = 0; i < idx->n_zal; i++)
        if (idx->zal[i] >= idx->n_modulow)
            return -1;
    for (uint32_t i = 0; i < idx->n_wzorcow; i++) {
        if (idx->wzorce[i].modul >= idx->n_modulow ||
            !napis_ok(idx->tekst, idx->tekst_bajty, idx->wzorce[i].wzorzec_off))
            return -1;
    }
    return 0;
}

int k1_moduly_otworz(const void *buf, size_t n, struct k1_mod_indeks *idx)
{
    struct k1_mod_naglowek h;
    uint64_t off_mod, off_zal, off_wz, off_tek, razem;
    const uint8_t *b = (const uint8_t *)buf;

    memset(idx, 0, sizeof *idx);
    if (buf == NULL || ((uintptr_t)buf & 3u) != 0 || n < sizeof h || n > K1_MOD_INDEKS_MAKS)
        return -1;
    memcpy(&h, b, sizeof h);
    if (memcmp(h.magia, "K1M1", 4) != 0 || h.wersja != 1 || h.zastrz[0] != 0 || h.zastrz[1] != 0)
        return -1;
    if (h.n_modulow > K1_MOD_MAKS || h.n_zal > K1_MOD_ZAL_MAKS || h.n_wzorcow > K1_MOD_WZORCE_MAKS ||
        h.tekst_bajty == 0 || h.tekst_bajty > K1_MOD_TEKST_MAKS)
        return -1;
    off_mod = sizeof h;
    off_zal = off_mod + (uint64_t)h.n_modulow * sizeof(struct k1_mod_wpis);
    off_wz = off_zal + (uint64_t)h.n_zal * sizeof(uint32_t);
    off_tek = off_wz + (uint64_t)h.n_wzorcow * sizeof(struct k1_mod_wzorzec);
    razem = off_tek + h.tekst_bajty;
    if (razem != (uint64_t)n || b[razem - 1] != 0)
        return -1;
    idx->n_modulow = h.n_modulow;
    idx->n_zal = h.n_zal;
    idx->n_wzorcow = h.n_wzorcow;
    idx->tekst_bajty = h.tekst_bajty;
    idx->moduly = (const struct k1_mod_wpis *)(b + off_mod);
    idx->zal = (const uint32_t *)(b + off_zal);
    idx->wzorce = (const struct k1_mod_wzorzec *)(b + off_wz);
    idx->tekst = (const char *)(b + off_tek);
    if (sprawdz_wpisy(idx) != 0) {
        memset(idx, 0, sizeof *idx);
        return -1;
    }
    return 0;
}

const char *k1_moduly_nazwa(const struct k1_mod_indeks *idx, uint32_t m)
{
    return idx != NULL && m < idx->n_modulow ? idx->tekst + idx->moduly[m].nazwa_off : "";
}

const char *k1_moduly_sciezka(const struct k1_mod_indeks *idx, uint32_t m)
{
    return idx != NULL && m < idx->n_modulow ? idx->tekst + idx->moduly[m].sciezka_off : "";
}

/* Matches `[...]` starting right after '['; advances *wp past ']' on valid class. Returns 1 match, 0 no match, -1 unclosed. */
static int klasa_znaku(const char **wp, unsigned char c)
{
    const char *p = *wp;
    int neg = 0, traf = 0, pierwszy = 1;
    if (*p == '!' || *p == '^') {
        neg = 1;
        p++;
    }
    while (*p != '\0') {
        if (*p == ']' && !pierwszy) {
            *wp = p + 1;
            return neg ? !traf : traf;
        }
        pierwszy = 0;
        unsigned char a = (unsigned char)*p++;
        if (*p == '-' && p[1] != '\0' && p[1] != ']') {
            unsigned char b = (unsigned char)p[1];
            p += 2;
            if (c >= a && c <= b)
                traf = 1;
        } else if (c == a) {
            traf = 1;
        }
    }
    return -1;
}

int k1_moduly_wzorzec(const char *w, const char *t)
{
    const char *gw = NULL, *gt = NULL;
    if (w == NULL || t == NULL)
        return 0;
    while (*t != '\0') {
        if (*w == '*') {
            while (*w == '*')
                w++;
            gw = w;
            gt = t;
            continue;
        }
        if (*w == '?') {
            w++;
            t++;
            continue;
        }
        if (*w == '[') {
            const char *np = w + 1;
            int r = klasa_znaku(&np, (unsigned char)*t);
            if (r == 1) {
                w = np;
                t++;
                continue;
            }
            if (r < 0 && *t == '[') {
                w++;
                t++;
                continue;
            }
        } else if (*w == '\\' && w[1] != '\0') {
            if (w[1] == *t) {
                w += 2;
                t++;
                continue;
            }
        } else if (*w == *t) {
            w++;
            t++;
            continue;
        }
        if (gw == NULL)
            return 0;
        w = gw;
        t = ++gt;
    }
    while (*w == '*')
        w++;
    return *w == '\0';
}

int k1_moduly_znajdz_nazwe(const struct k1_mod_indeks *idx, const char *nazwa)
{
    if (idx == NULL || nazwa == NULL || nazwa[0] == '\0')
        return -1;
    for (uint32_t i = 0; i < idx->n_modulow; i++)
        if (strcmp(idx->tekst + idx->moduly[i].nazwa_off, nazwa) == 0)
            return (int)i;
    return -1;
}

static int prefix_pasuje(const char *w, const char *alias)
{
    for (unsigned i = 0; i < 4; i++) {
        char cw = w[i];
        if (cw == '*' || cw == '?' || cw == '[' || cw == '\\' || cw == '\0')
            return 1;
        if (cw != alias[i])
            return 0;
    }
    return 1;
}

/* A driver of graphics cards K1 only draws the screen with: of no use on a second card. */
static int tylko_pierwszej_karty(const char *nazwa)
{
    const struct k1_rodzina_kart *r = k1_rodzina_sterownika(nazwa);
    return r->nr != 0 && !r->most;
}

unsigned k1_moduly_dopasuj(const struct k1_mod_indeks *idx, const char *alias, uint32_t *out, unsigned ile, unsigned maks)
{
    int druga = alias != NULL && alias[0] == K1_LAD_DRUGA;
    if (idx == NULL || alias == NULL || alias[druga] == '\0' || out == NULL || ile >= maks)
        return ile;
    alias += druga;
    for (uint32_t i = 0; i < idx->n_wzorcow && ile < maks; i++) {
        const char *w = idx->tekst + idx->wzorce[i].wzorzec_off;
        uint32_t m = idx->wzorce[i].modul;
        unsigned j;
        if (!prefix_pasuje(w, alias) || !k1_moduly_wzorzec(w, alias) || (druga && tylko_pierwszej_karty(k1_moduly_nazwa(idx, m))))
            continue;
        for (j = 0; j < ile && out[j] != m; j++)
            ;
        if (j == ile)
            out[ile++] = m;
    }
    return ile;
}

struct plan_stan {
    const struct k1_mod_indeks *idx;
    const uint8_t *juz;
    uint8_t stan[K1_MOD_MAKS]; /* 0: unseen, 1: visiting (cycle guard), 2: done */
    uint32_t *plan;
    unsigned ile;
    unsigned maks;
};

static void odwiedz(struct plan_stan *s, uint32_t m, unsigned glebokosc)
{
    const struct k1_mod_wpis *w;
    uint32_t k, pre_od, post_od;
    if (m >= s->idx->n_modulow || s->stan[m] != 0 || glebokosc > 32)
        return;
    if (s->juz != NULL && s->juz[m] != 0) {
        s->stan[m] = 2;
        return;
    }
    s->stan[m] = 1;
    w = &s->idx->moduly[m];
    pre_od = w->dep_od + w->dep_ile;
    post_od = pre_od + w->pre_ile;
    for (k = 0; k < w->dep_ile; k++)
        odwiedz(s, s->idx->zal[w->dep_od + k], glebokosc + 1);
    for (k = 0; k < w->pre_ile; k++)
        odwiedz(s, s->idx->zal[pre_od + k], glebokosc + 1);
    if (s->ile < s->maks)
        s->plan[s->ile++] = m;
    s->stan[m] = 2;
    for (k = 0; k < w->post_ile; k++)
        odwiedz(s, s->idx->zal[post_od + k], glebokosc + 1);
}

unsigned k1_moduly_plan(const struct k1_mod_indeks *idx, const uint32_t *cele, unsigned n_celow, const uint8_t *juz,
                        uint32_t *plan, unsigned maks)
{
    struct plan_stan s;
    if (idx == NULL || cele == NULL || plan == NULL || maks == 0)
        return 0;
    memset(&s, 0, sizeof s);
    s.idx = idx;
    s.juz = juz;
    s.plan = plan;
    s.maks = maks;
    for (unsigned i = 0; i < n_celow && s.ile < maks; i++)
        odwiedz(&s, cele[i], 0);
    return s.ile;
}
