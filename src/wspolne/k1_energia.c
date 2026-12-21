/* K1 — power management rules (k1_energia.h). Pure: tested on the host in test_energia.c. */
#include "k1_energia.h"

#include <stdlib.h>

int k1_energia_czytaj_klase(const char *tekst, uint32_t *klasa)
{
    char *kon;
    unsigned long v;
    if (tekst == NULL || klasa == NULL || tekst[0] != '0' || (tekst[1] != 'x' && tekst[1] != 'X'))
        return -1;
    v = strtoul(tekst + 2, &kon, 16);
    if (kon == tekst + 2 || (*kon != '\n' && *kon != '\0') || v == 0 || v > 0xfffffful)
        return -1;
    *klasa = (uint32_t)v;
    return 0;
}

/* Safe PCI device classes (base<<8 | sub) for power/control = auto. */
int k1_energia_pci_auto(uint32_t klasa)
{
    uint32_t baza_pod;
    if (klasa == 0 || klasa > 0xffffffu)
        return 0;
    baza_pod = klasa >> 8;
    switch (baza_pod) {
    case 0x0106u: /* SATA AHCI */
    case 0x0108u: /* NVMe */
    case 0x0200u: /* Ethernet */
    case 0x0280u: /* Wi-Fi / other network */
    case 0x0403u: /* HD Audio */
    case 0x0480u: /* Multimedia / AMD ACP audio coprocessor */
    case 0x0805u: /* SD Host Controller */
    case 0x0c03u: /* PCI USB host controller (xHCI/EHCI/OHCI/UHCI — not USB HID devices) */
    case 0x0c05u: /* SMBus */
    case 0x0c80u: /* Serial bus (LPSS / I2C) */
        return 1;
    default:
        return 0;
    }
}

const char *k1_energia_epp(int bateria_obecna, int zasilacz)
{
    return bateria_obecna && !zasilacz ? "balance_power" : "balance_performance";
}
