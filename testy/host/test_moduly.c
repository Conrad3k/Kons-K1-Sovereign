/* Host unit tests for K1M1 binary module index, glob matcher, and dependency planner (src/wspolne/k1_moduly.c). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "k1_moduly.h"
#include "k1_test_host.h"

struct bud {
    struct k1_mod_wpis mod[16];
    uint32_t zal[64];
    struct k1_mod_wzorzec wz[32];
    char tekst[4096];
    uint32_t n_mod, n_zal, n_wz, n_tek;
};

static uint32_t dodaj_tekst(struct bud *b, const char *s)
{
    uint32_t off = b->n_tek;
    size_t dl = strlen(s) + 1;
    memcpy(b->tekst + off, s, dl);
    b->n_tek += (uint32_t)dl;
    return off;
}

static uint32_t dodaj_mod(struct bud *b, const char *nazwa, const char *sciezka)
{
    uint32_t i = b->n_mod++;
    memset(&b->mod[i], 0, sizeof b->mod[i]);
    b->mod[i].nazwa_off = dodaj_tekst(b, nazwa);
    b->mod[i].sciezka_off = dodaj_tekst(b, sciezka);
    return i;
}

static void ustaw_zal(struct bud *b, uint32_t m, const uint32_t *dep, uint16_t nd, const uint32_t *pre, uint16_t npre,
                      const uint32_t *post, uint16_t npost)
{
    b->mod[m].dep_od = b->n_zal;
    b->mod[m].dep_ile = nd;
    b->mod[m].pre_ile = npre;
    b->mod[m].post_ile = npost;
    for (uint16_t i = 0; i < nd; i++)
        b->zal[b->n_zal++] = dep[i];
    for (uint16_t i = 0; i < npre; i++)
        b->zal[b->n_zal++] = pre[i];
    for (uint16_t i = 0; i < npost; i++)
        b->zal[b->n_zal++] = post[i];
}

static void dodaj_wz(struct bud *b, const char *wzorzec, uint32_t m)
{
    uint32_t i = b->n_wz++;
    b->wz[i].wzorzec_off = dodaj_tekst(b, wzorzec);
    b->wz[i].modul = m;
}

static size_t zloz(const struct bud *b, uint8_t *out, size_t maks)
{
    struct k1_mod_naglowek h;
    size_t pos = 0;
    memset(&h, 0, sizeof h);
    memcpy(h.magia, "K1M1", 4);
    h.wersja = 1;
    h.n_modulow = b->n_mod;
    h.n_zal = b->n_zal;
    h.n_wzorcow = b->n_wz;
    h.tekst_bajty = b->n_tek;
    size_t s_mod = b->n_mod * sizeof(struct k1_mod_wpis);
    size_t s_zal = b->n_zal * sizeof(uint32_t);
    size_t s_wz = b->n_wz * sizeof(struct k1_mod_wzorzec);
    if (sizeof h + s_mod + s_zal + s_wz + b->n_tek > maks)
        return 0;
    memcpy(out + pos, &h, sizeof h), pos += sizeof h;
    memcpy(out + pos, b->mod, s_mod), pos += s_mod;
    memcpy(out + pos, b->zal, s_zal), pos += s_zal;
    memcpy(out + pos, b->wz, s_wz), pos += s_wz;
    memcpy(out + pos, b->tekst, b->n_tek), pos += b->n_tek;
    return pos;
}

static void test_wzorzec(void)
{
    EXPECT(k1_moduly_wzorzec("abc", "abc") == 1);
    EXPECT(k1_moduly_wzorzec("abc", "abd") == 0);
    EXPECT(k1_moduly_wzorzec("pci:v00008086d0000*sv*sd*bc03sc*i*", "pci:v00008086d00000166sv000017AAsd000021FAbc03sc00i00") == 1);
    EXPECT(k1_moduly_wzorzec("pci:v00008086d0000*sv*sd*bc03sc*i*", "pci:v00001002d00001681sv00001043sd00001A12bc03sc00i00") == 0);
    EXPECT(k1_moduly_wzorzec("a?c", "axc") == 1 && k1_moduly_wzorzec("a?c", "ac") == 0);
    EXPECT(k1_moduly_wzorzec("a[0-9]b", "a7b") == 1 && k1_moduly_wzorzec("a[0-9]b", "azb") == 0);
    EXPECT(k1_moduly_wzorzec("a[!0-9]b", "azb") == 1 && k1_moduly_wzorzec("a[!0-9]b", "a7b") == 0);
    EXPECT(k1_moduly_wzorzec("a[^0-9]b", "azb") == 1 && k1_moduly_wzorzec("a[^0-9]b", "a7b") == 0);
    EXPECT(k1_moduly_wzorzec("a[]b]c", "a]c") == 1 && k1_moduly_wzorzec("a[]b]c", "abc") == 1);
    EXPECT(k1_moduly_wzorzec("a\\*b\\?c", "a*b?c") == 1 && k1_moduly_wzorzec("a\\*b\\?c", "axbyc") == 0);
    EXPECT(k1_moduly_wzorzec("a[unclosed", "a[unclosed") == 1 && k1_moduly_wzorzec("a[unclosed", "ax") == 0);
    EXPECT(k1_moduly_wzorzec("***", "") == 1 && k1_moduly_wzorzec("", "") == 1 && k1_moduly_wzorzec("", "a") == 0);
    EXPECT(k1_moduly_wzorzec(NULL, "a") == 0 && k1_moduly_wzorzec("a", NULL) == 0);
    /* pathological pattern: linear time, no exponential backtracking */
    EXPECT(k1_moduly_wzorzec("*a*a*a*a*a*a*a*a*a*a*b", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") == 0);
    EXPECT(k1_moduly_wzorzec("*a*a*a*a*a*a*a*a*a*a*b", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab") == 1);
}

static void test_poprawny_i_plan(void)
{
    struct bud b;
    _Alignas(4) uint8_t buf[8192];
    struct k1_mod_indeks idx;
    uint32_t cele[16], plan[16];
    uint8_t juz[16] = { 0 };
    memset(&b, 0, sizeof b);
    dodaj_tekst(&b, ""); /* offset 0 unused */
    uint32_t m_core = dodaj_mod(&b, "snd_hda_core", "moduly/snd-hda-core.ko");
    uint32_t m_realtek = dodaj_mod(&b, "snd_hda_codec_realtek", "moduly/snd-hda-codec-realtek.ko");
    uint32_t m_hda = dodaj_mod(&b, "snd_hda_intel", "moduly/snd-hda-intel.ko");
    uint32_t m_iwl = dodaj_mod(&b, "iwlwifi", "moduly/iwlwifi.ko");
    uint32_t m_mvm = dodaj_mod(&b, "iwlmvm", "moduly/iwlmvm.ko");
    uint32_t dep_r[] = { m_core };
    uint32_t dep_h[] = { m_core }, pre_h[] = { m_realtek };
    uint32_t post_i[] = { m_mvm }, dep_m[] = { m_iwl };
    ustaw_zal(&b, m_realtek, dep_r, 1, NULL, 0, NULL, 0);
    ustaw_zal(&b, m_hda, dep_h, 1, pre_h, 1, NULL, 0);
    ustaw_zal(&b, m_iwl, NULL, 0, NULL, 0, post_i, 1);
    ustaw_zal(&b, m_mvm, dep_m, 1, NULL, 0, NULL, 0);
    dodaj_wz(&b, "pci:v00008086d00001E20sv*sd*bc*sc*i*", m_hda);
    dodaj_wz(&b, "pci:v00008086d*sv*sd*bc04sc03i*", m_hda); /* duplicate pattern for same module */
    dodaj_wz(&b, "pci:v00008086d00002725sv*sd*bc*sc*i*", m_iwl);

    size_t n = zloz(&b, buf, sizeof buf);
    EXPECT(n > 0 && k1_moduly_otworz(buf, n, &idx) == 0);
    EXPECT(idx.n_modulow == 5 && idx.n_wzorcow == 3);
    EXPECT(strcmp(k1_moduly_nazwa(&idx, m_hda), "snd_hda_intel") == 0);
    EXPECT(strcmp(k1_moduly_sciezka(&idx, m_hda), "moduly/snd-hda-intel.ko") == 0);
    EXPECT(k1_moduly_znajdz_nazwe(&idx, "iwlwifi") == (int)m_iwl);
    EXPECT(k1_moduly_znajdz_nazwe(&idx, "nie_ma") == -1);
    EXPECT(strcmp(k1_moduly_nazwa(&idx, 99), "") == 0);

    /* deduplication when two patterns match the same module */
    unsigned ile = k1_moduly_dopasuj(&idx, "pci:v00008086d00001E20sv000017AAsd000021FAbc04sc03i00", cele, 0, 16);
    EXPECT(ile == 1 && cele[0] == m_hda);

    /* dep (snd_hda_core) -> pre-softdep (snd_hda_codec_realtek) -> snd_hda_intel */
    unsigned np = k1_moduly_plan(&idx, cele, ile, juz, plan, 16);
    EXPECT(np == 3 && plan[0] == m_core && plan[1] == m_realtek && plan[2] == m_hda);

    /* already-loaded modules are skipped */
    juz[m_core] = 1;
    np = k1_moduly_plan(&idx, cele, ile, juz, plan, 16);
    EXPECT(np == 2 && plan[0] == m_realtek && plan[1] == m_hda);

    /* iwlwifi -> post-softdep iwlmvm (even though iwlmvm depends on iwlwifi: no cycle loop) */
    ile = k1_moduly_dopasuj(&idx, "pci:v00008086d00002725sv00008086sd00000024bc02sc80i00", cele, 0, 16);
    EXPECT(ile == 1 && cele[0] == m_iwl);
    np = k1_moduly_plan(&idx, cele, ile, NULL, plan, 16);
    EXPECT(np == 2 && plan[0] == m_iwl && plan[1] == m_mvm);

    /* maks truncation */
    np = k1_moduly_plan(&idx, cele, ile, NULL, plan, 1);
    EXPECT(np == 1 && plan[0] == m_iwl);
}

static void test_cykl(void)
{
    struct bud b;
    _Alignas(4) uint8_t buf[2048];
    struct k1_mod_indeks idx;
    uint32_t plan[8], cel = 0;
    memset(&b, 0, sizeof b);
    dodaj_tekst(&b, "");
    uint32_t a = dodaj_mod(&b, "mod_a", "moduly/mod_a.ko");
    uint32_t c = dodaj_mod(&b, "mod_b", "moduly/mod_b.ko");
    ustaw_zal(&b, a, &c, 1, NULL, 0, NULL, 0);
    ustaw_zal(&b, c, &a, 1, NULL, 0, NULL, 0);
    size_t n = zloz(&b, buf, sizeof buf);
    EXPECT(n > 0 && k1_moduly_otworz(buf, n, &idx) == 0);
    unsigned np = k1_moduly_plan(&idx, &cel, 1, NULL, plan, 8);
    EXPECT(np == 2 && plan[0] == c && plan[1] == a);
}

static void test_negatywne(void)
{
    struct bud b;
    _Alignas(4) uint8_t buf[4096], kopia[4096];
    struct k1_mod_indeks idx;
    memset(&b, 0, sizeof b);
    dodaj_tekst(&b, "");
    uint32_t m0 = dodaj_mod(&b, "dobry", "moduly/dobry.ko");
    dodaj_wz(&b, "pci:*", m0);
    size_t n = zloz(&b, buf, sizeof buf);
    EXPECT(n > 0 && k1_moduly_otworz(buf, n, &idx) == 0);

    /* null, unaligned, too short, trailing byte */
    EXPECT(k1_moduly_otworz(NULL, n, &idx) == -1);
    EXPECT(k1_moduly_otworz(buf + 1, n - 1, &idx) == -1);
    EXPECT(k1_moduly_otworz(buf, 16, &idx) == -1);
    EXPECT(k1_moduly_otworz(buf, n - 1, &idx) == -1);
    EXPECT(k1_moduly_otworz(buf, n + 1, &idx) == -1);

    /* bad magic, version, reserved */
    memcpy(kopia, buf, n); kopia[0] = 'X';
    EXPECT(k1_moduly_otworz(kopia, n, &idx) == -1);
    memcpy(kopia, buf, n); ((struct k1_mod_naglowek *)kopia)->wersja = 2;
    EXPECT(k1_moduly_otworz(kopia, n, &idx) == -1);
    memcpy(kopia, buf, n); ((struct k1_mod_naglowek *)kopia)->zastrz[0] = 1;
    EXPECT(k1_moduly_otworz(kopia, n, &idx) == -1);
    memcpy(kopia, buf, n); kopia[n - 1] = 'x'; /* string table not NUL-terminated */
    EXPECT(k1_moduly_otworz(kopia, n, &idx) == -1);

    /* entry reserved/flags, bad dep range */
    memcpy(kopia, buf, n);
    ((struct k1_mod_wpis *)(kopia + sizeof(struct k1_mod_naglowek)))->flagi = 1;
    EXPECT(k1_moduly_otworz(kopia, n, &idx) == -1);
    memcpy(kopia, buf, n);
    ((struct k1_mod_wpis *)(kopia + sizeof(struct k1_mod_naglowek)))->dep_ile = 1;
    EXPECT(k1_moduly_otworz(kopia, n, &idx) == -1);

    /* bad pattern target module index */
    memcpy(kopia, buf, n);
    ((struct k1_mod_wzorzec *)(kopia + sizeof(struct k1_mod_naglowek) + sizeof(struct k1_mod_wpis)))->modul = 1;
    EXPECT(k1_moduly_otworz(kopia, n, &idx) == -1);

    /* bad paths: traversal, wrong prefix, wrong suffix, extra slash, bad name */
    const char *zle_sciezki[] = { "../dobry.ko", "moduly/../x.ko", "moduly/a/b.ko", "moduly/x.so", "moduly/.ko", "inne/a.ko" };
    for (size_t i = 0; i < sizeof zle_sciezki / sizeof zle_sciezki[0]; i++) {
        memset(&b, 0, sizeof b);
        dodaj_tekst(&b, "");
        dodaj_mod(&b, "ok", zle_sciezki[i]);
        size_t z = zloz(&b, kopia, sizeof kopia);
        EXPECT(z > 0 && k1_moduly_otworz(kopia, z, &idx) == -1);
    }
    const char *zle_nazwy[] = { "", "zly-znak", "a/b", "a.b" };
    for (size_t i = 0; i < sizeof zle_nazwy / sizeof zle_nazwy[0]; i++) {
        memset(&b, 0, sizeof b);
        dodaj_tekst(&b, "");
        dodaj_mod(&b, zle_nazwy[i], "moduly/ok.ko");
        size_t z = zloz(&b, kopia, sizeof kopia);
        EXPECT(z > 0 && k1_moduly_otworz(kopia, z, &idx) == -1);
    }
}

/* A second graphics card does not bring radeon or nouveau, its other drivers and the first card do. */
static void test_druga_karta(void)
{
    static struct bud b;
    static uint8_t _Alignas(8) buf[16384];
    struct k1_mod_indeks idx;
    uint32_t cele[16];
    uint32_t amd = dodaj_mod(&b, "amdgpu", "moduly/amdgpu.ko"), rad = dodaj_mod(&b, "radeon", "moduly/radeon.ko");
    uint32_t nou = dodaj_mod(&b, "nouveau", "moduly/nouveau.ko");
    const char *stara = "pci:v00001002d00006840sv0000103Csd000017F1bc03sc00i00";
    const char *nvidia = "pci:v000010DEd00002520sv00001043sd0000168Fbc03sc00i00";
    char druga[128];
    size_t n;
    dodaj_wz(&b, "pci:v00001002d00001681sv*sd*bc*sc*i*", amd);
    dodaj_wz(&b, "pci:v00001002d00006840sv*sd*bc*sc*i*", rad);
    dodaj_wz(&b, "pci:v000010DEd*sv*sd*bc03sc*i*", nou);
    n = zloz(&b, buf, sizeof buf);
    EXPECT(k1_moduly_otworz(buf, n, &idx) == 0);
    EXPECT(k1_moduly_dopasuj(&idx, stara, cele, 0, 16) == 1 && cele[0] == rad);
    EXPECT(k1_moduly_dopasuj(&idx, nvidia, cele, 0, 16) == 1 && cele[0] == nou);
    snprintf(druga, sizeof druga, "%c%s", K1_LAD_DRUGA, stara);
    EXPECT(k1_moduly_dopasuj(&idx, druga, cele, 0, 16) == 0);
    snprintf(druga, sizeof druga, "%c%s", K1_LAD_DRUGA, nvidia);
    EXPECT(k1_moduly_dopasuj(&idx, druga, cele, 0, 16) == 0);
    EXPECT(k1_moduly_dopasuj(&idx, "-pci:v00001002d00001681sv00001043sd0000168Fbc03sc80i00", cele, 0, 16) == 1 && cele[0] == amd);
    EXPECT(k1_moduly_dopasuj(&idx, "-", cele, 0, 16) == 0 && k1_moduly_dopasuj(&idx, "", cele, 0, 16) == 0);
}

int main(void)
{
    test_wzorzec();
    test_poprawny_i_plan();
    test_cykl();
    test_negatywne();
    test_druga_karta();
    return K1_TEST_KONIEC("test_moduly");
}
