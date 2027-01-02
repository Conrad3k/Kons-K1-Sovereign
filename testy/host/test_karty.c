/* Host test (0.14.8 step 3, ADR 0077 T7): which card — the graphics card for ekran (one card; two cards, the screen on
 * the second; the "dGPU only" switch: the screen on the Radeon; no screen connected at all; a card with no connectors —
 * render only), the sound card for the sound service (the HDMI of the graphics cards first, the speakers later) and the
 * card of fast graphics (0.14.8 step 5: the Radeon before the integrated card, a Radeon of its own before the APU's).
 * 0.25.0: the card of the start's picture — the frame buffer's address from boot_params and the card windows it lies in. */
#include <stdio.h>
#include <string.h>

#include "k1_karty.h"
#include "k1_rodziny_kart.h"
#include "k1_test_host.h"

static void t_zlacza(void)
{
    EXPECT(k1_zlacze_wbudowane("eDP-1") == 1);
    EXPECT(k1_zlacze_wbudowane("LVDS-1") == 1);
    EXPECT(k1_zlacze_wbudowane("DSI-2") == 1);
    EXPECT(k1_zlacze_wbudowane("HDMI-A-1") == 0);
    EXPECT(k1_zlacze_wbudowane("DP-1") == 0);
    EXPECT(k1_zlacze_wbudowane("eDPX-1") == 0);
    EXPECT(k1_zlacze_wbudowane("eDP") == 0);
    EXPECT(k1_zlacze_wbudowane("Unknown-1") == 0);
    EXPECT(k1_zlacze_wbudowane(NULL) == 0);
}

static void t_ekran(void)
{
    struct k1_karta_obrazu jedna[] = { { 0, 1, 1, 0, 0 } };
    /* Zephyrus 14 (2022): card0 = Radeon RX 6700S (HDMI, nothing connected), card1 = the integrated card with the panel */
    struct k1_karta_obrazu dwie[] = { { 0, 2, 0, 0, 0 }, { 1, 1, 1, 1, 0 } };
    /* the same with "dGPU only" in the BIOS: the panel on the Radeon, the integrated card's eDP disconnected */
    struct k1_karta_obrazu mux[] = { { 0, 2, 1, 1, 0 }, { 1, 1, 0, 0, 0 } };
    /* lid closed, a monitor on the Radeon's HDMI */
    struct k1_karta_obrazu monitor[] = { { 0, 2, 1, 0, 0 }, { 1, 1, 0, 0, 0 } };
    /* nothing connected anywhere: the card with connectors, the lowest number */
    struct k1_karta_obrazu nic[] = { { 3, 0, 0, 0, 0 }, { 2, 1, 0, 0, 0 }, { 1, 2, 0, 0, 0 } };
    /* render only (no connectors) first, then the card with the screen */
    struct k1_karta_obrazu bez[] = { { 0, 0, 0, 0, 0 }, { 1, 0, 0, 0, 0 } };
    EXPECT(k1_karta_ekranu(jedna, 1) == 0);
    EXPECT(k1_karta_ekranu(dwie, 2) == 1);
    EXPECT(k1_karta_ekranu(mux, 2) == 0);
    EXPECT(k1_karta_ekranu(monitor, 2) == 0);
    EXPECT(k1_karta_ekranu(nic, 3) == 2);
    EXPECT(k1_karta_ekranu(bez, 2) == 0);
    EXPECT(k1_karta_ekranu(dwie, 0) == -1);
    EXPECT(k1_karta_ekranu(NULL, 2) == -1);
}

/* 0.25.0: before ekran the connectors are often "unknown" — the card the firmware drew the start's picture on decides */
static void t_start(void)
{
    /* Zephyrus, hybrid mode: no status known, the start's picture on the integrated card1 (until 0.24: card0 first) */
    struct k1_karta_obrazu hybryda[] = { { 0, 2, 0, 0, 0 }, { 1, 1, 0, 0, 1 } };
    /* "dGPU only" (MUX): the picture on the Radeon card0 */
    struct k1_karta_obrazu mux[] = { { 0, 2, 0, 0, 1 }, { 1, 1, 0, 0, 0 } };
    /* the panel known as connected outranks the start's picture; the start's picture outranks a monitor connected */
    struct k1_karta_obrazu panel[] = { { 0, 2, 0, 0, 1 }, { 1, 1, 1, 1, 0 } };
    struct k1_karta_obrazu monitor[] = { { 0, 2, 1, 0, 0 }, { 1, 1, 0, 0, 1 } };
    unsigned char bp[4096];
    const char *igpu = "0x000000fc80000000 0x000000fc8fffffff 0x000000000014220c\n"
                       "0x0000000000000000 0x0000000000000000 0x0000000000000000\n"
                       "0x00000000fca00000 0x00000000fca7ffff 0x0000000000040200\n";
    EXPECT(k1_karta_ekranu(hybryda, 2) == 1);
    EXPECT(k1_karta_ekranu(mux, 2) == 0);
    EXPECT(k1_karta_ekranu(panel, 2) == 1);
    EXPECT(k1_karta_ekranu(monitor, 2) == 1);
    /* screen_info from the EFI stub (GOP): a 64-bit address, the low part, VESA; a text console, too short — none */
    memset(bp, 0, sizeof bp);
    bp[0x0f] = 0x70;
    bp[0x18] = 0x00, bp[0x19] = 0x00, bp[0x1a] = 0x80, bp[0x1b] = 0xfc; /* lfb_base 0xfc800000 */
    bp[0x3a] = 0x00; /* ext_lfb_base 0 */
    EXPECT(k1_obraz_startu(bp, sizeof bp) == 0xfc800000ull);
    bp[0x3a] = 0xfc, bp[0x36] = 0x02, bp[0x1b] = 0x80; /* ext 0xfc, VIDEO_CAPABILITY_64BIT_BASE: 0xfc80800000 */
    EXPECT(k1_obraz_startu(bp, sizeof bp) == 0xfc80800000ull);
    bp[0x36] = 0x01; /* without the capability the high part does not count */
    EXPECT(k1_obraz_startu(bp, sizeof bp) == 0x80800000ull);
    bp[0x0f] = 0x23;
    EXPECT(k1_obraz_startu(bp, sizeof bp) == 0x80800000ull);
    bp[0x0f] = 0x22;
    EXPECT(k1_obraz_startu(bp, sizeof bp) == 0);
    bp[0x0f] = 0x70;
    EXPECT(k1_obraz_startu(bp, 0x3f) == 0 && k1_obraz_startu(NULL, 4096) == 0);
    /* the card's windows (sysfs "resource"): inside, both ends, outside, unused windows, empty or broken text */
    EXPECT(k1_okno_obejmuje(igpu, 0xfc80800000ull) == 1);
    EXPECT(k1_okno_obejmuje(igpu, 0xfc80000000ull) == 1 && k1_okno_obejmuje(igpu, 0xfc8fffffffull) == 1);
    EXPECT(k1_okno_obejmuje(igpu, 0xfca10000ull) == 1);
    EXPECT(k1_okno_obejmuje(igpu, 0xfc90000000ull) == 0 && k1_okno_obejmuje(igpu, 0x10ull) == 0);
    EXPECT(k1_okno_obejmuje(igpu, 0) == 0);
    EXPECT(k1_okno_obejmuje("", 0xfc80800000ull) == 0 && k1_okno_obejmuje(NULL, 1) == 0);
    EXPECT(k1_okno_obejmuje("zle dane\n0x1 0x2 0x3\n", 1) == 0);
    EXPECT(k1_okno_obejmuje("0x1000 0x0fff 0x0\n0x0010", 0x1000) == 0); /* end before start, no end */
}

static void t_dzwiek(void)
{
    /* Zephyrus: card0 the Radeon's HDMI (D3), card1 the integrated card's HDMI (D3), card2 the analog codec (D0) */
    struct k1_wezel_dzwieku amd[] = { { 0, 3, 0 }, { 1, 3, 0 }, { 1, 7, 0 }, { 2, 0, 0 } };
    /* X230: one card, analog and HDMI */
    struct k1_wezel_dzwieku intel[] = { { 0, 3, 0 }, { 0, 0, 0 } };
    /* only the HDMI so far (the analog codec still probing) */
    struct k1_wezel_dzwieku hdmi[] = { { 1, 7, 0 }, { 0, 8, 0 }, { 0, 3, 0 } };
    struct k1_wezel_dzwieku dwie_analog[] = { { 2, 0, 0 }, { 1, 2, 0 }, { 1, 0, 0 } };
    EXPECT(k1_karta_dzwieku(amd, 4, 0) == 3);
    EXPECT(k1_karta_dzwieku(intel, 2, 0) == 1);
    EXPECT(k1_karta_dzwieku(hdmi, 3, 0) == -1);
    EXPECT(k1_karta_dzwieku(hdmi, 3, 1) == 2);
    EXPECT(k1_karta_dzwieku(dwie_analog, 3, 0) == 2);
    /* ADR 0138: a USB headset (card 3) and USB speakers put in later (card 4): the newest; its device 1 is a second output */
    struct k1_wezel_dzwieku usb[] = { { 0, 0, 0 }, { 3, 0, 1 }, { 4, 1, 1 }, { 4, 0, 1 } };
    EXPECT(k1_karta_dzwieku(usb, 1, 0) == 0 && k1_karta_dzwieku(usb, 2, 0) == 1 && k1_karta_dzwieku(usb, 4, 0) == 3);
    EXPECT(k1_karta_dzwieku(amd, 0, 1) == -1);
    EXPECT(k1_karta_dzwieku(NULL, 3, 1) == -1);
}

/* A card counts only with its controls (the last node ALSA registers). */
static void t_dzwiek_gotowe(void)
{
    struct k1_wezel_dzwieku w[] = { { 0, 3, 0 }, { 2, 0, 0 }, { 1, 0, 0 }, { 31, 0, 0 } };
    struct k1_wezel_dzwieku zle[] = { { -1, 0, 0 }, { 32, 0, 0 } };
    EXPECT(k1_dzwiek_gotowe(w, 4, 0) == 0); /* PCM nodes only: nobody could switch the outputs on yet */
    EXPECT(k1_karta_dzwieku(w, 0, 1) == -1);
    EXPECT(k1_dzwiek_gotowe(w, 4, 1u << 0 | 1u << 2) == 2); /* the monitor's card and the speakers' */
    EXPECT(w[0].karta == 0 && w[0].urz == 3 && w[1].karta == 2 && w[1].urz == 0);
    EXPECT(k1_karta_dzwieku(w, 2, 0) == 1);
    w[0] = (struct k1_wezel_dzwieku){ 31, 0, 0 };
    EXPECT(k1_dzwiek_gotowe(w, 1, 1u << 31) == 1);
    EXPECT(k1_dzwiek_gotowe(zle, 2, ~0u) == 0);
    EXPECT(k1_dzwiek_gotowe(NULL, 3, ~0u) == 0);
    /* which controllers K1 waits for: the laptop's own (AMD 1022, Intel 8086), not a graphics card's (AMD 1002, NVIDIA) */
    EXPECT(!k1_dzwiek_karty_graficznej(0x1022) && !k1_dzwiek_karty_graficznej(0x8086));
    EXPECT(k1_dzwiek_karty_graficznej(0x1002) && k1_dzwiek_karty_graficznej(0x10de));
}

static void t_mikrofon(void)
{
    /* Zephyrus G14 2022: card 0 the 680M's HDMI, 1 the ALC289 (playback 0, the headset jack records on 0), 2 the RX 6700S's
     * HDMI, 3 the ACP's digital microphone (records only) — the built-in microphone wins */
    struct k1_wezel_dzwieku odtw[] = { { 0, 3, 0 }, { 1, 0, 0 }, { 2, 3, 0 } };
    struct k1_wezel_dzwieku nagr[] = { { 1, 0, 0 }, { 3, 0, 0 } };
    /* X230 / IdeaPad: the codec card alone records (its built-in microphone on the codec): devices 2 and 0 — the lower */
    struct k1_wezel_dzwieku odtw_intel[] = { { 0, 0, 0 }, { 0, 3, 0 } };
    struct k1_wezel_dzwieku nagr_intel[] = { { 0, 2, 0 }, { 0, 0, 0 } };
    /* recording only on another card of the computer that plays too: better than no microphone */
    struct k1_wezel_dzwieku odtw_usb[] = { { 0, 0, 0 }, { 1, 0, 0 } };
    struct k1_wezel_dzwieku nagr_usb[] = { { 1, 0, 0 } };
    /* ADR 0138: a headset plays (card 4) — its own microphone, not the laptop's nor the one on the desk (card 5) */
    struct k1_wezel_dzwieku odtw_zest[] = { { 1, 0, 0 }, { 4, 0, 1 } };
    struct k1_wezel_dzwieku nagr_zest[] = { { 1, 0, 0 }, { 3, 0, 0 }, { 5, 0, 1 }, { 4, 0, 1 } };
    EXPECT(k1_mikrofon_dzwieku(nagr_zest, 4, odtw_zest, 2, 4) == 3);
    EXPECT(k1_mikrofon_dzwieku(nagr_zest, 3, odtw_zest, 2, 4) == 2); /* USB headphones without a microphone */
    EXPECT(k1_mikrofon_dzwieku(nagr_zest, 3, odtw_zest, 1, 1) == 2); /* the desk's before the laptop's */
    EXPECT(k1_mikrofon_dzwieku(nagr_zest, 2, odtw_zest, 1, 1) == 1);
    EXPECT(k1_mikrofon_dzwieku(nagr, 2, odtw, 3, 1) == 1);
    EXPECT(k1_mikrofon_dzwieku(nagr, 1, odtw, 3, 1) == 0); /* without the ACP: the jack, as before */
    EXPECT(k1_mikrofon_dzwieku(nagr_intel, 2, odtw_intel, 2, 0) == 1);
    EXPECT(k1_mikrofon_dzwieku(nagr_usb, 1, odtw_usb, 2, 0) == 0);
    nagr_usb[0].usb = 1; /* …but never a headset from USB that K1 does not play in */
    EXPECT(k1_mikrofon_dzwieku(nagr_usb, 1, odtw_usb, 2, 0) == -1);
    EXPECT(k1_mikrofon_dzwieku(nagr_zest, 1, odtw_zest, 2, 4) == 0); /* USB headphones without one on an X230: the laptop's */
    EXPECT(k1_mikrofon_dzwieku(nagr, 0, odtw, 3, 1) == -1);
    EXPECT(k1_mikrofon_dzwieku(NULL, 2, odtw, 3, 1) == -1);
    EXPECT(k1_mikrofon_dzwieku(nagr + 1, 1, NULL, 0, 1) == 0); /* no playback known: a recording-only card */
}

static void t_grafika(void)
{
    /* Zephyrus 14 (2022): renderD128 = Radeon RX 6700S (10 GB), renderD129 = the Radeon 680M of the processor (512 MB);
     * the screen on the 680M (0.15.5, ADR 0080: its card first), or — the BIOS switch "dGPU only" — on the RX 6700S */
    struct k1_wezel_grafiki zephyrus[] = { { 129, 2, 512ull << 20, 1 }, { 128, 2, 10ull << 30, 0 } };
    struct k1_wezel_grafiki zephyrus_mux[] = { { 129, 2, 512ull << 20, 0 }, { 128, 2, 10ull << 30, 1 } };
    /* the screen's card not known (no ekran yet, an unknown screen card): the stronger one, as before */
    struct k1_wezel_grafiki zephyrus_bez[] = { { 129, 2, 512ull << 20, 0 }, { 128, 2, 10ull << 30, 0 } };
    /* the screen on a card the broker does not know: never that one */
    struct k1_wezel_grafiki ekran_obcy[] = { { 128, 0, 8ull << 30, 1 }, { 129, 1, 0, 0 } };
    /* Intel + Radeon: the screen's Intel; with no screen known — the Radeon, whatever its number */
    struct k1_wezel_grafiki intel_amd[] = { { 128, 1, 0, 1 }, { 129, 2, 4ull << 30, 0 } };
    struct k1_wezel_grafiki intel_amd_bez[] = { { 128, 1, 0, 0 }, { 129, 2, 4ull << 30, 0 } };
    /* X230, IdeaPad: i915 alone */
    struct k1_wezel_grafiki intel[] = { { 128, 1, 0, 0 } };
    /* a driver the broker does not know (nouveau, virtio-gpu in a virtual machine): never */
    struct k1_wezel_grafiki obca[] = { { 128, 0, 8ull << 30, 0 } };
    struct k1_wezel_grafiki obca_i_intel[] = { { 128, 0, 8ull << 30, 0 }, { 130, 1, 0, 0 } };
    /* two equal cards: the lower number */
    struct k1_wezel_grafiki rowne[] = { { 130, 2, 1ull << 30, 0 }, { 129, 2, 1ull << 30, 0 } };
    /* a driver K1 knows but has no bridge for (xe, nouveau) is never chosen, even with the screen on it */
    struct k1_wezel_grafiki bez_mostu[] = { { 128, K1_POSR_RODZINA_XE, 0, 1 }, { 129, K1_POSR_RODZINA_NOUVEAU, 8ull << 30, 0 } };
    struct k1_wezel_grafiki nvidia_i_intel[] = { { 128, K1_POSR_RODZINA_NOUVEAU, 8ull << 30, 1 }, { 129, K1_POSR_RODZINA_I915, 0, 0 } };
    EXPECT(k1_karta_grafiki(zephyrus, 2) == 0);
    EXPECT(k1_karta_grafiki(zephyrus_mux, 2) == 1);
    EXPECT(k1_karta_grafiki(zephyrus_bez, 2) == 1);
    EXPECT(k1_karta_grafiki(ekran_obcy, 2) == 1);
    EXPECT(k1_karta_grafiki(intel_amd, 2) == 0);
    EXPECT(k1_karta_grafiki(intel_amd_bez, 2) == 1);
    EXPECT(k1_karta_grafiki(intel, 1) == 0);
    EXPECT(k1_karta_grafiki(obca, 1) == -1);
    EXPECT(k1_karta_grafiki(obca_i_intel, 2) == 1);
    EXPECT(k1_karta_grafiki(rowne, 2) == 1);
    EXPECT(k1_karta_grafiki(NULL, 3) == -1 && k1_karta_grafiki(intel, 0) == -1);
    EXPECT(k1_karta_grafiki(bez_mostu, 2) == -1);
    EXPECT(k1_karta_grafiki(nvidia_i_intel, 2) == 1);
}

int main(void)
{
    t_zlacza();
    t_ekran();
    t_start();
    t_dzwiek();
    t_dzwiek_gotowe();
    t_mikrofon();
    t_grafika();
    return K1_TEST_KONIEC("test_karty");
}
