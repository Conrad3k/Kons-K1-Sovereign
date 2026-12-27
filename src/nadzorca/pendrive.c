/* K1 nadzorca — the USB sticks (0.8.0 step 3, ADR 0031; 0.30.0, ADR 0116: up to K1_PENDRIVE_MAKS at once): tells Pliki
 * which sticks are plugged in (their fd 6), starts a czytnik for a stick when somebody wants to read it — the whole stick opened
 * read only — and brings it its clients, each with a channel of its own: Pliki, the application the user opened a file in
 * (PENDRIVE_PLIK), we ourselves for a file that goes to a program in a zone (strefy_do.c). A stick that goes away takes its
 * czytnik with it; one without clients is stopped. After a gesture that writes (0.30.0, ADR 0116 pkt 7) a pisarz gets the stick
 * opened for writing, one at a time, until Pliki let it go; "Wysuń" stops both and hides the stick until it is pulled out.
 * We never read a stick ourselves (only sysfs: which disk it is). The same
 * channel of Pliki asks for a picture decoder (DEKODER, step 4: dekoder.c). Part of nadzorca (see main.c). */
#include "nadzorca.h"

#include "k1_memfd.h"

int pen_kanal = -1; /* our end of Pliki's fd 6 */
int pen_ster[K1_PENDRIVE_MAKS + 1] = { [0 ... K1_PENDRIVE_MAKS] = -1 };  /* our end of the fd 3 of each stick's czytnik */
int pen_tresc[K1_PENDRIVE_MAKS + 1] = { [0 ... K1_PENDRIVE_MAKS] = -1 }; /* our own channel to it, for the zones */
static struct {
    struct k1_pendrive dysk; /* name "": no stick */
    int32_t klientow;        /* brought to its czytnik so far */
    int wyslany;             /* Pliki know of it */
    int czeka;               /* Pliki asked for it while its previous czytnik was still ending */
    int wysuniety;           /* "Wysuń": not shown any more, until it is pulled out */
} pen[K1_PENDRIVE_MAKS + 1]; /* by the number Pliki have, from 1; a stick keeps it while it is plugged in */

static int pisany;    /* the stick pisarz writes on, 0: it does not run */
static int pisac_po;  /* asked for while the previous pisarz was still ending: the stick to write on next, 0: none */
static int wysunac_po; /* the same for "Wysuń" */

/* The czytnik of stick nr: its own row of uslugi[] (one profile). */
static struct usluga *czytnik(int nr)
{
    for (size_t i = 0; i < N_USLUG; i++)
        if (uslugi[i].profil == K1_PROFIL_CZYTNIK && uslugi[i].kolejna == nr - 1)
            return &uslugi[i];
    return NULL; /* not possible: _Static_assert in uslugi.c */
}

void pliki_wyslij(struct k1_komunikat k, int fd)
{
    if (pen_kanal >= 0 && k1_kanal_wyslij(pen_kanal, &k, sizeof k, fd) != 0)
        k1_log(TAG, "pendrive: wysłanie do Plików nieudane");
}

static void pokaz(int nr)
{
    int jest = pen[nr].dysk.nazwa[0] != '\0' && !pen[nr].wysuniety;
    uint64_t mib = jest ? pen[nr].dysk.bajty >> 20 : 0; /* one that went has no size: Pliki refuse the message otherwise */
    int sd = jest && strncmp(pen[nr].dysk.nazwa, "mmcblk", 6) == 0;
    if (pen_kanal < 0 || (!jest && !pen[nr].wyslany))
        return;
    pliki_wyslij(k1_komunikat_nowy(K1_KOM_PENDRIVE, (uint32_t)nr, jest, mib > INT32_MAX ? INT32_MAX : (int32_t)mib, sd, 0, 0), -1);
    pen[nr].wyslany = jest;
    k1_log(TAG, "pendrive %d%s: %s", nr, sd ? " (karta SD)" : "", jest ? "podłączony (Pliki pokazują go)" : "brak");
}

void pendrive_nowy_kanal(void)
{
    for (int nr = 1; nr <= K1_PENDRIVE_MAKS; nr++)
        pen[nr].wyslany = 0; /* new Pliki: tell them again */
    pisac_po = wysunac_po = 0;
    pendrive_sprawdz();
}

static void zamknij(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

/* The czytnik of stick nr is not needed any more; its clients see their channels end. */
static void zatrzymaj(int nr)
{
    if (czytnik(nr)->pid > 0)
        kill(czytnik(nr)->pid, SIGKILL);
    zamknij(&pen_ster[nr]);
    zamknij(&pen_tresc[nr]);
    strefa_do_bez_pendrive(nr);
}

static int ten_sam(const struct k1_pendrive *a, const struct k1_pendrive *b)
{
    return strcmp(a->nazwa, b->nazwa) == 0 && a->kolejny == b->kolejny && a->bajty == b->bajty;
}

/* After a disk event (and every few seconds): sticks came or went. */
void pendrive_sprawdz(void)
{
    struct k1_pendrive s[K1_PENDRIVE_MAKS];
    int n = k1_pendrive_spis(SYS, s, K1_PENDRIVE_MAKS), nr, i;
    for (nr = 1; nr <= K1_PENDRIVE_MAKS; nr++) {
        for (i = 0; i < n && !ten_sam(&s[i], &pen[nr].dysk); i++)
            ;
        if (i < n) {
            s[i].nazwa[0] = '\0'; /* has its number */
        } else if (pen[nr].dysk.nazwa[0] != '\0') {
            k1_log(TAG, "pendrive %d: odłączony%s", nr, czytnik(nr)->pid > 0 ? " — zatrzymuję czytnik" : "");
            zatrzymaj(nr);
            if (pisany == nr)
                kill(usluga_profilu(K1_PROFIL_PISARZ)->pid, SIGKILL);
            pen[nr].dysk.nazwa[0] = '\0';
            pen[nr].wysuniety = 0;
            pokaz(nr);
        }
    }
    for (i = 0; i < n; i++) {
        for (nr = 1; nr <= K1_PENDRIVE_MAKS && (s[i].nazwa[0] == '\0' || pen[nr].dysk.nazwa[0] != '\0'); nr++)
            ;
        if (nr <= K1_PENDRIVE_MAKS)
            pen[nr].dysk = s[i];
    }
    for (nr = 1; nr <= K1_PENDRIVE_MAKS; nr++)
        if (pen[nr].dysk.nazwa[0] != '\0' && !pen[nr].wyslany && !pen[nr].wysuniety)
            pokaz(nr);
}

/* Starts the czytnik of stick nr: fd 3 = its channel to us (each end checks the other), fd 4 = the stick. 0 or -1. */
static int uruchom_czytnik(int nr)
{
    struct usluga *u = czytnik(nr);
    int fds[2], para[2];
    if (u->pid > 0)
        return pen_ster[nr] >= 0 ? 0 : -1; /* -1: the previous one is just ending */
    if ((fds[1] = otworz_urzadzenie(pen[nr].dysk.nazwa, O_RDONLY)) < 0) {
        k1_log(TAG, "pendrive %d: nie można otworzyć %s: %s", nr, pen[nr].dysk.nazwa, strerror(errno));
        return -1;
    }
    if (k1_kanal_utworz_obie(para) != 0) {
        close(fds[1]);
        return -1;
    }
    fds[0] = para[0];
    if (uruchom(u, &profile[K1_PROFIL_CZYTNIK], fds, 2) > 0) {
        zamknij(&pen_tresc[nr]);
        pen_ster[nr] = para[1];
        pen[nr].klientow = 0;
        k1_log(TAG, "pendrive %d: czytnik dla %s (tylko odczyt), pid %d, uid %d", nr, pen[nr].dysk.nazwa, (int)u->pid,
               (int)profile[K1_PROFIL_CZYTNIK].uid);
    } else {
        close(para[1]);
    }
    close(para[0]);
    close(fds[1]);
    return pen_ster[nr] >= 0 ? 0 : -1;
}

/* A new client of stick nr's czytnik, started when it does not run: application `apl` with file `plik` (0: Pliki, or
 * we ourselves with apl 0). The client's end of the channel, or -1. */
static int klient(int nr, int apl, uint32_t plik)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_PEN_KLIENT, plik, apl, 0, 0, 0, 0);
    int para[2];
    if (pen[nr].dysk.nazwa[0] == '\0' || pen[nr].wysuniety || (plik != 0 && czytnik(nr)->pid <= 0) || uruchom_czytnik(nr) != 0 ||
        k1_kanal_utworz_obie(para) != 0)
        return -1;
    if (k1_kanal_wyslij(pen_ster[nr], &k, sizeof k, para[0]) != 0) {
        close(para[1]);
        para[1] = -1;
    } else {
        pen[nr].klientow++;
    }
    close(para[0]);
    return para[1];
}

int pendrive_kanal(int nr)
{
    if (pen_tresc[nr] < 0)
        pen_tresc[nr] = klient(nr, 0, 0);
    return pen_tresc[nr];
}

/* A channel of its own to an application or to Pliki, with message `k`. */
static void daj_klientowi(int kanal, struct k1_komunikat k, int fd)
{
    if (kanal < 0 || k1_kanal_wyslij(kanal, &k, sizeof k, fd) != 0)
        k1_log(TAG, "pendrive: przekazanie kanału nieudane");
    close(fd);
}

/* PENDRIVE_OTWORZ: Pliki want to read stick nr. */
static void otworz(int nr)
{
    int fd;
    if (czytnik(nr)->pid > 0 && pen_ster[nr] < 0) {
        pen[nr].czeka = 1; /* pendrive_koniec */
        return;
    }
    fd = klient(nr, K1_APL_PLIKI, 0);
    if (fd >= 0) {
        daj_klientowi(pen_kanal, k1_komunikat_nowy(K1_KOM_PENDRIVE_KANAL, (uint32_t)nr, 0, 0, 0, 0, 0), fd);
        return;
    }
    pliki_wyslij(k1_komunikat_nowy(K1_KOM_PENDRIVE, (uint32_t)nr, 0, 0, 0, 0, 0), -1);
    pen[nr].wyslany = 0; /* tried again after the next event or in a few seconds (pendrive_sprawdz) */
}

/* PENDRIVE_PLIK: the user opened file k->obiekt of stick k->a in Pliki — in an application of K1 (started, told the file and
 * given a channel to the czytnik) or in a program of a zone. */
static void otworz_plik(const struct k1_komunikat *k, int fd)
{
    static uint8_t b[K1_DOK_WPIS_BAJTY];
    struct k1_dok_wpis wpis;
    int apl = k->b, kanal;
    if (fd < 0 || k1_memfd_czytaj(fd, b, sizeof b) != 0 || k1_dok_wpis_czytaj(b, &wpis) != 0 || wpis.id != k->obiekt) {
        k1_log(TAG, "pendrive %d: odrzucono prośbę o plik (zły wpis)", k->a);
        return;
    }
    if (apl == 0) {
        strefa_do_z_pendrive(k->c, k->a, k->d, &wpis);
        return;
    }
    if (apl == K1_APL_PLIKI || (kanal = klient(k->a, apl, k->obiekt)) < 0) {
        k1_log(TAG, "pendrive %d: pliku nie da się otworzyć w aplikacji %d", k->a, apl);
        return;
    }
    uruchom_aplikacje(apl);
    daj_klientowi(plik_kanal[apl], k1_komunikat_nowy(K1_KOM_PLIK_PENDRIVE, k->obiekt, k->a, 0, 0, 0, 0), kanal);
    pokaz_aplikacje(apl);
    k1_log(TAG, "pendrive %d: aplikacja %d otwiera plik bez importu", k->a, apl);
}

/* PENDRIVE_PISZ: Pliki are to write on stick nr. fd 3 = its channel to them, fd 4 = the stick, for writing — and for nobody
 * else: O_EXCL keeps it apart from the instalator saving a report on the same stick (inst_zadania.c). */
static void pisz(int nr)
{
    struct usluga *u = usluga_profilu(K1_PROFIL_PISARZ);
    int fds[2] = { -1, -1 }, para[2] = { -1, -1 }, jest = 0;
    if (u->pid > 0) {
        pisac_po = nr; /* pisarz_koniec: Pliki let the previous one go a moment ago */
        return;
    }
    if (pen[nr].dysk.nazwa[0] != '\0' && !pen[nr].wysuniety && k1_kanal_utworz_obie(para) == 0) {
        fds[0] = para[0];
        if ((fds[1] = otworz_urzadzenie(pen[nr].dysk.nazwa, O_RDWR | O_EXCL)) < 0)
            k1_log(TAG, "pendrive %d: nie można otworzyć do zapisu: %s", nr, strerror(errno));
        else
            jest = uruchom(u, &profile[K1_PROFIL_PISARZ], fds, 2) > 0;
    }
    if (jest) {
        pisany = nr;
        k1_log(TAG, "pendrive %d: pisarz dla %s (zapis), pid %d, uid %d", nr, pen[nr].dysk.nazwa, (int)u->pid,
               (int)profile[K1_PROFIL_PISARZ].uid);
    }
    pliki_wyslij(k1_komunikat_nowy(K1_KOM_PENDRIVE_PISARZ, (uint32_t)nr, jest, 0, 0, 0, 0), jest ? para[1] : -1);
    zamknij(&fds[1]);
    zamknij(&para[0]);
    zamknij(&para[1]);
}

/* PENDRIVE_WYSUN: nothing reads or writes stick nr any more, and it is not shown. What was written is on it already
 * (pisarz: every operation ends with fdatasync). */
static void wysun(int nr)
{
    if (pen[nr].dysk.nazwa[0] == '\0' || pen[nr].wysuniety) {
        k1_log(TAG, "pendrive %d: odrzucono „Wysuń”", nr);
        return;
    }
    if (pisany == nr) {
        wysunac_po = nr; /* never under a pisarz: pisarz_koniec */
        return;
    }
    pen[nr].wysuniety = 1;
    zatrzymaj(nr);
    pokaz(nr);
    k1_log(TAG, "pendrive %d: wysunięty — można go wyjąć", nr);
}

/* pisarz ended (zakonczona): what Pliki asked for meanwhile. */
void pisarz_koniec(void)
{
    int w = wysunac_po, p = pisac_po;
    pisany = wysunac_po = pisac_po = 0;
    if (w != 0 && pen[w].dysk.nazwa[0] != '\0')
        wysun(w);
    if (p != 0)
        pisz(p); /* a stick that went away meanwhile: the answer is no */
}

/* The czytnik of stick nr ended (zakonczona): Pliki that waited for its end get the next one. */
void pendrive_koniec(int nr)
{
    zamknij(&pen_ster[nr]);
    zamknij(&pen_tresc[nr]);
    strefa_do_bez_pendrive(nr);
    if (pen[nr].czeka && pen_kanal >= 0 && pen[nr].dysk.nazwa[0] != '\0') {
        pen[nr].czeka = 0;
        otworz(nr);
    }
    pen[nr].czeka = 0;
}

/* PEN_KLIENCI from the czytniki: one nobody reads through any more is stopped. */
void obsluz_czytniki(void)
{
    for (int nr = 1; nr <= K1_PENDRIVE_MAKS; nr++) {
        for (int i = 0; i < 8 && pen_ster[nr] >= 0; i++) {
            struct k1_komunikat k;
            enum k1_odbior_wynik w = k1_odbierz_komunikat(pen_ster[nr], K1_UID_CZYTNIK, K1_KIER_DO_NADZORCY, &k, NULL);
            if (w == K1_ODB_PUSTO)
                break;
            if (w == K1_ODB_KONIEC) {
                zamknij(&pen_ster[nr]); /* the process ends: zakonczona */
            } else if (w == K1_ODB_JEST && k.typ == K1_KOM_PEN_KLIENCI) {
                if (k.a == 0 && k.b == pen[nr].klientow) {
                    k1_log(TAG, "pendrive %d: nikt go nie czyta — zatrzymuję czytnik", nr);
                    zatrzymaj(nr);
                }
            }
        }
    }
}

void obsluz_pendrive(void)
{
    for (int i = 0; i < 8 && pen_kanal >= 0; i++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(pen_kanal, K1_UID_PLIKI, K1_KIER_DO_NADZORCY, &k, &fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(pen_kanal);
            pen_kanal = -1;
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_DEKODER)
            dekoder_otworz(K1_APL_PLIKI);
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_PENDRIVE_OTWORZ)
            otworz((int)k.obiekt);
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_PENDRIVE_PLIK)
            otworz_plik(&k, fd);
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_PENDRIVE_PISZ)
            pisz((int)k.obiekt);
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_PENDRIVE_WYSUN)
            wysun((int)k.obiekt);
        else
            k1_log(TAG, "pendrive: odrzucono prośbę od Plików");
        if (fd >= 0)
            close(fd);
    }
}
