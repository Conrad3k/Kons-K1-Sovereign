/* K1 kompozytor — a pinch of two fingers on the computer's touchpad (0.30.0, ADR 0115; kompozytor.h): zwp_pointer_gestures_v1
 * (wayland-protocols 1.50, pointer-gestures-unstable-v1.xml), version 1. ekran K1 tells the VMM, the VMM's pointer device
 * says it as EV_MSC / MSC_GESTURE, and the program under the pointer gets begin, update… and end: Firefox and Chromium
 * zoom the page, LibreOffice the document. GTK makes a swipe object next to each pinch one: it exists, and nothing ever
 * comes from it — three fingers are K1's own. The scale and the phase come from outside the zone, but every value is
 * checked here again. */
#include "kompozytor.h"

enum { G_BEGIN = 0, G_UPDATE = 1, G_END = 2 }; /* the events of zwp_pointer_gesture_pinch_v1 */
enum { FAZA_START = 1, FAZA_ZMIANA = 2, FAZA_KONIEC = 3 }; /* K1_SZCZYP_* */
#define JEDEN 1000 /* K1_SZCZYP_JEDEN */
#define SKALA_MIN 50
#define SKALA_MAKS 20000

static struct powierzchnia *szczypana; /* the surface the pinch began over; NULL: none */

#define KAZDE(p, i, o) \
    for (i = 0; i < URZ_KLIENTA; i++) \
        if (((o) = (p)->o->klient->szczypania[i]) != NULL)

void gest_koniec(int przerwany)
{
    struct obiekt *o;
    uint32_t s = kolejny_serial();
    unsigned i;
    if (szczypana == NULL)
        return;
    KAZDE(szczypana, i, o)
        zdarzenie(o, G_END, "uui", s, teraz_ms(), przerwany != 0);
    szczypana = NULL;
}

void gest_zapomnij(const struct powierzchnia *p)
{
    if (szczypana == p)
        szczypana = NULL;
}

void gest_klient_koniec(const struct klient *k)
{
    if (szczypana != NULL && szczypana->o->klient == k)
        szczypana = NULL;
}

void gest_szczypania(struct powierzchnia *pod, int32_t wartosc)
{
    int faza = wartosc >> 16, skala = wartosc & 0xffff;
    struct obiekt *o;
    unsigned i;
    if (wartosc < 0 || skala < SKALA_MIN || skala > SKALA_MAKS)
        return;
    if (faza == FAZA_START) {
        uint32_t s = kolejny_serial();
        gest_koniec(1);
        if (pod == NULL)
            return;
        szczypana = pod;
        KAZDE(pod, i, o)
            zdarzenie(o, G_BEGIN, "uuou", s, teraz_ms(), pod->o, 2u);
    } else if (faza == FAZA_ZMIANA && szczypana != NULL) {
        KAZDE(szczypana, i, o) /* dx, dy; the scale since the start; rotation */
            zdarzenie(o, G_UPDATE, "uffff", teraz_ms(), 0, 0, (skala * 256 + JEDEN / 2) / JEDEN, 0);
    } else if (faza == FAZA_KONIEC) {
        gest_koniec(0);
    }
}

/* --- zwp_pointer_gestures_v1 and its objects --- */
static void nic(struct klient *k, struct obiekt *o, union arg *a)
{
    (void)k, (void)o, (void)a;
}

static void g_przesuw(struct klient *k, struct obiekt *o, union arg *a)
{
    if (obiekt_typu(k, a[1].o, IF_POINTER, 0) != NULL)
        obiekt_nowy(k, a[0].u, IF_GEST_PRZESUW, o->wersja);
}

static void g_szczyp(struct klient *k, struct obiekt *o, union arg *a)
{
    struct obiekt *n = obiekt_typu(k, a[1].o, IF_POINTER, 0) != NULL ? obiekt_nowy(k, a[0].u, IF_GEST_SZCZYP, o->wersja) : NULL;
    for (unsigned i = 0; n != NULL && i < URZ_KLIENTA; i++)
        if (k->szczypania[i] == NULL) {
            k->szczypania[i] = n;
            return;
        }
    if (n != NULL)
        blad(k, n, BLAD_PAMIEC, R_URZADZENIA);
}

static void sz_zwolnij(struct obiekt *o)
{
    for (unsigned i = 0; i < URZ_KLIENTA; i++)
        if (o->klient->szczypania[i] == o)
            o->klient->szczypania[i] = NULL;
}

static const struct zadanie z_g[] = { { "get_swipe_gesture", "no", g_przesuw, 0 }, { "get_pinch_gesture", "no", g_szczyp, 0 } };
static const struct zadanie z_o[] = { { "destroy", "", nic, 1 } };
const struct obsluga ob_gesty = OBSLUGA(z_g, NULL, NULL);
const struct obsluga ob_gest_przesuw = OBSLUGA(z_o, NULL, NULL);
const struct obsluga ob_gest_szczyp = OBSLUGA(z_o, sz_zwolnij, NULL);
