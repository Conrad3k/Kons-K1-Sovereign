/* K1 gui — the bell on the top bar and its popover "Powiadomienia" (0.32.0, ADR 0128): every notification that came and was
 * not closed, the newest first — where it is from, when, its title and a line of it; × on the one under the pointer,
 * "Wyczyść" for all, and the switch "Nie przeszkadzać". A terracotta dot on the bell: there are some the user has not seen.
 * Opening the list makes them seen and takes the pills from the screen. The bell goes with the switch in Ustawienia. */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_przewijane.h"
#include "powiadomienia.h"

#define SZER DZWONEK_OKIENKO_SZER
#define PAD 16
#define LISTA_Y 60
#define WIERSZ 82     /* a row of 76 px and the gap under it */
#define WIERSZ_H 76
#define WIDAC 4       /* rows at once; the rest scrolls */
#define PUSTO_H 48
#define STOPKA 66     /* a line, "Nie przeszkadzać" */

enum { C_BRAK = -1, C_WYCZYSC = 0, C_CISZA, C_WIERSZ, C_KRZYZYK = C_WIERSZ + POWIAD_MAKS };

static struct k1_przewijane lista;
static int otwarte, najechane = C_BRAK;
static int32_t wys_teraz;

/* ---- the bell ---- */

int32_t dzwonek_szer(void)
{
    return powiad_wylaczone() ? 0 : SIEC_KOMORKA;
}

void dzwonek_na_pasku(struct k1_obraz *o, int32_t x, uint32_t krem)
{
    static int zalogowany = -1, x_zalogowane;
    int cisza = powiad_cisza(), nowe = powiad_nowych(&powiadomienia), stan = nowe * 2 + cisza;
    k1_ikona(o, cisza ? K1_IK_DZWONEK_CISZA : K1_IK_DZWONEK, (float)x + 8, 8, 16, cisza ? k1_kolor(K1_KREM, 130) : krem);
    if (nowe > 0)
        k1_kolo(o, (float)x + 20, 12, 2.6f, k1_kolor(K1_TERAKOTA, 255));
    if (stan == zalogowany && x == x_zalogowane)
        return;
    k1_log(TAG, "dzwonek: nowych %d%s (ikona w %d,8)", nowe, cisza ? ", nie przeszkadzać" : "", (int)x + 8);
    zalogowany = stan;
    x_zalogowane = x;
}

/* ---- the popover ---- */

static int32_t lista_wys(void)
{
    int n = powiadomienia.n;
    return n == 0 ? PUSTO_H : (n > WIDAC ? WIDAC : n) * WIERSZ;
}

int32_t dzwonek_okienko_wys(void)
{
    return LISTA_Y + lista_wys() + STOPKA;
}

/* The list's place now; its rows are narrower beside the scroll bar. */
static int32_t uloz(void)
{
    int32_t w = SZER - 16 - (powiadomienia.n > WIDAC ? 6 : 0);
    k1_przewijane_ustaw(&lista, MARG + 8, MARG + LISTA_Y, w, lista_wys(), powiadomienia.n * WIERSZ);
    return w;
}

void dzwonek_zmiana(void)
{
    int32_t wys = dzwonek_okienko_wys();
    if (!otwarte)
        return;
    powiad_widziane(&powiadomienia); /* it came while the user looks at the list */
    najechane = C_BRAK;
    okienko_paska.brudna = 1;
    if (wys != wys_teraz)
        okienko_paska_wysokosc();
    wys_teraz = wys;
}

static void wiersz(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t w)
{
    const int32_t x = MARG + 8, y = i * WIERSZ - lista.przes;
    const int krzyz = najechane == C_KRZYZYK + i, ja = krzyz || najechane == C_WIERSZ + i;
    struct powiad_slowa s;
    char el[32];
    powiad_slowa(&powiadomienia.p[i], &s);
    if (ja) /* × where the time was */
        s.czas[0] = '\0';
    k1_zaokraglony(o, (float)x, (float)y, (float)w, WIERSZ_H, 10, k1_kolor(ja && !krzyz ? m->najechanie : m->pole, 255));
    k1_obrys(o, (float)x, (float)y, (float)w, WIERSZ_H, 10, 1, k1_kolor(m->tekst, 20));
    powiad_naglowek(o, m, &s, x + 12, y + 23, x + w - 12 - (ja ? 28 : 0));
    k1_tekst(o, K1_CZ_MALA_MOCNA, x + 12, y + 45, s.tytul, k1_kolor(m->tekst, 255), w - 24);
    k1_tekst(o, K1_CZ_MALA, x + 12, y + 63, s.krotko, k1_kolor(m->tekst2, 255), w - 24);
    snprintf(el, sizeof el, "Na liście %d", i + 1); /* k1: opis ekranu — never the text */
    k1_el(K1_EL_PRZYCISK, el, x, y, w, WIERSZ_H, 0);
    if (!ja)
        return;
    if (krzyz)
        k1_zaokraglony(o, (float)(x + w - 34), (float)y + 6, 28, 28, 8, k1_kolor(m->najechanie, 255));
    k1_ikona(o, K1_IK_ZAMKNIJ, (float)(x + w - 28), (float)y + 12, 16, k1_kolor(m->tekst2, 255));
    k1_el(K1_EL_PRZYCISK, "Zamknij", x + w - 34, y + 6, 28, 28, 0); /* k1: opis ekranu */
}

void dzwonek_okienko(struct k1_obraz *o, const struct k1_motyw *m)
{
    const char *wyczysc = T("Wyczyść");
    int32_t w = uloz(), dol = MARG + dzwonek_okienko_wys(), ww = k1_tekst_szer(K1_CZ_MALA_MOCNA, wyczysc);
    k1_tekst(o, K1_CZ_TYTUL, MARG + PAD, MARG + 42, T("Powiadomienia"), k1_kolor(m->tekst, 255), 0);
    if (powiadomienia.n > 0) {
        k1_tekst(o, K1_CZ_MALA_MOCNA, MARG + SZER - PAD - ww, MARG + 40, wyczysc,
                 k1_kolor(najechane == C_WYCZYSC ? m->tekst : m->akcent_tekst, 255), 0);
        /* k1: opis ekranu */
        k1_el(K1_EL_PRZYCISK, "Wyczyść", MARG + SZER - PAD - ww - 8, MARG + 22, ww + 16, 28, 0);
        struct k1_obraz l = k1_przewijane_poczatek(o, &lista);
        for (int i = 0; i < powiadomienia.n; i++)
            if ((i + 1) * WIERSZ > lista.przes && i * WIERSZ < lista.przes + lista.wys)
                wiersz(&l, m, i, w);
        k1_przewijane_koniec(o, m, &lista);
    } else {
        k1_tekst(o, K1_CZ_MALA, MARG + PAD, MARG + LISTA_Y + 24, T("Brak powiadomień"), k1_kolor(m->tekst2, 255), 0);
    }
    k1_prostokat(o, MARG + PAD, dol - 58, SZER - 2 * PAD, 1, k1_kolor(m->linia, 255));
    if (najechane == C_CISZA)
        k1_zaokraglony(o, MARG + 8, (float)dol - 49, SZER - 16, 40, 8, k1_kolor(m->najechanie, 255));
    k1_ikona(o, K1_IK_SEN, MARG + PAD, (float)dol - 39, 20, k1_kolor(m->tekst, 255));
    k1_tekst(o, K1_CZ_TEKST, MARG + PAD + 30, dol - 24, T("Nie przeszkadzać"), k1_kolor(m->tekst, 255), SZER - 2 * PAD - 80);
    k1_przelacznik(o, m, MARG + SZER - PAD - 36, dol - 39, powiad_cisza(), 0);
    /* k1: opis ekranu */
    k1_el(K1_EL_PRZYCISK, "Nie przeszkadzać", MARG + 8, dol - 49, SZER - 16, 40, powiad_cisza() ? K1_EL_WYBRANY : 0);
}

void dzwonek_okienko_otwarte(int tak)
{
    otwarte = tak;
    najechane = C_BRAK;
    lista.przes = lista.reszta = 0;
    wys_teraz = dzwonek_okienko_wys();
    if (!tak)
        return;
    k1_log(TAG, "okienko powiadomień: %d, nowych %d", powiadomienia.n, powiad_nowych(&powiadomienia));
    powiad_widziane(&powiadomienia);
    powiad_zdejmij(&powiadomienia);
    pigulki_zmiana();
}

void dzwonek_przewin(const struct k1_komunikat *m)
{
    uloz();
    if (otwarte && k1_przewijane_ruch(&lista, m->d, WIERSZ)) {
        najechane = C_BRAK;
        okienko_paska.brudna = 1;
    }
}

static int pod(int32_t x, int32_t y)
{
    int32_t w = uloz(), dol = MARG + dzwonek_okienko_wys(), ly = k1_przewijane_y(&lista, y), i = ly / WIERSZ;
    int32_t ww = k1_tekst_szer(K1_CZ_MALA_MOCNA, T("Wyczyść"));
    if (x < MARG + 8 || x >= MARG + SZER - 8)
        return C_BRAK;
    if (y >= dol - 49 && y < dol - 9)
        return C_CISZA;
    if (powiadomienia.n > 0 && y >= MARG + 22 && y < MARG + 50 && x >= MARG + SZER - PAD - ww - 8)
        return C_WYCZYSC;
    if (ly < 0 || i >= powiadomienia.n || ly % WIERSZ >= WIERSZ_H || x >= MARG + 8 + w)
        return C_BRAK;
    return (x >= MARG + 8 + w - 34 && ly % WIERSZ < 34 ? C_KRZYZYK : C_WIERSZ) + i;
}

void dzwonek_okienko_wskaznik(const struct k1_komunikat *m)
{
    int c = m->c == K1_WSK_WYJSCIE ? C_BRAK : pod(m->a, m->b);
    if (c != najechane) {
        najechane = c;
        okienko_paska.brudna = 1;
    }
    if (c == C_BRAK || m->c != K1_WSK_PUSZCZENIE || m->d != K1_PRZYCISK_LEWY)
        return;
    if (c == C_WYCZYSC) {
        powiad_zamknij_wszystkie();
    } else if (c == C_CISZA) {
        k1_log(TAG, "okienko powiadomień: nie przeszkadzać — %s", powiad_cisza() ? "wyłączone" : "włączone");
        k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_USTAW, 0, K1_UST_POWIADOMIENIA,
                                        k.ustawienia[K1_UST_POWIADOMIENIA] ^ K1_POWIAD_CISZA, 0, 0, 0));
    } else if (c >= C_KRZYZYK) {
        powiad_zamknij(c - C_KRZYZYK);
    } else {
        okienko_paska_zamknij();
        powiad_kliknij(c - C_WIERSZ);
    }
}
