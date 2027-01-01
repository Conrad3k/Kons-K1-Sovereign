/* K1 — the checks of what zwiadowca answers (k1_zwiad.h). Pure: host test test_zwiad, fuzzing fuzz_zwiad. */
#include "k1_zwiad.h"

#include <string.h>

static int naglowek_dobry(const struct k1_zwiad_nagl *o, const struct k1_zwiad_nagl *p, int32_t maks)
{
    return o->znak == K1_ZWIAD_ZNAK && o->tryb == p->tryb && o->n == p->n && o->sektor == p->sektor && o->zero == 0 &&
           o->rozmiar == p->rozmiar && o->od == p->od && o->wynik >= -1 && o->wynik <= maks;
}

int k1_zwiad_efi_dobra(const struct k1_zwiad_efi *o, const struct k1_zwiad_nagl *p)
{
    return p->tryb == K1_ZWIAD_EFI && naglowek_dobry(&o->g, p, 0) && (o->g.wynik != 0 || k1_efi_dobre(&o->e, p->rozmiar));
}

int k1_zwiad_plyta_dobra(const struct k1_zwiad_plyta *o, const struct k1_zwiad_nagl *p)
{
    return p->tryb == K1_ZWIAD_PLYTA && naglowek_dobry(&o->g, p, 0) && (o->g.wynik != 0 || k1_plyta_dobra(&o->p, p->rozmiar));
}

int k1_zwiad_tablica_dobra(const struct k1_zwiad_tablica *o, const struct k1_zwiad_nagl *p)
{
    uint64_t wpisy;
    if (p->tryb != K1_ZWIAD_TABLICA || (p->sektor != 512 && p->sektor != 4096) || !naglowek_dobry(&o->g, p, 1))
        return 0;
    wpisy = K1_GPT_WPISY_BAJTY / p->sektor;
    /* the backup copy (its entries and its header) stays behind K1-DANE */
    return o->g.wynik != 0 || (p->rozmiar > wpisy + 2 && o->koniec > p->od && o->koniec < p->rozmiar - 1 - wpisy);
}

static int wpis_dobry(const struct k1_efi_wpis *w)
{
    size_t i, n = strnlen(w->opis, sizeof w->opis);
    if (n == sizeof w->opis || (w->hd != 0 && w->hd != 1) || (w->usb != 0 && w->usb != 1))
        return 0;
    for (i = 0; i < n; i++)
        if (w->opis[i] < 0x20 || w->opis[i] > 0x7e)
            return 0;
    return 1;
}

int k1_zwiad_wpisy_dobra(const struct k1_zwiad_wpisy *o, const struct k1_zwiad_nagl *p)
{
    uint32_t i;
    if (p->tryb != K1_ZWIAD_WPISY || p->n < 1 || p->n > K1_ZWIAD_WPISOW || !naglowek_dobry(&o->g, p, 0) || o->g.wynik != 0)
        return 0;
    for (i = 0; i < p->n; i++)
        if ((o->w[i].dobry != 0 && o->w[i].dobry != 1) || (o->w[i].dobry && !wpis_dobry(&o->w[i].w)))
            return 0;
    return 1;
}
