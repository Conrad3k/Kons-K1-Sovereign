/* K1 gosc — the addresses of an application's links (linki.h): pure functions, no I/O (host test: test_linki). */
#include <stdio.h>
#include <string.h>

#include "linki.h"

int linki_adres_dobry(const char *a)
{
    size_t n = strlen(a);
    if (n <= 8 || n > LINKI_ADRES_MAKS || strncmp(a, "https://", 8) != 0)
        return 0;
    for (size_t i = 0; i < n; i++)
        if (a[i] <= 0x20 || a[i] >= 0x7f)
            return 0;
    return 1;
}

/* Past a colon, also one encoded once or more (":", "%3A", "%253A"…); NULL: something else. */
static const char *za_dwukropkiem(const char *p)
{
    if (*p == ':')
        return p + 1;
    if (*p++ != '%')
        return NULL;
    while (strncmp(p, "25", 2) == 0)
        p += 2;
    return strncmp(p, "3A", 2) == 0 || strncmp(p, "3a", 2) == 0 ? p + 2 : NULL;
}

int linki_adres_portu(const char *a)
{
    static const char tu[] = "127.0.0.1";
    for (const char *p = a; (p = strstr(p, tu)) != NULL;) {
        int port = 0, cyfr = 0;
        const char *c = za_dwukropkiem(p += sizeof tu - 1);
        for (; c != NULL && *c >= '0' && *c <= '9' && cyfr < 6; c++, cyfr++)
            port = port * 10 + (*c - '0');
        if (cyfr > 0 && port > 0 && port <= 65535)
            return port;
    }
    return 0;
}

int linki_polaczenia(const char *tcp, int port, uint16_t *klienci, int maks)
{
    const unsigned tu = 0x0100007fu, slucha = 0x0a, p = (unsigned)port; /* 127.0.0.1 as the kernel keeps it; TCP_LISTEN */
    int n = 0;
    /* "   0: 0100007F:9C40 0100007F:111D 01 …": one end, the other, the state. A connection has a line for each end; after it
     * ends, for a minute, only the end that closed first has one (TIME_WAIT) — mostly the server's. */
    for (const char *l = strchr(tcp, '\n'); l != NULL && *++l != '\0' && n < maks; l = strchr(l, '\n')) {
        unsigned a1, p1, a2, p2, stan;
        if (sscanf(l, " %*u: %8x:%4x %8x:%4x %2x", &a1, &p1, &a2, &p2, &stan) != 5 || stan == slucha || a1 != tu || a2 != tu)
            continue;
        if (p1 == p || p2 == p)
            klienci[n++] = (uint16_t)(p1 == p ? p2 : p1);
    }
    return n;
}
