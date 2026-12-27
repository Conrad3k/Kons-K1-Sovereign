/* K1 Ustawienia — Powiadomienia (0.32.0, ADR 0128): the switch of all of them, "Nie przeszkadzać", and what may show one: a
 * new version of K1, each zone whose program may (K1_STREFY_Z_POWIADOMIENIAMI — the browser's sessions; an application from
 * the Sklep, 0.32.4, while it is installed: "Ma dostęp do" on its card says it before). Two settings of
 * ekran (K1_UST_POWIADOMIENIA, K1_UST_POWIAD_STREFY) that gui obeys (gui/powiadomienia.c). Bank and Prywatna wait for the
 * user's switch: whoever looks at the screen reads what a page says there. Part of Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_uslugi.h"
#include "ustawienia.h"

#define W (apl.szer - TRESC_X - 24)
#define WIERSZ_H 46
#define KROK 52
#define CISZA_Y (K1_OKNO_TYTUL + 84)
#define ZRODLA_Y (CISZA_Y + 88)

enum { R_WSZYSTKIE = 0, R_CISZA, R_WERSJA, R_STREFA }; /* + the zone's number */

static int hover = -1;

static int32_t ust(void)
{
    return apl.k.ustawienia[K1_UST_POWIADOMIENIA];
}

static int ze_sklepu(int nr)
{
    return k1_strefa(nr)->zrodlo == K1_OBRAZ_SKLEP;
}

/* The zones on the list, in their order (without the test zone); how many. */
static int zrodla(int nr[K1_STREFY_MAKS])
{
    int n = 0;
    for (int i = 1; i <= K1_STREFY_MAKS; i++)
        if (i != K1_STREFA_PROBNA && (K1_STREFY_Z_POWIADOMIENIAMI >> (i - 1) & 1) && (!ze_sklepu(i) || sklep_ust_jest(i)))
            nr[n++] = i;
    return n;
}

struct wiersz {
    int32_t y;
    enum k1_ikona ikona;
    unsigned kropka; /* 0: none */
    const char *tytul, *opis, *el;
    int wlaczony;
};

static void wiersz(struct k1_obraz *o, const struct k1_motyw *m, const struct wiersz *w, int najechany)
{
    int32_t x = TRESC_X, tx = x + 46;
    int nic = (ust() & K1_POWIAD_WYL) != 0;
    k1_zaokraglony(o, (float)x, (float)w->y, (float)W, WIERSZ_H, 10, k1_kolor(najechany && !nic ? m->najechanie : m->pole, 255));
    k1_obrys(o, (float)x, (float)w->y, (float)W, WIERSZ_H, 10, 1, k1_kolor(m->tekst, 20));
    k1_ikona(o, w->ikona, (float)x + 14, (float)w->y + 13, 20, k1_kolor(nic ? m->tekst3 : m->tekst, 255));
    if (w->kropka) {
        k1_kolo(o, (float)tx + 4, (float)w->y + 15, 4, k1_kolor(w->kropka, 255));
        tx += 15;
    }
    k1_tekst(o, K1_CZ_TEKST, tx, w->y + 20, w->tytul, k1_kolor(nic ? m->tekst3 : m->tekst, 255), x + W - 64 - tx);
    k1_tekst(o, K1_CZ_MALA, x + 46, w->y + 37, w->opis, k1_kolor(nic ? m->tekst3 : m->tekst2, 255), W - 110);
    k1_przelacznik(o, m, x + W - 14 - 36, w->y + 13, w->wlaczony, nic);
    k1_el(K1_EL_PRZYCISK, w->el, x, w->y, W, WIERSZ_H, (w->wlaczony ? K1_EL_WYBRANY : 0) | (nic ? K1_EL_NIEDOSTEPNY : 0));
}

void powiad_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    int nr[K1_STREFY_MAKS], n = zrodla(nr), wl = !(ust() & K1_POWIAD_WYL);
    int32_t strefy = k1_powiad_strefy(apl.k.ustawienia[K1_UST_POWIAD_STREFY]), y = ZRODLA_Y;
    struct wiersz w = { CISZA_Y, K1_IK_SEN, 0, T("Nie przeszkadzać"), T("Nic się nie pokazuje, dopóki tego nie wyłączysz"),
                        "Nie przeszkadzać", (ust() & K1_POWIAD_CISZA) != 0 }; /* k1: opis ekranu */
    naglowek(o, m, T("Powiadomienia"));
    k1_tekst(o, K1_CZ_MALA, TRESC_X, K1_OKNO_TYTUL + 64, T("Pokazują się w prawym górnym rogu ekranu."), k1_kolor(m->tekst2, 255),
             W - 60);
    k1_przelacznik(o, m, TRESC_X + W - 36, K1_OKNO_TYTUL + 24, wl, 0);
    /* k1: opis ekranu */
    k1_el(K1_EL_PRZYCISK, "Włącz powiadomienia", TRESC_X + W - 42, K1_OKNO_TYTUL + 18, 48, 32, wl ? K1_EL_WYBRANY : 0);
    wiersz(o, m, &w, hover == R_CISZA);
    k1_tekst(o, K1_CZ_MALA_MOCNA, TRESC_X, ZRODLA_Y - 12, T("Co może je pokazywać"), k1_kolor(m->tekst2, 255), 0);
    /* k1: opis ekranu — the last one */
    w = (struct wiersz){ y, K1_IK_AKTUALIZACJE, 0, T("Nowa wersja K1"), T("Gdy aktualizacja jest pobrana i czeka"), "Nowa wersja K1",
                         !(ust() & K1_POWIAD_BEZ_WERSJI) };
    wiersz(o, m, &w, hover == R_WERSJA);
    for (int i = 0; i < n; i++) {
        const struct k1_strefa_opis *z = k1_strefa(nr[i]);
        int moze = (strefy >> (nr[i] - 1)) & 1, od_razu = (K1_STREFY_POWIAD_OD_RAZU >> (nr[i] - 1)) & 1;
        const char *opis = ze_sklepu(nr[i]) ? T("Gdy ta aplikacja jest otwarta")
                           : moze || od_razu ? T("Strony, którym na to pozwolisz w Przeglądarce")
                                             : T("Wyłączone na start: treść widać na ekranie");
        char t[96], el[24];
        if (ze_sklepu(nr[i]))
            snprintf(t, sizeof t, "%s", k1_t(z->tytul));
        else
            snprintf(t, sizeof t, "%s · %s", k1_t(z->tytul), przegladarka_nazwa(nr[i]));
        snprintf(el, sizeof el, "Sesja %d", nr[i]); /* k1: opis ekranu — never the user's name for it */
        w = (struct wiersz){ y += KROK, (enum k1_ikona)z->ikona, z->kolor, t, opis, el, moze };
        wiersz(o, m, &w, hover == R_STREFA + nr[i]);
    }
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + KROK + 20, T("K1 zawsze pokazuje, skąd jest powiadomienie, a treści nigdzie nie zapisuje."),
             k1_kolor(m->tekst3, 255), W);
}

static int pod(int32_t x, int32_t y)
{
    int nr[K1_STREFY_MAKS], n = zrodla(nr), i;
    if (x >= TRESC_X + W - 42 && x < TRESC_X + W + 6 && y >= K1_OKNO_TYTUL + 18 && y < K1_OKNO_TYTUL + 50)
        return R_WSZYSTKIE;
    if (x < TRESC_X || x >= TRESC_X + W || (ust() & K1_POWIAD_WYL))
        return -1;
    if (y >= CISZA_Y && y < CISZA_Y + WIERSZ_H)
        return R_CISZA;
    i = (y - ZRODLA_Y) / KROK;
    if (y < ZRODLA_Y || i > n || (y - ZRODLA_Y) % KROK >= WIERSZ_H)
        return -1;
    return i == 0 ? R_WERSJA : R_STREFA + nr[i - 1];
}

int powiad_najechanie(int32_t x, int32_t y)
{
    int h = x < 0 ? -1 : pod(x, y), zmiana = h != hover;
    hover = h;
    return zmiana;
}

int powiad_klik(int32_t x, int32_t y)
{
    int c = pod(x, y), klucz = c > R_STREFA ? K1_UST_POWIAD_STREFY : K1_UST_POWIADOMIENIA;
    int32_t wartosc;
    if (c < 0)
        return 0;
    wartosc = apl.k.ustawienia[klucz] ^ (c > R_STREFA ? (int32_t)(1u << (c - R_STREFA - 1)) : c == R_WSZYSTKIE ? K1_POWIAD_WYL
                                         : c == R_CISZA ? K1_POWIAD_CISZA : K1_POWIAD_BEZ_WERSJI);
    k1_log(TAG, "zmiana ustawienia %d → %d", klucz, wartosc);
    k1_wyslij(&apl.k, k1_komunikat_nowy(K1_KOM_USTAW, 0, klucz, wartosc, 0, 0, 0));
    return 1;
}
