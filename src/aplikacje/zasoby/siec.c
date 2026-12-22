/* K1 Zasoby — the network panel (0.24.0, the owner's wish of 2026-12-18): how much K1 downloads and sends over the last
 * minute (all its cards — the sessions' traffic goes through nadzorca, so it is in), the link K1 is connected through
 * (a cable or Wi-Fi, its speed) and how much of that link the busier way uses — the badge's percent. From nadzorca's
 * ZASOBY_SIEC once a second (k1_siec_pomiar.h). Part of Zasoby (zasoby.h). */
#include <stdio.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "k1_siec_pomiar.h"
#include "zasoby.h"

static int32_t pobieranie[PROBKI], wysylanie[PROBKI]; /* KiB/s */
static int32_t mbps, lacze;                          /* ZASOBY_SIEC c, d */
static int probek, zalogowane;

static void probka(int32_t *tab, int32_t v)
{
    memmove(tab, tab + 1, (PROBKI - 1) * sizeof *tab);
    tab[PROBKI - 1] = v;
}

void siec_dane(const struct k1_komunikat *k)
{
    probka(pobieranie, k->a);
    probka(wysylanie, k->b);
    if (probek < PROBKI)
        probek++;
    mbps = k->c, lacze = k->d;
    if (!zalogowane) { /* once: the tests read it */
        zalogowane = 1;
        k1_log(TAG, "sieć: pobieranie %d KiB/s, wysyłanie %d KiB/s, łącze %d Mb/s (%s)", (int)k->a, (int)k->b, (int)k->c,
               k->d == K1_SIEC_LACZE_WIFI ? "Wi-Fi" : k->d == K1_SIEC_LACZE_KABEL ? "kabel" : "brak");
    }
}

int32_t siec_promile(void)
{
    return probek ? k1_siec_promile(pobieranie[PROBKI - 1], wysylanie[PROBKI - 1], mbps) : -1;
}

/* KiB/s as "40 KB/s" or "1,2 MB/s". */
static void predkosc(char *buf, size_t n, int32_t kibs)
{
    char a[24];
    if (kibs < 1000) {
        snprintf(buf, n, "%d KB/s", (int)kibs);
        return;
    }
    k1_dziesietne(a, sizeof a, ((long)kibs * 10 + 512) / 1024);
    snprintf(buf, n, "%s MB/s", a);
}

/* The link: "Kabel, 1000 Mb/s", "Wi-Fi", "Brak połączenia". */
void siec_opis(char *buf, size_t n)
{
    const char *r = lacze == K1_SIEC_LACZE_WIFI ? "Wi-Fi" : T("Kabel");
    if (!probek)
        snprintf(buf, n, T("Zbieram dane…"));
    else if (lacze == K1_SIEC_LACZE_BRAK)
        snprintf(buf, n, T("Brak połączenia"));
    else if (mbps > 0)
        snprintf(buf, n, "%s, %d Mb/s", r, (int)mbps);
    else
        snprintf(buf, n, "%s", r);
}

/* The chart's top: the highest of the minute, up to 1, 2 or 5 × 10ⁿ KiB/s, at least 64 KiB/s. */
static int32_t skala(void)
{
    int32_t maks = 64, krok = 1;
    for (int i = PROBKI - probek; i < PROBKI; i++)
        maks = pobieranie[i] > maks ? pobieranie[i] : wysylanie[i] > maks ? wysylanie[i] : maks;
    while (krok <= K1_SIEC_KIBS_MAKS / 10) {
        if (maks <= krok)
            return krok;
        if (maks <= 2 * krok)
            return 2 * krok;
        if (maks <= 5 * krok)
            return 5 * krok;
        krok *= 10;
    }
    return K1_SIEC_KIBS_MAKS;
}

static void legenda(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, uint32_t kolor, const char *t)
{
    k1_kolo(o, (float)x + 4, (float)y - 5, 4, k1_kolor(kolor, 255));
    k1_tekst(o, K1_CZ_MALA, x + 14, y, t, k1_kolor(m->tekst2, 255), 0);
}

void rysuj_siec(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    char a[32], b[32], buf[64];
    int32_t s = skala();
    predkosc(a, sizeof a, probek ? pobieranie[PROBKI - 1] : 0);
    predkosc(b, sizeof b, probek ? wysylanie[PROBKI - 1] : 0);
    naglowek(o, m, y, T("Ruch"), "");
    k1_tekst(o, K1_CZ_MALA, PANEL_X + k1_tekst_szer(K1_CZ_TEKST_MOCNA, T("Ruch")) + 10, y + 16, T("ostatnia minuta"),
             k1_kolor(m->tekst3, 255), 0);
    snprintf(buf, sizeof buf, T("pobieranie %s"), a);
    legenda(o, m, PANEL_X, y + 39, m->akcent, buf);
    snprintf(buf, sizeof buf, T("wysyłanie %s"), b);
    legenda(o, m, PANEL_X + 220, y + 39, m->tekst2, buf);
    zmienna(PANEL_X, y + 26, PANEL_W, 20, "Sieć teraz");
    y += 48;
    ramka_wykresu(o, m, PANEL_X, y, PANEL_W, WYKRES_H);
    zmienna(PANEL_X, y - 2, PANEL_W, WYKRES_H + 4, "Wykres sieci");
    if (probek < 2) {
        brak(o, m, PANEL_X, y, WYKRES_H, T("Zbieram dane…"));
    } else {
        linia(o, PANEL_X, y, PANEL_W, WYKRES_H, wysylanie, probek, s, m->tekst2, 0);
        linia(o, PANEL_X, y, PANEL_W, WYKRES_H, pobieranie, probek, s, m->akcent, 1);
        predkosc(a, sizeof a, s);
        k1_tekst(o, K1_CZ_MALA, PANEL_X + PANEL_W - 8 - k1_tekst_szer(K1_CZ_MALA, a), y + 18, a, k1_kolor(m->tekst3, 255), 0);
    }
    y += WYKRES_H + 16;
    zmienna(PANEL_X, y, PANEL_W, 48, "Łącze teraz");
    siec_opis(buf, sizeof buf);
    wiersz_opisu(o, m, y, T("Łącze"), buf);
    y += 24;
    procent_tekst(a, sizeof a, siec_promile());
    wiersz_opisu(o, m, y, T("Wykorzystanie łącza"), siec_promile() >= 0 ? a : T("nieznane"));
    y += 32;
    k1_tekst(o, K1_CZ_MALA, PANEL_X, y + 16, T("Cały ruch K1, także sesji przeglądarki i aplikacji ze Sklepu."),
             k1_kolor(m->tekst3, 255), PANEL_W);
}
