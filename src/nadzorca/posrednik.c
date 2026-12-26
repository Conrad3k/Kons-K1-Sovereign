/* K1 nadzorca — the graphics broker (0.10.9 step 5, ADR 0049 pkt 2, 7; plan T11, T14, T15, S44). The render node of the
 * card (karta.c: of a family it serves — K1_RODZINY_KART) goes only to it — never to ekran, an application or a VMM. A
 * zone's broker of a family that gives out the card's addresses itself (NA_GOSCIA: amdgpu) gets it once more for each
 * guest context (fd 5..20: each needs an address space of its own), and its sandbox lets through its family's ioctls only.
 *  - The question at boot: a few seconds after the desktop, one broker (row POSREDNIK, UID 110) says whether the card
 *    can keep the zones apart (fast graphics possible) and ends; Ustawienia → Przeglądarka show it (POSR_KARTA). A card that
 *    cannot is passed over and the next one asked (0.31.5: a laptop with two); none left: the first one's reason. No card
 *    to ask, but one of a maker K1 knows: K1_POSR_NIE_MOST. Ended without an answer: BLAD with its code.
 *  - The broker of a zone (its row's profile K1_PROFIL_POSREDNIK_<ZONE>, its own UID and cgroup): started with the
 *    zone's VMM, which gets its channel (step 6, only with the switch on); it ends with the VMM (posrednik_strefa_koniec)
 *    or when its channel closes, and is never started again by itself: a crash or a hang (K1_POSR_KONIEC_ZAWIESZENIE)
 *    ends fast graphics of that zone until the zone opens again (T15). In this step the test program asks for it
 *    (TEST_POSREDNIK — with b=1 the test engine: no card).
 *  - T14: its memory counts to the zone (posrednik_pamiec_mib: the rozdzielacz). */
#include "nadzorca.h"

#include "k1_karty.h"

int posrednik_kanal = -1; /* our end of the question's channel */
static struct {
    int stan, kod;
} karta = { K1_POSR_KARTA_SPRAWDZA, 0 };
static int zapytano, wezel_sprawdzony, wyslano = -1;
static int wezel_pytania = -1; /* 0.25.0: the render node the question at boot was about */
static int pierwszy_powod;     /* why the first card asked cannot (K1_POSR_NIE_*), 0: none said so */
static double kiedy;           /* when the question goes (0: not yet set — it waits for the desktop) */

static void zamknij(const int *k, int n)
{
    for (int i = 0; i < n; i++)
        close(k[i]);
}

static void ustaw(int stan, int kod);

/* 0.25.0: which card a zone draws on — in the log (the render node, its driver, the screen's card or not). The answer
 * at boot is about one card: when the card of fast graphics is another one by now (ekran started again on another
 * card), the zone gets no card and the question runs again (posrednik_po_starcie) — never a card nobody asked. 0 / -1. */
static int ta_sama_karta(int wezel, int rodzina, int strefa)
{
    int ekranu = karta_ekranu_nr >= 0 && karta_nr_dla_render(wezel) == karta_ekranu_nr;
    if (strefa == 0) {
        wezel_pytania = wezel;
        k1_log(TAG, "szybka grafika: pytanie o renderD%d (%s%s)", wezel, k1_rodzina_kart(rodzina)->sterownik,
               ekranu ? ", karta ekranu" : ", nie karta ekranu");
        return 0;
    }
    if (wezel != wezel_pytania) {
        k1_log(TAG, "strefa %d: karta szybkiej grafiki to teraz renderD%d, a pytanie było o renderD%d — pytam od nowa",
               strefa, wezel, wezel_pytania);
        zapytano = wezel_sprawdzony = 0;
        ustaw(K1_POSR_KARTA_SPRAWDZA, 0);
        return -1;
    }
    k1_log(TAG, "strefa %d: szybka grafika na renderD%d (%s%s)", strefa, wezel, k1_rodzina_kart(rodzina)->sterownik,
           ekranu ? ", karta ekranu — obraz bez kopii przez PCIe" : ", nie karta ekranu");
    return 0;
}

/* The render node(s) of the broker's card into k: one, and for a zone's broker of a family with a file per guest context
 * one more for each; *rodzina: its family. How many, or -1: no card. */
static int pliki_karty(int *k, int strefa, int *rodzina)
{
    int wezel = karta_grafiki(rodzina), n;
    if (wezel < 0 || ta_sama_karta(wezel, *rodzina, strefa) != 0)
        return -1;
    n = k1_rodzina_kart(*rodzina)->pliki_na_goscia && strefa > 0 ? 1 + K1_POSR_GOSCIE : 1;
    for (int i = 0; i < n; i++)
        if ((k[i] = karta_otworz(wezel)) < 0) {
            zamknij(k, i);
            return -1;
        }
    return n;
}

static void ustaw(int stan, int kod)
{
    karta.stan = stan;
    karta.kod = stan == K1_POSR_KARTA_NIE || stan == K1_POSR_KARTA_BLAD ? kod & 0xff : 0;
    k1_log(TAG, "karta graficzna a szybka grafika: stan %d, kod %d", karta.stan, karta.kod);
    wyslano = -1;
    posrednik_wyslij_ustawieniom();
}

/* No card (left) to ask: the reason of the first one that said no, a card K1 cannot serve yet, or none. */
static void ustaw_bez_karty(void)
{
    int powod = pierwszy_powod != 0 ? pierwszy_powod : karta_bez_mostu() ? K1_POSR_NIE_MOST : 0;
    ustaw(powod != 0 ? K1_POSR_KARTA_NIE : K1_POSR_KARTA_BRAK, powod);
}

/* Every loop: the question once, 4 s after the desktop started (a second after the film decoder's: one at a time; sooner
 * when a session waits for it — posrednik_pytaj_teraz — but never while the film decoder's runs). */
void posrednik_po_starcie(double t)
{
    struct usluga *gui = usluga_profilu(K1_PROFIL_GUI);
    int fd, rodzina;
    if (zapytano)
        return;
    if (!wezel_sprawdzony) { /* no card of a known family: known at once (and Ustawienia never wait) */
        wezel_sprawdzony = 1;
        if (karta_grafiki(&rodzina) < 0) {
            zapytano = 1;
            ustaw_bez_karty();
            return;
        }
    }
    if (gui == NULL || gui->pid <= 0)
        return;
    if (kiedy == 0) {
        kiedy = t + 4.0;
        return;
    }
    if (t < kiedy || filmy_kanal >= 0 || usluga_profilu(K1_PROFIL_POSREDNIK)->pid > 0)
        return; /* one at a time; the broker that answered about the first card has not ended yet */
    zapytano = 1;
    if (pliki_karty(&fd, 0, &rodzina) != 1) {
        ustaw_bez_karty();
        return;
    }
    posrednik_kanal = karta_uruchom(usluga_profilu(K1_PROFIL_POSREDNIK), 0, 0, fd, rodzina);
    close(fd);
    if (posrednik_kanal < 0)
        ustaw(K1_POSR_KARTA_BLAD, 0);
}

/* 0.25.6: a session with fast graphics opens and waits for the answer (strefy.c): the question goes now. */
void posrednik_pytaj_teraz(void)
{
    if (!zapytano)
        kiedy = 1e-9; /* set and past: the next loop asks (after the film decoder's question) */
}

/* 0.25.12 (#123): a DRM device appeared after boot (e.g. second GPU finished probing); retry if no card was fit before. */
void posrednik_karta_zmiana(void)
{
    int rodzina;
    if ((karta.stan == K1_POSR_KARTA_BRAK || karta.stan == K1_POSR_KARTA_NIE) && posrednik_kanal < 0 &&
        karta_grafiki(&rodzina) >= 0) {
        zapytano = 0;
        wezel_sprawdzony = 0;
        kiedy = 0;
        k1_log(TAG, "karta graficzna a szybka grafika: pojawił się węzeł karty, sprawdzam ponownie");
    }
}

/* 0.25.6: whether a session may open with what we know of the card: 0 — the answer is not there yet, or it was about
 * another card than the one of fast graphics now (then the question runs again, ta_sama_karta); 1 — it may. Before,
 * a session opened in the first seconds after the desktop drew on the processor until it closed. */
int posrednik_gotowy(void)
{
    int rodzina = 0, wezel;
    if (karta.stan == K1_POSR_KARTA_SPRAWDZA)
        return 0;
    if (karta.stan != K1_POSR_KARTA_UMIE || (wezel = karta_grafiki(&rodzina)) < 0 || wezel == wezel_pytania)
        return 1;
    k1_log(TAG, "szybka grafika: karta to teraz renderD%d, a pytanie było o renderD%d — pytam od nowa", wezel,
           wezel_pytania);
    zapytano = wezel_sprawdzony = 0;
    ustaw(K1_POSR_KARTA_SPRAWDZA, 0);
    return 0;
}

/* 0.25.6: zone nr's broker from its last start still runs while its VMM does not (it ends after the VMM; the kernel
 * frees the card's buffers): killed, and the new start waits for it (strefy.c) — 1. 0: none. */
int posrednik_stary(int nr)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr), *vmm = usluga_profilu(k1_strefa(nr)->profil);
    if (u == NULL || u->pid <= 0 || (vmm != NULL && vmm->pid > 0))
        return 0;
    kill(u->pid, SIGKILL);
    return 1;
}

/* The card asked cannot keep the zones apart (`powod`): it is passed over — 1 when another card is left to ask. */
static int nastepna_karta(int powod)
{
    int rodzina = 0, wezel;
    if (pierwszy_powod == 0)
        pierwszy_powod = powod;
    karta_odmowila(wezel_pytania);
    if ((wezel = karta_grafiki(&rodzina)) < 0)
        return 0;
    k1_log(TAG, "szybka grafika: karta renderD%d nie oddziela stref (powód %d) — pytam o następną, renderD%d (%s)",
           wezel_pytania, powod, wezel, k1_rodzina_kart(rodzina)->sterownik);
    zapytano = 0;
    return 1;
}

/* The answer to the question (POSR_UMIE); the broker ends by itself right after. */
void obsluz_posrednika(void)
{
    struct k1_komunikat k;
    enum k1_odbior_wynik w = k1_odbierz_komunikat(posrednik_kanal, K1_UID_POSREDNIK, K1_KIER_OD_POSREDNIKA, &k, NULL);
    if (w == K1_ODB_PUSTO)
        return;
    if (w == K1_ODB_JEST && k.typ == K1_KOM_POSR_UMIE) {
        if (k.a != K1_POSR_KARTA_NIE || !nastepna_karta(k.b))
            ustaw(k.a, k.a == K1_POSR_KARTA_NIE ? pierwszy_powod : k.b);
        else
            w = K1_ODB_KONIEC; /* the question goes again, about the next card */
    } else if (w != K1_ODB_KONIEC)
        k1_log(TAG, "pośrednik grafiki: odrzucono komunikat");
    if (w != K1_ODB_KONIEC && karta.stan == K1_POSR_KARTA_SPRAWDZA)
        return;
    close(posrednik_kanal);
    posrednik_kanal = -1;
}

/* A broker ended: the question without an answer is a failure (its code in Ustawienia); a zone's broker — why. */
void posrednik_koniec(const struct usluga *u, int status)
{
    int kod = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    int nr = k1_profil_posrednika(u->profil);
    if (u->profil == K1_PROFIL_POSREDNIK && karta.stan == K1_POSR_KARTA_SPRAWDZA && zapytano)
        ustaw(K1_POSR_KARTA_BLAD, kod);
    else if (nr != 0)
        k1_log(TAG, "pośrednik grafiki strefy %d zakończył się (kod %d): %s", nr, kod,
               kod == 0                            ? "koniec strefy albo jej kanału"
               : kod == K1_POSR_KONIEC_ZAWIESZENIE ? "kontekst strefy zawiesił kartę — koniec szybkiej grafiki tej strefy"
               : kod == K1_KOD_SECCOMP             ? "zabronione wywołanie — koniec szybkiej grafiki tej strefy"
                                                   : "awaria — koniec szybkiej grafiki tej strefy");
}

/* Whether the card serves fast graphics, to Ustawienia (fd 4) when it changed or Ustawienia started. */
void posrednik_wyslij_ustawieniom(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_POSR_KARTA, 0, karta.stan, karta.kod, 0, 0, 0);
    if (ustaw_kanal < 0 || ustaw_kanal == wyslano)
        return;
    if (k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) == 0)
        wyslano = ustaw_kanal;
}

int posrednik_stan_karty(void)
{
    return karta.stan;
}

void posrednik_nowy_kanal_ustawien(void)
{
    wyslano = -1;
}

/* The broker of zone nr: the client's end of its channel (the VMM's, or the test program's), or -1. The card's broker
 * only where the card serves fast graphics; the test engine (test) always — with "the card's memory": a sparse memfd
 * of K1_POSR_BUFOR_MAKS bytes it shares as every buffer (step 6: the VMM maps it like a dma-buf; test image only). */
static int pamiec_testowa(void)
{
    int fd = k1_memfd_nowy("posrednik-testowy");
    if (fd >= 0 && (ftruncate(fd, (off_t)K1_POSR_BUFOR_MAKS) != 0 ||
                    fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW) != 0)) /* filmy writes into it: never smaller */
        close(fd), fd = -1;
    return fd;
}

/* 0.14.0: the broker of the zone's previous start may not be reaped yet (its VMM ended, the broker after it — the next
 * start came in the same turn of the main loop, test-strefa in CI): then the new zone got no broker at all (no fast
 * graphics, no films). With the zone's VMM gone, that broker serves nobody: it is ended and reaped here (at most 2 s;
 * the usual end — zakonczona). */
static void stary_zebrany(struct usluga *u, int nr)
{
    struct usluga *vmm = usluga_profilu(k1_strefa(nr)->profil);
    int status = 0;
    pid_t w = 0;
    if (u == NULL || u->pid <= 0 || (vmm != NULL && vmm->pid > 0))
        return;
    kill(u->pid, SIGKILL);
    for (int i = 0; i < 200 && (w = waitpid(u->pid, &status, WNOHANG)) == 0; i++) {
        struct timespec t = { 0, 10 * 1000 * 1000 };
        nanosleep(&t, NULL);
    }
    if (w == u->pid)
        zakonczona(u, status);
}

/* 0.20.0 (the GPU report, G2): the card's buffers one zone may have — a quarter of the computer's memory, from
 * K1_POSR_PAMIEC to K1_POSR_PAMIEC_MAKS (k1_posr_pamiec); before, 768 MiB on every computer. */
uint32_t posrednik_limit_mib(void)
{
    struct sysinfo si;
    uint64_t ram = sysinfo(&si) == 0 ? (uint64_t)si.totalram * si.mem_unit : 0;
    return (uint32_t)(k1_posr_pamiec(ram) >> 20);
}

int posrednik_dla_strefy(int nr, int test)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr);
    int k[1 + K1_POSR_GOSCIE], n, klient, rodzina = 0;
    stary_zebrany(u, nr);
    if (test)
        k[0] = pamiec_testowa(), n = k[0] >= 0;
    else
        n = karta.stan == K1_POSR_KARTA_UMIE ? pliki_karty(k, nr, &rodzina) : -1;
    if (u == NULL || (!test && (n < 1 || karta.stan != K1_POSR_KARTA_UMIE))) {
        zamknij(k, n);
        return -1;
    }
    klient = karta_uruchom_pliki(u, nr, test, k, n, rodzina, test ? 0 : posrednik_limit_mib()); /* 0.20.0 (G2) */
    zamknij(k, n);
    return klient;
}

void posrednik_strefa_koniec(int nr)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr);
    if (u != NULL && u->pid > 0)
        kill(u->pid, SIGKILL);
}

int32_t posrednik_pamiec_mib(int nr)
{
    return karta_pamiec_mib(karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr));
}

int posrednik_dziala(int nr)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_POSREDNIK, nr);
    return u != NULL && u->pid > 0;
}

int posrednik_karta_stan(void)
{
    return karta.stan;
}
