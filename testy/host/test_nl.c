/* K1 — host test of the walk over netlink messages and attributes (src/wspolne/k1_nl.c), which nadzorca — root — does on
 * what the kernel sends (addresses, Wi-Fi). 0.29.5: a last message whose length is not a multiple of 4 ended the walk
 * past the buffer (NLMSG_NEXT with an unsigned rest). Every buffer here is as long as its data: ASan sees one byte more. */
#include <stdlib.h>
#include <string.h>

#include <linux/netlink.h>

#include "k1_nl.h"
#include "k1_test_host.h"

/* The lengths of the messages found in `n` bytes that start with the given nlmsg_len's, each placed after the one
 * before (padded to 4); how many. */
static int przejdz(size_t n, const uint32_t *dl, int ile, uint32_t *znalezione)
{
    char *b = calloc(1, n ? n : 1);
    const struct nlmsghdr *h;
    size_t gdzie = 0, i = 0;
    int j = 0;
    for (int k = 0; k < ile && gdzie + sizeof *h <= n; k++) {
        struct nlmsghdr m = { .nlmsg_len = dl[k], .nlmsg_seq = (uint32_t)k };
        memcpy(b + gdzie, &m, sizeof m);
        gdzie += (dl[k] + 3u) & ~3u;
    }
    while ((h = k1_nl_nastepna(b, n, &i)) != NULL) {
        EXPECT((const char *)h >= b && (const char *)h + h->nlmsg_len <= b + n);
        znalezione[j++] = h->nlmsg_len;
    }
    EXPECT(k1_nl_nastepna(b, n, &i) == NULL); /* the end stays the end */
    free(b);
    return j;
}

static void wiadomosci(void)
{
    uint32_t z[64];
    EXPECT(przejdz(40, (const uint32_t[]){ 16, 24 }, 2, z) == 2 && z[0] == 16 && z[1] == 24);
    EXPECT(przejdz(36, (const uint32_t[]){ 17, 16 }, 2, z) == 2 && z[0] == 17 && z[1] == 16); /* padded between */
    /* the last one ends right at the end of the buffer, without its padding */
    EXPECT(przejdz(17, (const uint32_t[]){ 17 }, 1, z) == 1 && z[0] == 17);
    EXPECT(przejdz(35, (const uint32_t[]){ 16, 19 }, 2, z) == 2 && z[1] == 19);
    /* NEGATIVE: too short, longer than the buffer, shorter than a header, a huge length */
    EXPECT(przejdz(0, NULL, 0, z) == 0);
    EXPECT(przejdz(15, NULL, 0, z) == 0);
    EXPECT(przejdz(16, (const uint32_t[]){ 0 }, 1, z) == 0);
    EXPECT(przejdz(16, (const uint32_t[]){ 15 }, 1, z) == 0);
    EXPECT(przejdz(16, (const uint32_t[]){ 17 }, 1, z) == 0);
    EXPECT(przejdz(32, (const uint32_t[]){ 16, 0xffffffffu }, 2, z) == 1);
}

/* Any bytes at all: the walks stay inside and end. */
static void losowe(void)
{
    uint32_t los = 12345;
    for (int k = 0; k < 20000; k++) {
        const struct nlattr *t[8];
        const struct nlmsghdr *h;
        size_t n = (los >> 16) % 80, i = 0, ile = 0;
        uint8_t *b = malloc(n ? n : 1);
        for (size_t j = 0; j < n; j++) {
            los = los * 1103515245u + 12345u;
            b[j] = (uint8_t)((los >> 16) & (j % 2 ? 0x03 : 0x1f)); /* small lengths: many of them fit */
        }
        while ((h = k1_nl_nastepna((const char *)b, n, &i)) != NULL && ++ile < 100)
            EXPECT((const uint8_t *)h + h->nlmsg_len <= b + n);
        EXPECT(ile < 100);
        if (k1_nl_atrybuty(b, n, t, 7) == 0)
            for (int j = 1; j <= 7; j++)
                EXPECT(t[j] == NULL || (const uint8_t *)k1_nl_dane(t[j]) + k1_nl_dl(t[j]) <= b + n);
        free(b);
        los = los * 1103515245u + 12345u;
    }
}

int main(void)
{
    wiadomosci();
    losowe();
    return K1_TEST_KONIEC("test_nl");
}
