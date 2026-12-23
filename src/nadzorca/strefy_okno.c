/* K1 nadzorca — K1's window of files for a program in a zone (0.28.5, ADR 0105). A program that opens or saves a file
 * asks for a window; its request comes from the zone's VMM (STREFA_OKNO: opens, or saves under a name — a name of K1 in a
 * sealed memfd). gui decides whether to show one (OKNO_PLIKOW: only right after the user's click or key in that window),
 * the user picks in "Wybór pliku", and skarbiec says what: a file to open (SKARB_DO_STREFY, K1_PS_TRYB_OKNO — it goes to
 * the zone like any other), a folder and a name for a new file, or the file to replace. The last two only bind a number
 * of K1 to that place (strefy_do.c) and the zone hears the number and the name (STREFA_OKNO_ODP, _MIEJSCE); what its
 * program saves comes as a changed version of that number (strefy_pliki.c). One request of a zone at a time; without one
 * nothing goes to the zone, so a late answer (the zone ended, the program gave up) opens and binds nothing. */
#include "nadzorca.h"

#include "k1_memfd.h"

static struct {
    uint32_t nr; /* the zone's number of the request, 0: none */
    int rodzaj;  /* K1_OKNO_OTWORZ, K1_OKNO_ZAPISZ */
} okna[K1_STREFY_MAKS + 1];

static void do_vmm(int strefa, struct k1_komunikat k, int fd)
{
    if (strefa_kanal[strefa] >= 0 && k1_kanal_wyslij(strefa_kanal[strefa], &k, sizeof k, fd) != 0)
        k1_log(TAG, "strefa %d: odpowiedź okna plików do VMM nieudana", strefa);
}

static void odpowiedz(int strefa, uint32_t nr, int wynik)
{
    k1_log(TAG, "strefa %d: okno plików %u — %s", strefa, nr, wynik == K1_OKNO_ANULOWANE ? "anulowane" : "odmowa");
    do_vmm(strefa, k1_komunikat_nowy(K1_KOM_STREFA_OKNO_ODP, nr, wynik, 0, 0, 0, 0), -1);
}

/* STREFA_OKNO from zone `strefa`'s VMM. */
void strefa_okno(int strefa, const struct k1_komunikat *k, int fd)
{
    char nazwa[K1_DOK_NAZWA] = { 0 };
    struct k1_komunikat g = k1_komunikat_nowy(K1_KOM_OKNO_PLIKOW, (uint32_t)strefa, k->a, k->b, 0, 0, 0);
    int kopia = -1, dobra = k->b == 0;
    if (k->b > 0 && fd >= 0 && k1_memfd_czytaj(fd, nazwa, (size_t)k->b) == 0 && k1_dok_nazwa_poprawna(nazwa, (size_t)k->b))
        dobra = (kopia = k1_memfd_z_danymi("k1-nazwa", nazwa, (size_t)k->b)) >= 0;
    if (!dobra || okna[strefa].nr != 0 || !k1_strefa_z_plikami(strefa) || bateria_kanal < 0 ||
        k1_kanal_wyslij(bateria_kanal, &g, sizeof g, kopia) != 0) {
        odpowiedz(strefa, k->obiekt, K1_OKNO_ODMOWA);
    } else {
        okna[strefa].nr = k->obiekt, okna[strefa].rodzaj = k->a;
        k1_log(TAG, "strefa %d: program chce %s plik — okno %u", strefa, k->a == K1_OKNO_OTWORZ ? "otworzyć" : "zapisać",
               k->obiekt);
    }
    if (kopia >= 0)
        close(kopia);
}

/* OKNO_PLIKOW_ODP from gui: nothing for zone k->obiekt (the user changed their mind, or no window at all). */
void strefa_okno_odp(const struct k1_komunikat *k)
{
    uint32_t nr = okna[k->obiekt].nr;
    if (nr == 0)
        return;
    okna[k->obiekt].nr = 0;
    odpowiedz((int)k->obiekt, nr, k->a);
}

/* The number of zone `strefa`'s request of this kind, which ends with this call (the user picked); 0: none waits. */
uint32_t strefa_okno_wybrane(int strefa, int rodzaj)
{
    uint32_t nr = okna[strefa].rodzaj == rodzaj ? okna[strefa].nr : 0;
    if (nr != 0)
        okna[strefa].nr = 0;
    else
        k1_log(TAG, "strefa %d: wybrano plik, na który program już nie czeka", strefa);
    return nr;
}

/* The place for what the zone's program saves, for its request `nr`: binding p. */
void strefa_okno_miejsce(uint32_t nr, const struct powiazanie *p)
{
    size_t dl = strlen(p->nazwa);
    int fd = k1_memfd_z_danymi("k1-nazwa", p->nazwa, dl);
    if (fd < 0) {
        odpowiedz(p->strefa, nr, K1_OKNO_ODMOWA);
        return;
    }
    do_vmm(p->strefa, k1_komunikat_nowy(K1_KOM_STREFA_OKNO_ODP, nr, K1_OKNO_MIEJSCE, (int32_t)p->nr, (int32_t)dl, 0, 0), fd);
    close(fd);
}

void strefa_okno_koniec(int strefa)
{
    okna[strefa].nr = 0;
}

/* Every loop: gui ended — nobody answers what it was asked. */
void strefy_okno_okresowe(void)
{
    for (int i = 1; bateria_kanal < 0 && i <= K1_STREFY_MAKS; i++)
        if (okna[i].nr != 0)
            strefa_okno_odp(&(struct k1_komunikat){ .obiekt = (uint32_t)i, .a = K1_OKNO_ODMOWA });
}
