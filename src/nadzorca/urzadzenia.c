/* K1 nadzorca — devices: graphics card, the data partition (K1-DANE), kernel device events; the input devices — wejscia.c.
 * Part of nadzorca (see main.c). */
#include "nadzorca.h"

#include "k1_karty.h"

#include <sys/sysmacros.h>

int karta_ekranu_nr = -1; /* N of drm/cardN given to ekran (fast graphics prefers it: karta.c, ADR 0080), -1 none */
static unsigned long long bez_monitora; /* 0.22.6: cards on which ekran found no monitor (bit = N of drm/cardN) */

/* 0.22.6: a service ended (its wait status); ekran with K1_EKRAN_BEZ_MONITORA — its next start gets another card, if any. */
void karta_bez_monitora(int profil, int status)
{
    if (profil == K1_PROFIL_EKRAN && WIFEXITED(status) && WEXITSTATUS(status) == K1_EKRAN_BEZ_MONITORA && karta_ekranu_nr >= 0 && karta_ekranu_nr < 64) {
        bez_monitora |= 1ull << karta_ekranu_nr;
        k1_log(TAG, "karta ekranu: card%d bez monitora — następnym razem inna karta", karta_ekranu_nr);
    }
}

/* Cards without a monitor rank lowest; once every card was tried, all of them count again. */
static void pomin_bez_monitora(struct k1_karta_obrazu *k, int n)
{
    int i, wszystkie = n > 0;
    for (i = 0; i < n; i++)
        if (!(bez_monitora >> k[i].nr & 1))
            wszystkie = 0;
    if (wszystkie)
        bez_monitora = 0;
    for (i = 0; i < n; i++)
        if (bez_monitora >> k[i].nr & 1)
            k[i].zlacza = k[i].podlaczony = k[i].wbudowany = k[i].startu = 0;
}

/* 0.25.0: the address of the start's picture (k1_obraz_startu), read once: boot_params do not change. 0: none. */
static unsigned long long obraz_startu(void)
{
    static int czytano;
    static unsigned long long a;
    unsigned char bp[0x41]; /* its screen_info (0x40 B) and the end mark of k1_czytaj_plik */
    ssize_t n;
    if (czytano++)
        return a;
    n = k1_czytaj_plik(AT_FDCWD, SYS "/kernel/boot_params/data", (char *)bp, sizeof bp);
    a = n > 0 ? k1_obraz_startu(bp, (unsigned long)n) : 0;
    return a;
}

/* 1: the start's picture lies in one of card N's windows (its PCI device's "resource"). */
static int karta_startu(int nr)
{
    char s[96], z[1536]; /* a device's 13 windows, 57 characters each */
    unsigned long long a = obraz_startu();
    if (a == 0)
        return 0;
    snprintf(s, sizeof s, SYS "/class/drm/card%d/device/resource", nr);
    return k1_czytaj_plik(AT_FDCWD, s, z, sizeof z) > 0 && k1_okno_obejmuje(z, a);
}

/* The graphics cards of sysfs class drm: each cardN and its connectors cardN-<type>-<i> with their status (cached by
 * the driver — reading it wakes no card). The number of cards (at most `maks`). */
static int zbierz_karty(struct k1_karta_obrazu *k, int maks)
{
    DIR *d = opendir(SYS "/class/drm");
    struct dirent *e;
    int n = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char s[320], st[16] = "";
        const char *zl;
        int nr, i;
        if (strncmp(e->d_name, "card", 4) != 0 || e->d_name[4] < '0' || e->d_name[4] > '9')
            continue;
        nr = (int)strtol(e->d_name + 4, NULL, 10);
        zl = strchr(e->d_name, '-');
        for (i = 0; i < n && k[i].nr != nr; i++)
            ;
        if (i == n) {
            if (n == maks || nr > 63)
                continue;
            memset(&k[n++], 0, sizeof k[0]);
            k[i].nr = nr;
        }
        if (zl == NULL)
            continue;
        k[i].zlacza++;
        snprintf(s, sizeof s, SYS "/class/drm/%s/status", e->d_name);
        if (k1_czytaj_plik(AT_FDCWD, s, st, sizeof st - 1) > 0 && strncmp(st, "connected", 9) == 0) {
            k[i].podlaczony = 1;
            k[i].wbudowany |= k1_zlacze_wbudowane(zl + 1);
        }
    }
    if (d != NULL)
        closedir(d);
    for (int i = 0; i < n; i++)
        k[i].startu = karta_startu(k[i].nr);
    return n;
}

/* The card node for ekran (0.14.8 step 3, ADR 0077 T7): the card the laptop's own screen is on (k1_karta_ekranu) — with
 * two cards the first is often the Radeon with nothing connected. `z_ekranem`: only a card with a screen on it (or the
 * start's picture) will do — the other one may still be starting. -1: none now; ekran's start asks again. */
int otworz_karte(int z_ekranem)
{
    struct k1_karta_obrazu k[8];
    char sciezka[64], cel[96] = "?";
    const char *ster;
    int n = zbierz_karty(k, 8), j, fd;
    ssize_t m;
    pomin_bez_monitora(k, n);
    j = k1_karta_ekranu(k, n);
    if (j < 0 || (z_ekranem && !k[j].podlaczony && !k[j].startu))
        return -1;
    snprintf(sciezka, sizeof sciezka, SYS "/class/drm/card%d/device/driver", k[j].nr);
    m = readlink(sciezka, cel, sizeof cel - 1);
    cel[m > 0 ? m : 1] = '\0';
    ster = strrchr(cel, '/') != NULL ? strrchr(cel, '/') + 1 : cel;
    snprintf(sciezka, sizeof sciezka, DEV "/dri/card%d", k[j].nr);
    fd = open(sciezka, O_RDWR | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0)
        return -1;
    karta_ekranu_nr = k[j].nr;
    k1_log(TAG, "karta ekranu: card%d (%s)%s%s; kart graficznych: %d", k[j].nr, ster,
           k[j].wbudowany ? ", z ekranem laptopa" : k[j].podlaczony ? ", z ekranem" : "",
           k[j].startu ? ", z obrazem startu" : "", n);
    return fd;
}

/* Two internal disks with K1 (0.14.8 step 2, ADR 0076): the K1-DANE of the disk this start came from (BootCurrent →
 * its entry's partition, efi_dysk_startu) into w[0]. 0, or -1: the start's disk unknown or none of them. */
static int dane_startu(char (*w)[32], int n)
{
    struct k1_czesc c;
    char dysk[32];
    int i;
    if (efi_dysk_startu(dysk) != 0)
        return -1;
    for (i = 0; i < n; i++)
        if (k1_czesc_opis(SYS, w[i], &c) == 0 && strcmp(c.dysk, dysk) == 0) {
            memmove(w[0], w[i], sizeof w[0]);
            return 0;
        }
    return -1;
}

/* The stick's K1-DANE although there is one on an internal disk: that one could not be opened (0.22.4, ADR 0091), or
 * this is the stick's first start, with the welcome screen (0.28.5, ADR 0106) */
static int dane_pendrive;

/* Whether this start came from a K1 stick: the disk of BootCurrent's entry; an entry without a partition — the media
 * that started this very build (ratunek.c: only the sticks when the entry is a USB one) are all sticks. With the same
 * build on the disk and a firmware that says neither there is no telling: no. */
int start_z_pendrive(void)
{
    char dysk[32];
    const char *nazwa;
    struct k1_efi e;
    int i, r, usb = 0;
    if (efi_dysk_startu(dysk) == 0)
        return k1_dysk_wymienny(SYS, dysk);
    for (i = 0; (r = ratunek_nosnik(i, &e, &nazwa)) >= 0; i++) {
        if (!k1_dysk_wymienny(SYS, nazwa))
            return 0;
        usb = 1;
    }
    return usb;
}

/* The K1-DANE partitions: the internal ones into wew (*wewn of them), the first on a USB stick into usb (*usbn of
 * them); the number of all. */
static int zbierz_dane(char (*wew)[32], int *wewn, char usb[32], int *usbn)
{
    DIR *d = opendir(SYS "/class/block");
    struct dirent *de;
    int ile = 0;
    *wewn = *usbn = 0;
    usb[0] = '\0';
    while (d != NULL && (de = readdir(d)) != NULL) {
        char sciezka[320], buf[512], dev[32];
        const char *p;
        if (de->d_name[0] == '.')
            continue;
        snprintf(sciezka, sizeof sciezka, SYS "/class/block/%s/uevent", de->d_name);
        if (k1_czytaj_plik(AT_FDCWD, sciezka, buf, sizeof buf) < 0 || strstr(buf, "\nPARTNAME=K1-DANE\n") == NULL)
            continue;
        p = strstr(buf, "DEVNAME=");
        if (p == NULL)
            continue;
        p += strlen("DEVNAME=");
        if (strcspn(p, "\n") >= 32 || strchr(p, '/') != NULL)
            continue;
        snprintf(dev, sizeof dev, "%.*s", (int)strcspn(p, "\n"), p);
        if (!k1_dysk_wymienny(SYS, dev)) {
            if (*wewn < K1_DYSKI_MAKS)
                snprintf(wew[(*wewn)++], 32, "%s", dev);
        } else if ((*usbn)++ == 0) {
            snprintf(usb, 32, "%s", dev);
        }
        ile++;
    }
    if (d != NULL)
        closedir(d);
    return ile;
}

/* skarbiec reports state `stan`: the vault only in memory although it got an internal K1-DANE (damaged, unknown or not
 * openable), K1 started from a stick and the stick has one K1-DANE — 1: skarbiec is to start again with the stick's
 * partition (once per start; the disk's partition stays untouched). */
int dane_z_pendrive(int stan)
{
    char wew[K1_DYSKI_MAKS][32], usb[32];
    int wewn, usbn;
    if (dane_pendrive || stan != K1_SKARB_RAM || skarb_dane[0] == '\0' || k1_dysk_wymienny(SYS, skarb_dane))
        return 0;
    if (zbierz_dane(wew, &wewn, usb, &usbn) < 2 || usbn != 1 || !start_z_pendrive())
        return 0;
    dane_pendrive = 1;
    k1_log(TAG, "K1-DANE na dysku wewnętrznym nie do otwarcia, start z pendrive'a — skarbiec z partycją pendrive'a (%s)",
           usb);
    return 1;
}

void dane_z_dysku(void)
{
    dane_pendrive = 0;
}

int dane_na_dysku(void)
{
    return skarb_dane[0] != '\0' && !k1_dysk_wymienny(SYS, skarb_dane);
}

/* The data partition: a block device partition named "K1-DANE" (GPT, sysfs PARTNAME —
 * block/partitions/core.c part_uevent). Exactly one, or (ADR 0018) exactly one on an internal disk:
 * an installed K1 keeps its data there even when started from a K1 stick (an update), the stick's own
 * partition is then left alone — except on that stick's first start (0.28.5, ADR 0106: powitanie_na_k1) —; two internal
 * ones — the one on the disk this start came from (0.14.8 step 2). Otherwise -1 (*ile = how many were found; errno set if
 * open failed). */
int otworz_partycje_danych(int *ile)
{
    char dev[64] = "", wew[K1_DYSKI_MAKS][32], usb[32];
    int wewn, usbn;
    *ile = 0;
    skarb_dane[0] = '\0';
    if (od_nowa_bez_danych()) { /* 0.10.10 step 1: the disk is being installed anew — skarbiec keeps memory only */
        errno = ENOENT;
        return -1;
    }
    *ile = zbierz_dane(wew, &wewn, usb, &usbn);
    if (!dane_pendrive && wewn == 1 && usbn == 1 && etap_startu() == E_DANE)
        dane_pendrive = powitanie_na_k1(usb);
    if (dane_pendrive && usbn == 1) {
        k1_log(TAG, "K1-DANE z pendrive'a (%s) — partycja na dysku wewnętrznym pominięta", usb);
        snprintf(dev, sizeof dev, "%s", usb);
    } else if (*ile > 1 && (wewn == 1 || dane_startu(wew, wewn) == 0)) {
        k1_log(TAG, "K1-DANE na dysku wewnętrznym (%s) — %s", wew[0],
               wewn == 1 ? "partycja na pendrivie pominięta" : "z dysku, z którego K1 wystartował");
        snprintf(dev, sizeof dev, "%s", wew[0]);
    } else if (*ile != 1) {
        errno = EINVAL;
        return -1;
    } else {
        snprintf(dev, sizeof dev, "%s", wewn == 1 ? wew[0] : usb);
    }
    {
        char sciezka[96];
        int fd;
        snprintf(sciezka, sizeof sciezka, DEV "/%s", dev);
        /* O_EXCL on a block device: nobody else (no mount) may hold it exclusively */
        fd = open(sciezka, O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_EXCL);
        if (fd >= 0)
            snprintf(skarb_dane, sizeof skarb_dane, "%s", dev);
        return fd;
    }
}

/* Is a USB mass storage device bound (sysfs: an interface "2-1:1.0" under the usb-storage driver)?
 * Its disk shows up about a second later (usb-storage waits for the stick to settle). */
static int pamiec_usb_obecna(void)
{
    DIR *d = opendir(SYS "/bus/usb/drivers/usb-storage");
    struct dirent *de;
    int jest = 0;
    while (d != NULL && !jest && (de = readdir(d)) != NULL)
        jest = strchr(de->d_name, ':') != NULL;
    if (d != NULL)
        closedir(d);
    return jest;
}

/* Has every bound USB mass storage interface got its disk already? The disk's sysfs path goes
 * through the interface: /sys/class/block/sda -> ../../devices/.../usb2/2-1/2-1:1.0/host6/.../block/sda
 * (the partitions are read before the disk shows up there: block/genhd.c add_disk). */
static int pamiec_usb_gotowa(void)
{
    DIR *d = opendir(SYS "/bus/usb/drivers/usb-storage");
    struct dirent *de;
    int gotowa = 1;
    while (d != NULL && gotowa && (de = readdir(d)) != NULL) {
        char wzor[300];
        DIR *b;
        struct dirent *be;
        if (strchr(de->d_name, ':') == NULL)
            continue;
        snprintf(wzor, sizeof wzor, "/%s/host", de->d_name);
        gotowa = 0;
        b = opendir(SYS "/class/block");
        while (b != NULL && !gotowa && (be = readdir(b)) != NULL) {
            char sciezka[320], cel[512];
            ssize_t n;
            if (be->d_name[0] == '.')
                continue;
            snprintf(sciezka, sizeof sciezka, SYS "/class/block/%s", be->d_name);
            n = readlink(sciezka, cel, sizeof cel - 1);
            if (n <= 0)
                continue;
            cel[n] = '\0';
            gotowa = strstr(cel, wzor) != NULL;
        }
        if (b != NULL)
            closedir(b);
    }
    if (d != NULL)
        closedir(d);
    return gotowa;
}

/* Wait for the data partition after boot: until 3 s (USB devices are still being found), and while
 * a USB stick is bound but its disk is not there yet, until 15 s (booting from the K1 stick: its
 * K1-DANE partition appears ~1 s after the stick). A stick without K1-DANE (e.g. the ISO written to
 * it) does not hold the boot up: its disk is there, so we stop. A K1-DANE found later is still
 * picked up (szukaj_pozno). */
int czekaj_na_dane(double od_startu)
{
    return od_startu < 3.0 || (od_startu < 15.0 && pamiec_usb_obecna() && !pamiec_usb_gotowa());
}

double od_startu_systemu(void)
{
    struct timespec t;
    clock_gettime(CLOCK_BOOTTIME, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

/* A disk whose serial number starts with `znak` (the disk-marks of the QEMU tests: "k1-test-…"). */
int dysk_ze_znakiem(const char *znak)
{
    char p[96], b[32];
    DIR *d;
    struct dirent *de;
    int jest = 0;
    if ((d = opendir(SYS "/block")) == NULL)
        return 0;
    while (!jest && (de = readdir(d)) != NULL) {
        snprintf(p, sizeof p, SYS "/block/%.40s/serial", de->d_name);
        jest = de->d_name[0] != '.' && k1_czytaj_plik(AT_FDCWD, p, b, sizeof b) > 0 && strncmp(b, znak, strlen(znak)) == 0;
    }
    closedir(d);
    return jest;
}

/* 1: the test copy (k1-test.efi, bzImage of the tests: the kernel's console on the serial port; the release has
 * console=ttynull — ADR 0059). Read once. */
int kopia_testowa(void)
{
    static int wynik = -1;
    char b[64];
    if (wynik < 0)
        wynik = k1_czytaj_plik(AT_FDCWD, SYS "/class/tty/console/active", b, sizeof b) > 0 && strstr(b, "ttyS") != NULL;
    return wynik;
}

/* 1: K1 as it is released — one file, k1.efi, with the core inside (not the kernel of the tests with the core on a disk): the
 * built-in core lies on a loop device under its dm-verity. The command line says it too, but /proc shows only processes here. */
int rdzen_wbudowany(void)
{
    char p[96];
    struct stat st;
    struct dirent *e;
    DIR *d;
    int jest = 0;
    if (stat("/rdzen", &st) != 0)
        return 0;
    snprintf(p, sizeof p, SYS "/dev/block/%u:%u/slaves", major(st.st_dev), minor(st.st_dev));
    d = opendir(p);
    while (d != NULL && (e = readdir(d)) != NULL)
        jest |= strncmp(e->d_name, "loop", 4) == 0;
    if (d != NULL)
        closedir(d);
    return jest;
}

/* ---- kernel device events (0.6.0, ADR 0019) ---- */

int uevent_fd = -1;
int uevent_wejscie, uevent_dysk, uevent_zasilanie, uevent_drm, uevent_siec, uevent_podswietlenie, uevent_zalegle;

/* The kernel's uevent multicast group: new and removed input devices, partitions, batteries and
 * chargers arrive at once instead of being looked for every few seconds. The periodic checks stay
 * as a slow fallback (a missed event, a kernel without netlink). */
void uevent_otworz(void)
{
    struct sockaddr_nl a;
    int bufor = 256 * 1024;
    uevent_fd = socket(AF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, NETLINK_KOBJECT_UEVENT);
    if (uevent_fd < 0) {
        k1_log(TAG, "zdarzenia jądra (uevent) niedostępne: %s — sprawdzam urządzenia co %d s", strerror(errno), 2);
        return;
    }
    memset(&a, 0, sizeof a);
    a.nl_family = AF_NETLINK;
    a.nl_groups = 1; /* the kernel's group (udev's is 2: we have no udev) */
    setsockopt(uevent_fd, SOL_SOCKET, SO_RCVBUF, &bufor, sizeof bufor);
    if (bind(uevent_fd, (struct sockaddr *)&a, sizeof a) != 0) {
        k1_log(TAG, "uevent: bind: %s", strerror(errno));
        close(uevent_fd);
        uevent_fd = -1;
        return;
    }
    k1_log(TAG, "zdarzenia jądra (uevent): nasłuchuję");
}

void obsluz_uevent(void)
{
    int i;
    for (i = 0; i < 64 && uevent_fd >= 0; i++) {
        char buf[8192];
        struct sockaddr_nl od;
        struct iovec io = { buf, sizeof buf };
        struct msghdr m;
        struct k1_uevent u;
        ssize_t n;
        memset(&m, 0, sizeof m);
        m.msg_name = &od;
        m.msg_namelen = sizeof od;
        m.msg_iov = &io;
        m.msg_iovlen = 1;
        n = recvmsg(uevent_fd, &m, 0);
        if (n < 0) {
            if (errno == ENOBUFS) /* the queue overflowed: look at everything once */
                uevent_zalegle = 1;
            return;
        }
        /* only the kernel (port 0) — a process could send to the group too (with CAP_NET_ADMIN) */
        if (m.msg_namelen != sizeof od || od.nl_family != AF_NETLINK || od.nl_pid != 0 || (m.msg_flags & MSG_TRUNC) ||
            k1_uevent_parsuj(buf, (size_t)n, &u) != 0)
            continue;
        if (u.akcja == K1_UE_DODANE && u.modalias[0] != '\0')
            ladowacz_modalias(u.modalias);
        if (u.rodzaj == K1_UE_WEJSCIE && strncmp(u.devname, "input/event", 11) == 0 &&
            (u.akcja == K1_UE_DODANE || u.akcja == K1_UE_USUNIETE))
            uevent_wejscie = 1;
        else if (u.rodzaj == K1_UE_DYSK && (u.akcja == K1_UE_DODANE || u.akcja == K1_UE_ZMIANA || u.akcja == K1_UE_USUNIETE))
            uevent_dysk = 1; /* removed too (0.8.6): Pliki learn at once that the stick is gone, not at the next look */
        else if (u.rodzaj == K1_UE_ZASILANIE)
            uevent_zasilanie = 1;
        else if (u.rodzaj == K1_UE_DZWIEK && (u.akcja == K1_UE_DODANE || u.akcja == K1_UE_USUNIETE))
            uevent_dzwiek = 1; /* a sound card's node (dzwiek_karta.c) */
        else if (u.rodzaj == K1_UE_PCI && (u.akcja == K1_UE_DODANE || u.akcja == K1_UE_USUNIETE))
            uevent_drm = uevent_siec = 1; /* #123: a card of either kind came or went */
        else if (u.rodzaj == K1_UE_DRM && u.akcja != K1_UE_ZMIANA) /* a change: a monitor (ekran sees it itself) */
            uevent_drm = 1;
        else if (u.rodzaj == K1_UE_SIEC || u.rodzaj == K1_UE_RFKILL)
            uevent_siec = 1;
        else if (u.rodzaj == K1_UE_USB && (u.akcja == K1_UE_DODANE || u.akcja == K1_UE_USUNIETE)) {
            uevent_siec = 1; /* 0.32.3: a network card without a driver has no event of its own (siec_usb.c) */
            if (u.akcja == K1_UE_DODANE)
                energia_usb_nowe();
        }
        else if (u.rodzaj == K1_UE_PODSWIETLENIE && u.akcja == K1_UE_DODANE)
            uevent_podswietlenie = 1;
    }
}

