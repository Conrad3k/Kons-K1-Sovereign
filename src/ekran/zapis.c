/* K1 ekran — the settings saved in skarbiec (ADR 0015).
 *
 * fd 5 (from nadzorca, optional): a channel to skarbiec. At start ekran reads object
 * K1_OB_USTAWIENIA (waiting at most 1.5 s — without the channel or the object: defaults; since 0.8.1 an answer
 * that comes later, while skarbiec opens a vault of many GB, is still applied) and after every change it saves a
 * new version. Every value read back is checked like a USTAW message
 * (k1_ustawienie_poprawne): a bad value leaves the default (fail safe). The resolution is saved as
 * width × height (mode numbers differ between computers) and restored after the first frame.
 * 0.21.5 (#21): a vault locked with a password answers "locked" — ekran draws the password screen's background (no other
 * picture for a moment before or after the password screen) and keeps running; when nadzorca says the vault is open
 * (SKARB_STAN), the settings are read again and applied like late ones. Before 0.21.5 nadzorca stopped ekran then: the
 * screen went dark for about a second while a new one started. */
#include <fcntl.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include "ekran.h"
#include "k1_dokument.h"
#include "k1_jezyk.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_skarb_klient.h"
#include "k1_uslugi.h"
#include "predkosc.h"

#define FD_SKARBIEC 5
#define MAGIA "K1U5"   /* 0.21.0 step 8: K1U4 and the interface scale chosen */
#define MAGIA_K1U4 "K1U4" /* 0.8.2: room for 32 file types (with Podgląd for pictures) — still read */
#define TYPY_ZAPIS 30  /* room for file types in the saved settings; the others are in an object of their own */
#define ZAPIS_STARY 28 /* the settings without file types */
#define ZAPIS_K1U4 (ZAPIS_STARY + 4 * TYPY_ZAPIS + 8)

struct zapis {
    char magia[4];
    int32_t motyw, sekundy, mysz, tapeta, szer, wys;
    int32_t otwieranie[TYPY_ZAPIS]; /* K1_UST_OTWIERANIE + i */
    /* 0.28.0 (ADR 0100): K1_UST_JEZYK (0 Polish), as the refresh rate below: an older K1 reads the settings without it */
    int32_t jezyk;
    /* 0.25.12: K1_UST_ODSWIEZANIE (0 the largest) in the last place for file types, always 0 before — so K1U4 and K1U5
     * keep their size and an older K1 (the main branch, ADR 0090) reads these settings and only skips the rate */
    int32_t odswiezanie;
    int32_t skala;                  /* K1U5: K1_UST_SKALA (0 automatic) */
};
_Static_assert(sizeof(struct zapis) == ZAPIS_K1U4 + 4, "zapis ustawień: unexpected size");
_Static_assert(offsetof(struct zapis, skala) == ZAPIS_K1U4, "zapis ustawień: K1U5 is K1U4 and the scale after it");

/* 0.28.7: K1_OB_USTAWIENIA_TYPY — the settings of the file types past the 30th, written with the settings. An object of
 * its own: an older K1 (the main branch, ADR 0090) reads K1U5 as it was, knows neither these types nor this object, and
 * a K1 that finds no object has the defaults. 0 — a type this K1 does not know. */
#define MAGIA_TYPOW "K1T1"
struct zapis_typow {
    char magia[4];
    int32_t otwieranie[K1_TYPY_MIEJSCE - TYPY_ZAPIS]; /* K1_UST_OTWIERANIE + TYPY_ZAPIS + i */
};
_Static_assert(sizeof(struct zapis_typow) == 260, "zapis typów: unexpected size");

/* 0.30.0: K1_OB_USTAWIENIA_RESZTA — the settings added since then, one place each, the same way: an older K1 knows
 * nothing of it, a place that is 0 or not allowed leaves the default (K1_UST_GLADZIK is never 0; without its place the
 * touchpad has the speed chosen for the mouse, as before 0.30.0 — predkosc.h; the default of the others is 0). */
#define MAGIA_RESZTY "K1R1"
struct zapis_reszty {
    char magia[4];
    int32_t wartosci[15];
};
_Static_assert(sizeof(struct zapis_reszty) == 64, "zapis reszty ustawień: unexpected size");
static const int klucze_reszty[] = { K1_UST_GLADZIK, K1_UST_POWIADOMIENIA, K1_UST_POWIAD_STREFY, K1_UST_STREFA_CZASU }; /* whose place is which */
#define N_RESZTY ((int)(sizeof klucze_reszty / sizeof klucze_reszty[0]))

/* K1U5 and K1U4 are read (0.21.0: K1U4 has no scale — "automatic"; saved again as K1U5 at the next change). 0.11.0: the
 * older K1U1–K1U3 went — every vault opened once with 0.10.x was saved again as K1U4; older settings, never opened
 * since, are defaults now: a fail-safe start. */
static int skarb = -1;
static int32_t zapisana_szer, zapisana_wys;
static int czeka; /* 0.8.1: skarbiec was still opening a large vault at start — its answer comes later */
static int zablokowane; /* 0.21.5: the vault is locked with a password — the settings come after it opens */
static int nowy_magazyn; /* 0.28.5: a lasting vault without settings — its first ones are the start's language and theme */
static int ze_skarbca;  /* 0.28.0: the settings of the vault are in force — nadzorca's language and theme change nothing */

static void spoznione(const struct zapis *z, int n);

/* The settings of file types od..do_ - 1 (from 0) of `t` into `ust`; what this K1 cannot use leaves the default. */
static void typy_do_ustawien(const int32_t *t, int od, int do_, int ust[K1_UST_MAKS + 1])
{
    for (int i = od; i < do_ && i < K1_TYPY_MAKS; i++)
        if (k1_ustawienie_poprawne(K1_UST_OTWIERANIE + i, t[i - od]))
            ust[K1_UST_OTWIERANIE + i] = t[i - od];
}

/* The second object, asked for once skarbiec answered for the first one: the vault is open, the answer comes at once. */
static void typy_wczytaj(int ust[K1_UST_MAKS + 1])
{
    struct zapis_typow t;
    int tryb;
    if (k1_skarb_czytaj(skarb, K1_OB_USTAWIENIA_TYPY, &t, sizeof t, 1500, &tryb) == (int)sizeof t &&
        memcmp(t.magia, MAGIA_TYPOW, 4) == 0)
        typy_do_ustawien(t.otwieranie, TYPY_ZAPIS, K1_TYPY_MIEJSCE, ust);
}

static void reszta_wczytaj(int ust[K1_UST_MAKS + 1])
{
    struct zapis_reszty r;
    int tryb;
    if (k1_skarb_czytaj(skarb, K1_OB_USTAWIENIA_RESZTA, &r, sizeof r, 1500, &tryb) == (int)sizeof r &&
        memcmp(r.magia, MAGIA_RESZTY, 4) == 0 && k1_ustawienie_poprawne(K1_UST_GLADZIK, r.wartosci[0])) {
        for (int i = 0; i < N_RESZTY; i++)
            if (k1_ustawienie_poprawne(klucze_reszty[i], r.wartosci[i]))
                ust[klucze_reszty[i]] = r.wartosci[i];
        if (ust[K1_UST_STREFA_CZASU] != 0)
            k1_log(TAG, "strefa czasowa ze skarbca: %d", ust[K1_UST_STREFA_CZASU]);
    } else {
        ust[K1_UST_GLADZIK] = gladzik_jak_mysz(ust[K1_UST_MYSZ]);
        k1_log(TAG, "gładzik bez swojego zapisu: szybkość jak mysz (%d)", ust[K1_UST_GLADZIK] & K1_GLADZIK_PREDKOSC);
    }
}

static void reszta_zapisz(void)
{
    struct zapis_reszty r;
    memset(&r, 0, sizeof r);
    memcpy(r.magia, MAGIA_RESZTY, 4);
    for (int i = 0; i < N_RESZTY; i++)
        r.wartosci[i] = s.ust[klucze_reszty[i]];
    if (k1_skarb_zapisz(skarb, K1_OB_USTAWIENIA_RESZTA, &r, sizeof r) != 0)
        k1_log(TAG, "zapis reszty ustawień nieudany");
}

static void typy_zapisz(void)
{
    struct zapis_typow t;
    memset(&t, 0, sizeof t);
    memcpy(t.magia, MAGIA_TYPOW, 4);
    for (int i = TYPY_ZAPIS; i < K1_TYPY_MAKS; i++)
        t.otwieranie[i - TYPY_ZAPIS] = s.ust[K1_UST_OTWIERANIE + i];
    if (k1_skarb_zapisz(skarb, K1_OB_USTAWIENIA_TYPY, &t, sizeof t) != 0)
        k1_log(TAG, "zapis ustawień typów plików nieudany");
}

/* The saved settings `z` (n bytes) into `ust` (a copy of s.ust), each value checked; 0, or -1 for an unknown format. */
static int odczytaj(const struct zapis *z, int n, int ust[K1_UST_MAKS + 1])
{
    int k1u5 = n == (int)sizeof *z && memcmp(z->magia, MAGIA, 4) == 0;
    if (!k1u5 && (n != ZAPIS_K1U4 || memcmp(z->magia, MAGIA_K1U4, 4) != 0)) {
        k1_log(TAG, "zapisane ustawienia w nieznanym formacie — domyślne");
        return -1;
    }
    if (k1u5 && k1_ustawienie_poprawne(K1_UST_SKALA, z->skala))
        ust[K1_UST_SKALA] = z->skala;
    if (k1_ustawienie_poprawne(K1_UST_JEZYK, z->jezyk))
        ust[K1_UST_JEZYK] = z->jezyk;
    if (k1_ustawienie_poprawne(K1_UST_ODSWIEZANIE, z->odswiezanie))
        ust[K1_UST_ODSWIEZANIE] = z->odswiezanie;
    typy_do_ustawien(z->otwieranie, 0, TYPY_ZAPIS, ust);
    typy_wczytaj(ust);
    if (k1_ustawienie_poprawne(K1_UST_MOTYW, z->motyw))
        ust[K1_UST_MOTYW] = z->motyw;
    if (k1_ustawienie_poprawne(K1_UST_SEKUNDY, z->sekundy))
        ust[K1_UST_SEKUNDY] = z->sekundy;
    if (k1_ustawienie_poprawne(K1_UST_MYSZ, z->mysz))
        ust[K1_UST_MYSZ] = z->mysz;
    reszta_wczytaj(ust); /* after the mouse */
    if (k1_ustawienie_poprawne(K1_UST_TAPETA, z->tapeta))
        ust[K1_UST_TAPETA] = z->tapeta;
    if (z->szer >= K1_TRYB_MIN_SZER && z->szer <= K1_POW_MAKS_BOK && z->wys >= K1_TRYB_MIN_WYS && z->wys <= K1_POW_MAKS_BOK) {
        zapisana_szer = z->szer;
        zapisana_wys = z->wys;
    }
    k1_log(TAG, "ustawienia wczytane ze skarbca (tapeta %d, motyw %d, mysz %d, rozdzielczość %dx%d, skala %d, "
           "odświeżanie %d, język %d)",
           ust[K1_UST_TAPETA], ust[K1_UST_MOTYW], ust[K1_UST_MYSZ], (int)zapisana_szer, (int)zapisana_wys,
           ust[K1_UST_SKALA], ust[K1_UST_ODSWIEZANIE], ust[K1_UST_JEZYK]);
    ze_skarbca = 1;
    return 0;
}

/* The settings now, with the resolution `szer` × `wys`, to skarbiec (K1U5); `dlaczego`: logged when not a change. */
static void zapisz(int32_t szer, int32_t wys, const char *dlaczego)
{
    struct zapis z;
    if (skarb < 0)
        return;
    memcpy(z.magia, MAGIA, 4);
    z.motyw = s.ust[K1_UST_MOTYW];
    z.sekundy = s.ust[K1_UST_SEKUNDY];
    z.mysz = s.ust[K1_UST_MYSZ];
    z.tapeta = s.ust[K1_UST_TAPETA];
    z.szer = szer;
    z.wys = wys;
    memset(z.otwieranie, 0, sizeof z.otwieranie);
    for (int i = 0; i < TYPY_ZAPIS && i < K1_TYPY_MAKS; i++)
        z.otwieranie[i] = s.ust[K1_UST_OTWIERANIE + i];
    z.jezyk = s.ust[K1_UST_JEZYK];
    z.odswiezanie = s.ust[K1_UST_ODSWIEZANIE];
    z.skala = s.ust[K1_UST_SKALA];
    if (k1_skarb_zapisz(skarb, K1_OB_USTAWIENIA, &z, sizeof z) != 0)
        k1_log(TAG, "zapis ustawień nieudany");
    else if (dlaczego != NULL)
        k1_log(TAG, "ustawienia zapisane: %s", dlaczego);
    typy_zapisz();
    reszta_zapisz();
}

void ustawienia_wczytaj(void)
{
    struct zapis z;
    int tryb = -1, n;
    if (fcntl(FD_SKARBIEC, F_GETFD) < 0 || fcntl(FD_SKARBIEC, F_SETFL, O_NONBLOCK) != 0) {
        k1_log(TAG, "brak kanału do skarbca — ustawienia domyślne, bez zapisu");
        return;
    }
    skarb = FD_SKARBIEC;
    n = k1_skarb_czytaj(skarb, K1_OB_USTAWIENIA, &z, sizeof z, 1500, &tryb);
    if (n == -2) { /* the first frame does not wait for a vault of many GB: the answer is taken later */
        czeka = 1;
        k1_log(TAG, "skarbiec jeszcze otwiera magazyn — na razie ustawienia domyślne, zapisane po jego odpowiedzi");
        return;
    }
    if (n < 0 && tryb == K1_SKARB_ZABLOKOWANY) {
        zablokowane = 1;
        k1_log(TAG, "magazyn zablokowany hasłem — tło ekranu hasła, ustawienia po odblokowaniu");
        return;
    }
    if (n < 0) {
        k1_log(TAG, "brak zapisanych ustawień — domyślne (%s)", tryb == K1_SKARB_RAM ? "zapis tylko w pamięci" : "na dysku");
        nowy_magazyn = tryb == K1_SKARB_TRWALY;
        return;
    }
    if (odczytaj(&z, n, s.ust) == 0)
        jezyk_zmiana();
}

/* 0.28.0 (ADR 0100): the language of ekran's own words, and both — language and theme — to nadzorca, which keeps them in
 * grubenv for the next start and starts the zones in that language. */
void jezyk_zmiana(void)
{
    k1_jezyk_ustaw(s.ust[K1_UST_JEZYK]);
    zglos_jezyk();
}

/* nadzorca, after ekran's start: the language and the theme of grubenv. In force until the vault's settings come (the
 * password screen), or the user changes them. Saved only into a vault that has said it has no settings (0.28.5: the first
 * start after an installation — the vault keeps its language also when a stick opens it), without the resolution: a
 * stick's vault goes from screen to screen. */
void jezyk_od_nadzorcy(int32_t jezyk, int32_t motyw)
{
    if (ze_skarbca)
        return;
    s.ust[K1_UST_JEZYK] = jezyk;
    s.ust[K1_UST_MOTYW] = motyw;
    k1_jezyk_ustaw(jezyk);
    rozeslij_ustawienie(K1_UST_JEZYK);
    rozeslij_ustawienie(K1_UST_MOTYW);
    uszkodz(0, 0, s.W, s.H);
    k1_log(TAG, "język i motyw startu: %d, %d", (int)jezyk, (int)motyw);
    if (nowy_magazyn) {
        nowy_magazyn = 0;
        ze_skarbca = 1;
        zapisz(0, 0, "nowy magazyn zaczyna od języka i motywu startu"); /* k1: napis do logu */
    }
}

int ustawienia_czeka(void)
{
    return czeka;
}

int ustawienia_zablokowane(void)
{
    return zablokowane;
}

/* nadzorca: the vault is open (0.21.5). The settings are asked for again; their answer is taken as late ones. */
void ustawienia_odblokowane(void)
{
    struct zapis z;
    int tryb = -1;
    if (!zablokowane)
        return;
    zablokowane = 0;
    k1_log(TAG, "magazyn odblokowany — wczytuję zapisane ustawienia (ekran zostaje)");
    if (skarb >= 0 && k1_skarb_czytaj(skarb, K1_OB_USTAWIENIA, &z, sizeof z, 0, &tryb) == -2)
        czeka = 1; /* sent: the answer comes in ustawienia_odbierz */
    else
        spoznione(&z, 0);
}

/* The settings that came late (0.8.1): the photo, then every value that differs, as if Ustawienia changed it (drawn
 * again, sent to the clients); the saved resolution as after the first frame. */
static void spoznione(const struct zapis *z, int n)
{
    int ust[K1_UST_MAKS + 1];
    czeka = 0;
    memcpy(ust, s.ust, sizeof ust);
    if (n > 0 && odczytaj(z, n, ust) != 0)
        n = 0;
    zdjecie_wczytaj();
    ustawienie(K1_UST_ZDJECIE, s.ust[K1_UST_ZDJECIE]);
    if (ust[K1_UST_TAPETA] == K1_TAPETA_ZDJECIE && !s.ust[K1_UST_ZDJECIE])
        ust[K1_UST_TAPETA] = s.ust[K1_UST_TAPETA];
    for (int k = 1; k <= K1_UST_MAKS; k++)
        if (k != K1_UST_ROZDZIELCZOSC && k != K1_UST_ZDJECIE && k != K1_UST_OPIS && k != K1_UST_SKALA_EKRANU &&
            k != K1_UST_SKALA_AUTO && k != K1_UST_JASNOSC && ust[k] != s.ust[k])
            ustawienie(k, ust[k]);
    if (n > 0)
        ustawienia_po_starcie();
    if (tlo_odlozone() && !zablokowane) { /* open now: the wallpaper, under the curtain */
        rysuj_tlo(s.ust[K1_UST_TAPETA]);
        uszkodz(0, 0, s.W, s.H);
    }
    kurtyna_magazyn();
}

/* After the first frame: the saved resolution, if this card offers it. */
void ustawienia_po_starcie(void)
{
    int i, n = s.n_trybow < K1_TRYBY_MAKS ? s.n_trybow : K1_TRYBY_MAKS;
    if (zapisana_szer == 0 || (zapisana_szer == s.W && zapisana_wys == s.H))
        return;
    for (i = 0; i < n; i++)
        if ((int32_t)s.tryby[i].hdisplay == zapisana_szer && (int32_t)s.tryby[i].vdisplay == zapisana_wys) {
            s.nowy_tryb = i + 1;
            return;
        }
    k1_log(TAG, "zapisana rozdzielczość %dx%d niedostępna — zostaje %dx%d", (int)zapisana_szer, (int)zapisana_wys,
           (int)s.W, (int)s.H);
}

void ustawienia_zapisz(void)
{
    zapisz(s.W, s.H, NULL);
}

int ustawienia_fd(void)
{
    return skarb;
}

/* What skarbiec sends: results of our saves (only errors and the first success are logged) and — once — the
 * settings asked for at start, when they come late. */
void ustawienia_odbierz(void)
{
    static int zalogowane;
    for (int i = 0; i < 16 && skarb >= 0; i++) {
        struct k1_komunikat k;
        struct zapis z;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(skarb, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            k1_log(TAG, "skarbiec zamknął kanał — dalsze zmiany ustawień bez zapisu");
            close(skarb);
            skarb = -1;
            return;
        }
        if (w == K1_ODB_JEST && czeka && k.obiekt == K1_OB_USTAWIENIA && k.typ == K1_KOM_SKARB_DANE)
            spoznione(&z, (size_t)k.a <= sizeof z && k1_memfd_czytaj(fd, &z, (size_t)k.a) == 0 ? k.a : 0);
        else if (w == K1_ODB_JEST && czeka && k.obiekt == K1_OB_USTAWIENIA && k.typ == K1_KOM_SKARB_WYNIK &&
                 k.a == K1_KOM_SKARB_CZYTAJ) {
            zablokowane = k.c == K1_SKARB_ZABLOKOWANY; /* 0.21.5: locked — the settings after the password */
            spoznione(&z, 0); /* nothing saved: the defaults stay, the photo may still be there */
        }
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_SKARB_WYNIK && k.a == K1_KOM_SKARB_ZAPISZ && k.b != 0)
            k1_log(TAG, "zapis ustawień: błąd %d", k.b);
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_SKARB_WYNIK && k.a == K1_KOM_SKARB_ZAPISZ && !zalogowane++)
            k1_log(TAG, "ustawienia zapisane (%s)", k.c == K1_SKARB_TRWALY ? "na dysku" : "w pamięci");
        if (fd >= 0)
            close(fd);
    }
}
