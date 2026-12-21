/* K1 Ustawienia — Bateria -> Zasilanie (0.25.12, #123): power plan and GPU sleep dropdowns (same k1_lista style as
 * Ekran -> Rozdzielczość / Skala) plus live status of every detected GPU (including sleeping/unbound cards). */
#include <stdio.h>

#include "k1_energia.h"
#include "k1_kanal.h"
#include "k1_lista.h"
#include "k1_log.h"
#include "modele.h"
#include "ustawienia.h"

#define POLE_W 300
#define BLOK_H 104
#define PODPIS_Y 14
#define POLE_Y 24
#define WSKAZOWKA_Y (POLE_Y + K1_LISTA_POLE_H + 20)

static struct k1_lista plan_lista, gpu_lista;
static struct {
    int znana, plan, aktywny, gpu_sen, n_gpu, flagi;
} en;
static struct {
    uint16_t producent, urzadzenie;
    uint8_t rewizja;
    int stan, powod, control_on;
} karty[K1_ZASOBY_KARTY_MAKS];
static int ile_kart;
static int32_t poczatek_y;

static int32_t blok_y(int i)
{
    return poczatek_y + i * BLOK_H;
}

static const char *nazwa_planu(int plan)
{
    if (plan == K1_PLAN_OSZCZEDNY)
        return "Oszczędzanie energii";
    if (plan == K1_PLAN_WYDAJNOSC)
        return "Wysoka wydajność";
    return "Zrównoważony";
}

static const char *opis_stanu(int stan)
{
    if (stan == K1_KARTA_STAN_AKTYWNA)
        return "aktywna (D0)";
    if (stan == K1_KARTA_STAN_D3HOT)
        return "uśpiona (D3hot)";
    if (stan == K1_KARTA_STAN_D3COLD)
        return "uśpiona (D3cold)";
    if (stan == K1_KARTA_STAN_BEZ_STEROWNIKA)
        return "bez sterownika";
    return "stan nieznany";
}

static const char *opis_powodu(int powod)
{
    if (powod == K1_KARTA_POW_EKRAN)
        return "obsługuje ekran";
    if (powod == K1_KARTA_POW_SESJE)
        return "rysuje sesje";
    if (powod == K1_KARTA_POW_OSZCZEDZANIE)
        return "oszczędzanie energii";
    if (powod == K1_KARTA_POW_PLAN)
        return "utrzymana przez plan";
    if (powod == K1_KARTA_POW_BRAK_STER)
        return "widoczna na PCI";
    return "brak dodatkowych danych";
}

void bateria_zasilanie_odbierz(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_ENERGIA_STAN) {
        en.znana = 1;
        en.plan = k->a;
        en.aktywny = k->b;
        en.gpu_sen = k->c;
        en.n_gpu = k->d;
        en.flagi = k->e;
    } else if (k->typ == K1_KOM_ZASOBY_KARTY && k->a >= 0 && k->a < K1_ZASOBY_KARTY_MAKS) {
        karty[k->a].producent = (uint16_t)k->b;
        karty[k->a].urzadzenie = (uint16_t)k->c;
        karty[k->a].rewizja = (uint8_t)k->d;
        ile_kart = k->e;
    } else if (k->typ == K1_KOM_ZASOBY_KARTA_STAN && k->a >= 0 && k->a < K1_ZASOBY_KARTY_MAKS) {
        karty[k->a].stan = k->b;
        karty[k->a].powod = k->c;
        karty[k->a].control_on = k->d;
    }
}

static void przygotuj_listy(void)
{
    char t[64];
    struct k1_lista_poz *p;
    int karty_n = ile_kart > 0 ? ile_kart : en.n_gpu;
    if (plan_lista.nazwa == NULL) {
        k1_lista_zacznij(&plan_lista, "Plan zasilania", TRESC_X, blok_y(0) + POLE_Y, POLE_W);
        k1_lista_zacznij(&gpu_lista, "Usypianie kart graficznych", TRESC_X, blok_y(1) + POLE_Y, POLE_W);
    }
    plan_lista.y = blok_y(0) + POLE_Y;
    gpu_lista.y = blok_y(1) + POLE_Y;
    k1_lista_wiersze(&plan_lista);
    snprintf(t, sizeof t, "Automatyczny (%s)",
             en.aktywny == K1_PLAN_OSZCZEDNY ? "Oszczędzanie" : nazwa_planu(en.aktywny));
    k1_lista_dodaj(&plan_lista, t, K1_PLAN_AUTO);
    k1_lista_dodaj(&plan_lista, "Oszczędzanie energii", K1_PLAN_OSZCZEDNY);
    k1_lista_dodaj(&plan_lista, "Zrównoważony", K1_PLAN_ZROWNOWAZONY);
    k1_lista_dodaj(&plan_lista, "Wysoka wydajność", K1_PLAN_WYDAJNOSC);
    k1_lista_wybierz(&plan_lista, en.plan);

    k1_lista_wiersze(&gpu_lista);
    k1_lista_dodaj(&gpu_lista, "Automatycznie (usypiaj nieużywaną)", K1_GPU_SEN_AUTO);
    p = k1_lista_dodaj(&gpu_lista, "Nie usypiaj (obie karty gotowe)", K1_GPU_SEN_AKTYWNA);
    if (p != NULL && karty_n < 2) {
        p->wyszarzona = 1;
        snprintf(p->dopisek, sizeof p->dopisek, "jedna karta");
    }
    k1_lista_wybierz(&gpu_lista, en.gpu_sen);
}

static void rysuj_karty_stan(struct k1_obraz *o, const struct k1_motyw *m, int32_t y)
{
    int n = ile_kart > K1_ZASOBY_KARTY_MAKS ? K1_ZASOBY_KARTY_MAKS : ile_kart;
    k1_tekst(o, K1_CZ_MALA_MOCNA, TRESC_X, y, "Stan kart graficznych", k1_kolor(m->tekst2, 255), 0);
    zmienne("Stan kart", y + 6, 72);
    if (n == 0) {
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 22, "Brak danych o kartach graficznych.", k1_kolor(m->tekst3, 255), 0);
        return;
    }
    for (int i = 0; i < n; i++) {
        char model[96], buf[200];
        if (karty[i].producent != 0)
            model_karty(model, sizeof model, karty[i].producent, karty[i].urzadzenie, karty[i].rewizja);
        else
            snprintf(model, sizeof model, "Karta PCI");
        snprintf(buf, sizeof buf, "Karta %d: %s · %s, %s", i + 1, model, opis_stanu(karty[i].stan),
                 opis_powodu(karty[i].powod));
        k1_tekst(o, K1_CZ_MALA, TRESC_X, y + 22 + i * 22, buf, k1_kolor(m->tekst, 255), apl.szer - TRESC_X - 24);
    }
}

void bateria_zasilanie_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int32_t y_od)
{
    int32_t y0, y1;
    int karty_n = ile_kart > 0 ? ile_kart : en.n_gpu;
    poczatek_y = y_od;
    y0 = blok_y(0);
    y1 = blok_y(1);
    przygotuj_listy();
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y0 + PODPIS_Y, "Plan zasilania", k1_kolor(m->tekst2, 255), 0);
    k1_lista_pole(o, m, &plan_lista);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y0 + WSKAZOWKA_Y,
             en.flagi & K1_ENERGIA_FL_PROFIL
                 ? "Steruje procesorem, profilem laptopa i aktywną kartą graficzną."
                 : "Steruje wydajnością procesora i aktywną kartą graficzną.",
             k1_kolor(m->tekst3, 255), 0);

    k1_tekst(o, K1_CZ_MALA, TRESC_X, y1 + PODPIS_Y, "Usypianie kart graficznych", k1_kolor(m->tekst2, 255), 0);
    k1_lista_pole(o, m, &gpu_lista);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, y1 + WSKAZOWKA_Y,
             karty_n >= 2 ? "Dotyczy dodatkowej karty, która nie obsługuje ekranu."
                          : "Ten komputer ma jedną kartę graficzną.",
             k1_kolor(m->tekst3, 255), 0);

    rysuj_karty_stan(o, m, blok_y(2) + 12);
    k1_lista_panel(o, m, &plan_lista, apl.wys);
    k1_lista_panel(o, m, &gpu_lista, apl.wys);
}

int bateria_zasilanie_otwarta(void)
{
    return plan_lista.otwarta || gpu_lista.otwarta;
}

int bateria_zasilanie_najechanie(int32_t x, int32_t y)
{
    int r = 0;
    if (plan_lista.nazwa == NULL)
        return 0;
    r |= k1_lista_najechanie(&plan_lista, x, y, apl.wys) != K1_LW_NIC;
    r |= k1_lista_najechanie(&gpu_lista, x, y, apl.wys) != K1_LW_NIC;
    return r;
}

static void wyslij_zmiane(int co, int wartosc)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_ENERGIA_USTAW, 0, co, wartosc, 0, 0, 0);
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) == 0)
        k1_log(TAG, "energia: zmiana ustawienia %d → %d", co, wartosc);
}

int bateria_zasilanie_klik(int32_t x, int32_t y)
{
    struct k1_lista *l[2] = { &plan_lista, &gpu_lista };
    int co[2] = { K1_ENERGIA_CO_PLAN, K1_ENERGIA_CO_GPU };
    int poprz[2] = { en.plan, en.gpu_sen }, w = 0;
    if (plan_lista.nazwa == NULL)
        return 0;
    for (int i = 0; i < 2; i++)
        if (l[i]->otwarta) {
            enum k1_lista_wynik r = k1_lista_klik(l[i], x, y, apl.wys, &w);
            if (r == K1_LW_WYBRANA && w != poprz[i]) {
                if (co[i] == K1_ENERGIA_CO_PLAN)
                    en.plan = w;
                else
                    en.gpu_sen = w;
                wyslij_zmiane(co[i], w);
            }
            k1_apl_odswiez(&apl);
            return 1;
        }
    for (int i = 0; i < 2; i++)
        if (k1_lista_klik(l[i], x, y, apl.wys, &w) != K1_LW_NIC) {
            k1_log(TAG, "lista „%s” otwarta", l[i]->nazwa);
            k1_apl_odswiez(&apl);
            return 1;
        }
    return 0;
}

int bateria_zasilanie_przewin(int32_t x, int32_t y, int wiersze)
{
    if (!bateria_zasilanie_otwarta())
        return 0;
    k1_lista_przewin(&plan_lista, x, y, wiersze, apl.wys);
    k1_lista_przewin(&gpu_lista, x, y, wiersze, apl.wys);
    return 1;
}

int bateria_zasilanie_zamknij(void)
{
    int a = k1_lista_zamknij(&plan_lista) != K1_LW_NIC, b = k1_lista_zamknij(&gpu_lista) != K1_LW_NIC;
    return a || b;
}
