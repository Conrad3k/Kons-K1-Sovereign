/* K1 — the graphics broker: what the families of cards share (k1_posrednik.h). Pure: no card, no state but the buffers'
 * table — test_posrednik, and through the families' checks fuzz_posrednik_* run it on the host (ASan/UBSan). */
#include "k1_posrednik.h"

#include <string.h>

_Static_assert(sizeof(struct k1_posr_naglowek) == 16, "vdrm_ccmd_req");

uint32_t k1_posr_u32(const uint8_t *p, size_t o)
{
    uint32_t v;
    memcpy(&v, p + o, sizeof v);
    return v;
}

uint64_t k1_posr_u64(const uint8_t *p, size_t o)
{
    uint64_t v;
    memcpy(&v, p + o, sizeof v);
    return v;
}

int k1_posr_res_dobry(uint32_t r)
{
    return r >= 1 && r < K1_POSR_ZASOBY_MAKS;
}

int k1_posr_sprawdz(const struct k1_posr_wiersz *w, uint32_t ile, k1_posr_pola *pola, const uint8_t *p, size_t n,
                    uint32_t odp_miejsce, struct k1_posr_prosba_ok *ok)
{
    struct k1_posr_naglowek h;
    int r;
    memset(ok, 0, sizeof *ok);
    if (n < sizeof h)
        return K1_POSR_BLAD_FORMAT;
    memcpy(&h, p, sizeof h);
    if (h.len < sizeof h || h.len > n || h.len % 4 != 0 || h.rsp_off % 4 != 0)
        return K1_POSR_BLAD_FORMAT;
    if (h.cmd < 1 || h.cmd > ile)
        return K1_POSR_BLAD_PROSBA;
    if (w[h.cmd].zmienna ? h.len < w[h.cmd].stala : h.len != w[h.cmd].stala)
        return K1_POSR_BLAD_FORMAT;
    *ok = (struct k1_posr_prosba_ok){ h.cmd, h.len, h.seqno, h.rsp_off, w[h.cmd].odp, 0, 0 };
    r = pola(h.cmd, p, h.len, ok);
    if (r != 0)
        return r;
    if (ok->odp != 0 && (h.rsp_off > odp_miejsce || ok->odp > odp_miejsce - h.rsp_off))
        return K1_POSR_BLAD_FORMAT; /* the reply would not fit (virglrenderer: drm_context_rsp) */
    return 0;
}

/* --- The buffers' table ------------------------------------------------------------------------------------------- */
static int czekajacy(const struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob)
{
    for (uint32_t i = 0; i < K1_POSR_CZEKAJACE_MAKS; i++)
        if (t->czekajace[i].uchwyt != 0 && t->czekajace[i].gosc == gosc && t->czekajace[i].blob == blob)
            return (int)i;
    return -1;
}

static int gosc_dobry(uint32_t g)
{
    return g >= 1 && g <= K1_POSR_GOSCIE;
}

static uint64_t granica(const struct k1_posr_obiekty *t)
{
    return t->limit != 0 ? t->limit : K1_POSR_PAMIEC;
}

int k1_posr_ob_moze(const struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob, uint64_t rozmiar)
{
    uint32_t wolne = 0;
    if (!gosc_dobry(gosc) || blob == 0 || czekajacy(t, gosc, blob) >= 0)
        return K1_POSR_BLAD_ZASOB;
    for (uint32_t i = 0; i < K1_POSR_CZEKAJACE_MAKS; i++)
        wolne += t->czekajace[i].uchwyt == 0;
    if (wolne == 0)
        return K1_POSR_BLAD_LIMIT;
    if (rozmiar > granica(t) || t->pamiec > granica(t) - rozmiar)
        return K1_POSR_BLAD_PAMIEC;
    return 0;
}

uint64_t k1_posr_pamiec(uint64_t ram)
{
    uint64_t g = ram / 4 >> 20 << 20;
    return g < K1_POSR_PAMIEC ? K1_POSR_PAMIEC : g > K1_POSR_PAMIEC_MAKS ? K1_POSR_PAMIEC_MAKS : g;
}

int k1_posr_ob_dodaj_w(struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob, uint32_t uchwyt, uint64_t rozmiar,
                       uint8_t mapa, uint8_t gdzie)
{
    int r = k1_posr_ob_moze(t, gosc, blob, rozmiar);
    if (r != 0 || uchwyt == 0 || gdzie > K1_POSR_GOSCIE)
        return r != 0 ? r : K1_POSR_BLAD_KARTA;
    for (uint32_t i = 0; i < K1_POSR_CZEKAJACE_MAKS; i++)
        if (t->czekajace[i].uchwyt == 0) {
            t->czekajace[i] = (struct k1_posr_obiekt){ rozmiar, uchwyt, blob, mapa, (uint8_t)gosc, gdzie };
            t->pamiec += rozmiar;
            return 0;
        }
    return K1_POSR_BLAD_LIMIT;
}

int k1_posr_ob_dodaj(struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob, uint32_t uchwyt, uint64_t rozmiar,
                     uint8_t mapa)
{
    return k1_posr_ob_dodaj_w(t, gosc, blob, uchwyt, rozmiar, mapa, 0);
}

int k1_posr_ob_przypnij(struct k1_posr_obiekty *t, uint32_t gosc, uint32_t blob, uint32_t res, uint64_t rozmiar)
{
    int i = blob == 0 || !gosc_dobry(gosc) ? -1 : czekajacy(t, gosc, blob);
    if (i < 0 || !k1_posr_res_dobry(res) || t->zasoby[res].uchwyt != 0 || t->czekajace[i].rozmiar != rozmiar)
        return K1_POSR_BLAD_ZASOB;
    t->zasoby[res] = t->czekajace[i];
    memset(&t->czekajace[i], 0, sizeof t->czekajace[i]);
    return 0;
}

struct k1_posr_obiekt *k1_posr_ob(struct k1_posr_obiekty *t, uint32_t res)
{
    return k1_posr_res_dobry(res) && t->zasoby[res].uchwyt != 0 ? &t->zasoby[res] : NULL;
}

uint32_t k1_posr_ob_usun(struct k1_posr_obiekty *t, uint32_t res)
{
    struct k1_posr_obiekt *o = k1_posr_ob(t, res);
    uint32_t u;
    if (o == NULL)
        return 0;
    u = o->uchwyt;
    t->pamiec -= o->rozmiar;
    memset(o, 0, sizeof *o);
    return u;
}

uint32_t k1_posr_ob_usun_czekajacy(struct k1_posr_obiekty *t, uint32_t gosc, uint8_t *gdzie)
{
    for (uint32_t i = 0; i < K1_POSR_CZEKAJACE_MAKS; i++)
        if (t->czekajace[i].uchwyt != 0 && t->czekajace[i].gosc == gosc) {
            uint32_t u = t->czekajace[i].uchwyt;
            if (gdzie != NULL)
                *gdzie = t->czekajace[i].gdzie;
            t->pamiec -= t->czekajace[i].rozmiar;
            memset(&t->czekajace[i], 0, sizeof t->czekajace[i]);
            return u;
        }
    return 0;
}
