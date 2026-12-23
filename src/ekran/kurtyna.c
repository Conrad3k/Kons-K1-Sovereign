/* K1 ekran — the curtain (0.29.0, ADR 0110): what lies over the desktop while nobody has given the password, and how it
 * comes and goes. Part of ekran (ekran.h).
 *
 * Three things over the scene, each with a strength 0..PELNA that moves in time:
 *   the curtain — a painted wallpaper under a night shade (k1_tlo_hasla), another one at random each time; over all windows
 *       while the vault is locked (the start) or nadzorca locked the session (BLOKADA, after sleep). After the password
 *       of the start it waits for the desktop to be there, then uncovers it; after BLOKADA it goes at once;
 *   the panel — the password screen's surface (logowanie draws it on nothing: the clock, the field), over the curtain; it
 *       comes up a little from below, and when logowanie ends, its last picture goes away;
 *   the dark — over everything: the start with a password comes out of black, sleep goes into it (sen_ekran.c).
 * While the session is locked nothing of the desktop is composed (kurtyna_zaslania), no window is described to the tests
 * and none gets a key or a click (wskaznik.c): only the password screen, and when there is none — nobody.
 * Without motion (K1_UST_OPIS: a test reads the screen) every change is immediate. */
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

#include <linux/input-event-codes.h>

#include "ekran.h"
#include "k1_log.h"
#include "k1_rysuj.h"

#define PELNA 256
#define WYLANIA_S 0.40   /* the start: the picture comes out of black */
#define ODSLANIA_S 0.45  /* the curtain goes: the desktop comes through */
#define ZASLANIA_S 0.30  /* it comes over a picture (the vault said late that it is locked) */
#define PANEL_WCHODZI_S 0.35
#define PANEL_ODCHODZI_S 0.20
#define PANEL_RUCH 14    /* interface px the panel comes up by */
#define PULPIT_S 0.12    /* the desktop is there: its last pieces come in this time */
#define PULPIT_SAM_S 1.5 /* the desktop layer without the two bars (the welcome screen) */
#define PULPIT_MAKS_S 8.0 /* no desktop so long after the password: the curtain goes anyway */

struct ruch {
    int od, cel;
    double t0, czas; /* czas 0: it stands at `cel` */
};

static struct ruch kurtyna, panel, ciemnosc;
static struct k1_obraz tlo; /* the curtain's picture; px NULL: none (nothing to draw) */
static int wariant = -1;
static int blokada;         /* BLOKADA of nadzorca */
static double pulpit_od;    /* the vault is open: the curtain waits for the desktop since then (0: it does not wait) */
static double pulpit_warstwa, pulpit_jest; /* since when the desktop layer / the whole desktop is there (0: not yet) */
static struct {             /* the last picture of a password screen that ended */
    const uint32_t *mem, *px;
    size_t rozmiar;
    int32_t x, y, w, h;
} odchodzi;

/* --- the movement --- */
static int teraz(const struct ruch *r)
{
    double u = r->czas > 0 ? (k1_teraz() - r->t0) / r->czas : 1;
    if (u >= 1)
        return r->cel;
    u = u < 0 ? 1 : 1 - u;
    return r->cel - (int)((double)(r->cel - r->od) * u * u * u); /* quick at first, then it settles */
}

static void rusz(struct ruch *r, int cel, double czas)
{
    r->od = teraz(r);
    r->cel = cel;
    r->t0 = k1_teraz();
    r->czas = s.ust[K1_UST_OPIS] || r->od == cel ? 0 : czas;
    uszkodz(0, 0, s.W, s.H);
}

/* 1: it still moves (the whole screen is drawn again); its last frame is drawn too. */
static int rusza_sie(struct ruch *r)
{
    if (r->czas <= 0)
        return 0;
    if (k1_teraz() - r->t0 >= r->czas)
        r->czas = 0;
    uszkodz(0, 0, s.W, s.H);
    return 1;
}

/* --- the curtain --- */

/* Its picture at the screen's size: another wallpaper than the last one (not a secret — the clock's microseconds do). */
static void namaluj(int nowy)
{
    struct timespec t;
    if (nowy || wariant < 0) {
        clock_gettime(CLOCK_REALTIME, &t);
        wariant = wariant < 0 ? (int)(t.tv_nsec / 1000 % K1_TAPETY)
                              : (wariant + 1 + (int)(t.tv_nsec / 1000 % (K1_TAPETY - 1))) % K1_TAPETY;
    }
    free(tlo.px);
    tlo = (struct k1_obraz){ malloc((size_t)s.W * (size_t)s.H * sizeof(uint32_t)), (uint32_t)s.W, (uint32_t)s.H, (uint32_t)s.W };
    if (tlo.px == NULL)
        k1_koniec(TAG, "brak pamięci na tło ekranu hasła");
    k1_tlo_hasla(&tlo, wariant);
}

int kurtyna_zablokowane(void)
{
    return blokada || ustawienia_zablokowane();
}

int kurtyna_zaslania(void)
{
    return tlo.px != NULL && teraz(&kurtyna) >= PELNA;
}

int kurtyna_rysuje(void)
{
    return tlo.px != NULL || teraz(&ciemnosc) > 0 || odchodzi.px != NULL;
}

void kurtyna_start(void)
{
    if (!ustawienia_zablokowane())
        return;
    namaluj(1);
    kurtyna = (struct ruch){ PELNA, PELNA, 0, 0 };
    ciemnosc = (struct ruch){ PELNA, PELNA, 0, 0 };
    k1_log(TAG, "kurtyna: magazyn czeka na hasło (tapeta %d)", wariant);
}

/* The first frame (black) is on the screen: from now on the picture comes out of the dark. */
void kurtyna_po_starcie(void)
{
    if (ciemnosc.cel == PELNA)
        rusz(&ciemnosc, 0, WYLANIA_S);
}

/* The vault said how it is (zapis.c): locked — the curtain; open — away with it once the desktop is there. */
void kurtyna_magazyn(void)
{
    if (ustawienia_zablokowane() && tlo.px == NULL) {
        namaluj(1);
        rusz(&kurtyna, PELNA, ZASLANIA_S);
        k1_log(TAG, "kurtyna: magazyn czeka na hasło (tapeta %d)", wariant);
    } else if (!ustawienia_zablokowane() && tlo.px != NULL && !blokada && kurtyna.cel != 0 && pulpit_od <= 0) {
        pulpit_od = k1_teraz();
        pulpit_warstwa = pulpit_jest = 0;
    }
}

/* What the windows had of the user's hand: a full screen, a button held, Alt+Tab, the keys a zone's guest saw go down,
 * K1's security screen. */
void kurtyna_pusc_wszystko(void)
{
    int i = zabezpieczenia();
    pelny_koniec("blokada albo sen");
    wskaznik_puszczony();
    klawisze_koniec();
    for (int n = 0; i >= 0 && n < 2; n++) /* Esc: from the password's form to the menu, from the menu to the desktop */
        wyslij(s.p[i].kl, k1_komunikat_nowy(K1_KOM_KLAWISZ, s.p[i].id, KEY_ESC, 1, 0, 0, 0));
    s.przyciski = s.wcisniety = 0;
}

void kurtyna_blokada(int zablokuj)
{
    if (zablokuj == blokada)
        return;
    if (zablokuj) {
        kurtyna_pusc_wszystko(); /* before the lock is in force: these still go to the windows */
        blokada = 1;
        pulpit_od = 0;
        namaluj(1);
        rusz(&kurtyna, PELNA, teraz(&ciemnosc) >= PELNA ? 0 : ZASLANIA_S);
        k1_log(TAG, "sesja zablokowana (tapeta %d)", wariant);
    } else {
        blokada = 0;
        if (!ustawienia_zablokowane())
            rusz(&kurtyna, 0, ODSLANIA_S);
        k1_log(TAG, "sesja odblokowana");
    }
    wskaznik_od_nowa();
}

/* The desktop is drawn: its layer and the two bars, in the final size of the screen, with the saved settings. */
static int pulpit_gotowy(void)
{
    int sh = powloka(), warstwy = 0, panele_ = 0;
    double t = k1_teraz();
    for (int i = 0; i < MAKS_POW && sh >= 0; i++)
        if (s.p[i].kl == sh && widac(&s.p[i])) {
            warstwy += s.p[i].rodzaj == K1_POW_PULPIT;
            panele_ += s.p[i].rodzaj == K1_POW_PANEL;
        }
    if (ustawienia_czeka() || s.nowy_tryb || warstwy == 0) {
        pulpit_warstwa = pulpit_jest = 0;
        return 0;
    }
    pulpit_warstwa = pulpit_warstwa > 0 ? pulpit_warstwa : t;
    if (panele_ < 2 && t - pulpit_warstwa < PULPIT_SAM_S)
        return 0;
    pulpit_jest = pulpit_jest > 0 ? pulpit_jest : t;
    return t - pulpit_jest >= PULPIT_S;
}

void kurtyna_nowy_rozmiar(void)
{
    if (tlo.px != NULL)
        namaluj(0);
}

/* --- the password screen's panel --- */
void kurtyna_panel(void)
{
    panel = (struct ruch){ 0, 0, 0, 0 };
    rusz(&panel, PELNA, PANEL_WCHODZI_S);
}

static void zwolnij_odchodzacy(void)
{
    if (odchodzi.mem != NULL)
        munmap((void *)(uintptr_t)odchodzi.mem, odchodzi.rozmiar);
    memset(&odchodzi, 0, sizeof odchodzi);
}

/* Surface p of logowanie is gone: its last picture stays until it has faded. 1: its memory is ours now. */
int kurtyna_panel_odchodzi(const struct pow *p)
{
    if (s.ust[K1_UST_OPIS] || tlo.px == NULL || !widac(p) || teraz(&ciemnosc) >= PELNA)
        return 0;
    zwolnij_odchodzacy();
    odchodzi.mem = p->mem, odchodzi.rozmiar = p->rozmiar;
    odchodzi.px = p->mem + (size_t)p->polowa * (size_t)p->w * (size_t)p->h;
    odchodzi.x = p->x, odchodzi.y = p->y, odchodzi.w = p->w, odchodzi.h = p->h;
    rusz(&panel, 0, PANEL_ODCHODZI_S);
    return 1;
}

int kurtyna_panel_pod(void)
{
    int kl = logowanie();
    for (int i = 0; i < MAKS_POW && kl >= 0; i++)
        if (s.p[i].kl == kl && widac(&s.p[i]))
            return i;
    return -1;
}

/* --- the dark --- */
void kurtyna_ciemnosc(int ciemno, double czas)
{
    rusz(&ciemnosc, ciemno ? PELNA : 0, czas);
    if (!ciemno && kurtyna_panel_pod() >= 0)
        kurtyna_panel();
}

int kurtyna_ciemno(void)
{
    return ciemnosc.cel == PELNA && ciemnosc.czas <= 0;
}

int kurtyna_bez_kursora(void)
{
    return teraz(&ciemnosc) > 0;
}

/* --- drawing --- */

/* d + (z - d) * a / 256 in n pixels */
static void przenik(uint32_t *d, const uint32_t *z, int32_t n, uint32_t a)
{
    uint32_t b = PELNA - a;
    for (int32_t i = 0; i < n; i++)
        d[i] = ((((d[i] & 0xff00ffu) * b + (z[i] & 0xff00ffu) * a) >> 8) & 0xff00ffu) |
               ((((d[i] >> 8) & 0xff00ffu) * b + ((z[i] >> 8) & 0xff00ffu) * a) & 0xff00ff00u);
}

/* The picture px (premultiplied, o.w x o.h at o.x, o.y) with the strength a over the scene inside r. */
static void naloz_obraz(const uint32_t *px, struct prost o, const struct prost *r, uint32_t a)
{
    struct k1_obraz caly = { (uint32_t *)(uintptr_t)px, (uint32_t)o.w, (uint32_t)o.h, (uint32_t)o.w };
    struct prost k = o;
    uint32_t w[256];
    if (a >= PELNA) {
        k1_skladaj(&s.scena, &caly, o.x, o.y, r->x, r->y, r->w, r->h);
        return;
    }
    if (!przetnij(&k, r))
        return;
    for (int32_t y = k.y; y < k.y + k.h; y++)
        for (int32_t x = k.x, n; x < k.x + k.w; x += n) { /* a piece of a row at a time, weakened */
            const uint32_t *z = px + (size_t)(y - o.y) * (size_t)o.w + (size_t)(x - o.x);
            n = k.x + k.w - x < 256 ? k.x + k.w - x : 256;
            for (int32_t i = 0; i < n; i++)
                w[i] = ((((z[i] & 0xff00ffu) * a) >> 8) & 0xff00ffu) | ((((z[i] >> 8) & 0xff00ffu) * a) & 0xff00ff00u);
            struct k1_obraz kawalek = { w, (uint32_t)n, 1, (uint32_t)n };
            k1_skladaj(&s.scena, &kawalek, x, y, x, y, n, 1);
        }
}

void kurtyna_rysuj(const struct prost *r)
{
    int a = teraz(&kurtyna), p = teraz(&panel), i = kurtyna_panel_pod();
    int32_t dy = na_ekran(PANEL_RUCH) * (PELNA - p) / PELNA;
    for (int32_t y = r->y; tlo.px != NULL && a > 0 && y < r->y + r->h; y++) {
        uint32_t *d = s.scena.px + (size_t)y * s.scena.krok + (size_t)r->x;
        const uint32_t *z = tlo.px + (size_t)y * tlo.krok + (size_t)r->x;
        if (a >= PELNA)
            memcpy(d, z, (size_t)r->w * sizeof *d);
        else
            przenik(d, z, r->w, (uint32_t)a);
    }
    if (i >= 0) {
        const struct pow *q = &s.p[i];
        naloz_obraz(q->mem + (size_t)q->polowa * (size_t)q->w * (size_t)q->h, (struct prost){ q->x, q->y + dy, q->w, q->h }, r,
                    (uint32_t)p);
    } else if (odchodzi.px != NULL) {
        naloz_obraz(odchodzi.px, (struct prost){ odchodzi.x, odchodzi.y, odchodzi.w, odchodzi.h }, r, (uint32_t)p);
    }
}

void kurtyna_ciemnosc_rysuj(const struct prost *r)
{
    uint32_t a = (uint32_t)teraz(&ciemnosc), b = PELNA - a;
    for (int32_t y = r->y; a > 0 && y < r->y + r->h; y++) {
        uint32_t *d = s.scena.px + (size_t)y * s.scena.krok + (size_t)r->x;
        for (int32_t x = 0; x < r->w; x++)
            d[x] = ((((d[x] & 0xff00ffu) * b) >> 8) & 0xff00ffu) | ((((d[x] >> 8) & 0xff00ffu) * b) & 0xff00ff00u);
    }
}

/* --- the main loop: how soon it must come back (ms, -1: no need) --- */
int kurtyna_czas_ms(void)
{
    int rusza, ms = -1;
    if (sen_ekran_zgaszony())
        return -1; /* nobody sees it; the picture comes back with a movement of its own */
    if (pulpit_od > 0) {
        if (pulpit_gotowy() || k1_teraz() - pulpit_od >= PULPIT_MAKS_S) {
            k1_log(TAG, "kurtyna: pulpit gotowy po %.1f s — odsłaniam", k1_teraz() - pulpit_od);
            pulpit_od = 0;
            rusz(&kurtyna, 0, ODSLANIA_S);
        } else {
            ms = 40;
        }
    }
    rusza = rusza_sie(&kurtyna) | rusza_sie(&panel) | rusza_sie(&ciemnosc);
    if (rusza)
        return s.flip_w_toku ? -1 : s.brak_flip ? 16 : 0; /* the flip's event wakes the loop */
    if (odchodzi.px != NULL && panel.cel == 0)
        zwolnij_odchodzacy();
    if (tlo.px != NULL && kurtyna.cel == 0) {
        free(tlo.px);
        memset(&tlo, 0, sizeof tlo);
    }
    return ms;
}
