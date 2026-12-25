/* K1 przybornik — the source of the files a window shows: skarbiec or a USB stick (k1_zrodlo.h). */
#include "k1_zrodlo.h"

#include <fcntl.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_uslugi.h"

static uint8_t lista[K1_DOK_LISTA_MAKS];

int k1_zrodlo_start(struct k1_zrodlo *z, int fd_skarbca)
{
    z->skarbiec = z->pendrive = -1;
    z->apl->kanaly[z->kanal_skarbca].fd = z->apl->kanaly[z->kanal_pendrive].fd = -1;
    if (fcntl(fd_skarbca, F_GETFD) < 0)
        return -1;
    z->skarbiec = z->apl->kanaly[z->kanal_skarbca].fd = fd_skarbca;
    return 0;
}

void k1_zrodlo_wyslij(struct k1_zrodlo *z, int typ, uint32_t obiekt, int32_t a, int32_t b)
{
    struct k1_komunikat m = k1_komunikat_nowy((enum k1_komunikat_typ)typ, obiekt, a, b, 0, 0, 0);
    int fd = z->na_pendrivie && typ != K1_KOM_DOK_WYBIERZ ? z->pendrive : z->skarbiec;
    if (typ == K1_KOM_DOK_CZYTAJ)
        z->czytany = obiekt, z->czytany_kawalek = (uint32_t)b;
    if (fd >= 0)
        k1_kanal_wyslij(fd, &m, sizeof m, -1);
}

void k1_zrodlo_spis(struct k1_zrodlo *z)
{
    if (z->czeka) {
        z->znowu = 1;
        return;
    }
    z->czeka = 1;
    k1_zrodlo_wyslij(z, K1_KOM_DOK_SPIS, 0, 0, 0);
}

static void zamknij_pendrive(struct k1_zrodlo *z)
{
    if (z->pendrive >= 0)
        close(z->pendrive);
    z->pendrive = z->apl->kanaly[z->kanal_pendrive].fd = -1;
}

/* Another source. A piece asked of the old one will not come: the window hears that it was refused. */
static void przelacz(struct k1_zrodlo *z, int na_pendrivie)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DOK_WYNIK, z->czytany, K1_KOM_DOK_CZYTAJ, K1_DOK_BLAD_BRAK, 0, 0, 0);
    int przerwany = z->czytany != 0;
    z->na_pendrivie = na_pendrivie;
    z->czeka = z->znowu = 0;
    z->czytany = 0;
    z->zmiana(na_pendrivie);
    if (przerwany)
        z->jeden(&k, -1);
}

void k1_zrodlo_do_skarbca(struct k1_zrodlo *z)
{
    if (!z->na_pendrivie)
        return;
    zamknij_pendrive(z);
    przelacz(z, 0);
}

uint32_t k1_zrodlo_plik(struct k1_zrodlo *z, const struct k1_komunikat *k, int fd)
{
    if (k->typ == K1_KOM_PLIK_OTWORZ) {
        k1_log(z->apl->tag, "plik do otwarcia od nadzorcy");
        k1_zrodlo_do_skarbca(z);
        return k->obiekt;
    }
    if (k->typ != K1_KOM_PLIK_PENDRIVE || fd < 0 || fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
        if (fd >= 0)
            close(fd);
        return 0;
    }
    k1_log(z->apl->tag, "plik do otwarcia z pendrive'a");
    zamknij_pendrive(z);
    z->otwarc++;
    z->pendrive = z->apl->kanaly[z->kanal_pendrive].fd = fd;
    przelacz(z, 1);
    return k->obiekt;
}

int k1_zrodlo_lista(struct k1_zrodlo *z, const struct k1_komunikat *k, int fd, struct k1_dok_wpis *w, int maks)
{
    uint32_t kosz;
    int n;
    if (k1_memfd_czytaj(fd, lista, (size_t)k->a) != 0 || (n = k1_dok_lista_czytaj(lista, (size_t)k->a, w, maks, &kosz)) < 0) {
        k1_log(z->apl->tag, "odrzucono listę plików");
        return -1;
    }
    for (int i = 0; i < n && z->na_pendrivie; i++)
        w[i].generacja = UINT32_MAX - z->otwarc; /* never the picture of a file of skarbiec with the same number */
    return n;
}

/* One message of a source; 0 when there are no more. */
static int odbierz(struct k1_zrodlo *z, int pendrive)
{
    struct k1_komunikat k;
    int fd = -1, *kanal = pendrive ? &z->pendrive : &z->skarbiec, uzywany;
    enum k1_odbior_wynik w = k1_odbierz_komunikat(*kanal, pendrive ? K1_UID_CZYTNIK : K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
    if (w == K1_ODB_PUSTO)
        return 0;
    if (w == K1_ODB_KONIEC && pendrive) { /* pulled out: nothing of it can be read any more */
        k1_log(z->apl->tag, "pendrive odłączony");
        zamknij_pendrive(z);
        przelacz(z, 0);
        return 0;
    }
    if (w == K1_ODB_KONIEC) {
        k1_log(z->apl->tag, "skarbiec zamknął kanał");
        z->skarbiec = z->apl->kanaly[z->kanal_skarbca].fd = -1;
        return 0;
    }
    /* the file picker is skarbiec's in both cases */
    uzywany = w == K1_ODB_JEST && (pendrive == z->na_pendrivie || k.typ == K1_KOM_DOK_WYBRANY ||
                                   (k.typ == K1_KOM_DOK_WYNIK && k.a == K1_KOM_DOK_WYBIERZ));
    if (uzywany && k.typ == K1_KOM_DOK_WYBRANY && k.obiekt != 0)
        k1_zrodlo_do_skarbca(z); /* the file picked is there */
    if (uzywany && (k.typ == K1_KOM_DOK_TRESC || (k.typ == K1_KOM_DOK_WYNIK && k.a == K1_KOM_DOK_CZYTAJ))) {
        /* a piece asked for before the source changed there and back is not the one wanted now */
        uzywany = k.obiekt == z->czytany && (k.typ != K1_KOM_DOK_TRESC || (uint32_t)k.b == z->czytany_kawalek);
        z->czytany = uzywany ? 0 : z->czytany;
    }
    if (uzywany)
        z->jeden(&k, fd);
    if (uzywany && z->czeka && (k.typ == K1_KOM_DOK_LISTA || (k.typ == K1_KOM_DOK_WYNIK && k.a == K1_KOM_DOK_SPIS))) {
        z->czeka = 0;
        if (z->znowu) {
            z->znowu = 0;
            k1_zrodlo_spis(z);
        }
    }
    if (fd >= 0)
        close(fd);
    return 1;
}

void k1_zrodlo_odbierz(struct k1_zrodlo *z)
{
    for (int n = 0; n < 32 && z->skarbiec >= 0 && odbierz(z, 0); n++)
        ;
    for (int n = 0; n < 32 && z->pendrive >= 0 && odbierz(z, 1); n++)
        ;
    k1_apl_odswiez(z->apl);
}
