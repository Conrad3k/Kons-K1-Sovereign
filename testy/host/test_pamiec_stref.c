/* K1 — host test: the memory of the zones (src/nadzorca/pamiec_stref.c): the upper limit of a zone (0.10.1 step 2, ADR
 * 0044, D2) and the rules of the rozdzielacz (T6, D3; ADR 0137, 0139). What they give in time: test_pamiec_przebieg, test_pamiec_starty. */
#include <stdio.h>

#include "k1_test_host.h"
#include "pamiec_stref.h"

/* a zone with a 2900 MiB limit, 1536 at the start, K1 holding `w_k1`, `dostepna` free in the guest */
static struct pamiec_strefy strefa(int klasa, int32_t w_k1, int32_t dostepna)
{
    return (struct pamiec_strefy){ .klasa = klasa, .granica = 2900, .start = 1536, .w_k1 = w_k1, .dostepna = dostepna };
}

static void granica(void)
{
    /* the reserve by the computer's memory (D3's recommendation) */
    EXPECT(pamiec_rezerwa_k1(3800) == 768);
    EXPECT(pamiec_rezerwa_k1(7800) == 1024);
    EXPECT(pamiec_rezerwa_k1(64u << 10) == 1024);
    /* D2: the computer's memory minus the reserve — IdeaPad 110 (MemTotal ~3.7 GiB), X230 (~7.6 GiB) */
    EXPECT(pamiec_granica(3790, 1536, 0) == 3022);
    EXPECT(pamiec_granica(7790, 1536, 0) == 6766);
    /* never below the zone's memory at the start; whole 2 MiB; at most the maximum */
    EXPECT(pamiec_granica(1000, 1536, 0) == 1536);
    EXPECT(pamiec_granica(900, 128, 0) == 132);
    EXPECT(pamiec_granica(500, 128, 0) == 128);
    EXPECT(pamiec_granica(0, 128, 0) == 128);
    EXPECT(pamiec_granica(1u << 20, 1536, 0) == PAMIEC_STREFY_MAKS);
    EXPECT(pamiec_granica(3791, 1536, 0) % 2 == 0);
    /* its own upper limit (ADR 0137): only downwards, never below the memory at the start */
    EXPECT(pamiec_granica(31000, 768, 4096) == 4096);
    EXPECT(pamiec_granica(3790, 768, 4096) == 3022);
    EXPECT(pamiec_granica(31000, 768, 3001) == 3000);
    EXPECT(pamiec_granica(31000, 768, 512) == 768);
}

static int32_t przydzial(const struct pamiec_strefy *z)
{
    return (int32_t)z->granica - z->cel;
}

static void moze_oddac(void)
{
    struct pamiec_strefy s = strefa(PAMIEC_FOKUS, 2400, 1200);
    /* what a balloon gives K1: the memory K1 holds the guest does not need — 2400 held, 1700 needed (2900 - 1200 free),
     * minus what its class keeps (256): 444 */
    EXPECT(pamiec_potrzeba(&s) == 1700 && pamiec_moze_oddac(&s) == 444);
    s.klasa = PAMIEC_UKRYTA; /* a hidden one keeps 128 */
    EXPECT(pamiec_moze_oddac(&s) == 572);
    /* the free pages the guest already reported are K1's: a balloon over them would give nothing */
    s = strefa(PAMIEC_UKRYTA, 400, 2000);
    EXPECT(pamiec_moze_oddac(&s) == 0);
    /* never into the free memory the guest keeps */
    s = strefa(PAMIEC_WIDOCZNA, 2400, 200);
    EXPECT(pamiec_moze_oddac(&s) == 0);
    /* the focused one never below its memory at the start (1536), nor one that opens; another gives all it does not need */
    s = strefa(PAMIEC_FOKUS, 1600, 2000);
    EXPECT(pamiec_moze_oddac(&s) == 64);
    s.klasa = PAMIEC_WIDOCZNA;
    EXPECT(pamiec_moze_oddac(&s) == 1600 - 900 - 256);
    s.startuje = 1;
    EXPECT(pamiec_moze_oddac(&s) == 64);
    /* old statistics (more free than the guest can have): never below two zapasy */
    s = strefa(PAMIEC_WIDOCZNA, 2800, 2800), s.cel = s.balon = 2000;
    EXPECT(pamiec_potrzeba(&s) == 0 && pamiec_moze_oddac(&s) == (2900 - 2000) - 2 * 256);
    /* statistics not known yet; a balloon that broke its word: nothing from that zone */
    s = strefa(PAMIEC_UKRYTA, 2400, -1);
    EXPECT(pamiec_potrzeba(&s) == -1 && pamiec_moze_oddac(&s) == 0);
    s = strefa(PAMIEC_UKRYTA, 2400, 1200), s.nie_oddaje = 1;
    EXPECT(pamiec_moze_oddac(&s) == 0);
}

/* A session that opens: from its first moment it has a share, and nobody can take memory K1 does not have. */
static void otwieranie(void)
{
    struct pamiec_strefy s[2];
    int z;
    s[0] = strefa(PAMIEC_FOKUS, 0, -1), s[0].startuje = 1;
    EXPECT(pamiec_rozdziel(3300, 768, s, 1, &z) == PAMIEC_DOBRZE && przydzial(&s[0]) == 3300 - 768 - 128 && z == -1);
    /* a second one on top of it: both may be as big as at the start, what is left is shared by the weights */
    s[0].klasa = PAMIEC_UKRYTA, s[0].w_k1 = 200, s[0].start = 768;
    s[1] = strefa(PAMIEC_FOKUS, 0, -1), s[1].startuje = 1;
    EXPECT(pamiec_rozdziel(3100, 768, s, 2, &z) == PAMIEC_DOBRZE);
    EXPECT(przydzial(&s[0]) == 768 + 100 / 7 && przydzial(&s[1]) == 1536 + 100 * 6 / 7);
    /* what it may count on: the memory K1 has, what the others can give, less what was promised to one that opens */
    EXPECT(pamiec_na_nowa(3100, s, 1) == 3100 - (768 - 200));
    s[0] = strefa(PAMIEC_UKRYTA, 2400, 1200);
    EXPECT(pamiec_na_nowa(900, s, 1) == 900 + 572 && pamiec_na_nowa(900, s, 0) == 900);
}

static void plan(void)
{
    struct pamiec_strefy s[3];
    int z;
    /* so much memory that no guest would fill it: no balloons */
    s[0] = strefa(PAMIEC_FOKUS, 1000, 2400), s[1] = strefa(PAMIEC_UKRYTA, 1000, 2400);
    EXPECT(pamiec_rozdziel(9000, 1024, s, 2, &z) == PAMIEC_DOBRZE && s[0].cel == 0 && s[1].cel == 0);
    EXPECT(pamiec_rozdziel(500, 768, s, 0, &z) == PAMIEC_DOBRZE);
    /* the memory the guests do not hold is promised only as far as K1 has it — long before it is short */
    s[0] = strefa(PAMIEC_FOKUS, 1200, 2000), s[1] = strefa(PAMIEC_UKRYTA, 1200, 2000);
    EXPECT(pamiec_rozdziel(1700, 768, s, 2, &z) == PAMIEC_DOBRZE);
    EXPECT(przydzial(&s[0]) + przydzial(&s[1]) <= 2400 + 1700 - 768 - 128 && przydzial(&s[0]) > przydzial(&s[1]));
    /* what everybody needs comes before anybody's page cache: the focused one holds 1100 of it, the hidden one misses 300 */
    s[0] = strefa(PAMIEC_FOKUS, 2000, 1100 + 900), s[0].cel = s[0].balon = 0;
    s[1] = strefa(PAMIEC_UKRYTA, 500, 20), s[1].cel = s[1].balon = 2400;
    EXPECT(pamiec_rozdziel(500, 768, s, 2, &z) == PAMIEC_DOBRZE);
    EXPECT(przydzial(&s[1]) >= 480 + 128 - 32 && przydzial(&s[0]) == 2000 - 256); /* …but a step at a time */
    /* the hidden one gives a quarter of what it holds in a second, not all of its 1500 MiB of files at once */
    s[0] = strefa(PAMIEC_FOKUS, 2400, 100), s[1] = strefa(PAMIEC_UKRYTA, 2400, 2000);
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_DOBRZE && przydzial(&s[1]) == 2400 - 600 && s[0].cel == 0);
    /* a small change is not worth a balloon's move */
    s[0] = strefa(PAMIEC_FOKUS, 1600, 300), s[0].cel = s[0].balon = 1000;
    EXPECT(pamiec_rozdziel(768 + 300 + 20, 768, s, 1, &z) == PAMIEC_DOBRZE && s[0].cel == 1000);
    /* a balloon that broke its word: it stays as it is, the others give */
    s[0] = strefa(PAMIEC_UKRYTA, 2400, 1200), s[0].nie_oddaje = 1, s[1] = strefa(PAMIEC_WIDOCZNA, 2400, 1200);
    EXPECT(pamiec_rozdziel(668, 768, s, 2, &z) == PAMIEC_DOBRZE && s[0].cel == 0 && przydzial(&s[1]) == 1700 + 512);
}

static void wyprzedzanie(void)
{
    struct pamiec_strefy s[2];
    struct pamiec_trend w = { 0 };
    double kiedy = 0;
    int z, bez;
    /* a session that grows by 200 MiB a second gets what it will need in three seconds — now */
    s[0] = strefa(PAMIEC_FOKUS, 1000, 500), s[0].cel = s[0].balon = 1400, s[0].start = 768;
    s[1] = strefa(PAMIEC_UKRYTA, 900, 1800), s[1].cel = s[1].balon = 400;
    EXPECT(pamiec_rozdziel(1552, 768, s, 2, &z) == PAMIEC_DOBRZE);
    bez = przydzial(&s[0]);
    s[0].cel = s[0].balon = 1400, s[0].przyrost = 200, s[1].cel = s[1].balon = 400;
    EXPECT(pamiec_rozdziel(1552, 768, s, 2, &z) == PAMIEC_DOBRZE && bez == 1000 + 725 && przydzial(&s[0]) == bez + 131);
    /* programs that wait get a whole step at once, though the guest says it has enough */
    s[0] = strefa(PAMIEC_WIDOCZNA, 1000, 800), s[0].start = 768, s[0].cel = s[0].balon = 1400, s[0].nacisk = 300;
    EXPECT(pamiec_rozdziel(1700, 768, s, 1, &z) == PAMIEC_DOBRZE && przydzial(&s[0]) >= 1500 + 256);
    /* the trend: the last seconds, never negative; not known: from the beginning */
    EXPECT(pamiec_trend(&w, 1000, 10) == 0 && pamiec_trend(&w, 1100, 11) == 100 && pamiec_trend(&w, 1300, 12) == 150);
    EXPECT(pamiec_trend(&w, 9999, 12.2) == 0); /* too soon after the last: not counted */
    EXPECT(pamiec_trend(&w, 1300, 13) == 100 && pamiec_trend(&w, 1300, 14) == 66 && pamiec_trend(&w, 900, 15) == 0);
    EXPECT(pamiec_trend(&w, -1, 16) == 0 && w.ile == 0 && pamiec_trend(&w, 500, 17) == 0);
    /* it hurt: not squeezed again for half a minute */
    EXPECT(!pamiec_boli(&kiedy, 100, 5) && pamiec_boli(&kiedy, 150, 6) && pamiec_boli(&kiedy, 0, 35) && !pamiec_boli(&kiedy, 0, 36));
}

static void sciskanie(void)
{
    struct pamiec_strefy s[2];
    int z;
    /* no page cache left anywhere: the hidden guest is squeezed (the memory its programs do not touch goes to its zram), a step
     * a second; the one with the focus never */
    s[0] = strefa(PAMIEC_FOKUS, 2500, 100), s[1] = strefa(PAMIEC_UKRYTA, 2000, 920);
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_DOBRZE && przydzial(&s[1]) == 2000 - 192 && s[0].cel == 0);
    /* …not below half of its memory at the start and its kernel's tables */
    s[1] = strefa(PAMIEC_UKRYTA, 1536 / 2 + 2900 / 32 + 50, 0), s[1].cel = s[1].balon = 2900 - s[1].w_k1;
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_MALO && przydzial(&s[1]) == 1536 / 2 + 2900 / 32);
    /* …not while it hurts, nor one that opens: then memory is short */
    s[1] = strefa(PAMIEC_UKRYTA, 2000, 20), s[1].cel = s[1].balon = 900, s[1].boli = 1;
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_MALO && przydzial(&s[1]) >= 2000);
    s[1].boli = 0, s[1].startuje = 1;
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_MALO && przydzial(&s[1]) >= 2000);
    /* one that is seen or heard: gently */
    s[1] = strefa(PAMIEC_WIDOCZNA, 2000, 20), s[1].cel = s[1].balon = 900;
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_DOBRZE && przydzial(&s[1]) == 2000 - 64);
}

static void malo(void)
{
    struct pamiec_strefy s[3];
    int z;
    /* short and no balloon can give more: the window (D3 (2)); critical (under a quarter of the reserve): the least important
     * zone, of these the one with the most memory, is to be closed (D3 (3)), never the focused one */
    s[0] = strefa(PAMIEC_FOKUS, 2500, 100), s[1] = strefa(PAMIEC_GRA, 600, 150), s[2] = strefa(PAMIEC_GRA, 900, 120);
    s[1].boli = s[2].boli = 1;
    EXPECT(pamiec_rozdziel(700, 768, s, 3, &z) == PAMIEC_DOBRZE); /* the reserve is there to be used: half of it */
    EXPECT(pamiec_rozdziel(300, 768, s, 3, &z) == PAMIEC_MALO && z == -1);
    EXPECT(pamiec_rozdziel(150, 768, s, 3, &z) == PAMIEC_KRYTYCZNIE && z == 2);
    EXPECT(pamiec_rozdziel(150, 768, s, 1, &z) == PAMIEC_KRYTYCZNIE && z == -1); /* only the focused one */
    /* T8: what else a zone holds counts */
    s[1].filmy = 400;
    EXPECT(pamiec_rozdziel(150, 768, s, 3, &z) == PAMIEC_KRYTYCZNIE && z == 1);
    /* a hidden one goes before a bigger one that plays or is seen */
    s[1] = strefa(PAMIEC_WIDOCZNA, 2400, 100), s[2] = strefa(PAMIEC_UKRYTA, 700, 100), s[1].boli = s[2].boli = 1;
    EXPECT(pamiec_rozdziel(150, 768, s, 3, &z) == PAMIEC_KRYTYCZNIE && z == 2);
    /* short, but a balloon can still give more next second (the step): not the window yet */
    s[0] = strefa(PAMIEC_WIDOCZNA, 2400, 1200);
    EXPECT(pamiec_rozdziel(100, 768, s, 1, &z) == PAMIEC_DOBRZE && przydzial(&s[0]) == 2400 - 256);
    /* K1 has more than half of its reserve, but the session in front needs more and nobody can give it: the window too */
    s[0] = strefa(PAMIEC_FOKUS, 2000, 10), s[0].cel = s[0].balon = 900;
    EXPECT(pamiec_rozdziel(390, 768, s, 1, &z) == PAMIEC_MALO);
}

static int32_t los(int32_t n)
{
    static uint32_t x = 20270101;
    x = x * 1103515245u + 12345u;
    return (int32_t)(x >> 8) % n;
}

/* Whatever the numbers are: the targets stay within the limits, nothing is taken abruptly, nothing is promised that K1 does not
 * have. */
static void zawsze(void)
{
    for (int k = 0; k < 20000; k++) {
        struct pamiec_strefy s[4], b[4];
        int n, z, r, dobrze = 1;
        int64_t ma, obiecane = 0, bylo = 0;
        n = 1 + los(4), ma = los(9000);
        for (int i = 0; i < n; i++) {
            s[i] = strefa(los(4), los(2900), los(8) ? los(2900) : -1);
            s[i].balon = los(3) ? los(2900 - s[i].w_k1 + 1) : 0, s[i].cel = los(3) ? s[i].balon : los(2901);
            s[i].nacisk = los(5) ? 0 : los(1001), s[i].boli = los(4) == 0, s[i].startuje = los(4) == 0, s[i].przyrost = los(400);
            s[i].nie_oddaje = los(9) == 0;
            b[i] = s[i];
            bylo += przydzial(&s[i]) > s[i].w_k1 ? przydzial(&s[i]) - s[i].w_k1 : 0;
        }
        r = pamiec_rozdziel(ma, 1024, s, n, &z);
        dobrze &= r >= PAMIEC_DOBRZE && r <= PAMIEC_KRYTYCZNIE && z >= -1 && z < n && (z < 0 || s[z].klasa != PAMIEC_FOKUS);
        for (int i = 0; i < n; i++) {
            int32_t mial = b[i].w_k1 < przydzial(&b[i]) ? b[i].w_k1 : przydzial(&b[i]);
            int32_t krok = b[i].w_k1 / 4 > 128 ? b[i].w_k1 / 4 : 128;
            dobrze &= s[i].cel >= 0 && s[i].cel <= 2900 && przydzial(&s[i]) >= mial - krok;
            dobrze &= !(s[i].klasa == PAMIEC_FOKUS && przydzial(&b[i]) >= 1536 && przydzial(&s[i]) < 1536 && !s[i].nie_oddaje);
            obiecane += przydzial(&s[i]) > s[i].w_k1 ? przydzial(&s[i]) - s[i].w_k1 : 0;
        }
        if (ma < 5000 && obiecane > bylo) /* below that no zone here goes without a balloon */
            dobrze &= obiecane <= (ma > 512 ? ma - 512 : 0) + 4;
        if (!dobrze)
            printf("  przypadek %d: ma %lld, stref %d\n", k, (long long)ma, n);
        EXPECT(dobrze);
        if (!dobrze)
            break;
    }
}

static void obietnica(void)
{
    struct pamiec_obietnica o = { 0 };
    EXPECT(pamiec_obietnica(&o, 500, 0, 100) == 0 && pamiec_obietnica(&o, 500, 0, 104.9) == 0);
    EXPECT(pamiec_obietnica(&o, 500, 10, 105) == 0);   /* it moves: a new term */
    EXPECT(pamiec_obietnica(&o, 500, 10, 109.9) == 0);
    EXPECT(pamiec_obietnica(&o, 500, 10, 110) == 1 && o.zla_do == 120);
    EXPECT(pamiec_obietnica(&o, 500, 10, 115) == 0 && o.zla_do == 120); /* said once; nothing expected until 120 */
    EXPECT(pamiec_obietnica(&o, 500, 10, 120) == 0 && pamiec_obietnica(&o, 500, 10, 125) == 1); /* asked again */
    EXPECT(pamiec_obietnica(&o, 500, 500, 140) == 0 && o.zla_do == 0 && o.od == 0); /* done: clean */
    EXPECT(pamiec_obietnica(&o, 100, 500, 141) == 0 && o.od == 0);                  /* a shrinking balloon promises nothing */
}

int main(void)
{
    granica();
    moze_oddac();
    otwieranie();
    plan();
    wyprzedzanie();
    sciskanie();
    malo();
    zawsze();
    obietnica();
    return K1_TEST_KONIEC("test_pamiec_stref");
}
