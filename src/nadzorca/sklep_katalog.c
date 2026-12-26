/* K1 nadzorca — the Sklep's catalog (0.14.0 step 2a, ADR 0066 pkt 5, T5, T6): what K1 knows of each application from
 * the Sklep — the catalog's entry for it (k1_sklep.h), the waiting of its image, its installed line (sklep.c reads it from
 * skarbiec once after the start) — and the state the Sklep window and gui see (sklep_stan).
 *   - a check: the download zone downloads releases/download/k1-sklep/k1-sklep2.bin (0.25.0, ADR 0094: the prerelease
 *     of the Sklep, apart from K1's releases; on the Beta branch …/k1-sklep2-beta.bin, in English …-en.bin) into one end of a socket pair, the
 *     writing program in mode SKLEP (instalacja.c, inst_sklep) reads the other end, checks the signature and the
 *     freshness by the HTTPS server's time and gives us a memfd: that time and the catalog's bytes. nadzorca checks
 *     the signature itself (0.31.0, ADR 0122), then reads them with the same parser (fail closed);
 *   - when: once after K1 has a network (PO_SIECI s), then every CO_ILE s; when the Sklep window opens and the last check
 *     is older than SWIEZY s. An image the accepted catalog names may be installed at once (0.14.6, ADR 0074: the waiting
 *     of K1's releases, ADR 0056, is not for the Sklep's images — they run in their zones);
 *   - an entry for a zone that is not a row with zrodlo SKLEP in this K1 is skipped; of a zone's entries (one for each base
 *     image, ADR 0094) K1 takes the one built for its base (T6, since ADR 0073 the base's compatibility — Debian's release
 *     and the base's package names: the catalog's against /rdzen/strefy/baza.zgodnosc) that runs on this K1's version; an
 *     image only for another base or a newer K1 waits for an update of K1 (INNA_BAZA).
 * 0.28.0 (ADR 0103): each language of K1 has its catalog (k1_sklep.h), so an application with an English version of its own
 * comes in the language of the system. Only the address differs: when the language's catalog does not come or is refused,
 * K1 takes the default one at once — an application in the other language is better than none. After a change of the
 * language the catalog is checked anew, and its other image comes in the background as any new version (sklep_obrazy.c).
 * The test image checks by itself only with the disk "k1-test-sklep" (scripts/test-sklep.sh: the test server; the zone in
 * test mode, a developer build takes the catalog unsigned; a check every CO_ILE_TEST s). What K1 saw is kept in memory:
 * after a restart an image that is not installed yet (or a new image of an installed application — step 2b, the update
 * in the background: sklep_obrazy.c) is taken from the next catalog. Part of nadzorca. */
#include "nadzorca.h"

#include <sys/socket.h>

#include "k1_jezyk.h"
#include "k1_klucz.h"
#include "k1_manifest.h"
#include "k1_sklep.h"
#include "k1_sklep_podpis.h"
#include "k1_wydania.h"

#define PO_SIECI 60.0
#define CO_ILE (6.0 * 3600)
#define CO_ILE_TEST 60.0           /* step 2b: the test of the Sklep — a new catalog (an update) within a minute */
#define SWIEZY (10.0 * 60)         /* the window opened: a check when the last one is older */
#define WAZNY (24.0 * 3600)        /* "Zainstaluj" with a catalog accepted at most this long ago */
#define LIMIT_S (10.0 * 60)
#define PONOW (10.0 * 60)          /* a check that failed: the next one */
#define PONOW_TEST 20.0
#define ZNAK_TESTU "k1-test-sklep"
#define BAZA "/rdzen/strefy/baza.zgodnosc" /* ADR 0073: scripts/zgodnosc-bazy.py */

struct sklep_apl sklep_apl[K1_STREFY_MAKS + 1];
int sklep_katalog_stan = K1_SKLEP_KAT_NIE_MA;
int sklep_test = -1;

static struct k1_sklep kat;
static int kat_jest;               /* an accepted catalog */
static double kat_od = -1;         /* when (k1_teraz) */
static int praca, wynik_mem = -1, gniazdo = -1;
static int praca_galaz;            /* the branch the running check is for (akt_galaz then) */
static int praca_jezyk;            /* 0.28.0: the language it is for (jezyk_systemu then); */
static int praca_domyslny;         /* 1: the default catalog, taken in place of the language's own */
static int zapas;                  /* 1: the next check takes the default catalog */
static int kat_jezyka;             /* 1: `kat` is the language's own — for WAZNY s a failed check keeps it, so that an
                                    * application does not change its language to and fro */
static double praca_od, nastepne = -1, siec_od = -1;
static char baza[65];              /* this K1's base image's compatibility hash ("": none read) */
static uint8_t baza_b[32];         /* the same as bytes */
static uint32_t wersja_k1;         /* this K1's version (a<<16 | b<<8 | c) */

static void zamknij(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

static int zajete(void)
{
    struct usluga *z = usluga_profilu(k1_strefa(K1_STREFA_POBIERANIE)->profil);
    return praca || sklep_zajety() || instalator()->pid > 0 || (z != NULL && z->pid > 0);
}

static void moja_baza(void)
{
    char t[160];
    ssize_t r = baza[0] ? 0 : k1_czytaj_plik(AT_FDCWD, BAZA, t, sizeof t);
    if (r >= 64 && k1_sklep_hex(t, baza_b) == 0) {
        memcpy(baza, t, 64);
        baza[64] = '\0';
    }
    if (wersja_k1 == 0)
        wersja_k1 = (uint32_t)k1_wersja_z_tekstu(K1_WERSJA); /* "0.25.0" — K1_WERSJA is always a version */
}

/* The entry of zone nr for this K1 (its base, its version), or NULL; *inna = 1: only for another base or a newer K1. */
static const struct k1_sklep_wpis *wpis_inna(int nr, int *inna)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    *inna = 0;
    if (!kat_jest || z == NULL || z->zrodlo != K1_OBRAZ_SKLEP)
        return NULL;
    moja_baza();
    if (baza[0] == '\0') { /* no base read: nothing fits it */
        for (uint32_t i = 0; i < kat.n; i++)
            *inna |= kat.w[i].nr == (uint32_t)nr;
        return NULL;
    }
    return k1_sklep_dla(&kat, (uint32_t)nr, baza_b, wersja_k1, inna);
}

static const struct k1_sklep_wpis *wpis(int nr)
{
    int inna;
    return wpis_inna(nr, &inna);
}

int sklep_stan(int nr, int32_t *mib, int32_t *d)
{
    int inna;
    const struct k1_sklep_wpis *w = wpis_inna(nr, &inna);
    struct k1_obraz_strefy o;
    int praca_nr = sklep_praca(nr);
    *mib = 0, *d = 0;
    if (sklep_apl[nr].linia[0] && k1_obraz_strefy_czytaj(sklep_apl[nr].linia, strlen(sklep_apl[nr].linia), &o) == 0)
        *mib = (int32_t)((o.bajty + (1u << 20) - 1) >> 20);
    else if (w != NULL)
        *mib = (int32_t)((w->o.bajty + (1u << 20) - 1) >> 20);
    if (praca_nr == K1_STREFA_INSTALUJ) {
        *d = sklep_apl[nr].procent;
        return K1_SKLEP_POBIERA;
    }
    if (praca_nr == K1_STREFA_USUN)
        return K1_SKLEP_USUWA;
    if (sklep_apl[nr].linia[0])
        return K1_SKLEP_ZAINSTALOWANA;
    if (w == NULL)
        return inna ? K1_SKLEP_INNA_BAZA : K1_SKLEP_BRAK;
    return K1_SKLEP_DO_INSTALACJI;
}

size_t sklep_katalog_linia(int nr, char *t, size_t n, struct k1_obraz_strefy *o, char *cel, size_t cel_n)
{
    const struct k1_sklep_wpis *w = wpis(nr);
    if (w == NULL || k1_teraz() - kat_od > WAZNY || w->dl + 1 > n ||
        k1_sklep_cel_obrazu(cel, cel_n, k1_strefa(nr)->obraz, w) == 0)
        return 0;
    memcpy(t, w->linia, w->dl + 1);
    *o = w->o;
    return w->dl;
}

void sklep_katalog_wersje(int nr, uint32_t *zainstalowana, uint32_t *w_katalogu)
{
    const struct k1_sklep_wpis *w = wpis(nr);
    *zainstalowana = 0;
    *w_katalogu = w != NULL ? w->wersja : 0;
    for (uint32_t i = 0; kat_jest && sklep_apl[nr].linia[0] && i < kat.n; i++) /* the installed image's line in it */
        if (kat.w[i].nr == (uint32_t)nr && strcmp(kat.w[i].linia, sklep_apl[nr].linia) == 0)
            *zainstalowana = kat.w[i].wersja;
}

static void zacznij(int domyslny)
{
    int para[2];
    praca_domyslny = domyslny;
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, para) != 0)
        return;
    zamknij(&wynik_mem);
    wynik_mem = k1_memfd_nowy("k1-sklep");
    praca_galaz = akt_galaz();
    praca_jezyk = jezyk_systemu();
    if (wynik_mem < 0 ||
        inst_sklep(para[1], wynik_mem, (sklep_test == 1 ? K1_INST_SIEC_TEST : 0) |
                                           (praca_galaz == K1_GALAZ_BETA ? K1_INST_SIEC_BETA : 0)) != 0) {
        k1_log(TAG, "sklep: katalogu nie sprawdzę (program zapisujący się nie uruchomił)");
        zamknij(&wynik_mem);
        close(para[0]), close(para[1]);
        return;
    }
    close(para[1]);
    gniazdo = para[0];
    praca = 1, praca_od = k1_teraz();
    sklep_katalog_stan = K1_SKLEP_KAT_SPRAWDZA;
    k1_log(TAG, "sklep: sprawdzam katalog Sklepu%s%s",
           praca_jezyk != K1_JEZYK_ANGIELSKI ? "" : praca_domyslny ? " — domyślny" : " — angielski",
           sklep_test == 1 ? " (test Sklepu)" : "");
    if (!strefa_pobierania(K1_SKLEP_CEL(praca_galaz == K1_GALAZ_BETA, praca_jezyk == K1_JEZYK_ANGIELSKI && !praca_domyslny),
                           sklep_test == 1))
        zamknij(&gniazdo); /* the writing program sees the end at once */
    sklep_okno_katalog();
}

int sklep_katalog_gniazdo(void)
{
    int fd = gniazdo;
    gniazdo = -1;
    return fd;
}

void sklep_katalog_strefa_koniec(void)
{
    zamknij(&gniazdo);
}

/* The accepted catalog: the memfd the writing program filled (the server's time — 8 bytes, which only the writing
 * program needs for the freshness — then the catalog). */
static int przyjmij(void)
{
    static uint8_t b[8 + K1_SKLEP_BAJTY_MAKS + 1];
    ssize_t n = pread(wynik_mem, b, sizeof b, 0);
    struct k1_sklep s;
    if (n < 8 + (ssize_t)K1_SKLEP_NAGLOWEK + 64 || n > 8 + (ssize_t)K1_SKLEP_BAJTY_MAKS ||
        (K1_KLUCZ_JEST && k1_sklep_sprawdz_podpis(b + 8, (size_t)n - 8, k1_klucz_publiczny) != 0) ||
        k1_sklep_czytaj(b + 8, (size_t)n - 8, &s) != 0 || s.format != 2)
        return -1;
    kat = s;
    kat_jest = 1;
    kat_od = k1_teraz();
    return 0;
}

/* What the new catalog means for each application from the Sklep (the log). */
static void opisz_katalog(void)
{
    int nr;
    for (nr = 1; nr <= K1_STREFY_MAKS; nr++) {
        int inna;
        const struct k1_sklep_wpis *w = wpis_inna(nr, &inna);
        if (k1_strefa(nr)->zrodlo != K1_OBRAZ_SKLEP)
            continue;
        int ten_sam = w != NULL && strcmp(w->linia, sklep_apl[nr].linia) == 0; /* step 2b: installed — an update? */
        if (w == NULL) {
            k1_log(TAG, "sklep: %s — %s", k1_strefa(nr)->tytul,
                   inna ? "obraz dla innego obrazu bazowego albo nowszego K1 (czeka na K1)" : "nie ma jej w katalogu");
            continue;
        }
        k1_log(TAG, "sklep: %s — %s (wersja %u.%u.%u)", k1_strefa(nr)->tytul,
               ten_sam                  ? "zainstalowany obraz jest aktualny"
               : sklep_apl[nr].linia[0] ? "nowa wersja obrazu gotowa (aktualizacja w tle)"
                                        : "obraz gotowy do instalacji",
               w->wersja >> 16, w->wersja >> 8 & 255, w->wersja & 255);
    }
}

void sklep_katalog_wynik(int32_t r)
{
    praca = 0;
    /* 0.22.0 step 4, 0.28.0: checked for the branch or the language K1 had before — once more */
    if (praca_galaz != akt_galaz() || praca_jezyk != jezyk_systemu()) {
        k1_log(TAG, "sklep: katalog sprawdzony dla poprzedniej gałęzi albo języka — sprawdzę katalog wybranej");
        nastepne = k1_teraz();
    } else if (r == 0 && przyjmij() == 0) {
        sklep_katalog_stan = K1_SKLEP_KAT_DOBRY;
        kat_jezyka = !praca_domyslny;
        k1_log(TAG, "sklep: katalog przyjęty (wpisów: %u)", kat.n);
        opisz_katalog();
    } else if (praca_jezyk == K1_JEZYK_ANGIELSKI && !praca_domyslny && (!kat_jezyka || k1_teraz() - kat_od > WAZNY)) {
        k1_log(TAG, "sklep: katalogu w języku systemu nie ma albo jest zły (%d) — biorę domyślny", (int)r);
        zapas = 1;
        nastepne = k1_teraz();
    } else {
        sklep_katalog_stan = r == K1_INST_BLAD_STARSZA ? K1_SKLEP_KAT_STARY : K1_SKLEP_KAT_BLAD;
        k1_log(TAG, "sklep: katalog nie przyjęty (%d)", (int)r);
        nastepne = k1_teraz() + (sklep_test == 1 ? PONOW_TEST : PONOW); /* not 6 hours: again soon */
    }
    zamknij(&wynik_mem);
    zamknij(&gniazdo);
    sklep_okno_wszystko();
}

void sklep_katalog_teraz(void)
{
    uint32_t a, rr, d;
    int p;
    if (siec_dla_stref(&a, &p, &rr, &d) && (access(TEST, X_OK) != 0 || sklep_test == 1) &&
        (kat_od < 0 || k1_teraz() - kat_od > SWIEZY))
        nastepne = k1_teraz(); /* sklep_katalog_okresowe starts it when nothing else runs */
}

/* The catalog of the old branch (or language) is forgotten — nothing new installs from it — and the new one's is checked
 * as soon as nothing else runs. */
static void zapomnij(void)
{
    if (!kat_jest && !praca)
        return;
    kat_jest = kat_jezyka = 0;
    kat_od = -1;
    sklep_katalog_stan = K1_SKLEP_KAT_NIE_MA;
    nastepne = k1_teraz();
    sklep_okno_wszystko();
}

/* 0.22.0 step 4 (ADR 0090 pkt 8): K1 listens to another branch — its images fit another base image. */
void sklep_katalog_galaz(void)
{
    zapomnij();
}

/* 0.28.0 (ADR 0103): K1 speaks another language — the same way; an application with its own image for it gets it in the
 * background, also without "Sprawdzaj sam" (the user's own choice of the language asked for it): once, sklep_obrazy.c. */
void sklep_katalog_jezyk(void)
{
    zapas = 0;
    sklep_obrazy_jezyk();
    zapomnij();
}

void sklep_katalog_okresowe(double t)
{
    uint32_t a, r, d;
    int p, siec;
    if (etap_startu() != E_PULPIT)
        return;
    if (sklep_test < 0) {
        sklep_test = access(TEST, X_OK) == 0 && dysk_ze_znakiem(ZNAK_TESTU);
        if (sklep_test)
            k1_log(TAG, "sklep: test Sklepu (dysk %s)", ZNAK_TESTU);
    }
    siec = siec_dla_stref(&a, &p, &r, &d);
    if (siec && siec_od < 0)
        siec_od = t, nastepne = nastepne >= 0 && nastepne < t + PO_SIECI ? nastepne : t + PO_SIECI;
    else if (!siec)
        siec_od = -1;
    if (praca && t - praca_od > LIMIT_S) { /* their ends come through uslugi.c; the result: inst_koniec */
        struct usluga *z = usluga_profilu(k1_strefa(K1_STREFA_POBIERANIE)->profil);
        k1_log(TAG, "sklep: sprawdzanie katalogu trwa ponad %.0f min — przerywam", LIMIT_S / 60);
        if (z != NULL && z->pid > 0)
            kill(z->pid, SIGKILL);
        if (instalator()->pid > 0)
            kill(instalator()->pid, SIGKILL);
        praca_od = t;
    }
    if (!siec || zajete() || (access(TEST, X_OK) == 0 && sklep_test != 1))
        return;
    if (nastepne >= 0 && t >= nastepne) {
        nastepne = t + (sklep_test == 1 ? CO_ILE_TEST : CO_ILE);
        zacznij(zapas);
        zapas = 0; /* the next check asks for the language's own again */
    }
}
