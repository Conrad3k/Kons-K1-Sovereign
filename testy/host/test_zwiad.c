/* K1 — host test (0.31.0, ADR 0122): what nadzorca takes from zwiadowca (k1_zwiad.c, k1_efi_dobre) — an answer made from real
 * media passes, the same with any one field out of its range does not; and a scan: the answers of zwiadowca's readers always pass. */
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "k1_io.h"
#include "k1_test_host.h"
#include "k1_zwiad.h"

#define ROZMIAR (2048ull << 20)

static struct k1_zwiad_nagl pytanie(uint32_t tryb)
{
    return (struct k1_zwiad_nagl){ .znak = K1_ZWIAD_ZNAK, .tryb = tryb, .wynik = K1_ZWIAD_PYTANIE };
}

/* A K1-EFI (sparse) with two slots; slot b holds 0.31.0, slot a nothing. */
static int partycja(void)
{
    struct k1_uklad u = { .fat_bajty = ROZMIAR, .grubenv_off = 1u << 20, .slot_bajty = K1_SLOT_NOWY,
                          .slot_off = { 16ull << 20, (16ull << 20) + K1_SLOT_NOWY } };
    struct k1_grubenv e = { .slot = 'b', .start = 'b', .jezyk = 'a' };
    struct k1_manifest m = { .format = K1_MANIFEST_SLOT, .wersja = 0x001f00, .fat_bajty = 100u << 20, .tekst = "0.31.0" };
    uint8_t b[K1_GRUBENV_BAJTY];
    int fd = memfd_create("efi", MFD_CLOEXEC);
    EXPECT(fd >= 0 && ftruncate(fd, (off_t)ROZMIAR) == 0);
    k1_uklad_zbuduj(&u, b);
    EXPECT(k1_pisz_calosc(fd, b, K1_UKLAD_BAJTY, K1_UKLAD_OFF) == 0);
    k1_grubenv_zbuduj(&e, b);
    EXPECT(k1_pisz_calosc(fd, b, K1_GRUBENV_BAJTY, u.grubenv_off) == 0);
    k1_manifest_zbuduj(&m, NULL, NULL, b);
    EXPECT(k1_pisz_calosc(fd, b, K1_MANIFEST_BAJTY, u.slot_off[1] + k1_slot_man_off(u.slot_bajty)) == 0);
    return fd;
}

/* 0.33.6 (ADR 0136): the block of K1's disc; its own rules — test_plyta */
static void t_plyta(void)
{
    struct k1_zwiad_nagl p = pytanie(K1_ZWIAD_PLYTA);
    struct k1_zwiad_plyta o = { .p = { .bajty = 1600ull << 20, .n = 1, .c = { { 0, 32768, 1ull << 20 } } } };
    p.rozmiar = 300ull << 20;
    o.g = p;
    EXPECT(!k1_zwiad_plyta_dobra(&o, &p)); /* NEGATIVE: nobody answered */
    o.g.wynik = 0;
    EXPECT(k1_zwiad_plyta_dobra(&o, &p));
    o.p.c[0].poz = 300ull << 20; /* a part past the medium */
    EXPECT(!k1_zwiad_plyta_dobra(&o, &p));
    o.g.wynik = -1; /* "an ordinary disc": the rest is not looked at */
    EXPECT(k1_zwiad_plyta_dobra(&o, &p));
    o.g.rozmiar++; /* about another medium */
    EXPECT(!k1_zwiad_plyta_dobra(&o, &p));
    p.tryb = K1_ZWIAD_EFI;
    EXPECT(!k1_zwiad_plyta_dobra(&o, &p));
}

static void t_efi(void)
{
    struct k1_zwiad_nagl p = pytanie(K1_ZWIAD_EFI);
    static struct k1_zwiad_efi o, z;
    int fd = partycja();
    p.rozmiar = ROZMIAR;
    EXPECT(k1_efi_czytaj(fd, ROZMIAR, &o.e) == 0 && o.e.dziala == 1 && o.e.slot[1].wersja == 0x001f00 &&
           o.e.slot[0].wersja == 0);
    close(fd);
    o.g = p;
    EXPECT(!k1_zwiad_efi_dobra(&o, &p)); /* NEGATIVE: the question itself, nobody answered */
    o.g.wynik = 0;
    EXPECT(k1_zwiad_efi_dobra(&o, &p));
#define ZLE(zmiana)                                                                                                     \
    do {                                                                                                                \
        z = o;                                                                                                          \
        zmiana;                                                                                                         \
        EXPECT(!k1_zwiad_efi_dobra(&z, &p));                                                                            \
    } while (0)
    ZLE(z.g.znak ^= 1);
    ZLE(z.g.tryb = K1_ZWIAD_TABLICA);
    ZLE(z.g.wynik = 1);
    ZLE(z.g.wynik = -2);
    ZLE(z.g.zero = 1);
    ZLE(z.g.n = 1);
    ZLE(z.g.rozmiar--); /* an answer about another partition */
    ZLE(z.g.od = 1);
    ZLE(z.e.format = 3);
    ZLE(z.e.env_ok = 2);
    ZLE(z.e.dziala = 0); /* not what grubenv says */
    ZLE(z.e.dziala = 7); /* an index past the slots */
    ZLE(z.e.env.slot = 'c');
    ZLE(z.e.env.jezyk = 'x');
    ZLE(z.e.uklad.grubenv_off = ROZMIAR); /* where nadzorca would write */
    ZLE(z.e.uklad.grubenv_off = 0);
    ZLE(z.e.uklad.slot_off[0] = z.e.uklad.slot_off[1]);
    ZLE(z.e.uklad.slot_bajty = 1);
    ZLE(z.e.uklad.fat_bajty = ROZMIAR + 512);
    ZLE(z.e.slot[1].format = K1_MANIFEST_START);
    ZLE(z.e.slot[1].wersja = 0x1000000);
    ZLE(z.e.slot[1].fat_bajty = K1_SLOT_NOWY); /* over its own manifest */
    ZLE(z.e.slot[1].fat_bajty = 0);
    ZLE(memset(z.e.slot[1].tekst, '1', sizeof z.e.slot[1].tekst)); /* no end */
    ZLE(z.e.slot[1].flagi = 2);
    ZLE(z.e.slot[0].podpis[3] = 1); /* an empty slot is all zeros */
#undef ZLE
    o.g.wynik = -1; /* "not a K1-EFI": the rest is not looked at */
    EXPECT(k1_zwiad_efi_dobra(&o, &p));
    p.tryb = K1_ZWIAD_WPISY;
    o.g.tryb = K1_ZWIAD_WPISY;
    EXPECT(!k1_zwiad_efi_dobra(&o, &p));
}

static void t_tablica(void)
{
    struct k1_zwiad_nagl p = pytanie(K1_ZWIAD_TABLICA);
    static struct k1_zwiad_tablica o;
    p.sektor = 512;
    p.rozmiar = 1000000;
    p.od = 5000;
    o.g = p;
    o.g.wynik = 0;
    o.koniec = 1000000 - 1 - 32 - 1; /* the last sector before the backup copy */
    EXPECT(k1_zwiad_tablica_dobra(&o, &p));
    o.koniec++;
    EXPECT(!k1_zwiad_tablica_dobra(&o, &p)); /* NEGATIVE: over the backup copy */
    o.koniec = 5000;
    EXPECT(!k1_zwiad_tablica_dobra(&o, &p)); /* NEGATIVE: before K1-DANE */
    o.koniec = UINT64_MAX;
    EXPECT(!k1_zwiad_tablica_dobra(&o, &p));
    o.g.wynik = 1;
    EXPECT(k1_zwiad_tablica_dobra(&o, &p));
    o.g.wynik = 2;
    EXPECT(!k1_zwiad_tablica_dobra(&o, &p));
    o.g.wynik = 0;
    o.koniec = 6000;
    o.g.sektor = 4096;
    EXPECT(!k1_zwiad_tablica_dobra(&o, &p));
    p.sektor = o.g.sektor = 1024;
    EXPECT(!k1_zwiad_tablica_dobra(&o, &p));
}

static void t_wpisy(void)
{
    struct k1_zwiad_nagl p = pytanie(K1_ZWIAD_WPISY);
    static struct k1_zwiad_wpisy o;
    struct k1_efi_hd hd = { .nr = 1, .od = 2048, .dl = 4096, .guid = { 1, 2, 3 } };
    uint8_t b[K1_EFI_WPIS_MAKS];
    size_t n = k1_efi_wpis_zbuduj(b, sizeof b, &hd);
    p.n = 2;
    o.g = p;
    o.g.wynik = 0;
    o.w[1].dobry = n > 0 && k1_efi_wpis_czytaj(b, n, &o.w[1].w) == 0;
    EXPECT(o.w[1].dobry && k1_zwiad_wpisy_dobra(&o, &p));
    o.w[1].w.hd = 2;
    EXPECT(!k1_zwiad_wpisy_dobra(&o, &p));
    o.w[1].w.hd = 1;
    o.w[1].w.opis[2] = '\n'; /* it may go to the log */
    EXPECT(!k1_zwiad_wpisy_dobra(&o, &p));
    memset(o.w[1].w.opis, 'a', sizeof o.w[1].w.opis); /* no end */
    EXPECT(!k1_zwiad_wpisy_dobra(&o, &p));
    memset(&o.w[1], 0, sizeof o.w[1]);
    EXPECT(k1_zwiad_wpisy_dobra(&o, &p));
    o.w[0].dobry = -1;
    EXPECT(!k1_zwiad_wpisy_dobra(&o, &p));
    o.w[0].dobry = 0;
    p.n = o.g.n = K1_ZWIAD_WPISOW + 1;
    EXPECT(!k1_zwiad_wpisy_dobra(&o, &p));
    p.n = o.g.n = 0;
    EXPECT(!k1_zwiad_wpisy_dobra(&o, &p));
}

int main(void)
{
    t_efi();
    t_plyta();
    t_tablica();
    t_wpisy();
    return K1_TEST_KONIEC("test_zwiad");
}
