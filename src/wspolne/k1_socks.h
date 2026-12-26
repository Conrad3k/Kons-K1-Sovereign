/* K1 — what the relay in a zone gets as an answer to its SOCKS5 request (RFC 1928 §6): the codes the zone's connector decides
 * (src/lacznik) and the reply its VMM writes (src/strefa/polaczenia.c). */
#ifndef K1_SOCKS_H
#define K1_SOCKS_H

#include <stdint.h>
#include <string.h>

enum { SOCKS_OK = 0, SOCKS_BLAD = 1, SOCKS_NIE_WOLNO = 2, SOCKS_BRAK_SIECI = 3, SOCKS_BRAK_HOSTA = 4,
       SOCKS_ODMOWA = 5, SOCKS_POLECENIE = 7, SOCKS_TYP_ADRESU = 8 };

/* The 10-byte reply with code `kod` and the bound address 0.0.0.0:0. */
static inline void socks_odpowiedz(uint8_t o[10], int kod)
{
    memset(o, 0, 10);
    o[0] = 5;
    o[1] = (uint8_t)kod;
    o[3] = 1;
}

#endif
