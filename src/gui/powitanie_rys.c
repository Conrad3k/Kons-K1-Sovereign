/* K1 gui — the welcome screen's layout and drawing (0.28.0, #114, ADR 0101). Pure: a view (struct pw_widok) → pixels,
 * the same for the desktop layer (powitanie.c) and the host picture (podglad_powitania).
 *
 * One card in the middle of the screen, over the wallpaper. The start: K1's sign stands where the boot picture had it and
 * moves up into the card, which comes in under it. A step's content comes in from the side it lies on; the theme changes
 * by mixing the colours of both. Nothing moves when nobody clicks: at rest no frame is drawn. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_menu.h"
#include "k1_opis_klient.h"
#include "k1_skala.h"
#include "k1_skaluj.h"
#include "k1_wycinek.h"
#include "powitanie.h"

#define MARGINES 36
#define ZNAK_START 88.0f /* the sign as on the boot picture (narzedzia/ekran_startowy.c) */
#define ZNAK_START_Y (-28)
#define NAPIS_START_Y 56
#define ZNAK_KARTY 44.0f
#define ZNAK_KARTY_Y 56
#define TYTUL_Y 120
#define PODTYTUL_Y 146
#define WYBOR_Y 172
#define WYBOR_W 276
#define WYBOR_H 212
#define UWAGA_Y 420
#define PRZ_H 40
#define PRZ_Y (PW_KARTA_H - 28 - PRZ_H)
#define PODGLAD_W (WYBOR_W - 24)
#define PODGLAD_H 148

struct rysunek { /* the card on the part of the layer being drawn */
    struct k1_obraz *o;
    struct k1_motyw m;
    const struct pw_widok *w;
    int32_t x, y; /* the card's top left in `o` */
};

static float miedzy(float x, float a, float b) /* how far x is from a to b, 0..1 */
{
    return x <= a ? 0.0f : x >= b ? 1.0f : (x - a) / (b - a);
}

static float gladko(float t) /* slow, fast, slow */
{
    return t * t * (3.0f - 2.0f * t);
}

static float hamuj(float t) /* fast, then slower */
{
    float r = 1.0f - t;
    return 1.0f - r * r * r;
}

static uint32_t mieszaj(uint32_t a, uint32_t b, float t)
{
    uint32_t w = 0;
    for (int i = 0; i < 24; i += 8) {
        float x = (float)((a >> i) & 0xff), y = (float)((b >> i) & 0xff);
        w |= (uint32_t)(x + (y - x) * t + 0.5f) << i;
    }
    return w;
}

/* The theme on its way from the other one to the chosen one. */
static struct k1_motyw motyw_teraz(const struct pw_widok *w)
{
    const struct k1_motyw *z = k1_motyw(!w->wybor[PW_KROK_MOTYW]), *do_ = k1_motyw(w->wybor[PW_KROK_MOTYW]);
    float t = gladko(w->zmiana);
    struct k1_motyw m = *do_;
    if (t >= 1.0f)
        return m;
    m.tlo = mieszaj(z->tlo, do_->tlo, t);
    m.pole = mieszaj(z->pole, do_->pole, t);
    m.linia = mieszaj(z->linia, do_->linia, t);
    m.najechanie = mieszaj(z->najechanie, do_->najechanie, t);
    m.zaznaczenie = mieszaj(z->zaznaczenie, do_->zaznaczenie, t);
    m.tekst = mieszaj(z->tekst, do_->tekst, t);
    m.tekst2 = mieszaj(z->tekst2, do_->tekst2, t);
    m.tekst3 = mieszaj(z->tekst3, do_->tekst3, t);
    m.akcent = mieszaj(z->akcent, do_->akcent, t);
    m.na_akcencie = mieszaj(z->na_akcencie, do_->na_akcencie, t);
    m.akcent_tekst = mieszaj(z->akcent_tekst, do_->akcent_tekst, t);
    return m;
}

/* ---- the layout ---- */

static int32_t karta_x(int32_t szer)
{
    return (szer - PW_KARTA_W) / 2;
}

static int32_t karta_y(int32_t wys)
{
    return (wys - PW_KARTA_H) / 2;
}

int pw_z_kartami(int krok)
{
    return krok == PW_KROK_JEZYK || krok == PW_KROK_MOTYW || krok == PW_KROK_SPOSOB;
}

int pw_dostepna(const struct pw_widok *w, int karta)
{
    return w->krok != PW_KROK_SPOSOB || karta != PW_INSTALUJ || w->instaluje;
}

void pw_karta(int32_t szer, int32_t wys, int i, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *x = karta_x(szer) + MARGINES + i * (WYBOR_W + 16);
    *y = karta_y(wys) + WYBOR_Y;
    *w = WYBOR_W;
    *h = WYBOR_H;
}

void pw_przyciski(int32_t szer, int32_t wys, const struct pw_widok *w, struct k1_przycisk p[2])
{
    int32_t y = karta_y(wys) + PRZ_Y;
    memset(p, 0, 2 * sizeof *p);
    if (w->krok >= PW_KROK_INSTALATOR)
        return;
    p[0].etykieta = w->krok == PW_KROK_KONIEC ? T("Zaczynajmy")
                    : w->krok == PW_KROK_SPOSOB && w->wybor[PW_KROK_SPOSOB] == PW_INSTALUJ ? T("Otwórz Instalator")
                    : w->krok == PW_KROK_SPOSOB && w->na_dysku ? T("Otwórz K1")
                                                               : T("Dalej");
    p[0].w = k1_tekst_szer(K1_CZ_TEKST_MOCNA, p[0].etykieta) + 48;
    p[0].x = karta_x(szer) + PW_KARTA_W - MARGINES - p[0].w;
    p[0].styl = K1_PRZ_GLOWNY;
    p[0].y = p[1].y = y;
    p[0].h = p[1].h = PRZ_H;
    if (w->krok == PW_KROK_JEZYK)
        return;
    p[1].etykieta = T("Wstecz");
    p[1].w = k1_tekst_szer(K1_CZ_TEKST_MOCNA, p[1].etykieta) + 40;
    p[1].x = karta_x(szer) + MARGINES;
    p[1].styl = K1_PRZ_ZWYKLY;
}

int pw_pod(int32_t szer, int32_t wys, const struct pw_widok *w, int32_t x, int32_t y)
{
    struct k1_przycisk p[2];
    int i;
    if (w->krok >= PW_KROK_INSTALATOR || w->wejscie < 1.0f)
        return PW_NIC;
    pw_przyciski(szer, wys, w, p);
    if ((i = k1_przycisk_pod(p, 2, x, y)) >= 0)
        return i == 0 ? PW_DALEJ : PW_WSTECZ;
    for (i = 0; i < 2 && pw_z_kartami(w->krok); i++) {
        int32_t kx, ky, kw, kh;
        pw_karta(szer, wys, i, &kx, &ky, &kw, &kh);
        if (x >= kx && x < kx + kw && y >= ky && y < ky + kh)
            return pw_dostepna(w, i) ? i : PW_NIC;
    }
    return PW_NIC;
}

void pw_podglad_rozmiar(uint32_t *w, uint32_t *h)
{
    *w = (uint32_t)k1_na_ekran(PODGLAD_W);
    *h = (uint32_t)k1_na_ekran(PODGLAD_H);
}

/* Drawn three times larger and shrunk: at its own size the edges of the waves are jagged. */
uint32_t *pw_podglad_tapety(int wariant)
{
    uint32_t w, h, *duzy, *maly;
    pw_podglad_rozmiar(&w, &h);
    duzy = malloc((size_t)w * h * 9 * sizeof *duzy);
    maly = malloc((size_t)w * h * sizeof *maly);
    if (duzy != NULL && maly != NULL) {
        struct k1_obraz o = { duzy, 3 * w, 3 * h, 3 * w };
        k1_rysuj_tlo(&o, wariant);
        if (k1_skaluj(duzy, 3 * w, 3 * h, 3 * w, (struct k1_wycinek){ 0, 0, 3.0 * w, 3.0 * h }, maly, w, h, w) == 0) {
            free(duzy);
            return maly;
        }
    }
    free(duzy);
    free(maly);
    return NULL;
}

/* ---- drawing ---- */

struct akapit {
    struct k1_obraz *o;
    int32_t cx, y;
    enum k1_cz cz;
    uint32_t kolor;
};

static void linia_akapitu(const char *t, int nr, void *kontekst)
{
    const struct akapit *a = kontekst;
    k1_tekst(a->o, a->cz, a->cx - k1_tekst_szer(a->cz, t) / 2, a->y + nr * 20, t, a->kolor, 0);
}

/* Text in the middle of cx, wrapped to `szer`; returns the baseline below it. */
static int32_t akapit(struct k1_obraz *o, enum k1_cz cz, int32_t cx, int32_t y, int32_t szer, const char *t, uint32_t kolor)
{
    struct akapit a = { o, cx, y, cz, kolor };
    return y + 20 * k1_zawin(t, szer, cz, linia_akapitu, &a);
}

/* The frame of card i: chosen — the accent and a tick in the corner. */
static void ramka_wyboru(const struct rysunek *r, int i, int32_t x, int32_t y)
{
    int wybrana = r->w->wybor[r->w->krok] == i, nad = r->w->hover == i;
    float fx = (float)x, fy = (float)y, kx = fx + WYBOR_W - 22, ky = fy + 22;
    k1_obrys(r->o, fx, fy, WYBOR_W, WYBOR_H, 14, wybrana ? 2.0f : 1.0f,
             wybrana ? k1_kolor(r->m.akcent, 255) : k1_kolor(r->m.tekst, nad ? 70 : 26));
    if (!wybrana)
        return;
    k1_kolo(r->o, kx, ky, 11, k1_kolor(r->m.akcent, 255));
    k1_kreska(r->o, kx - 5, ky + 0.5f, kx - 1.5f, ky + 4, 2, k1_kolor(r->m.na_akcencie, 255));
    k1_kreska(r->o, kx - 1.5f, ky + 4, kx + 5, ky - 4, 2, k1_kolor(r->m.na_akcencie, 255));
}

static void tlo_wyboru(const struct rysunek *r, int i, int32_t x, int32_t y)
{
    k1_zaokraglony(r->o, (float)x, (float)y, WYBOR_W, WYBOR_H, 14,
                   k1_kolor(r->w->hover == i ? r->m.najechanie : r->m.pole, 255));
}

/* k1: bez tłumaczenia — each card in its own language, whatever is in force */
static const char *const JEZYKI[2][3] = {
    { "Dzień dobry", "Polski", "System i przeglądarka po polsku" }, /* k1: bez tłumaczenia */
    { "Hello", "English", "The system and the browser in English" }, /* k1: bez tłumaczenia */
};

static void karta_jezyka(const struct rysunek *r, int i, int32_t x, int32_t y)
{
    int32_t cx = x + WYBOR_W / 2;
    tlo_wyboru(r, i, x, y);
    k1_tekst(r->o, K1_CZ_TYTUL, cx - k1_tekst_szer(K1_CZ_TYTUL, JEZYKI[i][0]) / 2, y + 86, JEZYKI[i][0],
             k1_kolor(r->m.akcent_tekst, 255), 0);
    k1_prostokat(r->o, cx - 20, y + 112, 40, 1, k1_kolor(r->m.tekst, 40));
    k1_tekst(r->o, K1_CZ_TEKST_MOCNA, cx - k1_tekst_szer(K1_CZ_TEKST_MOCNA, JEZYKI[i][1]) / 2, y + 146, JEZYKI[i][1],
             k1_kolor(r->m.tekst, 255), 0);
    akapit(r->o, K1_CZ_MALA, cx, y + 170, WYBOR_W - 40, JEZYKI[i][2], k1_kolor(r->m.tekst2, 255));
}

/* The wallpaper at (x, y), its corners rounded; a card cut by the edge of the part drawn: only what is inside. */
static void tapeta(const struct rysunek *r, int32_t x, int32_t y)
{
    int32_t px0 = k1_na_ekran(x), py0 = k1_na_ekran(y), rog = k1_na_ekran(8);
    uint32_t w, h;
    pw_podglad_rozmiar(&w, &h);
    if (r->w->tapeta == NULL) {
        k1_zaokraglony(r->o, (float)x, (float)y, PODGLAD_W, PODGLAD_H, 8, k1_kolor(r->m.zaznaczenie, 255));
        return;
    }
    for (int32_t j = 0; j < (int32_t)h; j++)
        for (int32_t i = 0; i < (int32_t)w; i++) {
            int32_t dx = i < rog ? rog - i : i >= (int32_t)w - rog ? i - ((int32_t)w - rog - 1) : 0;
            int32_t dy = j < rog ? rog - j : j >= (int32_t)h - rog ? j - ((int32_t)h - rog - 1) : 0;
            if (dx * dx + dy * dy > rog * rog || px0 + i < 0 || py0 + j < 0 || px0 + i >= (int32_t)r->o->szer ||
                py0 + j >= (int32_t)r->o->wys)
                continue;
            r->o->px[(size_t)(py0 + j) * r->o->krok + (size_t)(px0 + i)] =
                0xff000000u | r->w->tapeta[(size_t)j * w + (size_t)i];
        }
}

/* The desktop in small, in the theme of card i: the wallpaper, a window, the bottom bar. */
static void karta_motywu(const struct rysunek *r, int i, int32_t x, int32_t y)
{
    const struct k1_motyw *t = k1_motyw(i);
    const char *n = i ? T("Ciemny") : T("Jasny");
    float ox = (float)x + 54, oy = (float)y + 32, px = (float)x + WYBOR_W / 2.0f - 44, py = (float)y + 12 + PODGLAD_H - 22;
    tlo_wyboru(r, i, x, y);
    tapeta(r, x + 12, y + 12);
    k1_cien(r->o, ox, oy, 168, 92, 8, 3, 10, 80);
    k1_zaokraglony(r->o, ox, oy, 168, 92, 8, k1_kolor(t->tlo, 255));
    k1_zaokraglony(r->o, ox + 12, oy + 12, 56, 6, 3, k1_kolor(t->tekst, 220));
    k1_kolo(r->o, ox + 154, oy + 15, 3, k1_kolor(t->tekst3, 255));
    k1_zaokraglony(r->o, ox + 12, oy + 30, 144, 18, 5, k1_kolor(t->pole, 255));
    k1_zaokraglony(r->o, ox + 20, oy + 37, 74, 4, 2, k1_kolor(t->tekst2, 200));
    k1_zaokraglony(r->o, ox + 12, oy + 54, 88, 4, 2, k1_kolor(t->tekst3, 200));
    k1_zaokraglony(r->o, ox + 116, oy + 68, 40, 14, 5, k1_kolor(t->akcent, 255));
    k1_zaokraglony(r->o, px, py, 88, 16, 6, k1_kolor(t->tlo, 245));
    for (int j = 0; j < 5; j++)
        k1_zaokraglony(r->o, px + 8 + (float)j * 15, py + 4, 8, 8, 2, k1_kolor(j == 0 ? t->akcent : t->tekst3, 255));
    k1_tekst(r->o, K1_CZ_TEKST_MOCNA, x + WYBOR_W / 2 - k1_tekst_szer(K1_CZ_TEKST_MOCNA, n) / 2, y + 190, n,
             k1_kolor(r->m.tekst, 255), 0);
}

/* A USB stick standing on its plug, `s` high. */
static void znak_pendrive(struct k1_obraz *o, float cx, float cy, uint32_t kolor)
{
    k1_obrys(o, cx - 9, cy - 16, 18, 24, 4, 2, kolor);
    k1_obrys(o, cx - 6, cy + 7, 12, 10, 1.5f, 2, kolor);
    k1_kolo(o, cx, cy - 8, 2, kolor);
}

/* What the two ways are called and what they do; `t`: the line under the name. */
static const char *sposob(const struct pw_widok *w, int i, const char **t)
{
    int pendrive = w->nosnik == K1_POWIT_PENDRIVE;
    if (w->na_dysku) { /* 0.28.5 (ADR 0106): this computer has a K1 already */
        *t = i == PW_INSTALUJ ? T("Dotychczasowe K1 zniknie razem z plikami. Zanim to się stanie, K1 zapyta.")
             : pendrive          ? T("Z plikami i ustawieniami, które już tu są.")
                                 : T("K1 uruchomi się ponownie, już z dysku. Płytę możesz wyjąć.");
        return i == PW_INSTALUJ ? T("Zainstaluj od nowa") : T("Użyj K1 z tego komputera");
    }
    *t = i != PW_INSTALUJ ? T("Dysk tego komputera zostaje nietknięty.")
         : w->komputer.znany && !(w->komputer.bity & K1_KOMP_UEFI)
             ? T("Najpierw włącz UEFI. Bez niego K1 z dysku się nie uruchomi.")
         : w->instaluje   ? T("Na dysku tego komputera, także obok Windowsa. Zanim coś zniknie z dysku, K1 zapyta.")
                          : T("K1 nie widzi nośnika, z którego wystartował. Potrzebny jest pendrive z K1.");
    return i == PW_INSTALUJ ? T("Zainstaluj K1") : pendrive ? T("Używaj z pendrive'a") : T("Wypróbuj bez instalowania");
}

static void karta_sposobu(const struct rysunek *r, int i, int32_t x, int32_t y)
{
    const struct pw_widok *w = r->w;
    int jest = pw_dostepna(w, i);
    int32_t cx = x + WYBOR_W / 2;
    const char *t, *n = sposob(w, i, &t);
    tlo_wyboru(r, i, x, y);
    k1_kolo(r->o, (float)cx, (float)y + 60, 32, k1_kolor(r->m.akcent, jest ? 34 : 16));
    if (i == PW_INSTALUJ)
        k1_ikona(r->o, K1_IK_DYSK, (float)cx - 16, (float)y + 44, 32, k1_kolor(jest ? r->m.akcent_tekst : r->m.tekst3, 255));
    else if (w->na_dysku)
        k1_rysuj_znak(r->o, (float)cx, (float)y + 60, 34);
    else
        znak_pendrive(r->o, (float)cx, (float)y + 60, k1_kolor(r->m.akcent_tekst, 255));
    k1_tekst(r->o, K1_CZ_TEKST_MOCNA, cx - k1_tekst_szer(K1_CZ_TEKST_MOCNA, n) / 2, y + 126, n,
             k1_kolor(jest ? r->m.tekst : r->m.tekst3, 255), 0);
    akapit(r->o, K1_CZ_MALA, cx, y + 150, WYBOR_W - 44, t, k1_kolor(r->m.tekst2, 255));
}

/* The last words: where the Instalator is — its line as in the Start menu. */
static void slowo(const struct rysunek *r, int32_t dx)
{
    int32_t cx = r->x + dx + PW_KARTA_W / 2, y = r->y + WYBOR_Y + 8, x = cx - 170;
    const char *co = r->w->trwale ? T("Pliki i ustawienia zapisują się na tym pendrivie.")
                                  : T("Pliki i ustawienia znikną po wyłączeniu komputera.");
    k1_cien(r->o, (float)x, (float)y, 340, 76, 14, 3, 14, 50);
    k1_zaokraglony(r->o, (float)x, (float)y, 340, 76, 14, k1_kolor(r->m.pole, 255));
    k1_obrys(r->o, (float)x, (float)y, 340, 76, 14, 1, k1_kolor(r->m.tekst, 26));
    k1_zaokraglony(r->o, (float)x + 16, (float)y + 16, 44, 44, 12, k1_kolor(r->m.akcent, 34));
    k1_ikona(r->o, K1_IK_DYSK, (float)x + 26, (float)y + 26, 24, k1_kolor(r->m.akcent_tekst, 255));
    k1_tekst(r->o, K1_CZ_TEKST_MOCNA, x + 76, y + 34, T("Instalator"), k1_kolor(r->m.tekst, 255), 0);
    k1_tekst(r->o, K1_CZ_MALA, x + 76, y + 54, T("Instalacja na dysku, Secure Boot"), k1_kolor(r->m.tekst2, 255), 250);
    y = akapit(r->o, K1_CZ_TEKST_MOCNA, cx, y + 118, 480, T("W każdej chwili możesz zainstalować K1 na tym komputerze."),
               k1_kolor(r->m.tekst, 255));
    y = akapit(r->o, K1_CZ_TEKST, cx, y + 6, 480, T("Otwórz Instalator w menu Start."), k1_kolor(r->m.tekst2, 255));
    akapit(r->o, K1_CZ_MALA, cx, y + 14, 480, co, k1_kolor(r->m.tekst2, 255));
}

static void tresc(const struct rysunek *r)
{
    static const char *const tytuly[] = { TS("Witaj w K1"), TS("Jasny czy ciemny?"), TS("Twój komputer"),
                                         TS("Jak chcesz używać K1?"), TS("Wszystko gotowe") };
    const struct pw_widok *w = r->w;
    int32_t dx = (int32_t)((1.0f - hamuj(w->tresc)) * 28.0f * (float)w->kierunek + (w->kierunek < 0 ? -0.5f : 0.5f));
    int32_t cx = r->x + dx + PW_KARTA_W / 2;
    const char *t = w->krok == PW_KROK_SPOSOB && w->na_dysku ? T("Na tym komputerze jest już K1") : k1_t(tytuly[w->krok]);
    k1_tekst(r->o, K1_CZ_TYTUL, cx - k1_tekst_szer(K1_CZ_TYTUL, t) / 2, r->y + TYTUL_Y, t, k1_kolor(r->m.tekst, 255), 0);
    if (w->krok == PW_KROK_JEZYK) /* both languages at once: the user is only choosing */
        /* k1: bez tłumaczenia */
        akapit(r->o, K1_CZ_TEKST, cx, r->y + PODTYTUL_Y, 560, "Wybierz język · Choose your language", k1_kolor(r->m.tekst2, 255));
    else if (w->krok == PW_KROK_KONIEC)
        akapit(r->o, K1_CZ_TEKST, cx, r->y + PODTYTUL_Y, 560,
               w->nosnik == K1_POWIT_PENDRIVE ? T("K1 działa teraz z pendrive'a.") : T("K1 działa teraz z płyty."),
               k1_kolor(r->m.tekst2, 255));
    else if (w->krok == PW_KROK_SPOSOB && w->na_dysku)
        akapit(r->o, K1_CZ_TEKST, cx, r->y + PODTYTUL_Y, 560, T("Używasz go dalej czy zaczynasz od zera?"),
               k1_kolor(r->m.tekst2, 255));
    else if (w->krok == PW_KROK_KOMPUTER)
        akapit(r->o, K1_CZ_TEKST, cx, r->y + PODTYTUL_Y, 560, T("Tak widzi go K1. Na dysku nic się jeszcze nie zmieniło."),
               k1_kolor(r->m.tekst2, 255));
    if (w->krok == PW_KROK_KONIEC) {
        slowo(r, dx);
        return;
    }
    if (w->krok == PW_KROK_KOMPUTER) {
        pw_komputer_rysuj(r->o, &r->m, &w->komputer, r->x + dx + MARGINES, r->y + WYBOR_Y, PW_KARTA_W - 2 * MARGINES);
        return;
    }
    for (int i = 0; i < 2; i++) {
        int32_t x = r->x + dx + MARGINES + i * (WYBOR_W + 16), y = r->y + WYBOR_Y;
        (w->krok == PW_KROK_JEZYK ? karta_jezyka : w->krok == PW_KROK_MOTYW ? karta_motywu : karta_sposobu)(r, i, x, y);
        ramka_wyboru(r, i, x, y);
    }
    if (w->krok != PW_KROK_SPOSOB)
        akapit(r->o, K1_CZ_MALA, cx, r->y + UWAGA_Y, 560, T("Zmienisz to też później: Ustawienia → Wygląd."),
               k1_kolor(r->m.tekst3, 255));
}

#define KROPKI (PW_KROK_KONIEC + 1)
/* Where we are: a dot for each step, the present one longer. */
static void kropki(const struct rysunek *r)
{
    float t = hamuj(r->w->tresc), x = (float)r->x + PW_KARTA_W / 2.0f - (KROPKI * 7 + (KROPKI - 1) * 8 + 15) / 2.0f;
    for (int i = 0; i <= PW_KROK_KONIEC; i++) {
        float ile = i == r->w->krok ? t : i == r->w->poprzedni ? 1.0f - t : 0.0f, w = 7 + 15 * ile;
        if (r->w->poprzedni == r->w->krok && i == r->w->krok)
            w = 22;
        k1_zaokraglony(r->o, x, (float)r->y + PRZ_Y + PRZ_H / 2.0f - 3.5f, w, 7, 3.5f,
                       k1_kolor(mieszaj(r->m.tekst3, r->m.akcent, ile), i <= r->w->krok ? 255 : 120));
        x += w + 8;
    }
}

static void znak(struct k1_obraz *o, int32_t ox, int32_t oy, int32_t szer, int32_t wys, float wejscie)
{
    float t = gladko(miedzy(wejscie, 0.3f, 1.0f)), zanik = 1.0f - miedzy(wejscie, 0.2f, 0.45f);
    float od = (float)(wys / 2 + ZNAK_START_Y), do_ = (float)(karta_y(wys) + ZNAK_KARTY_Y);
    k1_rysuj_znak(o, (float)(szer / 2 - ox), od + (do_ - od) * t - (float)oy, ZNAK_START + (ZNAK_KARTY - ZNAK_START) * t);
    if (zanik > 0.0f) /* k1: bez tłumaczenia — nazwa systemu */
        k1_tekst(o, K1_CZ_TYTUL, szer / 2 - k1_tekst_szer(K1_CZ_TYTUL, "Kons K1") / 2 - ox, wys / 2 + NAPIS_START_Y - oy,
                 "Kons K1", k1_kolor(K1_KREM, (uint32_t)(zanik * 255.0f)), 0);
}

void pw_rysuj(struct k1_obraz *o, int32_t ox, int32_t oy, int32_t szer, int32_t wys, const struct pw_widok *w)
{
    struct rysunek r = { o, motyw_teraz(w), w, karta_x(szer) - ox, karta_y(wys) - oy };
    float karta = hamuj(miedzy(w->wejscie, 0.35f, 0.8f)), t = miedzy(w->wejscie, 0.7f, 1.0f) * hamuj(w->tresc);
    struct k1_przycisk p[2];
    struct k1_obraz wn;
    struct rysunek rw = r;
    int32_t y = r.y + (int32_t)((1.0f - karta) * 24.0f + 0.5f);
    if (w->krok >= PW_KROK_INSTALATOR)
        return;
    if (karta > 0.0f) {
        k1_cien(o, (float)r.x, (float)y, PW_KARTA_W, PW_KARTA_H, 18, 6, 28, (uint32_t)(karta * 90.0f));
        k1_zaokraglony(o, (float)r.x, (float)y, PW_KARTA_W, PW_KARTA_H, 18, k1_kolor(r.m.tlo, (uint32_t)(karta * 255.0f)));
        k1_obrys(o, (float)r.x, (float)y, PW_KARTA_W, PW_KARTA_H, 18, 1, k1_kolor(r.m.tekst, (uint32_t)(karta * 24.0f)));
    }
    if (karta >= 1.0f && t > 0.0f) {
        wn = k1_wycinek(o, r.x + 2, r.y + 2, PW_KARTA_W - 4, PW_KARTA_H - 4); /* what comes from the side stays inside */
        rw.o = &wn;
        rw.x = r.x + 2 > 0 ? -2 : r.x;
        rw.y = r.y + 2 > 0 ? -2 : r.y;
        tresc(&rw);
        if (t < 1.0f) /* the content under a veil of the card's own colour, thinner and thinner */
            k1_prostokat(o, r.x + 2, r.y + TYTUL_Y - 30, PW_KARTA_W - 4, PRZ_Y - TYTUL_Y + 24, k1_kolor(r.m.tlo, (uint32_t)((1.0f - t) * 255.0f)));
        kropki(&rw);
        pw_przyciski(szer, wys, w, p);
        for (int i = 0; i < 2; i++) {
            if (p[i].w == 0)
                continue;
            p[i].x -= ox, p[i].y -= oy;
            k1_przycisk(o, &r.m, &p[i], K1_CZ_TEKST_MOCNA, w->hover == (i == 0 ? PW_DALEJ : PW_WSTECZ), 1);
        }
    }
    znak(o, ox, oy, szer, wys, w->wejscie);
}
