/* K1 — host test of where an application's package comes from (0.32.6, ADR 0132): the list of a maker's own APT repository
 * (src/strefa/gosc/aplikacja_spis.c) — the row's package among others, the newest of several versions in Debian's order,
 * and NEGATIVE: every field missing, twice or not what it should be, a path out of the repository; and the addresses of
 * aplikacja_zrodlo.c — which hosts may give a package, the version in a redirection, the address made from the list. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "aplikacja.h"
#include "k1_test_host.h"

void loguj(const char *f, ...); /* aplikacja_zrodlo.c takes it from the rest of gosc */
void loguj(const char *f, ...)
{
    (void)f;
}

#define SUMA "20f327441d11b202c82e65b69ec990ef631eb66605da15f41076c049acb718e4"
#define WPIS(wersja, plik, rozmiar, suma)                                                                               \
    "Package: spotify-client\nArchitecture: amd64\nVersion: " wersja "\nPriority: extra\nSection: sound\nFilename: " plik \
    "\nSize: " rozmiar "\nSHA256: " suma "\nDescription: Spotify streaming music client\n The leading music service.\n\n"
#define PLIK "pool/non-free/s/spotify-client/spotify-client_1.3.4.258.gc60b10b0946a_amd64.deb"
#define DOBRY WPIS("1:1.3.4.258.gc60b10b0946a", PLIK, "179241028", SUMA)

static struct spis_paczka w;
static int spis(const char *b)
{
    memset(&w, 0, sizeof w);
    return spis_najnowsza(b, strlen(b), "spotify-client", &w);
}

static void dobre(void)
{
    static const char inny[] = "Package: spotify-client-qt\nArchitecture: amd64\nVersion: 9.9\nFilename: x\n\n"
                               "Package: spotify-client\nArchitecture: i386\nVersion: 2:9.9\nFilename: y\n\n";
    char b[4096];
    EXPECT(spis(DOBRY) == 1);
    EXPECT(strcmp(w.wersja, "1.3.4.258.gc60b10b0946a") == 0 && strcmp(w.plik, PLIK) == 0 && w.rozmiar == 179241028);
    EXPECT(w.suma[0] == 0x20 && w.suma[1] == 0xf3 && w.suma[31] == 0xe4);
    snprintf(b, sizeof b, "%s%s", inny, DOBRY); /* others are skipped, whatever they have */
    EXPECT(spis(b) == 1 && w.rozmiar == 179241028);
    snprintf(b, sizeof b, "\n\n%s", DOBRY);
    b[strlen(b) - 2] = '\0'; /* no empty line and no end of line after the last entry */
    EXPECT(spis(b) == 1);
    /* the newest, wherever it is */
    snprintf(b, sizeof b, "%s%s%s", WPIS("1:1.3.4", "a.deb", "1", SUMA), WPIS("1:1.3.10", "b.deb", "2", SUMA),
             WPIS("1:1.3.9", "c.deb", "3", SUMA));
    EXPECT(spis(b) == 1 && strcmp(w.wersja, "1.3.10") == 0 && strcmp(w.plik, "b.deb") == 0 && w.rozmiar == 2);
    snprintf(b, sizeof b, "%s%s", WPIS("1:1.0", "a.deb", "1", SUMA), WPIS("2.0", "b.deb", "2", SUMA));
    EXPECT(spis(b) == 1 && strcmp(w.wersja, "1.0") == 0); /* the epoch goes first */
}

static void zle(void)
{
    static const char *const zle[] = {
        "", "\n", "Package: spotify-client", "Package: spotify-client\nArchitecture: amd64\n\n",
        WPIS("", PLIK, "1", SUMA), WPIS("x1", PLIK, "1", SUMA), WPIS("1 2", PLIK, "1", SUMA), WPIS("a:1", PLIK, "1", SUMA),
        WPIS(":1", PLIK, "1", SUMA), WPIS("1/2", PLIK, "1", SUMA),
        WPIS("1.23456789012345678901234567890123456789012345", PLIK, "1", SUMA),
        WPIS("1", "", "1", SUMA), WPIS("1", "/a.deb", "1", SUMA), WPIS("1", "../a.deb", "1", SUMA),
        WPIS("1", "a/../b.deb", "1", SUMA), WPIS("1", "a//b.deb", "1", SUMA), WPIS("1", "a/.b.deb", "1", SUMA),
        WPIS("1", "a b.deb", "1", SUMA), WPIS("1", "a.deb?x", "1", SUMA), WPIS("1", "a%2e.deb", "1", SUMA),
        WPIS("1", "a@b.deb", "1", SUMA), WPIS("1", "a.rpm", "1", SUMA), WPIS("1", ".deb", "1", SUMA),
        WPIS("1", PLIK, "", SUMA), WPIS("1", PLIK, "0", SUMA), WPIS("1", PLIK, "-1", SUMA), WPIS("1", PLIK, "1x", SUMA),
        WPIS("1", PLIK, "1234567890123", SUMA), WPIS("1", PLIK, "1", ""), WPIS("1", PLIK, "1", "20f3"),
        WPIS("1", PLIK, "1", "20F327441d11b202c82e65b69ec990ef631eb66605da15f41076c049acb718e4"),
        WPIS("1", PLIK, "1", SUMA "00"),
        "Version: 1\n" DOBRY,                   /* a field twice */
        DOBRY WPIS("2", "../x.deb", "1", SUMA), /* one bad entry: none at all */
    };
    for (size_t i = 0; i < sizeof zle / sizeof zle[0]; i++) {
        if (spis(zle[i]) != 0)
            fprintf(stderr, "  (zły spis %zu przyjęty)\n", i);
        EXPECT(spis(zle[i]) == 0);
    }
    EXPECT(spis_najnowsza(DOBRY, SPIS_BAJTOW + 1, "spotify-client", &w) == 0); /* too long: not even looked at */
    EXPECT(spis_najnowsza(DOBRY, sizeof DOBRY - 1, "spotify", &w) == 0);       /* the whole name only */
}

static void wersje(void)
{
    /* dpkg --compare-versions says the same (each less than the next) */
    static const char *const rosnaco[] = { "1.0~~", "1.0~", "1.0~rc1", "1.0", "1.0-1", "1.0-1+b1", "1.0a", "1.0+x", "1.0.1",
                                           "1.2", "1.10", "2-1", "2-1.1", "10", "1:0.5", "1:1.3.4.257.g95", "1:1.3.4.258.gc60",
                                           "1:1.3.5", "2:0" };
    for (int i = 0; i < (int)(sizeof rosnaco / sizeof rosnaco[0]); i++)
        for (int j = 0; j < (int)(sizeof rosnaco / sizeof rosnaco[0]); j++) {
            int r = spis_porownaj(rosnaco[i], rosnaco[j]);
            EXPECT((r < 0) == (i < j) && (r > 0) == (i > j));
        }
    EXPECT(spis_porownaj("0:1.0", "1.0") == 0 && spis_porownaj("1.01", "1.1") == 0 && spis_porownaj("1.0-0", "1.0") == 0);
    EXPECT(spis_wersja_dobra("1.3.4.258.gc60b10b0946a", 40) && !spis_wersja_dobra("g1", 40) && !spis_wersja_dobra("", 40) &&
           !spis_wersja_dobra("1.2.3", 4) && !spis_wersja_dobra("1/2", 40) && !spis_wersja_dobra("1 2", 40));
}

static void adresy(void)
{
    const struct apl_paczka *s = apl_paczka("spotify"), *d = apl_paczka("discord");
    char a[APL_ADRES_MAKS], dlugi[600], ww[APL_WERSJA_MAKS + 1];
    EXPECT(s != NULL && d != NULL && apl_paczka("libreoffice") == NULL);
    if (s == NULL || d == NULL)
        return;
    EXPECT(apl_adres_z_repo(s, PLIK, 0, a) && strcmp(a, "https://repository.spotify.com/" PLIK) == 0);
    EXPECT(apl_adres_z_repo(s, PLIK, 1, a) && strcmp(a, "https://10.0.2.2:8443/spotify/" PLIK) == 0);
    EXPECT(!apl_adres_z_repo(d, PLIK, 0, a)); /* a row with no repository */
    memset(dlugi, 'a', sizeof dlugi - 1);
    dlugi[sizeof dlugi - 1] = '\0';
    EXPECT(!apl_adres_z_repo(s, dlugi, 0, a));
    EXPECT(apl_adres_dobry(d, "https://stable.dl2.discordapp.net/x", 0) && apl_adres_dobry(d, "https://discord.com/x", 0));
    EXPECT(!apl_adres_dobry(d, "http://discord.com/x", 0) && !apl_adres_dobry(d, "https://zlydiscord.com/x", 0) &&
           !apl_adres_dobry(d, "https://discord.com.zly.pl/x", 0) && !apl_adres_dobry(d, "https://discord.com:444/x", 0) &&
           !apl_adres_dobry(d, "https://x@discord.com/x", 0) && !apl_adres_dobry(d, "https://discord.com", 0) &&
           !apl_adres_dobry(s, "https://discord.com/x", 0) && !apl_adres_dobry(d, "https://10.0.2.2:8443/x", 0));
    EXPECT(apl_wersja_z_adresu(d, "https://stable.dl2.discordapp.net/distro/app/stable/linux/x64/1.0.177/Discord.tar.gz", ww) &&
           strcmp(ww, "1.0.177") == 0);
    EXPECT(!apl_wersja_z_adresu(d, "https://discord.com/latest/Discord.tar.gz", ww) &&
           !apl_wersja_z_adresu(d, "https://discord.com/1.0/inny.tar.gz", ww) &&
           !apl_wersja_z_adresu(d, "https://discord.com/../Discord.tar.gz", ww));
}

int main(void)
{
    dobre();
    zle();
    wersje();
    adresy();
    return K1_TEST_KONIEC("test_aplikacja_spis");
}
