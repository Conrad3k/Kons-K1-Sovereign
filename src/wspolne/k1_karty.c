/* K1 — which card (k1_karty.h). */
#include "k1_karty.h"

#include <stdlib.h>
#include <string.h>

#include "k1_rodziny_kart.h"

/* screen_info in boot_params (include/uapi/linux/screen_info.h, at the start of struct boot_params). */
#define SI_TYP 0x0f            /* orig_video_isVGA */
#define SI_BAZA 0x18           /* lfb_base */
#define SI_MOZLIWOSCI 0x36     /* capabilities */
#define SI_BAZA_WYZEJ 0x3a     /* ext_lfb_base */
#define SI_KONIEC 0x40
#define SI_VESA 0x23           /* VIDEO_TYPE_VLFB */
#define SI_EFI 0x70            /* VIDEO_TYPE_EFI */
#define SI_BAZA_64 (1u << 1)   /* VIDEO_CAPABILITY_64BIT_BASE */

/* The connector types of a laptop's own screen (drivers/gpu/drm/drm_connector.c: drm_connector_enum_list). */
static const char *const K1_ZLACZA_WBUDOWANE[] = { "eDP", "LVDS", "DSI" };

int k1_zlacze_wbudowane(const char *nazwa)
{
    for (unsigned i = 0; nazwa != NULL && i < sizeof K1_ZLACZA_WBUDOWANE / sizeof K1_ZLACZA_WBUDOWANE[0]; i++) {
        size_t d = strlen(K1_ZLACZA_WBUDOWANE[i]);
        if (strncmp(nazwa, K1_ZLACZA_WBUDOWANE[i], d) == 0 && nazwa[d] == '-')
            return 1;
    }
    return 0;
}

static int ranga(const struct k1_karta_obrazu *k)
{
    return k->wbudowany ? 4 : k->startu ? 3 : k->podlaczony ? 2 : k->zlacza > 0 ? 1 : 0;
}

static unsigned long long le32(const unsigned char *b)
{
    return (unsigned long long)b[0] | (unsigned long long)b[1] << 8 | (unsigned long long)b[2] << 16 |
           (unsigned long long)b[3] << 24;
}

unsigned long long k1_obraz_startu(const unsigned char *bp, unsigned long n)
{
    unsigned long long a;
    if (bp == NULL || n < SI_KONIEC || (bp[SI_TYP] != SI_EFI && bp[SI_TYP] != SI_VESA))
        return 0;
    a = le32(bp + SI_BAZA);
    if (le32(bp + SI_MOZLIWOSCI) & SI_BAZA_64)
        a |= le32(bp + SI_BAZA_WYZEJ) << 32;
    return a;
}

int k1_okno_obejmuje(const char *zasoby, unsigned long long a)
{
    const char *p = zasoby;
    while (p != NULL && *p != '\0' && a != 0) {
        char *k;
        unsigned long long od = strtoull(p, &k, 16), do_;
        if (k == p)
            return 0;
        do_ = strtoull(k, &k, 16);
        if (od != 0 && do_ >= od && a >= od && a <= do_)
            return 1;
        p = strchr(k, '\n');
        p = p != NULL ? p + 1 : NULL;
    }
    return 0;
}

int k1_karta_ekranu(const struct k1_karta_obrazu *k, int n)
{
    int j = -1;
    for (int i = 0; k != NULL && i < n; i++)
        if (j < 0 || ranga(&k[i]) > ranga(&k[j]) || (ranga(&k[i]) == ranga(&k[j]) && k[i].nr < k[j].nr))
            j = i;
    return j;
}

static int przed(const struct k1_wezel_dzwieku *a, const struct k1_wezel_dzwieku *b)
{
    return a->karta < b->karta || (a->karta == b->karta && a->urz < b->urz);
}

int k1_dzwiek_gotowe(struct k1_wezel_dzwieku *w, int n, unsigned gotowe)
{
    int ile = 0;
    for (int i = 0; w != NULL && i < n; i++)
        if (w[i].karta >= 0 && w[i].karta < 32 && (gotowe >> w[i].karta & 1u))
            w[ile++] = w[i];
    return ile;
}

int k1_dzwiek_karty_graficznej(unsigned producent)
{
    return producent == 0x1002u || producent == 0x10deu;
}

int k1_karta_dzwieku(const struct k1_wezel_dzwieku *w, int n, int koniec)
{
    int analog = -1, jaki = -1, usb = -1;
    for (int i = 0; w != NULL && i < n; i++) {
        if (w[i].usb) {
            if (usb < 0 || w[i].karta > w[usb].karta || (w[i].karta == w[usb].karta && w[i].urz < w[usb].urz))
                usb = i;
            continue;
        }
        if (w[i].urz == 0 && (analog < 0 || przed(&w[i], &w[analog])))
            analog = i;
        if (jaki < 0 || przed(&w[i], &w[jaki]))
            jaki = i;
    }
    return usb >= 0 ? usb : analog >= 0 ? analog : koniec ? jaki : -1;
}

static int odtwarza(const struct k1_wezel_dzwieku *odtw, int m, int karta)
{
    for (int i = 0; odtw != NULL && i < m; i++)
        if (odtw[i].karta == karta)
            return 1;
    return 0;
}

int k1_mikrofon_dzwieku(const struct k1_wezel_dzwieku *nagr, int n, const struct k1_wezel_dzwieku *odtw, int m,
                        int karta)
{
    int sam = -1, tej = -1, usb = -1, inna = -1;
    for (int i = 0; nagr != NULL && i < n; i++) {
        int gra = odtwarza(odtw, m, nagr[i].karta);
        if (!gra && !nagr[i].usb && (sam < 0 || przed(&nagr[i], &nagr[sam])))
            sam = i;
        if (!gra && nagr[i].usb && (usb < 0 || nagr[i].karta > nagr[usb].karta))
            usb = i;
        if (nagr[i].karta == karta && (tej < 0 || przed(&nagr[i], &nagr[tej])))
            tej = i;
        if (!nagr[i].usb && (inna < 0 || przed(&nagr[i], &nagr[inna])))
            inna = i;
    }
    if (tej >= 0 && nagr[tej].usb)
        return tej;
    return usb >= 0 ? usb : sam >= 0 ? sam : tej >= 0 ? tej : inna;
}

/* 0: a card the broker does not serve */
static int sila(int rodzina)
{
    const struct k1_rodzina_kart *r = k1_rodzina_kart(rodzina);
    return r->most ? r->sila : 0;
}

static int lepsza(const struct k1_wezel_grafiki *a, const struct k1_wezel_grafiki *b)
{
    if ((a->ekranu != 0) != (b->ekranu != 0))
        return a->ekranu != 0;
    if (sila(a->rodzina) != sila(b->rodzina))
        return sila(a->rodzina) > sila(b->rodzina);
    if (a->vram != b->vram)
        return a->vram > b->vram;
    return a->nr < b->nr;
}

int k1_karta_grafiki(const struct k1_wezel_grafiki *w, int n)
{
    int j = -1;
    for (int i = 0; w != NULL && i < n; i++)
        if (sila(w[i].rodzina) > 0 && (j < 0 || lepsza(&w[i], &w[j])))
            j = i;
    return j;
}
