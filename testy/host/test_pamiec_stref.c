/* K1 — host test: the memory of the zones (src/nadzorca/pamiec_stref.c): the upper limit of a zone (0.10.1 step 2, ADR
 * 0044, D2) and the rules of the rozdzielacz (T6, D3; ADR 0137). What they give in time: test_pamiec_przebieg. */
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

/* The guest after its balloon took `cel`: K1 holds `zysk` less of it, its free memory is smaller by the balloon. */
static void oddal(struct pamiec_strefy *z, int32_t zysk)
{
    z->dostepna -= z->cel - z->balon;
    z->balon = z->cel;
    z->w_k1 -= zysk;
}

static void moze_oddac(void)
{
    struct pamiec_strefy s = strefa(PAMIEC_FOKUS, 2400, 1200);
    /* what a balloon gives K1: the memory K1 holds the guest does not need — 2400 held, 1700 needed (2900 - 1200 free),
     * minus what its class keeps (256): 444 */
    EXPECT(pamiec_moze_oddac(&s) == 444);
    s.klasa = PAMIEC_UKRYTA; /* a hidden one keeps 128 */
    EXPECT(pamiec_moze_oddac(&s) == 572);
    /* the free pages the guest already reported are K1's: a balloon over them would give nothing */
    s = strefa(PAMIEC_UKRYTA, 400, 2000);
    EXPECT(pamiec_moze_oddac(&s) == 0);
    /* never into the free memory the guest keeps */
    s = strefa(PAMIEC_WIDOCZNA, 2400, 200);
    EXPECT(pamiec_moze_oddac(&s) == 0);
    /* the focused one never below its memory at the start (1536); another gives all it does not need */
    s = strefa(PAMIEC_FOKUS, 1600, 2000);
    EXPECT(pamiec_moze_oddac(&s) == 64);
    s.klasa = PAMIEC_WIDOCZNA;
    EXPECT(pamiec_moze_oddac(&s) == 1600 - 900 - 256);
    /* old statistics (more free than the guest can have): never below two zapasy */
    s = strefa(PAMIEC_WIDOCZNA, 2800, 2800), s.cel = s.balon = 2000;
    EXPECT(pamiec_moze_oddac(&s) == 2800 - (2900 - 2388) - (2800 - (2900 - 2000)));
    /* statistics not known yet; a balloon that broke its word: nothing from that zone */
    s = strefa(PAMIEC_UKRYTA, 2400, -1);
    EXPECT(pamiec_moze_oddac(&s) == 0);
    s = strefa(PAMIEC_UKRYTA, 2400, 1200), s.nie_oddaje = 1;
    EXPECT(pamiec_moze_oddac(&s) == 0);
}

static void branie(void)
{
    struct pamiec_strefy s[3];
    int z;
    /* plenty of memory: nothing changes; no zone: not the zones' business */
    s[0] = strefa(PAMIEC_FOKUS, 2400, 1200), s[1] = strefa(PAMIEC_UKRYTA, 2400, 1200);
    EXPECT(pamiec_rozdziel(2000, 768, s, 2, &z) == PAMIEC_DOBRZE && s[0].cel == 0 && s[1].cel == 0 && z == -1);
    EXPECT(pamiec_rozdziel(500, 768, s, 0, &z) == PAMIEC_DOBRZE);
    /* K1 above its reserve, but not by much: the hidden one gives already, nobody else */
    s[2] = strefa(PAMIEC_WIDOCZNA, 2400, 1200);
    EXPECT(pamiec_rozdziel(1180, 768, s, 3, &z) == PAMIEC_DOBRZE);
    EXPECT(s[1].cel == 2900 - (2400 - 100) && s[0].cel == 0 && s[2].cel == 0);
    /* below the reserve: all the hidden one can give at once (more than the old 256 a second), then the one that plays, the
     * visible one; the focused one last — here nothing is left for it to give */
    s[0] = strefa(PAMIEC_FOKUS, 2400, 1200), s[1] = strefa(PAMIEC_UKRYTA, 2400, 1200), s[2] = strefa(PAMIEC_GRA, 2400, 1200);
    EXPECT(pamiec_rozdziel(100, 768, s, 3, &z) == PAMIEC_DOBRZE);
    EXPECT(s[1].cel == 2900 - (2400 - 572) && s[2].cel == 2900 - (2400 - 96) && s[0].cel == 0);
    /* asked but not given yet counts: no new target while the balloons are on their way; given: what is still missing */
    EXPECT(pamiec_rozdziel(100, 768, s, 3, &z) == PAMIEC_DOBRZE && s[2].cel == 596 && s[0].cel == 0);
    oddal(&s[1], 572), oddal(&s[2], 96);
    EXPECT(pamiec_rozdziel(700, 768, s, 3, &z) == PAMIEC_DOBRZE && s[2].cel == 2900 - (2304 - 68) && s[0].cel == 0);
    /* a balloon that broke its word does not count as on its way: another one gives */
    s[0] = strefa(PAMIEC_FOKUS, 2400, 1200), s[1] = strefa(PAMIEC_WIDOCZNA, 2400, 1200);
    s[1].cel = 756, s[1].nie_oddaje = 1;
    EXPECT(pamiec_rozdziel(668, 768, s, 2, &z) == PAMIEC_DOBRZE && s[0].cel == 2900 - (2400 - 100) && s[1].cel == 756);
    /* among equals the one with the most to give first */
    s[0] = strefa(PAMIEC_GRA, 2000, 900), s[1] = strefa(PAMIEC_GRA, 2400, 1200), s[2] = strefa(PAMIEC_FOKUS, 2400, 1200);
    EXPECT(pamiec_rozdziel(668, 768, s, 3, &z) == PAMIEC_DOBRZE && s[1].cel == 600 && s[0].cel == 0 && s[2].cel == 0);
}

static void oddawanie(void)
{
    struct pamiec_strefy s[2];
    int z;
    /* the focused one runs out of room under its balloon while K1 has only its reserve: in the same call it gets what the
     * hidden one can give, and the hidden one is asked for it — its page cache (572) and the rest squeezed */
    s[0] = strefa(PAMIEC_FOKUS, 1000, 100), s[0].cel = s[0].balon = 1700;
    s[1] = strefa(PAMIEC_UKRYTA, 2400, 1200);
    EXPECT(pamiec_rozdziel(800, 768, s, 2, &z) == PAMIEC_DOBRZE && s[0].cel == 1700 - 668 && s[1].cel == 2900 - (2400 - 636));
    /* nobody can give, K1 has nothing above its reserve: its balloon stays */
    s[0] = strefa(PAMIEC_FOKUS, 1000, 100), s[0].cel = s[0].balon = 1700;
    EXPECT(pamiec_rozdziel(768, 768, s, 1, &z) == PAMIEC_DOBRZE && s[0].cel == 1700);
    /* it never takes from a more important one */
    s[0] = strefa(PAMIEC_UKRYTA, 1000, 0), s[0].cel = s[0].balon = 1700, s[0].nacisk = 400;
    s[1] = strefa(PAMIEC_FOKUS, 2400, 1200);
    EXPECT(pamiec_rozdziel(700, 768, s, 2, &z) == PAMIEC_DOBRZE && s[0].cel == 1700 && s[1].cel == 2900 - (2400 - 68));
    /* programs that wait get a whole step, though the guest says it has enough */
    s[0] = strefa(PAMIEC_WIDOCZNA, 1000, 500), s[0].cel = s[0].balon = 1400, s[0].nacisk = 300;
    EXPECT(pamiec_rozdziel(1150, 768, s, 1, &z) == PAMIEC_DOBRZE && s[0].cel == 1400 - 256);
    /* enough again (the reserve + 128; for a hidden one + 512 more): the balloons shrink, the focused one first */
    s[0] = strefa(PAMIEC_GRA, 900, 500), s[0].cel = s[0].balon = 300;
    s[1] = strefa(PAMIEC_FOKUS, 900, 900), s[1].cel = s[1].balon = 300;
    EXPECT(pamiec_rozdziel(1196, 768, s, 2, &z) == PAMIEC_DOBRZE && s[1].cel == 44 && s[0].cel == 256);
    EXPECT(pamiec_rozdziel(1400, 768, s, 2, &z) == PAMIEC_DOBRZE && s[1].cel == 0 && s[0].cel == 0);
    s[0].cel = s[0].balon = 100;
    EXPECT(pamiec_rozdziel(850, 768, s, 1, &z) == PAMIEC_DOBRZE && s[0].cel == 100); /* within the hysteresis: stays */
    s[0].klasa = PAMIEC_UKRYTA;
    EXPECT(pamiec_rozdziel(1350, 768, s, 1, &z) == PAMIEC_DOBRZE && s[0].cel == 100);
    EXPECT(pamiec_rozdziel(1600, 768, s, 1, &z) == PAMIEC_DOBRZE && s[0].cel == 0);
}

static void sciskanie(void)
{
    struct pamiec_strefy s[2];
    int z;
    /* no page cache left anywhere: the hidden guest is squeezed (its programs' memory goes to its zram), a step a second */
    s[0] = strefa(PAMIEC_FOKUS, 2500, 100), s[1] = strefa(PAMIEC_UKRYTA, 2000, 120);
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_DOBRZE && s[1].cel == 2900 - (2000 - 192) && s[0].cel == 0);
    /* …not below half of its memory at the start and its kernel's tables */
    s[1] = strefa(PAMIEC_UKRYTA, 1536 / 2 + 2900 / 32 + 50, 20);
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_MALO && s[1].cel == 2900 - (1536 / 2 + 2900 / 32));
    /* …not while it hurts, nor one that is seen or heard: then memory is short */
    s[1] = strefa(PAMIEC_UKRYTA, 2000, 120), s[1].nacisk = 200;
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_MALO && s[1].cel == 0);
    s[1] = strefa(PAMIEC_GRA, 2000, 120);
    EXPECT(pamiec_rozdziel(300, 768, s, 2, &z) == PAMIEC_MALO && s[1].cel == 0);
}

static void malo(void)
{
    struct pamiec_strefy s[3];
    int z;
    /* short and no balloon can give more: the window (D3 (2)); critical (under a quarter of the reserve): the least important
     * zone, of these the one with the most memory, is to be closed (D3 (3)), never the focused one */
    s[0] = strefa(PAMIEC_FOKUS, 2500, 100), s[1] = strefa(PAMIEC_GRA, 600, 150), s[2] = strefa(PAMIEC_GRA, 900, 120);
    EXPECT(pamiec_rozdziel(500, 768, s, 3, &z) == PAMIEC_MALO && z == -1);
    EXPECT(pamiec_rozdziel(150, 768, s, 3, &z) == PAMIEC_KRYTYCZNIE && z == 2);
    EXPECT(pamiec_rozdziel(150, 768, s, 1, &z) == PAMIEC_KRYTYCZNIE && z == -1); /* only the focused one */
    /* T8: what else a zone holds counts */
    s[1].filmy = 400;
    EXPECT(pamiec_rozdziel(150, 768, s, 3, &z) == PAMIEC_KRYTYCZNIE && z == 1);
    /* a hidden one goes before a bigger one that plays or is seen */
    s[1] = strefa(PAMIEC_WIDOCZNA, 2400, 100), s[2] = strefa(PAMIEC_UKRYTA, 700, 100);
    EXPECT(pamiec_rozdziel(150, 768, s, 3, &z) == PAMIEC_KRYTYCZNIE && z == 2);
    /* short, but a balloon can still give more next second (the step): not the window yet */
    s[0] = strefa(PAMIEC_WIDOCZNA, 2400, 1200);
    EXPECT(pamiec_rozdziel(100, 768, s, 1, &z) == PAMIEC_DOBRZE && s[0].cel == 756);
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
    branie();
    oddawanie();
    sciskanie();
    malo();
    obietnica();
    return K1_TEST_KONIEC("test_pamiec_stref");
}
