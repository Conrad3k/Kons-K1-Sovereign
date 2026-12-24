/* K1 strefa — the split virtqueue (virtq.h). The guest may change its memory at any time (another processor of the
 * guest): every field is read once into a local copy and checked there, the available index with "acquire" order
 * before its entries, the used index with "release" order after its entry. Every guest address goes through gp_wsk
 * (since 0.10.1 the guest's memory may have two parts, below and above 4 GiB). */
#include "virtq.h"

#include <string.h>

#include <linux/virtio_ring.h>

#define DESC_ROZMIAR 16u

static uint16_t czytaj16(const uint8_t *p)
{
    uint16_t v;
    memcpy(&v, p, 2);
    return v;
}

const char *vq_sprawdz(const struct virtq *q, const struct gosc_pamiec *m)
{
    uint64_t n = q->rozmiar, maks = q->maks != 0 ? q->maks : VQ_MAKS;
    if (n == 0 || n > maks || (n & (n - 1)) != 0)
        return "rozmiar kolejki nie jest potęgą 2 w limicie urządzenia";
    if ((q->desc & 15) != 0 || (q->avail & 1) != 0 || (q->used & 3) != 0)
        return "części kolejki niewyrównane";
    if (gp_wsk(m, q->desc, n * DESC_ROZMIAR) == NULL || gp_wsk(m, q->avail, 6 + 2 * n) == NULL ||
        gp_wsk(m, q->used, 6 + 8 * n) == NULL)
        return "kolejka poza pamięcią gościa";
    return NULL;
}

/* One descriptor of the table at `tab`, read once: address, length, flags, next. */
struct desc {
    uint64_t adres;
    uint32_t dl;
    uint16_t flagi, nast;
};

static void opis(const uint8_t *tab, uint16_t i, struct desc *d)
{
    const uint8_t *p = tab + (uint64_t)i * DESC_ROZMIAR;
    memcpy(&d->adres, p, 8);
    memcpy(&d->dl, p + 8, 4);
    memcpy(&d->flagi, p + 12, 2);
    memcpy(&d->nast, p + 14, 2);
}

/* The head is an indirect descriptor (virtio 1.2, 2.7.5.3): the chain is in the table it points at — *tab, of *n
 * descriptors, from its first one. Linux makes the head alone (no NEXT, no WRITE). NULL, or why it is refused. */
static const char *tablica(const struct virtq *q, const struct gosc_pamiec *m, const struct desc *d, const uint8_t **tab,
                           uint32_t *n)
{
    if (!q->posrednie)
        return "deskryptor pośredni (nieuzgodniony)";
    if (d->flagi != VRING_DESC_F_INDIRECT || d->dl == 0 || d->dl % DESC_ROZMIAR != 0 || d->dl / DESC_ROZMIAR > VQ_MAKS)
        return "zła tablica pośrednia deskryptorów";
    *tab = gp_wsk(m, d->adres, d->dl);
    *n = d->dl / DESC_ROZMIAR;
    return *tab != NULL ? NULL : "tablica pośrednia poza pamięcią gościa";
}

/* The chain from head `i` into *l: NULL, or why it is refused. */
static const char *lancuch(const struct virtq *q, const struct gosc_pamiec *m, uint16_t i, struct vq_lancuch *l)
{
    const uint8_t *tab = gp_wsk(m, q->desc, (uint64_t)q->rozmiar * DESC_ROZMIAR);
    uint32_t n = q->rozmiar;
    int posrednia = 0;
    l->glowa = i;
    l->n = l->n_odczyt = 0;
    l->dl_odczyt = l->dl_zapis = 0;
    for (;;) {
        struct desc d;
        struct vq_kawalek *k;
        if (i >= n)
            return "numer deskryptora poza kolejką";
        if ((uint32_t)l->n >= n || l->n >= VQ_MAKS)
            return "pętla deskryptorów (łańcuch dłuższy niż limit)";
        opis(tab, i, &d);
        if ((d.flagi & VRING_DESC_F_INDIRECT) && l->n == 0 && !posrednia) {
            const char *zle = tablica(q, m, &d, &tab, &n);
            if (zle != NULL)
                return zle;
            posrednia = 1, i = 0;
            continue;
        }
        if (d.flagi & ~(uint16_t)(VRING_DESC_F_NEXT | VRING_DESC_F_WRITE))
            return "nieznane flagi deskryptora";
        k = &l->k[l->n];
        k->p = gp_wsk(m, d.adres, d.dl);
        if (k->p == NULL)
            return "deskryptor poza pamięcią gościa";
        k->dl = d.dl;
        k->zapis = (d.flagi & VRING_DESC_F_WRITE) != 0;
        if (k->zapis) {
            l->dl_zapis += d.dl;
        } else {
            if (l->n != l->n_odczyt)
                return "deskryptor do odczytu po deskryptorze do zapisu";
            l->n_odczyt++;
            l->dl_odczyt += d.dl;
        }
        l->n++;
        if (!(d.flagi & VRING_DESC_F_NEXT))
            return NULL;
        i = d.nast;
    }
}

/* The available index: ost_avail when nothing new waits — and then (EVENT_IDX) the driver is asked to notify about the
 * next chain: avail_event, a full barrier, one more look (the driver: its index, a full barrier, avail_event — one of the
 * two sees the other's write). While we have chains to take, avail_event stays behind and the driver does not notify. */
static uint16_t dostepne(const struct virtq *q, const struct gosc_pamiec *m, const uint8_t *avail)
{
    uint16_t idx = __atomic_load_n((const uint16_t *)(const void *)(avail + 2), __ATOMIC_ACQUIRE);
    uint8_t *used;
    if (idx != q->ost_avail || !q->zdarzenia || (used = gp_wsk(m, q->used, 6 + 8u * (uint64_t)q->rozmiar)) == NULL)
        return idx;
    __atomic_store_n((uint16_t *)(void *)(used + 4 + 8u * (uint64_t)q->rozmiar), q->ost_avail, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return __atomic_load_n((const uint16_t *)(const void *)(avail + 2), __ATOMIC_ACQUIRE);
}

int vq_wez(struct virtq *q, const struct gosc_pamiec *m, struct vq_lancuch *l, const char **powod)
{
    const uint8_t *avail;
    uint16_t idx, glowa;
    if (!q->gotowa || q->rozmiar == 0)
        return 0;
    avail = gp_wsk(m, q->avail, 6 + 2u * (uint64_t)q->rozmiar); /* checked when it became ready (vq_sprawdz) */
    if (avail == NULL)
        return 0;
    idx = dostepne(q, m, avail);
    if (idx == q->ost_avail)
        return 0;
    if ((uint16_t)(idx - q->ost_avail) > q->rozmiar) {
        *powod = "indeks dostępnych wpisów skoczył dalej niż rozmiar kolejki";
        return -1;
    }
    glowa = czytaj16(avail + 4 + 2u * (q->ost_avail % q->rozmiar));
    *powod = lancuch(q, m, glowa, l);
    if (*powod != NULL)
        return -1;
    q->ost_avail++;
    return 1;
}

int vq_czekaja(const struct virtq *q, const struct gosc_pamiec *m)
{
    const uint8_t *avail = q->gotowa && q->rozmiar != 0 ? gp_wsk(m, q->avail, 6 + 2u * (uint64_t)q->rozmiar) : NULL;
    return avail != NULL && dostepne(q, m, avail) != q->ost_avail;
}

int vq_przerwac(struct virtq *q, const struct gosc_pamiec *m)
{
    const uint8_t *avail = q->gotowa && q->rozmiar != 0 ? gp_wsk(m, q->avail, 6 + 2u * (uint64_t)q->rozmiar) : NULL;
    uint16_t stary = q->sygnal_idx, czeka;
    if (avail == NULL)
        return 0;
    /* the used index is seen by the driver before we read its wish; it does the opposite: says what it wants, a full
     * barrier, looks at the used index (Linux: virtqueue_enable_cb) — one of the two always sees the other's write */
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if (!q->zdarzenia)
        return !(__atomic_load_n((const uint16_t *)(const void *)avail, __ATOMIC_RELAXED) & VRING_AVAIL_F_NO_INTERRUPT);
    q->sygnal_idx = q->used_idx;
    czeka = __atomic_load_n((const uint16_t *)(const void *)(avail + 4 + 2u * (uint64_t)q->rozmiar), __ATOMIC_RELAXED);
    return vring_need_event(czeka, q->used_idx, stary);
}

int vq_zabrane(const struct virtq *q, const struct gosc_pamiec *m)
{
    const uint8_t *avail = q->gotowa && q->rozmiar != 0 ? gp_wsk(m, q->avail, 6 + 2u * (uint64_t)q->rozmiar) : NULL;
    if (avail == NULL || !q->zdarzenia)
        return 1;
    return __atomic_load_n((const uint16_t *)(const void *)(avail + 4 + 2u * (uint64_t)q->rozmiar), __ATOMIC_ACQUIRE) ==
           q->used_idx;
}

void vq_oddaj(struct virtq *q, const struct gosc_pamiec *m, uint16_t glowa, uint32_t zapisane)
{
    uint8_t *used, *wpis;
    uint32_t id = glowa;
    /* A request finished late (sound timer, skarbiec's answer) can find its queue stopped by the guest (QUEUE_READY 0,
     * then any size and address): the answer is dropped, never written by the old numbers. */
    if (!q->gotowa || q->rozmiar == 0)
        return;
    used = gp_wsk(m, q->used, 6 + 8u * (uint64_t)q->rozmiar); /* checked when it became ready */
    if (used == NULL)
        return;
    wpis = used + 4 + 8u * (q->used_idx % q->rozmiar);
    memcpy(wpis, &id, 4);
    memcpy(wpis + 4, &zapisane, 4);
    q->used_idx++;
    __atomic_store_n((uint16_t *)(void *)(used + 2), q->used_idx, __ATOMIC_RELEASE);
}

/* Copies between the chain's pieces of one kind (zapis 0/1) and a flat buffer, from byte `od` of that part. */
static uint64_t kopiuj(const struct vq_lancuch *l, int zapis, uint64_t od, uint8_t *bufor, uint64_t n)
{
    uint64_t zrobione = 0;
    int i;
    for (i = 0; i < l->n && zrobione < n; i++) {
        const struct vq_kawalek *k = &l->k[i];
        uint64_t ile;
        if (k->zapis != zapis)
            continue;
        if (od >= k->dl) {
            od -= k->dl;
            continue;
        }
        ile = k->dl - od;
        if (ile > n - zrobione)
            ile = n - zrobione;
        if (zapis)
            memcpy(k->p + od, bufor + zrobione, (size_t)ile);
        else
            memcpy(bufor + zrobione, k->p + od, (size_t)ile);
        zrobione += ile;
        od = 0;
    }
    return zrobione;
}

uint64_t vq_czytaj(const struct vq_lancuch *l, uint64_t od, void *dst, uint64_t n)
{
    return kopiuj(l, 0, od, dst, n);
}

uint64_t vq_zapisz(const struct vq_lancuch *l, uint64_t od, const void *src, uint64_t n)
{
    return kopiuj(l, 1, od, (uint8_t *)(uintptr_t)src, n);
}
