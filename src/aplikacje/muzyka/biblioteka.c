/* K1 Muzyka — the library: skarbiec (fd 4) and the file to open (fd 5) (0.17.5, ADR 0084).
 *
 * Muzyka sees only what skarbiec lets it (its row in the table of rights, dok_kanal.c): the music files of the folder
 * Muzyka and of every folder in it — that is the library — and the music the user opened in it (a double click in Pliki
 * or on the desktop: PLIK_OTWORZ on fd 5; "Otwórz…": the file picker), with the music of their folders, until it closes.
 * Read only. A track on a USB stick (0.30.0, ADR 0116: PLIK_PENDRIVE) comes from the stick's czytnik with the music of its
 * folder, shown instead of the library until the user goes back to it (przybornik k1_zrodlo). What a track is (its tags, its length, its quality) Muzyka learns from a music decoder (dekoder.c): one
 * track after another, the first piece of each (OPIS), while nothing else needs the decoder; kept while the window is
 * open, and asked again when the file changed. Names and tags never reach the log — only counts. Part of Muzyka
 * (muzyka.h). */
#include <stdlib.h>
#include <string.h>

#include "k1_jezyk.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_uslugi.h"
#include "k1_zrodlo.h"
#include "muzyka.h"

#define ULOZ_CO 64 /* the order made again after this many descriptions (and once all are there) */

struct utwor utwory[K1_DOK_MAKS];
int n_utworow;
int kolejnosc[K1_DOK_MAKS];
const char *komunikat;
static uint32_t do_otwarcia;       /* a file from nadzorca or the file picker: played once the list has it */
static int nowych_opisow, zgloszono = -1;
static int do_biblioteki;          /* the user goes back from a stick (else it was pulled out) */

static void jeden(const struct k1_komunikat *k, int fd);
static void inne_zrodlo(int pendrive);
static struct k1_zrodlo zrodlo = { .apl = &apl, .kanal_skarbca = KANAL_SKARBIEC, .kanal_pendrive = KANAL_PENDRIVE,
                                   .jeden = jeden, .zmiana = inne_zrodlo };

struct utwor *utwor(uint32_t id)
{
    for (int i = 0; i < n_utworow; i++)
        if (utwory[i].id == id)
            return &utwory[i];
    return NULL;
}

int pozycja_utworu(uint32_t id)
{
    for (int i = 0; i < n_utworow; i++)
        if (utwory[kolejnosc[i]].id == id)
            return i;
    return -1;
}

void biblioteka_czytaj(uint32_t id, uint32_t kawalek)
{
    k1_zrodlo_wyslij(&zrodlo, K1_KOM_DOK_CZYTAJ, id, (int32_t)K1_DOK_KAWALEK, (int32_t)kawalek);
}

/* The music is read from skarbiec or a USB stick from now on: nothing of the other one goes on (their numbers repeat). */
static void inne_zrodlo(int pendrive)
{
    graj_stop();
    dekoder_od_nowa();
    n_utworow = 0;
    komunikat = pendrive || do_biblioteki ? NULL : T("Pendrive odłączony.");
    do_biblioteki = 0;
    k1_zrodlo_spis(&zrodlo);
}

int z_pendrive(void)
{
    return zrodlo.na_pendrivie;
}

void biblioteka_wroc(void)
{
    k1_log(TAG, "z pendrive'a do biblioteki");
    do_biblioteki = 1;
    k1_zrodlo_do_skarbca(&zrodlo);
}

/* "biblioteka: 12 utworów (12 opisanych)" — once for each state (the tests wait for it) */
static void zglos(void)
{
    int opisane = 0;
    for (int i = 0; i < n_utworow; i++)
        opisane += utwory[i].stan != U_NIEZNANY;
    if (opisane == zgloszono)
        return;
    if (opisane == n_utworow || zgloszono < 0)
        k1_log(TAG, "biblioteka: %d %s (%d opisanych)", n_utworow, k1_odmiana_pl(n_utworow, "utwór", "utwory", "utworów"),
               opisane);
    zgloszono = opisane;
}

void biblioteka_dalej(void)
{
    if (!dekoder_wolny())
        return;
    for (int i = 0; i < n_utworow; i++) {
        struct utwor *u = &utwory[kolejnosc[i]];
        if (u->stan != U_NIEZNANY)
            continue;
        if (dekoder_zadaj(u, K1_MUZ_TRYB_OPIS) == 0)
            return;
        u->stan = U_BLAD; /* nothing in it */
    }
    if (nowych_opisow > 0) {
        muz_uloz(utwory, n_utworow, kolejnosc);
        nowych_opisow = 0;
    }
    zglos();
}

void biblioteka_opis(uint32_t id, const struct k1_muz_opis *o, int z_calego)
{
    struct utwor *u = utwor(id);
    if (u == NULL || o->typ != u->typ)
        return;
    u->o = *o;
    u->stan = U_OPISANY;
    if (!z_calego && ++nowych_opisow >= ULOZ_CO) {
        muz_uloz(utwory, n_utworow, kolejnosc);
        nowych_opisow = 0;
    }
    k1_apl_odswiez(&apl);
}

void biblioteka_blad(uint32_t id, int zly)
{
    struct utwor *u = utwor(id);
    if (u != NULL && (u->stan == U_NIEZNANY || zly))
        u->stan = U_BLAD; /* greyed, no badge, "–" (lista.c): its header promised more than it has */
}

/* ---- the list from skarbiec ---- */

static int wg_id(const void *a, const void *b)
{
    uint32_t x = ((const struct utwor *)a)->id, y = ((const struct utwor *)b)->id;
    return (x > y) - (x < y);
}

/* The music of the new list; what the decoder said stays with a file that did not change. */
static void nowa_lista(const struct k1_dok_wpis *w, int n)
{
    static struct utwor stare[K1_DOK_MAKS];
    int n_starych = n_utworow;
    memcpy(stare, utwory, (size_t)n_utworow * sizeof utwory[0]);
    qsort(stare, (size_t)n_starych, sizeof stare[0], wg_id);
    n_utworow = 0;
    for (int i = 0; i < n; i++) {
        struct utwor *u = &utwory[n_utworow], klucz = { .id = w[i].id };
        const struct utwor *s;
        if (w[i].rodzaj != K1_DOK_PLIK || k1_typ_rodzina(w[i].typ) != K1_RODZINA_MUZYKA || k1_dok_w_koszu(&w[i]))
            continue;
        s = bsearch(&klucz, stare, (size_t)n_starych, sizeof stare[0], wg_id);
        if (s != NULL && s->generacja == w[i].generacja && s->zmieniono == w[i].zmieniono && s->rozmiar == w[i].rozmiar)
            *u = *s;
        else
            *u = (struct utwor){ .id = w[i].id, .generacja = w[i].generacja, .typ = w[i].typ, .stan = U_NIEZNANY,
                                 .rozmiar = w[i].rozmiar, .zmieniono = w[i].zmieniono };
        memcpy(u->nazwa, w[i].nazwa, sizeof u->nazwa);
        u->nazwa[sizeof u->nazwa - 1] = '\0';
        n_utworow++;
    }
    muz_uloz(utwory, n_utworow, kolejnosc);
    nowych_opisow = 0;
    zgloszono = -1;
}

/* A file Muzyka was given: played. */
static void otworz(void)
{
    struct utwor *u = utwor(do_otwarcia);
    do_otwarcia = 0;
    if (u == NULL) {
        komunikat = T("Tego pliku nie ma albo K1 nie odtwarza takiej muzyki.");
        return;
    }
    lista_pokaz(u->id);
    graj(u->id);
}

static void lista_przyszla(const struct k1_komunikat *k, int fd)
{
    static struct k1_dok_wpis nowe[K1_DOK_MAKS];
    int n = k1_zrodlo_lista(&zrodlo, k, fd, nowe, K1_DOK_MAKS);
    if (n < 0)
        return;
    nowa_lista(nowe, n);
    if (do_otwarcia != 0)
        otworz();
    biblioteka_dalej();
}

static void wynik(const struct k1_komunikat *k)
{
    if (dekoder_wynik(k) || k->b == 0)
        return;
    k1_log(TAG, "skarbiec odmówił (komunikat %d, wynik %d)", k->a, k->b);
    if (k->a == K1_KOM_DOK_WYBIERZ)
        komunikat = k->b == K1_DOK_BLAD_CZEKA ? T("Okno wyboru pliku jest już otwarte dla innej aplikacji.")
                                              : T("Nie można teraz otworzyć okna wyboru pliku.");
    else if (k->a == K1_KOM_DOK_SPIS)
        komunikat = k->b == K1_SKARB_ZLE_HASLO ? T("Dane są zablokowane hasłem.") : T("Nie można odczytać listy muzyki.");
}

static void jeden(const struct k1_komunikat *k, int fd)
{
    switch (k->typ) {
    case K1_KOM_DOK_LISTA:
        lista_przyszla(k, fd);
        break;
    case K1_KOM_DOK_TRESC:
        dekoder_tresc(k, fd);
        break;
    case K1_KOM_DOK_WYNIK:
        wynik(k);
        break;
    case K1_KOM_DOK_ZMIANA:
        k1_zrodlo_spis(&zrodlo);
        break;
    case K1_KOM_DOK_WYBRANY: /* the user picked a track (0: cancelled) — Muzyka may read it now */
        k1_log(TAG, "okno wyboru pliku: %s", k->obiekt != 0 ? "utwór wybrany" : "anulowano");
        if (k->obiekt != 0) {
            komunikat = NULL;
            do_otwarcia = k->obiekt;
            k1_zrodlo_spis(&zrodlo);
        }
        break;
    default:
        break;
    }
}

static void zrodlo_odbierz(void)
{
    k1_zrodlo_odbierz(&zrodlo);
}

/* fd 5: a file the user opened in Muzyka (skarbiec gave it to us already). */
static void plik_odbierz(void)
{
    for (int n = 0; n < 8; n++) {
        struct k1_komunikat k;
        uint32_t id;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_PLIK, 0, K1_KIER_OD_NADZORCY, &k, &fd);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC) {
            apl.kanaly[KANAL_PLIK].fd = -1;
            break;
        }
        if (w != K1_ODB_JEST || (id = k1_zrodlo_plik(&zrodlo, &k, fd)) == 0)
            continue;
        komunikat = NULL;
        do_otwarcia = id;
        k1_zrodlo_spis(&zrodlo);
    }
    k1_apl_odswiez(&apl);
}

void wybierz(void)
{
    k1_log(TAG, "Otwórz…: okno wyboru pliku (muzyka)");
    k1_zrodlo_wyslij(&zrodlo, K1_KOM_DOK_WYBIERZ, 0, 0, K1_RODZINA_MUZYKA);
}

void biblioteka_start(void)
{
    apl.kanaly[KANAL_SKARBIEC].dane = apl.kanaly[KANAL_PENDRIVE].dane = zrodlo_odbierz;
    apl.kanaly[KANAL_PLIK].fd = FD_PLIK;
    apl.kanaly[KANAL_PLIK].dane = plik_odbierz;
    if (k1_zrodlo_start(&zrodlo, FD_SKARBIEC) != 0)
        k1_log(TAG, "brak kanału do skarbca — muzyka niedostępna");
    else
        k1_zrodlo_spis(&zrodlo);
}
