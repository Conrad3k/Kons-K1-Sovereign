/* K1 nadzorca — a file from a zone into Pliki (0.11.0 step 2, ADR 0052; without questions: 0.28.5, ADR 0104). The zone's
 * VMM says on its fd 7 that the zone has a file (STREFA_PLIK: size, a name of K1 in a sealed memfd). A changed version of
 * a file K1 gave the zone is written into the original at once (opening it there was the consent); of any other gui
 * decides — it asks the user, or a click in the zone's window was the consent (POBRANIE → POBRANIE_DECYZJA). The VMM then
 * sends the file in pieces of 1 MiB (STREFA_PLIK_KAWALEK) and we write it into skarbiec through our own channels as a
 * write in progress, each piece after skarbiec took the one before (STREFA_PLIK_ODP: WYSLIJ, DALEJ, GOTOWE):
 *   T_ORYGINAL  DOK_ZAPISZ of the original, when it still has the content K1 gave (generacja); the first one in a session
 *               keeps the content from before in Kosz
 *   T_OBOK      the original changed in K1 meanwhile, or is gone: a new file next to it (DOK_NOWY); also the first save
 *               into a place the user picked in "Zapisz jako" of the zone's program (strefy_okno.c)
 *   T_POBRANE   a download, or the folder is gone too: a new file in Pobrane with the zone's origin
 * One file is written at a time in the whole of K1 (the next one waits) — so a zone that stops sending its own ends it
 * after a while (strefy_pliki_okresowe): it cannot keep the other zones' files waiting. A file the user left in the zone stays here while
 * the zone runs: the panel of the zone's frame can still save it. A file that ends any other way (the zone's end, its
 * KONIEC, no room, an error of skarbiec) is abandoned: nothing half in Pliki; gui hears why (POBRANIE_WYNIK). The log:
 * numbers only. */
#include "nadzorca.h"

#include "k1_memfd.h"

#define CZEKA_VMM_S 60.0    /* the VMM may take this long for a file in all… */
#define CZEKA_KAWALEK_S 5.0 /* …and this much more with every piece that came */
#define CZEKA_MAKS (2 * K1_PS_CZEKA + 2 * K1_PS_ZOSTAWIONYCH) /* files of all zones: waiting, being written, left */

enum { Z_PYTA = 0, Z_ZAPISZ, Z_PISZE, Z_ZOSTAWIONY }; /* gui decides; waits its turn; being written; left in the zone */
enum { T_ORYGINAL, T_OBOK, T_POBRANE };

static struct pobranie {
    int strefa;           /* 0: a free place */
    uint32_t id;          /* the VMM's number of the file */
    uint64_t rozmiar, zapisane;
    uint32_t nastepny;    /* the piece expected next */
    int zapis;            /* Z_* */
    int skarb_czeka;      /* a request to skarbiec without its answer yet (its type) */
    int ostatni;          /* the last piece went to skarbiec (DOK_KONIEC next, unless it was the only one) */
    int tryb;             /* T_* */
    int pierwszy;         /* the first piece's memfd + 1 until skarbiec took it (0: none): T_* may still change */
    uint32_t kolejnosc;   /* Z_ZOSTAWIONY: the oldest goes first */
    size_t nl;
    char nazwa[K1_DOK_NAZWA];
    uint32_t dotyczy;     /* a changed version of K1's file nr `dotyczy` (strefa_powiazanie), 0: a new file */
    int wybrane;          /* the first save into the place picked for `dotyczy` */
    double od, czekal;    /* Z_PISZE: since when the VMM owes a piece (0: it does not); how long it took before */
} pob[CZEKA_MAKS];

int pob_skarb = -1; /* our channel to skarbiec, opened at the first save */
static unsigned long l_zapisane, l_odrzucone;
static uint32_t n_zostawionych;

/* The channel to skarbiec for file p: into Pobrane K1_WL_POBRANIA, else K1_WL_DO_STREF (strefy_do.c); opened when needed. */
static int kanal(const struct pobranie *p)
{
    if (p->tryb != T_POBRANE)
        return kanal_do_stref();
    if (pob_skarb < 0)
        pob_skarb = kanal_do_skarbca(K1_WL_POBRANIA, 0);
    return pob_skarb;
}

static void do_vmm(int nr, uint32_t id, int co, int wynik)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_PLIK_ODP, id, co, wynik, 0, 0, 0);
    if (strefa_kanal[nr] >= 0 && k1_kanal_wyslij(strefa_kanal[nr], &k, sizeof k, -1) != 0)
        k1_log(TAG, "strefa %d: odpowiedź o pliku do VMM nieudana", nr);
}

/* The VMM of file p has the next word: WYSLIJ or DALEJ. */
static void o_kawalek(struct pobranie *p, int co)
{
    p->od = k1_teraz();
    do_vmm(p->strefa, p->id, co, 0);
}

static void do_gui(struct k1_komunikat k, int fd)
{
    if (bateria_kanal >= 0 && k1_kanal_wyslij(bateria_kanal, &k, sizeof k, fd) != 0)
        k1_log(TAG, "pobranie: komunikat do pulpitu nieudany");
}

static struct pobranie *znajdz(int nr, uint32_t id)
{
    for (int i = 0; i < CZEKA_MAKS; i++)
        if (pob[i].strefa == nr && pob[i].id == id)
            return &pob[i];
    return NULL;
}

static void nastepny_zapis(void);

static void pierwszy_zamknij(struct pobranie *p)
{
    if (p->pierwszy > 0)
        close(p->pierwszy - 1);
    p->pierwszy = 0;
}

/* The end of file p: the VMM and gui hear `wynik` (K1_PS_W_*; saved: as file `w_plikach` of type `typ`); a write in
 * progress is abandoned. */
static void koniec_jako(struct pobranie *p, int wynik, int do_strefy, uint32_t w_plikach, int typ)
{
    static const int gdzie[] = { [T_ORYGINAL] = K1_POB_GDZIE_ORYGINAL, [T_OBOK] = K1_POB_GDZIE_OBOK,
                                 [T_POBRANE] = K1_POB_GDZIE_POBRANE };
    struct k1_komunikat k;
    int pisany = p->zapis == Z_PISZE;
    if (pisany && wynik != K1_PS_W_ZAPISANY && p->nastepny > 0 && kanal(p) >= 0) {
        k = k1_komunikat_nowy(K1_KOM_DOK_KONIEC, 0, 1, 0, 0, 0, 0); /* abandoned: its pieces deleted */
        if (k1_kanal_wyslij(kanal(p), &k, sizeof k, -1) != 0)
            k1_log(TAG, "pobranie: porzucenie zapisu nieudane");
    }
    if (do_strefy)
        do_vmm(p->strefa, p->id, K1_PLIK_GOTOWE, wynik);
    do_gui(k1_komunikat_nowy(K1_KOM_POBRANIE_WYNIK, (uint32_t)p->strefa, (int32_t)p->id, wynik,
                             wynik != K1_PS_W_ZAPISANY ? 0 : p->wybrane && p->tryb == T_OBOK ? K1_POB_GDZIE_WYBRANE :
                             gdzie[p->tryb], (int32_t)w_plikach, typ), -1);
    if (wynik == K1_PS_W_ZAPISANY)
        l_zapisane++;
    k1_log(TAG, "strefa %d: plik %u — %s (%llu B)", p->strefa, p->id,
           wynik == K1_PS_W_ZAPISANY ? p->tryb == T_ORYGINAL ? "zapisany w oryginale" : p->tryb != T_OBOK ? "zapisany w Pobranych"
                                       : p->wybrane ? "zapisany w wybranym miejscu" : "zapisany obok oryginału"
           : wynik == K1_PS_W_ZOSTAWIONY ? "zostaje w strefie" : wynik == K1_PS_W_MIEJSCE ? "za mało miejsca"
           : wynik == K1_PS_W_ZA_DUZY ? "za duży dla Plików" : "przerwany",
           (unsigned long long)p->rozmiar);
    pierwszy_zamknij(p);
    memset(p, 0, sizeof *p);
    nastepny_zapis();
}

static void koniec(struct pobranie *p, int wynik, int do_strefy)
{
    koniec_jako(p, wynik, do_strefy, 0, 0);
}

/* A free place for a file of zone nr: at most K1_PS_CZEKA of a zone wait or are written; of the files left in the zones
 * the oldest makes room (its own zone's, when that has K1_PS_ZOSTAWIONYCH; else any). NULL: too many wait. */
static struct pobranie *miejsce(int nr)
{
    struct pobranie *wolne = NULL, *stary = NULL, *swoj = NULL;
    int czeka = 0, zostawione = 0;
    for (int i = 0; i < CZEKA_MAKS; i++) {
        struct pobranie *p = &pob[i];
        if (p->strefa == 0)
            wolne = p;
        else if (p->zapis != Z_ZOSTAWIONY)
            czeka += p->strefa == nr;
        else {
            if (stary == NULL || p->kolejnosc < stary->kolejnosc)
                stary = p;
            if (p->strefa == nr && (swoj == NULL || p->kolejnosc < swoj->kolejnosc))
                swoj = p;
            zostawione += p->strefa == nr;
        }
    }
    if (czeka >= K1_PS_CZEKA)
        return NULL;
    if (zostawione >= K1_PS_ZOSTAWIONYCH)
        koniec(swoj, K1_PS_W_ZOSTAWIONY, 1);
    else if (wolne == NULL && stary != NULL)
        koniec(stary, K1_PS_W_ZOSTAWIONY, 1);
    for (int i = 0; i < CZEKA_MAKS; i++)
        if (pob[i].strefa == 0)
            return &pob[i];
    return NULL;
}

/* A changed version of K1's file nr `dotyczy`: only of a file (a place) K1 gave this zone; it has the original's name. */
static int zmiana(struct pobranie *p, uint32_t dotyczy)
{
    const struct powiazanie *o = strefa_powiazanie(p->strefa, dotyczy);
    if (o == NULL || p->rozmiar > K1_DOK_MAKS_BAJTY)
        return 0;
    p->dotyczy = dotyczy;
    p->wybrane = o->id == 0;
    p->tryb = p->wybrane ? T_OBOK : T_ORYGINAL;
    if (p->wybrane && strncmp(p->nazwa, o->nazwa, strlen(o->nazwa)) == 0 && p->nazwa[strlen(o->nazwa)] == '.')
        return 1; /* the program added the ending the user left out ("Raport" → "Raport.odt") */
    snprintf(p->nazwa, sizeof p->nazwa, "%s", o->nazwa);
    p->nl = strlen(p->nazwa);
    return 1;
}

static void odrzuc(int nr, uint32_t id, int wynik, const char *czemu)
{
    k1_log(TAG, "strefa %d: plik %u odrzucony (%s)", nr, id, czemu);
    l_odrzucone++;
    do_vmm(nr, id, K1_PLIK_GOTOWE, wynik);
}

/* STREFA_PLIK from zone nr's VMM: the name checked; a new file — gui decides, a changed version — written at once. */
void strefa_plik(int nr, const struct k1_komunikat *k, int fd)
{
    char nazwa[K1_DOK_NAZWA] = { 0 };
    struct pobranie *p;
    int rodzaj;
    if (znajdz(nr, k->obiekt) != NULL || fd < 0 || k1_memfd_sprawdz(fd, (size_t)k->c) != 0 ||
        pread(fd, nazwa, (size_t)k->c, 0) != k->c || !k1_dok_nazwa_poprawna(nazwa, (size_t)k->c)) {
        odrzuc(nr, k->obiekt, K1_PS_W_BLAD, "zły komunikat");
        return;
    }
    if ((p = miejsce(nr)) == NULL) {
        odrzuc(nr, k->obiekt, K1_PS_W_ODMOWA, "za dużo czeka");
        return;
    }
    *p = (struct pobranie){ .strefa = nr, .id = k->obiekt, .rozmiar = k1_kom_u64(k->a, k->b),
                             .tryb = T_POBRANE, .nl = (size_t)k->c };
    memcpy(p->nazwa, nazwa, sizeof nazwa);
    if (k->d != 0 && !zmiana(p, (uint32_t)k->d)) {
        memset(p, 0, sizeof *p);
        odrzuc(nr, k->obiekt, K1_PS_W_BLAD, "zmiana pliku, którego K1 tej strefie nie dał");
        return;
    }
    rodzaj = p->dotyczy ? K1_POB_ROD_ZMIANA : sesja_od_razu(nr) ? K1_POB_ROD_OD_RAZU : K1_POB_ROD_PYTAJ;
    k1_log(TAG, "strefa %d: plik %u (%llu B)%s", nr, p->id, (unsigned long long)p->rozmiar,
           rodzaj == K1_POB_ROD_ZMIANA ? ", zmieniona wersja — do oryginału" : " — decyduje pulpit");
    fd = k1_memfd_z_danymi("k1-nazwa", p->nazwa, p->nl); /* of a changed version: the original's */
    if (fd < 0) {
        koniec(p, K1_PS_W_BLAD, 1);
        return;
    }
    do_gui(k1_komunikat_nowy(K1_KOM_POBRANIE, (uint32_t)nr, (int32_t)p->id, k->a, k->b, (int32_t)p->nl, rodzaj), fd);
    close(fd);
    if (rodzaj == K1_POB_ROD_ZMIANA) {
        p->zapis = Z_ZAPISZ;
        nastepny_zapis();
    }
}

static int skarb_wyslij(struct pobranie *p, struct k1_komunikat k, int fd)
{
    if (k1_kanal_wyslij(kanal(p), &k, sizeof k, fd) != 0) {
        koniec(p, K1_PS_W_BLAD, 1);
        return -1;
    }
    p->skarb_czeka = k.typ;
    return 0;
}

/* The first piece of file p (its memfd kept: `pierwszy`) to skarbiec, as p->tryb says: ZAPISZ of the original, or NOWY
 * — then one memfd of the name and the content. */
static void pierwszy_kawalek(struct pobranie *p)
{
    static uint8_t b[K1_DOK_NAZWA + K1_DOK_KAWALEK];
    const struct powiazanie *o = p->dotyczy ? strefa_powiazanie(p->strefa, p->dotyczy) : NULL;
    size_t dl = p->rozmiar < K1_DOK_KAWALEK ? (size_t)p->rozmiar : K1_DOK_KAWALEK;
    int fd;
    if (p->tryb != T_POBRANE && o == NULL)
        p->tryb = T_POBRANE;
    if (kanal(p) < 0) {
        koniec(p, K1_PS_W_BLAD, 1);
        return;
    }
    if (p->tryb == T_ORYGINAL) {
        skarb_wyslij(p, k1_komunikat_nowy(K1_KOM_DOK_ZAPISZ, o->id, (int32_t)dl, !p->ostatni, !o->kopia, (int32_t)o->gen, 0),
                     p->pierwszy - 1);
        return;
    }
    memcpy(b, p->nazwa, p->nl);
    if (pread(p->pierwszy - 1, b + p->nl, dl, 0) != (ssize_t)dl || (fd = k1_memfd_z_danymi("k1-plik", b, p->nl + dl)) < 0) {
        koniec(p, K1_PS_W_BLAD, 1);
        return;
    }
    skarb_wyslij(p, k1_komunikat_nowy(K1_KOM_DOK_NOWY, p->tryb == T_OBOK ? o->folder : K1_FOLDER_POBRANE, K1_DOK_PLIK,
                                      (int32_t)p->nl, (int32_t)dl, K1_POCH_STREFA_OD + p->strefa, !p->ostatni), fd);
    close(fd);
}

/* skarbiec refused the first piece: the original has another content now or is gone, its folder is gone — the file goes
 * next to it, then into Pobrane (never lost, never over someone's work). 1: tried again, 0: a real end. */
static int inaczej(struct pobranie *p, int blad)
{
    if (p->pierwszy == 0 || p->tryb == T_POBRANE || blad > K1_DOK_BLAD_NAZWA || blad == K1_DOK_BLAD_BRAK_MIEJSCA)
        return 0;
    k1_log(TAG, "strefa %d: plik %u — %s (%d)", p->strefa, p->id,
           p->tryb == T_ORYGINAL ? "oryginał zmienił się albo go nie ma: obok" : "nie ma folderu: do Pobranych", blad);
    p->tryb++;
    pierwszy_kawalek(p);
    return 1;
}

/* The file whose turn it is: an empty one is written at once, any other asked for. */
static void zacznij(struct pobranie *p)
{
    const struct powiazanie *o = p->wybrane ? strefa_powiazanie(p->strefa, p->dotyczy) : NULL;
    if (o != NULL && o->id != 0) /* saved there meanwhile (Ctrl+S twice): the second one goes into it */
        p->wybrane = 0, p->tryb = T_ORYGINAL;
    p->zapis = Z_PISZE;
    if (p->rozmiar == 0) {
        int fd = k1_memfd_z_danymi("k1-plik", "", 0);
        if (fd < 0) {
            koniec(p, K1_PS_W_BLAD, 1);
            return;
        }
        p->pierwszy = fd + 1, p->nastepny = 1, p->ostatni = 1;
        pierwszy_kawalek(p);
        return;
    }
    o_kawalek(p, K1_PLIK_WYSLIJ);
}

static void nastepny_zapis(void)
{
    for (int i = 0; i < CZEKA_MAKS; i++)
        if (pob[i].zapis == Z_PISZE)
            return;
    for (int i = 0; i < CZEKA_MAKS; i++)
        if (pob[i].zapis == Z_ZAPISZ) {
            zacznij(&pob[i]);
            return;
        }
}

/* POBRANIE_DECYZJA from gui (or the test program): the user's answer about zone k->obiekt's file k->a. A file left in the
 * zone stays here (gui hears nothing: it knows), a file too big for Pliki ends. */
void pobranie_decyzja(const struct k1_komunikat *k)
{
    struct pobranie *p = znajdz((int)k->obiekt, (uint32_t)k->a);
    if (p == NULL || (p->zapis != Z_PYTA && p->zapis != Z_ZOSTAWIONY))
        return; /* the file ended meanwhile (its window went with POBRANIE_WYNIK) */
    if (p->rozmiar > K1_DOK_MAKS_BAJTY) {
        koniec(p, k->b == K1_POB_ZOSTAW ? K1_PS_W_ZOSTAWIONY : K1_PS_W_ZA_DUZY, 1);
        return;
    }
    if (k->b == K1_POB_ZOSTAW) {
        if (p->zapis == Z_PYTA)
            k1_log(TAG, "strefa %d: plik %u zostaje w strefie", p->strefa, p->id);
        p->zapis = Z_ZOSTAWIONY;
        p->kolejnosc = ++n_zostawionych;
        return;
    }
    p->zapis = Z_ZAPISZ;
    nastepny_zapis();
}

/* A piece from the VMM: to skarbiec — the first one as p->tryb says, the others DOK_KAWALEK. */
static void kawalek(struct pobranie *p, const struct k1_komunikat *k, int fd)
{
    uint64_t zostalo = p->rozmiar - p->zapisane, dl = (uint64_t)k->a;
    int ostatni = k->c == 1;
    if (p->zapis != Z_PISZE || p->skarb_czeka || (uint32_t)k->b != p->nastepny || dl > zostalo ||
        ostatni != (dl == zostalo) || k1_memfd_sprawdz(fd, (size_t)dl) != 0) {
        k1_log(TAG, "strefa %d: plik %u — zły kawałek od VMM", p->strefa, p->id);
        koniec(p, K1_PS_W_BLAD, 1);
        return;
    }
    p->nastepny++, p->zapisane += dl, p->ostatni = ostatni;
    p->czekal += k1_teraz() - p->od, p->od = 0;
    if (p->nastepny > 1) {
        skarb_wyslij(p, k1_komunikat_nowy(K1_KOM_DOK_KAWALEK, 0, k->a, 0, 0, 0, 0), fd);
        return;
    }
    if ((fd = fcntl(fd, F_DUPFD_CLOEXEC, 3)) < 0) {
        koniec(p, K1_PS_W_BLAD, 1);
        return;
    }
    p->pierwszy = fd + 1;
    pierwszy_kawalek(p);
}

/* STREFA_PLIK_KAWALEK and STREFA_PLIK_KONIEC from zone nr's VMM (strefy_siec.c). */
void strefa_plik_dalej(int nr, const struct k1_komunikat *k, int fd)
{
    struct pobranie *p = znajdz(nr, k->obiekt);
    if (p == NULL)
        return; /* a file that ended here already */
    if (k->typ == K1_KOM_STREFA_PLIK_KONIEC)
        koniec(p, k->a == K1_PS_W_ZOSTAWIONY && p->zapis != Z_PISZE ? K1_PS_W_ZOSTAWIONY : K1_PS_W_BLAD, 0);
    else
        kawalek(p, k, fd);
}

/* Zone nr ended (or its channel closed): its files with it. */
void strefa_pliki_koniec(int nr)
{
    for (int i = 0; i < CZEKA_MAKS; i++)
        if (pob[i].strefa == nr)
            koniec(&pob[i], pob[i].zapis == Z_PISZE || pob[i].dotyczy ? K1_PS_W_BLAD : K1_PS_W_ZOSTAWIONY, 0);
}

/* File p is in Pliki, as file `id` of type `typ` (0, 0: in the original): the zone's next change of it goes there. */
static void zapisany(struct pobranie *p, uint32_t id, int typ)
{
    struct powiazanie *o = p->dotyczy ? strefa_powiazanie(p->strefa, p->dotyczy) : NULL;
    if (o != NULL && p->tryb == T_ORYGINAL) {
        o->gen++; /* skarbiec: the next generation of the same file */
        id = o->id, typ = o->typ;
    } else if (o != NULL && p->tryb == T_OBOK) {
        o->id = id, o->gen = 1, o->typ = typ;
        snprintf(o->nazwa, sizeof o->nazwa, "%s", p->nazwa);
    }
    if (o != NULL)
        o->kopia = 1; /* Kosz has the content from before the zone, or the file is the zone's own */
    koniec_jako(p, K1_PS_W_ZAPISANY, 1, id, typ > 0 ? typ : K1_TYP_INNY);
}

/* skarbiec's answer on one of our channels. */
void pobranie_wynik_skarbca(const struct k1_komunikat *k)
{
    struct pobranie *p = NULL;
    for (int i = 0; i < CZEKA_MAKS; i++)
        if (pob[i].zapis == Z_PISZE && pob[i].skarb_czeka == k->a)
            p = &pob[i];
    if (p == NULL)
        return; /* the answer to an abandonment */
    p->skarb_czeka = 0;
    if (k->b != 0) {
        if (!inaczej(p, k->b))
            koniec(p, k->b == K1_DOK_BLAD_BRAK_MIEJSCA ? K1_PS_W_MIEJSCE : K1_PS_W_BLAD, 1);
        return;
    }
    pierwszy_zamknij(p);
    if (k->a == K1_KOM_DOK_KONIEC || (k->a != K1_KOM_DOK_KAWALEK && p->ostatni))
        zapisany(p, (uint32_t)k->c, k->d); /* the entry is written */
    else if (p->ostatni) /* the last piece is in: the entry now */
        skarb_wyslij(p, k1_komunikat_nowy(K1_KOM_DOK_KONIEC, 0, 0, 0, 0, 0, 0), -1);
    else
        o_kawalek(p, K1_PLIK_DALEJ);
}

/* Every loop: the file being written, when its zone does not send it (its own fault or a hostile one) — the next one's
 * turn. The time skarbiec needs does not count, nor the computer's sleep (k1_teraz stands). */
void strefy_pliki_okresowe(double t)
{
    for (int i = 0; i < CZEKA_MAKS; i++) {
        struct pobranie *p = &pob[i];
        if (p->zapis != Z_PISZE || p->od <= 0 || p->czekal + t - p->od < CZEKA_VMM_S + CZEKA_KAWALEK_S * p->nastepny)
            continue;
        k1_log(TAG, "strefa %d: plik %u — VMM nie przysyła reszty, przerywam", p->strefa, p->id);
        koniec(p, K1_PS_W_BLAD, 1);
        return;
    }
}

/* The channel K1_WL_DO_STREF closed (strefy_do.c): a changed version being written ends. */
void pobranie_skarb_koniec(void)
{
    for (int j = 0; j < CZEKA_MAKS; j++)
        if (pob[j].zapis == Z_PISZE && pob[j].tryb != T_POBRANE)
            koniec(&pob[j], K1_PS_W_BLAD, 1);
}

void obsluz_pobrania_skarb(void)
{
    for (int i = 0; i < 16 && pob_skarb >= 0; i++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(pob_skarb, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
        if (fd >= 0)
            close(fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) { /* skarbiec ended: what was being written is gone with it */
            close(pob_skarb);
            pob_skarb = -1;
            for (int j = 0; j < CZEKA_MAKS; j++)
                if (pob[j].zapis == Z_PISZE && pob[j].tryb == T_POBRANE)
                    koniec(&pob[j], K1_PS_W_BLAD, 1);
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_DOK_WYNIK)
            pobranie_wynik_skarbca(&k);
    }
}
