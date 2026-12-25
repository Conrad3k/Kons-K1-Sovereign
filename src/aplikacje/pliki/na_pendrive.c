/* K1 Pliki — writing onto a USB stick (0.30.0, ADR 0116 pkt 7): files and folders copied from K1, a new folder, another name,
 * deleting. Each gesture is one job: nadzorca starts a pisarz for the stick (PENDRIVE_PISZ), Pliki send it one request after
 * another on its own channel and close it at the end — nothing in K1 can write on the stick between two gestures. A folder is
 * copied with everything in it, folder after folder (kolejka: a folder always comes before what lies in it, so its place on
 * the stick is known by then). The content goes from skarbiec to pisarz in the memfd skarbiec made: DOK_CZYTAJ → DOK_TRESC →
 * PISZ_KAWALEK → PISZ_WYNIK → the next piece; one piece in flight. A name taken on the stick becomes "name (2)", nothing
 * there is ever replaced. After a job czytnik is told to forget what it read (PEN_ZAPOMNIJ) and the folder shown is listed
 * again. Names and content never reach the log — only counts. Part of Pliki (pliki.h). */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "k1_bajty.h"
#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_liczba.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_uslugi.h"
#include "pliki.h"

enum { P_BRAK = 0, P_KOPIA, P_FOLDER, P_NAZWA, P_USUN }; /* the job */
/* k1: napis do logu */
static const char *const prace[] = { "", "kopiowanie", "nowy folder", "zmiana nazwy", "usuwanie" };

/* One entry of the job: a file or folder of K1 to copy, or an entry of the stick to rename or delete. */
struct zadanie {
    uint32_t id;
    int32_t folder;     /* copying: the entry of the queue it lies in, -1: the folder of the job itself */
    uint64_t polozenie; /* its place on the stick: known (P_NAZWA, P_USUN), or after it was made (a folder; 0: it was not) */
};
static struct zadanie kolejka[K1_DOK_MAKS];
static struct {
    int co, nr, i, n;
    int zrobione, bledy, pierwszy_blad, przerwane;
    int porzucony;                  /* skarbiec did not give a piece: the answer to giving the file up is on the way */
    uint64_t droga[K1_PEN_GLEBOKOSC]; /* to the folder it is done in */
    int poziom;
    uint32_t kawalek, kawalkow;     /* of the file being copied */
    uint64_t zapisane, razem;       /* bytes */
    char nazwa[K1_DOK_NAZWA];       /* P_FOLDER, P_NAZWA */
    uint64_t nowy;                  /* the place of the entry made or renamed: selected at the end */
} z;
static int pisarz = -1; /* the channel to it */
static char komunikat[320];

int zapis_trwa(void)
{
    return z.co != P_BRAK;
}

int zapis_na(int nr)
{
    return z.co != P_BRAK && z.nr == nr;
}

static const char *powod(int wynik)
{
    switch (wynik) {
    case K1_PEN_BLAD_MIEJSCE: return T("Brak miejsca na pendrivie.");
    case K1_PEN_BLAD_DUZY: return T("FAT32 mieści pliki do 4 GB.");
    case K1_PEN_BLAD_TYLKO: return T("K1 tylko czyta ten pendrive.");
    case K1_PEN_BLAD_ZAJETA: return T("Taka nazwa już jest w tym folderze.");
    case K1_PEN_BLAD_USZKODZONY: return T("Pendrive jest uszkodzony. Sprawdź go na innym komputerze.");
    case K1_PEN_BLAD_BRAK: return T("Tego pliku albo folderu już nie ma.");
    default: return T("Pendrive nie przyjął zapisu. Czy nie jest zablokowany?");
    }
}

/* ---- the end of a job ---- */

static void podsumuj(void)
{
    size_t d;
    const char *co = k1_odmiana(z.zrobione, TS("element"), TS("elementy"), TS("elementów"));
    komunikat[0] = '\0';
    if (z.co == P_KOPIA && (z.zrobione > 0 || z.przerwane))
        snprintf(komunikat, sizeof komunikat, z.przerwane ? T("Przerwano. Skopiowano %d %s na „%s”.") : T("Skopiowano %d %s na „%s”."),
                 z.zrobione, co, pen_nazwa(z.nr));
    else if (z.co == P_USUN && z.zrobione > 0)
        snprintf(komunikat, sizeof komunikat, T("Usunięto %d %s."), z.zrobione, co);
    d = strlen(komunikat);
    if (z.bledy > 1)
        d += (size_t)snprintf(komunikat + d, sizeof komunikat - d, T("%sNie udało się: %d."), d > 0 ? " " : "", z.bledy);
    if (z.bledy > 0 && d < sizeof komunikat)
        snprintf(komunikat + d, sizeof komunikat - d, "%s%s", d > 0 ? " " : "", powod(z.pierwszy_blad));
    blad = komunikat[0] != '\0' ? komunikat : NULL;
}

/* `jest`: the stick is still there. */
static void koniec(int jest)
{
    int co = z.co, nr = z.nr;
    if (pisarz >= 0)
        close(pisarz);
    pisarz = apl.kanaly[KANAL_PISARZ].fd = -1;
    k1_log(TAG, "zapis na pendrive: koniec (%s) — zrobione %d, nieudane %d%s", prace[co], z.zrobione, z.bledy,
           z.przerwane ? ", przerwany" : "");
    podsumuj();
    z.co = P_BRAK;
    if (jest) {
        do_czytnika(nr, K1_KOM_PEN_ZAPOMNIJ, 0, 0);
        if (tu.pendrive == nr)
            pendrive_odswiez(z.nowy, co == P_FOLDER && z.zrobione > 0);
    }
    k1_apl_odswiez(&apl);
}

int zapis_przerwij(int nr)
{
    if (zapis_na(nr)) {
        z.bledy += z.n - z.i;
        z.pierwszy_blad = z.pierwszy_blad != 0 ? z.pierwszy_blad : K1_PEN_BLAD_ZAPIS;
        koniec(0);
    } else if (z.nr != nr || z.pierwszy_blad != K1_PEN_BLAD_ZAPIS || blad != komunikat) {
        return 0;
    } /* else pisarz felt it first, a moment ago: what the footer says now is not a locked stick */
    snprintf(komunikat, sizeof komunikat, T("Pendrive wyjęty w trakcie zapisu: zrobiono %d z %d."), z.zrobione, z.n);
    blad = komunikat;
    return 1;
}

/* "Przerwij": the file being copied is given up (pisarz frees its room when the channel closes), what is ready stays. */
void zapis_anuluj(void)
{
    if (!zapis_trwa())
        return;
    z.przerwane = 1;
    koniec(1);
}

/* ---- requests to pisarz ---- */

static void do_pisarza(struct k1_komunikat k, int fd)
{
    if (pisarz < 0 || k1_kanal_wyslij(pisarz, &k, sizeof k, fd) != 0)
        k1_log(TAG, "zapis na pendrive: wysłanie nieudane"); /* its end comes as K1_ODB_KONIEC */
}

/* A request with the way (z.droga, the folders of the queue above `w_kolejce`, then `ostatni` when not 0), a time and a name. */
static int prosba(int typ, int32_t w_kolejce, uint64_t ostatni, const char *nazwa, int64_t czas, uint64_t rozmiar)
{
    uint8_t b[(K1_PEN_GLEBOKOSC + 2) * 8 + K1_DOK_NAZWA];
    uint64_t srodek[K1_DOK_GLEBOKOSC + 1];
    size_t nl = nazwa != NULL ? strlen(nazwa) : 0, dl;
    int n = 0, s = 0, fd;
    for (; w_kolejce >= 0 && s <= K1_DOK_GLEBOKOSC; w_kolejce = kolejka[w_kolejce].folder)
        srodek[s++] = kolejka[w_kolejce].polozenie;
    if (z.poziom + s > K1_PEN_GLEBOKOSC)
        return -1;
    for (; n < z.poziom; n++)
        k1_z64(b + 8 * n, z.droga[n]);
    while (s > 0)
        k1_z64(b + 8 * n++, srodek[--s]);
    if (ostatni != 0)
        k1_z64(b + 8 * n++, ostatni);
    dl = 8 * (size_t)n;
    if (nl > 0) {
        k1_z64(b + dl, (uint64_t)czas);
        memcpy(b + dl + 8, nazwa, nl);
        dl += 8 + nl;
    }
    if ((fd = k1_memfd_z_danymi("k1-zapis", b, dl)) < 0)
        return -1;
    do_pisarza(k1_komunikat_nowy((enum k1_komunikat_typ)typ, 0, n, (int32_t)nl, k1_kom_niskie(rozmiar), k1_kom_wysokie(rozmiar), 0), fd);
    close(fd);
    return 0;
}

static int64_t teraz(void)
{
    int64_t t = (int64_t)time(NULL);
    return t > 0 ? t : 0;
}

static void nieudane(int wynik)
{
    if (z.bledy++ == 0)
        z.pierwszy_blad = wynik;
}

/* The next piece of the file being copied, from skarbiec. */
static void o_kawalek(void)
{
    do_skarbca_z_fd(k1_komunikat_nowy(K1_KOM_DOK_CZYTAJ, kolejka[z.i].id, (int32_t)K1_DOK_KAWALEK, (int32_t)z.kawalek, 0, 0, 0), -1);
}

/* Entry z.i of a copy: 1 when a request went out. */
static int kopiuj_wpis(void)
{
    struct zadanie *q = &kolejka[z.i];
    const struct k1_dok_wpis *w = wpis(q->id);
    int staly = q->id <= K1_FOLDERY_MAKS, r;
    if ((!staly && (w == NULL || k1_dok_w_koszu(w))) || (q->folder >= 0 && kolejka[q->folder].polozenie == 0)) {
        nieudane(K1_PEN_BLAD_BRAK); /* gone meanwhile, or its folder could not be made */
        return 0;
    }
    if (staly || w->rodzaj == K1_DOK_FOLDER) {
        r = prosba(K1_KOM_PISZ_FOLDER, q->folder, 0, staly ? k1_t(k1_folder_nazwa(q->id)) : w->nazwa, teraz(), 0);
    } else {
        z.kawalek = 0;
        z.kawalkow = (uint32_t)((w->rozmiar + K1_DOK_KAWALEK - 1) / K1_DOK_KAWALEK);
        r = prosba(K1_KOM_PISZ_PLIK, q->folder, 0, w->nazwa, w->zmieniono > 0 ? w->zmieniono : teraz(), w->rozmiar);
    }
    if (r != 0)
        nieudane(K1_PEN_BLAD_ZAPIS);
    return r == 0;
}

/* The next request of the job, or its end. */
static void dalej(void)
{
    for (; z.i < z.n; z.i++) {
        int r = -1;
        if (z.co == P_KOPIA && kopiuj_wpis())
            return;
        if (z.co == P_KOPIA)
            continue;
        if (z.co == P_FOLDER)
            r = prosba(K1_KOM_PISZ_FOLDER, -1, 0, z.nazwa, teraz(), 0);
        else if (z.co == P_NAZWA)
            r = prosba(K1_KOM_PISZ_NAZWA, -1, kolejka[z.i].polozenie, z.nazwa, teraz(), 0);
        else
            r = prosba(K1_KOM_PISZ_USUN, -1, kolejka[z.i].polozenie, NULL, 0, 0);
        if (r == 0)
            return;
        nieudane(K1_PEN_BLAD_ZAPIS);
    }
    koniec(1);
}

/* ---- the answers ---- */

/* Nothing more can be written: the rest would fail the same way. */
static int ostateczny(int wynik)
{
    return wynik == K1_PEN_BLAD_ODCZYT || wynik == K1_PEN_BLAD_USZKODZONY || wynik == K1_PEN_BLAD_MIEJSCE ||
           wynik == K1_PEN_BLAD_ZAPIS || wynik == K1_PEN_BLAD_TYLKO;
}

static void wynik_pisarza(const struct k1_komunikat *k)
{
    if (z.i >= z.n)
        return;
    if (k->b != 0) {
        k1_log(TAG, "zapis na pendrive: odmowa (komunikat %d, wynik %d)", k->a, k->b);
        nieudane(k->b);
        z.i++;
        if (ostateczny(k->b)) {
            z.bledy += z.n - z.i;
            z.i = z.n;
        }
    } else if (z.porzucony) {
        z.porzucony = 0;
        z.i++;
    } else if (k->a == K1_KOM_PISZ_PLIK && k->e == 0) {
        o_kawalek();
        return;
    } else if (k->a == K1_KOM_PISZ_KAWALEK && k->e == 0) {
        z.kawalek++;
        o_kawalek();
        return;
    } else {
        if (k->e == 1)
            kolejka[z.i].polozenie = z.nowy = k1_kom_u64(k->c, k->d);
        z.zrobione++;
        z.i++;
    }
    dalej();
}

/* DOK_TRESC: 1 when it was the piece pisarz waits for — on to it, in the same memfd. */
int zapis_tresc(const struct k1_komunikat *k, int fd)
{
    const struct k1_dok_wpis *w;
    uint64_t od;
    if (z.co != P_KOPIA || z.i >= z.n || k->obiekt != kolejka[z.i].id || (uint32_t)k->b != z.kawalek || z.kawalkow == 0 ||
        (w = wpis(k->obiekt)) == NULL)
        return 0;
    od = (uint64_t)z.kawalek * K1_DOK_KAWALEK;
    if (w->rozmiar <= od || (uint64_t)k->a != (w->rozmiar - od < K1_DOK_KAWALEK ? w->rozmiar - od : K1_DOK_KAWALEK))
        return 0; /* the start of a text for the details */
    z.zapisane += (uint64_t)k->a;
    do_pisarza(k1_komunikat_nowy(K1_KOM_PISZ_KAWALEK, 0, k->a, k->b, 0, 0, 0), fd);
    return 1;
}

/* DOK_WYNIK: 1 when skarbiec did not give the piece — the file is given up. */
int zapis_wynik_skarbca(const struct k1_komunikat *k)
{
    if (z.co != P_KOPIA || z.i >= z.n || k->a != K1_KOM_DOK_CZYTAJ || k->b == 0 || k->obiekt != kolejka[z.i].id)
        return 0;
    k1_log(TAG, "zapis na pendrive: skarbiec odmówił (wynik %d)", k->b);
    do_pisarza(k1_komunikat_nowy(K1_KOM_PISZ_KAWALEK, 0, 0, 0, 0, 0, 0), -1);
    nieudane(K1_PEN_BLAD_BRAK);
    z.porzucony = 1;
    return 1;
}

static void pisarz_odbierz(void)
{
    for (int n = 0; n < 16 && pisarz >= 0; n++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(pisarz, K1_UID_PISARZ, K1_KIER_OD_PISARZA, &k, NULL);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC || (w == K1_ODB_JEST && k.typ == K1_KOM_PISZ_STAN && k.a == 0)) {
            nieudane(w == K1_ODB_KONIEC ? K1_PEN_BLAD_ZAPIS : k.b);
            koniec(1);
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_PISZ_STAN) {
            dalej();
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_PISZ_WYNIK) {
            wynik_pisarza(&k);
        }
    }
    k1_apl_odswiez(&apl);
}

/* PENDRIVE_PISARZ: the channel to it, or -1 (a card locked with its switch, a stick being written by something else). */
void zapis_kanal(int nr, int fd)
{
    if (!zapis_na(nr) || pisarz >= 0) {
        if (fd >= 0)
            close(fd);
        return;
    }
    if (fd < 0 || fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
        if (fd >= 0)
            close(fd);
        nieudane(K1_PEN_BLAD_ZAPIS);
        koniec(1);
        return;
    }
    pisarz = apl.kanaly[KANAL_PISARZ].fd = fd;
}

/* ---- the jobs ---- */

/* A job on stick nr, in its folder `folder` (0: the main one; else the folder shown or one in it): 1 when it may begin. */
static int zacznij(int co, int nr, uint32_t folder)
{
    int poziom;
    if (zapis_trwa() || kopia_trwa() || importuje) {
        blad = T("Poczekaj, aż skończy się kopiowanie.");
        return 0;
    }
    if (!nosniki[nr].jest || nosniki[nr].stan != PEN_GOTOWY || !k1_pen_zapisywalny(nosniki[nr].system)) {
        blad = powod(K1_PEN_BLAD_TYLKO);
        return 0;
    }
    memset(&z, 0, sizeof z);
    if (folder != 0 && (poziom = pen_droga(folder, z.droga)) < 0) {
        blad = powod(K1_PEN_BLAD_BRAK);
        return 0;
    }
    z.poziom = folder != 0 ? poziom : 0;
    z.co = co;
    z.nr = nr;
    return 1;
}

static void ruszaj(void)
{
    if (z.n == 0) {
        z.co = P_BRAK;
        return;
    }
    k1_log(TAG, "zapis na pendrive: start (%s), %d %s", prace[z.co], z.n, k1_odmiana_pl(z.n, "element", "elementy", "elementów"));
    pendrive_popros_pisarza(z.nr);
    k1_apl_odswiez(&apl);
}

void zapis_kopiuj(const uint32_t *id, int n, int nr, uint32_t folder)
{
    if (!zacznij(P_KOPIA, nr, folder))
        return;
    for (int i = 0; i < n && z.n < K1_DOK_MAKS; i++)
        kolejka[z.n++] = (struct zadanie){ id[i], -1, 0 };
    for (int i = 0; i < z.n; i++) { /* what lies in the folders: after them */
        const struct k1_dok_wpis *w = wpis(kolejka[i].id);
        if (w != NULL && w->rodzaj == K1_DOK_PLIK)
            z.razem += w->rozmiar;
        if (w != NULL && w->rodzaj != K1_DOK_FOLDER)
            continue;
        for (int j = 0; j < n_wpisow && z.n < K1_DOK_MAKS; j++)
            if (wpisy[j].rodzic == kolejka[i].id && !k1_dok_w_koszu(&wpisy[j]))
                kolejka[z.n++] = (struct zadanie){ wpisy[j].id, i, 0 };
    }
    ruszaj();
}

void zapis_folder(void)
{
    if (!zacznij(P_FOLDER, tu.pendrive, pen_folder()))
        return;
    snprintf(z.nazwa, sizeof z.nazwa, "%s", T("Nowy folder"));
    kolejka[z.n++] = (struct zadanie){ 0, -1, 0 };
    ruszaj();
}

void zapis_nazwij(uint32_t id, const char *nazwa)
{
    uint64_t polozenie = pen_polozenie(id);
    if (polozenie == 0 || !zacznij(P_NAZWA, tu.pendrive, pen_folder()))
        return;
    snprintf(z.nazwa, sizeof z.nazwa, "%s", nazwa);
    kolejka[z.n++] = (struct zadanie){ id, -1, polozenie };
    ruszaj();
}

void zapis_usun(const uint32_t *id, int n)
{
    if (!zacznij(P_USUN, tu.pendrive, pen_folder()))
        return;
    for (int i = 0; i < n && z.n < K1_DOK_MAKS; i++)
        if (pen_polozenie(id[i]) != 0)
            kolejka[z.n++] = (struct zadanie){ id[i], -1, pen_polozenie(id[i]) };
    ruszaj();
}

/* ---- the footer ---- */

const char *zapis_stopka(void)
{
    static char t[256];
    int nr = z.i + 1 < z.n ? z.i + 1 : z.n;
    if (z.co == P_KOPIA && z.razem > (16u << 20))
        snprintf(t, sizeof t, T("Kopiowanie na „%s”: %d z %d… %u z %u MB"), pen_nazwa(z.nr), nr, z.n,
                 (unsigned)(z.zapisane >> 20), (unsigned)(z.razem >> 20));
    else if (z.co == P_KOPIA)
        snprintf(t, sizeof t, T("Kopiowanie na „%s”: %d z %d…"), pen_nazwa(z.nr), nr, z.n);
    else if (z.co == P_USUN)
        snprintf(t, sizeof t, T("Usuwanie: %d z %d…"), nr, z.n);
    else
        return z.co == P_BRAK ? NULL : T("Zapisywanie na pendrivie…");
    return t;
}

int zapis_przycisk(struct k1_przycisk *p)
{
    if (z.co != P_KOPIA && z.co != P_USUN)
        return 0;
    *p = (struct k1_przycisk){ LISTA_X + LISTA_W - 88, apl.wys - STOPKA + 5, 84, 28, T("Przerwij"), K1_PRZ_ZWYKLY };
    return 1;
}

void zapis_start(void)
{
    apl.kanaly[KANAL_PISARZ].fd = -1;
    apl.kanaly[KANAL_PISARZ].dane = pisarz_odbierz;
}
