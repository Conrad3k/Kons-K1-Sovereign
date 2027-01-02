/* K1 zwiadowca — reads for nadzorca the data K1 did not make (0.31.0, ADR 0122; k1_zwiad.h).
 *
 * Started by nadzorca for one question, which waits for its end: fd 3 = the memfd with the question (the answer goes over it),
 * fd 4 = the partition or the disk it is about, opened read only (or /dev/null). Modes: a K1-EFI partition — its layout, GRUB's
 * state, the manifests of its two slots (a stick somebody put in may carry anything under that name); the partition table of the stick
 * K1 runs from, with K1-DANE grown to its end; the firmware's boot entries, which other systems write too; the block of K1's disc
 * (k1_plyta.h), which any disc or stick may carry.
 * Trust boundary: everything it reads is hostile. What it may do with a mistake in its own code: give nadzorca a wrong answer,
 * which nadzorca checks field by field as it would check the data itself.
 * Sandbox: UID 114, no paths (Landlock), seccomp: base + pread64, pwrite64 (the memfd; fd 4 is open for reading only), 5 s of
 * processor time; no channel, no window, no other device. The log: only its errors. Documentation: docs/komponenty/zwiadowca.md. */
#include <string.h>

#include "k1_io.h"
#include "k1_klatka.h"
#include "k1_log.h"
#include "k1_zwiad.h"

#define TAG "K1-ZWIADOWCA"
#define FD_PYTANIE 3
#define FD_ZRODLO 4

static struct k1_zwiad_nagl g;

static int odpowiedz(const void *o, size_t n)
{
    return k1_pisz_calosc(FD_PYTANIE, o, n, 0) == 0 ? 0 : 1;
}

static int partycja(void)
{
    static struct k1_zwiad_efi o;
    g.wynik = k1_efi_czytaj(FD_ZRODLO, g.rozmiar, &o.e) == 0 ? 0 : -1;
    o.g = g;
    return odpowiedz(&o, sizeof o);
}

static int plyta(void)
{
    static struct k1_zwiad_plyta o;
    uint8_t b[K1_PLYTA_BAJTY];
    g.wynik = k1_czytaj_calosc(FD_ZRODLO, b, sizeof b, K1_PLYTA_OFF) == 0 ? k1_plyta_czytaj(b, g.rozmiar, &o.p) : -1;
    o.g = g;
    return odpowiedz(&o, sizeof o);
}

static int tablica(void)
{
    static struct k1_zwiad_tablica o;
    uint32_t s = g.sektor;
    if (s != 512 && s != 4096)
        return 1;
    g.wynik = -1;
    if (k1_czytaj_calosc(FD_ZRODLO, o.mbr, s, 0) == 0 && k1_czytaj_calosc(FD_ZRODLO, o.glowny, s, s) == 0 &&
        k1_czytaj_calosc(FD_ZRODLO, o.wpisy, sizeof o.wpisy, 2ull * s) == 0) {
        o.stary_zapasowy = k1_gpt_drugi(o.glowny);
        g.wynik = k1_gpt_powieksz(s, g.rozmiar, g.od, o.mbr, o.glowny, o.zapasowy, o.wpisy, &o.koniec);
    }
    o.g = g;
    return odpowiedz(&o, sizeof o);
}

static int wpisy(void)
{
    static struct k1_zwiad_wpisy_pytanie p;
    static struct k1_zwiad_wpisy o;
    uint32_t i;
    if (g.n < 1 || g.n > K1_ZWIAD_WPISOW || k1_czytaj_calosc(FD_PYTANIE, &p, sizeof p, 0) != 0)
        return 1;
    for (i = 0; i < g.n; i++) {
        o.w[i].dobry = p.w[i].dl >= 1 && p.w[i].dl <= K1_EFI_WPIS_MAKS &&
                       k1_efi_wpis_czytaj(p.w[i].b, p.w[i].dl, &o.w[i].w) == 0;
        if (!o.w[i].dobry)
            memset(&o.w[i].w, 0, sizeof o.w[i].w);
    }
    g.wynik = 0;
    o.g = g;
    return odpowiedz(&o, sizeof o);
}

int main(void)
{
    k1_klatka_w_usludze(TAG);
    if (k1_czytaj_calosc(FD_PYTANIE, &g, sizeof g, 0) != 0 || g.znak != K1_ZWIAD_ZNAK || g.wynik != K1_ZWIAD_PYTANIE) {
        k1_log(TAG, "to nie jest pytanie nadzorcy");
        return 1;
    }
    switch (g.tryb) {
    case K1_ZWIAD_EFI:
        return partycja();
    case K1_ZWIAD_TABLICA:
        return tablica();
    case K1_ZWIAD_PLYTA:
        return plyta();
    case K1_ZWIAD_WPISY:
        return wpisy();
    default:
        k1_log(TAG, "nieznane pytanie");
        return 1;
    }
}
