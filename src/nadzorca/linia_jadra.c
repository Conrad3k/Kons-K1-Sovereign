/* K1 nadzorca — one line of the kernel's log for the report (linia_jadra.h). */
#include "linia_jadra.h"

#include <ctype.h>
#include <string.h>

int k1_linia_jadra_chciana(const char *in)
{
    static const char *const slowa[] = {
        "mt79", "mt76", "iwlwifi", "rtw8", "ath10k", "ath9k", "e1000", "r8169", /* network */
        "amdgpu", "i915", "[drm", "backlight", "asus",                          /* graphics, the laptop's switches */
        "snd_hda", "hdaudio", "CORB", "RIRB", "conexant", "realtek",            /* sound */
        "rfkill", "D3cold", "ACPI Error", "ACPI BIOS Error", "firmware", "AER:", "not ready",
    };
    for (size_t i = 0; i < sizeof slowa / sizeof slowa[0]; i++)
        if (strstr(in, slowa[i]) != NULL)
            return 1;
    return 0;
}

/* The length of a MAC address ("xx:xx:xx:xx:xx:xx") at `p`, 0: none there. */
static size_t mac(const char *p)
{
    for (int i = 0; i < 17; i++)
        if (i % 3 == 2 ? p[i] != ':' : !isxdigit((unsigned char)p[i]))
            return 0;
    return p[17] == ':' || isxdigit((unsigned char)p[17]) ? 0 : 17;
}

/* The length of an IPv4 address (four numbers of 1 to 3 digits) at `p`, 0: none there. */
static size_t ip(const char *p)
{
    size_t dl = 0;
    for (int i = 0; i < 4; i++) {
        size_t cyfr = strspn(p + dl, "0123456789");
        if (cyfr < 1 || cyfr > 3 || (i < 3 && p[dl + cyfr] != '.'))
            return 0;
        dl += cyfr + (i < 3);
    }
    return p[dl] == '.' && isdigit((unsigned char)p[dl + 1]) ? 0 : dl;
}

void k1_linia_jadra_oczysc(const char *in, char *out, size_t n)
{
    size_t o = 0;
    char poprz = ' ';
    while (*in != '\0' && o + 1 < n) {
        int poczatek = !isalnum((unsigned char)poprz) && poprz != ':' && poprz != '.'; /* a new word: not inside a number */
        size_t m = poczatek ? mac(in) : 0, a = poczatek && !m ? ip(in) : 0;
        if (m || a) {
            const char *co = m ? "[mac]" : "[ip]";
            while (*co != '\0' && o + 1 < n)
                out[o++] = *co++;
            in += m + a;
            poprz = ']';
            continue;
        }
        poprz = *in++;
        out[o++] = (unsigned char)poprz >= 0x20 && (unsigned char)poprz < 0x7f ? poprz : '?';
    }
    out[o] = '\0';
}
