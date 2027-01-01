/* K1 — the devices no driver took (k1_bez_ster.h). Classes: PCI Code and ID Assignment, usb.org "Defined Class Codes". */
#include "k1_bez_ster.h"

#define INTEL 0x8086
#define REALTEK 0x10ec

int k1_brak_pci(uint32_t klasa, unsigned producent, int pierwsza)
{
    switch (klasa >> 8 & 0xffff) {
    case 0x0104: /* RAID: the disks of a computer set to Intel RST */
    case 0x0106:
    case 0x0107:
    case 0x0108:
        return K1_BRAK_DYSK;
    case 0x0200:
    case 0x0280:
    case 0x0d20:
    case 0x0d21:
    case 0x0d80:
        return K1_BRAK_SIEC;
    case 0x0300:
    case 0x0302:
    case 0x0380:
        return pierwsza ? K1_BRAK_GRAFIKA : 0;
    case 0x0400:
        return K1_BRAK_KAMERA;
    case 0x0480: /* Intel: the processor of the camera (IPU); AMD: a helper of the sound that plays without it */
        return producent == INTEL ? K1_BRAK_KAMERA : 0;
    case 0x0401:
    case 0x0403:
        return K1_BRAK_DZWIEK;
    case 0x0805:
        return K1_BRAK_KARTY_PAMIECI;
    case 0x0d11:
        return K1_BRAK_BLUETOOTH;
    case 0xff00:
        return producent == REALTEK ? K1_BRAK_KARTY_PAMIECI : 0;
    default:
        return 0;
    }
}

int k1_brak_usb(const struct k1_usb_urzadzenie *u)
{
    int co = 0;
    if (u == NULL)
        return 0;
    for (int i = 0; i < u->n && i < K1_USB_INTERFEJSY_MAKS; i++) {
        int k = u->i[i].klasa;
        if (u->i[i].sterownik)
            return 0;
        if (co != 0)
            continue;
        co = k == 0x0e ? K1_BRAK_KAMERA : k == 0x01 ? K1_BRAK_DZWIEK : k == 0x08 ? K1_BRAK_DYSK
             : k == 0xe0 && u->i[i].podklasa == 1 && u->i[i].protokol == 1 ? K1_BRAK_BLUETOOTH : 0;
    }
    return co != 0 ? co : k1_usb_siec_bez_sterownika(u) != 0 ? K1_BRAK_SIEC : 0;
}
