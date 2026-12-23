/* K1 skarbiec — a file for an application, only after a gesture of the user (0.8.0 step 2, ADR 0030):
 *   OTWORZ   Pliki or the desktop opens a file in an application: it gets this one file, nadzorca starts it
 *   WYBIERZ  an application asks for a file: nadzorca starts the file picker ("Wybór pliku"), we tell it who asks
 *   WYBRANO  the file picker: the user picked a file (or cancelled) — the application gets it (WYBRANY)
 * 0.28.5 (ADR 0105): the picker also for a program in a zone — a file to open, or a folder and a name to save a new one
 * under (WYBIERZ with a name): nadzorca, which writes what the zones save, hears the place (SKARB_ZAPIS_STREFY), or the
 * file of that name the user agreed to replace (SKARB_DO_STREFY, K1_PS_TRYB_ZAPISZ); the zone never hears of folders.
 * What an application was given (dostep) lives only here, in memory, until the last channel of that owner closes.
 * The rights of the client were checked already (dok_kanal.c); here: the file itself. Part of skarbiec (skarbiec.h). */
#include <string.h>
#include <unistd.h>

#include "dokumenty.h"
#include "k1_kanal.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_uslugi.h"
#include "skarbiec.h"

#define DOSTEP_MAKS (6 * K1_DOK_DOSTEP_APL) /* all together: nadzorca for the zones, gui, the applications */

static struct {
    int wl;
    uint32_t id, folder; /* folder: where the file was when it was given (Podgląd sees the pictures there, ADR 0037) */
} dostepy[DOSTEP_MAKS];
static int n_dostepow;

/* The request waiting for the file picker (one at a time). */
static struct {
    int jest, fd, wl, apl, typ, rodzina, strefa; /* strefa: the zone the file is for (0.28.5; apl is 0 then) */
    char nazwa[K1_DOK_NAZWA];                    /* the name its program wants to save a file under ("": it opens one) */
} prosba;
static int wybor_fd = -1; /* the file picker's channel while it runs */
static int bez_pytajacego; /* who asked went away before the picker came: it hears that first (0.28.8) */

int dostep_daj(int wl, uint32_t id)
{
    int ile = 0;
    if (dostep_ma(wl, id))
        return 0;
    for (int i = 0; i < n_dostepow; i++)
        ile += dostepy[i].wl == wl;
    if (ile == K1_DOK_DOSTEP_APL || n_dostepow == DOSTEP_MAKS) { /* never one taken away in silence (0.8.1) */
        k1_log(TAG, "pliki: aplikacja (właściciel %d) ma już %d plików — odmowa", wl, ile);
        return K1_DOK_BLAD_OTWARTE;
    }
    dostepy[n_dostepow].wl = wl;
    dostepy[n_dostepow].folder = dok_wpis(id) != NULL ? dok_wpis(id)->rodzic : 0;
    dostepy[n_dostepow++].id = id;
    return 0;
}

int dostep_folder(int wl, uint32_t folder)
{
    for (int i = 0; i < n_dostepow; i++)
        if (dostepy[i].wl == wl && dostepy[i].folder == folder)
            return 1;
    return 0;
}

int dostep_ma(int wl, uint32_t id)
{
    for (int i = 0; i < n_dostepow; i++)
        if (dostepy[i].wl == wl && dostepy[i].id == id)
            return 1;
    return 0;
}

static void dostep_zabierz(int wl)
{
    int j = 0;
    for (int i = 0; i < n_dostepow; i++)
        if (dostepy[i].wl != wl)
            dostepy[j++] = dostepy[i];
    n_dostepow = j;
}

/* The channel of nadzorca for the zones and gui's never close, so their files are never taken away with them: such an
 * owner that has K1_DOK_DOSTEP_APL already loses the oldest (nadzorca read it long ago — it reads a file as soon as it is
 * given; gui shows the last ones). */
static void zrob_miejsce(int wl)
{
    int i, ile = 0;
    for (i = 0; i < n_dostepow; i++)
        ile += dostepy[i].wl == wl;
    if (ile < K1_DOK_DOSTEP_APL)
        return;
    for (i = 0; i < n_dostepow && dostepy[i].wl != wl; i++)
        ;
    for (; i + 1 < n_dostepow; i++)
        dostepy[i] = dostepy[i + 1];
    n_dostepow--;
}

void dostep_daj_nowszy(int wl, uint32_t id)
{
    if (!dostep_ma(wl, id))
        zrob_miejsce(wl);
    dostep_daj(wl, id);
}

/* Owner wl may make a file in this folder (dostep_folder): the user picked it for a program of a zone. */
static void daj_folder(int wl, uint32_t folder)
{
    if (dostep_folder(wl, folder))
        return;
    zrob_miejsce(wl);
    if (n_dostepow < DOSTEP_MAKS) {
        dostepy[n_dostepow].wl = wl;
        dostepy[n_dostepow].id = 0;
        dostepy[n_dostepow++].folder = folder;
    }
}

static void wyslij(int fd, struct k1_komunikat m)
{
    if (fd >= 0)
        do_klienta(fd, m, -1);
}

/* An application can use the file: a visible file (not a folder, not in Kosz). */
static const struct k1_dok_wpis *plik(uint32_t id)
{
    const struct k1_dok_wpis *w = dok_wpis(id);
    return w != NULL && w->rodzaj == K1_DOK_PLIK && dok_widoczny(id) ? w : NULL;
}

/* The application number of a client's owner (0: not an application). */
static int aplikacja(int wl)
{
    for (int a = 1; a <= K1_APL_MAKS; a++)
        if (k1_apl_profil(a) == wl)
            return a;
    return 0;
}

int dostep_otworz(uint32_t id, int apl)
{
    const struct k1_dok_wpis *w = plik(id);
    int r;
    if (w == NULL)
        return K1_DOK_BLAD_BRAK;
    if (apl == K1_APL_PLIKI || !k1_dok_otwiera(apl, w->typ))
        return K1_DOK_BLAD_PRAWA; /* this application does not open this type */
    if ((r = dostep_daj(k1_apl_profil(apl), id)) != 0)
        return r;
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_SKARB_URUCHOM, id, apl, 0, 0, 0, 0));
    k1_log(TAG, "pliki: plik %u otwarty w aplikacji %d (dostęp po geście)", id, apl);
    return 0;
}

/* 0.11.0 step 3 (ADR 0052): "Wyślij do…" / "Otwórz w…" in Pliki or on the desktop — nadzorca's channel for the zones
 * (K1_WL_DO_STREF) may read this file now (and, when it comes back changed, put a new version next to it); nadzorca hears
 * it with the file's entry (its name, size) in a sealed memfd. */
int dostep_do_strefy(uint32_t id, int strefa, int otworz)
{
    const struct k1_dok_wpis *w = plik(id);
    uint8_t b[K1_DOK_WPIS_BAJTY];
    int r, fd;
    if (w == NULL)
        return K1_DOK_BLAD_BRAK;
    if (!k1_strefa(strefa)->okno || !k1_strefa_moze(k1_strefa(strefa), K1_ZGODA_PLIKI)) /* its row takes no files */
        return K1_DOK_BLAD_PRAWA;
    k1_dok_wpis_zapisz(w, b);
    if ((fd = k1_memfd_z_danymi("k1-wpis", b, sizeof b)) < 0)
        return K1_MAG_PAMIEC;
    dostep_daj_nowszy(K1_WL_DO_STREF, id);
    if ((r = dostep_ma(K1_WL_DO_STREF, id) ? 0 : K1_DOK_BLAD_OTWARTE) == 0) {
        do_nadzorcy_z(k1_komunikat_nowy(K1_KOM_SKARB_DO_STREFY, id, strefa, otworz, 0, 0, 0), fd);
        k1_log(TAG, "pliki: plik %u do strefy %d (po geście)", id, strefa);
    }
    close(fd);
    return r;
}

static void pokaz_prosbe(void)
{
    size_t dl = strlen(prosba.nazwa);
    int fd = -1;
    if (!prosba.jest || wybor_fd < 0)
        return;
    if (dl > 0 && (fd = k1_memfd_z_danymi("k1-nazwa", prosba.nazwa, dl)) < 0)
        return;
    do_klienta(wybor_fd, k1_komunikat_nowy(K1_KOM_DOK_PROSBA, 0, prosba.apl, prosba.typ, prosba.rodzina, prosba.strefa,
                                           (int32_t)dl), fd);
    if (fd >= 0)
        close(fd);
}

/* The application that asked (or the shell) is gone: the picker has nobody to give a file to, so it closes. */
static void nikt_nie_czeka(void)
{
    prosba.jest = 0;
    bez_pytajacego = wybor_fd < 0;
    wyslij(wybor_fd, k1_komunikat_nowy(K1_KOM_DOK_PROSBA, 0, 0, 0, 0, 0, 0));
    k1_log(TAG, "pliki: kto prosił o plik, zniknął — okno wyboru pliku zamyka się");
}

/* A name of a file (`dl` bytes) from a client's memfd, checked; 0, or -1. */
static int nazwa_z_memfd(int fd, int dl, char nazwa[K1_DOK_NAZWA])
{
    memset(nazwa, 0, K1_DOK_NAZWA);
    return dl == 0 || (fd >= 0 && k1_memfd_czytaj(fd, nazwa, (size_t)dl) == 0 && k1_dok_nazwa_poprawna(nazwa, (size_t)dl)) ? 0 : -1;
}

int dostep_wybierz(int fd, int wl, const struct k1_komunikat *m, int fd_nazwy)
{
    int apl = aplikacja(wl), strefa = m->c;
    char nazwa[K1_DOK_NAZWA];
    if (strefa == 0 ? apl == 0 : wl != K1_PROFIL_GUI || !k1_strefa_z_plikami(strefa))
        return K1_DOK_BLAD_PRAWA; /* for itself: an application; for a zone: only the shell */
    if (nazwa_z_memfd(fd_nazwy, m->d, nazwa) != 0)
        return K1_DOK_BLAD_NAZWA;
    if (prosba.jest && prosba.fd != fd)
        return K1_DOK_BLAD_CZEKA; /* asking again itself: the picker is started (or shown) once more */
    prosba.jest = 1;
    bez_pytajacego = 0;
    prosba.fd = fd;
    prosba.wl = wl;
    prosba.apl = apl;
    prosba.typ = m->a;
    prosba.rodzina = m->b;
    prosba.strefa = strefa;
    memcpy(prosba.nazwa, nazwa, sizeof nazwa);
    k1_log(TAG, "pliki: %s %d prosi o %s — okno wyboru pliku", strefa ? "strefa" : "aplikacja", strefa ? strefa : apl,
           m->d ? "miejsce na plik" : "plik");
    if (wybor_fd >= 0)
        pokaz_prosbe(); /* the picker is open already (started by hand): it gets the request now */
    else
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_SKARB_URUCHOM, 0, K1_APL_WYBOR, 0, 0, 0, 0));
    return 0;
}

/* The user's place for a file a zone's program saves: folder, name; `zastap`: over the file of that name there. */
static int miejsce_wybrane(uint32_t folder, const char *nazwa, int zastap)
{
    const struct k1_dok_wpis *w = dok_o_nazwie(folder, nazwa);
    int r = 0, fd;
    if (!dok_folder_dobry(folder))
        return K1_DOK_BLAD_MIEJSCE;
    if (w != NULL && (!zastap || w->rodzaj != K1_DOK_PLIK))
        return K1_DOK_BLAD_ZAJETA; /* the picker asks the user (a folder: another name) */
    if (w != NULL) {
        r = dostep_do_strefy(w->id, prosba.strefa, K1_PS_TRYB_ZAPISZ);
    } else {
        if ((fd = k1_memfd_z_danymi("k1-nazwa", nazwa, strlen(nazwa))) < 0)
            return K1_MAG_PAMIEC;
        daj_folder(K1_WL_DO_STREF, folder);
        do_nadzorcy_z(k1_komunikat_nowy(K1_KOM_SKARB_ZAPIS_STREFY, folder, prosba.strefa, (int32_t)strlen(nazwa), 0, 0, 0), fd);
        close(fd);
    }
    if (r != 0)
        return r;
    k1_log(TAG, "pliki: okno wyboru pliku — miejsce wybrane (strefa %d)%s", prosba.strefa, w != NULL ? ", zastąpi plik" : "");
    wyslij(prosba.fd, k1_komunikat_nowy(K1_KOM_DOK_WYBRANY, 0, 1, 0, 0, 0, 0));
    prosba.jest = 0;
    return 0;
}

int dostep_wybrano(const struct k1_komunikat *m, int fd_nazwy)
{
    uint32_t id = m->obiekt;
    const struct k1_dok_wpis *w = id != 0 ? plik(id) : NULL;
    char nazwa[K1_DOK_NAZWA];
    if (!prosba.jest)
        return K1_DOK_BLAD_BRAK;
    if (nazwa_z_memfd(fd_nazwy, m->a, nazwa) != 0)
        return K1_DOK_BLAD_NAZWA;
    if (id != 0 && (m->a != 0) != (prosba.nazwa[0] != '\0'))
        return K1_DOK_BLAD_BRAK; /* a file for a program that saves, a place for one that opens */
    if (m->a != 0)
        return miejsce_wybrane(id, nazwa, m->b);
    if (id != 0 && (w == NULL || (prosba.typ != 0 && w->typ != prosba.typ) ||
                    (prosba.rodzina != 0 && k1_typ_rodzina(w->typ) != prosba.rodzina)))
        return K1_DOK_BLAD_BRAK; /* the request stays: the picker may try again */
    if (id != 0 && prosba.strefa != 0)
        dostep_daj_nowszy(prosba.wl, id); /* the shell sends it on (DOK_DO_STREFY) */
    else if (id != 0 && dostep_daj(prosba.wl, id) != 0)
        return K1_DOK_BLAD_OTWARTE; /* the picker says so; the request stays (another file is no better) */
    wyslij(prosba.fd, k1_komunikat_nowy(K1_KOM_DOK_WYBRANY, id, 0, 0, 0, 0, 0));
    k1_log(TAG, "pliki: okno wyboru pliku — %s (%s %d)", id != 0 ? "plik wybrany" : "anulowano",
           prosba.strefa ? "strefa" : "aplikacja", prosba.strefa ? prosba.strefa : prosba.apl);
    prosba.jest = 0;
    return 0;
}

void dostep_nowy_klient(int fd, int wl)
{
    if (wl != K1_PROFIL_WYBOR)
        return;
    wybor_fd = fd;
    if (bez_pytajacego)
        nikt_nie_czeka();
    pokaz_prosbe();
}

void dostep_koniec_klienta(int fd, int wl, int ostatni)
{
    if (fd == wybor_fd) { /* the picker closed without an answer: cancelled */
        wybor_fd = -1;
        if (prosba.jest)
            dostep_wybrano(&(struct k1_komunikat){ .obiekt = 0 }, -1);
    }
    if (prosba.jest && prosba.fd == fd)
        nikt_nie_czeka();
    if (ostatni)
        dostep_zabierz(wl);
}
