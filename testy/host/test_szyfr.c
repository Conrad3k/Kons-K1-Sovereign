/* K1 — host test of the vault's cipher (0.27.0, ADR 0099, src/skarbiec/szyfr.c): the same bytes as Monocypher's
 * crypto_aead_lock for every length up to several of the widest steps, for whole pieces and for both variants (AVX2 when
 * the processor has it, SSE2); what either seals the other opens; in place, as skarbiec does it; a changed byte anywhere
 * is refused and nothing is written. The test vector of draft-irtf-cfrg-xchacha-03, A.3.1. ASan/UBSan. */
#include <stdlib.h>
#include <string.h>

#include "k1_test_host.h"
#include "monocypher.h"
#include "szyfr.h"

#define KAWALEK (1u << 20)

static uint8_t jawne[KAWALEK], mono[KAWALEK], nasze[KAWALEK], wynik[KAWALEK];

static void losuj(uint8_t *p, size_t n)
{
    static unsigned ziarno = 27;
    for (size_t i = 0; i < n; i++)
        p[i] = (uint8_t)(rand_r(&ziarno) >> 7);
}

/* One text both ways: 0, or how many things differ. */
static int porownaj(size_t n, size_t n_ad)
{
    uint8_t klucz[32], nonce[24], ad[80], m1[16], m2[16];
    int zle = 0;
    losuj(klucz, sizeof klucz), losuj(nonce, sizeof nonce), losuj(ad, sizeof ad);
    crypto_aead_lock(mono, m1, klucz, nonce, ad, n_ad, jawne, n);
    szyfr_zamknij(nasze, m2, klucz, nonce, ad, n_ad, jawne, n);
    zle += memcmp(mono, nasze, n) != 0 || memcmp(m1, m2, 16) != 0;
    zle += crypto_aead_unlock(wynik, m2, klucz, nonce, ad, n_ad, nasze, n) != 0 || memcmp(wynik, jawne, n) != 0;
    zle += szyfr_otworz(nasze, m1, klucz, nonce, ad, n_ad, nasze, n) != 0 || memcmp(nasze, jawne, n) != 0; /* in place */
    /* one bit of the text, the mac, the additional data, the nonce: refused, the output left alone */
    if (n > 0) {
        size_t gdzie = (size_t)rand() % n;
        mono[gdzie] ^= 0x10;
        memset(wynik, 0x5a, n < 64 ? n : 64);
        zle += szyfr_otworz(wynik, m1, klucz, nonce, ad, n_ad, mono, n) == 0 || wynik[0] != 0x5a;
        mono[gdzie] ^= 0x10;
    }
    m1[n % 16] ^= 1;
    zle += szyfr_otworz(wynik, m1, klucz, nonce, ad, n_ad, mono, n) == 0;
    m1[n % 16] ^= 1;
    nonce[n % 24] ^= 1;
    zle += szyfr_otworz(wynik, m1, klucz, nonce, ad, n_ad, mono, n) == 0;
    nonce[n % 24] ^= 1;
    if (n_ad > 0) {
        ad[n_ad - 1] ^= 0x80;
        zle += szyfr_otworz(wynik, m1, klucz, nonce, ad, n_ad, mono, n) == 0;
    }
    return zle;
}

/* The published example: key 80…9f, nonce 40…57, the additional data 50 51 52 53 c0…c7. */
static void t_przyklad(void)
{
    static const char tekst[] = "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, "
                                "sunscreen would be it.";
    static const uint8_t ad[12] = { 0x50, 0x51, 0x52, 0x53, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7 };
    static const uint8_t poczatek[16] = { 0xbd, 0x6d, 0x17, 0x9d, 0x3e, 0x83, 0xd4, 0x3b,
                                          0x95, 0x76, 0x57, 0x94, 0x93, 0xc0, 0xe9, 0x39 };
    static const uint8_t mac_dobry[16] = { 0xc0, 0x87, 0x59, 0x24, 0xc1, 0xc7, 0x98, 0x79,
                                           0x47, 0xde, 0xaf, 0xd8, 0x78, 0x0a, 0xcf, 0x49 };
    uint8_t klucz[32], nonce[24], c[sizeof tekst], mac[16];
    for (unsigned i = 0; i < 32; i++)
        klucz[i] = (uint8_t)(0x80 + i);
    for (unsigned i = 0; i < 24; i++)
        nonce[i] = (uint8_t)(0x40 + i);
    szyfr_zamknij(c, mac, klucz, nonce, ad, sizeof ad, (const uint8_t *)tekst, sizeof tekst - 1);
    EXPECT(memcmp(c, poczatek, 16) == 0 && memcmp(mac, mac_dobry, 16) == 0);
}

int main(void)
{
    losuj(jawne, sizeof jawne);
    for (int wariant = 0; wariant < 2; wariant++) {
        int zle = 0;
        szyfr_wariant(wariant);
        t_przyklad();
        for (size_t n = 0; n <= 1200; n++)
            zle += porownaj(n, n % 81);
        EXPECT(zle == 0);
        for (unsigned i = 0; i < 100; i++)
            zle += porownaj((size_t)rand() % 70000, i % 81);
        EXPECT(zle == 0);
        EXPECT(porownaj(KAWALEK, 16) == 0 && porownaj(KAWALEK - 1, 36) == 0);
        printf("test_szyfr: wariant %s sprawdzony\n", szyfr_nazwa());
    }
    return K1_TEST_KONIEC("test_szyfr");
}
