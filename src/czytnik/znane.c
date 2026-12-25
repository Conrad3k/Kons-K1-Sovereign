/* K1 czytnik — the stick: its file system (k1_wolumin.h), the entries the clients were told about, folders and files. Part of
 * czytnik (czytnik.h). */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "czytnik.h"
#include "k1_indeks.h"
#include "k1_io.h"
#include "k1_log.h"
#include "k1_memfd.h"

#define ZNANYCH (1 << 15) /* entries remembered (then forgotten all at once): two of the largest folders Pliki take */
#define TYP_BAJTY 4096    /* the start of a file read to know its type (a .docx tells after its first entries) */
_Static_assert(ZNANYCH >= 2 * K1_PEN_FOLDER_MAKS, "czytnik: a folder fits after another one");

struct k1_wolumin wol;
int wol_jest;
static struct znany znane[ZNANYCH];
static int n_znanych;
static uint32_t przesuniecie = K1_DOK_PIERWSZY - 1; /* id = index + 1 + this; ids of forgotten entries are never given again */
static struct k1_idx po_polozeniu; /* where on the stick → its place in znane[] (0.8.1, ADR 0034) */
static struct k1_idx_slot sloty[2 * ZNANYCH];
static struct k1_pen_wpis wpisy[K1_PEN_WPISOW];

static int czytaj_nosnik(void *ctx, uint64_t od, void *buf, uint32_t n)
{
    (void)ctx;
    return k1_czytaj_calosc(FD_NOSNIK, buf, n, od);
}

int nosnik_otworz(void)
{
    struct k1_nosnik n = { czytaj_nosnik, NULL, 0 };
    off_t rozm = lseek(FD_NOSNIK, 0, SEEK_END);
    int r;
    if (rozm <= 0)
        return K1_PEN_BLAD_ODCZYT;
    n.rozmiar = (uint64_t)rozm;
    r = k1_wolumin_otworz(&wol, &n);
    wol_jest = r == 0;
    if (wol_jest)
        k1_log(TAG, "pendrive: %s, klaster %u B, %llu MiB", k1_pen_system(wol.rodzaj), k1_wolumin_klaster(&wol),
               (unsigned long long)(n.rozmiar >> 20));
    else
        k1_log(TAG, "pendrive: %s", r == K1_PEN_BLAD_FORMAT ? "nie FAT, exFAT ani NTFS — nie do odczytu" :
                                    r == K1_PEN_BLAD_ODCZYT ? "błąd odczytu" : "system plików uszkodzony");
    return r;
}

const struct znany *znany(uint32_t id)
{
    if (id <= przesuniecie || id - przesuniecie > (uint32_t)n_znanych || znane[id - przesuniecie - 1].zapomniany)
        return NULL;
    return &znane[id - przesuniecie - 1];
}

static uint32_t skrot(uint64_t polozenie)
{
    return k1_idx_skrot(K1_IDX_START, &polozenie, sizeof polozenie);
}

static int pasuje(const void *ctx, int32_t i)
{
    return znane[i].polozenie == *(const uint64_t *)ctx;
}

static void zapomnij(int32_t i)
{
    k1_idx_usun(&po_polozeniu, skrot(znane[i].polozenie), i);
    znane[i].zapomniany = 1;
}

/* The id of an entry: the same entry keeps its id while it is remembered; another file in its place (K1 deleted one and
 * wrote a new one there) gets a new id. 0 when there is no room. */
static uint32_t zapamietaj(const struct k1_wol_wpis *w, uint32_t folder_id, int typ)
{
    int32_t i;
    if (po_polozeniu.s == NULL)
        k1_idx_init(&po_polozeniu, sloty, 2 * ZNANYCH);
    i = k1_idx_znajdz(&po_polozeniu, skrot(w->polozenie), pasuje, &w->polozenie);
    if (i >= 0 && (znane[i].plik.poczatek != w->plik.poczatek || znane[i].plik.rozmiar != w->plik.rozmiar)) {
        zapomnij(i);
        i = -1;
    }
    if (i < 0) {
        if (n_znanych == ZNANYCH || przesuniecie + (uint32_t)n_znanych + 1 > K1_PEN_ID_MAKS)
            return 0;
        i = n_znanych++;
        k1_idx_wstaw(&po_polozeniu, skrot(w->polozenie), i);
    }
    znane[i] = (struct znany){ w->polozenie, w->plik, folder_id, (uint8_t)(w->folder != 0), (uint8_t)typ, 0, w->czas, "" };
    memcpy(znane[i].nazwa, w->nazwa, sizeof w->nazwa);
    return przesuniecie + (uint32_t)i + 1;
}

void znane_folderu(uint32_t folder_id, void (*f)(void *ctx, uint32_t id, const struct znany *z), void *ctx)
{
    for (int i = 0; i < n_znanych; i++)
        if (znane[i].folder_id == folder_id && !znane[i].folder && !znane[i].zapomniany)
            f(ctx, przesuniecie + (uint32_t)i + 1, &znane[i]);
}

/* ---- after K1 wrote on the stick ---- */

#define GLEBOKO 32 /* more folders above a file than Pliki follow */
struct szukany {
    uint32_t folder;        /* files of this folder of znane[] that are found: `jest` */
    const struct znany *ten; /* one folder looked for (NULL: the files) */
    int znaleziony;
};
static uint8_t jest[ZNANYCH];

static int szukaj(void *ctx, const struct k1_wol_wpis *w)
{
    struct szukany *s = ctx;
    if (s->ten != NULL) {
        s->znaleziony = w->folder && w->plik.poczatek == s->ten->plik.poczatek;
        return s->znaleziony;
    }
    for (int i = 0; i < n_znanych && !w->folder; i++)
        if (znane[i].folder_id == s->folder && znane[i].plik.poczatek == w->plik.poczatek && znane[i].plik.rozmiar == w->plik.rozmiar)
            jest[i] = 1;
    return 0;
}

/* Folder `id` is where it was: found by its first cluster in the folder above, up to the main one. */
static int folder_jest(uint32_t id)
{
    for (int krok = 0; id != 0; krok++) {
        const struct znany *z = znany(id), *nad = z != NULL && z->folder_id != 0 ? znany(z->folder_id) : NULL;
        struct szukany s = { 0, z, 0 };
        if (z == NULL || (z->folder_id != 0 && nad == NULL) || krok == GLEBOKO ||
            k1_wolumin_folder(&wol, nad != NULL ? &nad->plik : NULL, szukaj, &s) != 0 || !s.znaleziony)
            return 0;
        id = z->folder_id;
    }
    return 1;
}

void sprawdz_znane(uint32_t id)
{
    const struct znany *z = znany(id), *f = z != NULL && z->folder_id != 0 ? znany(z->folder_id) : NULL;
    struct szukany s = { z != NULL ? z->folder_id : 0, NULL, 0 };
    int zniknelo = 0;
    k1_wolumin_zapomnij(&wol);
    if (z == NULL)
        return;
    memset(jest, 0, sizeof jest);
    if (folder_jest(z->folder_id))
        k1_wolumin_folder(&wol, f != NULL ? &f->plik : NULL, szukaj, &s);
    for (int i = 0; i < n_znanych; i++)
        if (znane[i].folder_id == s.folder && !znane[i].folder && !znane[i].zapomniany && !jest[i]) {
            zapomnij(i);
            zniknelo++;
        }
    if (zniknelo > 0)
        k1_log(TAG, "plików, których już nie ma: %d", zniknelo);
}

/* ---- the list of a folder ---- */

struct spis {
    int n, wiecej, bez_miejsca;
    uint32_t folder, od, pominiete; /* the list starts at entry `od` of the folder (0.8.2 step 2): entries before it skipped */
};

struct poczatek {
    uint8_t b[TYP_BAJTY];
    uint32_t n;
};
static int do_poczatku(void *ctx, const void *buf, uint32_t n)
{
    struct poczatek *p = ctx;
    uint32_t ile = n < TYP_BAJTY - p->n ? n : TYP_BAJTY - p->n;
    memcpy(p->b + p->n, buf, ile);
    p->n += ile;
    return 0;
}

/* The type from the content, as skarbiec does it (never from the name). */
static int typ_pliku(const struct k1_wol_wpis *w)
{
    struct poczatek p = { { 0 }, 0 };
    if (k1_wolumin_czytaj(&wol, &w->plik, 0, TYP_BAJTY, do_poczatku, &p) != 0 || (w->plik.rozmiar > 0 && p.n == 0))
        return K1_TYP_INNY;
    return k1_dok_typ(p.b, p.n, w->plik.rozmiar);
}

static int do_spisu(void *ctx, const struct k1_wol_wpis *w)
{
    struct spis *s = ctx;
    struct k1_pen_wpis *p = &wpisy[s->n];
    if (s->pominiete < s->od) { /* in an earlier list: neither remembered again nor its type read */
        s->pominiete++;
        return 0;
    }
    if (s->n == K1_PEN_WPISOW) {
        s->wiecej = 1;
        return 1;
    }
    memset(p, 0, sizeof *p);
    p->typ = (uint8_t)(w->folder ? 0 : typ_pliku(w));
    p->id = zapamietaj(w, s->folder, p->typ);
    if (p->id == 0) {
        s->bez_miejsca = 1;
        return 1;
    }
    p->rodzaj = w->folder ? K1_DOK_FOLDER : K1_DOK_PLIK;
    p->rozmiar = w->folder ? 0 : w->plik.rozmiar;
    p->czas = w->czas;
    p->polozenie = w->polozenie;
    memcpy(p->nazwa, w->nazwa, sizeof p->nazwa);
    s->n++;
    return 0;
}

int spis_folderu(uint32_t id, uint32_t od, uint8_t *lista, int *n, int *wiecej)
{
    const struct znany *z = id == 0 ? NULL : znany(id);
    struct k1_wol_plik folder;
    struct spis s = { 0, 0, 0, id, od, 0 };
    int r;
    if (id != 0 && (z == NULL || !z->folder))
        return K1_PEN_BLAD_BRAK;
    if (z != NULL)
        folder = z->plik; /* znane[] changes while the folder is read */
    if (od == 0)
        k1_wolumin_zapomnij(&wol); /* K1 may have written there since */
    r = k1_wolumin_folder(&wol, z != NULL ? &folder : NULL, do_spisu, &s);
    if (s.bez_miejsca) { /* forget everything: the ids sent so far will not be known */
        przesuniecie += (uint32_t)n_znanych;
        n_znanych = 0;
        k1_idx_czysc(&po_polozeniu);
        return K1_PEN_BLAD_BRAK;
    }
    if (r != 0) {
        k1_log(TAG, "folder nieczytelny (%d)", r);
        return r;
    }
    *n = s.n;
    *wiecej = s.wiecej;
    return (int)k1_pen_lista_zapisz(wpisy, s.n, id, s.wiecej, lista);
}

/* ---- a file ---- */

static int do_memfd(void *ctx, const void *buf, uint32_t n)
{
    int fd = *(int *)ctx;
    size_t z = 0;
    while (z < n) {
        ssize_t r = write(fd, (const char *)buf + z, n - z);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            return -1;
        z += (size_t)r;
    }
    return 0;
}

int tresc_do_memfd(const struct znany *z, const char *przed, size_t dl, uint64_t od, uint32_t ile)
{
    int fd = k1_memfd_nowy("k1-pendrive-plik"), r;
    if (fd < 0 || do_memfd(&fd, przed, (uint32_t)dl) != 0) {
        if (fd >= 0)
            close(fd);
        return K1_PEN_BLAD_PAMIEC;
    }
    r = k1_wolumin_czytaj(&wol, &z->plik, od, ile, do_memfd, &fd);
    if (r == 0 && k1_memfd_zapieczetuj(fd) != 0)
        return K1_PEN_BLAD_PAMIEC; /* the fd is closed */
    if (r != 0) {
        close(fd);
        k1_log(TAG, "plik nieczytelny (%d)", r);
        return r;
    }
    return fd;
}

_Static_assert(NOSNIK_BLAD_FORMAT == K1_PEN_BLAD_FORMAT && NOSNIK_BLAD_ODCZYT == K1_PEN_BLAD_ODCZYT &&
                   NOSNIK_BLAD_USZKODZONY == K1_PEN_BLAD_USZKODZONY && NOSNIK_BLAD_WINDOWS == K1_PEN_BLAD_WINDOWS,
               "czytnik: the results of the readers travel as K1_PEN_BLAD_*");
