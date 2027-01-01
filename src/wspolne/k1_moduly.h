/* K1 — binary kernel module index (format K1M1, 0.33.0, ADR 0134).
 *
 * Generated at build time by narzedzia/indeks_modulow.py into /rdzen/jadro/sterowniki/indeks.bin (inside the dm-verity
 * image sterowniki.img), parsed and matched by ladowacz. Pure functions with strict bounds checking (host tests and
 * libFuzzer: testy/host/test_moduly.c, testy/host/fuzz_moduly.c). */
#ifndef K1_MODULY_H
#define K1_MODULY_H

#include <stddef.h>
#include <stdint.h>

#define K1_MOD_MAKS 512u
#define K1_MOD_ZAL_MAKS 8192u
#define K1_MOD_WZORCE_MAKS 65536u
#define K1_MOD_TEKST_MAKS (2u * 1024u * 1024u)
#define K1_MOD_INDEKS_MAKS (4u * 1024u * 1024u)
#define K1_MOD_ALIAS_MAKS 2048u
#define K1_LAD_PACZKA_MAKS 65536u /* max bytes of NUL-separated modalias batch in K1_KOM_LAD_ALIAS */
#define K1_LAD_DRUGA '-'          /* before the alias of a graphics card the computer did not start its screen on (ADR 0138) */
#define K1_LAD_DM_MAKS 1023
#define K1_LAD_HWSIM_MAKS 16

enum k1_lad_test_modul {
    K1_LAD_TEST_HWSIM = 1, /* mac80211_hwsim with radios=b (test image only) */
    K1_LAD_TEST_VHCI = 2,  /* hci_vhci (test image only) */
};

struct k1_mod_naglowek {
    uint8_t magia[4]; /* "K1M1" */
    uint32_t wersja;  /* 1 */
    uint32_t n_modulow;
    uint32_t n_zal;
    uint32_t n_wzorcow;
    uint32_t tekst_bajty;
    uint32_t zastrz[2];
};

struct k1_mod_wpis {
    uint32_t nazwa_off;
    uint32_t sciezka_off;
    uint32_t dep_od;
    uint16_t dep_ile;
    uint16_t pre_ile;
    uint16_t post_ile;
    uint16_t flagi;
    uint32_t zastrz;
};

struct k1_mod_wzorzec {
    uint32_t wzorzec_off;
    uint32_t modul;
};

_Static_assert(sizeof(struct k1_mod_naglowek) == 32, "k1_mod_naglowek: unexpected layout");
_Static_assert(sizeof(struct k1_mod_wpis) == 24, "k1_mod_wpis: unexpected layout");
_Static_assert(sizeof(struct k1_mod_wzorzec) == 8, "k1_mod_wzorzec: unexpected layout");

/* Non-owning view into a validated K1M1 buffer (must remain alive and aligned to 4 bytes). */
struct k1_mod_indeks {
    uint32_t n_modulow;
    uint32_t n_zal;
    uint32_t n_wzorcow;
    uint32_t tekst_bajty;
    const struct k1_mod_wpis *moduly;
    const uint32_t *zal;
    const struct k1_mod_wzorzec *wzorce;
    const char *tekst;
};

/* Validates `n` bytes at `buf` (must be 4-byte aligned, e.g. mmap/malloc) and fills `idx`. 0 on success, -1 on error. */
int k1_moduly_otworz(const void *buf, size_t n, struct k1_mod_indeks *idx);

const char *k1_moduly_nazwa(const struct k1_mod_indeks *idx, uint32_t m);
const char *k1_moduly_sciezka(const struct k1_mod_indeks *idx, uint32_t m);

/* Iterative modalias glob matcher (*, ?, [a-z], [!a-z], \c): 1 on match, 0 otherwise. */
int k1_moduly_wzorzec(const char *wzorzec, const char *tekst);

/* Finds a module by normalized name (underscores); returns index 0..n_modulow-1, or -1 if absent. */
int k1_moduly_znajdz_nazwe(const struct k1_mod_indeks *idx, const char *nazwa);

/* Appends all distinct module indices matching `alias` to `out` (up to `maks`). Returns new count. An alias after K1_LAD_DRUGA
 * (a second graphics card) brings no driver without a bridge to the zones (K1_RODZINY_KART: BEZ — nouveau, radeon, xe): such a
 * card in a laptop would draw nothing for K1, and waking it up is where those drivers hang. */
unsigned k1_moduly_dopasuj(const struct k1_mod_indeks *idx, const char *alias, uint32_t *out, unsigned ile, unsigned maks);

/* Computes load order for `cele[0..n_celow-1]`: hard deps, pre-softdeps, module itself, post-softdeps.
 * Skips modules where `juz[m] != 0` (NULL means none loaded yet); guards against cycles. Returns count written to `plan`. */
unsigned k1_moduly_plan(const struct k1_mod_indeks *idx, const uint32_t *cele, unsigned n_celow, const uint8_t *juz,
                        uint32_t *plan, unsigned maks);

#endif
