/* K1 Ustawienia — Bluetooth (0.31.5, ADR 0127): the switch of the radio, the user's devices (connect, disconnect, forget) and
 * those around that K1 can use (pair); while a pairing waits for the user — bluetooth_kod.c, over the section. The state and
 * the list come from the service bluetooth itself (its channel from nadzorca on fd 4: BT_KANAL) through przybornik's
 * k1_bt_klient, shared with gui. While the section is shown, the service looks for devices around. The section stands on the
 * list only on a computer with an adapter. Names of devices never go to a log. Part of Ustawienia. */
#include <stdio.h>

#include "k1_bt_klient.h"
#include "k1_jezyk.h"
#include "k1_log.h"
#include "k1_menu.h"
#include "k1_przewijane.h"
#include "ustawienia.h"

#define PRZEL_X (apl.szer - 24 - 36)
#define PRZEL_Y (K1_OKNO_TYTUL + 24)
#define LISTA_Y (K1_OKNO_TYTUL + 84)
#define NAGLOWEK 30 /* "Twoje urządzenia", "W pobliżu" */
#define WIERSZ 52
#define PRZ_H 30
#define PRZERWA 14  /* between the two parts */

struct k1_btk bt = K1_BTK_START(TAG);
static int najechany = -1; /* row * P_N + P_* under the pointer */

enum { P_GLOWNY = 0, P_ZAPOMNIJ, P_N }; /* a row's buttons */

/* One line of the list: a heading (urz = NULL), a device, the hint. The only layout of the section. */
struct linia {
    const struct k1_btk_urz *urz;
    const char *napis;
    int32_t y;
};
#define LINIE_MAKS (K1_BT_LISTA_MAKS + 3)

static int linie(struct linia l[LINIE_MAKS], int32_t *wys)
{
    int n = 0;
    int32_t y = 0;
    for (int sparowane = 1; sparowane >= 0; sparowane--) {
        int ile = 0;
        for (int i = 0; i < bt.l.n; i++)
            ile += !(bt.l.u[i].bity & K1_BT_U_SPAROWANE) == !sparowane;
        if (ile == 0 && sparowane)
            continue;
        l[n++] = (struct linia){ NULL, sparowane ? T("Twoje urządzenia") : T("W pobliżu"), y };
        y += NAGLOWEK;
        for (int i = 0; i < bt.l.n; i++)
            if (!(bt.l.u[i].bity & K1_BT_U_SPAROWANE) == !sparowane) {
                l[n++] = (struct linia){ &bt.l.u[i], NULL, y };
                y += WIERSZ;
            }
        if (ile == 0) {
            l[n++] = (struct linia){ NULL, NULL, y };
            y += 48;
        }
        y += PRZERWA;
    }
    *wys = y - PRZERWA;
    return n;
}

static struct k1_przewijane *lista(int32_t tresc)
{
    static struct k1_przewijane p;
    k1_przewijane_ustaw(&p, TRESC_X, LISTA_Y, apl.szer - TRESC_X - 24, apl.wys - 16 - LISTA_Y, tresc);
    return &p;
}

/* The buttons of device `u` whose row is at y; how many. */
static int przyciski(const struct k1_btk_urz *u, int32_t y, struct k1_przycisk p[P_N])
{
    int32_t prawa = apl.szer - 24 - 10;
    int sparowane = (u->bity & K1_BT_U_SPAROWANE) != 0, praca = (u->bity & K1_BT_U_PRACUJE) != 0;
    p[P_GLOWNY].etykieta = praca ? T("Przerwij") : !sparowane ? T("Sparuj") : u->bity & K1_BT_U_POLACZONE ? T("Rozłącz") : T("Połącz");
    p[P_ZAPOMNIJ].etykieta = T("Zapomnij");
    for (int i = sparowane ? P_ZAPOMNIJ : P_GLOWNY; i >= 0; i--) {
        p[i].styl = K1_PRZ_NA_KARCIE;
        p[i].w = k1_tekst_szer(K1_CZ_MALA_MOCNA, p[i].etykieta) + 24;
        p[i].h = PRZ_H;
        p[i].x = prawa - p[i].w;
        p[i].y = y + (WIERSZ - PRZ_H) / 2;
        prawa = p[i].x - 8;
    }
    return sparowane ? 2 : 1;
}

/* Under the name: what it does now, or how the last try ended. */
static void podpis(const struct k1_btk_urz *u, char *t, size_t n)
{
    if (u->bity & K1_BT_U_PRACUJE)
        snprintf(t, n, "%s", u->bity & K1_BT_U_SPAROWANE ? T("Łączę…") : T("Paruję…"));
    else if ((u->bity & K1_BT_U_POLACZONE) && u->bateria >= 0)
        snprintf(t, n, T("Połączono, bateria %d%%"), u->bateria);
    else if (u->bity & K1_BT_U_POLACZONE)
        snprintf(t, n, "%s", T("Połączono"));
    else if (u->wynik != K1_BT_W_NIC)
        snprintf(t, n, "%s", k1_btk_wynik(u->wynik));
    else
        snprintf(t, n, "%s", u->bity & K1_BT_U_SPAROWANE ? T("Niepołączone") : T("Można sparować"));
}

static void urzadzenie(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, int nr, const struct k1_btk_urz *u)
{
    struct k1_przycisk p[P_N];
    int n = przyciski(u, y, p), polaczone = (u->bity & K1_BT_U_POLACZONE) != 0;
    int32_t w = p[0].x - 12 - (TRESC_X + 46);
    char t[96], el[40];
    podpis(u, t, sizeof t);
    k1_zaokraglony(o, TRESC_X, (float)y, (float)(apl.szer - TRESC_X - 24), WIERSZ - 6, 10, k1_kolor(m->pole, 255));
    k1_obrys(o, TRESC_X, (float)y, (float)(apl.szer - TRESC_X - 24), WIERSZ - 6, 10, 1.0f, k1_kolor(m->tekst, 20));
    k1_ikona(o, k1_btk_ikona(u->rodzaj), TRESC_X + 14, (float)y + 13, 20, k1_kolor(polaczone ? m->tekst : m->tekst2, 255));
    k1_tekst(o, K1_CZ_TEKST, TRESC_X + 46, y + 20, k1_btk_nazwa(u), k1_kolor(m->tekst, 255), w);
    if (polaczone) /* WYGLAD.md: connected — a sage dot */
        k1_kolo(o, TRESC_X + 49.5f, (float)y + 33, 3.5f, k1_kolor(0x8a9a7bu, 255));
    k1_tekst(o, K1_CZ_MALA, TRESC_X + 46 + (polaczone ? 12 : 0), y + 37, t, k1_kolor(m->tekst2, 255), w - (polaczone ? 12 : 0));
    for (int i = 0; i < n; i++) {
        p[i].y -= 3;
        k1_przycisk(o, m, &p[i], K1_CZ_MALA_MOCNA, najechany == nr * P_N + i, 1);
        /* k1: opis ekranu — the device's place on the list, never its name */
        snprintf(el, sizeof el, "%s %d", i == P_ZAPOMNIJ ? "Zapomnij" : "Urządzenie", nr + 1);
        k1_el(K1_EL_PRZYCISK, el, p[i].x, p[i].y, p[i].w, p[i].h, i == P_GLOWNY && polaczone ? K1_EL_WYBRANY : 0);
    }
}

struct akapit {
    struct k1_obraz *o;
    int32_t y;
    uint32_t kolor;
};

static void linia_podpowiedzi(const char *t, int nr, void *kontekst)
{
    const struct akapit *a = kontekst;
    k1_tekst(a->o, K1_CZ_MALA, TRESC_X, a->y + nr * 18, t, a->kolor, 0);
}

/* The radio cannot be used: why, and what helps. */
static void bez_radia(struct k1_obraz *o, const struct k1_motyw *m)
{
    const char *t = bt.fd < 0 ? T("Czekam na dane…") :
                    bt.l.stan == K1_BT_PRZELACZNIK ? T("Przesuń przełącznik radia w obudowie (albo użyj klawisza Fn), a Bluetooth wróci.") :
                    bt.l.stan == K1_BT_AWARIA ? T("Uruchom komputer ponownie. Jeśli to nie pomoże, wyślij raport: Ustawienia → Informacje.") :
                    bt.l.stan == K1_BT_WYLACZONY ? T("Włącz go przełącznikiem u góry, a sparowane urządzenia połączą się same.") : "";
    struct akapit a = { o, LISTA_Y + 16, k1_kolor(m->tekst2, 255) };
    k1_zawin(t, apl.szer - TRESC_X - 24, K1_CZ_MALA, linia_podpowiedzi, &a);
}

static void loguj(void)
{
    static int zalogowane = -1;
    int sparowane = 0, znak;
    for (int i = 0; i < bt.l.n; i++)
        sparowane += (bt.l.u[i].bity & K1_BT_U_SPAROWANE) != 0;
    znak = bt.l.stan * 100000 + bt.l.n * 1000 + sparowane * 30 + bt.l.polaczone;
    if (znak != zalogowane)
        k1_log(TAG, "bluetooth: %s; urządzeń %d (sparowane %d, połączone %d)", k1_bt_stan_nazwa(bt.l.stan), bt.l.n, sparowane,
               bt.l.polaczone);
    zalogowane = znak;
}

void bluetooth_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    int wl = bt.l.stan == K1_BT_WLACZONY || bt.l.stan == K1_BT_WLACZANIE, mozna = wl || bt.l.stan == K1_BT_WYLACZONY;
    char stan[96];
    naglowek(o, m, "Bluetooth"); /* k1: bez tłumaczenia — nazwa techniki */
    k1_przelacznik(o, m, PRZEL_X, PRZEL_Y, wl, !mozna);
    /* k1: opis ekranu */
    k1_el(K1_EL_PRZYCISK, "Włącz Bluetooth", PRZEL_X - 6, PRZEL_Y - 6, 48, 32, (wl ? K1_EL_WYBRANY : 0) | (mozna ? 0 : K1_EL_NIEDOSTEPNY));
    k1_btk_stan(&bt, stan, sizeof stan);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, K1_OKNO_TYTUL + 64, stan, k1_kolor(m->tekst2, 255), PRZEL_X - TRESC_X - 16);
    loguj();
    if (bt.l.stan == K1_BT_WLACZONY) {
        struct linia l[LINIE_MAKS];
        int32_t wys;
        int n = linie(l, &wys);
        struct k1_przewijane *p = lista(wys);
        struct k1_obraz w = k1_przewijane_poczatek(o, p);
        for (int i = 0; i < n; i++) {
            int32_t y = l[i].y - p->przes;
            if (l[i].urz != NULL && y + WIERSZ > 0 && y < p->wys) {
                urzadzenie(&w, m, y, (int)(l[i].urz - bt.l.u), l[i].urz);
            } else if (l[i].napis != NULL) {
                k1_tekst(&w, K1_CZ_MALA_MOCNA, TRESC_X, y + 16, l[i].napis, k1_kolor(m->tekst2, 255), 0);
            } else if (l[i].urz == NULL) {
                struct akapit a = { &w, y + 12, k1_kolor(m->tekst3, 255) };
                k1_zawin(T("Szukam… Włącz w urządzeniu tryb parowania (zwykle trzeba przytrzymać jego przycisk Bluetooth), a pojawi się tutaj."),
                         p->w, K1_CZ_MALA, linia_podpowiedzi, &a);
            }
        }
        k1_przewijane_koniec(o, m, p);
    } else {
        bez_radia(o, m);
    }
    bluetooth_kod_rysuj(o, m);
}

/* The button under (x, y): the device's place * P_N + P_*, or -1. */
static int pod(int32_t x, int32_t y)
{
    struct linia l[LINIE_MAKS];
    int32_t wys;
    int n = linie(l, &wys);
    y = bt.l.stan == K1_BT_WLACZONY ? k1_przewijane_y(lista(wys), y) : -1;
    for (int i = 0; i < n && y >= 0; i++) {
        struct k1_przycisk p[P_N];
        int j;
        if (l[i].urz == NULL)
            continue;
        j = k1_przycisk_pod(p, przyciski(l[i].urz, l[i].y - 3, p), x, y);
        if (j >= 0)
            return (int)(l[i].urz - bt.l.u) * P_N + j;
    }
    return -1;
}

int bluetooth_najechanie(int32_t x, int32_t y)
{
    int nowy = x < 0 ? -1 : pod(x, y);
    if (nowy == najechany)
        return 0;
    najechany = nowy;
    return 1;
}

int bluetooth_klik(int32_t x, int32_t y)
{
    int c = pod(x, y);
    const struct k1_btk_urz *u;
    if (x >= PRZEL_X - 6 && x < PRZEL_X + 42 && y >= PRZEL_Y - 6 && y < PRZEL_Y + 26) {
        if (bt.l.stan >= K1_BT_WYLACZONY && bt.l.stan <= K1_BT_WLACZONY) {
            k1_log(TAG, "bluetooth: przełącznik");
            k1_btk_wlacz(&bt, bt.l.stan == K1_BT_WYLACZONY);
        }
        return 1;
    }
    if (c < 0)
        return 0;
    u = &bt.l.u[c / P_N];
    if (c % P_N == P_ZAPOMNIJ) {
        k1_log(TAG, "bluetooth: zapomnij urządzenie %d", c / P_N + 1);
        k1_btk_dzialaj(&bt, &u->adr, K1_BT_D_ZAPOMNIJ);
    } else {
        int co = u->bity & K1_BT_U_PRACUJE ? K1_BT_D_PRZERWIJ : !(u->bity & K1_BT_U_SPAROWANE) ? K1_BT_D_PAROWANIE :
                 u->bity & K1_BT_U_POLACZONE ? K1_BT_D_ROZLACZ : K1_BT_D_POLACZ;
        k1_log(TAG, "bluetooth: urządzenie %d — działanie %d", c / P_N + 1, co);
        k1_btk_dzialaj(&bt, &u->adr, co);
    }
    return 1;
}

int bluetooth_przewin(int32_t x, int32_t y, int32_t d)
{
    struct linia l[LINIE_MAKS];
    int32_t wys;
    (void)linie(l, &wys);
    if (sekcja != S_BLUETOOTH || bt.l.stan != K1_BT_WLACZONY || x < TRESC_X || y < LISTA_Y)
        return 0;
    return k1_przewijane_ruch(lista(wys), d, WIERSZ);
}

int bluetooth_jest(void)
{
    return k1_btk_jest(&bt);
}

void bluetooth_kanal(int fd)
{
    k1_btk_kanal(&bt, fd);
    apl.kanaly[4].fd = bt.fd;
    k1_apl_odswiez(&apl);
}

void bluetooth_dane(void)
{
    int co = k1_btk_odbierz(&bt);
    apl.kanaly[4].fd = bt.fd;
    if (co & K1_BTK_PYTANIE)
        bluetooth_kod_nowe();
    if (co != 0) /* the section on the list may have come or gone too */
        k1_apl_odswiez(&apl);
}

void bluetooth_pokazany(int tak)
{
    k1_btk_szukaj(&bt, tak);
    najechany = -1;
}
