/* K1 gosc — the list of a maker's own APT repository (aplikacja_spis.h). The format: entries of "Field: value" lines, an
 * empty line between them, a line that starts with a space or a tab continues the field above. Of the row's package every
 * field K1 reads must be there exactly once and be what it should; other packages are skipped. */
#include "aplikacja_spis.h"

#include <string.h>

enum pole { P_PAKIET, P_ARCH, P_WERSJA, P_PLIK, P_ROZMIAR, P_SUMA, P_ILE };
static const char *const nazwy[P_ILE] = { "Package", "Architecture", "Version", "Filename", "Size", "SHA256" };

struct tekst {
    const char *p;
    size_t dl;
};

static int litera(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
static int cyfra(char c)
{
    return c >= '0' && c <= '9';
}
static int rowny(struct tekst t, const char *s)
{
    return t.dl == strlen(s) && memcmp(t.p, s, t.dl) == 0;
}

/* The order of one sign of the part that is not digits: "~" before the end, letters before the others. */
static int kolejnosc(char c)
{
    return c == '~' ? -1 : c == '\0' || cyfra(c) ? 0 : litera(c) ? (unsigned char)c : (unsigned char)c + 256;
}

/* One part of a version (upstream or Debian's revision), as dpkg compares it: [a, ak) against [b, bk). */
static int czesc(const char *a, const char *ak, const char *b, const char *bk)
{
    while (a < ak || b < bk) {
        int roznica = 0;
        while ((a < ak && !cyfra(*a)) || (b < bk && !cyfra(*b))) {
            int x = kolejnosc(a < ak ? *a : '\0'), y = kolejnosc(b < bk ? *b : '\0');
            if (x != y)
                return x - y;
            if (a < ak)
                a++;
            if (b < bk)
                b++;
        }
        while (a < ak && *a == '0')
            a++;
        while (b < bk && *b == '0')
            b++;
        while (a < ak && b < bk && cyfra(*a) && cyfra(*b)) {
            if (roznica == 0)
                roznica = *a - *b;
            a++, b++;
        }
        if (a < ak && cyfra(*a))
            return 1;
        if (b < bk && cyfra(*b))
            return -1;
        if (roznica != 0)
            return roznica;
    }
    return 0;
}

int spis_porownaj(const char *a, const char *b)
{
    const char *ea = strchr(a, ':'), *eb = strchr(b, ':'), *ra, *rb, *ak = a + strlen(a), *bk = b + strlen(b);
    int r = czesc(a, ea ? ea : a, b, eb ? eb : b); /* the epochs: numbers, none is 0 */
    if (r != 0)
        return r;
    a = ea ? ea + 1 : a;
    b = eb ? eb + 1 : b;
    ra = strrchr(a, '-');
    rb = strrchr(b, '-');
    r = czesc(a, ra ? ra : ak, b, rb ? rb : bk);
    return r != 0 ? r : czesc(ra ? ra + 1 : ak, ak, rb ? rb + 1 : bk, bk);
}

int spis_wersja_dobra(const char *w, size_t maks)
{
    size_t dl = strlen(w);
    if (dl == 0 || dl > maks || !cyfra(w[0]))
        return 0;
    for (size_t i = 0; i < dl; i++)
        if (!litera(w[i]) && !cyfra(w[i]) && strchr(".+~-", w[i]) == NULL)
            return 0;
    return 1;
}

/* "pool/…/….deb": parts of letters, digits and ".+~_-", none empty and none that starts with a dot */
static int plik_dobry(struct tekst t, char *w)
{
    if (t.dl < 5 || t.dl > SPIS_PLIK_MAKS || memcmp(t.p + t.dl - 4, ".deb", 4) != 0)
        return 0;
    for (size_t i = 0; i < t.dl; i++) {
        char c = t.p[i];
        int poczatek = i == 0 || t.p[i - 1] == '/';
        if (!litera(c) && !cyfra(c) && (c == '\0' || strchr(".+~_-/", c) == NULL))
            return 0;
        if (poczatek && (c == '/' || c == '.'))
            return 0;
    }
    memcpy(w, t.p, t.dl);
    w[t.dl] = '\0';
    return 1;
}

static int hex(char c)
{
    return cyfra(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* The fields of the row's entry checked into *w; its whole version, with the epoch, into pelna. */
static int wpis_dobry(const struct tekst pole[P_ILE], struct spis_paczka *w, char pelna[64])
{
    struct tekst v = pole[P_WERSJA], r = pole[P_ROZMIAR], s = pole[P_SUMA];
    const char *bez;
    if (v.dl == 0 || v.dl >= 64 || memchr(v.p, '\0', v.dl) != NULL)
        return 0;
    memcpy(pelna, v.p, v.dl);
    pelna[v.dl] = '\0';
    bez = strchr(pelna, ':');
    if (bez != NULL && (bez == pelna || strspn(pelna, "0123456789") != (size_t)(bez - pelna)))
        return 0;
    bez = bez != NULL ? bez + 1 : pelna;
    if (!spis_wersja_dobra(bez, sizeof w->wersja - 1) || !plik_dobry(pole[P_PLIK], w->plik))
        return 0;
    memcpy(w->wersja, bez, strlen(bez) + 1);
    w->rozmiar = 0;
    if (r.dl == 0 || r.dl > 12)
        return 0;
    for (size_t i = 0; i < r.dl; i++) {
        if (!cyfra(r.p[i]))
            return 0;
        w->rozmiar = w->rozmiar * 10 + (uint64_t)(r.p[i] - '0');
    }
    if (w->rozmiar == 0 || s.dl != 64)
        return 0;
    for (size_t i = 0; i < 32; i++) {
        int a = hex(s.p[2 * i]), b = hex(s.p[2 * i + 1]);
        if (a < 0 || b < 0)
            return 0;
        w->suma[i] = (uint8_t)(a << 4 | b);
    }
    return 1;
}

/* A line "Field: value" into its place; 0: a field K1 reads that was there already. */
static int linia(struct tekst l, struct tekst pole[P_ILE])
{
    for (int i = 0; i < P_ILE; i++) {
        size_t d = strlen(nazwy[i]);
        if (l.dl <= d || l.p[d] != ':' || memcmp(l.p, nazwy[i], d) != 0)
            continue;
        if (pole[i].p != NULL)
            return 0;
        l.p += d + 1, l.dl -= d + 1;
        while (l.dl > 0 && (l.p[0] == ' ' || l.p[0] == '\t'))
            l.p++, l.dl--;
        while (l.dl > 0 && (l.p[l.dl - 1] == ' ' || l.p[l.dl - 1] == '\t' || l.p[l.dl - 1] == '\r'))
            l.dl--;
        pole[i] = l;
        return 1;
    }
    return 1;
}

int spis_najnowsza(const char *b, size_t n, const char *pakiet, struct spis_paczka *w)
{
    struct tekst pole[P_ILE];
    char najnowsza[64] = "", pelna[64] = "";
    int powtorka = 0;
    memset(pole, 0, sizeof pole);
    if (n > SPIS_BAJTOW)
        return 0;
    for (size_t od = 0; od <= n;) {
        const char *k = od < n ? memchr(b + od, '\n', n - od) : NULL;
        struct tekst l = { b + od, k != NULL ? (size_t)(k - (b + od)) : n - od };
        od += l.dl + 1;
        if (l.dl > 0) {
            powtorka |= !linia(l, pole);
            if (od <= n)
                continue;
        }
        /* the end of an entry */
        if (pole[P_PAKIET].p != NULL && rowny(pole[P_PAKIET], pakiet) && pole[P_ARCH].p != NULL && rowny(pole[P_ARCH], "amd64")) {
            struct spis_paczka p;
            if (powtorka || !wpis_dobry(pole, &p, pelna))
                return 0;
            if (najnowsza[0] == '\0' || spis_porownaj(pelna, najnowsza) > 0) {
                memcpy(najnowsza, pelna, sizeof najnowsza);
                *w = p;
            }
        }
        memset(pole, 0, sizeof pole);
        powtorka = 0;
    }
    return najnowsza[0] != '\0';
}
