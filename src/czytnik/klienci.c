/* K1 czytnik — a file opened where it is, without an import (0.30.0, ADR 0116): the application the user opened it in (or
 * nadzorca, for a program in a zone) asks as it asks skarbiec — DOK_SPIS, DOK_CZYTAJ — and gets DOK_LISTA, DOK_TRESC; a file
 * on the stick is read only, so everything else is refused (DOK_WYNIK, K1_DOK_BLAD_PRAWA). An application sees the file it
 * was given and, when it goes through pictures or music, the others of that family in the same folder. Part of czytnik
 * (czytnik.h). */
#include <string.h>
#include <unistd.h>

#include "czytnik.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_uslugi.h"

#define KORZEN_JAKO 1 /* the main folder of a stick has no number of its own; an entry must be in a folder */

static void wyslij(const struct klient *kl, struct k1_komunikat k, int fd)
{
    if (k1_kanal_wyslij(kl->fd, &k, sizeof k, fd) != 0)
        k1_log(TAG, "wysłanie do aplikacji %d nieudane", kl->apl);
}

static void wynik(const struct klient *kl, const struct k1_komunikat *k, int r)
{
    wyslij(kl, k1_komunikat_nowy(K1_KOM_DOK_WYNIK, k->obiekt, k->typ, r, 0, 0, 0), -1);
}

/* 1 when the client may read file `z` (number `id`). */
static int widzi(const struct klient *kl, uint32_t id, const struct znany *z)
{
    const struct znany *dany = kl->plik != 0 ? znany(kl->plik) : NULL;
    int rodzina = dany != NULL ? k1_typ_rodzina(dany->typ) : 0;
    if (z == NULL || z->folder || z->plik.rozmiar > K1_DOK_MAKS_BAJTY)
        return 0;
    if (kl->apl == 0 || id == kl->plik)
        return 1;
    return dany != NULL && (rodzina == K1_RODZINA_OBRAZY || rodzina == K1_RODZINA_MUZYKA) &&
           z->folder_id == dany->folder_id && k1_typ_rodzina(z->typ) == rodzina;
}

struct lista_klienta {
    const struct klient *kl;
    int n;
};
static uint8_t lista[K1_DOK_LISTA_MAKS];

static void do_listy(void *ctx, uint32_t id, const struct znany *z)
{
    struct lista_klienta *l = ctx;
    struct k1_dok_wpis w = { .id = id, .rodzic = z->folder_id != 0 ? z->folder_id : KORZEN_JAKO, .rodzaj = K1_DOK_PLIK,
                             .typ = z->typ, .pochodzenie = K1_POCH_PENDRIVE, .tworca = K1_PROFIL_PLIKI,
                             .rozmiar = z->plik.rozmiar, .utworzono = z->czas, .zmieniono = z->czas };
    if (l->n == K1_DOK_MAKS || !widzi(l->kl, id, z))
        return;
    memcpy(w.nazwa, z->nazwa, sizeof w.nazwa);
    k1_dok_wpis_zapisz(&w, lista + K1_DOK_LISTA_NAGL + (size_t)l->n * K1_DOK_WPIS_BAJTY);
    l->n++;
}

static void wyslij_liste(const struct klient *kl, const struct k1_komunikat *k)
{
    const struct znany *dany = znany(kl->plik);
    struct lista_klienta l = { kl, 0 };
    size_t dl;
    int fd;
    if (dany == NULL) {
        wynik(kl, k, K1_DOK_BLAD_BRAK);
        return;
    }
    znane_folderu(dany->folder_id, do_listy, &l);
    k1_dok_lista_naglowek(l.n, 0, lista);
    dl = K1_DOK_LISTA_NAGL + (size_t)l.n * K1_DOK_WPIS_BAJTY;
    if ((fd = k1_memfd_z_danymi("k1-lista", lista, dl)) < 0) {
        wynik(kl, k, K1_SKARB_PELNY);
        return;
    }
    wyslij(kl, k1_komunikat_nowy(K1_KOM_DOK_LISTA, 0, (int32_t)dl, l.n, 0, 0, 0), fd);
    close(fd);
}

static void wyslij_tresc(const struct klient *kl, const struct k1_komunikat *k)
{
    const struct znany *z = znany(k->obiekt);
    uint64_t od = (uint64_t)k->b * K1_DOK_KAWALEK, zostalo;
    uint32_t ile;
    int fd;
    if (!widzi(kl, k->obiekt, z) || od > z->plik.rozmiar) {
        wynik(kl, k, K1_DOK_BLAD_BRAK);
        return;
    }
    zostalo = z->plik.rozmiar - od;
    ile = zostalo < (uint64_t)k->a ? (uint32_t)zostalo : (uint32_t)k->a;
    if ((fd = tresc_do_memfd(z, NULL, 0, od, ile)) < 0) {
        wynik(kl, k, K1_SKARB_IO);
        return;
    }
    wyslij(kl, k1_komunikat_nowy(K1_KOM_DOK_TRESC, k->obiekt, (int32_t)ile, k->b, k1_kom_niskie(z->plik.rozmiar),
                                 k1_kom_wysokie(z->plik.rozmiar), 0), fd);
    close(fd);
}

void klient_obsluz(const struct klient *kl, const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_DOK_CZYTAJ)
        wyslij_tresc(kl, k);
    else if (k->typ == K1_KOM_DOK_SPIS && kl->plik != 0)
        wyslij_liste(kl, k);
    else if (k1_kom_dok_prosba(k->typ))
        wynik(kl, k, K1_DOK_BLAD_PRAWA);
}
