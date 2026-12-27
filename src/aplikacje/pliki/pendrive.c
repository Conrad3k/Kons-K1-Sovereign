/* K1 Pliki — the USB sticks (0.8.0 step 3, ADR 0031; 0.30.0, ADR 0116: up to K1_PENDRIVE_MAKS): a place under Kosz for
 * each stick plugged in, with its own name (nadzorca tells us of them on fd 6), its folders read by its czytnik (a channel
 * nadzorca gives us as soon as the stick is there: the name comes from it) and its files opened where they are — nadzorca
 * gives the application its own channel to that czytnik, Pliki only say which file. The import is import.c, what is written
 * onto a stick na_pendrive.c; "Wysuń" beside its name lets it go before it is pulled out. A folder comes
 * in lists of K1_PEN_WPISOW, asked for one after another (up to K1_PEN_FOLDER_MAKS entries). Everything czytnik sends is
 * checked (k1_odbierz_komunikat, k1_pen_lista_czytaj). Names never reach the log — only counts. Part of Pliki (pliki.h). */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_pendrive.h"
#include "k1_uslugi.h"
#include "pliki.h"

struct nosnik nosniki[K1_PENDRIVE_MAKS + 1] = { [0 ... K1_PENDRIVE_MAKS] = { .fd = -1 } };
/* What the place shows: a folder of one stick. */
struct k1_dok_wpis pen[K1_PEN_FOLDER_MAKS];
int n_pen, pen_laduje; /* the next list of the folder is on the way */
static int pen_wiecej; /* the folder has more than Pliki take */
static uint8_t lista[K1_PEN_LISTA_MAKS];
static uint64_t polozenia[K1_PEN_FOLDER_MAKS]; /* of pen[]: where each entry is on the stick */
static struct {
    uint32_t id;
    uint64_t polozenie;
    char nazwa[K1_DOK_NAZWA];
} droga[K1_PEN_GLEBOKOSC]; /* the folders entered, from the main one down */
static int poziom;
static struct {
    int trwa, nazwa, od_wiersza;
    uint64_t zaznacz;
} odswiezanie; /* the folder shown is listed again (pendrive_odswiez) */

int pen_ile(void)
{
    int n = 0;
    for (int nr = 1; nr <= K1_PENDRIVE_MAKS; nr++)
        n += nosniki[nr].jest;
    return n;
}

int pen_nr(int i)
{
    for (int nr = 1; nr <= K1_PENDRIVE_MAKS; nr++)
        if (nosniki[nr].jest && i-- == 0)
            return nr;
    return 0;
}

int pen_stan(void)
{
    return nosniki[tu.pendrive].stan;
}

/* Its label, or — as a stick without one is called after its size — "Pendrive 32 GB", "Karta SD 32 GB": the size
 * on its case (a power of two of 10^9 bytes, a few per cent more than there is), any other rounded. */
const char *pen_nazwa(int nr)
{
    static char buf[64];
    uint64_t mb = ((uint64_t)nosniki[nr].mib << 20) / 1000000, gb = (mb + 500) / 1000;
    if (nosniki[nr].nazwa[0] != '\0')
        return nosniki[nr].nazwa;
    for (uint64_t p = 1; p <= 4096 && mb >= 900; p *= 2)
        if (mb * 10 >= p * 9000 && mb * 50 <= p * 51000)
            gb = p;
    if (nosniki[nr].mib <= 0)
        snprintf(buf, sizeof buf, "%s", nosniki[nr].karta_sd ? T("Karta SD") : T("Pendrive"));
    else
        snprintf(buf, sizeof buf, nosniki[nr].karta_sd ? T("Karta SD %d %s") : T("Pendrive %d %s"),
                 (int)(mb >= 900 ? gb : mb), mb >= 900 ? "GB" : "MB");
    return buf;
}

uint32_t pen_folder(void)
{
    return poziom > 0 ? droga[poziom - 1].id : 0;
}

const struct k1_dok_wpis *pen_wpis(uint32_t id)
{
    for (int i = 0; i < n_pen; i++)
        if (pen[i].id == id)
            return &pen[i];
    return NULL;
}

uint64_t pen_polozenie(uint32_t id)
{
    const struct k1_dok_wpis *w = pen_wpis(id);
    return w != NULL ? polozenia[w - pen] : 0;
}

int pen_droga(uint32_t id, uint64_t d[K1_PEN_GLEBOKOSC])
{
    uint64_t p = id == pen_folder() ? 0 : pen_polozenie(id);
    if ((p == 0 && id != pen_folder()) || poziom + (p != 0) > K1_PEN_GLEBOKOSC)
        return -1;
    for (int i = 0; i < poziom; i++)
        d[i] = droga[i].polozenie;
    if (p != 0)
        d[poziom] = p;
    return poziom + (p != 0);
}

int pen_zapis(void)
{
    return tu.pendrive != 0 && pen_stan() == PEN_GOTOWY && k1_pen_zapisywalny(nosniki[tu.pendrive].system);
}

int wysun_mozna(int nr)
{
    return nosniki[nr].jest && !nosniki[nr].wysuwany && !zapis_na(nr) && !importuje;
}

int pen_sciezka(const char *nazwy[K1_PEN_GLEBOKOSC + 1])
{
    int n = 0;
    nazwy[n++] = pen_nazwa(tu.pendrive);
    for (int i = 0; i < poziom; i++)
        nazwy[n++] = droga[i].nazwa;
    return n;
}

void do_czytnika(int nr, int typ, uint32_t obiekt, int32_t a)
{
    struct k1_komunikat m = k1_komunikat_nowy((enum k1_komunikat_typ)typ, obiekt, a, 0, 0, 0, 0);
    if (nosniki[nr].fd >= 0)
        k1_kanal_wyslij(nosniki[nr].fd, &m, sizeof m, -1);
}

static void do_nadzorcy(struct k1_komunikat m, int fd)
{
    if (k1_kanal_wyslij(FD_PENDRIVE, &m, sizeof m, fd) != 0)
        k1_log(TAG, "pendrive: wysłanie do nadzorcy nieudane");
}

/* The list of the folder entered, from its start (the next lists follow by themselves, lista_przyszla). */
static void spis_folderu(void)
{
    pen_laduje = 1;
    odswiezanie.trwa = 0;
    do_czytnika(tu.pendrive, K1_KOM_PEN_SPIS, pen_folder(), 0);
}

void pendrive_odswiez(uint64_t zaznacz, int nazwa)
{
    spis_folderu();
    odswiezanie.trwa = 1;
    odswiezanie.nazwa = nazwa;
    odswiezanie.zaznacz = zaznacz;
    odswiezanie.od_wiersza = od_wiersza;
}

void pendrive_popros_pisarza(int nr)
{
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_PENDRIVE_PISZ, (uint32_t)nr, 0, 0, 0, 0, 0), -1);
}

/* Everything K1 wrote is on the stick already: nadzorca stops its czytnik and does not show it any more (PENDRIVE a=0). */
void pendrive_wysun(int nr)
{
    if (!wysun_mozna(nr))
        return;
    nosniki[nr].wysuwany = 1;
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_PENDRIVE_WYSUN, (uint32_t)nr, 0, 0, 0, 0, 0), -1);
    k1_log(TAG, "pendrive %d: wysuwanie", nr);
}

/* Asks for a channel to the stick's czytnik (nadzorca starts it). */
static void popros(int nr)
{
    if (nosniki[nr].fd >= 0 || nosniki[nr].stan == PEN_CZEKA)
        return;
    nosniki[nr].stan = PEN_CZEKA;
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_PENDRIVE_OTWORZ, (uint32_t)nr, 0, 0, 0, 0, 0), -1);
    k1_log(TAG, "pendrive %d: otwieranie", nr);
}

static void zamknij_czytnik(int nr)
{
    import_przerwij(nr);
    zapis_przerwij(nr);
    if (nosniki[nr].fd >= 0)
        close(nosniki[nr].fd);
    nosniki[nr].fd = apl.kanaly[KANAL_CZYTNIK + nr - 1].fd = -1;
    nosniki[nr].stan = PEN_ZAMKNIETY;
}

/* The stick (or its czytnik) is gone: out of its place, to Dokumenty, with a message why. */
static void wyjdz(int nr, const char *dlaczego)
{
    if (zapis_przerwij(nr)) /* cut off while K1 was writing: how much is there */
        dlaczego = blad;
    zamknij_czytnik(nr);
    if (tu.pendrive == nr) {
        n_pen = poziom = pen_laduje = 0;
        przejdz((struct miejsce){ K1_FOLDER_DOKUMENTY, 0, 0 });
        blad = dlaczego;
    }
}

void pendrive_otworz(int nr)
{
    if (nr == 0 || !nosniki[nr].jest)
        return;
    if (tu.pendrive != nr)
        n_pen = 0;
    poziom = pen_laduje = 0; /* its main folder, as a click on Dokumenty shows theirs */
    przejdz((struct miejsce){ 0, 0, nr });
    if (nosniki[nr].stan == PEN_GOTOWY)
        spis_folderu();
    else
        popros(nr);
}

void pendrive_wejdz(uint32_t id)
{
    const struct k1_dok_wpis *w = pen_wpis(id);
    static char gleboko[128];
    if (w == NULL || w->rodzaj != K1_DOK_FOLDER)
        return;
    if (poziom == K1_PEN_GLEBOKOSC) {
        snprintf(gleboko, sizeof gleboko, T("K1 otwiera najwyżej %d folderów w folderach."), K1_PEN_GLEBOKOSC);
        blad = gleboko;
        return;
    }
    droga[poziom].id = id;
    droga[poziom].polozenie = pen_polozenie(id);
    memcpy(droga[poziom].nazwa, w->nazwa, sizeof w->nazwa);
    poziom++;
    blad = NULL;
    spis_folderu();
}

int pendrive_w_gore_mozna(void)
{
    return poziom > 0;
}

void pendrive_w_gore(void)
{
    if (poziom == 0)
        return;
    poziom--;
    blad = NULL;
    spis_folderu();
}

/* File `id` of the stick shown, where it is (0.30.0): in application `aplikacja`, or in zone `strefa` (K1_PS_TRYB_*). Its
 * entry goes along: nadzorca tells a zone the name and the size from it. */
void pendrive_otworz_plik(uint32_t id, int aplikacja, int strefa, int tryb)
{
    const struct k1_dok_wpis *w = pen_wpis(id);
    uint8_t b[K1_DOK_WPIS_BAJTY];
    struct k1_dok_wpis e;
    int fd;
    if (w == NULL || w->rodzaj != K1_DOK_PLIK)
        return;
    if (w->rozmiar > K1_DOK_MAKS_BAJTY) {
        blad = T("K1 otwiera pliki do 4 GB.");
        return;
    }
    e = *w;
    e.tworca = K1_PROFIL_PLIKI;
    e.rodzic = K1_FOLDER_POBRANE; /* an entry has a folder of Pliki's: where a zone's changed version goes */
    k1_dok_wpis_zapisz(&e, b);
    if ((fd = k1_memfd_z_danymi("k1-pendrive-wpis", b, sizeof b)) < 0)
        return;
    do_nadzorcy(k1_komunikat_nowy(K1_KOM_PENDRIVE_PLIK, id, tu.pendrive, aplikacja, strefa, aplikacja != 0 ? 0 : tryb, 0), fd);
    close(fd);
    k1_log(TAG, "pendrive: plik otwierany bez importu (%s %d)", aplikacja != 0 ? "aplikacja" : "strefa",
           aplikacja != 0 ? aplikacja : strefa);
}

/* ---- what czytnik sends ---- */

/* The first list of the folder: shown from its start — or, listed again, as it was, with the message in the footer. */
static void pokaz_folder(int nr)
{
    const char *b = blad;
    uint32_t z = zaznaczony;
    przejdz((struct miejsce){ pen_folder(), 0, nr });
    zaznacz_jeden(pen_wpis(z) != NULL ? z : 0);
    if (!odswiezanie.trwa)
        return;
    blad = b;
    od_wiersza = odswiezanie.od_wiersza;
    ulozy_widok(); /* no further than the list goes now */
}

/* Listed again: the entry made or renamed is selected as soon as its list is here. */
static void pokaz_nowy(int od)
{
    for (int i = od; i < n_pen && odswiezanie.trwa && odswiezanie.zaznacz != 0; i++) {
        if (polozenia[i] != odswiezanie.zaznacz)
            continue;
        zaznacz_jeden(pen[i].id);
        zaznacz_wiersz(wiersz_zaznaczonego());
        if (odswiezanie.nazwa)
            zacznij_edycje();
        odswiezanie.trwa = 0;
    }
    if (!pen_laduje)
        odswiezanie.trwa = 0;
}

/* A list of the folder entered: the first one (d = 0) shows it, the next ones (0.8.2 step 2, L14) are added to it and
 * ask for the one after them, until the folder is all here or Pliki hold K1_PEN_FOLDER_MAKS of its entries. */
static void lista_przyszla(int nr, const struct k1_komunikat *k, int fd)
{
    int n, wiecej = 0, od = k->d;
    if (nr != tu.pendrive)
        return; /* another place meanwhile */
    if (k->obiekt != pen_folder() || (od != 0 && (!pen_laduje || od != n_pen)) ||
        k1_memfd_czytaj(fd, lista, (size_t)k->a) != 0 ||
        (n = k1_pen_lista_czytaj(lista, (size_t)k->a, k->obiekt, pen + od, polozenia + od, K1_PEN_FOLDER_MAKS - od,
                                 &wiecej)) < 0) {
        k1_log(TAG, "pendrive: odrzucono listę od czytnika");
        return;
    }
    n_pen = od + n;
    pen_laduje = wiecej && n_pen < K1_PEN_FOLDER_MAKS;
    pen_wiecej = wiecej && !pen_laduje;
    if (pen_laduje)
        do_czytnika(nr, K1_KOM_PEN_SPIS, k->obiekt, n_pen);
    if (od == 0) {
        pokaz_folder(nr);
    } else { /* the rows shown stay where they are */
        ulozy_widok();
        if (!pen_laduje)
            loguj_widok();
    }
    pokaz_nowy(od);
}

static void wynik_czytnika(int nr, const struct k1_komunikat *k)
{
    if (k->a == K1_KOM_PEN_CZYTAJ) {
        import_bez_kawalka(nr, k);
    } else if (k->a == K1_KOM_PEN_SPIS && nr == tu.pendrive) { /* an old folder: back to the main one */
        k1_log(TAG, "pendrive: folder niedostępny (wynik %d)", k->b);
        pen_laduje = 0;
        if (poziom > 0) {
            poziom = 0;
            spis_folderu();
        } else {
            nosniki[nr].stan = k->b;
        }
    }
}

/* PEN_STAN: what the stick is, and its label. */
static void stan_przyszedl(int nr, const struct k1_komunikat *k, int fd)
{
    char nazwa[K1_DOK_NAZWA] = "";
    nosniki[nr].stan = k->a != 0 ? PEN_GOTOWY : k->b;
    nosniki[nr].system = k->a;
    if (k->a != 0 && k->b > 0 && (k1_memfd_czytaj(fd, nazwa, (size_t)k->b) != 0 || !k1_dok_nazwa_poprawna(nazwa, (size_t)k->b)))
        nazwa[0] = '\0';
    memcpy(nosniki[nr].nazwa, nazwa, sizeof nazwa);
    k1_log(TAG, "pendrive %d: %s%s", nr, k->a != 0 ? "czytnik gotowy" : "nie do odczytu", nazwa[0] != '\0' ? ", ma nazwę" : "");
    if (k->a != 0 && tu.pendrive == nr)
        spis_folderu();
}

/* Messages of the czytnik of stick nr; 0 when there are no more now. */
static int odbierz_od(int nr)
{
    struct k1_komunikat k;
    int fd = -1;
    enum k1_odbior_wynik w = k1_odbierz_komunikat(nosniki[nr].fd, K1_UID_CZYTNIK, K1_KIER_OD_CZYTNIKA, &k, &fd);
    if (w == K1_ODB_PUSTO)
        return 0;
    if (w == K1_ODB_KONIEC) {
        k1_log(TAG, "pendrive %d: czytnik zakończył pracę", nr);
        wyjdz(nr, T("Pendrive odłączony albo nie odpowiada."));
        return 0;
    }
    if (w == K1_ODB_JEST && k.typ == K1_KOM_PEN_STAN)
        stan_przyszedl(nr, &k, fd);
    else if (w == K1_ODB_JEST && k.typ == K1_KOM_PEN_LISTA)
        lista_przyszla(nr, &k, fd);
    else if (w == K1_ODB_JEST && k.typ == K1_KOM_PEN_PLIK)
        import_kawalek(nr, &k, fd);
    else if (w == K1_ODB_JEST && k.typ == K1_KOM_PEN_WYNIK)
        wynik_czytnika(nr, &k);
    if (fd >= 0)
        close(fd);
    return 1;
}

static void czytnik_odbierz(void)
{
    for (int nr = 1; nr <= K1_PENDRIVE_MAKS; nr++)
        for (int n = 0; n < 16 && nosniki[nr].fd >= 0 && odbierz_od(nr); n++)
            ;
    k1_apl_odswiez(&apl);
}

/* ---- what nadzorca sends (fd 6) ---- */

static void stan_nosnika(int nr, int jest, int32_t mib)
{
    k1_log(TAG, "pendrive %d: %s", nr, jest ? "jest (miejsce Pendrive)" : "brak");
    if (!jest)
        wyjdz(nr, nosniki[nr].wysuwany ? NULL : T("Pendrive odłączony."));
    if (!jest && nosniki[nr].wysuwany)
        blad = T("Możesz bezpiecznie wyjąć pendrive'a.");
    nosniki[nr].wysuwany = 0;
    nosniki[nr].jest = jest;
    nosniki[nr].mib = mib;
    if (!jest)
        nosniki[nr].nazwa[0] = '\0';
    else
        popros(nr); /* its name; it is ready when the place is clicked */
}

static void nadzorca_pendrive(void)
{
    for (int n = 0; n < 8; n++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_PENDRIVE, 0, K1_KIER_OD_NADZORCY, &k, &fd);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC) {
            apl.kanaly[KANAL_PENDRIVE].fd = -1;
            break;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_PENDRIVE) {
            nosniki[k.obiekt].karta_sd = k.c;
            stan_nosnika((int)k.obiekt, k.a, k.b);
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_PENDRIVE_KANAL && nosniki[k.obiekt].fd < 0 &&
                   fcntl(fd, F_SETFL, O_NONBLOCK) == 0) {
            nosniki[k.obiekt].fd = apl.kanaly[KANAL_CZYTNIK + k.obiekt - 1].fd = fd;
            fd = -1;
            k1_log(TAG, "pendrive %u: kanał do czytnika", k.obiekt);
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_PENDRIVE_PISARZ) {
            zapis_kanal((int)k.obiekt, fd); /* na_pendrive.c takes it */
            fd = -1;
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_DEKODER_KANAL) {
            obraz_kanal(fd); /* obrazy.c takes it */
            fd = -1;
        }
        if (fd >= 0)
            close(fd);
    }
    k1_apl_odswiez(&apl);
}

void pendrive_start(void)
{
    apl.kanaly[KANAL_PENDRIVE].fd = FD_PENDRIVE;
    apl.kanaly[KANAL_PENDRIVE].dane = nadzorca_pendrive;
    for (int nr = 1; nr <= K1_PENDRIVE_MAKS; nr++) {
        apl.kanaly[KANAL_CZYTNIK + nr - 1].fd = -1;
        apl.kanaly[KANAL_CZYTNIK + nr - 1].dane = czytnik_odbierz;
    }
}

/* The footer of the place: what is going on with the stick (NULL: the usual count). */
const char *pendrive_stopka(void)
{
    static char stopka[64];
    switch (pen_stan()) {
    case PEN_GOTOWY:
        if (pen_laduje) {
            snprintf(stopka, sizeof stopka, T("Czytanie folderu… %d elementów."), n_pen);
            return stopka;
        }
        return pen_wiecej ? T("Pokazano pierwsze 16 384 elementy tego folderu.") : NULL; /* its size: rysuj_stopke */
    case PEN_CZEKA: return T("Czytanie pendrive'a…");
    case K1_PEN_BLAD_FORMAT: return T("K1 nie zna systemu plików tego pendrive'a. Czyta FAT32, exFAT i NTFS.");
    case K1_PEN_BLAD_USZKODZONY: return T("Pendrive jest uszkodzony. Sprawdź go na innym komputerze.");
    case PEN_ZAMKNIETY: return NULL;
    default: return T("Pendrive nie odpowiada. Wyjmij go i włóż ponownie.");
    }
}
