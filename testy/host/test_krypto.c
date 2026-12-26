/* Host test of the cryptography of Wi-Fi (0.9.1 step 2, ADR 0041 T4): SHA-1 (FIPS 180-4 examples), HMAC-SHA1 (RFC 2202),
 * PBKDF2-SHA1 (RFC 6070) and the network key from a password (IEEE 802.11-2020 annex J.4), the PRF of 802.11 (annex J.3,
 * test case 1; case 2 and the keys of one connection computed from the definition with Python's hashlib/hmac — an
 * implementation that is not ours), AES-128 (FIPS 197 C.1), the key wrap (RFC 3394 4.1 and 4.2); an input split
 * anywhere gives the same digest; a changed wrapped key is refused and leaves nothing behind. */
#include <stdio.h>
#include <string.h>

#include "k1_aes.h"
#include "k1_sha1.h"
#include "k1_test_host.h"

static int hex(const uint8_t *h, size_t n, const char *oczekiwany)
{
    char t[257];
    size_t i;
    for (i = 0; i < n && i < 128; i++)
        snprintf(t + 2 * i, 3, "%02x", h[i]);
    return strlen(oczekiwany) == 2 * n && strcmp(t, oczekiwany) == 0;
}

static void z_hex(const char *s, uint8_t *b)
{
    size_t i;
    for (i = 0; s[2 * i]; i++) {
        unsigned v;
        sscanf(s + 2 * i, "%2x", &v);
        b[i] = (uint8_t)v;
    }
}

static void sha(const void *d, size_t n, uint8_t out[20])
{
    struct k1_sha1 c;
    k1_sha1_init(&c);
    k1_sha1_dodaj(&c, d, n);
    k1_sha1_koniec(&c, out);
}

static void t_sha1(void)
{
    static uint8_t milion[1000000];
    const char *dlugi = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    uint8_t h[20], h2[20];
    size_t i;
    sha("abc", 3, h);
    EXPECT(hex(h, 20, "a9993e364706816aba3e25717850c26c9cd0d89d"));
    sha(dlugi, strlen(dlugi), h);
    EXPECT(hex(h, 20, "84983e441c3bd26ebaae4aa1f95129e5e54670f1"));
    memset(milion, 'a', sizeof milion);
    sha(milion, sizeof milion, h);
    EXPECT(hex(h, 20, "34aa973cd4c4daa4f61eeb2bdbad27316534016f"));
    sha(dlugi, strlen(dlugi), h);
    for (i = 0; i <= strlen(dlugi); i++) {
        struct k1_sha1 c;
        k1_sha1_init(&c);
        k1_sha1_dodaj(&c, dlugi, i);
        k1_sha1_dodaj(&c, dlugi + i, strlen(dlugi) - i);
        k1_sha1_koniec(&c, h2);
        EXPECT(memcmp(h, h2, 20) == 0);
    }
}

static void t_hmac_pbkdf2(void)
{
    uint8_t k[80], h[20], dk[32];
    memset(k, 0x0b, 20);
    k1_hmac_sha1(k, 20, "Hi There", 8, h);
    EXPECT(hex(h, 20, "b617318655057264e28bc0b6fb378c8ef146be00"));
    k1_hmac_sha1("Jefe", 4, "what do ya want for nothing?", 28, h);
    EXPECT(hex(h, 20, "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79"));
    k1_hmac_sha1_2("Jefe", 4, "what do ya ", 11, "want for nothing?", 17, h);
    EXPECT(hex(h, 20, "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79"));
    memset(k, 0xaa, 80);
    k1_hmac_sha1(k, 80, "Test Using Larger Than Block-Size Key - Hash Key First", 54, h);
    EXPECT(hex(h, 20, "aa4ae5e15272d00e95705637ce8a3b55ed402112"));
    k1_pbkdf2_sha1("password", 8, "salt", 4, 1, dk, 20);
    EXPECT(hex(dk, 20, "0c60c80f961f0e71f3a9b524af6012062fe037a6"));
    k1_pbkdf2_sha1("password", 8, "salt", 4, 2, dk, 20);
    EXPECT(hex(dk, 20, "ea6c014dc72d6f8ccd1ed92ace1d41f0d8de8957"));
    k1_pbkdf2_sha1("password", 8, "salt", 4, 4096, dk, 20);
    EXPECT(hex(dk, 20, "4b007901b765489abead49d926f721d065a429c1"));
    k1_pbkdf2_sha1("passwordPASSWORDpassword", 24, "saltSALTsaltSALTsaltSALTsaltSALTsalt", 36, 4096, dk, 25);
    EXPECT(hex(dk, 25, "3d2eec4fe41c849b80c8d83662c0e44a8b291a964cf2f07038"));
    /* the key of a network from its password and name (annex J.4) */
    k1_pbkdf2_sha1("password", 8, "IEEE", 4, 4096, dk, 32);
    EXPECT(hex(dk, 32, "f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e"));
    k1_pbkdf2_sha1("ThisIsAPassword", 15, "ThisIsASSID", 11, 4096, dk, 32);
    EXPECT(hex(dk, 32, "0dc0d6eb90555ed6419756b9a15ec3e3209b63df707dd508d14581f8982721af"));
    k1_pbkdf2_sha1("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 32, "ZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZ", 32, 4096, dk, 32);
    EXPECT(hex(dk, 32, "becb93866bb8c3832cb777c2f559807c8c59afcb6eae734885001300a981cc62"));
}

static void t_prf(void)
{
    uint8_t k[20], w[64], pmk[32], b[76];
    memset(k, 0x0b, 20);
    k1_prf_80211(k, 20, "prefix", (const uint8_t *)"Hi There", 8, w, 64);
    EXPECT(hex(w, 64, "bcd4c650b30b9684951829e0d75f9d54b862175ed9f00606e17d8da35402ffee"
                      "75df78c3d31e0f889f012120c0862beb67753e7439ae242edb8373698356cf5a"));
    k1_prf_80211((const uint8_t *)"Jefe", 4, "prefix-2", (const uint8_t *)"what do ya want for nothing?", 28, w, 64);
    EXPECT(hex(w, 64, "47c4908e30c947521ad20be9053450ecbea23d3aa604b77326d8b3825ff7475c"
                      "06f51fb9c5313d1e9f90d897d134b72e090fc23150bc8414382043418678e700"));
    /* the keys of one connection (PRF-384, 12.7.1.3): min/max of the addresses, then of the nonces */
    z_hex("0dc0d6eb90555ed6419756b9a15ec3e3209b63df707dd508d14581f8982721af", pmk);
    z_hex("a0a1a1a3a4a5b0b1b2b3b4b5", b);
    z_hex("c0c1c2c3c4c5c6c7c8c9d0d1d2d3d4d5d6d7d8d9dadbdcdddedfe0e1e2e3e4e5", b + 12);
    z_hex("e0e1e2e3e4e5e6e7e8e9f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff000102030405", b + 44);
    k1_prf_80211(pmk, 32, "Pairwise key expansion", b, 76, w, 48);
    EXPECT(hex(w, 48, "379f9852d0199236b94e407ce4c00ec847c9edc01c2c6e5b4910caddfb3e51a7"
                      "b2360c79e9710fdd58bea93deaf06599"));
}

/* 0.31.0: a second AES, the plain one with the table of FIPS 197 5.1.1 — only here, to compare k1_aes.c (which computes the
 * substitution, in constant time) with it on many keys and blocks. */
static const uint8_t SBOX[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16,
};

static void aes_z_tablica(const uint8_t klucz[16], const uint8_t we[16], uint8_t wy[16])
{
    uint8_t k[176], s[16], t[16], rc = 1;
    int i, r;
    memcpy(k, klucz, 16);
    for (i = 16; i < 176; i++) {
        uint8_t x = k[i - 4];
        if (i % 16 < 4) {
            x = SBOX[k[i % 16 == 3 ? i - 7 : i - 3]];
            if (i % 16 == 0) {
                x ^= rc;
                rc = (uint8_t)(rc << 1 ^ (rc & 0x80 ? 0x1b : 0));
            }
        }
        k[i] = k[i - 16] ^ x;
    }
    for (i = 0; i < 16; i++)
        s[i] = we[i] ^ k[i];
    for (r = 1; r <= 10; r++) {
        for (i = 0; i < 16; i++)
            t[i] = SBOX[s[(i + 4 * (i % 4)) % 16]];
        for (i = 0; i < 16; i++) {
            uint8_t a = t[i], b = t[i / 4 * 4 + (i + 1) % 4], c = t[i / 4 * 4 + (i + 2) % 4], d = t[i / 4 * 4 + (i + 3) % 4],
                    x = a ^ b;
            s[i] = (uint8_t)(r == 10 ? a : (x << 1 ^ (x & 0x80 ? 0x1b : 0)) ^ b ^ c ^ d);
            s[i] ^= k[16 * r + i];
        }
    }
    memcpy(wy, s, 16);
}

static void t_aes_porownanie(void)
{
    uint8_t klucz[16] = { 0 }, d[16] = { 0 }, a[16], b[16], c[16];
    struct k1_aes x;
    int i, zle = 0;
    for (i = 0; i < 4000; i++) { /* each block is the key and the data of the next round: every value of a byte many times */
        aes_z_tablica(klucz, d, a);
        k1_aes_klucz(&x, klucz);
        k1_aes_szyfruj(&x, d, b);
        k1_aes_odszyfruj(&x, b, c);
        zle += memcmp(a, b, 16) != 0 || memcmp(c, d, 16) != 0;
        memcpy(i % 2 ? klucz : d, a, 16);
    }
    EXPECT(zle == 0);
}

static void t_aes(void)
{
    uint8_t kek[16], d[24], z[32], r[24], b[16];
    struct k1_aes a;
    z_hex("000102030405060708090a0b0c0d0e0f", kek);
    z_hex("00112233445566778899aabbccddeeff", d);
    k1_aes_klucz(&a, kek);
    k1_aes_szyfruj(&a, d, b);
    EXPECT(hex(b, 16, "69c4e0d86a7b0430d8cdb78070b4c55a"));
    k1_aes_odszyfruj(&a, b, b);
    EXPECT(memcmp(b, d, 16) == 0);
    k1_aes_zawin(kek, d, 16, z);
    EXPECT(hex(z, 24, "1fa68b0a8112b447aef34bd8fb5a7b829d3e862371d2cfe5"));
    EXPECT(k1_aes_rozwin(kek, z, 24, r) == 0 && memcmp(r, d, 16) == 0);
    z_hex("00112233445566778899aabbccddeeff0001020304050607", d);
    k1_aes_zawin(kek, d, 24, z);
    EXPECT(hex(z, 32, "889671106535a9f86d9f9a262f674569efa38d7535aac77527cab92855bddd6e"));
    EXPECT(k1_aes_rozwin(kek, z, 32, r) == 0 && memcmp(r, d, 24) == 0);
    z[9] ^= 1; /* a changed byte: refused, nothing left */
    memset(r, 0x55, sizeof r);
    EXPECT(k1_aes_rozwin(kek, z, 32, r) == -1);
    EXPECT(r[0] == 0 && r[23] == 0);
    kek[0] ^= 1; /* a wrong key */
    z[9] ^= 1;
    EXPECT(k1_aes_rozwin(kek, z, 32, r) == -1);
    EXPECT(k1_aes_rozwin(kek, z, 16, r) == -1 && k1_aes_rozwin(kek, z, 30, r) == -1);
}

int main(void)
{
    t_sha1();
    t_hmac_pbkdf2();
    t_prf();
    t_aes();
    t_aes_porownanie();
    return K1_TEST_KONIEC("test_krypto");
}
