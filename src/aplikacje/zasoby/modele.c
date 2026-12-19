/* K1 Zasoby — the names of devices (0.24.1, the owner's wish of 2026-12-19: each panel says which device it is, as the
 * Task Manager of Windows does). nadzorca sends only numbers (ZASOBY_SPRZET: PCI vendor and device of the graphics card
 * and of the network card); the names come from this table — one row per device, written from pci.ids (the PCI ID
 * Repository) for the cards of the test laptops, their usual neighbours and QEMU. A device not in the table gets its
 * maker's name and its number; an unknown maker — the numbers only. The processor's name is its own (CPUID brand
 * string), only tidied: without "(R)", "(TM)" and doubled spaces. Pure (no system calls): test_modele.
 * Part of Zasoby (zasoby.h). */
#include <stdio.h>
#include <string.h>

#include "modele.h"

/* vendor, device, the name shown */
#define K1_MODELE(X)                                                                                                    \
    X(0x8086, 0x0162, "Intel HD Graphics 4000")                                                                       \
    X(0x8086, 0x0166, "Intel HD Graphics 4000")                                                                       \
    X(0x8086, 0x1916, "Intel HD Graphics 520")                                                                        \
    X(0x8086, 0x1921, "Intel HD Graphics 520")                                                                        \
    X(0x8086, 0x5916, "Intel HD Graphics 620")                                                                        \
    X(0x8086, 0x3ea0, "Intel UHD Graphics 620")                                                                       \
    X(0x8086, 0x9a49, "Intel Iris Xe Graphics")                                                                       \
    X(0x8086, 0x46a6, "Intel Iris Xe Graphics")                                                                       \
    X(0x8086, 0xa7a0, "Intel Iris Xe Graphics")                                                                       \
    X(0x8086, 0x7d55, "Intel Arc Graphics")                                                                           \
    X(0x1002, 0x1681, "AMD Radeon 660M / 680M")                                                                       \
    X(0x1002, 0x15bf, "AMD Radeon 740M / 760M / 780M")                                                                \
    X(0x1002, 0x73ef, "AMD Radeon RX 6650 XT / 6700S / 6800S")                                                        \
    X(0x1234, 0x1111, "QEMU Standard VGA")                                                                            \
    X(0x1af4, 0x1050, "Virtio GPU")                                                                                   \
    X(0x8086, 0x100e, "Intel 82540EM Gigabit Ethernet")                                                               \
    X(0x8086, 0x10d3, "Intel 82574L Gigabit Ethernet")                                                                \
    X(0x8086, 0x1502, "Intel 82579LM Gigabit Ethernet")                                                               \
    X(0x8086, 0x153a, "Intel Ethernet I217-LM")                                                                       \
    X(0x8086, 0x15b8, "Intel Ethernet I219-V")                                                                        \
    X(0x8086, 0x15bb, "Intel Ethernet I219-LM")                                                                       \
    X(0x8086, 0x15f3, "Intel Ethernet I225-V")                                                                        \
    X(0x8086, 0x0082, "Intel Centrino Advanced-N 6205")                                                               \
    X(0x8086, 0x0085, "Intel Centrino Advanced-N 6205")                                                               \
    X(0x8086, 0x088e, "Intel Centrino Advanced-N 6235")                                                               \
    X(0x8086, 0x24fd, "Intel Wireless 8265")                                                                          \
    X(0x8086, 0x2723, "Intel Wi-Fi 6 AX200")                                                                          \
    X(0x8086, 0x2725, "Intel Wi-Fi 6E AX210")                                                                         \
    X(0x168c, 0x0036, "Qualcomm Atheros QCA9565")                                                                     \
    X(0x168c, 0x003e, "Qualcomm Atheros QCA6174")                                                                     \
    X(0x168c, 0x0042, "Qualcomm Atheros QCA9377")                                                                     \
    X(0x14c3, 0x0616, "MediaTek MT7922")                                                                              \
    X(0x14c3, 0x7922, "MediaTek MT7922")                                                                              \
    X(0x14c3, 0x7961, "MediaTek MT7921")                                                                              \
    X(0x10ec, 0x8136, "Realtek RTL810xE Fast Ethernet")                                                               \
    X(0x10ec, 0x8168, "Realtek RTL8111 Gigabit Ethernet")                                                             \
    X(0x10ec, 0xb822, "Realtek RTL8822BE")                                                                            \
    X(0x10ec, 0xc821, "Realtek RTL8821CE")                                                                            \
    X(0x1af4, 0x1000, "Virtio Network")                                                                               \
    X(0x1af4, 0x1041, "Virtio Network")

/* PCI vendors: the maker's name of a device not in K1_MODELE */
#define K1_PRODUCENCI(X)                                                                                                \
    X(0x8086, "Intel")                                                                                                \
    X(0x1002, "AMD")                                                                                                  \
    X(0x10de, "NVIDIA")                                                                                               \
    X(0x168c, "Qualcomm Atheros")                                                                                     \
    X(0x17cb, "Qualcomm")                                                                                             \
    X(0x14c3, "MediaTek")                                                                                             \
    X(0x10ec, "Realtek")                                                                                              \
    X(0x14e4, "Broadcom")                                                                                             \
    X(0x1af4, "Virtio")                                                                                               \
    X(0x1234, "QEMU")

#define WIERSZ_MODELU(v, d, n) { v, d, n },
#define WIERSZ_PRODUCENTA(v, n) { v, 0, n },

static const struct model {
    uint16_t producent, urzadzenie;
    const char *nazwa;
} modele[] = { K1_MODELE(WIERSZ_MODELU) }, producenci[] = { K1_PRODUCENCI(WIERSZ_PRODUCENTA) };

int model_urzadzenia(char *buf, size_t n, uint16_t producent, uint16_t urzadzenie, int usb)
{
    size_t i;
    buf[0] = '\0';
    if (producent == 0)
        return 0;
    for (i = 0; !usb && i < sizeof modele / sizeof modele[0]; i++)
        if (modele[i].producent == producent && modele[i].urzadzenie == urzadzenie) {
            snprintf(buf, n, "%s", modele[i].nazwa);
            return 1;
        }
    for (i = 0; !usb && i < sizeof producenci / sizeof producenci[0]; i++)
        if (producenci[i].producent == producent) {
            snprintf(buf, n, "%s, urządzenie %04x", producenci[i].nazwa, urzadzenie);
            return 1;
        }
    snprintf(buf, n, "%s %04x:%04x", usb ? "Karta USB" : "Urządzenie", producent, urzadzenie);
    return 1;
}

/* Out of s: one "(R)", "(TM)", "(tm)"; returns 1 when one was there. */
static int bez_znaku(char *s)
{
    static const char *znaki[] = { "(R)", "(r)", "(TM)", "(tm)" };
    for (size_t i = 0; i < sizeof znaki / sizeof znaki[0]; i++) {
        char *p = strstr(s, znaki[i]);
        if (p != NULL) {
            memmove(p, p + strlen(znaki[i]), strlen(p + strlen(znaki[i])) + 1);
            return 1;
        }
    }
    return 0;
}

void model_procesora_oczysc(char *s)
{
    char *z = s, *d = s;
    int spacja = 1; /* drops the leading spaces */
    while (bez_znaku(s))
        ;
    for (; *z; z++) {
        unsigned char c = (unsigned char)*z;
        if (c < 0x20 || c >= 0x7f) /* the brand string is ASCII; anything else is not shown */
            continue;
        if (c == ' ' && spacja)
            continue;
        spacja = c == ' ';
        *d++ = (char)c;
    }
    if (d > s && d[-1] == ' ')
        d--;
    *d = '\0';
}
