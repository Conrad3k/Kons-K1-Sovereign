/* K1 — prints the lists of system calls of nadzorca (src/nadzorca/wywolania.h) and of PID 1 (src/init/wywolania.h) as
 * numbers for scripts/sprawdz-wywolania.py: "<program> <baza|wywolanie|ioctl|przed|nigdy> <number>". The base is what
 * k1_filtr.c lets through for everyone. */
#include <stdio.h>
#include <sys/mman.h>

#include "k1_filtr.h"

#include "../../src/init/wywolania.h"
#include "../../src/ladowacz/wywolania.h"
#include "../../src/nadzorca/wywolania.h"

#define N(t) ((unsigned)(sizeof(t) / sizeof((t)[0])))

static void wypisz(const char *program, const char *rodzaj, const long *t, unsigned n)
{
    for (unsigned i = 0; i < n; i++)
        printf("%s %s %ld\n", program, rodzaj, t[i]);
}

int main(void)
{
    static const long warunkowe[] = { SYS_mmap, SYS_mprotect, SYS_arch_prctl, SYS_prctl }; /* the base's conditions */
    static const char *const programy[] = { "nadzorca", "init", "ladowacz" };
    for (unsigned i = 0; i < N(programy); i++) {
        wypisz(programy[i], "baza", k1_filtr_baza, k1_filtr_baza_ile);
        wypisz(programy[i], "baza", warunkowe, N(warunkowe));
    }
    wypisz("nadzorca", "wywolanie", sc_nadzorca, N(sc_nadzorca));
    wypisz("nadzorca", "przed", sc_przed, N(sc_przed));
    wypisz("nadzorca", "nigdy", sc_nigdy, N(sc_nigdy));
    for (unsigned i = 0; i < N(wa_nadzorca); i++) {
        if (wa_nadzorca[i].nr == SYS_ioctl)
            printf("nadzorca ioctl %u\n", wa_nadzorca[i].wartosc);
        printf("nadzorca warunek %ld\n", wa_nadzorca[i].nr);
    }
    wypisz("init", "wywolanie", sc_init, N(sc_init));
    wypisz("init", "przed", sc_init_przed, N(sc_init_przed));
    wypisz("init", "nigdy", sc_init_nigdy, N(sc_init_nigdy));
    wypisz("ladowacz", "wywolanie", sc_ladowacz, K1_LAD_N_WYWOLAN);
    wypisz("ladowacz", "przed", sc_ladowacz_przed, N(sc_ladowacz_przed));
    wypisz("ladowacz", "nigdy", sc_ladowacz_nigdy, N(sc_ladowacz_nigdy));
    for (unsigned i = 0; i < N(wa_ladowacz); i++)
        printf("ladowacz warunek %ld\n", wa_ladowacz[i].nr);
    return 0;
}
