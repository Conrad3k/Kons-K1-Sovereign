/* Host test of the kernel's log lines in the report (src/nadzorca/linia_jadra.c): which lines go there, and that no
 * address of a network card or a computer does (niezmiennik 8). */
#include <string.h>

#include "k1_test_host.h"
#include "linia_jadra.h"

static int po(const char *in, const char *ma)
{
    char b[160];
    k1_linia_jadra_oczysc(in, b, sizeof b);
    if (strcmp(b, ma) != 0)
        fprintf(stderr, "\"%s\" → \"%s\"\n", in, b);
    return strcmp(b, ma) == 0;
}

static void wybor(void)
{
    EXPECT(k1_linia_jadra_chciana("[    3.1] mt7921e 0000:04:00.0: driver own failed"));
    EXPECT(k1_linia_jadra_chciana("[    2.0] amdgpu 0000:03:00.0: amdgpu: SMU is initialized successfully!"));
    EXPECT(k1_linia_jadra_chciana("[    1.0] snd_hda_intel 0000:00:1f.3: azx_get_response timeout"));
    EXPECT(k1_linia_jadra_chciana("[    1.0] [drm] Initialized i915 1.6.0"));
    EXPECT(!k1_linia_jadra_chciana("[    0.0] Command line: console=ttynull"));
    EXPECT(!k1_linia_jadra_chciana("[    0.4] pci 0000:00:00.0: BAR 0 assigned"));
    EXPECT(!k1_linia_jadra_chciana("[    1.0] usb 1-6: SerialNumber: 0123456789"));
    EXPECT(!k1_linia_jadra_chciana(""));
}

static void adresy(void)
{
    EXPECT(po("wlan0: authenticate with aa:bb:cc:dd:ee:ff (local address=00:11:22:33:44:55)",
              "wlan0: authenticate with [mac] (local address=[mac])"));
    EXPECT(po("AA:BB:CC:DD:EE:FF", "[mac]"));
    EXPECT(po("eth0 192.168.1.20.", "eth0 [ip]."));
    EXPECT(po("from 10.0.0.1:53", "from [ip]:53"));
    /* not addresses: a PCI device, a time, a version */
    EXPECT(po("[    3.123456] mt7921e 0000:04:00.0: ASIC revision: 79220010",
              "[    3.123456] mt7921e 0000:04:00.0: ASIC revision: 79220010"));
    EXPECT(po("pcieport 0000:00:03.1: AER: 00:01:02:03", "pcieport 0000:00:03.1: AER: 00:01:02:03"));
    EXPECT(po("Linux 7.3.10 v1.6.0", "Linux 7.3.10 v1.6.0"));
    EXPECT(po("id 1234.5.6.7", "id 1234.5.6.7"));
}

static void granice(void)
{
    char b[8];
    EXPECT(po("a\tb\x1b[0m\xc4\x85", "a?b?[0m??"));
    EXPECT(po("", ""));
    k1_linia_jadra_oczysc("aa:bb:cc:dd:ee:ff", b, 4); /* cut inside the replacement: still no address */
    EXPECT(strcmp(b, "[ma") == 0);
    k1_linia_jadra_oczysc("abcdefghij", b, sizeof b);
    EXPECT(strcmp(b, "abcdefg") == 0);
    k1_linia_jadra_oczysc("abc", b, 1);
    EXPECT(b[0] == '\0');
}

int main(void)
{
    wybor();
    adresy();
    granice();
    return K1_TEST_KONIEC("test_linia_jadra");
}
