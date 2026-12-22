/* K1 — which card (0.14.8 step 3, ADR 0077 T7): pure rules on what nadzorca reads in sysfs.
 *  - The card of the screen (karta ekranu): of all graphics cards (drm/cardN), the one the laptop's own screen is
 *    connected to — a laptop with two cards (integrated + Radeon, Intel + Radeon) has the panel on one of them, and with a
 *    "dGPU only" switch in the BIOS (MUX) on the other one; the numbers of the cards do not say which.
 *  - The sound card of the sound service: the one with the analog codec (speakers, headphones) — on AMD the HDMI outputs
 *    of the graphics cards are sound cards of their own, often with lower numbers. HD Audio numbers the analog playback
 *    device 0 (sound/hda/common/codec.c: audio_idx — HDMI 3, 7, 8, 9, S/PDIF 1, modem 6).
 *  - The card of fast graphics (0.14.8 step 5, ADR 0079; 0.15.5, ADR 0080): of the render nodes whose driver the
 *    graphics broker knows (K1_RODZINY_KART), the card of the screen first — its buffers go to the screen's layer as they
 *    are; a buffer of the other card had to be read by the processor across PCIe every frame (the audit of fast graphics,
 *    #4) — then the stronger one.
 * Host test: test_karty. */
#ifndef K1_KARTY_H
#define K1_KARTY_H

/* A graphics card as nadzorca sees it in sysfs (class drm). */
struct k1_karta_obrazu {
    int nr;         /* N of drm/cardN */
    int zlacza;     /* how many connectors it has (cardN-<type>-<i>) */
    int podlaczony; /* one of them is "connected" */
    int wbudowany;  /* one of them is the laptop's own screen (k1_zlacze_wbudowane) and "connected" */
    int startu;     /* 0.25.0: the firmware showed the start's picture from this card's memory (k1_obraz_startu) */
};

/* Is a connector (its name after "cardN-": "eDP-1", "LVDS-1", "DSI-1", "HDMI-A-1") the laptop's own screen? 1 / 0. */
int k1_zlacze_wbudowane(const char *nazwa);

/* The card for ekran: the one with the laptop's own screen connected, else the card of the start's picture (0.25.0),
 * else one with any screen connected, else one with a connector at all, else the first; among equals the lowest number.
 * Index into `k`, -1 when n <= 0. */
int k1_karta_ekranu(const struct k1_karta_obrazu *k, int n);

/* 0.25.0: where the firmware drew the start's picture — the frame buffer's address in boot_params (`bp`, n bytes of
 * /sys/kernel/boot_params/data: its screen_info, which the EFI stub fills from UEFI GOP, or VESA's). The connectors'
 * status in sysfs is often "unknown" before ekran (no console of the kernel probes them), but this address says which
 * card the user saw the start on: with two cards (Zephyrus G14 in the hybrid mode) the integrated one with the panel,
 * not the Radeon card0. 0: none (a text console, QEMU's -kernel, a short or garbled `bp`). */
unsigned long long k1_obraz_startu(const unsigned char *bp, unsigned long n);

/* Whether address a lies in one of the windows (BARs) of a PCI device: `zasoby` is its sysfs file "resource" (lines
 * "0x<start> 0x<end> 0x<flags>", an unused window all zeros). 1 / 0. */
int k1_okno_obejmuje(const char *zasoby, unsigned long long a);

/* 0.22.6: ekran's exit code when its card has no monitor with a usable mode. Without the kernel's console nothing probes
 * the outputs before ekran, so sysfs often says "unknown" on every card — with two cards (Zephyrus G14: Radeon card0,
 * the panel on the integrated card1) nadzorca then gives ekran the next card (urzadzenia.c: karta_bez_monitora). */
#define K1_EKRAN_BEZ_MONITORA 4

/* A playback device of the sound class: pcmC<karta>D<urz>p. */
struct k1_wezel_dzwieku {
    int karta, urz;
};

/* The devices of the cards that are ready, moved to the front of `w`: how many. A card is ready when its controls are
 * there (controlC<k>, a bit of `gotowe`): ALSA registers them as the last node of a card (include/sound/core.h,
 * SNDRV_DEV_CONTROL) — before that the PCM nodes are there already, but nobody can switch the outputs on, and the kernel
 * starts every codec muted (sound/hda/common/codec.c, __snd_hda_add_vmaster). */
int k1_dzwiek_gotowe(struct k1_wezel_dzwieku *w, int n, unsigned gotowe);

/* The playback device for the sound service: the analog one (device 0) of the lowest card; with none, once `koniec`
 * (no other sound card is on its way), any — the lowest card, then device. Index into `w`, -1: none (yet). */
int k1_karta_dzwieku(const struct k1_wezel_dzwieku *w, int n, int koniec);

/* A PCI sound controller that belongs to a graphics card (its sound goes to the monitor, HDMI) by its vendor: AMD's
 * graphics (0x1002 — the laptop's own controller is 0x1022) and NVIDIA. K1 waits for the others only. 1 / 0. */
int k1_dzwiek_karty_graficznej(unsigned producent);

/* 0.20.17 (#15): the recording device (pcmC<karta>D<urz>c, `nagr`) for the microphone, next to the playback card
 * `karta` and every playback device `odtw`: the lowest one of a card that only records — a laptop's own digital
 * microphone on a processor's audio coprocessor (AMD ACP: the card "acp6x"), its codec card having just the headset jack;
 * else the lowest one of the playback card. Index into `nagr`, -1: none. */
int k1_mikrofon_dzwieku(const struct k1_wezel_dzwieku *nagr, int n, const struct k1_wezel_dzwieku *odtw, int m,
                        int karta);

/* The families of cards the graphics broker serves: one row each — the enum (= K1_POSR_RODZINA_*, k1_posrednik.h), the
 * driver's name in sysfs (device/driver) and its strength (more: the zones prefer it). A new family = a row here, its
 * requests' format in src/wspolne and its file in src/posrednik (posrednik.h: struct rodzina). */
#define K1_RODZINY_KART(X)                                                                                             \
    X(I915, "i915", 1)                                                                                                 \
    X(AMDGPU, "amdgpu", 2)

/* The family of a driver's name: K1_POSR_RODZINA_*, 0: one the broker does not know. */
int k1_rodzina_sterownika(const char *nazwa);

/* 0.25.0: the driver's name of a family (for the log), "?" for one the table does not know. */
const char *k1_sterownik_rodziny(int rodzina);

/* A render node as nadzorca sees it in sysfs (class drm/renderD<N>). */
struct k1_wezel_grafiki {
    int nr;                   /* N of renderD<N> */
    int rodzina;              /* k1_rodzina_sterownika of its driver */
    unsigned long long vram;  /* the card's own memory, bytes (amdgpu: device/mem_info_vram_total; else 0) */
    int ekranu;               /* 1: the same device as the card of the screen (k1_karta_ekranu) */
};

/* The card for the graphics broker: a known family only; the card of the screen first (0.15.5, ADR 0080), then the
 * stronger family, then more memory of its own (a Radeon of its own before the processor's: a carve-out of the RAM is
 * smaller), then the lowest number. Index into `w`, -1: none. */
int k1_karta_grafiki(const struct k1_wezel_grafiki *w, int n);

#endif
