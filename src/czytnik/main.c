/* K1 czytnik — reads one USB stick for Pliki (0.8.0 step 3, ADR 0031) and for the programs the user opened its files in
 * (0.30.0, ADR 0116): the file systems FAT, exFAT and NTFS in a sandbox, so that the kernel never parses a foreign file
 * system (RYZYKA R34) and a crafted stick reaches only this small process.
 *
 * Started by nadzorca when Pliki show a stick, one process per stick (up to K1_PENDRIVE_MAKS); nadzorca stops it when the
 * stick is pulled out or when it has no client left. fd 3 = the channel to nadzorca: it brings the clients (PEN_KLIENT with
 * their channels), fd 4 = the whole stick, opened read only by nadzorca. Clients: Pliki (the state with the stick's label, the list
 * of a folder, pieces of a file as skarbiec takes them — DOK_NOWY — for the import) and the applications (klienci.c). What
 * they get is in sealed memfd.
 * Trust boundary: everything on the stick is hostile (k1_wolumin.h and the readers behind it check it); a client is known
 * by nadzorca's word and by its UID. Sandbox: UID 106, no paths (Landlock), seccomp: base + pread64 (the stick) +
 * memfd_create; no window, no skarbiec, no other device, no writing.
 * Names and content never reach the log — only counts. Documentation: docs/komponenty/czytnik.md. */
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include "czytnik.h"
#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_uslugi.h"

static struct klient klienci[K1_PEN_KLIENTOW] = { [0 ... K1_PEN_KLIENTOW - 1] = { -1, 0, 0 } };
static uint8_t lista[K1_PEN_LISTA_MAKS];
static int stan;       /* of the stick: 0, or K1_PEN_BLAD_* */
static int32_t razem; /* clients nadzorca brought so far */

static void wyslij(int fd, struct k1_komunikat k, int przekaz)
{
    if (k1_kanal_wyslij(fd, &k, sizeof k, przekaz) != 0)
        k1_log(TAG, "wysłanie nieudane: %s", strerror(errno));
}

/* ---- Pliki: the whole stick ---- */

static void wynik(int fd, uint32_t id, int typ, int blad)
{
    wyslij(fd, k1_komunikat_nowy(K1_KOM_PEN_WYNIK, id, typ, blad, 0, 0, 0), -1);
}

/* What the stick is, once on a new channel of Pliki: its file system and its label. */
static void wyslij_stan(int fd)
{
    char nazwa[K1_DOK_NAZWA] = "";
    int m_fd = -1;
    if (stan == 0 && k1_wolumin_etykieta(&wol, nazwa) != 0)
        nazwa[0] = '\0'; /* a damaged label: the stick is still read */
    if (nazwa[0] != '\0' && (m_fd = k1_memfd_z_danymi("k1-pendrive-nazwa", nazwa, strlen(nazwa))) < 0)
        nazwa[0] = '\0';
    wyslij(fd, k1_komunikat_nowy(K1_KOM_PEN_STAN, 0, stan == 0 ? wol.rodzaj : 0, stan == 0 ? (int32_t)strlen(nazwa) : stan,
                                 0, 0, 0), m_fd);
    if (m_fd >= 0)
        close(m_fd);
}

/* The entries of folder `id` from its entry `od` on: at most K1_PEN_WPISOW, the rest in the next list Pliki ask for. */
static void spis(int fd, uint32_t id, uint32_t od)
{
    int n = 0, wiecej = 0, dl = spis_folderu(id, od, lista, &n, &wiecej), m_fd;
    if (dl < 0) {
        wynik(fd, id, K1_KOM_PEN_SPIS, dl);
        return;
    }
    if ((m_fd = k1_memfd_z_danymi("k1-pendrive", lista, (size_t)dl)) < 0) {
        wynik(fd, id, K1_KOM_PEN_SPIS, K1_PEN_BLAD_PAMIEC);
        return;
    }
    wyslij(fd, k1_komunikat_nowy(K1_KOM_PEN_LISTA, id, dl, n, wiecej, (int32_t)od, 0), m_fd);
    close(m_fd);
    if (!wiecej) /* once per folder, not per list (at most 2 lines a second) */
        k1_log(TAG, "folder: %u elementów (list: %u)", od + (unsigned)n, od / K1_PEN_WPISOW + 1);
}

/* Piece `kawalek` of file `id` (0.8.1 step 4): the name first in piece 0, then at most K1_DOK_KAWALEK bytes. The position
 * in the file's chain of clusters is kept for the next piece (Pliki ask for them in order). */
static void plik(int fd, uint32_t id, uint32_t kawalek)
{
    const struct znany *z = znany(id);
    uint64_t od = (uint64_t)kawalek * K1_DOK_KAWALEK;
    uint32_t ile;
    size_t nl;
    int m_fd;
    if (z == NULL || z->folder || od > z->plik.rozmiar) {
        wynik(fd, id, K1_KOM_PEN_CZYTAJ, K1_PEN_BLAD_BRAK);
        return;
    }
    if (z->plik.rozmiar > K1_DOK_MAKS_BAJTY) { /* skarbiec would not take it */
        wynik(fd, id, K1_KOM_PEN_CZYTAJ, K1_PEN_BLAD_DUZY);
        return;
    }
    nl = kawalek == 0 ? strlen(z->nazwa) : 0;
    ile = z->plik.rozmiar - od < K1_DOK_KAWALEK ? (uint32_t)(z->plik.rozmiar - od) : K1_DOK_KAWALEK;
    if ((m_fd = tresc_do_memfd(z, z->nazwa, nl, od, ile)) < 0) {
        wynik(fd, id, K1_KOM_PEN_CZYTAJ, m_fd);
        return;
    }
    wyslij(fd, k1_komunikat_nowy(K1_KOM_PEN_PLIK, id, (int32_t)nl, (int32_t)ile, (int32_t)kawalek,
                                 k1_kom_niskie(z->plik.rozmiar), k1_kom_wysokie(z->plik.rozmiar)), m_fd);
    close(m_fd);
    if (kawalek > 0 && od + ile >= z->plik.rozmiar) /* a file of pieces, once (thousands of small ones: Pliki count them) */
        k1_log(TAG, "plik przeczytany (%llu B, kawałków %u)", (unsigned long long)z->plik.rozmiar, kawalek + 1);
}

static void pliki_obsluz(int fd, const struct k1_komunikat *k)
{
    if (!wol_jest)
        wynik(fd, k->obiekt, k->typ, K1_PEN_BLAD_FORMAT);
    else if (k->typ == K1_KOM_PEN_SPIS)
        spis(fd, k->obiekt, (uint32_t)k->a);
    else if (k->typ == K1_KOM_PEN_CZYTAJ)
        plik(fd, k->obiekt, (uint32_t)k->a);
    else if (k->typ == K1_KOM_PEN_ZAPOMNIJ) /* K1 wrote there: what the applications hold may be gone (0.30.0) */
        for (int i = 0; i < K1_PEN_KLIENTOW; i++)
            if (klienci[i].fd >= 0 && klienci[i].plik != 0)
                sprawdz_znane(klienci[i].plik);
}

/* ---- the clients ---- */

static int ilu(void)
{
    int n = 0;
    for (int i = 0; i < K1_PEN_KLIENTOW; i++)
        n += klienci[i].fd >= 0;
    return n;
}

/* nadzorca stops us when nobody is left. */
static void klienci_do_nadzorcy(void)
{
    wyslij(FD_NADZORCA, k1_komunikat_nowy(K1_KOM_PEN_KLIENCI, 0, ilu(), razem, 0, 0, 0), -1);
}

static void zamknij(struct klient *kl)
{
    close(kl->fd);
    kl->fd = -1;
    klienci_do_nadzorcy();
}

/* A client nadzorca brought. A second channel of Pliki or of nadzorca takes the place of the first one. */
static void nowy(const struct k1_komunikat *k, int fd)
{
    struct klient *wolny = NULL;
    razem++;
    for (int i = 0; i < K1_PEN_KLIENTOW; i++) {
        struct klient *kl = &klienci[i];
        if (kl->fd >= 0 && k->obiekt == 0 && kl->apl == k->a) {
            close(kl->fd);
            kl->fd = -1;
        }
        if (kl->fd < 0 && wolny == NULL)
            wolny = kl;
    }
    if (wolny == NULL || (k->obiekt != 0 && znany(k->obiekt) == NULL)) {
        k1_log(TAG, "klient odrzucony (%s)", wolny == NULL ? "za dużo naraz" : "nie ma takiego pliku");
        close(fd); /* the application hears that its channel ended */
        klienci_do_nadzorcy();
        return;
    }
    *wolny = (struct klient){ fd, k->a, k->obiekt };
    if (k->a == K1_APL_PLIKI)
        wyslij_stan(fd);
    else
        k1_log(TAG, "klient: %s %d", k->a != 0 ? "aplikacja" : "nadzorca, dla strefy", k->a);
}

static void odbierz_klienta(struct klient *kl)
{
    int pliki = kl->apl == K1_APL_PLIKI;
    struct k1_komunikat k;
    int fd = -1;
    enum k1_odbior_wynik w = k1_odbierz_komunikat(kl->fd, kl->apl != 0 ? (uid_t)k1_apl_uid(kl->apl) : 0,
                                                  pliki ? K1_KIER_DO_CZYTNIKA : K1_KIER_DO_SKARBCA, &k, &fd);
    if (fd >= 0)
        close(fd); /* nothing is written here */
    if (w == K1_ODB_KONIEC)
        zamknij(kl);
    else if (w == K1_ODB_JEST && pliki)
        pliki_obsluz(kl->fd, &k);
    else if (w == K1_ODB_JEST)
        klient_obsluz(kl, &k);
}

int main(void)
{
    k1_klatka_w_usludze(TAG);
    stan = nosnik_otworz();
    for (;;) {
        struct pollfd p[1 + K1_PEN_KLIENTOW] = { { FD_NADZORCA, POLLIN, 0 } };
        for (int i = 0; i < K1_PEN_KLIENTOW; i++)
            p[1 + i] = (struct pollfd){ klienci[i].fd, POLLIN, 0 };
        if (poll(p, 1 + K1_PEN_KLIENTOW, -1) < 0) {
            if (errno != EINTR)
                k1_koniec(TAG, "poll: %s", strerror(errno));
            continue;
        }
        for (int i = 0; i < K1_PEN_KLIENTOW; i++)
            if (p[1 + i].revents != 0 && klienci[i].fd == p[1 + i].fd)
                odbierz_klienta(&klienci[i]);
        if (p[0].revents != 0) {
            struct k1_komunikat k;
            int fd = -1;
            enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_NADZORCA, 0, K1_KIER_OD_NADZORCY, &k, &fd);
            if (w == K1_ODB_KONIEC)
                return 0;
            if (w == K1_ODB_JEST && k.typ == K1_KOM_PEN_KLIENT)
                nowy(&k, fd);
            else if (fd >= 0)
                close(fd);
        }
    }
}
