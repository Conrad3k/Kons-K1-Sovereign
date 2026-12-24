/* K1 — host test: the guest's sound card of a zone's VMM (src/strefa/dzwiek_prosby.c; 0.12.0 step 3, ADR 0054 T5). The
 * driver's way (Linux sound/virtio): PCM_INFO, SET_PARAMS, PREPARE, START, STOP, RELEASE — answered OK in the states
 * virtio allows, BAD_MSG in others; only 48 kHz, stereo and (0.12.3) the formats of DZW_FORMATY — S16, S32, FLOAT —
 * any other "not supported"; every length and field checked; a transfer's head: stream 0, whole frames of the stream's
 * format, not too long; the samples into floats without loss. 0.13.5 step 2: with the microphone the second stream —
 * the input — and its buffers; without it no stream 1 (NEGATIVE); the microphone's floats into the guest's formats. */
#include <math.h>
#include <string.h>

#include <linux/virtio_snd.h>

#include "dzwiek.h"
#include "k1_test_host.h"

static uint32_t kod(const uint8_t *odp)
{
    uint32_t v;
    memcpy(&v, odp, 4);
    return v;
}

/* A request of `n` bytes from `req`, the answer's code (0 when no answer), what to do in *zrob. */
static uint32_t prosba(struct dzw_strumien *s, const void *req, uint32_t n, int *zrob)
{
    uint8_t odp[DZW_ODPOWIEDZ_MAKS];
    int ktory;
    memset(odp, 0, sizeof odp);
    return dzw_prosba(s, 1, req, n, odp, sizeof odp, zrob, &ktory) >= 4 ? kod(odp) : 0; /* one stream: no microphone */
}

static uint32_t pcm(struct dzw_strumien *s, uint32_t k, uint32_t strumien, int *zrob)
{
    struct virtio_snd_pcm_hdr h = { { k }, strumien };
    return prosba(s, &h, sizeof h, zrob);
}

static struct virtio_snd_pcm_set_params param(uint8_t format, uint8_t rate, uint8_t kanaly, uint32_t bufor, uint32_t okres)
{
    struct virtio_snd_pcm_set_params p = { .hdr = { { VIRTIO_SND_R_PCM_SET_PARAMS }, 0 }, .buffer_bytes = bufor,
                                           .period_bytes = okres, .channels = kanaly, .format = format, .rate = rate };
    return p;
}

static void informacje(void)
{
    struct dzw_strumien s = { 0 };
    struct virtio_snd_query_info q = { { VIRTIO_SND_R_PCM_INFO }, 0, 1, sizeof(struct virtio_snd_pcm_info) };
    struct virtio_snd_pcm_info in;
    uint8_t odp[DZW_ODPOWIEDZ_MAKS];
    int zrob, ktory;
    uint32_t n = dzw_prosba(&s, 1, (const uint8_t *)&q, sizeof q, odp, sizeof odp, &zrob, &ktory);
    memcpy(&in, odp + 4, sizeof in);
    EXPECT(n == 4 + sizeof in && kod(odp) == VIRTIO_SND_S_OK && zrob == DZW_ZROB_NIC);
    EXPECT(in.formats == (1ull << VIRTIO_SND_PCM_FMT_S16 | 1ull << VIRTIO_SND_PCM_FMT_S32 | 1ull << VIRTIO_SND_PCM_FMT_FLOAT) &&
           in.rates == 1ull << VIRTIO_SND_PCM_RATE_48000 &&
           in.direction == VIRTIO_SND_D_OUTPUT && in.channels_min == 2 && in.channels_max == 2);
    EXPECT(dzw_prosba(&s, 1, (const uint8_t *)&q, sizeof q, odp, 8, &zrob, &ktory) == 4 && kod(odp) == VIRTIO_SND_S_BAD_MSG);
    EXPECT(dzw_prosba(&s, 1, (const uint8_t *)&q, sizeof q, odp, 3, &zrob, &ktory) == 0); /* no room for the header */
    q.count = 2; /* one stream only */
    EXPECT(prosba(&s, &q, sizeof q, &zrob) == VIRTIO_SND_S_BAD_MSG);
    q.count = 1;
    q.start_id = 1;
    EXPECT(prosba(&s, &q, sizeof q, &zrob) == VIRTIO_SND_S_BAD_MSG);
    q.start_id = 0;
    q.size = 8;
    EXPECT(prosba(&s, &q, sizeof q, &zrob) == VIRTIO_SND_S_BAD_MSG);
    q.size = sizeof(struct virtio_snd_pcm_info);
    EXPECT(prosba(&s, &q, sizeof q - 1, &zrob) == VIRTIO_SND_S_BAD_MSG);
    q.hdr.code = VIRTIO_SND_R_JACK_INFO;
    EXPECT(prosba(&s, &q, sizeof q, &zrob) == VIRTIO_SND_S_NOT_SUPP); /* no jacks, maps, controls */
    q.hdr.code = VIRTIO_SND_R_CHMAP_INFO;
    EXPECT(prosba(&s, &q, sizeof q, &zrob) == VIRTIO_SND_S_NOT_SUPP);
    EXPECT(prosba(&s, &q, 3, &zrob) == VIRTIO_SND_S_BAD_MSG);
    EXPECT(prosba(&s, &q, DZW_PROSBA_MAKS + 1, &zrob) == VIRTIO_SND_S_BAD_MSG);
}

static void przebieg(void)
{
    struct dzw_strumien s = { 0 };
    struct virtio_snd_pcm_set_params p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 30720, 7680);
    int zrob;
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_PREPARE, 0, &zrob) == VIRTIO_SND_S_BAD_MSG); /* before SET_PARAMS */
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_START, 0, &zrob) == VIRTIO_SND_S_BAD_MSG && zrob == DZW_ZROB_NIC);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_OK && s.stan == DZW_USTAWIONY && s.bufor == 30720 &&
           s.okres == 7680 && s.format == VIRTIO_SND_PCM_FMT_S16 && s.ramka == 4);
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_PREPARE, 1, &zrob) == VIRTIO_SND_S_BAD_MSG); /* stream 1: none */
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_PREPARE, 0, &zrob) == VIRTIO_SND_S_OK && s.stan == DZW_GOTOWY);
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_STOP, 0, &zrob) == VIRTIO_SND_S_BAD_MSG); /* not playing */
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_START, 0, &zrob) == VIRTIO_SND_S_OK && zrob == DZW_ZROB_START && s.stan == DZW_GRA);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG && s.stan == DZW_GRA); /* not while it plays */
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_RELEASE, 0, &zrob) == VIRTIO_SND_S_BAD_MSG);
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_STOP, 0, &zrob) == VIRTIO_SND_S_OK && zrob == DZW_ZROB_STOP && s.stan == DZW_STOP);
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_START, 0, &zrob) == VIRTIO_SND_S_OK && s.stan == DZW_GRA); /* a pause ended */
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_STOP, 0, &zrob) == VIRTIO_SND_S_OK);
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_RELEASE, 0, &zrob) == VIRTIO_SND_S_OK && zrob == DZW_ZROB_ZWOLNIJ &&
           s.stan == DZW_ZWOLNIONY);
    EXPECT(pcm(&s, VIRTIO_SND_R_PCM_PREPARE, 0, &zrob) == VIRTIO_SND_S_OK); /* again after RELEASE */
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_OK && s.stan == DZW_USTAWIONY);
}

static void formaty(void)
{
    struct dzw_strumien s = { 0 };
    struct virtio_snd_pcm_set_params p;
    int zrob;
    p = param(VIRTIO_SND_PCM_FMT_U8, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_NOT_SUPP && s.stan == DZW_NIC);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_44100, 2, 16384, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_NOT_SUPP);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 1, 16384, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_NOT_SUPP);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4096);
    p.features = 1;
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_NOT_SUPP);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 0); /* sizes */
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4098);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 4096 * 3 + 4, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 2048, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, DZW_BUFOR_MAKS + DZW_DANE_MAKS, DZW_DANE_MAKS);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 2 * (DZW_DANE_MAKS + 4), DZW_DANE_MAKS + 4);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG && s.stan == DZW_NIC);
    p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4096);
    p.hdr.stream_id = 1;
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG);
    /* 0.12.3: the guest's own formats — frames of 8 bytes; a period of half a frame of them is BAD_MSG */
    p = param(VIRTIO_SND_PCM_FMT_S24, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_NOT_SUPP);
    p = param(VIRTIO_SND_PCM_FMT_FLOAT64, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_NOT_SUPP);
    p = param(VIRTIO_SND_PCM_FMT_S32, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4100);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_BAD_MSG && s.stan == DZW_NIC);
    p = param(VIRTIO_SND_PCM_FMT_S32, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_OK && s.ramka == 8 && s.format == VIRTIO_SND_PCM_FMT_S32);
    p = param(VIRTIO_SND_PCM_FMT_FLOAT, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4096);
    EXPECT(prosba(&s, &p, sizeof p, &zrob) == VIRTIO_SND_S_OK && s.ramka == 8 && s.format == VIRTIO_SND_PCM_FMT_FLOAT);
    EXPECT(dzw_ramka(VIRTIO_SND_PCM_FMT_U8) == 0 && dzw_ramka(255) == 0 &&
           strcmp(dzw_format_nazwa(VIRTIO_SND_PCM_FMT_FLOAT), "FLOAT") == 0 && strcmp(dzw_format_nazwa(99), "?") == 0);
}

static void probki(void)
{
    const int16_t s16[4] = { 32767, -32768, 1, 0 };
    const int32_t s32[4] = { 2147483647, (int32_t)0x80000000u, 256, -256 };
    const float f[4] = { 0.25f, NAN, 7.0f, -0.5f };
    uint8_t b[17];
    float wyj[4];
    memcpy(b + 1, s16, sizeof s16); /* no alignment assumed (UBSan) */
    dzw_na_f32(wyj, b + 1, 2, VIRTIO_SND_PCM_FMT_S16);
    EXPECT(wyj[0] * 32768.0f == 32767.0f && wyj[1] == -1.0f && wyj[2] * 32768.0f == 1.0f && wyj[3] == 0); /* exact */
    memcpy(b + 1, s32, sizeof s32);
    dzw_na_f32(wyj, b + 1, 2, VIRTIO_SND_PCM_FMT_S32);
    EXPECT(wyj[0] == 1.0f && wyj[1] == -1.0f && wyj[2] * 8388608.0f == 1.0f && wyj[3] * 8388608.0f == -1.0f);
    memcpy(b + 1, f, sizeof f);
    dzw_na_f32(wyj, b + 1, 2, VIRTIO_SND_PCM_FMT_FLOAT); /* copied as it is: the sound service checks the numbers */
    EXPECT(wyj[0] == 0.25f && isnan(wyj[1]) && wyj[2] == 7.0f && wyj[3] == -0.5f);
    dzw_na_f32(wyj, b + 1, 2, VIRTIO_SND_PCM_FMT_U8);
    EXPECT(wyj[0] == 0 && wyj[3] == 0);
}

static void transfery(void)
{
    uint8_t h[4] = { 0, 0, 0, 0 }, zly[4] = { 1, 0, 0, 0 };
    EXPECT(dzw_transfer(h, 4, 4096, 4, DZW_WYJSCIE) == VIRTIO_SND_S_OK && dzw_transfer(h, 4, 0, 4, DZW_WYJSCIE) == VIRTIO_SND_S_OK);
    EXPECT(dzw_transfer(h, 4, DZW_DANE_MAKS, 4, DZW_WYJSCIE) == VIRTIO_SND_S_OK);
    EXPECT(dzw_transfer(h, 4, DZW_DANE_MAKS + 4, 4, DZW_WYJSCIE) == VIRTIO_SND_S_BAD_MSG);
    EXPECT(dzw_transfer(h, 4, 4098, 4, DZW_WYJSCIE) == VIRTIO_SND_S_BAD_MSG); /* half a frame */
    EXPECT(dzw_transfer(h, 3, 4096, 4, DZW_WYJSCIE) == VIRTIO_SND_S_BAD_MSG);
    EXPECT(dzw_transfer(zly, 4, 4096, 4, DZW_WYJSCIE) == VIRTIO_SND_S_BAD_MSG);
    EXPECT(dzw_transfer(h, 4, ~0ull, 4, DZW_WYJSCIE) == VIRTIO_SND_S_BAD_MSG);
    EXPECT(dzw_transfer(h, 4, 4100, 8, DZW_WYJSCIE) == VIRTIO_SND_S_BAD_MSG && dzw_transfer(h, 4, 4096, 8, DZW_WYJSCIE) == VIRTIO_SND_S_OK);
    EXPECT(dzw_transfer(h, 4, 4096, 0, DZW_WYJSCIE) == VIRTIO_SND_S_BAD_MSG); /* no SET_PARAMS yet */
}

/* 0.13.5 step 2 (ADR 0065, T5): with the microphone the card has two streams — 1 the input — and its buffers; the
 * microphone's floats into the guest's formats */
static void mikrofon(void)
{
    struct dzw_strumien s[DZW_STRUMIENIE] = { { 0 }, { 0 } };
    struct virtio_snd_query_info q = { { VIRTIO_SND_R_PCM_INFO }, 0, 2, sizeof(struct virtio_snd_pcm_info) };
    struct virtio_snd_pcm_info in[2];
    struct virtio_snd_pcm_set_params p = param(VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000, 2, 16384, 4096);
    struct virtio_snd_pcm_hdr h = { { VIRTIO_SND_R_PCM_PREPARE }, DZW_WEJSCIE };
    uint8_t odp[DZW_ODPOWIEDZ_MAKS], nagl1[4] = { 1, 0, 0, 0 }, nagl0[4] = { 0 }, g[16];
    const float f[6] = { 0.5f, -1.5f, NAN, 1.0f, -1.0f, 0.25f };
    int16_t v16[6];
    int32_t v32[2];
    float vf[2];
    int zrob, ktory;
    uint32_t n = dzw_prosba(s, 2, (const uint8_t *)&q, sizeof q, odp, sizeof odp, &zrob, &ktory);
    memcpy(in, odp + 4, sizeof in);
    EXPECT(n == 4 + sizeof in && kod(odp) == VIRTIO_SND_S_OK && in[0].direction == VIRTIO_SND_D_OUTPUT &&
           in[1].direction == VIRTIO_SND_D_INPUT && in[1].formats == in[0].formats && in[1].channels_max == 2);
    q.start_id = 1, q.count = 1;
    n = dzw_prosba(s, 2, (const uint8_t *)&q, sizeof q, odp, sizeof odp, &zrob, &ktory);
    memcpy(in, odp + 4, sizeof in[0]);
    EXPECT(n == 4 + sizeof in[0] && in[0].direction == VIRTIO_SND_D_INPUT);
    q.start_id = 1, q.count = 2; /* past the last stream */
    EXPECT(dzw_prosba(s, 2, (const uint8_t *)&q, sizeof q, odp, sizeof odp, &zrob, &ktory) == 4 &&
           kod(odp) == VIRTIO_SND_S_BAD_MSG);
    q.start_id = 1, q.count = 1; /* NEGATIVE: without the microphone there is no stream 1 */
    EXPECT(dzw_prosba(s, 1, (const uint8_t *)&q, sizeof q, odp, sizeof odp, &zrob, &ktory) == 4 &&
           kod(odp) == VIRTIO_SND_S_BAD_MSG);
    p.hdr.stream_id = DZW_WEJSCIE;
    EXPECT(dzw_prosba(s, 1, (const uint8_t *)&p, sizeof p, odp, sizeof odp, &zrob, &ktory) == 4 &&
           kod(odp) == VIRTIO_SND_S_BAD_MSG && s[1].stan == DZW_NIC);
    EXPECT(dzw_prosba(s, 2, (const uint8_t *)&p, sizeof p, odp, sizeof odp, &zrob, &ktory) == 4 && kod(odp) == VIRTIO_SND_S_OK &&
           ktory == DZW_WEJSCIE && s[1].stan == DZW_USTAWIONY && s[0].stan == DZW_NIC && s[1].ramka == 4);
    EXPECT(dzw_prosba(s, 2, (const uint8_t *)&h, sizeof h, odp, sizeof odp, &zrob, &ktory) == 4 && kod(odp) == VIRTIO_SND_S_OK);
    h.hdr.code = VIRTIO_SND_R_PCM_START;
    EXPECT(dzw_prosba(s, 2, (const uint8_t *)&h, sizeof h, odp, sizeof odp, &zrob, &ktory) == 4 && zrob == DZW_ZROB_START &&
           ktory == DZW_WEJSCIE && s[1].stan == DZW_GRA);
    h.stream_id = 2; /* a stream that does not exist */
    EXPECT(dzw_prosba(s, 2, (const uint8_t *)&h, sizeof h, odp, sizeof odp, &zrob, &ktory) == 4 &&
           kod(odp) == VIRTIO_SND_S_BAD_MSG && zrob == DZW_ZROB_NIC);
    /* the input's buffers: stream 1 only, whole frames */
    EXPECT(dzw_transfer(nagl1, 4, 4096, 4, DZW_WEJSCIE) == VIRTIO_SND_S_OK);
    EXPECT(dzw_transfer(nagl0, 4, 4096, 4, DZW_WEJSCIE) == VIRTIO_SND_S_BAD_MSG); /* the output's head on the input */
    EXPECT(dzw_transfer(nagl1, 4, 4096, 4, DZW_WYJSCIE) == VIRTIO_SND_S_BAD_MSG);
    EXPECT(dzw_transfer(nagl1, 4, 4098, 4, DZW_WEJSCIE) == VIRTIO_SND_S_BAD_MSG);
    /* the microphone's floats into the guest's format: rounded, within the range, NaN → 0 */
    dzw_z_f32((uint8_t *)v16, f, 3, VIRTIO_SND_PCM_FMT_S16);
    EXPECT(v16[0] == 16384 && v16[1] == -32767 && v16[2] == 0 && v16[3] == 32767 && v16[4] == -32767 && v16[5] == 8192);
    dzw_z_f32((uint8_t *)v32, f, 1, VIRTIO_SND_PCM_FMT_S32);
    EXPECT(v32[0] == 1073741824 && v32[1] == -2147483647);
    dzw_z_f32((uint8_t *)vf, f + 2, 1, VIRTIO_SND_PCM_FMT_FLOAT);
    EXPECT(vf[0] == 0.0f && vf[1] == 1.0f);
    memset(g, 0xab, sizeof g);
    dzw_z_f32(g, f, 2, 99); /* a format that does not exist: nothing written */
    EXPECT(g[0] == 0xab && g[15] == 0xab);
}

/* The input against Linux's driver (sound/virtio, sound/core): it knows its position only modulo its buffer of `okresy`
 * periods, and a buffer comes back to the device only when its program read it. The guest stands still for `postoj`
 * periods of the microphone, then reads everything it sees, again and again: it must see sound, whatever the length. */
static void postoj_goscia(unsigned okresy, unsigned postoj)
{
    const struct dzw_strumien s = { .stan = DZW_GRA, .bufor = okresy * 4096, .okres = 4096, .ramka = 4 };
    unsigned u_nas = okresy, pozycja = 0, przeczytane = 0; /* buffers held, the driver's position, the program's */
    uint32_t czeka = postoj * 1024;
    for (; dzw_wejscie_oddac(&s, u_nas, czeka, 1024); u_nas--, czeka -= 1024)
        pozycja = (pozycja + 1) % okresy;
    EXPECT(u_nas >= 1 || okresy == 1);
    for (int i = 0; i < 100; i++) { /* the guest works again; the microphone: a period each time */
        unsigned nowe = (pozycja + okresy - przeczytane % okresy) % okresy; /* a full circle looks like nothing */
        przeczytane += nowe;
        u_nas += nowe;
        for (czeka += 1024; dzw_wejscie_oddac(&s, u_nas, czeka, 1024); u_nas--, czeka -= 1024)
            pozycja = (pozycja + 1) % okresy;
    }
    EXPECT(okresy == 1 || przeczytane >= 90 + postoj); /* all of it, less what is on its way */
}

static void mikrofon_po_postoju(void)
{
    const struct dzw_strumien s = { .stan = DZW_GRA, .bufor = 4 * 4096, .okres = 4096, .ramka = 4 };
    const struct dzw_strumien jeden = { .stan = DZW_GRA, .bufor = 4096, .okres = 4096, .ramka = 4 };
    EXPECT(dzw_wejscie_oddac(&s, 4, 1024, 1024) && dzw_wejscie_oddac(&s, 2, 5000, 1024));
    EXPECT(!dzw_wejscie_oddac(&s, 1, 5000, 1024)); /* the last one waits for the guest's next */
    EXPECT(!dzw_wejscie_oddac(&s, 4, 1023, 1024) && !dzw_wejscie_oddac(&s, 0, 5000, 1024));
    EXPECT(dzw_wejscie_oddac(&jeden, 1, 1024, 1024) && !dzw_wejscie_oddac(&jeden, 0, 1024, 1024));
    for (unsigned okresy = 2; okresy <= 8; okresy++)
        for (unsigned postoj = 0; postoj <= 3 * okresy; postoj++)
            postoj_goscia(okresy, postoj);
}

/* The output against the same driver, a millisecond a step: `okresy` periods of `okres_ms` queued, the device plays them
 * on, the guest stands still for `postoj` ms from the moment `od`, then works again. Its interrupt handler takes what went
 * back at once; the position is looked at `zwloka` ms later (the driver's worker), again modulo the whole buffer, and the
 * program refills what it sees free. `koniec`: the program writes nothing more (the end of a sound). */
struct gosc_gra {
    unsigned u_nas, zagrane;             /* held by the device; how many of them are played */
    unsigned oddane, zabrane, widziane;  /* transfers in all: given back, taken by the driver, seen by its program */
    unsigned napisane;
    int spojrzy, zabrane_ms;
};

static void urzadzenie(const struct dzw_strumien *s, struct gosc_gra *g)
{
    g->zabrane_ms = g->zabrane == g->oddane ? g->zabrane_ms + 1 : -1;
    while (g->zagrane > 0 && dzw_wyjscie_oddac(s, g->u_nas, g->zabrane_ms))
        g->u_nas--, g->zagrane--, g->oddane++, g->zabrane_ms = -1;
}

static void gosc_ms(struct gosc_gra *g, unsigned okresy, int zwloka, int koniec)
{
    unsigned nowe;
    if (g->zabrane != g->oddane) {
        g->zabrane = g->oddane;
        g->spojrzy = g->spojrzy < 0 ? zwloka : g->spojrzy; /* the work is queued already: no second one */
    }
    if (g->spojrzy < 0 || g->spojrzy-- > 0)
        return;
    nowe = (g->zabrane - g->widziane) % okresy; /* a full circle looks like nothing */
    g->widziane += nowe;
    if (!koniec)
        g->u_nas += nowe, g->napisane += nowe;
}

/* The transfers the program wrote in 6 s of sound. */
static unsigned odtwarzanie(unsigned okresy, int okres_ms, int od, int postoj, int zwloka)
{
    const struct dzw_strumien s = { .stan = DZW_GRA, .bufor = okresy * 4096, .okres = 4096, .ramka = 4 };
    struct gosc_gra g = { .u_nas = okresy, .napisane = okresy, .spojrzy = -1 };
    int gra = 0;
    for (int t = 0; t < 6000; t++) {
        gra = g.zagrane < g.u_nas ? gra + 1 : 0;
        if (gra == okres_ms)
            gra = 0, g.zagrane++;
        urzadzenie(&s, &g);
        if (t < od || t >= od + postoj)
            gosc_ms(&g, okresy, zwloka, 0);
        EXPECT(g.u_nas <= okresy);
    }
    return g.napisane;
}

/* How long after its last sample was played the last transfer went back (ms), with a guest that works. */
static int koniec_dzwieku(unsigned okresy, int okres_ms)
{
    const struct dzw_strumien s = { .stan = DZW_GRA, .bufor = okresy * 4096, .okres = 4096, .ramka = 4 };
    struct gosc_gra g = { .u_nas = okresy, .spojrzy = -1 };
    int zagrane_t = 0;
    for (int t = 1; t < 5000; t++) {
        if (t % okres_ms == 0 && t / okres_ms <= (int)okresy)
            g.zagrane++, zagrane_t = t;
        urzadzenie(&s, &g);
        gosc_ms(&g, okresy, 1, 1);
        if (g.oddane == okresy)
            return t - zagrane_t;
    }
    return 5000;
}

static void odtwarzanie_po_postoju(void)
{
    const struct dzw_strumien s = { .stan = DZW_GRA, .bufor = 4 * 4096, .okres = 4096, .ramka = 4 };
    const struct dzw_strumien jeden = { .stan = DZW_GRA, .bufor = 4096, .okres = 4096, .ramka = 4 };
    EXPECT(dzw_wyjscie_oddac(&s, 4, -1) && dzw_wyjscie_oddac(&s, 2, 0));
    EXPECT(!dzw_wyjscie_oddac(&s, 1, -1) && !dzw_wyjscie_oddac(&s, 1, DZW_OSTATNI_MS - 1)); /* the last one waits… */
    EXPECT(dzw_wyjscie_oddac(&s, 1, DZW_OSTATNI_MS));                                       /* …not for ever */
    EXPECT(dzw_wyjscie_oddac(&jeden, 1, -1) && !dzw_wyjscie_oddac(&s, 0, 1000) && !dzw_wyjscie_oddac(&jeden, 0, 1000));
    for (unsigned okresy = 2; okresy <= 8; okresy++)
        for (int postoj = 0; postoj <= 1000; postoj += 7)
            for (int zwloka = 0; zwloka <= 10; zwloka += 5) {
                /* it plays all the time but the stall (two periods: the program is late now and then even without one) */
                unsigned bez = odtwarzanie(okresy, 21, 500, 0, zwloka) * 21;
                EXPECT(odtwarzanie(okresy, 21, 500, postoj, zwloka) * 21 + (unsigned)postoj + 100 >= bez && bez >= 4000);
            }
    for (unsigned okresy = 2; okresy <= 8; okresy++) /* the end of a sound: soon, and at once with long periods */
        EXPECT(koniec_dzwieku(okresy, 21) <= DZW_OSTATNI_MS - 21 + 2 && koniec_dzwieku(okresy, 5) <= DZW_OSTATNI_MS &&
               koniec_dzwieku(okresy, 50) == 0);
}

int main(void)
{
    mikrofon();
    mikrofon_po_postoju();
    odtwarzanie_po_postoju();
    informacje();
    przebieg();
    formaty();
    transfery();
    probki();
    return K1_TEST_KONIEC("test_virtio_dzwiek");
}
