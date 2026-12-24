/* K1 nadzorca — the power button, the sleep button and the lid (0.29.0, ADR 0109). Part of nadzorca (see main.c).
 *
 * The firmware's own buttons (ACPI) are input devices of their own: a device with nothing but these keys, or the switch of
 * the lid, never on USB (k1_urz_przycisk). nadzorca keeps them — what they mean is its own (sleep), nothing of them is
 * for a window, and wejscie, ekran and the zones do not even know them. All behind one epoll: one line in main.c's
 * table. A press short enough not to be the firmware's own "off" (it holds that itself, 4 s and more) puts K1 to sleep.
 * The power button also has KEY_WAKEUP: the kernel's own note after every sleep that the computer woke up, whoever did it.
 * Nobody pressed anything then (until 0.29.8 K1 took it for a press, and lit the display under a closed lid). */
#include "nadzorca.h"

#include <linux/input.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>

#define PRZYCISKI_MAKS 8

int przyciski_ep = -1;
static struct {
    int jest, fd;
    int pokrywa; /* 1: the switch of the lid */
} urz[PRZYCISKI_MAKS];

static int pokrywa_fd(int fd)
{
    unsigned long sw[SW_MAX / (8 * sizeof(unsigned long)) + 1];
    memset(sw, 0, sizeof sw);
    return ioctl(fd, (int)EVIOCGBIT(EV_SW, sizeof sw), sw) >= 0 && (sw[0] >> SW_LID & 1);
}

void przyciski_dodaj(int nr, int fd)
{
    struct epoll_event e;
    int i;
    if (przyciski_ep < 0)
        przyciski_ep = epoll_create1(EPOLL_CLOEXEC);
    for (i = 0; i < PRZYCISKI_MAKS && urz[i].jest; i++)
        ;
    memset(&e, 0, sizeof e);
    e.events = EPOLLIN;
    e.data.fd = i;
    if (przyciski_ep < 0 || i == PRZYCISKI_MAKS || epoll_ctl(przyciski_ep, EPOLL_CTL_ADD, fd, &e) != 0) {
        k1_log(TAG, "przycisk event%d: bez obsługi", nr);
        close(fd);
        return;
    }
    urz[i].fd = fd;
    urz[i].jest = 1;
    urz[i].pokrywa = pokrywa_fd(fd);
    k1_log(TAG, "%s: event%d", urz[i].pokrywa ? "pokrywa" : "przycisk zasilania albo uśpienia", nr);
}

int przyciski_pokrywa(void)
{
    for (int i = 0; i < PRZYCISKI_MAKS; i++) {
        unsigned long sw[SW_MAX / (8 * sizeof(unsigned long)) + 1];
        memset(sw, 0, sizeof sw);
        if (urz[i].jest && urz[i].pokrywa && ioctl(urz[i].fd, (int)EVIOCGSW(sizeof sw), sw) >= 0)
            return (int)(sw[0] >> SW_LID & 1);
    }
    return -1;
}

static void zdarzenie(const struct input_event *z)
{
    if (z->type == EV_SW && z->code == SW_LID)
        sen_pokrywa(z->value != 0);
    else if (z->type == EV_KEY && z->value == 1 && z->code != KEY_WAKEUP)
        sen_przycisk(z->code == KEY_POWER);
}

void obsluz_przyciski(void)
{
    struct epoll_event e[PRZYCISKI_MAKS];
    int n = epoll_wait(przyciski_ep, e, PRZYCISKI_MAKS, 0);
    for (int j = 0; j < n; j++) {
        int i = e[j].data.fd;
        struct input_event z[16];
        ssize_t r;
        if (i < 0 || i >= PRZYCISKI_MAKS || !urz[i].jest)
            continue;
        while ((r = read(urz[i].fd, z, sizeof z)) > 0)
            for (size_t k = 0; k < (size_t)r / sizeof z[0]; k++)
                zdarzenie(&z[k]);
        if (r == 0 || (r < 0 && errno != EAGAIN && errno != EINTR)) { /* the device is gone */
            close(urz[i].fd); /* leaves the epoll with it */
            urz[i].jest = 0;
        }
    }
}
