/* K1 skarbiec — the Blob Vault service (ADR 0015).
 *
 * The only process with access to the K1-DANE data partition (fd 4, opened by nadzorca; absent →
 * objects are kept in memory until power off). Clients (ekran: settings, Notatki: the note,
 * nadzorca: battery history) get channels from nadzorca, which tells us on the control channel
 * (fd 3, sender UID 0 checked) who the owner of each channel is; a client sees only the objects of
 * its owner. Data travels as sealed memfd (k1_memfd). Nothing of the content reaches the log.
 *
 * Trust boundary: everything from the disk (magazyn.c checks it) and from clients (k1_komunikat,
 * UID of every packet). Sandbox: UID 103, seccomp (base + pread/pwrite/fdatasync on the partition,
 * getrandom, memfd_create, sysinfo), Landlock without any path, no other devices.
 * Since 0.8.0 also the user's files and folders (owner K1_WL_DOKUMENTY, ADR 0029: dokumenty.c, dok_kanal.c); since
 * 0.8.1 the room for files and K1-DANE to the end of its stick (miejsce.c, ADR 0033).
 * Modules: skarbiec.h. Documentation: docs/komponenty/skarbiec.md. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_teraz.h"
#include "k1_uslugi.h"
#include "monocypher.h"
#include "skarbiec.h"
#include "szyfr.h"
#include "zalegle.h"

_Static_assert(K1_MAG_HASLO == K1_SKARB_ZLE_HASLO, "K1_SKARB_ZLE_HASLO must match K1_MAG_HASLO");
_Static_assert(K1_MAG_USZKODZONY == K1_SKARB_USZKODZONY, "K1_SKARB_USZKODZONY must match K1_MAG_USZKODZONY");
_Static_assert(K1_MAG_PELNY == K1_SKARB_PELNY, "K1_SKARB_PELNY must match K1_MAG_PELNY");
_Static_assert(K1_MAG_IO == K1_SKARB_IO && K1_MAG_ARG == K1_SKARB_ARG, "K1_SKARB_IO/ARG must match K1_MAG_IO/ARG");

#define FD_STEROWANIE 3
#define FD_DYSK 4
#define MAKS_KLIENTOW K1_SKARB_NARAZ /* the desktop, its applications, the zones (disk + image channel each) */
#define GODZINA 3600.0
#define CISZA_KLUCZA_S 0.15 /* before sleep: nobody asked for this long… */
#define SPRZATANIE_S 3.0    /* …or somebody never stops: then their requests wait for the password */
#define PROSBY_NARAZ 16 /* requests of one client before the others get their turn */

struct klient {
    int fd, wlasciciel, uid;
    int obraz;          /* 0.14.0 step 1b: nadzorca's channel that writes this zone's image (SKARB_KLIENT e) */
    struct zalegle zal; /* replies its channel did not take yet (0.9.0 step 2) */
};

static struct klient kl[MAKS_KLIENTOW];
static uint8_t bufor[K1_SKARB_MAKS];
static struct {        /* pieces of a session's disk written or deleted and not committed yet: their replies wait for it */
    uint32_t obiekt[PROSBY_NARAZ];
    int32_t typ[PROSBY_NARAZ];
    int n;
} paczka;
static int na_usb; /* K1-DANE is on a USB stick (from nadzorca's SKARB_KLIENT) */
static double klucz_prosba; /* SKARB_KLUCZ: the key goes once nobody asked for CISZA_KLUCZA_S (0: not asked) */
static double ostatnia_prosba;
static struct klient *powieksza; /* the client (Ustawienia) waiting for K1-DANE to grow (0.8.1) */

/* Objects of applications: numbers 1..K1_OB_MAKS, kept under the name "o<number>". */
static void nazwa(int id, char out[K1_MAG_NAZWA])
{
    snprintf(out, K1_MAG_NAZWA, "o%d", id);
}

/* Tells nadzorca the state of the vault (it starts the login screen or the desktop accordingly). */
void zglos_stan(void)
{
    struct k1_komunikat m = k1_komunikat_nowy(K1_KOM_SKARB_STAN, 0, ob_tryb(), haslo_ustawione(), 0, 0, 0);
    if (k1_kanal_wyslij(FD_STEROWANIE, &m, sizeof m, -1) != 0)
        k1_log(TAG, "zgłoszenie stanu do nadzorcy: %s", strerror(errno));
}

void do_nadzorcy(struct k1_komunikat m)
{
    do_nadzorcy_z(m, -1);
}

void do_nadzorcy_z(struct k1_komunikat m, int fd)
{
    if (k1_kanal_wyslij(FD_STEROWANIE, &m, sizeof m, fd) != 0)
        k1_log(TAG, "komunikat do nadzorcy: %s", strerror(errno));
}

/* Every message to a client goes here (dok_kanal.c, dostep.c, miejsce.c too): when its channel is full, it waits in
 * the client's queue (zalegle.h) and goes later, in order — a reply is never lost (0.9.0 step 2, RYZYKA R64). */
void do_klienta(int fd, struct k1_komunikat m, int przekaz)
{
    for (int i = 0; i < MAKS_KLIENTOW; i++)
        if (kl[i].fd == fd && fd >= 0) {
            unsigned long przed = kl[i].zal.utracone;
            if (zal_wyslij(&kl[i].zal, fd, &m, przekaz) != 0 && kl[i].zal.utracone != przed)
                k1_log(TAG, "kolejka klienta pełna (właściciel %d): utracono odpowiedź, razem %lu", kl[i].wlasciciel,
                       kl[i].zal.utracone);
            return;
        }
    k1_kanal_wyslij(fd, &m, sizeof m, przekaz); /* not a client's channel (none such today): as before */
}

static void odpowiedz(struct klient *k, int id, int typ, int wynik)
{
    struct k1_komunikat m = k1_komunikat_nowy(K1_KOM_SKARB_WYNIK, (uint32_t)id, typ, wynik, ob_tryb(),
                                              haslo_ustawione() | (trwaly && na_usb ? 2 : 0), sekund_do_proby());
    do_klienta(k->fd, m, -1);
}

static void zamknij_klienta(struct klient *k)
{
    int ostatni = 1;
    for (int i = 0; i < MAKS_KLIENTOW; i++)
        if (&kl[i] != k && kl[i].fd >= 0 && kl[i].wlasciciel == k->wlasciciel)
            ostatni = 0;
    dostep_koniec_klienta(k->fd, k->wlasciciel, ostatni);
    dok_koniec_kanalu(k->fd);
    if (powieksza == k)
        powieksza = NULL;
    zal_wyczysc(&k->zal);
    close(k->fd);
    k->fd = -1;
}

/* Files changed: every client allowed to list them asks again. */
static void oglos_zmiane(void)
{
    struct k1_komunikat m = k1_komunikat_nowy(K1_KOM_DOK_ZMIANA, 0, 0, 0, 0, 0, 0);
    for (int i = 0; i < MAKS_KLIENTOW; i++)
        if (kl[i].fd >= 0 && dok_moze_listowac(kl[i].wlasciciel))
            do_klienta(kl[i].fd, m, -1); /* waits at most once (zalegle.h) */
}

/* nadzorca's answer to POWIEKSZ_DANE: the vault takes the grown partition, the client that asked is told. */
static void powiekszono(int wynik)
{
    int r = miejsce_powiekszono(wynik);
    if (r == K1_MAG_OK)
        oglos_zmiane(); /* Pliki ask for the list again: the room comes with it */
    if (powieksza != NULL) {
        odpowiedz(powieksza, 1, K1_KOM_SKARB_POWIEKSZ, r);
        miejsce_wyslij(powieksza->fd);
        powieksza = NULL;
    }
}

static void nowy_klient(const struct k1_komunikat *m, int fd)
{
    int i;
    for (i = 0; i < MAKS_KLIENTOW && kl[i].fd >= 0; i++)
        ;
    if (i == MAKS_KLIENTOW || fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
        close(fd);
        k1_log(TAG, "za dużo klientów");
        return;
    }
    kl[i].fd = fd;
    zal_poczatek(&kl[i].zal);
    kl[i].wlasciciel = m->a;
    kl[i].uid = m->b;
    kl[i].obraz = m->e == K1_SKARB_KL_OBRAZ;
    na_usb = m->c;      /* where the K1-DANE is (nadzorca knows; shown in Ustawienia) */
    miejsce_zapas(m->d); /* and how much more the stick has (0.8.1) */
    k1_log(TAG, "nowy klient: właściciel %d (uid %d)%s", m->a, m->b, kl[i].obraz ? ", zapis obrazu aplikacji" : "");
    dostep_nowy_klient(kl[i].fd, kl[i].wlasciciel);
}

/* A message of nadzorca without a descriptor, checked. */
void sterowanie_wykonaj(const struct k1_komunikat *m)
{
    if (klucz_odloz(m))
        return;
    if (m->typ == K1_KOM_SKARB_KLUCZ)
        klucz_prosba = k1_teraz(); /* the loop: once the channels are quiet */
    else if (m->typ == K1_KOM_POWIEKSZONO)
        powiekszono(m->a);
    else if (m->typ == K1_KOM_ZEGAR_PRZESUNIETY)
        dok_zegar_z_internetu((int64_t)k1_kom_u64(m->a, m->b));
    else if (m->typ == K1_KOM_SKARB_WYCZYSC) /* 0.10.0 step 5: "Wyczyść dane sesji" */
        strefy_wyczysc(m->a);
    else if (m->typ == K1_KOM_SKARB_ZWOLNIJ) /* 0.10.10 step 1: the Instalator installs anew on this disk */
        ob_zwolnij(FD_DYSK), do_nadzorcy(k1_komunikat_nowy(K1_KOM_SKARB_ZWOLNIONO, 0, 0, 0, 0, 0, 0));
}

static void obsluz_sterowanie(void)
{
    for (int n = 0; n < 16; n++) {
        struct k1_odebrane o;
        struct k1_komunikat m;
        enum k1_kanal_wynik w = k1_kanal_odbierz(FD_STEROWANIE, &o);
        if (w == K1_KANAL_PUSTO)
            return;
        if (w != K1_KANAL_KOMUNIKAT)
            k1_koniec(TAG, "nadzorca zamknął kanał sterujący");
        if (o.obciete || !o.ma_nadawce || o.uid != 0 ||
            k1_komunikat_sprawdz(o.dane, o.dlugosc, K1_KIER_STEROWANIE, &m) != 0 ||
            (m.typ != K1_KOM_SKARB_KLIENT && m.typ != K1_KOM_POWIEKSZONO &&
             m.typ != K1_KOM_SKARB_KLUCZ && m.typ != K1_KOM_ZEGAR_PRZESUNIETY && m.typ != K1_KOM_SKARB_WYCZYSC && m.typ != K1_KOM_SKARB_ZWOLNIJ) ||
            (o.fd >= 0) != k1_komunikat_z_deskryptorem(m.typ, K1_KIER_STEROWANIE)) {
            if (o.fd >= 0)
                close(o.fd);
            k1_log(TAG, "kanał sterujący: odrzucono komunikat (nadawca uid %d)", o.ma_nadawce ? (int)o.uid : -1);
            continue;
        }
        if (m.typ == K1_KOM_SKARB_KLIENT)
            nowy_klient(&m, o.fd);
        else
            sterowanie_wykonaj(&m);
    }
}

static void czytaj_obiekt(struct klient *k, uint32_t id)
{
    char n[K1_MAG_NAZWA];
    uint32_t dl;
    int r, fd;
    struct k1_komunikat d;
    nazwa((int)id, n);
    r = ob_czytaj(k->wlasciciel, n, bufor, sizeof bufor, &dl);
    if (r != K1_MAG_OK) {
        odpowiedz(k, (int)id, K1_KOM_SKARB_CZYTAJ, r);
        return;
    }
    fd = k1_memfd_z_danymi("k1-obiekt", bufor, dl);
    if (fd < 0) {
        odpowiedz(k, (int)id, K1_KOM_SKARB_CZYTAJ, K1_MAG_PAMIEC);
        return;
    }
    d = k1_komunikat_nowy(K1_KOM_SKARB_DANE, id, (int32_t)dl, 0, 0, 0, 0);
    do_klienta(k->fd, d, fd);
    close(fd);
}

/* 0.26.0 (ADR 0097 pkt 8): a piece of a session's disk — the VMM sends up to PROSBY_NARAZ of them at once
 * (src/strefa/dysk.c), one commit keeps them all; 0.27.0 (ADR 0099): so do the ones it deletes. */
static int do_paczki(const struct klient *k, const struct k1_komunikat *m)
{
    return (m->typ == K1_KOM_SKARB_ZAPISZ || m->typ == K1_KOM_SKARB_USUN) && !k->obraz && k1_profil_strefy(k->wlasciciel) && m->obiekt >= K1_OB_DYSK;
}

/* The pieces written so far are kept, and the client hears it (or that they are not). */
static void zatwierdz_paczke(struct klient *k)
{
    int r = ob_paczka_koniec(), n = paczka.n;
    paczka.n = 0;
    if (r != K1_MAG_OK)
        k1_log(TAG, "zapis %d kawałków dysku sesji (właściciel %d): %s", n, k->wlasciciel, k1_mag_opis(r));
    for (int i = 0; i < n; i++)
        odpowiedz(k, (int)paczka.obiekt[i], paczka.typ[i], r);
}

/* The result of a write or a delete: "done" only once it is committed (zatwierdz_paczke), everything else at once. */
static void wynik_zmiany(struct klient *k, const struct k1_komunikat *m, int r)
{
    if (r == K1_MAG_OK && do_paczki(k, m))
        paczka.typ[paczka.n] = m->typ, paczka.obiekt[paczka.n++] = m->obiekt;
    else
        odpowiedz(k, (int)m->obiekt, m->typ, r);
}

static void zapisz_obiekt(struct klient *k, const struct k1_komunikat *m, int fd)
{
    char n[K1_MAG_NAZWA];
    int r;
    if (k1_memfd_czytaj(fd, bufor, (size_t)m->a) != 0) {
        k1_log(TAG, "odrzucono zapis: deskryptor nie jest zapieczętowanym memfd o podanym rozmiarze");
        odpowiedz(k, (int)m->obiekt, m->typ, K1_MAG_ARG);
        return;
    }
    nazwa((int)m->obiekt, n);
    r = strefy_miejsce_na(m->obiekt, (uint32_t)m->a) ? ob_zapisz(k->wlasciciel, n, bufor, (uint32_t)m->a) : K1_MAG_PELNY;
    if (r != K1_MAG_OK)
        k1_log(TAG, "zapis obiektu %u (właściciel %d): %s", m->obiekt, k->wlasciciel, k1_mag_opis(r));
    else if (m->obiekt < K1_OB_DYSK) /* the pieces of a zone's disk and image: too many to log each */
        k1_log(TAG, "zapisano obiekt %u właściciela %d (%d B, %s)", m->obiekt, k->wlasciciel, (int)m->a,
               trwaly ? "na dysku" : "w pamięci");
    wynik_zmiany(k, m, r);
}

/* One checked message of a client (its attached descriptor, if any, is closed here). */
static void wykonaj(struct klient *k, const struct k1_komunikat *m, int fd)
{
    char n[K1_MAG_NAZWA];
    if (k->obraz && m->typ != K1_KOM_SKARB_CZYTAJ && m->typ != K1_KOM_SKARB_ZAPISZ && m->typ != K1_KOM_SKARB_USUN) {
        if (fd >= 0) /* 0.14.0 step 1b: the image channel names image objects and nothing else */
            close(fd);
        odpowiedz(k, (int)m->obiekt, m->typ, K1_MAG_ARG);
        return;
    }
    if (k1_kom_dok_prosba(m->typ)) {
        if (dok_obsluz(k->fd, k->wlasciciel, m, fd))
            oglos_zmiane();
        return;
    }
    if ((m->typ == K1_KOM_SKARB_CZYTAJ || m->typ == K1_KOM_SKARB_ZAPISZ || m->typ == K1_KOM_SKARB_USUN) &&
        !strefy_wolno(k->wlasciciel, m->obiekt, k->obraz, m->typ != K1_KOM_SKARB_CZYTAJ)) {
        /* a piece of a zone's disk: only a zone's VMM (0.10.0 step 5); of its image: written only by nadzorca (1b) */
        if (fd >= 0)
            close(fd);
        k1_log(TAG, "odrzucono: obiekt %u strefy — właściciel %d%s", m->obiekt, k->wlasciciel,
               k->obraz ? " (kanał obrazu)" : "");
        odpowiedz(k, (int)m->obiekt, m->typ, K1_MAG_ARG);
        return;
    }
    switch (m->typ) {
    case K1_KOM_SKARB_CZYTAJ:
        czytaj_obiekt(k, m->obiekt);
        break;
    case K1_KOM_SKARB_ZAPISZ:
        zapisz_obiekt(k, m, fd);
        break;
    case K1_KOM_SKARB_USUN:
        nazwa((int)m->obiekt, n);
        wynik_zmiany(k, m, ob_usun(k->wlasciciel, n));
        break;
    case K1_KOM_SKARB_ODBLOKUJ: /* only the login screen */
        odpowiedz(k, 1, m->typ, k->wlasciciel == K1_PROFIL_LOGOWANIE ? haslo_odblokuj(fd, (size_t)m->a) : K1_MAG_ARG);
        break;
    case K1_KOM_SKARB_HASLO: /* only gui's security screen (0.13.0 step 6, ADR 0061; until then Ustawienia) */
        odpowiedz(k, 1, m->typ, k->wlasciciel == K1_PROFIL_GUI ? haslo_zmien(fd, (size_t)m->a) : K1_MAG_ARG);
        break;
    case K1_KOM_SKARB_INFO:
        odpowiedz(k, 1, m->typ, K1_MAG_OK);
        miejsce_wyslij(k->fd);
        break;
    case K1_KOM_SKARB_PODZIAL: /* only Ustawienia (0.8.5 step 3): numbers, never a name */
        odpowiedz(k, 1, m->typ, miejsce_podzial(k->fd, k->wlasciciel));
        break;
    case K1_KOM_SKARB_POWIEKSZ: /* only Ustawienia: the user clicked "Użyj całego pendrive'a" (ADR 0033) */
        if (k->wlasciciel == K1_PROFIL_USTAWIENIA && powieksza == NULL && miejsce_powieksz() == K1_MAG_OK) {
            powieksza = k;
            break;
        }
        odpowiedz(k, 1, m->typ, K1_MAG_ARG);
        miejsce_wyslij(k->fd);
        break;
    default:
        break;
    }
    if (fd >= 0)
        close(fd);
}

/* The next request of a client; 0 when there is none (or its channel closed). */
static int jedna_prosba(struct klient *k)
{
    struct k1_odebrane o;
    struct k1_komunikat m;
    enum k1_kanal_wynik w = k1_kanal_odbierz(k->fd, &o);
    double t0 = k1_teraz();
    if (w == K1_KANAL_PUSTO)
        return 0;
    if (w != K1_KANAL_KOMUNIKAT) {
        zatwierdz_paczke(k);
        zamknij_klienta(k);
        return 0;
    }
    if (o.obciete || !o.ma_nadawce || (int)o.uid != k->uid ||
        k1_komunikat_sprawdz(o.dane, o.dlugosc, K1_KIER_DO_SKARBCA, &m) != 0 ||
        (o.fd >= 0) != k1_komunikat_ma_deskryptor(&m, K1_KIER_DO_SKARBCA)) {
        if (o.fd >= 0)
            close(o.fd);
        k1_log(TAG, "odrzucono komunikat od klienta (właściciel %d, nadawca uid %d)", k->wlasciciel,
               o.ma_nadawce ? (int)o.uid : -1);
        return 1;
    }
    if (do_paczki(k, &m))
        ob_paczka();
    else
        zatwierdz_paczke(k);
    wykonaj(k, &m, o.fd);
    ostatnia_prosba = k1_teraz();
    przerwa_trwala(ostatnia_prosba - t0);
    return 1;
}

/* Up to PROSBY_NARAZ requests of a client — none while replies wait for it (it is busy: its requests wait in its
 * channel); the pieces of a session's disk among them are committed at the end. */
static void obsluz_klienta(struct klient *k)
{
    double t0;
    for (int n = 0; n < PROSBY_NARAZ && k->fd >= 0 && k->zal.n == 0 && jedna_prosba(k); n++)
        ;
    t0 = k1_teraz();
    zatwierdz_paczke(k);
    przerwa_trwala(k1_teraz() - t0);
}

/* While the key is gone only the password screen is served; the others' requests wait in their channels. */
static int obslugiwany(const struct klient *k)
{
    return !klucz_spi() || k->wlasciciel == K1_PROFIL_LOGOWANIE;
}

/* Before sleep: the seconds until the key may go (0: now), or -1 when nobody asked for it. */
static double klucz_za(void)
{
    double t = k1_teraz(), od = ostatnia_prosba > klucz_prosba ? ostatnia_prosba : klucz_prosba, z;
    if (klucz_prosba <= 0)
        return -1;
    z = od + CISZA_KLUCZA_S - t;
    return z <= 0 || t - klucz_prosba > SPRZATANIE_S ? 0 : z;
}

static void klucz_na_sen(void)
{
    klucz_prosba = 0;
    crypto_wipe(bufor, sizeof bufor);
    klucz_zabierz();
}

int main(void)
{
    struct pollfd pfd[1 + MAKS_KLIENTOW];
    double kosz_kontrola, cisza, klucz;
    int i, n;

    k1_klatka_w_usludze(TAG);
    if (fcntl(FD_STEROWANIE, F_SETFL, O_NONBLOCK) != 0)
        k1_koniec(TAG, "brak kanału sterującego (fd %d)", FD_STEROWANIE);
    for (i = 0; i < MAKS_KLIENTOW; i++)
        kl[i].fd = -1;
    ob_otworz_magazyn(FD_DYSK);
    if (!zablokowany)
        dok_po_otwarciu();
    k1_log(TAG, "gotowy (%s; szyfr: %s)",
           trwaly ? "dane na dysku" : zablokowany ? "zablokowany hasłem" : "dane tylko w pamięci", szyfr_nazwa());
    zglos_stan();
    kosz_kontrola = k1_teraz() + GODZINA;
    for (;;) {
        double t;
        pfd[0].fd = FD_STEROWANIE;
        pfd[0].events = POLLIN;
        for (i = 0; i < MAKS_KLIENTOW; i++) {
            pfd[1 + i].fd = obslugiwany(&kl[i]) || kl[i].zal.n > 0 ? kl[i].fd : -1;
            pfd[1 + i].events = kl[i].zal.n > 0 ? POLLOUT : POLLIN; /* replies wait: only when it takes them */
        }
        t = kosz_kontrola - k1_teraz();
        cisza = przerwa_czeka(); /* compaction and the types of older files wait for a quiet moment (przerwy.c) */
        if (cisza >= 0 && t > cisza)
            t = cisza;
        klucz = klucz_za();
        if (klucz >= 0 && t > klucz)
            t = klucz;
        n = poll(pfd, 1 + MAKS_KLIENTOW, t <= 0 ? 0 : (int)(t * 1000) + 1);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            k1_koniec(TAG, "poll: %s", strerror(errno));
        }
        if (cisza >= 0 && (n == 0 || cisza == 0) && przerwa_praca())
            oglos_zmiane(); /* files have more exact types now: Pliki and the desktop ask for the list again */
        if (pfd[0].revents)
            obsluz_sterowanie();
        for (i = 0; i < MAKS_KLIENTOW; i++)
            if (kl[i].fd >= 0 && pfd[1 + i].revents) {
                if (kl[i].zal.n > 0)
                    zal_oproznij(&kl[i].zal, kl[i].fd);
                if (obslugiwany(&kl[i]))
                    obsluz_klienta(&kl[i]); /* nothing while replies still wait; a closed channel ends here */
            }
        if (klucz_za() == 0)
            klucz_na_sen();
        epoka_sprawdz(); /* 0.13.0 step 2: the first write of this opening, for the TPM */
        if (k1_teraz() >= kosz_kontrola) { /* Kosz: older than 30 days goes for good */
            kosz_kontrola = k1_teraz() + (klucz_spi() ? 60 : GODZINA);
            if (!klucz_spi() && dok_co_godzine())
                oglos_zmiane();
        }
    }
}
