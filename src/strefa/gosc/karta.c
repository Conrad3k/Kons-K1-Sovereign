/* K1 gosc — the network card of a zone. A zone has none of its own: its connections go through the relay (przekaznik) on
 * the loopback. Two kinds of zones get a TUN device with the address 100.64.0.2/32:
 * - one with voice calls: k1udp, the default route (rozmowy.c) — the relay reads what leaves by it;
 * - one whose application is built on Chromium, without voice calls (0.32.7, ADR 0133): k1siec, with no route at all, so
 *   nothing can leave by it. Chromium asks the kernel for the cards and, with the loopback alone, tells its pages that the
 *   computer is offline: Spotify said "accounts:4" and did not log in, though the relay carried its connections.
 *   gosc holds the descriptor as long as the machine lives: a card nobody holds has no carrier. */
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <net/route.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <linux/if_tun.h>

#include "gosc.h"
#include "k1_udp_strefy.h"

#define BEZ_DROGI "k1siec"
#define ADRES 0x64400002u /* the relay's PAKIET_ADRES_GOSCIA (src/strefa/przekaznik/pakiety.h) */

static void adres(struct sockaddr *a, uint32_t v)
{
    struct sockaddr_in s = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(v) };
    memcpy(a, &s, sizeof s);
}

/* The address, the mask, the MTU and up; 0, or -1 (errno). */
static int ustaw(int s, const char *nazwa)
{
    struct ifreq r;
    memset(&r, 0, sizeof r);
    strncpy(r.ifr_name, nazwa, sizeof r.ifr_name - 1);
    adres(&r.ifr_addr, ADRES);
    if (ioctl(s, SIOCSIFADDR, &r) != 0)
        return -1;
    adres(&r.ifr_netmask, 0xffffffffu);
    if (ioctl(s, SIOCSIFNETMASK, &r) != 0)
        return -1;
    r.ifr_mtu = K1_UDP_MTU;
    if (ioctl(s, SIOCSIFMTU, &r) != 0)
        return -1;
    r.ifr_flags = IFF_UP | IFF_RUNNING;
    return ioctl(s, SIOCSIFFLAGS, &r);
}

/* The zone's default route through the card; 0, or -1 (errno). */
static int trasa(int s, const char *nazwa)
{
    struct rtentry t;
    memset(&t, 0, sizeof t);
    adres(&t.rt_dst, 0);
    adres(&t.rt_genmask, 0);
    t.rt_flags = RTF_UP;
    t.rt_dev = (char *)nazwa;
    return ioctl(s, SIOCADDRT, &t);
}

int karta_zaloz(const char *nazwa, int z_trasa)
{
    struct ifreq r;
    int fd = open("/dev/net/tun", O_RDWR | O_NONBLOCK | O_CLOEXEC), s;
    memset(&r, 0, sizeof r);
    strncpy(r.ifr_name, nazwa, sizeof r.ifr_name - 1);
    r.ifr_flags = IFF_TUN | IFF_NO_PI;
    if (fd < 0 || ioctl(fd, TUNSETIFF, &r) != 0) {
        loguj("karta %s: %s", nazwa, strerror(errno));
        if (fd >= 0)
            close(fd);
        return -1;
    }
    s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (s < 0 || ustaw(s, nazwa) != 0 || (z_trasa && trasa(s, nazwa) != 0)) {
        loguj("ustawienie karty %s: %s", nazwa, strerror(errno));
        close(fd);
        fd = -1;
    }
    if (s >= 0)
        close(s);
    return fd;
}

void karta_bez_drogi(void)
{
    static int fd = -1;
    if (fd < 0 && (fd = karta_zaloz(BEZ_DROGI, 0)) >= 0)
        loguj("karta %s gotowa (bez drogi na zewnątrz)", BEZ_DROGI);
}
