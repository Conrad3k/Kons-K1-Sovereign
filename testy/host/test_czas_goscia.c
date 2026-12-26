/* The line "czas S MS" the guest takes K1's time from (src/strefa/gosc/czas.c, ADR 0109). */
#include "czas.h"
#include "gosc.h"
#include "k1_test_host.h"

void loguj(const char *fmt, ...)
{
    (void)fmt;
}

int main(void)
{
    struct timespec t = { 7, 7 };
    /* what the VMM sends, alone and among the other lines of one read; the last one counts */
    EXPECT(czas_z_linii("czas 1798051579 250\n", &t) == 1 && t.tv_sec == 1798051579 && t.tv_nsec == 250000000);
    EXPECT(czas_z_linii("pokazany 3\nczas 1798051580 0\nmotyw jasny\n", &t) == 1 && t.tv_sec == 1798051580 && t.tv_nsec == 0);
    EXPECT(czas_z_linii("czas 1798051580 1\nczas 1798051590 2\n", &t) == 1 && t.tv_sec == 1798051590 && t.tv_nsec == 2000000);
    /* anything else leaves the clock alone */
    t = (struct timespec){ 7, 7 };
    EXPECT(czas_z_linii("", &t) == 0);
    EXPECT(czas_z_linii("czas", &t) == 0);
    EXPECT(czas_z_linii("czas 1798051579 250", &t) == 0);           /* cut in the middle: no end of the line */
    EXPECT(czas_z_linii("czas 1798051579\n", &t) == 0);
    EXPECT(czas_z_linii("czas 1798051579 -5\n", &t) == 0);
    EXPECT(czas_z_linii("czas -1798051579 5\n", &t) == 0);
    EXPECT(czas_z_linii("czas 100 5\n", &t) == 0);                   /* 1970: a clock that was never set */
    EXPECT(czas_z_linii("czas 9999999999 5\n", &t) == 0);
    EXPECT(czas_z_linii("czas 1798051579 250 7\n", &t) == 0);
    EXPECT(czas_z_linii("czas 1798051579 1000\n", &t) == 0);
    EXPECT(czas_z_linii("motyw czas 1798051579 250\n", &t) == 0);   /* not at the start of a line */
    EXPECT(t.tv_sec == 7 && t.tv_nsec == 7);
    return K1_TEST_KONIEC("test_czas_goscia");
}
