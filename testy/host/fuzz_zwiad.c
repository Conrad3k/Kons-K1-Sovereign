/* libFuzzer harness for the questions of nadzorca to zwiadowca (0.31.0, ADR 0122). Two halves: arbitrary bytes as an answer — it is
 * refused, or every number nadzorca uses to read, write or index is in its range; and arbitrary bytes at the places of a K1-EFI —
 * whatever zwiadowca's reader makes of them, nadzorca's check takes it (a damaged disk must not look like an attack). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "k1_zwiad.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#define ROZMIAR (2048ull << 20)

static void odpowiedz(const uint8_t *d, size_t n)
{
    static struct k1_zwiad_efi e;
    static struct k1_zwiad_wpisy w;
    struct k1_zwiad_nagl p = { .znak = K1_ZWIAD_ZNAK, .tryb = K1_ZWIAD_EFI, .rozmiar = ROZMIAR };
    memset(&e, 0, sizeof e);
    memcpy(&e.e, d, n < sizeof e.e ? n : sizeof e.e);
    e.g = p;
    if (k1_zwiad_efi_dobra(&e, &p) &&
        (e.e.dziala < 0 || e.e.dziala > 1 || e.e.uklad.grubenv_off + K1_GRUBENV_BAJTY > ROZMIAR ||
         e.e.uklad.slot_off[0] + e.e.uklad.slot_bajty > ROZMIAR || e.e.uklad.slot_off[1] + e.e.uklad.slot_bajty > ROZMIAR ||
         memchr(e.e.slot[0].tekst, 0, sizeof e.e.slot[0].tekst) == NULL ||
         memchr(e.e.slot[1].tekst, 0, sizeof e.e.slot[1].tekst) == NULL))
        abort();
    p.tryb = K1_ZWIAD_WPISY;
    p.rozmiar = 0;
    p.n = 1 + (n > 0 ? d[0] % K1_ZWIAD_WPISOW : 0);
    memset(&w, 0, sizeof w);
    memcpy(w.w, d, n < sizeof w.w ? n : sizeof w.w);
    w.g = p;
    if (k1_zwiad_wpisy_dobra(&w, &p))
        for (uint32_t i = 0; i < p.n; i++)
            if (w.w[i].dobry && memchr(w.w[i].w.opis, 0, sizeof w.w[i].w.opis) == NULL)
                abort();
}

/* The bytes as grubenv and the manifests of a partition with a good layout, and as the layout itself. */
static void partycja(const uint8_t *d, size_t n)
{
    static int fd = -1;
    static struct k1_zwiad_efi e;
    struct k1_zwiad_nagl p = { .znak = K1_ZWIAD_ZNAK, .tryb = K1_ZWIAD_EFI, .rozmiar = ROZMIAR };
    struct k1_uklad u = { .fat_bajty = ROZMIAR, .grubenv_off = 1u << 20, .slot_bajty = K1_SLOT_NOWY,
                          .slot_off = { 16ull << 20, (16ull << 20) + K1_SLOT_NOWY } };
    uint8_t b[K1_GRUBENV_BAJTY + 2 * K1_MANIFEST_BAJTY] = { 0 }, uk[K1_UKLAD_BAJTY];
    uint64_t man = k1_slot_man_off(K1_SLOT_NOWY);
    if (fd < 0 && ((fd = memfd_create("efi", MFD_CLOEXEC)) < 0 || ftruncate(fd, (off_t)ROZMIAR) != 0))
        abort();
    memcpy(b, d, n < sizeof b ? n : sizeof b);
    k1_uklad_zbuduj(&u, uk);
    if (n > sizeof b) /* a byte of the layout changed */
        uk[d[sizeof b] % K1_UKLAD_BAJTY] ^= d[n - 1];
    if (pwrite(fd, uk, sizeof uk, K1_UKLAD_OFF) != (ssize_t)sizeof uk ||
        pwrite(fd, b, K1_GRUBENV_BAJTY, (off_t)u.grubenv_off) != (ssize_t)K1_GRUBENV_BAJTY ||
        pwrite(fd, b + K1_GRUBENV_BAJTY, K1_MANIFEST_BAJTY, (off_t)(u.slot_off[0] + man)) != (ssize_t)K1_MANIFEST_BAJTY ||
        pwrite(fd, b + K1_GRUBENV_BAJTY + K1_MANIFEST_BAJTY, K1_MANIFEST_BAJTY, (off_t)(u.slot_off[1] + man)) !=
            (ssize_t)K1_MANIFEST_BAJTY)
        abort();
    memset(&e, 0, sizeof e);
    e.g = p;
    if (k1_efi_czytaj(fd, ROZMIAR, &e.e) == 0 && !k1_zwiad_efi_dobra(&e, &p))
        abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    odpowiedz(data, size);
    partycja(data, size);
    return 0;
}
