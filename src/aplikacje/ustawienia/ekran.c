/* K1 Ustawienia — Ekran (0.21.0 step 8, D3; ADR 0089): the resolution, the refresh rate beside it (0.25.12) and the
 * interface scale, each chosen from a dropdown list (k1_lista). The modes come from ekran (K1_KOM_TRYB, the largest
 * first, the recommended one marked), so do the refresh rates of the resolution in force (K1_KOM_ODSWIEZANIE): the first
 * row, "Największe (N Hz)", is the default; the scale: "Automatycznie (N %)" — ekran's automat
 * for this screen and mode (K1_UST_SKALA_AUTO) — and 75–150 %, a step the screen in the mode in force has no room for
 * muted (k1_skala_miesci). A choice goes to ekran as USTAW (it keeps them in skarbiec); a new scale comes back as a new
 * WITAJ and the window again in its size at it. 0.23.0 (ADR 0092): the brightness, a slider under them — only when the
 * screen has a backlight (K1_UST_JASNOSC > 0 from ekran); USTAW to ekran, which writes the backlight. Part of
 * Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "k1_jezyk.h"
#include "k1_lista.h"
#include "k1_log.h"
#include "ustawienia.h"

#define POLE_W 300
#define TRYB_W 232 /* the resolution and the refresh rate share a row: two fields and a gap of 12 px */
#define ODSW_X (TRESC_X + TRYB_W + 12)
#define BLOK_H 112 /* a caption, the field, its hint and the gap to the next block */
#define PODPIS_Y 14
#define POLE_Y 24
#define WSKAZOWKA_Y (POLE_Y + K1_LISTA_POLE_H + 22)

#define JAS_SUWAK_X (TRESC_X + 32) /* the brightness: the sun, the slider, the percent */
#define JAS_SUWAK_W (POLE_W - 32)
#define JAS_Y (POLE_Y + 18)       /* the slider's middle, from its block */

enum { L_ROZDZIELCZOSC, L_ODSWIEZANIE, L_SKALA, LIST };
static struct k1_lista l[LIST];
static const int klucze[LIST] = { K1_UST_ROZDZIELCZOSC, K1_UST_ODSWIEZANIE, K1_UST_SKALA };
static int zalogowane, jas_hover, jas_wcisniety;
static int32_t jas_przesuwana; /* the brightness while the slider is held (ekran's answer comes a moment later); 0: none */

static int32_t blok_y(int i)
{
    return seg_y() + i * (BLOK_H + 20); /* the hints of the first two have a second line */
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
    k1_lista_wiersze(&l[L_ROZDZIELCZOSC]);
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
        p = k1_lista_dodaj(&l[L_ROZDZIELCZOSC], t, naj);
        if (naj == apl.k.zalecany)
            snprintf(p->dopisek, sizeof p->dopisek, T("zalecana"));
    }
    k1_lista_wybierz(&l[L_ROZDZIELCZOSC], apl.k.ustawienia[K1_UST_ROZDZIELCZOSC]);
}

/* "Największe (120 Hz)", then every rate of the resolution in force; a rate chosen earlier that this resolution does not
 * have stays in the list, muted (ekran takes the nearest slower one). */
static void wiersze_odswiezania(void)
{
    int32_t wybrane = apl.k.ustawienia[K1_UST_ODSWIEZANIE];
    int jest = wybrane == 0;
    char t[40];
    k1_lista_wiersze(&l[L_ODSWIEZANIE]);
    if (apl.k.n_odswiezan > 0)
        snprintf(t, sizeof t, T("Największe (%d Hz)"), (int)apl.k.odswiezania[0]);
    else
        snprintf(t, sizeof t, T("Największe"));
    k1_lista_dodaj(&l[L_ODSWIEZANIE], t, 0);
    for (int i = 0; i < apl.k.n_odswiezan; i++) {
        snprintf(t, sizeof t, "%d Hz", (int)apl.k.odswiezania[i]);
        k1_lista_dodaj(&l[L_ODSWIEZANIE], t, (int)apl.k.odswiezania[i]);
        jest |= apl.k.odswiezania[i] == wybrane;
    }
    if (!jest) {
        struct k1_lista_poz *p;
        snprintf(t, sizeof t, "%d Hz", (int)wybrane);
        p = k1_lista_dodaj(&l[L_ODSWIEZANIE], t, (int)wybrane);
        p->wyszarzona = 1;
        snprintf(p->dopisek, sizeof p->dopisek, T("nie tutaj"));
    }
    k1_lista_wybierz(&l[L_ODSWIEZANIE], (int)wybrane);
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
    k1_lista_wiersze(&l[L_SKALA]);
    if (apl.k.ustawienia[K1_UST_SKALA_AUTO])
        snprintf(t, sizeof t, T("Automatycznie (%d %%)"), apl.k.ustawienia[K1_UST_SKALA_AUTO]);
    else
        snprintf(t, sizeof t, T("Automatycznie"));
    k1_lista_dodaj(&l[L_SKALA], t, 0);
    for (size_t i = 0; i < sizeof skale / sizeof skale[0]; i++) {
        struct k1_lista_poz *p;
        snprintf(t, sizeof t, "%d %%", skale[i]);
        p = k1_lista_dodaj(&l[L_SKALA], t, skale[i]);
        if (w > 0 && !k1_skala_miesci(w, h, skale[i])) {
            p->wyszarzona = 1;
            snprintf(p->dopisek, sizeof p->dopisek, T("za duża dla ekranu"));
        }
    }
    k1_lista_wybierz(&l[L_SKALA], apl.k.ustawienia[K1_UST_SKALA]);
}

static void listy(void)
{
    if (l[0].nazwa == NULL) {
        k1_lista_zacznij(&l[L_ROZDZIELCZOSC], T("Rozdzielczość"), TRESC_X, blok_y(0) + POLE_Y, TRYB_W);
        k1_lista_zacznij(&l[L_ODSWIEZANIE], T("Odświeżanie"), ODSW_X, blok_y(0) + POLE_Y, TRYB_W);
        k1_lista_zacznij(&l[L_SKALA], T("Skala"), TRESC_X, blok_y(1) + POLE_Y, TRYB_W);
    }
    wiersze_trybow();
    wiersze_odswiezania();
    wiersze_skali();
}

/* The hints under the resolution and the refresh rate */
static void wskazowki_trybu(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t y = blok_y(0) + WSKAZOWKA_Y, wybrane = apl.k.ustawienia[K1_UST_ODSWIEZANIE], teraz = apl.k.hz_ekranu;
    char t[120];
    if (apl.k.n_trybow <= 1 && apl.k.n_odswiezan <= 1) {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y, T("Karta graficzna podaje tylko ten jeden tryb."), k1_kolor(m->tekst2, 255), 0);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 20, T("W VirtualBoxie wybierz kartę VMSVGA, aby mieć więcej rozdzielczości."),
                 k1_kolor(m->tekst3, 255), 0);
        return;
    }
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y,
             apl.k.n_trybow > 1 ? T("Zalecana rozdzielczość to ta, którą podaje sam ekran.")
                                : T("Ten ekran ma tylko jedną rozdzielczość."),
             k1_kolor(m->tekst3, 255), 0);
    if (wybrane != 0 && teraz != 0 && teraz != wybrane) {
        snprintf(t, sizeof t, T("Przy tej rozdzielczości nie ma %d Hz, teraz jest %d Hz."), (int)wybrane, (int)teraz);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 20, t, k1_kolor(m->tekst2, 255), 0);
    } else {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 20,
                 apl.k.n_odswiezan > 1 ? T("Większe odświeżanie to płynniejszy obraz, mniejsze oszczędza baterię.")
                                       : T("Przy tej rozdzielczości ekran ma tylko jedno odświeżanie."),
                 k1_kolor(m->tekst3, 255), 0);
    }
}

/* The hint under the scale: what it changes, or that the step chosen does not fit this mode. */
static void wskazowka_skali(struct k1_obraz *o, const struct k1_motyw *m)
{
    char t[120];
    int32_t y = blok_y(1) + WSKAZOWKA_Y, wybrana = apl.k.ustawienia[K1_UST_SKALA];
    if (wybrana != 0 && wybrana != apl.k.ustawienia[K1_UST_SKALA_EKRANU]) {
        snprintf(t, sizeof t, T("Przy tej rozdzielczości %d %% się nie mieści, teraz jest %d %%."), (int)wybrana,
                 apl.k.ustawienia[K1_UST_SKALA_EKRANU]);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y, t, k1_kolor(m->tekst2, 255), 0);
    } else {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y, T("Wielkość tekstu, okien i ikon K1."), k1_kolor(m->tekst3, 255), 0);
    }
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 20, T("Sesje przeglądarki przyjmą nową skalę po ponownym otwarciu."),
             k1_kolor(m->tekst3, 255), 0);
}

/* 0.23.0: the brightness — its slider, or why there is none */
static void jasnosc_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t y = blok_y(2), v = jas_przesuwana > 0 ? jas_przesuwana : apl.k.ustawienia[K1_UST_JASNOSC];
    char proc[16];
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + PODPIS_Y, T("Jasność"), k1_kolor(m->tekst2, 255), 0);
    if (v <= 0) {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + POLE_Y + 22, T("Ten ekran nie ma podświetlenia, którym K1 może sterować."),
                 k1_kolor(m->tekst2, 255), 0);
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + POLE_Y + 42, T("Jasność monitora zmienisz jego przyciskami."),
                 k1_kolor(m->tekst3, 255), 0);
        return;
    }
    k1_ikona(o, K1_IK_JASNOSC, (float)TRESC_X, (float)(y + JAS_Y - 11), 22, k1_kolor(m->tekst, 255));
    k1_suwak(o, m, (float)JAS_SUWAK_X, (float)(y + JAS_Y), JAS_SUWAK_W, v, 100, 0, jas_hover || jas_wcisniety);
    k1_el(K1_EL_PRZYCISK, "Jasność", JAS_SUWAK_X, y + JAS_Y - 12, JAS_SUWAK_W, 24, 0);
    snprintf(proc, sizeof proc, "%d %%", (int)v);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, JAS_SUWAK_X + JAS_SUWAK_W + 20, y + JAS_Y + 6, proc, k1_kolor(m->tekst, 255), 0);
    k1_el(K1_EL_ZMIENNE, "Procent jasności", JAS_SUWAK_X + JAS_SUWAK_W + 16, y + JAS_Y - 12, 56, 24, 0);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y + WSKAZOWKA_Y, T("Także klawiszami jasności i z ikony słońca na górnym pasku."),
             k1_kolor(m->tekst3, 255), 0);
}

void ekran_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    listy();
    for (int i = 0; i < LIST; i++) {
        k1_tekst(o, K1_CZ_MALA, l[i].x, l[i].y - POLE_Y + PODPIS_Y, l[i].nazwa, k1_kolor(m->tekst2, 255), 0);
        k1_lista_pole(o, m, &l[i]);
    }
    wskazowki_trybu(o, m);
    wskazowka_skali(o, m);
    jasnosc_rysuj(o, m);
    for (int i = 0; i < LIST; i++) /* last: over the rest */
        k1_lista_panel(o, m, &l[i], apl.wys);
}

/* The tests choose by these lines: the modes once, the scale and the refresh rate whenever they are shown. */
void ekran_loguj(void)
{
    char buf[400];
    size_t n = 0;
    int nr;
    k1_log(TAG, "skala: wybrana %d (0 = automatycznie), automatyczna %d %%, obowiązuje %d %%",
           apl.k.ustawienia[K1_UST_SKALA], apl.k.ustawienia[K1_UST_SKALA_AUTO], apl.k.ustawienia[K1_UST_SKALA_EKRANU]);
    for (nr = 0; nr < apl.k.n_odswiezan && n < sizeof buf - 16; nr++)
        n += (size_t)snprintf(buf + n, sizeof buf - n, " %d", (int)apl.k.odswiezania[nr]);
    buf[n] = '\0';
    k1_log(TAG, "odświeżanie: wybrane %d (0 = największe), do wyboru:%s", apl.k.ustawienia[K1_UST_ODSWIEZANIE], buf);
    n = 0;
    if (zalogowane++)
        return;
    for (nr = 1; nr <= apl.k.n_trybow && n < sizeof buf - 16; nr++)
        n += (size_t)snprintf(buf + n, sizeof buf - n, " %dx%d", (int)apl.k.tryby[nr].szer, (int)apl.k.tryby[nr].wys);
    buf[n] = '\0';
    k1_log(TAG, "tryby ekranu:%s (wiersze listy „Rozdzielczość” w opisie ekranu: „<szer.> × <wys.>”)", buf);
}

int ekran_otwarta(void)
{
    for (int i = 0; i < LIST; i++)
        if (l[i].otwarta)
            return sekcja == S_EKRAN;
    return 0;
}

int ekran_najechanie(int32_t x, int32_t y)
{
    int r = 0;
    if (sekcja != S_EKRAN || l[0].nazwa == NULL)
        return 0;
    for (int i = 0; i < LIST; i++)
        r |= k1_lista_najechanie(&l[i], x, y, apl.wys) != K1_LW_NIC;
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
    int w = 0, i;
    if (sekcja != S_EKRAN || l[0].nazwa == NULL)
        return 0;
    for (i = 0; i < LIST; i++) /* the open one first: a click outside it only closes it */
        if (l[i].otwarta) {
            enum k1_lista_wynik r = k1_lista_klik(&l[i], x, y, apl.wys, &w);
            if (r == K1_LW_WYBRANA && w != apl.k.ustawienia[klucze[i]])
                ustaw(klucze[i], w);
            k1_apl_odswiez(&apl);
            return 1;
        }
    for (i = 0; i < LIST; i++)
        if (k1_lista_klik(&l[i], x, y, apl.wys, &w) != K1_LW_NIC) {
            k1_log(TAG, "lista „%s” otwarta", l[i].nazwa);
            k1_apl_odswiez(&apl);
            return 1;
        }
    return 0;
}

int ekran_przewin(int32_t x, int32_t y, int wiersze)
{
    if (!ekran_otwarta())
        return 0;
    for (int i = 0; i < LIST; i++)
        k1_lista_przewin(&l[i], x, y, wiersze, apl.wys);
    return 1;
}

int ekran_zamknij(void)
{
    int r = 0;
    for (int i = 0; i < LIST; i++)
        r |= k1_lista_zamknij(&l[i]) != K1_LW_NIC;
    return r;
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
