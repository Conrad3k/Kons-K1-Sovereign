/* K1 host test: the addresses of an application's links (src/strefa/gosc/linki_adres.c; 0.32.7, ADR 0133) — which ones open,
 * the port a login comes back to, and the connections to it in /proc/net/tcp. */
#include <string.h>

#include "k1_test_host.h"
#include "linki.h"

static void adresy(void)
{
    char d[LINKI_ADRES_MAKS + 2];
    EXPECT(linki_adres_dobry("https://accounts.spotify.com/pl/login?continue=a%20b&x=[1]#k"));
    EXPECT(!linki_adres_dobry("http://accounts.spotify.com/") && !linki_adres_dobry("https://") && !linki_adres_dobry(""));
    EXPECT(!linki_adres_dobry("file:///home/k1/.config/spotify/prefs") && !linki_adres_dobry("--profile") &&
           !linki_adres_dobry("javascript:https://a.pl/") && !linki_adres_dobry(" https://a.pl/"));
    EXPECT(!linki_adres_dobry("https://a.pl/ b") && !linki_adres_dobry("https://a.pl/\t") && !linki_adres_dobry("https://a.pl/\x7f") &&
           !linki_adres_dobry("https://za\xc5\xbc\xc3\xb3\xc5\x82\xc4\x87.pl/"));
    memset(d, 'a', sizeof d);
    memcpy(d, "https://", 8);
    d[LINKI_ADRES_MAKS] = '\0';
    EXPECT(linki_adres_dobry(d));
    d[LINKI_ADRES_MAKS] = 'a', d[LINKI_ADRES_MAKS + 1] = '\0';
    EXPECT(!linki_adres_dobry(d));
}

static void porty(void)
{
    EXPECT(linki_adres_portu("https://accounts.spotify.com/oauth2/v2/auth?client_id=6&redirect_uri=http%3A%2F%2F127.0.0.1%3A4381"
                             "%2Flogin&scope=streaming") == 4381);
    EXPECT(linki_adres_portu("https://a.pl/?u=http://127.0.0.1:4381/login") == 4381);
    EXPECT(linki_adres_portu("https://a.pl/?c=https%3A%2F%2Fb.pl%3Fu%3Dhttp%253a%252F%252F127.0.0.1%253A8080%252Fx") == 8080);
    EXPECT(linki_adres_portu("https://a.pl/?x=127.0.0.1&u=http%3A%2F%2F127.0.0.1%3A99") == 99);
    EXPECT(linki_adres_portu("https://www.spotify.com/pl/account/") == 0 && linki_adres_portu("https://a.pl/?u=127.0.0.1") == 0 &&
           linki_adres_portu("https://a.pl/?u=127.0.0.1%3A") == 0 && linki_adres_portu("https://a.pl/?u=127.0.0.1%2F80") == 0);
    EXPECT(linki_adres_portu("https://a.pl/?u=127.0.0.1:0") == 0 && linki_adres_portu("https://a.pl/?u=127.0.0.1:65536") == 0 &&
           linki_adres_portu("https://a.pl/?u=127.0.0.1:99999999999999") == 0 && linki_adres_portu("https://a.pl/?u=127.0.0.1%") == 0);
}

static void polaczenia(void)
{
    static const char tcp[] =
        "  sl  local_address rem_address   st tx_queue rx_queue tr tm->when retrnsmt   uid  timeout inode\n"
        "   0: 0100007F:111D 00000000:0000 0A 00000000:00000000 00:00000000 00000000  1000        0 11 1 0 100 0 0 10 0\n"
        "   1: 0100007F:0438 0100007F:9C41 01 00000000:00000000 00:00000000 00000000  1000        0 12 1 0 20 4 30 10 -1\n"
        "   2: 0100007F:9C40 0100007F:111D 01 00000000:00000000 00:00000000 00000000  1001        0 13 1 0 20 4 30 10 -1\n"
        "   3: 0100007F:111D 0100007F:9C40 01 00000000:00000000 00:00000000 00000000  1000        0 14 1 0 20 4 30 10 -1\n"
        "  91: 0100007F:111D 0100007F:EC7A 06 00000000:00000000 03:00000D7B 00000000     0        0 0 3 0\n"
        "  92: 0200A8C0:9C42 0200A8C0:111D 01 00000000:00000000 00:00000000 00000000  1001        0 15 1 0 20 4 30 10 -1\n";
    uint16_t k[8] = { 0 };
    EXPECT(linki_polaczenia(tcp, 4381, k, 8) == 3 && k[0] == 0x9c40 && k[1] == 0x9c40 && k[2] == 0xec7a);
    EXPECT(linki_polaczenia(tcp, 4381, k, 1) == 1 && linki_polaczenia(tcp, 4382, k, 8) == 0);
    EXPECT(linki_polaczenia(tcp, 1080, k, 8) == 1 && k[0] == 0x9c41);
    EXPECT(linki_polaczenia("", 4381, k, 8) == 0 && linki_polaczenia("naglowek", 4381, k, 8) == 0 &&
           linki_polaczenia("a\nb\n\n   0: xyz", 4381, k, 8) == 0);
}

int main(void)
{
    adresy();
    porty();
    polaczenia();
    return K1_TEST_KONIEC("test_linki");
}
