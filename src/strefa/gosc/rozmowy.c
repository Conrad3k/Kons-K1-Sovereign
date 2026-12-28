/* K1 gosc — the card of a zone's voice calls (0.14.0 step 4, ADR 0071): with " k1.rozmowy=1" on the command line (the
 * VMM writes it for a row with K1_ZGODA_ROZMOWY) the zone gets one network card, k1udp — a TUN device, the zone's
 * address 100.64.0.2/32 and its default route (karta.c). Nothing in the zone reaches a network by it: every packet goes to
 * the relay (przekaznik "udp", the card on its fd 3), which sends only UDP on to K1 (Raptor Bridge) and answers the rest
 * with an ICMP error. Without the card (every other zone) a program's UDP socket has no route at all. */
#include "gosc.h"

#define KARTA "k1udp"

int rozmowy_jest(void)
{
    return sesja_z_linii(" k1.rozmowy=1");
}

int rozmowy_karta(void)
{
    int fd = rozmowy_jest() ? karta_zaloz(KARTA, 1) : -1;
    if (fd >= 0)
        loguj("rozmowy: karta %s gotowa (UDP przez Raptor Bridge)", KARTA);
    return fd;
}
