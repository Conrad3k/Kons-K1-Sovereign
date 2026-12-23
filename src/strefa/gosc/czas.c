/* K1 gosc — the guest's clock after the computer slept (0.29.0, ADR 0109). While K1 sleeps the guest does not run and
 * its clock stands still: a page would show the hour of falling asleep, a certificate made since then would come from
 * the future. The VMM sends "czas S MS" (K1's time, UTC: seconds and thousandths); nothing else moves the guest's clock. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "czas.h"

/* The last whole "czas S MS\n" in b: 1 and the time, else 0. Seconds of K1's own range: 2020 … 2106. */
int czas_z_linii(const char *b, struct timespec *t)
{
    const char *l = NULL;
    long long s = 0;
    int ms = 0, n = 0, jest = 0;
    for (l = b; (l = strstr(l, "czas ")) != NULL; l += 5) {
        if (l != b && l[-1] != '\n')
            continue;
        if (sscanf(l, "czas %10lld %3d%n", &s, &ms, &n) == 2 && l[n] == '\n' && s >= 1577836800LL && s <= 4294967295LL && ms >= 0) {
            *t = (struct timespec){ (time_t)s, ms * 1000000L };
            jest = 1;
        }
    }
    return jest;
}
