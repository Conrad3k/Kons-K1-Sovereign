/* K1 Ustawienia — Ekran (0.21.0 step 8, D3; ADR 0089): the resolution and the interface scale, each chosen from a
 * dropdown list (k1_lista; until 0.20 the modes were rows of buttons in wyglad.c). The modes come from ekran
 * (K1_KOM_TRYB, the largest first, the recommended one marked); the scale: "Automatycznie (N %)" — ekran's automat
 * for this screen and mode (K1_UST_SKALA_AUTO) — and 75–150 %, a step the screen in the mode in force has no room for
 * muted (k1_skala_miesci). A choice goes to ekran as USTAW (it keeps both in skarbiec); a new scale comes back as a new
 * WITAJ and the window again in its size at it. 0.23.0 (ADR 0092): the brightness, a slider under them — only when the
 * screen has a backlight (K1_UST_JASNOSC > 0 from ekran); USTAW to ekran, which writes the backlight. Part of
 * Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "k1_lista.h"
#include "k1_log.h"
#include "ustawienia.h"

#define POLE_W 300
#define BLOK_H 112 /* a caption, the field, its hint and the gap to the next block */
#define PODPIS_Y 14
#define POLE_Y 24
#define WSKAZOWKA_Y (POLE_Y + K1_LISTA_POLE_H + 22)

#define JAS_SUWAK_X (TRESC_X + 32) /* the brightness: the sun, the slider, the percent */
#define JAS_SUWAK_W (POLE_W - 32)
#define JAS_Y (POLE_Y + 18)       /* the slider's middle, from its block */

static struct k1_lista rozdzielczosc, skala;
static int zalogowane, jas_hover, jas_wcisniety;
static int32_t jas_przesuwana; /* the brightness while the slider is held (ekran's answer comes a moment later); 0: none */

static int32_t blok_y(int i)
{
    return seg_y() + i * BLOK_H + (i >= 2 ? 20 : 0); /* the scale's hint has a second line */
}

/* The mode in force in screen px (0 × 0 before ekran sent its modes). */
static void tryb_teraz(int32_t *w, int32_t *h)
{
    int nr = apl.k.ustawienia[K1_UST_ROZDZIELCZOSC];
    *w = nr >= 1 && nr <= apl.k.n_trybow ? apl.k.tryby[nr].szer : 0;
    *h = nr >= 1 && nr <= apl.k.n_trybow ? apl.k.tryby[nr].wys : 0;
}

/* The modes, the largest first (the same size: ekran's order), the recommended one with "zalecana". */
static void wiersze_trybow(void)
{
    int nr, uzyte[K1_TRYBY_MAKS + 1] = { 0 };
    char t[40];
    struct k1_lista_poz *p;
    k1_lista_wiersze(&rozdzielczosc);
    for (int k = 0; k < apl.k.n_trybow; k++) {
        int naj = 0;
        long naj_pole = -1;
        for (nr = 1; nr <= apl.k.n_trybow; nr++) {
            long pole = (long)apl.k.tryby[nr].szer * apl.k.tryby[nr].wys;
            if (!uzyte[nr] && pole > naj_pole) {
                naj = nr;
                naj_pole = pole;
            }
        }
        uzyte[naj] = 1;
        snprintf(t, sizeof t, "%d × %d", (int)apl.k.tryby[naj].szer, (int)apl.k.tryby[naj].wys);
        p = k1_lista_dodaj(&rozdzielczosc, t, naj);
        if (naj == apl.k.zalecany)
            snprintf(p->dopisek, sizeof p->dopisek, "zalecana");
    }
    k1_lista_wybierz(&rozdzielczosc, apl.k.ustawienia[K1_UST_ROZDZIELCZOSC]);
}

/* "Automatycznie (125 %)", then every step of K1_SKALE; one the screen has no room for is muted. */
#define SKALA_PROCENT(nr, procent) procent,
static void wiersze_skali(void)
{
    static const int skale[] = { K1_SKALE(SKALA_PROCENT) };
#undef SKALA_PROCENT
    int32_t w, h;
    char t[40];
    tryb_teraz(&w, &h);
    k1_lista_wiersze(&skala);
    if (apl.k.ustawienia[K1_UST_SKALA_AUTO])
        snprintf(t, sizeof t, "Automatycznie (%d %%)", apl.k.ustawienia[K1_UST_SKALA_AUTO]);
    else
        snprintf(t, sizeof t, "Automatycznie");
    k1_lista_dodaj(&skala, t, 0);
    for (size_t i = 0; i < sizeof skale / sizeof skale[0]; i++) {
        struct k1_lista_poz *p;
        snprintf(t, sizeof t, "%d %%", skale[i]);
        p = k1_lista_dodaj(&skala, t, skale[i]);
        if (w > 0 && !k1_skala_miesci(w, h, skale[i])) {
            p->wyszarzona = 1;
            snprintf(p->dopisek, sizeof p->dopisek, "za duża dla ekranu");
        }
    }
    k1_lista_wybierz(&skala, apl.k.ustawienia[K1_UST_SKALA]);
}

static void listy(void)
{
    if (rozdzielczosc.nazwa == NULL) {
        k1_lista_zacznij(&rozdzielczosc, "Rozdzielczość", TRESC_X, blok_y(0) + POLE_Y, POLE_W);
        k1_lista_zacznij(&skala, "Skala", TRESC_X, blok_y(1) + POLE_Y, POLE_W);
    }
    wiersze_trybow();
    wiersze_skali();
}

/* The hint under the scale: what it changes, or that the step chosen does not fit this mode. */
static void wskazowka_skali(struct k1_obraz *o, const struct k1_motyw *m)
{
    char t[120];
    int32_t y = blok_y(1) + WSKAZOWKA_Y, wybrana = apl.k.ustawienia[K1_UST_SKALA];
    if (wybrana != 0 && wybrana != apl.k.ustawienia[K1_UST_SKALA_EKRANU]) {
        snprintf(t, sizeof t, "Przy tej rozdzielczości %d %% się nie mieści, teraz jest %d %%.", (int)wybrana,
                 apl.k.ustawienia[K1_UST_SKALA_EKRANU]);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y, t, k1_kolor(m->tekst2, 255), 0);
    } else {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y, "Wielkość tekstu, okien i ikon K1.", k1_kolor(m->tekst3, 255), 0);
    }
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 20, "Sesje przeglądarki przyjmą nową skalę po ponownym otwarciu.",
             k1_kolor(m->tekst3, 255), 0);
}

/* 0.23.0: the brightness — its slider, or why there is none */
static void jasnosc_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t y = blok_y(2), v = jas_przesuwana > 0 ? jas_przesuwana : apl.k.ustawienia[K1_UST_JASNOSC];
    char proc[16];
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + PODPIS_Y, "Jasność", k1_kolor(m->tekst2, 255), 0);
    if (v <= 0) {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + POLE_Y + 22, "Ten ekran nie ma podświetlenia, którym K1 może sterować.",
                 k1_kolor(m->tekst2, 255), 0);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + POLE_Y + 42, "Jasność monitora zmienisz jego przyciskami.",
                 k1_kolor(m->tekst3, 255), 0);
        return;
    }
    k1_ikona(o, K1_IK_JASNOSC, (float)TRESC_X, (float)(y + JAS_Y - 11), 22, k1_kolor(m->tekst, 255));
    k1_suwak(o, m, (float)JAS_SUWAK_X, (float)(y + JAS_Y), JAS_SUWAK_W, v, 100, 0, jas_hover || jas_wcisniety);
    k1_el(K1_EL_PRZYCISK, "Jasność", JAS_SUWAK_X, y + JAS_Y - 12, JAS_SUWAK_W, 24, 0);
    snprintf(proc, sizeof proc, "%d %%", (int)v);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, JAS_SUWAK_X + JAS_SUWAK_W + 20, y + JAS_Y + 6, proc, k1_kolor(m->tekst, 255), 0);
    k1_el(K1_EL_ZMIENNE, "Procent jasności", JAS_SUWAK_X + JAS_SUWAK_W + 16, y + JAS_Y - 12, 56, 24, 0);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + WSKAZOWKA_Y, "Także klawiszami jasności i z ikony słońca na górnym pasku.",
             k1_kolor(m->tekst3, 255), 0);
}

void ekran_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t y0 = blok_y(0), y1 = blok_y(1);
    listy();
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y0 + PODPIS_Y, "Rozdzielczość", k1_kolor(m->tekst2, 255), 0);
    k1_lista_pole(o, m, &rozdzielczosc);
    if (apl.k.n_trybow <= 1) {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y0 + WSKAZOWKA_Y, "Karta graficzna podaje tylko ten jeden tryb (obraz z firmware).",
                 k1_kolor(m->tekst2, 255), 0);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y0 + WSKAZOWKA_Y + 20,
                 "W VirtualBoxie wybierz kartę VMSVGA, aby mieć więcej rozdzielczości.", k1_kolor(m->tekst3, 255), 0);
    } else {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y0 + WSKAZOWKA_Y, "Zalecana to ta, którą podaje sam ekran.",
                 k1_kolor(m->tekst3, 255), 0);
    }
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y1 + PODPIS_Y, "Skala", k1_kolor(m->tekst2, 255), 0);
    k1_lista_pole(o, m, &skala);
    wskazowka_skali(o, m);
    jasnosc_rysuj(o, m);
    k1_lista_panel(o, m, &rozdzielczosc, apl.wys); /* last: over the rest */
    k1_lista_panel(o, m, &skala, apl.wys);
}

/* The tests choose by these lines: the modes once, the scale whenever it is shown. */
void ekran_loguj(void)
{
    char buf[400];
    size_t n = 0;
    int nr;
    k1_log(TAG, "skala: wybrana %d (0 = automatycznie), automatyczna %d %%, obowiązuje %d %%",
           apl.k.ustawienia[K1_UST_SKALA], apl.k.ustawienia[K1_UST_SKALA_AUTO], apl.k.ustawienia[K1_UST_SKALA_EKRANU]);
    if (zalogowane++)
        return;
    for (nr = 1; nr <= apl.k.n_trybow && n < sizeof buf - 16; nr++)
        n += (size_t)snprintf(buf + n, sizeof buf - n, " %dx%d", (int)apl.k.tryby[nr].szer, (int)apl.k.tryby[nr].wys);
    buf[n] = '\0';
    k1_log(TAG, "tryby ekranu:%s (wiersze listy „Rozdzielczość” w opisie ekranu: „<szer.> × <wys.>”)", buf);
}

int ekran_otwarta(void)
{
    return sekcja == S_EKRAN && (rozdzielczosc.otwarta || skala.otwarta);
}

int ekran_najechanie(int32_t x, int32_t y)
{
    int r = 0;
    if (sekcja != S_EKRAN || rozdzielczosc.nazwa == NULL)
        return 0;
    r |= k1_lista_najechanie(&rozdzielczosc, x, y, apl.wys) != K1_LW_NIC;
    r |= k1_lista_najechanie(&skala, x, y, apl.wys) != K1_LW_NIC;
    return r;
}

/* A choice to ekran. */
static void ustaw(int klucz, int wartosc)
{
    k1_log(TAG, "zmiana ustawienia %d → %d", klucz, wartosc);
    k1_wyslij(&apl.k, k1_komunikat_nowy(K1_KOM_USTAW, 0, klucz, wartosc, 0, 0, 0));
}

int ekran_klik(int32_t x, int32_t y)
{
    struct k1_lista *l[2] = { &rozdzielczosc, &skala };
    int klucz[2] = { K1_UST_ROZDZIELCZOSC, K1_UST_SKALA }, w = 0, i;
    if (sekcja != S_EKRAN || rozdzielczosc.nazwa == NULL)
        return 0;
    for (i = 0; i < 2; i++) /* the open one first: a click outside it only closes it */
        if (l[i]->otwarta) {
            enum k1_lista_wynik r = k1_lista_klik(l[i], x, y, apl.wys, &w);
            if (r == K1_LW_WYBRANA && w != apl.k.ustawienia[klucz[i]])
                ustaw(klucz[i], w);
            k1_apl_odswiez(&apl);
            return 1;
        }
    for (i = 0; i < 2; i++)
        if (k1_lista_klik(l[i], x, y, apl.wys, &w) != K1_LW_NIC) {
            k1_log(TAG, "lista „%s” otwarta", l[i]->nazwa);
            k1_apl_odswiez(&apl);
            return 1;
        }
    return 0;
}

int ekran_przewin(int32_t x, int32_t y, int wiersze)
{
    if (!ekran_otwarta())
        return 0;
    k1_lista_przewin(&rozdzielczosc, x, y, wiersze, apl.wys);
    k1_lista_przewin(&skala, x, y, wiersze, apl.wys);
    return 1;
}

int ekran_zamknij(void)
{
    int a = k1_lista_zamknij(&rozdzielczosc) != K1_LW_NIC, b = k1_lista_zamknij(&skala) != K1_LW_NIC;
    return a || b;
}

/* 0.23.0: the brightness slider under the pointer — pressed, held, let go; 1 = redraw */
static void jasnosc_do(int32_t x)
{
    int v = k1_suwak_wartosc((float)JAS_SUWAK_X, JAS_SUWAK_W, x, 100);
    v = v < K1_JASNOSC_MIN ? K1_JASNOSC_MIN : v; /* never a dark screen */
    if (v == (jas_przesuwana > 0 ? jas_przesuwana : apl.k.ustawienia[K1_UST_JASNOSC]))
        return;
    jas_przesuwana = v;
    k1_wyslij(&apl.k, k1_komunikat_nowy(K1_KOM_USTAW, 0, K1_UST_JASNOSC, v, 0, 0, 0));
}

int ekran_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int32_t sy = blok_y(2) + JAS_Y;
    int pod = x >= JAS_SUWAK_X - 10 && x <= JAS_SUWAK_X + JAS_SUWAK_W + 10 && y >= sy - 12 && y <= sy + 12 &&
              apl.k.ustawienia[K1_UST_JASNOSC] > 0 && rodzaj != K1_WSK_WYJSCIE,
        zmiana = pod != jas_hover;
    jas_hover = pod;
    if (rodzaj == K1_WSK_WCISNIECIE && przycisk == K1_PRZYCISK_LEWY && pod) {
        jas_wcisniety = 1;
        jasnosc_do(x);
        return 1;
    }
    if (rodzaj == K1_WSK_RUCH && jas_wcisniety) {
        jasnosc_do(x);
        return 1;
    }
    if (rodzaj == K1_WSK_PUSZCZENIE && przycisk == K1_PRZYCISK_LEWY && jas_wcisniety) {
        k1_log(TAG, "jasność: %d%% (suwak)", (int)(jas_przesuwana > 0 ? jas_przesuwana : apl.k.ustawienia[K1_UST_JASNOSC]));
        jas_wcisniety = 0;
        jas_przesuwana = 0;
        return 1;
    }
    return zmiana;
}
