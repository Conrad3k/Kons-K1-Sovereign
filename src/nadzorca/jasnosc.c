/* K1 nadzorca — the screen's backlight for ekran (0.23.0, ADR 0092). Part of nadzorca (see main.c).
 *
 * The screen's brightness is a file of the kernel's backlight class: class/backlight/<name>/brightness. K1 mounts
 * sysfs read only (init), so every service sees it read only; nadzorca opens the one file for writing through its own
 * writable clone of the mount (sysfs_zapis: klatka_nadzorcy.c). ekran, the only owner of the picture, gets that fd with
 * the backlight's levels on its control channel (PODSWIETLENIE) — it writes a level as decimal text and has no path to
 * anything else.
 * Which backlight: the pure rule k1_podsw_lepszy (firmware, platform, raw; then the name).
 *
 * The test image with the disk-mark "k1-test-opis-jasnosc" (QEMU has no backlight; scripts/test-jasnosc.sh): ekran
 * gets a memfd as the brightness file instead, 1000 levels, now at 400. */
#include "nadzorca.h"

#include "k1_jasnosc.h"

#define PODSW SYS "/class/backlight"
#define ZNAK_JASNOSCI "k1-test-opis-jasnosc"

struct podswietlenie {
    char nazwa[64];
    enum k1_podsw_rodzaj rodzaj;
    int32_t maks, poziom;
};

static int32_t liczba(const char *nazwa, const char *plik, int32_t gora)
{
    char p[160], b[24];
    long v;
    snprintf(p, sizeof p, PODSW "/%s/%s", nazwa, plik);
    if (k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) <= 0)
        return -1;
    v = strtol(b, NULL, 10);
    return v >= 0 && v <= gora ? (int32_t)v : -1;
}

/* The backlight to drive (k1_podsw_lepszy), with its levels; 0 or -1 when there is none. */
static int wybierz(struct podswietlenie *w)
{
    DIR *d = opendir(PODSW);
    struct dirent *de;
    memset(w, 0, sizeof *w);
    if (d == NULL)
        return -1;
    while ((de = readdir(d)) != NULL) {
        char p[160], typ[24];
        enum k1_podsw_rodzaj r;
        int32_t maks, poziom;
        if (de->d_name[0] == '.' || strlen(de->d_name) >= sizeof w->nazwa)
            continue;
        snprintf(p, sizeof p, PODSW "/%s/type", de->d_name);
        r = k1_czytaj_plik(AT_FDCWD, p, typ, sizeof typ) > 0 ? k1_podsw_rodzaj(typ) : K1_PODSW_NIEZNANY;
        maks = liczba(de->d_name, "max_brightness", K1_PODSW_MAKS);
        poziom = liczba(de->d_name, "brightness", K1_PODSW_MAKS);
        if (maks < 1 || poziom < 0 || !k1_podsw_lepszy(r, de->d_name, w->rodzaj, w->nazwa))
            continue;
        snprintf(w->nazwa, sizeof w->nazwa, "%s", de->d_name);
        w->rodzaj = r;
        w->maks = maks;
        w->poziom = poziom > maks ? maks : poziom;
    }
    closedir(d);
    return w->rodzaj != K1_PODSW_NIEZNANY ? 0 : -1;
}

/* The backlight's "brightness" for writing. */
static int otworz_do_zapisu(const char *nazwa)
{
    char p[96];
    int fd;
    snprintf(p, sizeof p, "class/backlight/%s/brightness", nazwa); /* <name>: a link to the device */
    if ((fd = openat(sysfs_zapis, p, O_WRONLY | O_CLOEXEC | O_NOFOLLOW)) < 0)
        k1_log(TAG, "jasność: otwarcie: %s", strerror(errno));
    return fd;
}

/* The fake backlight of the test (QEMU has none). */
static int testowe(struct podswietlenie *w)
{
    if (access(TEST, X_OK) != 0 || !dysk_ze_znakiem(ZNAK_JASNOSCI))
        return -1;
    snprintf(w->nazwa, sizeof w->nazwa, "test");
    w->rodzaj = K1_PODSW_RAW;
    w->maks = 1000;
    w->poziom = 400;
    return k1_memfd_nowy("k1-podswietlenie");
}

static int wyslano_podsw;

/* ekran started: its backlight, when the screen has one. A screen without (a desktop monitor, QEMU) — nothing: ekran
 * says "no backlight" (K1_UST_JASNOSC 0) and nobody shows a brightness. */
void jasnosc_dla_ekranu(void)
{
    struct podswietlenie w;
    struct k1_komunikat k;
    int fd = testowe(&w);
    wyslano_podsw = 0;
    if (fd < 0) {
        if (wybierz(&w) != 0) {
            k1_log(TAG, "jasność: brak podświetlenia ekranu");
            return;
        }
        fd = otworz_do_zapisu(w.nazwa);
    }
    if (fd < 0)
        return;
    k = k1_komunikat_nowy(K1_KOM_PODSWIETLENIE, 0, w.maks, w.poziom, 0, 0, 0);
    if (do_ekranu_fd() < 0 || k1_kanal_wyslij(do_ekranu_fd(), &k, sizeof k, fd) != 0)
        k1_log(TAG, "jasność: przekazanie do ekranu: %s", strerror(errno));
    else { /* the name is the kernel's (acpi_video0, intel_backlight, amdgpu_bl1…): nothing of the user's */
        wyslano_podsw = 1;
        k1_log(TAG, "jasność: podświetlenie %s (%d poziomów, teraz %d)", w.nazwa, (int)w.maks, (int)w.poziom);
    }
    close(fd);
}

/* 0.25.12 (#123): if amdgpu_bl* registered after simpledrm handoff, send it to ekran once it appears. */
void jasnosc_sprawdz_pozno(void)
{
    if (!wyslano_podsw && do_ekranu_fd() >= 0)
        jasnosc_dla_ekranu();
}
