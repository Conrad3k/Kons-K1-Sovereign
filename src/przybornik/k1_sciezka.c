/* K1 przybornik — the path of a folder in one line (k1_sciezka.h). */
#include <string.h>

#include "k1_sciezka.h"

#define DALEJ "  \xe2\x80\xba  " /* › */
#define RESZTA "\xe2\x80\xa6"    /* … */

/* `s` at the end of `t`, after "›" when something stands there; 0 — no room. */
static int dopisz(char t[K1_SCIEZKA_BAJTY], const char *s)
{
    size_t dl = strlen(t), p = dl == 0 ? 0 : sizeof DALEJ - 1, l = strlen(s);
    if (dl + p + l >= K1_SCIEZKA_BAJTY)
        return 0;
    memcpy(t + dl, DALEJ, p);
    memcpy(t + dl + p, s, l + 1);
    return 1;
}

/* The place (`z_miejscem`), "…" and the last `ile` folders — or all the names when `ile` is n. */
static int zloz(const char *const *nazwy, int n, int ile, int z_miejscem, char t[K1_SCIEZKA_BAJTY])
{
    int dobrze = 1;
    t[0] = '\0';
    if (ile < n) {
        if (z_miejscem)
            dobrze = dopisz(t, nazwy[n - 1]);
        if (!z_miejscem || ile < n - 1)
            dobrze = dobrze && dopisz(t, RESZTA);
    }
    for (int i = ile - 1; i >= 0 && dobrze; i--)
        dobrze = dopisz(t, nazwy[i]);
    return dobrze;
}

void k1_sciezka_tekst(const char *const *nazwy, int n, enum k1_cz cz, int32_t szer, char t[K1_SCIEZKA_BAJTY])
{
    t[0] = '\0';
    if (n <= 0 || (zloz(nazwy, n, n, 1, t) && k1_tekst_szer(cz, t) <= szer))
        return;
    for (int ile = n - 2; ile >= 1; ile--)
        if (zloz(nazwy, n, ile, 1, t) && k1_tekst_szer(cz, t) <= szer)
            return;
    if (!zloz(nazwy, n, 1, 0, t))
        t[0] = '\0';
}
