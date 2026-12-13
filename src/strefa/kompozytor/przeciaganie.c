/* K1 kompozytor — drag and drop inside the zone (0.21.5, #42): a drag the browser starts (wl_data_device.start_drag —
 * a tab moved along the tab bar, a link, a picture) is led here while the left button is held, as the protocol says:
 * the surface under the pointer gets an offer of the source's types (data_offer, enter, motion, leave), what the
 * target accepts and which action they agree on goes back to the source (target, action), and at the release — a drop
 * when the target took a type, else cancelled. The data never pass through us: the target's receive becomes the
 * source's send with the same descriptor. Only surfaces of the client that started it get offers (one application per
 * zone; nothing leaves it this way — files go out only through K1's agent, ADR 0052). The pointer is the drag's while
 * it lasts: wejscie.c sends it no pointer events. The drag icon is never drawn (like the cursor: ekran K1 draws its own
 * pointer); before 0.21.5 every such drag was cancelled at once, and the browser could not move its tabs. */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "kompozytor.h"

#define AKCJA_KOPIA 1u
#define AKCJA_PRZENIES 2u
#define AKCJA_PYTAJ 4u

static struct {
    int trwa;
    struct klient *k;
    struct obiekt *zrodlo;     /* wl_data_source (NULL: a drag inside the client without data) */
    struct obiekt *urz;        /* the wl_data_device that started it: the target's events go to it */
    struct powierzchnia *cel;  /* entered (NULL: over nothing of this client) */
    struct obiekt *oferta;     /* our wl_data_offer for `cel` (NULL: none, or a drag without data) */
    int przyjete;              /* the target accepted a type */
    uint32_t akcja;            /* the action agreed (0: none yet) */
    int upuszczone;            /* dropped: the offer lives until the target finishes */
} pz;

/* The pointer is the drag's (until the release; after a drop the offer still lives until the target finishes). */
int przeciaganie_trwa(void)
{
    return pz.trwa && !pz.upuszczone;
}

static void martwa(struct obiekt *o) /* our offer the target may still use: its requests do nothing now */
{
    if (o != NULL && o->dane != NULL)
        ((struct oferta *)o->dane)->przeciaganie = 2;
}

static uint32_t akcje_zrodla(void)
{
    const struct zrodlo *z = pz.zrodlo != NULL ? pz.zrodlo->dane : NULL;
    if (z == NULL || pz.zrodlo->wersja < 3)
        return AKCJA_KOPIA; /* version 1–2: copy only (wl_data_device_manager) */
    return z->akcje;
}

/* The target leaves: its offer is dead for it (it destroys the object; we only forget it). */
static void opusc(void)
{
    if (pz.cel != NULL && pz.urz != NULL)
        zdarzenie(pz.urz, 2, ""); /* wl_data_device.leave */
    martwa(pz.oferta);
    pz.cel = NULL, pz.oferta = NULL, pz.przyjete = 0, pz.akcja = 0;
    if (pz.zrodlo != NULL)
        zdarzenie(pz.zrodlo, 0, "u", 0u); /* wl_data_source.target(NULL): a null string is its length 0 */
}

/* A new offer of the source's types for the client (NULL: none made — the enter goes without one). */
static struct obiekt *nowa_oferta(void)
{
    const struct zrodlo *z = pz.zrodlo != NULL ? pz.zrodlo->dane : NULL;
    struct oferta *of;
    struct obiekt *o;
    if (z == NULL || (of = calloc(1, sizeof *of)) == NULL)
        return NULL;
    if ((o = obiekt_serwera(pz.k, IF_DATA_OFFER, pz.urz->wersja)) == NULL) {
        free(of);
        return NULL;
    }
    of->przeciaganie = 1;
    o->dane = of;
    zdarzenie(pz.urz, 0, "u", o->id); /* wl_data_device.data_offer */
    for (int i = 0; i < z->n_typow; i++)
        zdarzenie(o, 0, "s", z->typy[i]); /* wl_data_offer.offer */
    if (o->wersja >= 3)
        zdarzenie(o, 1, "u", akcje_zrodla()); /* source_actions */
    return o;
}

void przeciaganie_ruch(int32_t x, int32_t y)
{
    int32_t lx = 0, ly = 0;
    struct powierzchnia *p = scena_pod(x, y, &lx, &ly);
    if (!pz.trwa || pz.upuszczone)
        return;
    if (p != NULL && p->o->klient != pz.k)
        p = NULL; /* another client's window: no offer — nothing leaves the source's windows this way */
    if (p != pz.cel) {
        if (pz.cel != NULL)
            opusc();
        if (p == NULL)
            return;
        pz.cel = p;
        pz.oferta = nowa_oferta();
        zdarzenie(pz.urz, 1, "uoffo", kolejny_serial(), p->o, lx * 256, ly * 256, pz.oferta); /* enter */
        return;
    }
    if (p != NULL)
        zdarzenie(pz.urz, 3, "uff", teraz_ms(), lx * 256, ly * 256); /* motion */
}

/* The drag is over (dropped, cancelled, or its source, device or client gone). */
static void koniec(int anulowane)
{
    if (anulowane && pz.zrodlo != NULL)
        zdarzenie(pz.zrodlo, 2, ""); /* wl_data_source.cancelled */
    martwa(pz.oferta);
    memset(&pz, 0, sizeof pz);
}

int przeciaganie_zacznij(struct klient *k, struct obiekt *urz, struct obiekt *zrodlo)
{
    int32_t x, y;
    if (przeciaganie_trwa() || wejscie_przejmij(&x, &y) != 0) {
        kloguj("przeciąganie w strefie: odrzucone (%s)", pz.trwa ? "już trwa" : "bez wciśniętego przycisku");
        return -1;
    }
    martwa(pz.oferta); /* a drop before it that the target never finished */
    memset(&pz, 0, sizeof pz);
    pz.trwa = 1, pz.k = k, pz.urz = urz, pz.zrodlo = zrodlo;
    kloguj("przeciąganie w strefie: początek");
    przeciaganie_ruch(x, y);
    return 0;
}

/* The left button went up: a drop when the target took a type and an action, else cancelled. */
void przeciaganie_pusc(void)
{
    int upusc = pz.cel != NULL && (pz.zrodlo == NULL || (pz.przyjete && (pz.zrodlo->wersja < 3 || pz.akcja != 0)));
    if (!przeciaganie_trwa())
        return;
    if (!upusc) {
        if (pz.cel != NULL)
            opusc();
        kloguj("przeciąganie w strefie: anulowane");
        koniec(1);
        return;
    }
    zdarzenie(pz.urz, 4, ""); /* wl_data_device.drop */
    if (pz.zrodlo != NULL && pz.zrodlo->wersja >= 3)
        zdarzenie(pz.zrodlo, 3, ""); /* dnd_drop_performed */
    kloguj("przeciąganie w strefie: upuszczone");
    if (pz.zrodlo == NULL || pz.oferta == NULL) {
        koniec(0);
        return;
    }
    pz.upuszczone = 1; /* the target receives, then finishes — the source learns it (przeciaganie_oferta) */
}

/* A request of the target on one of our offers (dane.c): accept, set_actions, receive, finish; 1 when it was ours. */
int przeciaganie_oferta(struct obiekt *o, int prosba, const char *mime, uint32_t akcje, uint32_t wolana, int fd)
{
    struct oferta *of = o->dane;
    if (of == NULL || !of->przeciaganie)
        return 0;
    if (of->przeciaganie == 2 || o != pz.oferta || pz.zrodlo == NULL) {
        if (fd >= 0)
            close(fd);
        return 1;
    }
    if (prosba == PZ_PRZYJMIJ && !pz.upuszczone) {
        pz.przyjete = mime != NULL;
        if (mime != NULL)
            zdarzenie(pz.zrodlo, 0, "s", mime); /* wl_data_source.target */
        else
            zdarzenie(pz.zrodlo, 0, "u", 0u);
    } else if (prosba == PZ_AKCJE && !pz.upuszczone) {
        uint32_t wspolne = akcje & akcje_zrodla();
        pz.akcja = (wolana & wspolne) != 0 && (wolana & (wolana - 1)) == 0 ? wolana
                   : (wspolne & AKCJA_PRZENIES) ? AKCJA_PRZENIES
                   : (wspolne & AKCJA_KOPIA)    ? AKCJA_KOPIA
                                                : wspolne & AKCJA_PYTAJ;
        zdarzenie(o, 2, "u", pz.akcja); /* wl_data_offer.action */
        if (pz.zrodlo->wersja >= 3)
            zdarzenie(pz.zrodlo, 5, "u", pz.akcja); /* wl_data_source.action */
    } else if (prosba == PZ_ODBIERZ) {
        zdarzenie(pz.zrodlo, 1, "sh", mime, fd); /* wl_data_source.send: the source writes, the target reads */
    } else if (prosba == PZ_KONIEC && pz.upuszczone) {
        if (pz.zrodlo->wersja >= 3)
            zdarzenie(pz.zrodlo, 4, ""); /* dnd_finished */
        kloguj("przeciąganie w strefie: przyjęte");
        koniec(0);
    }
    if (fd >= 0)
        close(fd);
    return 1;
}

/* Something of the drag goes away. */
void przeciaganie_obiekt_znika(struct obiekt *o)
{
    if (!pz.trwa)
        return;
    if (o == pz.oferta) {
        pz.oferta = NULL;
        if (pz.upuszczone) /* destroyed before finish: the drop is over for the source too */
            koniec(0);
        return;
    }
    if (o == pz.zrodlo || o == pz.urz) {
        if (pz.cel != NULL && o != pz.urz)
            opusc();
        pz.zrodlo = o == pz.zrodlo ? NULL : pz.zrodlo;
        koniec(o == pz.urz);
    }
}

void przeciaganie_powierzchnia_znika(const struct powierzchnia *p)
{
    if (pz.trwa && pz.cel == p) { /* no leave: the surface is gone */
        martwa(pz.oferta);
        pz.cel = NULL, pz.oferta = NULL, pz.przyjete = 0, pz.akcja = 0;
        if (pz.upuszczone)
            koniec(0);
    }
}

void przeciaganie_klient_koniec(const struct klient *k)
{
    if (pz.trwa && pz.k == k)
        memset(&pz, 0, sizeof pz); /* its objects go with it: nothing to tell */
}
