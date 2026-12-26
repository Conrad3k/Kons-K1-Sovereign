/* K1 ekran — the frames the zones need not draw (0.25.12, ADR 0096; ekran.h). A frame costs the most in the zone and
 * on the card, not here, so ekran tells the zone not to draw it at all:
 *  - a zone's window whose whole picture lies under one opaque window (a maximized one, a full screen) for ZASLONA_S:
 *    WIDOCZNOSC 2 — its compositor holds its frames exactly as for a minimized window, and draws again at once when
 *    any part of it may be seen (WIDOCZNOSC 1);
 *  - the plan of power (KLATKI_STREF from nadzorca): the zones' displays refresh at most so many times a second. It
 *    goes out as WITAJ again, its `e` lower: the VMM gives the guest an EDID with that refresh. K1's own screen, the
 *    pointer and the windows of K1 stay at the full refresh. */
#include "ekran.h"
#include "k1_log.h"

#define ZASLONA_S 1.0 /* covered for so long before the zone hears it: Alt+Tab and a moved window change nothing */
#define ROGI 16       /* interface px at the top and the bottom of a K1 window that its round corners may show through */

static int32_t limit; /* frames a second, 0: as the screen */

int klatki_stref_lita(int i, struct prost *o)
{
    const struct pow *p = &s.p[i];
    const struct bufor_strefy *b = strefa_bufor(i);
    int32_t rogi = na_ekran(ROGI);
    if (!widac(p) || p->rodzaj != K1_POW_OKNO || animacja_wchodzi(i)) /* 0.30.0: seen through while it comes in */
        return 0;
    *o = (struct prost){ p->x, p->y, p->w, p->h };
    if (okno_strefy(p)) /* the picture is opaque; a buffer smaller than the window (a new size coming) does not fill it */
        return b == NULL || (b->w >= p->w && b->h >= p->h);
    o->y += rogi, o->h -= 2 * rogi;
    return o->h > 0;
}

/* The picture of zone window idx[k] lies under one opaque window above it (idx: bottom to top, n of them). */
static int zaslonieta(const int *idx, int n, int k)
{
    const struct pow *p = &s.p[idx[k]];
    struct prost r = { p->x, p->y, p->w, p->h }, ekran = { 0, 0, s.W, s.H }, o;
    if (!przetnij(&r, &ekran) || kurtyna_zaslania())
        return 1; /* nothing of it is on the screen; 0.29.0: the session is locked */
    for (int j = k + 1; j < n; j++)
        if (klatki_stref_lita(idx[j], &o) && prost_w(&r, &o))
            return 1;
    return 0;
}

int klatki_stref_czas_ms(void)
{
    int idx[MAKS_POW], n = kolejnosc(idx), najmniej = -1;
    double teraz = k1_teraz();
    for (int k = 0; k < n; k++) {
        struct pow *p = &s.p[idx[k]];
        double zostalo;
        if (!okno_strefy(p))
            continue;
        if (!zaslonieta(idx, n, k)) {
            if (p->zaslonieta)
                wyslij(p->kl, k1_komunikat_nowy(K1_KOM_WIDOCZNOSC, p->id, K1_WIDOCZNE, 0, 0, 0, 0));
            p->zaslonieta = 0, p->zaslona_t = 0;
            continue;
        }
        if (p->zaslonieta)
            continue;
        if (p->zaslona_t <= 0)
            p->zaslona_t = teraz;
        zostalo = p->zaslona_t + ZASLONA_S - teraz;
        if (zostalo > 0) {
            int ms = (int)(zostalo * 1000.0) + 1;
            najmniej = najmniej < 0 || ms < najmniej ? ms : najmniej;
            continue;
        }
        p->zaslonieta = 1;
        wyslij(p->kl, k1_komunikat_nowy(K1_KOM_WIDOCZNOSC, p->id, K1_ZASLONIETE, 0, 0, 0, 0));
    }
    return najmniej;
}

int32_t klatki_stref_hz(int32_t hz)
{
    return limit > 0 && (hz == 0 || hz > limit) ? limit : hz;
}

void klatki_stref_limit(int32_t na_s)
{
    if (na_s == limit)
        return;
    limit = na_s;
    if (na_s > 0)
        k1_log(TAG, "okna stref: najwyżej %d klatek na sekundę (plan zasilania)", (int)na_s);
    else
        k1_log(TAG, "okna stref: tyle klatek, ile ekran");
    for (int i = 0; i < MAKS_KLIENTOW; i++)
        if (s.kl[i].fd >= 0 && s.kl[i].rola == K1_ROLA_STREFA)
            witaj(i);
}
