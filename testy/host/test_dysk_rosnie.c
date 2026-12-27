/* Host test of a session's disk that grows by itself (0.32.4, src/strefa/gosc/dysk_rosnie.c, ADR 0131): how big it is to
 * be — only when little is free, by as many GiB as it takes, never past the device; the sizes are statvfs's (without
 * ext4's own blocks). The growing itself is in test-strefa (TRYB_DYSK_ROSNIE). */
#include <stdarg.h>
#include <stdio.h>

#include "gosc.h"
#include "k1_test_host.h"

void loguj(const char *fmt, ...)
{
    (void)fmt;
}

int dysk_o_id(const char *id, char *urz, size_t n)
{
    (void)id, (void)urz, (void)n;
    return 0; /* no device */
}

int main(void)
{
    const unsigned p = DYSK_ZAPAS_PROGRAMU, z = DYSK_ZAPAS;
    uint64_t caly = 0, wolne = 0;

    /* enough room: it stays, whoever asks */
    EXPECT(dysk_docelowy(4096, 2000, 1984, p) == 0 && dysk_docelowy(4096, 2000, 1024, p) == 0);
    EXPECT(dysk_docelowy(4096, 2000, 256, z) == 0);
    /* short of it: the next GiB; an application that installs itself sooner than the browser */
    EXPECT(dysk_docelowy(4096, 2000, 1023, p) == 3 && dysk_docelowy(4096, 2000, 400, p) == 3);
    EXPECT(dysk_docelowy(4096, 2000, 400, z) == 0 && dysk_docelowy(4096, 2000, 255, z) == 3);
    EXPECT(dysk_docelowy(4096, 2000, 0, p) == 3 && dysk_docelowy(4096, 2984, 300, p) == 4);
    /* more at once when one GiB would not do */
    EXPECT(dysk_docelowy(8192, 2000, 100, 3000) == 5);
    /* never past the device: as far as it goes, then no more; an older K1's device; no device at all */
    EXPECT(dysk_docelowy(4096, 2000, 0, 5000) == 4 && dysk_docelowy(4096, 3968, 10, p) == 0);
    EXPECT(dysk_docelowy(2048, 2000, 10, p) == 0 && dysk_docelowy(3071, 2000, 10, p) == 0);
    EXPECT(dysk_docelowy(0, 2000, 10, p) == 0);

    /* a folder that is not there; one that is, with no device under it: nothing is asked of its file system */
    EXPECT(dysk_wolne("/nie-ma-takiego", &caly, &wolne) == -1 && dysk_powieksz("/nie-ma-takiego", p) == -1);
    EXPECT(dysk_wolne("/", &caly, &wolne) == 0 && caly > 0 && wolne <= caly);
    EXPECT(dysk_powieksz("/", 0) == 0 && dysk_powieksz("/", 0xffffffffu) == 0);
    return K1_TEST_KONIEC("test_dysk_rosnie");
}
