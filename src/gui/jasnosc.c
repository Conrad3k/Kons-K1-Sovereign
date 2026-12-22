/* K1 gui — the screen's brightness on the top bar (0.23.0, ADR 0092): the sun in the bar's pill (only when the screen
 * has a backlight: K1_UST_JASNOSC > 0 from ekran) and its popover "Jasność" — the slider sets the brightness (USTAW to
 * ekran, which writes the backlight and sends the brightness to everyone, Ustawienia too). The brightness keys are
 * ekran's own (its pill): nothing of them comes here. */
#include <stdio.h>

#include "gui.h"
#include "k1_jezyk.h"
#include "k1_log.h"

enum { C_SUWAK = 0 };
#define P 16
#define IK_X (MARG + P)     /* the sun before the slider */
#define SUW_X (MARG + P + 36) /* the slider's track */
#define SUW_W (JASNOSC_OKIENKO_SZER - 2 * P - 36 - 52)
#define SUW_Y (MARG + 66)

static int hover = -1, wcisniete = -1;
static int32_t przesuwana; /* the brightness while the slider is held (ekran's answer may come a moment later); 0: none */

static int32_t teraz(void)
{
    return przesuwana > 0 ? przesuwana : k.ustawienia[K1_UST_JASNOSC];
}

int32_t jasnosc_szer(void)
{
    return k.ustawienia[K1_UST_JASNOSC] > 0 ? SIEC_KOMORKA : 0;
}

void jasnosc_na_pasku(struct k1_obraz *o, int32_t x, uint32_t krem)
{
    k1_ikona(o, K1_IK_JASNOSC, (float)x + 8, 8, 16, krem);
}

void jasnosc_okienko(struct k1_obraz *o, const struct k1_motyw *m)
{
    char proc[16];
    k1_tekst(o, K1_CZ_TEKST_MOCNA, MARG + P, MARG + 30, T("Jasność"), k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, MARG + JASNOSC_OKIENKO_SZER - P - k1_tekst_szer(K1_CZ_MALA, T("Ekran")), MARG + 30, T("Ekran"),
             k1_kolor(m->tekst2, 255), 0);
    k1_ikona(o, K1_IK_JASNOSC, IK_X, SUW_Y - 11, 22, k1_kolor(m->tekst, 255));
    k1_suwak(o, m, SUW_X, SUW_Y, SUW_W, teraz(), 100, 0, hover == C_SUWAK || wcisniete == C_SUWAK);
    k1_el(K1_EL_PRZYCISK, "Jasność", SUW_X, SUW_Y - 12, SUW_W, 24, 0);
    snprintf(proc, sizeof proc, "%d %%", (int)teraz());
    k1_tekst(o, K1_CZ_MALA_MOCNA, MARG + JASNOSC_OKIENKO_SZER - P - k1_tekst_szer(K1_CZ_MALA_MOCNA, proc), SUW_Y + 5,
             proc, k1_kolor(m->tekst, 255), 0);
    k1_el(K1_EL_ZMIENNE, "Procent jasności", MARG + JASNOSC_OKIENKO_SZER - P - 44, SUW_Y - 12, 44, 24, 0);
}

/* The slider under x: the brightness (never below K1_JASNOSC_MIN: never a dark screen) to ekran. */
static void suwak_do(int32_t x)
{
    int v = k1_suwak_wartosc(SUW_X, SUW_W, x, 100);
    v = v < K1_JASNOSC_MIN ? K1_JASNOSC_MIN : v;
    if (v == teraz())
        return;
    przesuwana = v;
    k1_wyslij(&k, k1_komunikat_nowy(K1_KOM_USTAW, 0, K1_UST_JASNOSC, v, 0, 0, 0));
    okienko_paska.brudna = 1;
}

void jasnosc_okienko_wskaznik(const struct k1_komunikat *m)
{
    int c = m->c != K1_WSK_WYJSCIE && m->a >= SUW_X - 10 && m->a <= SUW_X + SUW_W + 10 && m->b >= SUW_Y - 12 &&
                    m->b <= SUW_Y + 12
                ? C_SUWAK
                : -1;
    if (c != hover) {
        hover = c;
        okienko_paska.brudna = 1;
    }
    if (m->d != K1_PRZYCISK_LEWY && m->c != K1_WSK_RUCH)
        return;
    if (m->c == K1_WSK_WCISNIECIE) {
        wcisniete = c;
        if (c == C_SUWAK)
            suwak_do(m->a);
    } else if (m->c == K1_WSK_RUCH && wcisniete == C_SUWAK) {
        suwak_do(m->a);
    } else if (m->c == K1_WSK_PUSZCZENIE) {
        if (wcisniete == C_SUWAK)
            k1_log(TAG, "jasność: %d%% (suwak)", (int)teraz());
        wcisniete = -1;
        przesuwana = 0;
        okienko_paska.brudna = 1;
    }
}

void jasnosc_okienko_otwarte(int tak)
{
    hover = wcisniete = -1;
    przesuwana = 0;
    if (tak)
        k1_log(TAG, "okienko jasności: %d%%", (int)k.ustawienia[K1_UST_JASNOSC]);
}
