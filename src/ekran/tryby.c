/* K1 ekran — which of the card's modes ekran uses (tryby.h). */
#include "tryby.h"

static int nadaje_sie(const struct tryby_karty *k, int i, int szer, int wys)
{
    const struct drm_mode_modeinfo *t = &k->t[i];
    return !k->odrzucony[i] && t->hdisplay == szer && t->vdisplay == wys &&
           !(t->flags & (DRM_MODE_FLAG_INTERLACE | DRM_MODE_FLAG_DBLSCAN));
}

/* The slowest rate worth giving for the size (0: any). */
static uint32_t prog(const struct tryby_karty *k, int szer, int wys)
{
    for (int i = 0; i < k->n; i++)
        if (nadaje_sie(k, i, szer, wys) && k->t[i].vrefresh >= TRYBY_HZ_SPOKOJNE)
            return TRYBY_HZ_SPOKOJNE;
    return 0;
}

int tryby_odswiezania(const struct tryby_karty *k, int szer, int wys, int32_t hz[K1_ODSW_MAKS])
{
    uint32_t od = prog(k, szer, wys), ponizej = K1_HZ_MAKS + 1;
    int n = 0;
    while (n < K1_ODSW_MAKS) { /* the largest rate below the last one taken */
        uint32_t naj = 0;
        for (int i = 0; i < k->n; i++) {
            uint32_t v = k->t[i].vrefresh;
            if (nadaje_sie(k, i, szer, wys) && v >= od && v < ponizej && v > naj)
                naj = v;
        }
        if (naj < K1_ODSW_MIN)
            break;
        hz[n++] = (int32_t)naj;
        ponizej = naj;
    }
    return n;
}

/* An old television may have its size only interlaced: better than no picture at all. */
static int jakikolwiek(const struct tryby_karty *k, int szer, int wys)
{
    for (int i = 0; i < k->n; i++)
        if (!k->odrzucony[i] && k->t[i].hdisplay == szer && k->t[i].vdisplay == wys)
            return i;
    return -1;
}

int tryby_wybierz(const struct tryby_karty *k, int szer, int wys, int32_t hz)
{
    uint32_t od = prog(k, szer, wys), chciane = hz <= 0 ? UINT32_MAX : (uint32_t)hz;
    int wybrany = -1;
    for (int i = 0; i < k->n; i++) {
        uint32_t v = k->t[i].vrefresh, w;
        int lepszy;
        if (!nadaje_sie(k, i, szer, wys) || v < od)
            continue;
        if (wybrany < 0) {
            wybrany = i;
            continue;
        }
        w = k->t[wybrany].vrefresh;
        if (v == w)
            lepszy = (k->t[i].type & DRM_MODE_TYPE_PREFERRED) != 0 && !(k->t[wybrany].type & DRM_MODE_TYPE_PREFERRED);
        else if (w > chciane) /* too fast: anything slower is nearer */
            lepszy = v < w;
        else
            lepszy = v > w && v <= chciane;
        if (lepszy)
            wybrany = i;
    }
    return wybrany >= 0 ? wybrany : jakikolwiek(k, szer, wys);
}
