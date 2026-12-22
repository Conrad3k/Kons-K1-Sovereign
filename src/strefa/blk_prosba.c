/* K1 strefa — one request of virtio-blk (blk_prosba.h). The header is read once into a local copy: the guest may change
 * its memory meanwhile. */
#include "blk_prosba.h"

#include <string.h>

#include <linux/virtio_blk.h>

struct naglowek {
    uint32_t typ, zarezerwowane;
    uint64_t sektor;
};
_Static_assert(sizeof(struct naglowek) == BLK_NAGLOWEK, "virtio-blk: nagłówek prośby");

/* `dl` bytes at `sektor` are whole sectors inside the disk. */
static int w_dysku(const struct blk_dysk *d, uint64_t sektor, uint64_t dl)
{
    return dl % BLK_SEKTOR == 0 && sektor <= d->sektory && dl / BLK_SEKTOR <= d->sektory - sektor;
}

static int odczyt(const struct blk_dysk *d, const struct vq_lancuch *l, uint64_t sektor, const char **powod)
{
    uint64_t dl = l->dl_zapis - 1;
    if (dl > BLK_ZADANIE_MAKS) {
        *powod = "virtio-blk: odczyt dłuższy niż limit";
        return BLK_KONIEC;
    }
    return w_dysku(d, sektor, dl) ? d->czytaj(d->ctx, l, sektor, dl, powod) : BLK_BLAD;
}

static int zapis(const struct blk_dysk *d, const struct vq_lancuch *l, uint64_t sektor, const char **powod)
{
    uint64_t dl = l->dl_odczyt - sizeof(struct naglowek);
    if (d->pisz == NULL) {
        *powod = "virtio-blk: zapis do obrazu tylko do odczytu";
        return BLK_KONIEC;
    }
    if (dl > BLK_ZADANIE_MAKS) {
        *powod = "virtio-blk: zapis dłuższy niż limit";
        return BLK_KONIEC;
    }
    return w_dysku(d, sektor, dl) ? d->pisz(d->ctx, l, sektor, dl) : BLK_BLAD;
}

int blk_prosba(const struct blk_dysk *d, const struct vq_lancuch *l, uint32_t *zapisane, const char **powod)
{
    struct naglowek h;
    uint8_t status = VIRTIO_BLK_S_OK;
    int w = 0;
    if (l->dl_odczyt < sizeof h || l->dl_zapis < 1 || vq_czytaj(l, 0, &h, sizeof h) != sizeof h) {
        *powod = "virtio-blk: prośba bez nagłówka albo bez miejsca na wynik";
        return -1;
    }
    *zapisane = 1;
    switch (h.typ) {
    case VIRTIO_BLK_T_IN:
        if ((w = odczyt(d, l, h.sektor, powod)) == 0)
            *zapisane = (uint32_t)l->dl_zapis;
        break;
    case VIRTIO_BLK_T_OUT:
        w = zapis(d, l, h.sektor, powod);
        break;
    case VIRTIO_BLK_T_FLUSH:
        w = d->oproznij != NULL ? d->oproznij(d->ctx) : 0;
        break;
    case VIRTIO_BLK_T_GET_ID: {
        char id[VIRTIO_BLK_ID_BYTES] = { 0 };
        uint64_t n = l->dl_zapis - 1 < sizeof id ? l->dl_zapis - 1 : sizeof id;
        memcpy(id, d->id, strnlen(d->id, sizeof id));
        *zapisane = (uint32_t)vq_zapisz(l, 0, id, n) + 1;
        break;
    }
    default:
        status = VIRTIO_BLK_S_UNSUPP;
        break;
    }
    if (w == BLK_KONIEC)
        return -1;
    if (w != 0)
        status = VIRTIO_BLK_S_IOERR;
    vq_zapisz(l, l->dl_zapis - 1, &status, 1); /* the status: always the last writable byte (audit V2) */
    return 0;
}
