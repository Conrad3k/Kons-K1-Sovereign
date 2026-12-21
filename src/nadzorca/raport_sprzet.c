/* K1 nadzorca — the list of the hardware in the report (0.14.8 step 1d, ADR 0072): what a computer K1 does not know has,
 * so that the owner's report says which driver is missing. Part of nadzorca (raport.c).
 *
 * From the kernel only (sysfs and the processor's CPUID): the model from the firmware (DMI, without its serial numbers
 * and UUID), PCI (numbers, class, power state since 0.20.10, driver or "bez sterownika") and USB devices, ACPI
 * identifiers (touchpads on I2C, sound amplifiers…), I2C devices, input devices, sound cards and codecs, the connected
 * screens with the automatic scale (0.21.0 step 2, ADR 0089) and the map of the disks (kinds and sizes — never a name
 * from a disk; inst_mapa.c). No data, content or keys (niezmiennik 8). Text from the hardware and the
 * firmware goes in as printable ASCII only, cut short. */
#include "nadzorca.h"

#include <cpuid.h>
#include <dirent.h>

#include "k1_io.h"
#include "k1_mapa.h"
#include "k1_skala_auto.h"

#define TEKST 64          /* the longest text from the hardware in the report */
#define ACPI_ROZNYCH 160  /* different ACPI identifiers counted */

/* An attribute `plik` of sysfs directory `kat` as one line of printable ASCII (or "" when missing). */
static const char *atrybut(const char *kat, const char *plik, char *out, size_t n)
{
    char sciezka[384], buf[256];
    size_t i, o = 0;
    snprintf(sciezka, sizeof sciezka, "%s/%s", kat, plik);
    if (k1_czytaj_plik(AT_FDCWD, sciezka, buf, sizeof buf) > 0)
        for (i = 0; buf[i] != '\0' && buf[i] != '\n' && o + 1 < n && o < TEKST; i++)
            out[o++] = (unsigned char)buf[i] >= 0x20 && (unsigned char)buf[i] < 0x7f ? buf[i] : '?';
    while (o > 0 && out[o - 1] == ' ') /* firmware pads its texts */
        o--;
    out[o] = '\0';
    return out;
}

/* The driver bound to sysfs device `kat`: its name, or "" without one. */
static const char *sterownik(const char *kat, char *out, size_t n)
{
    char sciezka[384], cel[256], *k;
    ssize_t r;
    snprintf(sciezka, sizeof sciezka, "%s/driver", kat);
    out[0] = '\0';
    if ((r = readlink(sciezka, cel, sizeof cel - 1)) <= 0)
        return out;
    cel[r] = '\0';
    k = strrchr(cel, '/');
    snprintf(out, n, "%.*s", TEKST, k != NULL ? k + 1 : cel);
    return out;
}

/* "brak" under a heading at `p0` with nothing after it. */
static size_t brak(char *b, size_t n, size_t p, size_t p0)
{
    return p == p0 ? raport_dopisz(b, n, p, "  brak\r\n") : p;
}

static size_t z_sterownikiem(char *b, size_t n, size_t p, const char *kat)
{
    char s[TEKST + 1];
    sterownik(kat, s, sizeof s);
    return raport_dopisz(b, n, p, "%s%s\r\n", s[0] ? ", sterownik " : ", bez sterownika", s);
}

/* The entries of a sysfs directory in name order: their count (`nazwy` holds `maks` names of 64 bytes). */
static int wpisy(const char *kat, char (*nazwy)[64], int maks)
{
    DIR *d = opendir(kat);
    struct dirent *de;
    int n = 0, i, j;
    while (d != NULL && n < maks && (de = readdir(d)) != NULL)
        if (de->d_name[0] != '.' && strlen(de->d_name) < 64)
            strcpy(nazwy[n++], de->d_name);
    if (d != NULL)
        closedir(d);
    for (i = 1; i < n; i++) /* insertion sort: a few hundred entries at most */
        for (j = i; j > 0 && strcmp(nazwy[j - 1], nazwy[j]) > 0; j--) {
            char t[64];
            memcpy(t, nazwy[j], 64), memcpy(nazwy[j], nazwy[j - 1], 64), memcpy(nazwy[j - 1], t, 64);
        }
    return n;
}

static char nazwy[512][64];

/* The model from the firmware and the processor. */
static size_t model(char *b, size_t n, size_t p)
{
    static const char *const pola[] = { "sys_vendor", "product_name", "product_version", "board_vendor", "board_name",
                                        "bios_version", "bios_date" };
    char w[7][TEKST + 1], cpu[49] = "";
    unsigned r[12], i;
    for (i = 0; i < 7; i++)
        atrybut(SYS "/class/dmi/id", pola[i], w[i], sizeof w[i]);
    if (w[0][0] || w[1][0])
        p = raport_dopisz(b, n, p, "Komputer: %s %s (%s), płyta %s %s, BIOS %s z %s\r\n", w[0], w[1], w[2], w[3], w[4], w[5],
                          w[6]);
    else
        p = raport_dopisz(b, n, p, "Komputer: firmware nie podaje modelu (DMI)\r\n");
    if (__get_cpuid(0x80000000u, &r[0], &r[1], &r[2], &r[3]) && r[0] >= 0x80000004u) {
        for (i = 0; i < 3; i++)
            __get_cpuid(0x80000002u + i, &r[4 * i], &r[4 * i + 1], &r[4 * i + 2], &r[4 * i + 3]);
        memcpy(cpu, r, 48);
        for (i = 0; i < 48; i++)
            cpu[i] = (unsigned char)cpu[i] >= 0x20 && (unsigned char)cpu[i] < 0x7f ? cpu[i] : cpu[i] ? '?' : '\0';
    }
    return raport_dopisz(b, n, p, "Procesor: %s\r\n", cpu[0] == ' ' ? cpu + strspn(cpu, " ") : cpu[0] ? cpu : "nieznany");
}

static size_t pci(char *b, size_t n, size_t p)
{
    int i, m = wpisy(SYS "/bus/pci/devices", nazwy, 512);
    p = raport_dopisz(b, n, p, "\r\nUrządzenia PCI (%d):\r\n", m);
    for (i = 0; i < m; i++) {
        char kat[160], v[16], d[16], sv[16], sd[16], k[16], z[16], r[16], ctrl[16];
        snprintf(kat, sizeof kat, SYS "/bus/pci/devices/%s", nazwy[i]);
        atrybut(kat, "vendor", v, sizeof v), atrybut(kat, "device", d, sizeof d);
        atrybut(kat, "subsystem_vendor", sv, sizeof sv), atrybut(kat, "subsystem_device", sd, sizeof sd);
        atrybut(kat, "class", k, sizeof k);
        p = raport_dopisz(b, n, p, "  %s %s:%s (%s:%s) klasa %s", nazwy[i], v + 2 * !strncmp(v, "0x", 2),
                          d + 2 * !strncmp(d, "0x", 2), sv + 2 * !strncmp(sv, "0x", 2), sd + 2 * !strncmp(sd, "0x", 2),
                          k + 2 * !strncmp(k, "0x", 2));
        /* 0.20.10: the power state as the kernel keeps it (no access to the device: a sleeping card stays asleep) —
         * D3cold of the second card means it has no power at all; 0.25.12: also power/control. */
        atrybut(kat, "power_state", z, sizeof z), atrybut(kat, "power/runtime_status", r, sizeof r);
        atrybut(kat, "power/control", ctrl, sizeof ctrl);
        if (z[0])
            p = raport_dopisz(b, n, p, ", zasilanie %s (%s%s%s)", z, r[0] ? r : "?", ctrl[0] ? ", " : "",
                              ctrl[0] ? ctrl : "");
        p = z_sterownikiem(b, n, p, kat);
    }
    return p;
}

/* USB devices (numbers and class) and their interfaces (class and driver). */
static size_t usb(char *b, size_t n, size_t p)
{
    int i, m = wpisy(SYS "/bus/usb/devices", nazwy, 512);
    size_t p0 = p = raport_dopisz(b, n, p, "\r\nUrządzenia USB:\r\n");
    for (i = 0; i < m; i++) {
        char kat[160], v[16], d[16], k[16];
        snprintf(kat, sizeof kat, SYS "/bus/usb/devices/%s", nazwy[i]);
        if (strchr(nazwy[i], ':') == NULL) {
            atrybut(kat, "idVendor", v, sizeof v), atrybut(kat, "idProduct", d, sizeof d);
            p = raport_dopisz(b, n, p, "  %s %s:%s klasa %s\r\n", nazwy[i], v, d, atrybut(kat, "bDeviceClass", k, sizeof k));
        } else {
            p = raport_dopisz(b, n, p, "    %s klasa %s", nazwy[i], atrybut(kat, "bInterfaceClass", k, sizeof k));
            p = z_sterownikiem(b, n, p, kat);
        }
    }
    return brak(b, n, p, p0);
}

/* The ACPI identifiers of the devices present: each once, with how many and a driver of one of them. */
static size_t acpi(char *b, size_t n, size_t p)
{
    static struct {
        char hid[16], ster[TEKST + 1];
        int ile;
    } r[ACPI_ROZNYCH];
    int i, j, nr = 0, m = wpisy(SYS "/bus/acpi/devices", nazwy, 512);
    for (i = 0; i < m; i++) {
        char kat[160], hid[TEKST + 1], st[16], fiz[200], s[TEKST + 1];
        snprintf(kat, sizeof kat, SYS "/bus/acpi/devices/%s", nazwy[i]);
        if (atrybut(kat, "status", st, sizeof st)[0] && atoi(st) == 0)
            continue; /* the firmware says: not there */
        if (!atrybut(kat, "hid", hid, sizeof hid)[0] || strlen(hid) >= sizeof r[0].hid)
            continue;
        snprintf(fiz, sizeof fiz, "%s/physical_node", kat);
        sterownik(fiz, s, sizeof s);
        for (j = 0; j < nr && strcmp(r[j].hid, hid) != 0; j++)
            ;
        if (j == nr && nr == ACPI_ROZNYCH)
            continue;
        if (j == nr)
            strcpy(r[nr].hid, hid), r[nr].ster[0] = '\0', r[nr++].ile = 0;
        r[j].ile++;
        if (s[0] && !r[j].ster[0])
            strcpy(r[j].ster, s);
    }
    p = raport_dopisz(b, n, p, "\r\nUrządzenia ACPI (%d różnych):\r\n", nr);
    for (j = 0; j < nr; j++)
        p = raport_dopisz(b, n, p, "  %s ×%d%s%s\r\n", r[j].hid, r[j].ile, r[j].ster[0] ? ", sterownik " : "", r[j].ster);
    return p;
}

static size_t i2c(char *b, size_t n, size_t p)
{
    int i, m = wpisy(SYS "/bus/i2c/devices", nazwy, 512);
    size_t p0 = p = raport_dopisz(b, n, p, "\r\nUrządzenia I2C:\r\n");
    for (i = 0; i < m; i++) {
        char kat[160], w[TEKST + 1];
        if (strncmp(nazwy[i], "i2c-", 4) == 0 && strspn(nazwy[i] + 4, "0123456789") == strlen(nazwy[i] + 4))
            continue; /* a bus (adapter), not a device */
        snprintf(kat, sizeof kat, SYS "/bus/i2c/devices/%s", nazwy[i]);
        p = raport_dopisz(b, n, p, "  %s (%s)", nazwy[i], atrybut(kat, "name", w, sizeof w));
        p = z_sterownikiem(b, n, p, kat);
    }
    return brak(b, n, p, p0);
}

/* Input devices (the kernel's names: a keyboard, a touchpad…) and sound cards with their HDA codecs. */
static size_t wejscie_dzwiek(char *b, size_t n, size_t p)
{
    int i, m = wpisy(SYS "/class/input", nazwy, 512);
    size_t p0 = p = raport_dopisz(b, n, p, "\r\nUrządzenia wejścia:\r\n");
    for (i = 0; i < m; i++) {
        char kat[160], w[TEKST + 1], t[16], v[16], d[16];
        if (strncmp(nazwy[i], "input", 5) != 0)
            continue; /* event*, mouse*: the same devices */
        snprintf(kat, sizeof kat, SYS "/class/input/%s", nazwy[i]);
        atrybut(kat, "id/bustype", t, sizeof t), atrybut(kat, "id/vendor", v, sizeof v), atrybut(kat, "id/product", d, sizeof d);
        p = raport_dopisz(b, n, p, "  %s: %s (%s:%s:%s)\r\n", nazwy[i], atrybut(kat, "name", w, sizeof w), t, v, d);
    }
    p = brak(b, n, p, p0);
    m = wpisy(SYS "/class/sound", nazwy, 512);
    p0 = p = raport_dopisz(b, n, p, "\r\nDźwięk:\r\n");
    for (i = 0; i < m; i++) {
        char kat[160], w[TEKST + 1];
        if (strncmp(nazwy[i], "card", 4) != 0)
            continue;
        snprintf(kat, sizeof kat, SYS "/class/sound/%s", nazwy[i]);
        p = raport_dopisz(b, n, p, "  karta %s (%s)", nazwy[i] + 4, atrybut(kat, "id", w, sizeof w));
        snprintf(kat, sizeof kat, SYS "/class/sound/%s/device", nazwy[i]);
        p = z_sterownikiem(b, n, p, kat);
    }
    /* 0.25.6: the PCM nodes (p: playback, c: recording) — which the sound service could get (nadzorca dzwiek.c) */
    for (i = 0; i < m; i++)
        if (strncmp(nazwy[i], "pcmC", 4) == 0)
            p = raport_dopisz(b, n, p, "  węzeł %s\r\n", nazwy[i]);
    m = wpisy(SYS "/bus/hdaudio/devices", nazwy, 512);
    for (i = 0; i < m; i++) {
        char kat[160], v[16], s[16], pr[TEKST + 1], c[TEKST + 1], r[16], ctrl[16];
        snprintf(kat, sizeof kat, SYS "/bus/hdaudio/devices/%s", nazwy[i]);
        atrybut(kat, "vendor_id", v, sizeof v), atrybut(kat, "subsystem_id", s, sizeof s);
        atrybut(kat, "vendor_name", pr, sizeof pr), atrybut(kat, "chip_name", c, sizeof c);
        atrybut(kat, "power/runtime_status", r, sizeof r), atrybut(kat, "power/control", ctrl, sizeof ctrl);
        p = raport_dopisz(b, n, p, "  kodek %s: %s (%s) %s %s", nazwy[i], v, s, pr, c);
        if (r[0])
            p = raport_dopisz(b, n, p, ", zasilanie %s (%s)", r, ctrl[0] ? ctrl : "?");
        p = z_sterownikiem(b, n, p, kat);
    }
    return brak(b, n, p, p0);
}

/* The connected screens (DRM connectors): the preferred mode, the size from EDID and the scale the automat gives them
 * (ADR 0089 D2: the owner sees it on every laptop before it is switched on). The size as DRM gives it to ekran: EDID's
 * centimetres × 10. */
static size_t ekrany(char *b, size_t n, size_t p)
{
    int i, m = wpisy(SYS "/class/drm", nazwy, 512);
    size_t p0 = p = raport_dopisz(b, n, p, "\r\nEkrany:\r\n");
    for (i = 0; i < m; i++) {
        char kat[160], st[16], tryb[24], edid[260];
        unsigned szer = 0, wys = 0, mm_szer = 0, mm_wys = 0;
        uint32_t ppi;
        int procent;
        snprintf(kat, sizeof kat, SYS "/class/drm/%s", nazwy[i]);
        if (strncmp(nazwy[i], "card", 4) != 0 || strchr(nazwy[i], '-') == NULL ||
            strcmp(atrybut(kat, "status", st, sizeof st), "connected") != 0)
            continue;
        if (sscanf(atrybut(kat, "modes", tryb, sizeof tryb), "%ux%u", &szer, &wys) != 2)
            szer = wys = 0;
        snprintf(kat, sizeof kat, SYS "/class/drm/%s/edid", nazwy[i]);
        if (k1_czytaj_plik(AT_FDCWD, kat, edid, sizeof edid) >= 128) {
            mm_szer = (unsigned char)edid[21] * 10u;
            mm_wys = (unsigned char)edid[22] * 10u;
        }
        procent = k1_skala_auto(szer, wys, mm_szer, mm_wys, &ppi);
        p = raport_dopisz(b, n, p, "  %s: %ux%u, %u × %u mm — skala automatyczna: %d %%", nazwy[i], szer, wys, mm_szer,
                          mm_wys, procent);
        p = ppi != 0 ? raport_dopisz(b, n, p, " (%u ppi)\r\n", ppi)
                     : raport_dopisz(b, n, p, " (bez wiarygodnych wymiarów)\r\n");
    }
    return brak(b, n, p, p0);
}

/* The map of the disks as the writing program read it last (inst_mapa.c): kinds and sizes. */
static size_t mapa(char *b, size_t n, size_t p)
{
    static const char *const stany[] = { "nie przeczytany", "pusty", "GPT", "stara tablica MBR", "uszkodzona tablica" };
    const struct k1_mapa *m = inst_mapa_ostatnia();
    int i, j;
    p = raport_dopisz(b, n, p, "\r\nMapa dysków (rodzaje i rozmiary):\r\n");
    if (m == NULL)
        return raport_dopisz(b, n, p, "  program zapisujący jej nie przeczytał\r\n");
    for (i = 0; i < m->n; i++) {
        const struct k1_mapa_dysk *d = &m->d[i];
        p = raport_dopisz(b, n, p, "  dysk %d: %llu MiB, sektor %u B, %s%s%s\r\n", i + 1,
                          (unsigned long long)k1_mapa_mib(d->sektory, d->sektor), (unsigned)d->sektor, stany[d->stan],
                          d->flagi & K1_MAPA_FL_KOPIA ? ", jedna kopia tablicy uszkodzona" : "",
                          d->flagi & K1_MAPA_FL_WIECEJ ? ", więcej części niż w mapie" : "");
        for (j = 0; j < d->n; j++) {
            const struct k1_mapa_czesc *c = &d->c[j];
            p = raport_dopisz(b, n, p, "    %s: %llu MiB od %llu MiB%s\r\n", k1_mapa_nazwa(c->rodzaj),
                              (unsigned long long)k1_mapa_mib(c->dl, d->sektor),
                              (unsigned long long)k1_mapa_mib(c->od, d->sektor),
                              c->flagi & K1_CZ_FL_BITLOCKER ? ", BitLocker" : "");
        }
    }
    return p;
}

#ifndef SYS_syslog
#define SYS_syslog 103
#endif

static size_t rfkill_sekcja(char *b, size_t n, size_t p)
{
    int i, m = wpisy(SYS "/class/rfkill", nazwy, 512);
    size_t p0 = p = raport_dopisz(b, n, p, "\r\nPrzełączniki radia (rfkill):\r\n");
    for (i = 0; i < m; i++) {
        char kat[160], nazwa[TEKST + 1], typ[24], twardy[8], miekki[8];
        snprintf(kat, sizeof kat, SYS "/class/rfkill/%s", nazwy[i]);
        atrybut(kat, "name", nazwa, sizeof nazwa);
        atrybut(kat, "type", typ, sizeof typ);
        atrybut(kat, "hard", twardy, sizeof twardy);
        atrybut(kat, "soft", miekki, sizeof miekki);
        p = raport_dopisz(b, n, p, "  %s (%s, %s): hard=%s, soft=%s\r\n", nazwy[i], nazwa, typ,
                          twardy[0] ? twardy : "?", miekki[0] ? miekki : "?");
    }
    return brak(b, n, p, p0);
}

static int pasuje_slowo(const char *linia)
{
    static const char *const slowa[] = {
        "mt79", "mt76", "iwlwifi", "rtw8", "ath10k", "ath9k", "e1000", "r8169",
        "amdgpu", "i915", "drm", "rfkill", "D3cold", "ACPI Error", "firmware", "pci ",
        "snd_hda", "hdaudio", "CORB", "RIRB", "conexant", "realtek",
    };
    for (size_t i = 0; i < N(slowa); i++)
        if (strstr(linia, slowa[i]) != NULL)
            return 1;
    return 0;
}

static int jest_hex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/* Replaces MAC addresses (xx:xx:xx:xx:xx:xx) and IPv4 quads so invariant 8 holds. */
static void oczysc_linie_jadra(const char *in, size_t len, char *out, size_t maks)
{
    size_t i = 0, o = 0;
    while (i < len && o + 1 < maks && o < 160) {
        if (i + 17 <= len && jest_hex(in[i]) && jest_hex(in[i + 1]) && in[i + 2] == ':' &&
            jest_hex(in[i + 3]) && jest_hex(in[i + 4]) && in[i + 5] == ':' &&
            jest_hex(in[i + 6]) && jest_hex(in[i + 7]) && in[i + 8] == ':' &&
            jest_hex(in[i + 9]) && jest_hex(in[i + 10]) && in[i + 11] == ':' &&
            jest_hex(in[i + 12]) && jest_hex(in[i + 13]) && in[i + 14] == ':' &&
            jest_hex(in[i + 15]) && jest_hex(in[i + 16])) {
            int r = snprintf(out + o, maks - o, "[mac]");
            if (r > 0)
                o += (size_t)r < maks - o ? (size_t)r : maks - o - 1;
            i += 17;
            continue;
        }
        if (in[i] >= '0' && in[i] <= '9') {
            int k = 0, kropki = 0, ok = 1;
            size_t j = i;
            while (j < len && ((in[j] >= '0' && in[j] <= '9') || in[j] == '.')) {
                if (in[j] == '.') {
                    if (k == 0 || k > 3)
                        ok = 0;
                    kropki++, k = 0;
                } else {
                    k++;
                }
                j++;
            }
            if (ok && kropki == 3 && k >= 1 && k <= 3 && (i == 0 || (in[i - 1] != '.' && !(in[i - 1] >= '0' && in[i - 1] <= '9')))) {
                int r = snprintf(out + o, maks - o, "[ip]");
                if (r > 0)
                    o += (size_t)r < maks - o ? (size_t)r : maks - o - 1;
                i = j;
                continue;
            }
        }
        out[o++] = (unsigned char)in[i] >= 0x20 && (unsigned char)in[i] < 0x7f ? in[i] : '?';
        i++;
    }
    out[o] = '\0';
}

static size_t dmesg_sprzet(char *b, size_t n, size_t p)
{
    static char buf[65536];
    static char linie[40][168];
    long dl = syscall(SYS_syslog, 3, buf, (int)(sizeof buf - 1));
    int start = 0, ile = 0, i;
    size_t p0 = p = raport_dopisz(b, n, p, "\r\nKomunikaty jądra (sprzęt i sterowniki):\r\n");
    if (dl <= 0)
        return raport_dopisz(b, n, p, "  niedostępne\r\n");
    buf[dl] = '\0';
    for (char *lin = buf; lin && *lin; ) {
        char *kon = strchr(lin, '\n'), temp[256];
        size_t l = kon ? (size_t)(kon - lin) : strlen(lin);
        size_t cp = l < sizeof temp - 1 ? l : sizeof temp - 1;
        memcpy(temp, lin, cp);
        temp[cp] = '\0';
        if (pasuje_slowo(temp)) {
            int slot = (start + ile) % 40;
            oczysc_linie_jadra(temp, cp, linie[slot], sizeof linie[slot]);
            if (ile < 40)
                ile++;
            else
                start = (start + 1) % 40;
        }
        lin = kon ? kon + 1 : NULL;
    }
    for (i = 0; i < ile; i++)
        p = raport_dopisz(b, n, p, "  %s\r\n", linie[(start + i) % 40]);
    return brak(b, n, p, p0);
}

size_t raport_sprzet(char *b, size_t n, size_t p)
{
    p = raport_dopisz(b, n, p, "\r\nSprzęt\r\n------\r\n");
    p = model(b, n, p);
    p = pci(b, n, p);
    p = usb(b, n, p);
    p = acpi(b, n, p);
    p = i2c(b, n, p);
    p = wejscie_dzwiek(b, n, p);
    p = rfkill_sekcja(b, n, p);
    p = ekrany(b, n, p);
    p = mapa(b, n, p);
    return dmesg_sprzet(b, n, p);
}
