/* K1 host test: the lines of an application's settings that hold at every start (src/strefa/gosc/aplikacja_ustawienia.c;
 * 0.32.8) — added to a file that has none of them, restored when changed or doubled, the other lines left as they are. */
#include <stdlib.h>
#include <string.h>

#include "k1_test_host.h"
#include "aplikacja.h"

#define Z "network.proxy.mode=2\nnetwork.proxy.addr=\"127.0.0.1:1081@http\"\n"

/* The result for `plik` (exactly in its own memory: the sanitizer sees a read after it), or "" — no change, "!" — it does
 * not fit */
static const char *po(const char *plik, size_t maks)
{
    static char w[512];
    size_t n = strlen(plik);
    char *p = malloc(n + 1);
    int r;
    EXPECT(p != NULL && maks < sizeof w);
    memcpy(p, plik, n);
    p[n] = 'x';
    r = apl_ustawienia_zawsze(p, n, Z, w, maks);
    free(p);
    w[r > 0 ? r : 0] = '\0';
    return r < 0 ? "!" : w;
}

int main(void)
{
    char stary[] = "storage.size=1024\n";
    EXPECT(strcmp(po("", 400), Z) == 0);
    EXPECT(strcmp(po("ui.minimize_to_tray=false\nstorage.size=1024\n", 400),
                  "ui.minimize_to_tray=false\nstorage.size=1024\n" Z) == 0); /* the file of 0.32.6 and 0.32.7 */
    EXPECT(strcmp(po("storage.size=1024", 400), "storage.size=1024\n" Z) == 0); /* no end of its last line */
    /* there already, in the application's own order: nothing to write */
    EXPECT(strcmp(po("network.proxy.addr=\"127.0.0.1:1081@http\"\na=1\nnetwork.proxy.mode=2\n", 400), "") == 0);
    EXPECT(strcmp(po(Z, 400), "") == 0);
    /* one missing, changed or there twice */
    EXPECT(strcmp(po("network.proxy.mode=2\na=1\n", 400), "a=1\n" Z) == 0);
    EXPECT(strcmp(po("a=1\nnetwork.proxy.mode=1\nnetwork.proxy.addr=\"127.0.0.1:1081@http\"\nb\n\n", 400), "a=1\nb\n\n" Z) == 0);
    EXPECT(strcmp(po("network.proxy.mode=2\nnetwork.proxy.mode=2\n", 400), Z) == 0);
    EXPECT(strcmp(po(Z "network.proxy.mode=0\n", 400), Z) == 0);
    /* a key that only begins or ends the same is another one */
    EXPECT(strcmp(po("network.proxy.mode2=1\nnetwork.proxy=1\nx.network.proxy.mode=1\n", 400),
                  "network.proxy.mode2=1\nnetwork.proxy=1\nx.network.proxy.mode=1\n" Z) == 0);
    EXPECT(strcmp(po(stary, sizeof stary - 1 + sizeof Z - 1), "storage.size=1024\n" Z) == 0);
    EXPECT(strcmp(po(stary, sizeof stary - 1 + sizeof Z - 2), "!") == 0 && strcmp(po(stary, 5), "!") == 0);
    return K1_TEST_KONIEC("test_aplikacja_ustawienia");
}
