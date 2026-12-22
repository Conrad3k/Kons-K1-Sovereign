/* K1 — the language of what the user sees (see k1_jezyk.h). Pure functions over the table of the build; host test:
 * testy/host/test_jezyk.c. */
#include "k1_jezyk.h"

#include <stddef.h>
#include <string.h>

#include "k1_jezyk_dane.h"

static int jezyk = K1_JEZYK_POLSKI;
void (*k1_tekst_proba)(const char *utf8, int uciety);

void k1_jezyk_ustaw(int j)
{
    jezyk = j == K1_JEZYK_ANGIELSKI ? K1_JEZYK_ANGIELSKI : K1_JEZYK_POLSKI;
}

int k1_jezyk(void)
{
    return jezyk;
}

static uint32_t skrot(uint32_t h, const char *t)
{
    for (; *t != '\0'; t++)
        h = (h ^ (uint8_t)*t) * 16777619u;
    return h;
}

static const char *angielski(uint32_t h)
{
    uint32_t od = 0, do_ = k1_angielski_n;
    while (od < do_) {
        uint32_t s = od + (do_ - od) / 2;
        if (k1_angielski[s].skrot == h)
            return k1_angielski_teksty + k1_angielski[s].gdzie;
        if (k1_angielski[s].skrot < h)
            od = s + 1;
        else
            do_ = s;
    }
    return NULL;
}

const char *k1_t(const char *polski)
{
    const char *en;
    if (jezyk == K1_JEZYK_POLSKI || polski == NULL || polski[0] == '\0')
        return polski;
    en = angielski(skrot(2166136261u, polski));
    return en != NULL ? en : polski;
}

const char *k1_tk(const char *kontekst, const char *polski)
{
    const char *en;
    if (jezyk == K1_JEZYK_POLSKI)
        return polski;
    en = angielski(skrot((skrot(2166136261u, kontekst) ^ 4u) * 16777619u, polski));
    return en != NULL ? en : polski;
}

const char *k1_t_nazwa(const char *wlasna, const char *domyslna)
{
    return wlasna[0] != '\0' && strcmp(wlasna, domyslna) != 0 ? wlasna : k1_t(domyslna);
}

/* The short words Polish has and English does not. */
static int polskie_slowo(const char *t)
{
    static const char *const slowa[] = { " z ", " i ", " w ", " o ", " od ", " na ", " po ", " nie ", " lub ", " jest ", " dla " };
    for (size_t i = 0; i < sizeof slowa / sizeof slowa[0]; i++)
        if (strstr(t, slowa[i]) != NULL)
            return 1;
    return 0;
}

int k1_jezyk_angielski_tekst(const char *t)
{
    if (jezyk == K1_JEZYK_POLSKI || t == NULL)
        return 0;
    for (uint32_t i = 0; i < k1_angielski_n; i++)
        if (strcmp(k1_angielski_teksty + k1_angielski[i].gdzie, t) == 0)
            return 1;
    return 0;
}

int k1_jezyk_polski_tekst(const char *t)
{
    const char *en;
    if (jezyk == K1_JEZYK_POLSKI || t == NULL)
        return 0;
    for (const char *z = t; z[0] != '\0' && z[1] != '\0'; z++) /* UTF-8 of ą ć ę ł ń ó ś ź ż and the capitals */
        if ((z[0] == '\xc4' && strchr("\x84\x85\x86\x87\x98\x99", z[1]) != NULL) ||
            (z[0] == '\xc5' && strchr("\x81\x82\x83\x84\x9a\x9b\xb9\xba\xbb\xbc", z[1]) != NULL) ||
            (z[0] == '\xc3' && (z[1] == '\x93' || z[1] == '\xb3')))
            return 1;
    if (polskie_slowo(t))
        return 1;
    en = angielski(skrot(2166136261u, t));
    return en != NULL && strcmp(en, t) != 0;
}

char k1_znak_dziesietny(void)
{
    return jezyk == K1_JEZYK_ANGIELSKI ? '.' : ',';
}

char k1_znak_tysiecy(void)
{
    return jezyk == K1_JEZYK_ANGIELSKI ? ',' : ' ';
}

const char *k1_odmiana_pl(long n, const char *jeden, const char *kilka, const char *wiele)
{
    long d = n < 0 ? -n : n;
    if (d == 1)
        return jeden;
    return d % 10 >= 2 && d % 10 <= 4 && (d % 100 < 12 || d % 100 > 14) ? kilka : wiele;
}

const char *k1_odmiana(long n, const char *jeden, const char *kilka, const char *wiele)
{
    if (jezyk == K1_JEZYK_ANGIELSKI)
        return k1_t(n == 1 || n == -1 ? jeden : wiele);
    return k1_odmiana_pl(n, jeden, kilka, wiele);
}
