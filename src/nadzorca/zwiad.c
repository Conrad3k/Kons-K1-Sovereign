/* K1 nadzorca — the questions to zwiadowca (0.31.0, ADR 0122; RYZYKA R23). Part of nadzorca (see main.c).
 *
 * Nadzorca is root with the devices in its hands, so what K1 did not make is read for it by a process in a cage: a K1-EFI
 * partition (any stick can carry one), the partition table of the stick K1 runs from, the firmware's boot entries. One question =
 * one process: it gets a memfd with the question and the source opened read only, answers over the question and ends; nadzorca
 * waits (a few milliseconds; a disk that does not answer: ZWIAD_CZAS, then the process is killed) and checks every field of the
 * answer. No answer or a bad one counts as "not readable", as a damaged disk always did. */
#include "nadzorca.h"

#include <sys/wait.h>

#include "k1_memfd.h"
#include "k1_zwiad.h"

#define ZWIAD_CZAS 10.0  /* s: a disk that wakes up answers within a few seconds */
#define ZWIAD_KONIEC 2.0 /* s: for a killed one to go */

/* Reads the log of zwiadowca until it closes it (it ended): 1, or 0 after `s` seconds. */
static int czekaj_na_koniec(struct usluga *u, double s)
{
    double do_kiedy = k1_teraz() + s;
    while (u->log >= 0) {
        struct pollfd p = { u->log, POLLIN, 0 };
        double zostalo = do_kiedy - k1_teraz();
        if (zostalo <= 0)
            return 0;
        if (poll(&p, 1, (int)(zostalo * 1000) + 1) > 0)
            czytaj_log(u);
    }
    return 1;
}

/* One question of `dl` bytes about `zrodlo` (-1: none) → `maks` bytes of the answer. 0 or -1. */
static int zapytaj(const void *pytanie, size_t dl, int zrodlo, void *odp, size_t maks)
{
    struct usluga *u = usluga_profilu(K1_PROFIL_ZWIADOWCA);
    int fds[2] = { -1, zrodlo >= 0 ? zrodlo : zero }, status = 0, r = -1;
    if (u->pid > 0) /* the last one still stands in the kernel (a dead disk): main.c collects it when it goes */
        return -1;
    fds[0] = k1_memfd_nowy("k1-zwiad");
    if (fds[0] < 0 || k1_pisz_calosc(fds[0], pytanie, dl, 0) != 0) {
        k1_log(TAG, "zwiadowca: pytanie: %s", strerror(errno));
    } else if (uruchom(u, &profile[K1_PROFIL_ZWIADOWCA], fds, 2) > 0) {
        if (!czekaj_na_koniec(u, ZWIAD_CZAS)) {
            k1_log(TAG, "zwiadowca: brak odpowiedzi od %.0f s (nośnik nie odpowiada) — zatrzymany", ZWIAD_CZAS);
            kill(u->pid, SIGKILL);
            czekaj_na_koniec(u, ZWIAD_KONIEC);
        }
        if (u->log < 0 && waitpid(u->pid, &status, 0) == u->pid) {
            u->pid = 0;
            if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
                opisz(u->nazwa, status);
            else
                r = k1_czytaj_calosc(fds[0], odp, maks, 0);
        }
    }
    if (fds[0] >= 0)
        close(fds[0]);
    return r;
}

static void odrzucona(const char *co)
{
    k1_log(TAG, "zwiadowca: odpowiedź odrzucona (%s: pole poza zakresem)", co);
}

int zwiad_efi(const char *nazwa, struct k1_efi *e)
{
    static struct k1_zwiad_efi o;
    struct k1_zwiad_nagl p = { .znak = K1_ZWIAD_ZNAK, .tryb = K1_ZWIAD_EFI, .wynik = K1_ZWIAD_PYTANIE };
    int fd = otworz_urzadzenie(nazwa, O_RDONLY), r = -1;
    off_t rozm = fd < 0 ? -1 : lseek(fd, 0, SEEK_END);
    memset(e, 0, sizeof *e);
    if (rozm > 0) {
        p.rozmiar = (uint64_t)rozm;
        if (zapytaj(&p, sizeof p, fd, &o, sizeof o) == 0) {
            if (!k1_zwiad_efi_dobra(&o, &p))
                odrzucona("K1-EFI");
            else if ((r = o.g.wynik) == 0)
                *e = o.e;
        }
    }
    if (fd >= 0)
        close(fd);
    return r;
}

const struct k1_plyta *zwiad_plyta(const char *dysk)
{
    static struct k1_zwiad_plyta o;
    struct k1_zwiad_nagl p = { .znak = K1_ZWIAD_ZNAK, .tryb = K1_ZWIAD_PLYTA, .wynik = K1_ZWIAD_PYTANIE };
    int fd = otworz_urzadzenie(dysk, O_RDONLY), r = -1;
    off_t rozm = fd < 0 ? -1 : lseek(fd, 0, SEEK_END);
    if (rozm > 0) {
        p.rozmiar = (uint64_t)rozm;
        r = zapytaj(&p, sizeof p, fd, &o, sizeof o);
        if (r == 0 && !k1_zwiad_plyta_dobra(&o, &p)) {
            odrzucona("płyta z K1");
            r = -1;
        }
    }
    if (fd >= 0)
        close(fd);
    return r == 0 && o.g.wynik == 0 ? &o.p : NULL;
}

const struct k1_zwiad_tablica *zwiad_tablica(const char *dysk, uint32_t sektor, uint64_t sektory, uint64_t od)
{
    static struct k1_zwiad_tablica o;
    struct k1_zwiad_nagl p = { .znak = K1_ZWIAD_ZNAK, .tryb = K1_ZWIAD_TABLICA, .wynik = K1_ZWIAD_PYTANIE, .sektor = sektor,
                               .rozmiar = sektory, .od = od };
    int fd = otworz_urzadzenie(dysk, O_RDONLY), r;
    if (fd < 0)
        return NULL;
    r = zapytaj(&p, sizeof p, fd, &o, sizeof o);
    close(fd);
    if (r == 0 && !k1_zwiad_tablica_dobra(&o, &p)) {
        odrzucona("tablica partycji");
        r = -1;
    }
    return r == 0 ? &o : NULL;
}

int zwiad_wpisy(struct zwiad_wpis *w, int n)
{
    static struct k1_zwiad_wpisy_pytanie p; /* 33 KB */
    static struct k1_zwiad_wpisy o;
    int i, j, ile;
    for (i = 0; i < n; i += ile) {
        ile = n - i < (int)K1_ZWIAD_WPISOW ? n - i : (int)K1_ZWIAD_WPISOW;
        memset(&p, 0, sizeof p);
        p.g = (struct k1_zwiad_nagl){ .znak = K1_ZWIAD_ZNAK, .tryb = K1_ZWIAD_WPISY, .wynik = K1_ZWIAD_PYTANIE,
                                      .n = (uint32_t)ile };
        for (j = 0; j < ile; j++) {
            ssize_t dl = efi_czytaj(w[i + j].plik, p.w[j].b, sizeof p.w[j].b);
            p.w[j].dl = dl > 0 ? (uint32_t)dl : 0;
        }
        if (zapytaj(&p, sizeof p, -1, &o, sizeof o) != 0)
            return -1;
        if (!k1_zwiad_wpisy_dobra(&o, &p.g)) {
            odrzucona("wpisy startowe");
            return -1;
        }
        for (j = 0; j < ile; j++) {
            w[i + j].dobry = o.w[j].dobry;
            w[i + j].w = o.w[j].w;
        }
    }
    return 0;
}
