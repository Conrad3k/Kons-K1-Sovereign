/* K1 wejscie — reads keyboards, mice, touchpads and tablets of virtual machines (evdev) and forwards events to `ekran`.
 *
 * SPEC §7: the input process reads evdev and passes events to the screen process. It knows
 * nothing about the screen; it only translates Linux input events into K1 messages
 * (src/wspolne/k1_zdarzenie.h) and sends them on fd 3 (SOCK_SEQPACKET channel to ekran, created
 * by the supervisor; ekran checks that the sender's UID is ours). It never logs key codes
 * (keystrokes must not end up in a log). Documentation: docs/komponenty/wejscie.md.
 *
 * (ADR 0007): own UID, no capabilities, seccomp (ioctl only of the evdev type), Landlock without
 * any path. The supervisor opens the input devices and passes them as fds 4, 5, ...; devices that
 * are none of these are closed here (hotplug: nadzorca starts us again).
 * 0.10.0 step 4: the wheel (REL_WHEEL, REL_HWHEEL, their "hi-res" forms) and touchpads in their own mode
 * (touchpad.c) — K1_ZD_PRZEWIJANIE; each device's name and ids go to the log (S29: which touchpad a laptop has).
 * 0.12.0 step 2: a device with only the volume keys (a laptop's "extra buttons", a USB keyboard's "Consumer Control") is
 * kept too — only its keys of the volume go on; the log says which device has them (never a press). */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <linux/input.h>

#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_log.h"
#include "k1_zdarzenie.h"
#include "touchpad.h"

#define TAG "K1-WEJSCIE"
#define FD_WYJSCIE 3
#define MAKS_URZADZEN 32
#define FD_PIERWSZE 4

#define BITY_NA_LONG (8 * sizeof(unsigned long))
#define BIT_JEST(tab, n) (((tab)[(n) / BITY_NA_LONG] >> ((n) % BITY_NA_LONG)) & 1UL)

/* GLOSNOSC: has the volume keys (0.12.0 step 2); JASNOSC: the brightness keys (0.23.0 — on laptops mostly a device of
 * their own, ACPI's "Video Bus"); SEN: the sleep and power keys of a laptop's driver (0.32.2, ADR 0129: Fn+F4 of a
 * ThinkPad, "Intel HID events") — the firmware's own power button is nadzorca's */
enum { MYSZ = 1, KLAWIATURA = 2, TOUCHPAD = 4, GLOSNOSC = 8, JASNOSC = 16,
       TABLET = 32, /* 0.30.2: the "USB tablet" virtual machines give for a mouse: it says where the pointer is */
       SEN = 64 };
#define KLAWISZE (GLOSNOSC | JASNOSC | SEN) /* a device of these keys only: nothing else of it passes */

struct urzadzenie {
    int fd, rodzaj;  /* MYSZ | KLAWIATURA (| KLAWISZE), TOUCHPAD, or some of KLAWISZE alone */
    int32_t dx, dy;  /* relative motion accumulated until SYN_REPORT */
    int32_t kx, ky;  /* the wheel (1/K1_ZD_ZABEK of a notch, K1's direction) until SYN_REPORT */
    int dokladne_x, dokladne_y; /* REL_HWHEEL_HI_RES / REL_WHEEL_HI_RES: the plain ones are ignored */
    struct touchpad tp;
    struct input_absinfo ax, ay; /* TABLET: its ranges, .value: where it is */
    int ruszony;                 /* TABLET: it moved since the last SYN_REPORT */
};

static struct urzadzenie u[MAKS_URZADZEN];
static size_t n_urz;

static unsigned long zgubione;

/* musl declares ioctl(int, int, ...): request numbers are 32-bit values, cast explicitly. */
static int ioctl_k1(int fd, unsigned long req, void *arg)
{
    return ioctl(fd, (int)req, arg);
}

static void wyslij(const struct k1_zdarzenie *z)
{
    if (k1_kanal_wyslij(FD_WYJSCIE, z, sizeof *z, -1) == 0)
        return;
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS)
        zgubione++; /* ekran is not reading: drop rather than block */
    else
        k1_koniec(TAG, "kanał do ekranu: %s", strerror(errno));
}

static int32_t ogranicz(int32_t v, int32_t m)
{
    return v > m ? m : (v < -m ? -m : v);
}

/* Adds v to the accumulator *a, both kept within ±m even for a misbehaving device. */
static void dodaj(int32_t *a, int64_t v, int32_t m)
{
    if (v > -(int64_t)m && v < (int64_t)m)
        *a = ogranicz(*a + (int32_t)v, m);
}

static void wyslij_ruch(struct urzadzenie *d)
{
    /* Split large movements into messages within the protocol limit. */
    while (d->dx != 0 || d->dy != 0) {
        struct k1_zdarzenie z = { .wersja = K1_ZDARZENIE_WERSJA, .typ = K1_ZD_RUCH, .dlugosc = sizeof z };
        int32_t sx = ogranicz(d->dx, K1_ZD_RUCH_MAX), sy = ogranicz(d->dy, K1_ZD_RUCH_MAX);
        z.dx = (int16_t)sx;
        z.dy = (int16_t)sy;
        d->dx -= sx;
        d->dy -= sy;
        wyslij(&z);
    }
}

/* A tablet's value as a part of its range: 0..K1_ZD_POLOZENIE_MAX, also for a value outside the range. */
static int16_t czesc_zakresu(const struct input_absinfo *a)
{
    int64_t dl = (int64_t)a->maximum - a->minimum, v = (int64_t)a->value - a->minimum;
    if (dl <= 0 || v <= 0)
        return 0;
    return (int16_t)(v >= dl ? K1_ZD_POLOZENIE_MAX : v * K1_ZD_POLOZENIE_MAX / dl);
}

static void wyslij_polozenie(struct urzadzenie *d)
{
    struct k1_zdarzenie z = { .wersja = K1_ZDARZENIE_WERSJA, .typ = K1_ZD_POLOZENIE, .dlugosc = sizeof z };
    if (!d->ruszony)
        return;
    d->ruszony = 0;
    z.dx = czesc_zakresu(&d->ax);
    z.dy = czesc_zakresu(&d->ay);
    wyslij(&z);
}

static void wyslij_kolko(struct urzadzenie *d)
{
    while (d->kx != 0 || d->ky != 0) {
        struct k1_zdarzenie z = { .wersja = K1_ZDARZENIE_WERSJA, .typ = K1_ZD_PRZEWIJANIE, .dlugosc = sizeof z,
                                  .kod = K1_ZD_KOLKO };
        int32_t sx = ogranicz(d->kx, K1_ZD_PRZEWIN_MAX), sy = ogranicz(d->ky, K1_ZD_PRZEWIN_MAX);
        z.dx = (int16_t)sx;
        z.dy = (int16_t)sy;
        d->kx -= sx;
        d->ky -= sy;
        wyslij(&z);
    }
}

/* A key a device of only the volume, brightness or sleep keys may pass (0.23.0: rodzaj & ~KLAWISZE == 0). */
static int klawisz_specjalny(int rodzaj, unsigned kod)
{
    if ((rodzaj & GLOSNOSC) && (kod == KEY_VOLUMEUP || kod == KEY_VOLUMEDOWN || kod == KEY_MUTE || kod == KEY_MICMUTE))
        return 1;
    if ((rodzaj & SEN) && (kod == KEY_SLEEP || kod == KEY_SUSPEND || kod == KEY_POWER))
        return 1;
    return (rodzaj & JASNOSC) && (kod == KEY_BRIGHTNESSUP || kod == KEY_BRIGHTNESSDOWN);
}

static void klawisz_dla_touchpadow(const struct input_event *ev)
{
    size_t i;
    for (i = 0; i < n_urz; i++)
        if (u[i].rodzaj == TOUCHPAD)
            tp_klawisz(&u[i].tp, (int64_t)ev->input_event_sec * 1000 + (int64_t)ev->input_event_usec / 1000);
}

/* The wheel: REL_WHEEL > 0 is away from the user (up), K1's dy > 0 is further down; REL_HWHEEL > 0 is right. */
static void kolko(struct urzadzenie *d, const struct input_event *ev)
{
    const int32_t m = 64 * K1_ZD_ZABEK;
    if (ev->code == REL_WHEEL && !d->dokladne_y)
        dodaj(&d->ky, -(int64_t)ev->value * K1_ZD_ZABEK, m);
    else if (ev->code == REL_WHEEL_HI_RES && d->dokladne_y)
        dodaj(&d->ky, -(int64_t)ev->value, m);
    else if (ev->code == REL_HWHEEL && !d->dokladne_x)
        dodaj(&d->kx, (int64_t)ev->value * K1_ZD_ZABEK, m);
    else if (ev->code == REL_HWHEEL_HI_RES && d->dokladne_x)
        dodaj(&d->kx, (int64_t)ev->value, m);
}

static void obsluz(struct urzadzenie *d, const struct input_event *ev)
{
    struct k1_zdarzenie z = { .wersja = K1_ZDARZENIE_WERSJA, .dlugosc = sizeof z };
    if (d->rodzaj == TOUCHPAD) {
        tp_zdarzenie(&d->tp, ev, wyslij);
        return;
    }
    switch (ev->type) {
    case EV_KEY:
        if (ev->code >= BTN_LEFT && ev->code <= BTN_TASK) {
            if (ev->value != 0 && ev->value != 1)
                return;
            z.typ = K1_ZD_PRZYCISK;
        } else if (ev->code > 0 && ev->code <= K1_ZD_KOD_MAX && (ev->code < BTN_MISC || ev->code >= KEY_OK)) {
            if (ev->value < 0 || ev->value > 2)
                return;
            if ((d->rodzaj & ~KLAWISZE) == 0 && !klawisz_specjalny(d->rodzaj, ev->code))
                return; /* a device of such keys only: nothing else of it (its own buttons) */
            z.typ = K1_ZD_KLAWISZ;
            if (ev->value == 1)
                klawisz_dla_touchpadow(ev);
        } else {
            return; /* the buttons of a joystick etc. are not used */
        }
        z.kod = ev->code;
        z.wartosc = (int16_t)ev->value;
        wyslij(&z);
        break;
    case EV_REL:
        if (ev->code == REL_X)
            dodaj(&d->dx, ev->value, 100000);
        else if (ev->code == REL_Y)
            dodaj(&d->dy, ev->value, 100000);
        else
            kolko(d, ev);
        break;
    case EV_ABS:
        if (d->rodzaj & TABLET && (ev->code == ABS_X || ev->code == ABS_Y)) {
            (ev->code == ABS_X ? &d->ax : &d->ay)->value = ev->value;
            d->ruszony = 1;
        }
        break;
    case EV_SYN:
        if (ev->code == SYN_REPORT) {
            wyslij_polozenie(d);
            wyslij_ruch(d);
            wyslij_kolko(d);
        }
        break;
    default:
        break;
    }
}

/* The device's name and ids in the log (S29: which touchpad a laptop has) — printable ASCII only: a USB device names
 * itself. */
static void loguj(size_t n, int fd, const char *rodzaj)
{
    char nazwa[48];
    struct input_id id;
    size_t i;
    memset(nazwa, 0, sizeof nazwa);
    memset(&id, 0, sizeof id);
    if (ioctl_k1(fd, EVIOCGNAME(sizeof nazwa - 1), nazwa) < 0)
        nazwa[0] = '\0';
    for (i = 0; nazwa[i] != '\0'; i++)
        if (nazwa[i] < 0x20 || nazwa[i] > 0x7e)
            nazwa[i] = '?';
    (void)ioctl_k1(fd, EVIOCGID, &id);
    k1_log(TAG, "urządzenie %zu: %s „%s” (%04x:%04x:%04x)", n, rodzaj, nazwa, id.bustype, id.vendor, id.product);
}

/* A touchpad that tells its contacts apart: slots with their own positions in the same ranges as ABS_X/ABS_Y (the kernel
 * copies them for a pointer — input_mt_init_slots). `dlonie`: and it marks palms (hid-multitouch, 0.14.8 step 4) — a tool
 * type up to MT_TOOL_PALM. A "semi" one knows only the box around two fingers: no slots for us. */
static int ma_sloty(int fd, const unsigned long *bezwzgl, const unsigned long *wlasc, const struct input_absinfo *ax,
                    const struct input_absinfo *ay, int *dlonie)
{
    struct input_absinfo nx, ny, narz;
    *dlonie = 0;
    if (!BIT_JEST(bezwzgl, ABS_MT_SLOT) || !BIT_JEST(bezwzgl, ABS_MT_TRACKING_ID) ||
        !BIT_JEST(bezwzgl, ABS_MT_POSITION_X) || !BIT_JEST(bezwzgl, ABS_MT_POSITION_Y) ||
        BIT_JEST(wlasc, INPUT_PROP_SEMI_MT))
        return 0;
    if (ioctl_k1(fd, EVIOCGABS(ABS_MT_POSITION_X), &nx) < 0 || ioctl_k1(fd, EVIOCGABS(ABS_MT_POSITION_Y), &ny) < 0 ||
        nx.minimum != ax->minimum || nx.maximum != ax->maximum || ny.minimum != ay->minimum || ny.maximum != ay->maximum)
        return 0;
    *dlonie = BIT_JEST(bezwzgl, ABS_MT_TOOL_TYPE) && ioctl_k1(fd, EVIOCGABS(ABS_MT_TOOL_TYPE), &narz) >= 0 &&
              narz.maximum >= MT_TOOL_PALM;
    return 1;
}

/* What the device at fd is (MYSZ | KLAWIATURA, TOUCHPAD, TABLET; 0: none of them); a touchpad and a tablet get their ranges. */
static int rozpoznaj(struct urzadzenie *d, int fd)
{
    unsigned long typy[EV_MAX / BITY_NA_LONG + 1], klawisze[KEY_MAX / BITY_NA_LONG + 1],
        wzgledne[REL_MAX / BITY_NA_LONG + 1], bezwzgl[ABS_MAX / BITY_NA_LONG + 1], wlasc[INPUT_PROP_MAX / BITY_NA_LONG + 1];
    struct input_absinfo ax, ay;
    int r = 0, dlonie;
    memset(typy, 0, sizeof typy);
    memset(klawisze, 0, sizeof klawisze);
    memset(wzgledne, 0, sizeof wzgledne);
    memset(bezwzgl, 0, sizeof bezwzgl);
    memset(wlasc, 0, sizeof wlasc);
    if (ioctl_k1(fd, EVIOCGBIT(0, sizeof typy), typy) < 0 || ioctl_k1(fd, EVIOCGBIT(EV_KEY, sizeof klawisze), klawisze) < 0 ||
        ioctl_k1(fd, EVIOCGBIT(EV_REL, sizeof wzgledne), wzgledne) < 0 ||
        ioctl_k1(fd, EVIOCGBIT(EV_ABS, sizeof bezwzgl), bezwzgl) < 0)
        return 0;
    (void)ioctl_k1(fd, EVIOCGPROP(sizeof wlasc), wlasc);
    if (BIT_JEST(typy, EV_KEY) && BIT_JEST(klawisze, KEY_A) && BIT_JEST(klawisze, KEY_SPACE))
        r |= KLAWIATURA;
    if (BIT_JEST(typy, EV_REL) && BIT_JEST(wzgledne, REL_X) && BIT_JEST(wzgledne, REL_Y))
        r |= MYSZ;
    d->dokladne_y = BIT_JEST(wzgledne, REL_WHEEL_HI_RES) != 0;
    d->dokladne_x = BIT_JEST(wzgledne, REL_HWHEEL_HI_RES) != 0;
    /* a touchpad: fingers on an absolute surface, not a screen (INPUT_PROP_DIRECT) */
    if (r == 0 && BIT_JEST(typy, EV_ABS) && BIT_JEST(bezwzgl, ABS_X) && BIT_JEST(bezwzgl, ABS_Y) &&
        BIT_JEST(klawisze, BTN_TOUCH) && BIT_JEST(klawisze, BTN_TOOL_FINGER) && !BIT_JEST(wlasc, INPUT_PROP_DIRECT) &&
        ioctl_k1(fd, EVIOCGABS(ABS_X), &ax) == 0 && ioctl_k1(fd, EVIOCGABS(ABS_Y), &ay) == 0) {
        tp_start(&d->tp, &ax, &ay, BIT_JEST(wlasc, INPUT_PROP_BUTTONPAD) != 0);
        if (ma_sloty(fd, bezwzgl, wlasc, &ax, &ay, &dlonie))
            tp_sloty(&d->tp, dlonie);
        r = TOUCHPAD;
    }
    /* a tablet: a place and a mouse's button — no finger or pen on it (those of the hand say BTN_TOUCH), no touch screen */
    if (r == 0 && BIT_JEST(typy, EV_ABS) && BIT_JEST(bezwzgl, ABS_X) && BIT_JEST(bezwzgl, ABS_Y) &&
        BIT_JEST(klawisze, BTN_LEFT) && !BIT_JEST(klawisze, BTN_TOUCH) && !BIT_JEST(klawisze, BTN_TOOL_FINGER) &&
        !BIT_JEST(wlasc, INPUT_PROP_DIRECT) && ioctl_k1(fd, EVIOCGABS(ABS_X), &d->ax) == 0 &&
        ioctl_k1(fd, EVIOCGABS(ABS_Y), &d->ay) == 0)
        r = TABLET;
    /* volume keys (or, 0.14.8 step 4, the microphone's: hid-asus gives the vendor keys of an ASUS keyboard as a device
     * of their own) */
    if (r == TOUCHPAD || r == MYSZ || r == TABLET || !BIT_JEST(typy, EV_KEY))
        return r;
    if ((BIT_JEST(klawisze, KEY_VOLUMEUP) && BIT_JEST(klawisze, KEY_VOLUMEDOWN)) || BIT_JEST(klawisze, KEY_MICMUTE))
        r |= GLOSNOSC;
    if (BIT_JEST(klawisze, KEY_BRIGHTNESSUP) && BIT_JEST(klawisze, KEY_BRIGHTNESSDOWN))
        r |= JASNOSC;
    if (BIT_JEST(klawisze, KEY_SLEEP) || BIT_JEST(klawisze, KEY_SUSPEND) || BIT_JEST(klawisze, KEY_POWER))
        r |= SEN;
    return r;
}

static const char *rodzaj_nazwa(const struct urzadzenie *d)
{
    static const char *const same[] = { "klawisze głośności", "klawisze jasności", "klawisze głośności i jasności",
                                        "klawisze uśpienia", "klawisze głośności i uśpienia", "klawisze jasności i uśpienia",
                                        "klawisze głośności, jasności i uśpienia" };
    int r = d->rodzaj & ~KLAWISZE, g = (d->rodzaj & GLOSNOSC) != 0;
    if (d->rodzaj == TOUCHPAD && d->tp.dlonie)
        return d->tp.przyciskowy ? "touchpad (cały jest przyciskiem, rozpoznaje dłoń)" : "touchpad (rozpoznaje dłoń)";
    if (d->rodzaj == TOUCHPAD && d->tp.sa_sloty)
        return d->tp.przyciskowy ? "touchpad (cały jest przyciskiem, rozróżnia palce)" : "touchpad (rozróżnia palce)";
    if (d->rodzaj == TOUCHPAD)
        return d->tp.przyciskowy ? "touchpad (cały jest przyciskiem)" : "touchpad";
    if (d->rodzaj == TABLET)
        return "tablet (wskaźnik maszyny wirtualnej)";
    if (r == 0)
        return same[(g ? 1 : 0) + (d->rodzaj & JASNOSC ? 2 : 0) + (d->rodzaj & SEN ? 4 : 0) - 1];
    if (r == (KLAWIATURA | MYSZ))
        return g ? "klawiatura mysz (z klawiszami głośności)" : "klawiatura mysz";
    if (r == KLAWIATURA)
        return g ? "klawiatura (z klawiszami głośności)" : "klawiatura";
    return d->dokladne_y ? "mysz (kółko dokładne)" : "mysz";
}

/* Keeps the passed descriptors (fds 4..) that are keyboards, mice, touchpads or tablets; closes the others. */
static void znajdz_urzadzenia(void)
{
    int fd;
    for (fd = FD_PIERWSZE; fd < FD_PIERWSZE + MAKS_URZADZEN && n_urz < MAKS_URZADZEN; fd++) {
        struct urzadzenie *d = &u[n_urz];
        if (fcntl(fd, F_GETFD) < 0)
            continue;
        memset(d, 0, sizeof *d);
        d->rodzaj = rozpoznaj(d, fd);
        if (d->rodzaj == 0) {
            close(fd);
            continue;
        }
        /* Exclusive access: no other reader of this device gets the events. */
        if (ioctl(fd, (int)EVIOCGRAB, 1) < 0)
            k1_log(TAG, "urządzenie (fd %d): EVIOCGRAB: %s", fd, strerror(errno));
        d->fd = fd;
        n_urz++;
        loguj(n_urz, fd, rodzaj_nazwa(d));
    }
}

int main(void)
{
    struct pollfd pfd[MAKS_URZADZEN + 1];
    size_t i;

    k1_klatka_w_usludze(TAG);
    if (fcntl(FD_WYJSCIE, F_GETFD) < 0)
        k1_koniec(TAG, "brak kanału do ekranu (fd %d)", FD_WYJSCIE);
    znajdz_urzadzenia();
    if (n_urz == 0)
        k1_log(TAG, "nie znaleziono klawiatury ani myszy");
    k1_log(TAG, "gotowe (%zu urządzeń)", n_urz);

    for (i = 0; i < n_urz; i++) {
        pfd[i].fd = u[i].fd;
        pfd[i].events = POLLIN;
    }
    pfd[n_urz].fd = FD_WYJSCIE; /* only to notice that ekran went away */
    pfd[n_urz].events = 0;
    for (;;) {
        int r = poll(pfd, (nfds_t)n_urz + 1, -1);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            k1_koniec(TAG, "poll: %s", strerror(errno));
        }
        if (pfd[n_urz].revents & (POLLHUP | POLLERR)) {
            k1_log(TAG, "ekran zamknął kanał — koniec");
            return 0;
        }
        for (i = 0; i < n_urz; i++) {
            struct input_event ev[32];
            ssize_t got;
            size_t k;
            if (!(pfd[i].revents & (POLLIN | POLLERR | POLLHUP)))
                continue;
            got = read(u[i].fd, ev, sizeof ev);
            if (got < 0) {
                if (errno == EAGAIN || errno == EINTR)
                    continue;
                k1_log(TAG, "urządzenie odłączone (%s)", strerror(errno));
                pfd[i].fd = -1; /* poll ignores negative fds */
                continue;
            }
            for (k = 0; k < (size_t)got / sizeof ev[0]; k++)
                obsluz(&u[i], &ev[k]);
        }
        if (zgubione != 0) {
            k1_log(TAG, "ekran nie nadąża — pominięto %lu zdarzeń", zgubione);
            zgubione = 0;
        }
    }
}
