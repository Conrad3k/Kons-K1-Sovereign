/* K1 — in-system test: the scenario of scripts/test-karta-dzwieku.sh — the sound card comes late, goes and comes back.
 *
 * The kernel sets every codec up muted, and its controls appear as the card's last node: a sound service that takes the
 * card a moment too soon plays into a muted card until the next start of K1 (the speakers of the owner's Zephyrus). The
 * boot has that moment once; here it comes many times: the driver lets the card go (sysfs, as nadzorca's rescue does) and
 * takes it again, with a new sound service waiting for it (as at boot) and with the one that had it. After each return the
 * card's own "Master Playback Switch" must be on — read from the card, not from the service. At the end the card stays
 * without its driver: nadzorca must bring it back alone.
 * With the disk "k1-test-karta-bez" the controller has no codec at all: only the system's calm end is checked (from
 * outside, in the log). */
#include "k1_test.h"

#include <sound/asound.h>

#define SYS_KAT "/rdzen/jadro/sys"
#define URZADZENIA SYS_KAT "/bus/pci/devices"
#define POWROTY 10
#define Z_NOWA_USLUGA 4 /* of them with a new service (nadzorca gives up on a service after 6 ends in a minute) */

struct atr {
    uint64_t ustaw, zdejmij, propagacja, userns;
};

static char slot[32]; /* the controller of the sound card, "" none */

/* One write through a writable clone of sysfs (as nadzorca's energia.c). */
static int zapisz(const char *sciezka, const char *tekst)
{
    struct atr a = { .zdejmij = 1 /* MOUNT_ATTR_RDONLY */ };
    int fd = -1, r = -1, d = (int)syscall(428 /* open_tree */, AT_FDCWD, SYS_KAT, 1 | O_CLOEXEC);
    if (d >= 0 && syscall(442 /* mount_setattr */, d, "", AT_EMPTY_PATH, &a, sizeof a) == 0)
        fd = openat(d, sciezka, O_WRONLY | O_CLOEXEC);
    if (fd >= 0)
        r = write(fd, tekst, strlen(tekst)) == (ssize_t)strlen(tekst) ? 0 : -1;
    if (fd >= 0)
        close(fd);
    if (d >= 0)
        close(d);
    return r;
}

static int szukaj_kontrolera(void)
{
    DIR *d = opendir(URZADZENIA);
    struct dirent *e;
    while (d != NULL && slot[0] == '\0' && (e = readdir(d)) != NULL) {
        char p[300], b[16];
        snprintf(p, sizeof p, URZADZENIA "/%.64s/class", e->d_name);
        if (e->d_name[0] != '.' && read_file(p, b, sizeof b) == 0 && strncmp(b, "0x0403", 6) == 0)
            snprintf(slot, sizeof slot, "%.31s", e->d_name);
    }
    if (d != NULL)
        closedir(d);
    return slot[0] != '\0';
}

static int karta_jest(void)
{
    return access("/rdzen/jadro/dev/snd/controlC0", F_OK) == 0;
}

/* The card's "Master Playback Switch": 1 on, 0 muted, -1 no card or no such control (yet). */
static int wyjscie_wlaczone(void)
{
    static struct snd_ctl_elem_id id[128];
    struct snd_ctl_elem_list l = { .space = 128, .pids = id };
    struct snd_ctl_elem_value *v = calloc(1, sizeof *v);
    int fd = open("/rdzen/jadro/dev/snd/controlC0", O_RDONLY | O_CLOEXEC | O_NONBLOCK), wynik = -1;
    if (fd >= 0 && v != NULL && ioctl(fd, (int)SNDRV_CTL_IOCTL_ELEM_LIST, &l) == 0)
        for (unsigned i = 0; i < l.used && wynik < 0; i++)
            if (strcmp((const char *)id[i].name, "Master Playback Switch") == 0) {
                v->id = id[i];
                if (ioctl(fd, (int)SNDRV_CTL_IOCTL_ELEM_READ, v) == 0)
                    wynik = v->value.integer.value[0] != 0;
            }
    if (fd >= 0)
        close(fd);
    free(v);
    return wynik;
}

static int czekaj_wlaczone(int sekundy)
{
    for (int i = 0; i < sekundy * 10; i++) {
        if (wyjscie_wlaczone() == 1)
            return 1;
        msleep(100);
    }
    return 0;
}

static int odlacz(void)
{
    char p[96];
    snprintf(p, sizeof p, "bus/pci/devices/%s/driver/unbind", slot);
    if (zapisz(p, slot) != 0)
        return 0;
    for (int i = 0; i < 100 && karta_jest(); i++)
        msleep(50);
    return !karta_jest();
}

/* The driver takes the controller again. Looks as fast as it can at what nadzorca looks at: how long the card's playback
 * node was there without its controls (into *us, -1: not seen) — the moment in which the card must not be taken. */
static int podlacz(long *us)
{
    struct timespec a, b, pauza = { 0, 1000 };
    double koniec;
    *us = -1;
    if (zapisz("bus/pci/drivers_probe", slot) != 0)
        return 0;
    clock_gettime(CLOCK_MONOTONIC, &a);
    for (koniec = (double)a.tv_sec + 20; access(SYS_KAT "/class/sound/pcmC0D0p", F_OK) != 0; clock_gettime(CLOCK_MONOTONIC, &a))
        if ((double)a.tv_sec > koniec)
            return 0;
        else
            nanosleep(&pauza, NULL);
    while (access("/rdzen/jadro/dev/snd/controlC0", F_OK) != 0)
        ;
    clock_gettime(CLOCK_MONOTONIC, &b);
    *us = (b.tv_sec - a.tv_sec) * 1000000L + (b.tv_nsec - a.tv_nsec) / 1000;
    return 1;
}

/* The sound service ends (SIGKILL) and nadzorca starts a new one, which waits for a card: as at boot. */
static int nowa_usluga(void)
{
    long byla = find_process("dzwiek"), jest = byla;
    if (byla <= 0 || kill((pid_t)byla, SIGKILL) != 0)
        return 0;
    for (int i = 0; i < 100 && (jest <= 0 || jest == byla); i++) {
        msleep(100);
        jest = find_process("dzwiek");
    }
    msleep(300);
    return jest > 0 && jest != byla;
}

int t_karta_dzwieku_scenariusz(void)
{
    int dobre = 0, nieudane = 0;
    for (int i = 0; i < 600 && find_process("gui") <= 0; i++)
        msleep(100);
    if (znak_dysku("k1-test-karta-bez"))
        for (;;)
            pause(); /* the script looks at the log and ends QEMU */
    check(szukaj_kontrolera(), "karta dźwiękowa: kontroler HD Audio na magistrali PCI", "%s", slot);
    check(czekaj_wlaczone(30), "karta dźwiękowa: po starcie wyjście kodeka jest włączone", "stan %d", wyjscie_wlaczone());
    for (int i = 0; i < POWROTY; i++) {
        int nowa = i < Z_NOWA_USLUGA, ok = odlacz() && (!nowa || nowa_usluga());
        long us = -1;
        if (!nowa)
            msleep(20 + 90 * i); /* the card comes back at another moment of nadzorca's loop each time */
        ok = ok && podlacz(&us);
        if (!ok)
            nieudane++;
        else if (czekaj_wlaczone(15))
            dobre++;
        k1_log(TAG, "karta dźwiękowa: powrót %d (%s): %s; węzeł odtwarzania bez kontrolek przez %ld us", i + 1,
               nowa ? "nowa usługa dźwięku" : "ta sama usługa",
               !ok ? "NIE UDAŁO SIĘ odłączyć albo podłączyć" : wyjscie_wlaczone() == 1 ? "gra" : "WYCISZONA", us);
    }
    check(nieudane == 0, "karta dźwiękowa: test odłącza i podłącza sterownik", "nieudane: %d z %d", nieudane, POWROTY);
    check(dobre == POWROTY, "karta dźwiękowa: po każdym powrocie wyjście kodeka jest włączone (nigdy wyciszona karta)",
          "%d z %d", dobre, POWROTY);
    check(odlacz() && czekaj_wlaczone(60), "karta dźwiękowa: została bez sterownika — nadzorca sam ją przywraca",
          "stan %d", wyjscie_wlaczone());
    k1_log(TAG, "WYNIK: %s (%d/%d)", failed ? "BŁĄD" : "OK", total - failed, total);
    return failed != 0;
}
