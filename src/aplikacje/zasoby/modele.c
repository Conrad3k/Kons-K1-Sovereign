/* K1 Zasoby — the names of devices (0.24.1, the owner's wish of 2026-12-19: each panel says which device it is, as the
 * Task Manager of Windows does). nadzorca sends only numbers (ZASOBY_KARTY: PCI vendor, device and revision of each
 * graphics card; ZASOBY_SPRZET: the network card). 0.24.2 (the owner's wish: "nazwy zgodne z prawdą — jak te sprzęty
 * przedstawiają się jądru, a jeśli się nie da, ogólniej"): a graphics card is named from the tables every Linux uses —
 * libdrm's amdgpu.ids for AMD (device and revision: 1002:1681 rev. c8 is the Radeon 680M, rev. c9 the 660M) and Mesa's
 * pci_ids for Intel (src/zewnetrzne/karty/, unchanged); a card not in them gets its maker's general name ("AMD Radeon",
 * "Intel Graphics", "NVIDIA"). Network cards: K1_MODELE, written from pci.ids (the PCI ID Repository) for the cards of
 * the test laptops, their usual neighbours and QEMU; a device not in it gets its maker's name and its number, an unknown
 * maker the numbers only. Names are tidied as the processor's: without "(R)", "(TM)" and doubled spaces. Pure (no
 * system calls): test_modele.
 * Part of Zasoby (zasoby.h). */
#include <cpuid.h>
#include <stdio.h>
#include <string.h>

#include "k1_energia.h"
#include "k1_jezyk.h"
#include "modele.h"

/* vendor, device, the name shown */
#define K1_MODELE(X)                                                                                                    \
    X(0x1234, 0x1111, "QEMU Standard VGA")                                                                            \
    X(0x1af4, 0x1050, "Virtio GPU")                                                                                   \
    X(0x1022, 0x2000, "AMD PCnet-FAST III")                                                                           \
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
    X(0x10ec, 0x8136, "Realtek RTL810xE Fast Ethernet")                                                                  \
    X(0x10ec, 0x8168, "Realtek RTL8111 Gigabit Ethernet")                                                             \
    X(0x10ec, 0xb822, "Realtek RTL8822BE")                                                                               \
    X(0x10ec, 0xc821, "Realtek RTL8821CE")                                                                               \
    X(0x1af4, 0x1000, "Virtio Network")                                                                               \
    X(0x1af4, 0x1041, "Virtio Network")

/* PCI vendors: the maker's name of a device not in K1_MODELE */
#define K1_PRODUCENCI(X)                                                                                                \
    X(0x8086, "Intel")                                                                                                \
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

/* The graphics cards of AMD (libdrm) and of Intel (Mesa: iris from Gen8, crocus Gen4..Gen7.5). */
#define AMDGPU_ID(d, r, n) { d, r, n },
static const struct karta_amd {
    uint16_t urzadzenie;
    uint8_t rewizja;
    const char *nazwa;
} karty_amd[] = {
#include "../../zewnetrzne/karty/amdgpu_ids.h"
};

#define CHIPSET(d, symbol, rodzina, n, ...) { d, n }, /* as Mesa: a fifth, FORCE_PROBE, on new cards */
static const struct karta_intel {
    uint16_t urzadzenie;
    const char *nazwa;
} karty_intel[] = {
#include "../../zewnetrzne/karty/iris_pci_ids.h"
#include "../../zewnetrzne/karty/crocus_pci_ids.h"
};

/* The maker's general name of a graphics card not in the tables, "" another maker */
static const char *ogolna(uint16_t producent)
{
    return producent == 0x1002 ? "AMD Radeon" : producent == 0x8086 ? "Intel Graphics" : producent == 0x10de ? "NVIDIA" : "";
}

static const char *z_tabel(uint16_t producent, uint16_t urzadzenie, uint8_t rewizja)
{
    size_t i;
    for (i = 0; producent == 0x1002 && i < sizeof karty_amd / sizeof karty_amd[0]; i++)
        if (karty_amd[i].urzadzenie == urzadzenie && karty_amd[i].rewizja == rewizja)
            return karty_amd[i].nazwa;
    for (i = 0; producent == 0x8086 && i < sizeof karty_intel / sizeof karty_intel[0]; i++)
        if (karty_intel[i].urzadzenie == urzadzenie && karty_intel[i].nazwa[0])
            return karty_intel[i].nazwa;
    return ogolna(producent);
}

int model_karty(char *buf, size_t n, uint16_t producent, uint16_t urzadzenie, uint8_t rewizja)
{
    const char *nazwa = z_tabel(producent, urzadzenie, rewizja);
    if (nazwa[0] == '\0')
        return model_urzadzenia(buf, n, producent, urzadzenie, 0);
    snprintf(buf, n, "%s", nazwa);
    model_oczysc(buf);
    return 1;
}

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
            snprintf(buf, n, T("%s, urządzenie %04x"), producenci[i].nazwa, urzadzenie);
            return 1;
        }
    snprintf(buf, n, "%s %04x:%04x", usb ? T("Karta USB") : T("Urządzenie"), producent, urzadzenie);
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

void model_oczysc(char *s)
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

void model_procesora(char *buf, size_t n)
{
    char nazwa[49] = "";
    unsigned int r[12];
    if (__get_cpuid(0x80000000u, &r[0], &r[1], &r[2], &r[3]) && r[0] >= 0x80000004u) {
        for (unsigned int i = 0; i < 3; i++)
            __get_cpuid(0x80000002u + i, &r[4 * i], &r[4 * i + 1], &r[4 * i + 2], &r[4 * i + 3]);
        memcpy(nazwa, r, 48);
        model_oczysc(nazwa);
    }
    snprintf(buf, n, "%s", nazwa);
}

const char *karta_opis_stanu(int stan, int powod)
{
    static const char *const dziala[K1_KARTA_POW_MAKS + 1] = {
        [K1_KARTA_POW_EKRAN] = TS("Działa: pokazuje ekran"),
        [K1_KARTA_POW_SESJE] = TS("Działa: rysuje sesje"),
        [K1_KARTA_POW_USTAWIENIE] = TS("Nie śpi: ma być zawsze gotowa"),
    };
    if (stan == K1_KARTA_STAN_D3COLD)
        return T("Śpi i nie bierze prądu");
    if (stan == K1_KARTA_STAN_D3HOT)
        return T("Śpi");
    if (stan == K1_KARTA_STAN_BEZ_STEROWNIKA)
        return T("Bez sterownika: K1 jej nie używa");
    if (stan == K1_KARTA_STAN_AKTYWNA)
        return powod >= 0 && powod <= K1_KARTA_POW_MAKS && dziala[powod] ? k1_t(dziala[powod]) : T("Nie śpi, choć K1 jej teraz nie używa");
    return T("Stan nieznany");
}
