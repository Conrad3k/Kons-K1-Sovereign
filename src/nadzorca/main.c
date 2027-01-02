/* K1 nadzorca — starts, isolates and restarts the native services (ADR 0007).
 *
 * Every service runs in its own sandbox (src/wspolne/k1_klatka.h): own UID/GID, no capabilities,
 * no_new_privs, Landlock, seccomp allow list, cgroup limits. The supervisor opens the devices a
 * service needs (graphics card for ekran, input devices for wejscie) and passes the descriptors;
 * services never see device paths. nadzorca itself is root in a sandbox of its own
 * (klatka_nadzorcy.c, ADR 0112). Channels are AF_UNIX socketpairs: ekran gets a control channel
 * (fd 3) on which the supervisor hands over one end of every client channel with the client's
 * role and UID (k1_komunikat KLIENT); the client gets the other end as its fd 3.
 *
 * Logs: a service's stderr is a pipe read here; lines are sanitised, checked for the service's
 * tag (a service cannot pretend to be another one), rate limited and written to the console.
 * Restarts: a service that ends is started again after 0.2/1/2/4/4 s; more than K1_RESTARTY_MAKS
 * ends within a minute disable it. When ekran ends, its clients are stopped too and come back
 * with the new ekran.
 * Test image: /rdzen/system/test-systemu runs as root with fd 3 = a test channel (connect to ekran
 * with any role, run sandbox probes); nadzorca ends with its exit code.
 * Documentation: docs/komponenty/nadzorca.md. */
#include "nadzorca.h"

static double nastepny_raport; /* the next Zasoby report (each second while Zasoby runs) */
static double nastepne_skanowanie, nastepna_bateria; /* periodic device scan and battery read deadlines */

/* Signals through a signalfd, /dev/null for the services, cgroups; nadzorca's own sandbox; then kernel events, the
 * system services and the test program (test image). Returns the signalfd. */
static int przygotuj(void)
{
    sigset_t maska;
    int sfd;
    size_t i;

    sigemptyset(&maska);
    sigaddset(&maska, SIGCHLD);
    sigaddset(&maska, SIGTERM);
    sigaddset(&maska, SIGINT);
    sigaddset(&maska, SIGPIPE);
    sigprocmask(SIG_BLOCK, &maska, NULL);
    sfd = signalfd(-1, &maska, SFD_CLOEXEC | SFD_NONBLOCK);
    if (sfd < 0)
        k1_koniec(TAG, "signalfd: %s", strerror(errno));
    zero = open(DEV "/null", O_RDWR | O_CLOEXEC);
    if (zero < 0)
        k1_koniec(TAG, "/dev/null: %s", strerror(errno));
    if (k1_klatka_cgroupy() != 0)
        k1_koniec(TAG, "cgroup: nie można włączyć kontrolerów memory i pids: %s", strerror(errno));
    test_przygotuj(); /* test image: outside our sandbox */
    ladowacz_przygotuj(); /* 0.33.0 (ADR 0134): outside our sandbox so nadzorca stays without CAP_SYS_MODULE */
    nacisk_start(); /* ADR 0137: before the sandbox — the kernel wants CAP_SYS_RESOURCE for a window of a second */
    klatka_nadzorcy(); /* 0.29.5 (ADR 0112): from here on nadzorca can do only what it needs */

    uevent_otworz(); /* before the first look at any device: nothing that comes in between is missed */
    k1_bat_hist_init(&bat_hist, BATERIA_PROBKA);
    rozruch_wydanie();
    tpm_start(); /* 0.13.0 step 2: before skarbiec (an older K1 does not open the data) */
    k1_log_kopia = logi_zapamietaj; /* 0.13.0 step 3: the last lines for the rescue mode's report */
    ratunek_sprawdz(); /* 0.13.0 step 3: the rescue mode — only ekran, wejscie and the rescue screen */
    ladowacz_start(); /* 0.33.0 (ADR 0134): mount sterowniki.img and load hardware drivers before starting services */
    if (!tryb_ratunkowy)
        energia_start(); /* 0.25.10 (#45): runtime PM ("auto") for safe PCI controllers */
    for (i = 0; i < N_USLUG; i++) /* PRZY_STARCIE in k1_uslugi.h; applications start on request of gui */
        if (uslugi[i].kiedy == START_PRZY_STARCIE && !uslugi[i].wylaczona)
            start(&uslugi[i]);
    test_uruchom();
    if (!tryb_ratunkowy) /* the rescue mode: no network */
        siec_otworz();
    return sfd;
}

/* SIGTERM / SIGINT from init (stop the services) and ended children. Returns -1 to go on, or the exit
 * code of nadzorca. */
static int sygnaly(int sfd)
{
    struct signalfd_siginfo si;
    size_t i;
    while (read(sfd, &si, sizeof si) == (ssize_t)sizeof si) {
        if (si.ssi_signo == SIGTERM || si.ssi_signo == SIGINT) {
            k1_log(TAG, "zatrzymywanie usług");
            bateria_archiwum_koniec();
            ladowacz_zamknij();
            for (i = N_USLUG; i-- > 0;)
                if (uslugi[i].pid > 0)
                    kill(uslugi[i].pid, SIGTERM);
            return 0;
        }
    }
    for (;;) {
        int status;
        pid_t pid = waitpid(-1, &status, WNOHANG);
        if (pid <= 0)
            break;
        if (test_pid != 0 && pid == test_pid) {
            opisz("program testowy", status);
            return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
        }
        if (pid == proba.pid) {
            opisz(proba.nazwa, status);
            zamknij_log(&proba);
            proba.pid = 0;
            if (test_kanal >= 0)
                odpowiedz_testowi(WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status), -1);
            continue;
        }
        if (ladowacz_koniec(pid, status) || karta_ratunek_koniec(pid) || dzwiek_karta_koniec(pid, status))
            continue;
        for (i = 0; i < N_USLUG; i++)
            if (uslugi[i].pid == pid)
                zakonczona(&uslugi[i], status);
    }
    return -1;
}

/* #123: graphics cards, network cards or the backlight came, went or changed: those who looked at them look again. */
static void nowe_karty(int grafika, int siec, int podswietlenie)
{
    if (tryb_ratunkowy)
        return;
    if (grafika) {
        karta_pomiar_odswiez();
        posrednik_karta_zmiana();
        filmy_karta_zmiana();
        energia_nowe_karty();
    }
    if (grafika || podswietlenie)
        jasnosc_sprawdz_pozno();
    if (siec)
        siec_zmiana();
}

/* After every wake-up: due restarts, device changes, battery, Zasoby, the A/B boot check. */
static void okresowe(void)
{
    double t = k1_teraz();
    size_t i;
    ladowacz_okresowe(); /* 0.33.0 (ADR 0134): load drivers for newly plugged devices before re-scanning them */
    for (i = 0; i < N_USLUG; i++)
        if (uslugi[i].pid == 0 && !uslugi[i].wylaczona && uslugi[i].nastepny > 0 && uslugi[i].nastepny <= t)
            start(&uslugi[i]);
    /* Device changes: at once on a kernel event, otherwise every 10 s (every 2 s without uevent). */
    if (uevent_zalegle || t >= nastepne_skanowanie)
        uevent_wejscie = uevent_dysk = uevent_zasilanie = 1;
    if (uevent_zalegle)
        uevent_dzwiek = 1;
    if (uevent_drm || uevent_wejscie)
        uslugi_obudz(); /* ekran waits for a graphics card, wejscie for an input device */
    if (uevent_wejscie)
        sprawdz_nowe_wejscia();
    if (uevent_dysk) {
        szukaj_pozno();
        pendrive_sprawdz();
        inst_dyski_zmiana(t); /* 0.28.0: the Instalator's list again */
        if (etap_startu() == E_DANE && skarbiec()->pid == 0)
            skarbiec()->nastepny = t; /* the data partition may be there now */
    }
    if (uevent_zasilanie || t >= nastepna_bateria) {
        odczytaj_baterie(t);
        nastepna_bateria = t + (zasoby_kanal >= 0 || bateria_okienko ? BATERIA_CO_ZASOBY : BATERIA_CO);
    }
    if (t >= nastepne_skanowanie)
        nastepne_skanowanie = t + (uevent_fd >= 0 ? 10.0 : 2.0);
    nowe_karty(uevent_drm || uevent_zalegle, uevent_siec || uevent_zalegle, uevent_podswietlenie || uevent_zalegle);
    uevent_wejscie = uevent_dysk = uevent_zasilanie = uevent_drm = uevent_siec = uevent_podswietlenie = uevent_zalegle = 0;
    haslo_okresowe();
    if (tryb_ratunkowy) { /* 0.13.0 step 3: nothing else runs */
        ratunek_okresowe();
        return;
    }
    sen_okresowe(t); /* 0.29.0: may sleep here, for hours */
    inst_dyski_okresowe(t);
    karta_ratunek_okresowe(t); /* a network or a sound card that does not answer */
    energia_usb_okresowe(t);  /* #45: USB devices without a driver may sleep */
    siec_sprawdz(t);
    siec_stan_wyslij();
    wyslij_baterie();
    wyslij_ustawieniom();
    energia_ust_okresowe();
    energia_wyslij_ustawieniom(t);
    dzwiek_okresowe(t);  /* 0.12.0 step 1: the sound card and the clients' channels */
    bt_okresowe();       /* 0.31.5: Bluetooth — its sockets and the clients' channels */
    filmy_po_starcie(t); /* 0.10.9 step 2: the question, what the card decodes */
    filmy_wyslij_ustawieniom();
    komputer_okresowe(t); /* 0.29.0 (ADR 0111) */
    posrednik_po_starcie(t); /* 0.10.9 step 5: the question, whether the card serves fast graphics */
    posrednik_wyslij_ustawieniom();
    sesje_okresowe();
    strefy_rozdziel();
    strefy_zamykanie();
    strefy_na_karte(); /* 0.25.6: a session that waited for the card's answer at boot */
    strefy_pliki_okresowe(t); /* 0.29.5: a file whose zone stopped sending it */
    strefy_do_okresowe(); /* 0.11.0 step 3: a file waiting for its zone's VMM */
    bateria_archiwum(t);
    rozruch_po_starcie(t);
    tpm_okresowe(); /* 0.13.0 step 2: OCHRONA to gui and Ustawienia */
    wejscia_okresowe(); /* 0.13.0 step 5: OCHRONA USB — input devices that wait for the owner */
    obrazy_stref_po_starcie();
    od_nowa_krok(t); /* 0.10.10 step 1: the Instalator installs anew on the disk of the data */
    akt_ustawienie_okresowe(); /* 0.10.5 step 2b: updates through the network */
    akt_okresowe(t);
    sklep_okresowe(t);
    sklep_katalog_okresowe(t); /* 0.14.0 step 2a: the Sklep's catalog, what is installed */
    sklep_okno_okresowe();
    if (zasoby_kanal >= 0 && t >= nastepny_raport) {
        raport_zasobow();
        nastepny_raport = t + 1.0;
    }
}

static int strefy_dzialaja(void)
{
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        if (strefa_kanal[nr] >= 0)
            return 1;
    return 0;
}

/* Poll timeout: 1 s during boot or active work; up to 10 s (next scan/battery deadline) on a quiet desktop. */
static int czas_czekania(double t, double najblizszy)
{
    int spokoj = !tryb_ratunkowy && uevent_fd >= 0 && etap_startu() == E_PULPIT && od_startu_systemu() >= 25.0 &&
                 zasoby_kanal < 0 && ustaw_kanal < 0 && test_kanal < 0 && inst_kanal < 0 && inst_ster < 0 &&
                 !wifi_laczy() && !sklep_zajety() && !strefy_dzialaja() && !filmy_sprawdza() && posrednik_gotowy();
    int maks = spokoj ? 10000 : 1000;
    if (spokoj) {
        if (nastepne_skanowanie > 0 && (najblizszy < 0 || nastepne_skanowanie < najblizszy))
            najblizszy = nastepne_skanowanie;
        if (nastepna_bateria > 0 && (najblizszy < 0 || nastepna_bateria < najblizszy))
            najblizszy = nastepna_bateria;
    }
    if (najblizszy < 0)
        return maks;
    if (najblizszy <= t)
        return 0;
    double ms = (najblizszy - t) * 1000.0 + 1.0;
    return ms >= maks ? maks : (int)ms;
}

/* The earlier of two times; one that is not set (<= 0) does not count. */
static double wczesniej(double a, double b)
{
    return b > 0 && (a < 0 || b < a) ? b : a;
}

/* The channels nadzorca reads: each fd number may change while it is handled (restarts). */
static const struct {
    int *fd;
    void (*obsluz)(void);
} kanaly[] = {
    { &test_kanal, obsluz_test },     { &gui_kanal, obsluz_gui }, { &dzwiek_kanal, obsluz_dzwiek },
    { &haslo_kanal, obsluz_haslo },   { &przyciski_ep, obsluz_przyciski }, /* 0.29.0 (ADR 0109) */
    { &skarb_ster, obsluz_skarbiec }, /* skarbiec ending is seen by waitpid */
    { &inst_kanal, obsluz_instalacje }, { &inst_ster, obsluz_zapis },
    { &akt_kanal, obsluz_aktualizacje }, /* 0.10.5 step 1: Ustawienia → Aktualizacje */
    { &uevent_fd, obsluz_uevent }, { &pen_kanal, obsluz_pendrive }, { &podglad_kanal, obsluz_podglad },
    { &siec_kanal, obsluz_siec }, { &siec_rt, obsluz_rt }, { &wifi_nl, obsluz_wifi_nl },
    { &bt_kanal, obsluz_bluetooth }, { &ustaw_kanal, obsluz_ustawienia }, /* 0.31.5 (ADR 0127); 0.9.1: Wi-Fi on/off */
    { &filmy_kanal, obsluz_filmy }, { &posrednik_kanal, obsluz_posrednika }, /* 0.10.9: films, fast graphics by the card */
    { &sterowanie, obsluz_ekran },       /* 0.10.9 step 2 (S3): ekran's picture is on the screen */
    { &pob_skarb, obsluz_pobrania_skarb }, /* 0.11.0 step 2: files from the zones into Pobrane */
    { &do_skarb, obsluz_do_skarb },        /* step 3: files to the zones, their changed versions */
    { &sklep_czytaj, obsluz_sklep_pobrane }, /* 0.14.0 step 1b: an application's image from the download zone */
    { &sklep_skarb, obsluz_sklep_skarb },    /* …written into skarbiec */
    { &sklep_kanal, obsluz_sklep_okno }, { &muzyka_kanal, obsluz_muzyke }, /* the Sklep window; 0.17.5 */
    { &lad_kanal, obsluz_ladowacz }, { &nacisk_fd, obsluz_nacisk }, /* ADR 0137: programs wait for memory (strefy_balon.c) */
#define X_KANAL_STREFY(n, nr, ...) { &strefa_kanal[nr], obsluz_strefe_##n },
    K1_STREFY(X_KANAL_STREFY) /* 0.10.0 step 2: each zone's connections (strefy_siec.c) */
#undef X_KANAL_STREFY
#define X_KANAL_PEN(nr) { &pen_ster[nr], obsluz_czytniki }, { &pen_tresc[nr], obsluz_pen_tresc },
    X_KANAL_PEN(1) X_KANAL_PEN(2) X_KANAL_PEN(3) X_KANAL_PEN(4) /* 0.30.0: the sticks (pendrive.c, strefy_do.c) */
#undef X_KANAL_PEN
};
#define N_KANALOW (sizeof kanaly / sizeof kanaly[0])

int main(void)
{
    int sfd = przygotuj(), kod;
    size_t i;

    for (;;) {
        struct pollfd pfd[1 + N_KANALOW + N_USLUG + 2];
        struct usluga *zrodla[1 + N_KANALOW + N_USLUG + 2];
        nfds_t n = 0;
        double t = k1_teraz(), najblizszy = -1;

        pfd[n].fd = sfd;
        pfd[n].events = POLLIN;
        zrodla[n++] = NULL;
        for (i = 0; i < N_KANALOW; i++) {
            pfd[n].fd = *kanaly[i].fd;
            pfd[n].events = kanaly[i].fd == &nacisk_fd ? POLLPRI : POLLIN; /* PSI: always "ready to read" */
            zrodla[n++] = NULL;
        }
        for (i = 0; i < N_USLUG; i++) {
            pfd[n].fd = uslugi[i].log;
            pfd[n].events = POLLIN;
            zrodla[n++] = &uslugi[i];
            if (uslugi[i].pid == 0 && uslugi[i].nastepny > 0 &&
                (najblizszy < 0 || uslugi[i].nastepny < najblizszy))
                najblizszy = uslugi[i].nastepny;
        }
        pfd[n].fd = proba.log;
        pfd[n].events = POLLIN;
        zrodla[n++] = &proba;
        pfd[n].fd = ladowacz_usluga.log;
        pfd[n].events = POLLIN;
        zrodla[n++] = &ladowacz_usluga;
        najblizszy = wczesniej(najblizszy, zasoby_kanal >= 0 ? nastepny_raport : -1);
        najblizszy = wczesniej(najblizszy, strefy_wylaczanie_kiedy()); /* right after the screen "Wyłączanie" was shown */
        najblizszy = wczesniej(najblizszy, sen_kiedy());
        najblizszy = wczesniej(najblizszy, strefy_rozdziel_kiedy());
        najblizszy = wczesniej(najblizszy, ladowacz_kiedy());
        najblizszy = wczesniej(najblizszy, dzwiek_karta_kiedy(t));
        if (poll(pfd, n, czas_czekania(t, najblizszy)) < 0 && errno != EINTR)
            k1_koniec(TAG, "poll: %s", strerror(errno));

        for (i = 1 + N_KANALOW; i < n; i++)
            if (pfd[i].fd >= 0 && (pfd[i].revents & (POLLIN | POLLHUP | POLLERR)))
                czytaj_log(zrodla[i]);
        for (i = 0; i < N_KANALOW; i++) {
            struct pollfd *p = &pfd[1 + i];
            short z = kanaly[i].fd == &nacisk_fd ? POLLPRI : kanaly[i].fd != &skarb_ster ? (POLLIN | POLLHUP | POLLERR) : POLLIN;
            if (*kanaly[i].fd >= 0 && p->fd == *kanaly[i].fd && (p->revents & z))
                kanaly[i].obsluz();
        }

        if ((pfd[0].revents & POLLIN) && (kod = sygnaly(sfd)) >= 0)
            return kod;
        okresowe();
    }
}
