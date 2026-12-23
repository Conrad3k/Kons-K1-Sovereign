/* K1 agent — files from K1 into the session (0.11.0 step 3, ADR 0052, D4: A): "Wyślij do…" / "Otwórz w…" in Pliki. The
 * VMM sends PLIK (the name K1 gives it, the size, "otworz") and BAJTY; the bytes go to a hidden file in "Z K1"
 * (".k1-<nr>", O_EXCL, O_NOFOLLOW), renamed at the end to the name — "name (2).ext"… when another file has it; the same
 * file again (0.28.7: the same bytes) keeps its copy, so the program shows the window or the tab it has. ODEBRANY tells K1
 * (0 saved, 1 not). "otworz": one line with the file's address, percent-encoded, on the FIFO of gosc
 * (gosc/aplikacja_pliki.c) or, without it, the compositor's (it types it into a new tab: kompozytor/otworz.c). The copies
 * K1 has go at the end of every session. What K1 gave stays known (its number, the name it got here):
 * a changed version of it goes back as ZGLOS with dotyczy (main.c).
 * 0.11.0 step 4: files dropped on the session's window — UPUSC (how many, where) and then their PLIK frames with tryb
 * UPUSC; when the last one is in "Z K1", one line "upusc X Y <address>…" goes to the compositor, which drops them on
 * the window there (wl_data_device, text/uri-list: kompozytor/dane.c). */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "agent.h"

#define ODEBRANYCH 32
#define POROWNAJ_MAKS (512u << 20) /* larger files are not compared: a second copy */

static int katalog = -1, fifo = -1, programu = -1;
static const char *fifo_sciezka, *programu_sciezka, *folder; /* folder: "Z K1" or, in English, "From K1" (0.28.0; gosc/jezyk.c) */
static struct {
    int jest, otworz, fd;
    uint32_t nr;
    uint64_t rozmiar, jest_bajtow;
    char nazwa[K1_PS_NAZWA_MAKS + 1], tymczasowa[32];
} od;
static struct odebrany {
    uint32_t nr;
    int nie_ma; /* 0.28.5: its last changed version is not in Pliki (no room, an error) */
    char nazwa[K1_PS_NAZWA_MAKS + 1], oryg[K1_PS_NAZWA_MAKS + 1]; /* here; the one K1 said */
} odebrane[ODEBRANYCH];
static unsigned n_odebranych;
static struct {
    uint32_t n, przyszlo, x, y; /* n 0: no drop waiting */
    char adresy[K1_PRZ_DO_STREFY_MAKS * 1024];
    size_t dl;
} up;

int odbior_start(const char *z_k1, const char *fifo_, const char *fifo_programu)
{
    fifo_sciezka = fifo_;
    programu_sciezka = fifo_programu;
    folder = z_k1;
    katalog = open(z_k1, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    return katalog >= 0 ? 0 : -1;
}

static void wynik(uint32_t nr, uint32_t w)
{
    struct k1_ps_ramka r = { .typ = K1_PS_ODEBRANY, .nr = nr, .wynik = w };
    if (ramka(&r) != 0)
        rozlacz();
}

static void porzuc(void)
{
    if (!od.jest)
        return;
    close(od.fd);
    unlinkat(katalog, od.tymczasowa, 0);
    od.jest = 0;
}

void odbior_rozlacz(void)
{
    porzuc();
}

/* A name K1 gave may be a name here: not ".", "..", hidden, no "/". */
static int nazwa_dobra(const char *n)
{
    return n[0] != '\0' && n[0] != '.' && strchr(n, '/') == NULL;
}

/* The free name in "Z K1": `nazwa`, else "base (2).ext"… (up to 99); 0, or -1. */
int odbior_wolna(const char *nazwa, char *out, size_t n)
{
    const char *kropka = strrchr(nazwa, '.');
    size_t baza = kropka != NULL && kropka != nazwa ? (size_t)(kropka - nazwa) : strlen(nazwa);
    snprintf(out, n, "%s", nazwa);
    for (int i = 2; i < 100 && faccessat(katalog, out, F_OK, AT_SYMLINK_NOFOLLOW) == 0; i++)
        snprintf(out, n, "%.*s (%d)%s", (int)baza, nazwa, i, nazwa + baza);
    return faccessat(katalog, out, F_OK, AT_SYMLINK_NOFOLLOW) == 0 ? -1 : 0;
}

/* 1 when file `nazwa` of "Z K1" has the same bytes as the file that just came. */
static int taki_sam(const char *nazwa)
{
    static uint8_t a[65536], b[65536];
    struct stat st;
    uint64_t o = 0;
    int f = openat(katalog, nazwa, O_RDONLY | O_NOFOLLOW | O_CLOEXEC), g = -1, r = 0;
    if (f >= 0 && fstat(f, &st) == 0 && S_ISREG(st.st_mode) && (uint64_t)st.st_size == od.rozmiar && od.rozmiar <= POROWNAJ_MAKS)
        g = openat(katalog, od.tymczasowa, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    for (r = g >= 0; r && o < od.rozmiar;) {
        size_t ile = od.rozmiar - o < sizeof a ? (size_t)(od.rozmiar - o) : sizeof a;
        r = pread(f, a, ile, (off_t)o) == (ssize_t)ile && pread(g, b, ile, (off_t)o) == (ssize_t)ile && memcmp(a, b, ile) == 0;
        o += ile;
    }
    if (f >= 0)
        close(f);
    if (g >= 0)
        close(g);
    return r;
}

/* The file that came whole gets its place in "Z K1": the copy it already has there (one K1 gave in this session, with the
 * same bytes — known by its new number from now on), else a free name. NULL: no place for it. */
static struct odebrany *miejsce(void)
{
    char nazwa[K1_PS_NAZWA_MAKS + 16];
    struct odebrany *o;
    for (o = odebrane; o < odebrane + ODEBRANYCH; o++)
        if (o->nazwa[0] != '\0' && strcmp(o->oryg, od.nazwa) == 0 && taki_sam(o->nazwa)) {
            unlinkat(katalog, od.tymczasowa, 0);
            return o;
        }
    if (odbior_wolna(od.nazwa, nazwa, sizeof nazwa) != 0 || strlen(nazwa) > K1_PS_NAZWA_MAKS ||
        renameat(katalog, od.tymczasowa, katalog, nazwa) != 0)
        return NULL;
    o = &odebrane[n_odebranych++ % ODEBRANYCH];
    memcpy(o->nazwa, nazwa, strlen(nazwa) + 1);
    memcpy(o->oryg, od.nazwa, strlen(od.nazwa) + 1);
    return o;
}

/* `t` at a + d, everything but letters, digits and the characters of `tez` as %XX: the new length. */
static size_t zakoduj(const char *t, const char *tez, char *a, size_t d, size_t n)
{
    for (const unsigned char *c = (const unsigned char *)t; *c && d + 5 < n; c++) {
        if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || strchr(tez, *c) != NULL)
            a[d++] = (char)*c;
        else
            d += (size_t)snprintf(a + d, n - d, "%%%02X", *c);
    }
    return d;
}

/* The file's address (file:///home/k1/Z%20K1/<name>) into a (n ≥ 1024): its length. */
static size_t adres(const char *nazwa, char *a, size_t n)
{
    size_t d = zakoduj(folder, "/.-_", a, (size_t)snprintf(a, n, "file://"), n);
    a[d++] = '/';
    return zakoduj(nazwa, ".-_", a, d, n);
}

static void do_kolejki(int *fd, const char *sciezka, const char *linia, size_t d, const char *co)
{
    if (*fd < 0)
        *fd = open(sciezka, O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (*fd < 0 || write(*fd, linia, d) != (ssize_t)d)
        loguj("%s: prośba nieprzyjęta", co);
}

/* 0.11.0 step 5: "wklej <nr> <n>" and the text — written whole (blocking: the compositor reads its FIFO all the time). */
int odbior_tekst(uint32_t nr, const uint8_t *t, size_t n)
{
    char l[48];
    size_t d = (size_t)snprintf(l, sizeof l, "wklej %u %zu\n", nr, n), o = 0;
    if (fifo < 0)
        fifo = open(fifo_sciezka, O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (fifo < 0 || fcntl(fifo, F_SETFL, 0) != 0)
        return -1;
    if (write(fifo, l, d) != (ssize_t)d)
        o = n + 1;
    while (o < n) {
        ssize_t w = write(fifo, t + o, n - o);
        if (w <= 0)
            break;
        o += (size_t)w;
    }
    fcntl(fifo, F_SETFL, O_NONBLOCK);
    return o == n ? 0 : -1;
}

/* "Otwórz w…": the file's address to the compositor, or to the program itself (0.28.5). */
static void otworz(const char *nazwa)
{
    char a[1024];
    size_t d = adres(nazwa, a, sizeof a - 1);
    a[d++] = '\n';
    if (programu_sciezka != NULL)
        do_kolejki(&programu, programu_sciezka, a, d, "otwórz w programie");
    else
        do_kolejki(&fifo, fifo_sciezka, a, d, "otwórz w");
}

/* A file dropped on the window is in "Z K1" (nazwa; NULL: it did not come): the last one — the drop. */
static void upuszczony(const char *nazwa)
{
    char l[24 + sizeof up.adresy];
    size_t d;
    if (nazwa != NULL && up.dl + 1024 < sizeof up.adresy) {
        up.adresy[up.dl++] = ' ';
        up.dl += adres(nazwa, up.adresy + up.dl, sizeof up.adresy - up.dl);
    }
    if (++up.przyszlo < up.n)
        return;
    loguj("upuszczenie: %u z %u plików na okno", up.dl > 0 ? up.przyszlo : 0, up.n);
    if (up.dl > 0) {
        d = (size_t)snprintf(l, sizeof l, "upusc %u %u", up.x, up.y);
        memcpy(l + d, up.adresy, up.dl);
        d += up.dl;
        l[d++] = '\n';
        do_kolejki(&fifo, fifo_sciezka, l, d, "upuszczenie");
    }
    up.n = 0;
}

static void koniec(void)
{
    struct odebrany *o;
    close(od.fd);
    od.jest = 0;
    o = miejsce();
    if (o != NULL) {
        plik_znany(katalog, o->nazwa);
        o->nr = od.nr, o->nie_ma = 0;
        loguj("plik %u z K1 w „Z K1”%s", od.nr, od.otworz == K1_PS_TRYB_OTWORZ ? " — otwieram"
                                              : od.otworz == K1_PS_TRYB_UPUSC ? " — upuszczony na okno"
                                              : od.otworz == K1_PS_TRYB_OKNO ? " — dla programu" : "");
        if (od.otworz == K1_PS_TRYB_OTWORZ)
            otworz(o->nazwa);
    } else {
        unlinkat(katalog, od.tymczasowa, 0);
    }
    if (od.otworz == K1_PS_TRYB_UPUSC && up.n > 0)
        upuszczony(o != NULL ? o->nazwa : NULL);
    if (od.otworz == K1_PS_TRYB_OKNO) /* 0.28.5: the user picked it in the program's window (okno.c) */
        okno_plik(o != NULL ? o->nazwa : NULL);
    wynik(od.nr, o == NULL);
}

void odbior_ramka(const struct k1_ps_ramka *r)
{
    if (r->typ == K1_PS_UPUSC) { /* an earlier drop not finished: it is gone */
        up.n = r->nr, up.przyszlo = 0, up.x = r->x, up.y = r->y, up.dl = 0;
        return;
    }
    if (r->typ == K1_PS_PLIK) {
        porzuc(); /* a new file: one that did not end is gone */
        snprintf(od.tymczasowa, sizeof od.tymczasowa, ".k1-%u", r->nr);
        unlinkat(katalog, od.tymczasowa, 0);
        od.fd = nazwa_dobra(r->nazwa) ? openat(katalog, od.tymczasowa, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600)
                                     : -1;
        if (od.fd < 0) {
            if (r->dodatek == K1_PS_TRYB_UPUSC && up.n > 0)
                upuszczony(NULL);
            if (r->dodatek == K1_PS_TRYB_OKNO)
                okno_plik(NULL);
            wynik(r->nr, 1);
            return;
        }
        od.jest = 1, od.nr = r->nr, od.otworz = (int)r->dodatek;
        od.rozmiar = r->rozmiar, od.jest_bajtow = 0;
        snprintf(od.nazwa, sizeof od.nazwa, "%s", r->nazwa);
        if (od.rozmiar == 0)
            koniec();
        return;
    }
    if (!od.jest || r->nr != od.nr || r->dl > od.rozmiar - od.jest_bajtow ||
        pwrite(od.fd, r->dane, r->dl, (off_t)od.jest_bajtow) != (ssize_t)r->dl) {
        if (od.jest && r->nr == od.nr) {
            int tryb = od.otworz;
            porzuc();
            if (tryb == K1_PS_TRYB_UPUSC && up.n > 0)
                upuszczony(NULL);
            if (tryb == K1_PS_TRYB_OKNO)
                okno_plik(NULL);
            wynik(r->nr, 1);
        }
        return;
    }
    od.jest_bajtow += r->dl;
    if (od.jest_bajtow == od.rozmiar)
        koniec();
}

/* "name(N).ext" (Firefox's next free name of a download) of `oryg`: 1. */
static int kolejna_nazwa(const char *n, const char *oryg)
{
    const char *k = strrchr(oryg, '.');
    size_t baza = k != NULL && k != oryg ? (size_t)(k - oryg) : strlen(oryg), i = baza + 1;
    if (strncmp(n, oryg, baza) != 0 || n[baza] != '(' || n[i] < '1' || n[i] > '9')
        return 0;
    while (n[i] >= '0' && n[i] <= '9')
        i++;
    return n[i] == ')' && strcmp(n + i + 1, oryg + baza) == 0;
}

uint32_t odbior_dotyczy(const char *nazwa, int z_k1)
{
    unsigned ile = n_odebranych < ODEBRANYCH ? n_odebranych : ODEBRANYCH;
    for (unsigned k = 0; k < ile; k++) { /* the newest first */
        unsigned j = (n_odebranych - 1 - k) % ODEBRANYCH;
        if (strcmp(odebrane[j].nazwa, nazwa) == 0 || (!z_k1 && kolejna_nazwa(nazwa, odebrane[j].nazwa)))
            return odebrane[j].nr;
    }
    return 0;
}

void odbior_zapisany(uint32_t nr, int dobrze)
{
    for (int i = 0; i < ODEBRANYCH; i++)
        if (odebrane[i].nr == nr && odebrane[i].nazwa[0] != '\0')
            odebrane[i].nie_ma = !dobrze;
}

void odbior_sprzatnij(void)
{
    int n = 0;
    for (int i = 0; i < ODEBRANYCH; i++)
        if (odebrane[i].nazwa[0] != '\0' && !odebrane[i].nie_ma)
            n += unlinkat(katalog, odebrane[i].nazwa, 0) == 0;
    if (n > 0)
        loguj("koniec sesji: %d kopii plików usuniętych (oryginały są w Plikach)", n);
}
