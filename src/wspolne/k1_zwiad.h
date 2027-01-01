/* K1 — what zwiadowca answers nadzorca (0.31.0, ADR 0122). Nadzorca is root, so it does not read data K1 did not make: a K1-EFI
 * of a stick somebody put in, a partition table, the firmware's boot entries another system wrote. It asks zwiadowca — a
 * process in its own cage, started for one question — through one memfd: the question goes in, the answer over it. Both are fixed
 * structures of the same build; nadzorca checks every field of the answer (the functions *_dobra below) before it uses any. */
#ifndef K1_ZWIAD_H
#define K1_ZWIAD_H

#include <stddef.h>
#include <stdint.h>

#include "k1_efi.h"
#include "k1_efi_wpis.h"
#include "k1_gpt.h"
#include "k1_plyta.h"

#define K1_ZWIAD_ZNAK 0x5a57314bu /* "K1WZ" */
#define K1_ZWIAD_PYTANIE INT32_MIN /* wynik of a question: nobody has answered yet */
enum k1_zwiad_tryb {
    K1_ZWIAD_EFI = 1,     /* the K1-EFI partition on fd 4 → struct k1_zwiad_efi */
    K1_ZWIAD_TABLICA = 2, /* the partition table of the disk on fd 4 with K1-DANE to its end → struct k1_zwiad_tablica */
    K1_ZWIAD_WPISY = 3,   /* boot entries (their bytes in the question) → struct k1_zwiad_wpisy */
    K1_ZWIAD_PLYTA = 4,   /* K1's disc on fd 4 (0.33.6, ADR 0136): where its K1-EFI lies → struct k1_zwiad_plyta */
};

/* The head of a question; the answer repeats it with its `wynik`. */
struct k1_zwiad_nagl {
    uint32_t znak, tryb;
    int32_t wynik;    /* the answer: 0 done, 1 (TABLICA) nothing to gain, -1 not what K1 looks for */
    uint32_t n;       /* WPISY: entries 1..K1_ZWIAD_WPISOW; others 0 */
    uint32_t sektor;  /* TABLICA: 512 or 4096; others 0 */
    uint32_t zero;
    uint64_t rozmiar; /* EFI, PLYTA: the bytes of the partition, the medium; TABLICA: the disk's sectors; WPISY: 0 */
    uint64_t od;      /* TABLICA: the first sector of K1-DANE; others 0 */
};

struct k1_zwiad_efi {
    struct k1_zwiad_nagl g;
    struct k1_efi e;
};

struct k1_zwiad_plyta {
    struct k1_zwiad_nagl g;
    struct k1_plyta p;
};

struct k1_zwiad_tablica {
    struct k1_zwiad_nagl g;
    uint64_t koniec; /* the new last sector of K1-DANE */
    uint64_t stary_zapasowy; /* where the old table had its backup copy (any number: the caller checks it against the disk) */
    uint8_t mbr[4096], glowny[4096], zapasowy[4096], wpisy[K1_GPT_WPISY_BAJTY];
};

#define K1_ZWIAD_WPISOW 64
struct k1_zwiad_wpisy_pytanie {
    struct k1_zwiad_nagl g;
    struct {
        uint32_t dl; /* 1..K1_EFI_WPIS_MAKS */
        uint8_t b[K1_EFI_WPIS_MAKS];
    } w[K1_ZWIAD_WPISOW];
};
struct k1_zwiad_wpisy {
    struct k1_zwiad_nagl g;
    struct {
        int32_t dobry; /* 1: a well formed entry, in `w`; 0: not (then `w` is zeros) */
        struct k1_efi_wpis w;
    } w[K1_ZWIAD_WPISOW];
};

/* The answer to question `p`, every field in its range: 1, or 0 (then nadzorca takes none of it). `o` need not be answered. */
int k1_zwiad_efi_dobra(const struct k1_zwiad_efi *o, const struct k1_zwiad_nagl *p);
int k1_zwiad_plyta_dobra(const struct k1_zwiad_plyta *o, const struct k1_zwiad_nagl *p);
int k1_zwiad_tablica_dobra(const struct k1_zwiad_tablica *o, const struct k1_zwiad_nagl *p);
int k1_zwiad_wpisy_dobra(const struct k1_zwiad_wpisy *o, const struct k1_zwiad_nagl *p);

#endif
