/* K1 — host test of gui's list of notifications (0.32.0, src/gui/powiad_lista.c): the order, what goes when there are too
 * many, what shows on the screen and for how long, a zone that ends. */
#include <stdio.h>
#include <string.h>

#include "k1_test_host.h"
#include "powiad_lista.h"

static struct powiad_lista l;
static struct powiad_wypadlo w;

static void dodaj(int skad, uint32_t nr, double do_kiedy)
{
    struct powiad p = { .skad = skad, .nr = nr, .do_kiedy = do_kiedy, .nowe = 1 };
    snprintf(p.t.tytul, sizeof p.t.tytul, "%d/%u", skad, nr);
    powiad_dodaj(&l, &p, &w);
}

static int na_ekranie(int a, uint32_t anr, int b, uint32_t bnr, int c, uint32_t cnr)
{
    const struct powiad_wypadlo x[3] = { { a, anr }, { b, bnr }, { c, cnr } };
    int idx[POWIAD_PIGULEK], n = powiad_na_ekranie(&l, idx), dobrze = 1;
    for (int i = 0; i < 3; i++)
        dobrze &= x[i].skad < 0 ? n <= i : i < n && l.p[idx[i]].skad == x[i].skad && l.p[idx[i]].nr == x[i].nr;
    return dobrze;
}

static void kolejnosc(void)
{
    memset(&l, 0, sizeof l);
    dodaj(2, 1, 10), dodaj(2, 2, 11), dodaj(3, 1, 12);
    EXPECT(l.n == 3 && l.p[0].skad == 3 && l.p[1].nr == 2 && l.p[2].nr == 1 && w.nr == 0);
    dodaj(2, 1, 13); /* the same number again: one, on top */
    EXPECT(l.n == 3 && l.p[0].skad == 2 && l.p[0].nr == 1 && w.nr == 0);
    EXPECT(na_ekranie(2, 1, 3, 1, 2, 2) && powiad_nastepny(&l) == 11);
    EXPECT(powiad_szukaj(&l, 3, 1) == 1 && powiad_szukaj(&l, 3, 2) == -1);
    powiad_usun(&l, 1), powiad_usun(&l, 7), powiad_usun(&l, -1);
    EXPECT(l.n == 2 && powiad_szukaj(&l, 3, 1) == -1);
}

static void ekran(void)
{
    memset(&l, 0, sizeof l);
    dodaj(POWIAD_OD_K1, 1, 8);
    for (uint32_t i = 1; i <= 4; i++)
        dodaj(2, i, 8 + i);
    EXPECT(na_ekranie(2, 4, 2, 3, POWIAD_OD_K1, 1)); /* a page does not push K1's own from the screen */
    dodaj(2, 5, 0); /* "Nie przeszkadzać": under the bell only */
    EXPECT(na_ekranie(2, 4, 2, 3, POWIAD_OD_K1, 1) && powiad_nowych(&l) == 6);
    EXPECT(powiad_po_czasie(&l, 7.9) == 0 && powiad_po_czasie(&l, 8) == 1 && na_ekranie(2, 4, 2, 3, -1, 0));
    powiad_przedluz(&l, 11.5);
    EXPECT(powiad_nastepny(&l) == 11.5 && powiad_po_czasie(&l, 11.2) == 0);
    EXPECT(powiad_po_czasie(&l, 12) == 1 && powiad_nastepny(&l) == 0 && na_ekranie(-1, 0, -1, 0, -1, 0) && l.n == 6);
    dodaj(2, 6, 20);
    powiad_zdejmij(&l);
    EXPECT(na_ekranie(-1, 0, -1, 0, -1, 0) && powiad_nowych(&l) == 7);
    powiad_widziane(&l);
    EXPECT(powiad_nowych(&l) == 0 && l.n == 7);
}

static void za_duzo(void)
{
    memset(&l, 0, sizeof l);
    dodaj(POWIAD_OD_K1, 1, 0);
    dodaj(3, 9, 0);
    for (uint32_t i = 1; i <= POWIAD_ZE_STREFY; i++)
        dodaj(2, i, 0);
    EXPECT(w.nr == 0 && l.n == POWIAD_ZE_STREFY + 2);
    dodaj(2, 100, 0); /* one zone's own oldest goes */
    EXPECT(w.skad == 2 && w.nr == 1 && l.n == POWIAD_ZE_STREFY + 2 && powiad_szukaj(&l, 3, 9) >= 0);
    for (uint32_t i = 1; l.n < POWIAD_MAKS; i++)
        dodaj(4, i, 0);
    dodaj(5, 1, 0); /* a full list: the oldest of the zones, K1's stays */
    EXPECT(w.skad == 3 && w.nr == 9 && l.n == POWIAD_MAKS && powiad_szukaj(&l, POWIAD_OD_K1, 1) >= 0);
    dodaj(POWIAD_OD_K1, 1, 5); /* K1's once more: nothing else goes */
    EXPECT(w.nr == 0 && l.n == POWIAD_MAKS && l.p[0].skad == POWIAD_OD_K1);
}

static void koniec(void)
{
    memset(&l, 0, sizeof l);
    dodaj(2, 1, 9), dodaj(4, 1, 9), dodaj(2, 2, 9), dodaj(4, 2, 0);
    powiad_koniec_strefy(&l, 2, 0);
    EXPECT(l.n == 4 && l.p[1].nr == 0 && l.p[3].nr == 0 && powiad_szukaj(&l, 4, 1) == 2);
    dodaj(2, 1, 9); /* its next start counts from 1 again: a new one */
    EXPECT(l.n == 5);
    powiad_koniec_strefy(&l, 4, 1);
    EXPECT(l.n == 3 && powiad_szukaj(&l, 4, 1) == -1 && powiad_szukaj(&l, 4, 0) == -1);
}

int main(void)
{
    kolejnosc();
    ekran();
    za_duzo();
    koniec();
    return K1_TEST_KONIEC("test_powiad_lista");
}
