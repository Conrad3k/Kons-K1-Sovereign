/* K1 — the bar of a zone's window as ekran draws it (src/ekran/strefy.c, strefy_pliki.c, strefy_dzwiek.c, skala.c) at every
 * interface scale: the bar's colour from edge to edge, also with the button "Pliki" in its middle, and the same pixels
 * whether the bar is composed whole or in pieces. The test zone has no button (0.28.5: at 125 % a fifth of the bar of
 * Firefox stayed unpainted on the right — measuring the button's text ended the scale the bar was being drawn at), so
 * this test takes the windows of the zones that have one. The rest of ekran is stubs here. */
#include <stdlib.h>
#include <string.h>

#include "ekran.h"
#include "k1_jezyk.h"
#include "k1_ramka.h"
#include "k1_rysuj.h"
#include "k1_skala.h"
#include "k1_test_host.h"

#define SZER 1920
#define WYS 1200
#define NIC 0xffff00ffu /* the scene before the bar: nothing of K1 has this colour */

struct stan s;
static uint32_t barwa;

/* ---- the parts of ekran the bar asks ---- */
int przetnij(struct prost *a, const struct prost *b)
{
    int32_t x0 = a->x > b->x ? a->x : b->x, y0 = a->y > b->y ? a->y : b->y;
    int32_t x1 = a->x + a->w < b->x + b->w ? a->x + a->w : b->x + b->w;
    int32_t y1 = a->y + a->h < b->y + b->h ? a->y + a->h : b->y + b->h;
    if (x1 <= x0 || y1 <= y0)
        return 0;
    *a = (struct prost){ x0, y0, x1 - x0, y1 - y0 };
    return 1;
}
int strefy_kolor(int i, uint32_t *kolor)
{
    (void)i;
    *kolor = barwa;
    return 1;
}
void uszkodz(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x, (void)y, (void)w, (void)h; }
int pelny_jest(const struct pow *p) { return p == NULL; }
int powloka(void) { return -1; }
void wyslij(int kl, struct k1_komunikat m) { (void)kl, (void)m; }
int schowek_notka(const struct pow *p) { return p == NULL; }
int rozmiar_brzeg(const struct pow *p, int32_t x, int32_t y) { return (void)p, (void)x, (void)y, 0; }
int rozmiar_ksztalt(int kraw) { return kraw; }
int rozmiar_tytul(int i) { return i; }
void rozmiar_start(int i, int kraw) { (void)i, (void)kraw; }
void rozmiar_przelacz(int i) { (void)i; }
void minimalizuj(int i) { (void)i; }
void zamknij_okno(int i) { (void)i; }
double czas_procesora(void) { return 0; }
void witaj(int kl) { (void)kl; }
int opis_rekord(struct k1_opis_el *e, int rodzaj, unsigned stan, uint32_t okno, int32_t x, int32_t y, int32_t w, int32_t h,
                const char *nazwa)
{
    return (void)e, (void)rodzaj, (void)stan, (void)okno, (void)x, (void)y, (void)w, (void)h, nazwa != NULL;
}

static uint32_t *scena(void)
{
    for (size_t i = 0; i < (size_t)SZER * WYS; i++)
        s.scena.px[i] = NIC;
    return s.scena.px;
}

static uint32_t px(int32_t x, int32_t y)
{
    return s.scena.px[(size_t)y * SZER + (size_t)x] & 0xffffffu;
}

/* The bar of window p (its colour `tlo`): the empty rows over and under what is on it painted from edge to edge, and
 * nothing of the scene left anywhere on it but at the rounded corners. */
static void caly(const struct pow *p, uint32_t tlo)
{
    struct prost f = strefa_obszar(p);
    int32_t rog = p->maks ? 0 : na_ekran(12), zostalo = 0, inne = 0;
    for (int32_t y = f.y; y < p->y; y++)
        for (int32_t x = f.x + (y < f.y + rog ? rog : 0); x < f.x + f.w - (y < f.y + rog ? rog : 0); x++)
            zostalo += px(x, y) == (NIC & 0xffffffu);
    for (int32_t x = f.x + rog; x < f.x + f.w - rog; x++) /* 3 px over the picture: under the buttons, no text */
        inne += px(x, p->y - na_ekran(3)) != tlo;
    EXPECT(zostalo == 0);
    EXPECT(inne == 0);
    if (!p->maks) /* the frame next to the picture on the other three sides */
        EXPECT(px(p->x + p->w, p->y + p->h / 2) == tlo && px(p->x - 1, p->y + p->h / 2) == tlo &&
               px(p->x + p->w / 2, p->y + p->h) == tlo);
}

static void rysuj(const struct pow *p, const struct prost *k)
{
    strefa_ramka(p, k);
    EXPECT(k1_skala() == 100); /* ekran composes at 100 % outside its elements */
}

static void okno(int skala, int nr, int maks, int do_zapisania)
{
    static uint32_t cala[(size_t)SZER * WYS];
    const struct prost ekran = { 0, 0, SZER, WYS };
    struct k1_komunikat m = k1_komunikat_nowy(K1_KOM_STREFA_PLIKI_STAN, 0, nr, do_zapisania, do_zapisania == 0, 0, 0);
    struct pow *p = &s.p[0];
    s.ust[K1_UST_SKALA_EKRANU] = skala;
    s.kl[0].rola = K1_ROLA_STREFA;
    s.kl[0].apl = nr;
    s.kl[0].pamieta = 1;
    *p = (struct pow){ .uzyta = 1, .rodzaj = K1_POW_OKNO, .okno = 7, .widoczna = 1, .maks = maks };
    p->x = maks ? 0 : 101, p->y = 150, p->w = maks ? SZER : 1501, p->h = 901;
    strefa_pliki_komunikat(0, &m);
    EXPECT(szer_tekstu(K1_CZ_MALA_MOCNA, "Pliki") > 0 && k1_skala() == 100);
    EXPECT((strefa_pliki_lewa(p) != INT32_MAX) == (k1_strefa_z_plikami(nr) != 0));
    for (int fokus = 0; fokus < 2; fokus++) {
        s.fokus = fokus ? 0 : -1;
        scena();
        rysuj(p, &ekran);
        caly(p, fokus ? barwa : px(p->x + na_ekran(14), p->y - na_ekran(3)));
        memcpy(cala, s.scena.px, sizeof cala);
        scena(); /* in pieces: as after a pointer or a button moved over the bar */
        for (int32_t x = 0; x < SZER; x += 331)
            for (int32_t y = 0; y < WYS; y += 173)
                rysuj(p, &(struct prost){ x, y, x + 331 > SZER ? SZER - x : 331, y + 173 > WYS ? WYS - y : 173 });
        EXPECT(memcmp(cala, s.scena.px, sizeof cala) == 0);
    }
    strefa_pliki_koniec(nr);
}

int main(void)
{
    static const int skale[] = { 75, 100, 125, 150 };
    int z_przyciskiem = 0;
    s.scena = (struct k1_obraz){ malloc((size_t)SZER * WYS * 4), SZER, WYS, SZER };
    s.W = SZER, s.H = WYS;
    s.strefa_okno = -1;
    if (s.scena.px == NULL)
        return 1;
    for (size_t i = 0; i < sizeof skale / sizeof skale[0]; i++)
        for (int nr = 1; nr <= K1_STREFY_MAKS; nr++) {
            if (k1_strefa(nr) == NULL)
                continue;
            z_przyciskiem += k1_strefa_z_plikami(nr) != 0;
            barwa = nr % 2 ? 0x2b2a33u : 0xf0f0f4u; /* a dark app, a light one */
            for (int maks = 0; maks < 2; maks++)
                okno(skale[i], nr, maks, nr % 3);
        }
    EXPECT(z_przyciskiem >= 4 * 3); /* the browser's sessions and the Sklep's applications */
    free(s.scena.px);
    return K1_TEST_KONIEC("test_pasek_strefy");
}
