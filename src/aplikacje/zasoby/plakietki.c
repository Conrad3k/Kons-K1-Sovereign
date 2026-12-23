/* K1 Zasoby — the column of badges (0.24.0, the owner's wish of 2026-12-18): one badge per resource with its percent and,
 * under it, a line more (the cores, the memory, the link, the clock, the battery's state — on every badge, the owner's
 * wish of 2026-12-20; before only on the chosen one); the chosen badge's panel is drawn beside the column, under its title row with the device's name (0.24.1). A new resource is a row of K1_PLAKIETKI.
 * 0.24.2: a second graphics card is a badge too; with two cards their names are numbered (nazwa2).
 * Part of Zasoby (zasoby.h). */
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_opis_klient.h"
#include "modele.h"
#include "zasoby.h"

static int zawsze(void) { return 1; }

static const struct plakietka {
    const char *nazwa, *nazwa2; /* nazwa2: the name when the computer has two graphics cards (NULL: always nazwa) */
    int (*widoczna)(void);
    int32_t (*promile)(void); /* the badge's percent, -1 unknown */
    void (*opis)(char *buf, size_t n);
    void (*model)(char *buf, size_t n); /* 0.24.1: the device's name in the panel's title row, "" none */
    void (*panel)(struct k1_obraz *o, const struct k1_motyw *m, int32_t y);
} K1_PLAKIETKI[] = {
    { TS("Procesor"), NULL, zawsze, procesor_promile, procesor_opis, model_procesora, rysuj_procesor },
    { TS("Pamięć"), NULL, zawsze, pamiec_promile, pamiec_opis, pamiec_model, rysuj_pamiec },
    { TS("Sieć"), NULL, zawsze, siec_promile, siec_opis, siec_model, rysuj_siec },
    { TS("Karta graficzna"), TS("Karta graficzna 1"), zawsze, karta_promile, karta_opis, karta_model, rysuj_karte },
    { TS("Karta graficzna 2"), NULL, druga_jest, druga_promile, druga_opis, druga_model, rysuj_druga },
    { TS("Bateria"), NULL, bateria_jest, bateria_promile, bateria_opis, bateria_model, rysuj_baterie },
};
#define N_PLAKIETEK ((int)(sizeof K1_PLAKIETKI / sizeof K1_PLAKIETKI[0]))

int plakietka_widoczna(int nr)
{
    return nr >= 0 && nr < N_PLAKIETEK && K1_PLAKIETKI[nr].widoczna();
}

const char *plakietka_nazwa(int nr)
{
    return k1_t(K1_PLAKIETKI[nr].nazwa2 && karty_ile() >= 2 ? K1_PLAKIETKI[nr].nazwa2 : K1_PLAKIETKI[nr].nazwa);
}

/* The top of badge `nr` (the hidden ones take no place). */
static int32_t gora(int nr)
{
    int32_t y = GORA;
    for (int i = 0; i < nr; i++)
        if (plakietka_widoczna(i))
            y += PLAK_H + PLAK_ODSTEP;
    return y;
}

int plakietka_pod(int32_t x, int32_t y)
{
    if (x < MARG || x >= MARG + PLAK_W)
        return -1;
    for (int i = 0; i < N_PLAKIETEK; i++) {
        int32_t g = gora(i);
        if (plakietka_widoczna(i) && y >= g && y < g + PLAK_H)
            return i;
    }
    return -1;
}

static void rysuj_jedna(struct k1_obraz *o, const struct k1_motyw *m, int nr, int wybrana, int najechana)
{
    const struct plakietka *p = &K1_PLAKIETKI[nr];
    const char *nazwa_p = plakietka_nazwa(nr);
    int32_t y = gora(nr), bazowa = y + 26;
    char liczba[16], opis[64], nazwa[48];
    if (wybrana) {
        k1_zaokraglony(o, MARG, (float)y, PLAK_W, PLAK_H, 10, k1_kolor(m->pole, 255));
        k1_obrys(o, MARG, (float)y, PLAK_W, PLAK_H, 10, 1.0f, k1_kolor(m->tekst, 20));
        k1_zaokraglony(o, MARG + 6, (float)y + 16, 3, PLAK_H - 32, 1.5f, k1_kolor(m->akcent, 255));
    } else if (najechana) {
        k1_zaokraglony(o, MARG, (float)y, PLAK_W, PLAK_H, 10, k1_kolor(m->najechanie, 255));
    }
    procent_tekst(liczba, sizeof liczba, p->promile());
    k1_tekst(o, wybrana ? K1_CZ_TEKST_MOCNA : K1_CZ_TEKST, MARG + 18, bazowa, nazwa_p,
             k1_kolor(wybrana ? m->tekst : m->tekst2, 255), PLAK_W - 42 - k1_tekst_szer(K1_CZ_TEKST_MOCNA, liczba));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, MARG + PLAK_W - 16 - k1_tekst_szer(K1_CZ_TEKST_MOCNA, liczba), bazowa, liczba,
             k1_kolor(m->tekst, 255), 0);
    p->opis(opis, sizeof opis);
    k1_tekst(o, K1_CZ_MALA, MARG + 18, y + 46, opis, k1_kolor(wybrana ? m->tekst2 : m->tekst3, 255), PLAK_W - 34);
    k1_el(K1_EL_ZAKLADKA, nazwa_p, MARG, y, PLAK_W, PLAK_H, wybrana ? K1_EL_WYBRANY : 0);
    /* k1: opis ekranu */
    snprintf(nazwa, sizeof nazwa, "%s, liczby", nazwa_p); /* the percent and the line change by themselves */
    zmienna(MARG + PLAK_W - 80, y + 4, 76, PLAK_H - 8, nazwa);
    /* k1: opis ekranu */
    snprintf(nazwa, sizeof nazwa, "%s, opis", nazwa_p);
    zmienna(MARG + 16, y + 32, PLAK_W - 20, PLAK_H - 34, nazwa);
}

void rysuj_plakietki(struct k1_obraz *o, const struct k1_motyw *m, int wybrana, int najechana)
{
    char buf[48];
    for (int i = 0; i < N_PLAKIETEK; i++)
        if (plakietka_widoczna(i))
            rysuj_jedna(o, m, i, i == wybrana, i == najechana && i != wybrana);
    snprintf(buf, sizeof buf, T("System działa od %d min"), (int)(system_czas_pracy() / 60));
    k1_tekst(o, K1_CZ_MALA, MARG, apl.wys - 16, system_czas_pracy() ? buf : "", k1_kolor(m->tekst3, 255), PLAK_W);
    zmienna(MARG, apl.wys - 32, PLAK_W, 24, "Czas pracy");
}

void rysuj_panel(struct k1_obraz *o, const struct k1_motyw *m, int wybrana)
{
    const struct plakietka *p = &K1_PLAKIETKI[wybrana];
    char model[96];
    p->model(model, sizeof model);
    tytul_panelu(o, m, GORA, plakietka_nazwa(wybrana), model);
    p->panel(o, m, GORA + TYTUL_H);
}
