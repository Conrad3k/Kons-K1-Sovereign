/* K1 nadzorca — shared declarations of its modules (0.6.0, ADR 0019). */
#ifndef K1_NADZORCA_H
#define K1_NADZORCA_H

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysinfo.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_klatka.h"
#include "k1_komunikat.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_bat_arch.h"
#include "k1_efi.h"
#include "k1_efi_wpis.h"
#include "k1_io.h"
#include "k1_memfd.h"
#include "k1_skarb_klient.h"
#include "k1_teraz.h"
#include "k1_uslugi.h"

#include "bateria.h"
#include "dyski.h"
#include "uevent.h"

#include <linux/netlink.h>

#define TAG "K1-NADZORCA"
#define DEV "/rdzen/jadro/dev"
#define SYS "/rdzen/jadro/sys"
#define TEST "/rdzen/system/test-systemu"
#define K1_CGROUP "/rdzen/jadro/sys/fs/cgroup"
#define MAKS_URZADZEN 32
#define K1_RESTARTY_MAKS 5
#define OOM_TLO 800 /* oom_score_adj of a zone (VMM, its film decoder, its broker): the kernel takes them first */
#define OKNO_RESTARTOW 60.0
#define LOG_LINIA 400
#define LOG_NA_SEKUNDE 20.0
#define LOG_NARAZ 100.0 /* lines of one service at once: a zone's start is about 50 in half a second */

#define N(t) (unsigned)(sizeof(t) / sizeof((t)[0]))

/* The channels nadzorca gives a program besides the one to ekran: its fds in the order of its row in K1_SYSTEM /
 * K1_APLIKACJE (k1_uslugi.h; the names: kanaly.h). The ends we keep live in the module that serves them. */
enum kanal_rodzaj {
    KN_BRAK = 0, /* (the end of a list) */
    KN_WEJSCIA, /* the input devices (wejscie: as many fds as there are devices — always last) */
    KN_SKARB,   /* to skarbiec, the service's profile as the owner (none without skarbiec) */
    KN_DO,      /* one way from us: we write, the service checks that we (UID 0) send */
    KN_OD,      /* requests to us and our replies: both ends check the sender (SO_PASSCRED) */
    KN_PLIK,    /* KN_DO whose end is the application's own: plik_kanal[its number] (a file to open) */
    KN_SIEC,    /* 0.9.1 step 2: from the application straight to siec (a Wi-Fi password, not through us): its other end
                 * goes to siec in SIEC_USTAWIENIA, siec checks the sender (none while siec does not run) */
};
struct kanal {
    enum kanal_rodzaj rodzaj;
    int *nasz;          /* KN_DO / KN_OD: our end (the previous one is closed when the service starts again) */
    void (*nowy)(void); /* KN_DO / KN_OD: forget what was sent on the previous channel, or NULL */
};
#define K1_KANALY_MAKS 4 /* channels of one program (a longer list in k1_uslugi.h does not build) */

enum kiedy_start {
    START_PRZY_STARCIE, /* at boot, and again after it ends (K1_RESTARTY_MAKS in OKNO_RESTARTOW) */
    START_NA_PROSBE,    /* applications: on request of gui; services: by their module; never again by itself */
};

struct usluga {
    const char *nazwa, *program, *tag;
    int profil;
    enum kiedy_start kiedy;
    int rola, aplikacja;  /* clients of ekran: K1_ROLA_* (K1_ROLA_BRAK: not a client), application number */
    int kolejna;          /* one more row of the same profile (czytnik: of stick kolejna + 1), 0: the first */
    struct kanal kanaly[K1_KANALY_MAKS]; /* fd 4, 5, … for a client of ekran; fd 3, 4, … for the others */
    pid_t pid;
    int log;              /* read end of its stderr pipe, -1 */
    char linia[LOG_LINIA];
    size_t dl;
    double zetony, ost_zeton;
    unsigned long pominiete;
    double nastepny;      /* when to start again (0: not scheduled) */
    unsigned awarie;
    double okno;
    int wylaczona;
    int bez_liczenia;     /* stopped because ekran ended: not counted as a failure */
    int czeka;            /* it waits for another part of the start (poczekaj): `nastepny` is only the latest time */
    char argument[12];    /* its one argument, if any (dekoder: the application it decodes for; 0.8.2) */
    char argument2[4];    /* a second one (0.10.0: the VMM of a zone — the guest's test mode) */
    char argument3[8];    /* a third one (0.10.1 step 2: the VMM — the guest's memory, its upper limit in MiB) */
    char argument5[2];    /* a fifth (0.13.5 step 2: the VMM — "1" its guest may hear the microphone) */
    char argument6[2];    /* a sixth (0.28.7: the VMM — "1" a file from Pliki waits to be opened in it) */
    char argument4[K1_STREFA_CEL_MAKS + 1]; /* a fourth (0.10.2 step 1: the VMM — its session's name; "" none; 0.10.5:
                                             * the download zone — what it downloads) */
};

/* uslugi[]: the system services (K1_SYSTEM), the applications, the VMMs of the zones (K1_STREFY, 0.10.0), the zones'
 * film decoders (0.10.9 step 2) and graphics brokers (step 5) */
#define N_USLUG (0 K1_SYSTEM(K1_X_LICZ) + K1_APL_MAKS + 4 * K1_STREFY_MAKS + (K1_PENDRIVE_MAKS - 1)) /* + further czytniki */
struct usluga *usluga_profilu(int profil);

#define BATERIA_CO 15.0     /* s between reads (ACPI: the embedded controller) */
#define BATERIA_CO_ZASOBY 2.0 /* while Zasoby or gui's battery popover shows the power draw */
#define BATERIA_PROBKA 30   /* s between history samples (doubles when the history is compacted) */
/* profile.c */
extern const struct k1_profil profile[K1_PROFIL_MAKS + 1];
/* 0.31.5: the sandbox of a graphics broker lets through the ioctls of its card's family alone (K1_POSR_RODZINA_*; 0: the
 * common ones — the test engine). In profile[] stands every family's: what nadzorca's own sandbox leaves its children. */
void klatka_posrednika(struct k1_profil *p, int rodzina);

/* uslugi.c */
extern struct usluga uslugi[N_USLUG];
extern struct usluga proba;
extern int sterowanie; /* our end of ekran's control channel */
extern int zero;
extern int gui_kanal;
struct usluga *skarbiec(void);
struct usluga *ekran(void);
pid_t uruchom(struct usluga *u, const struct k1_profil *p, const int *fds, int n);
int kanal_do_ekranu(int rola, int apl, int uid);
void start(struct usluga *u);
void uslugi_obudz(void); /* what the waiting ones wait for may be there: they look now */
void opisz(const char *nazwa, int status);
void zakonczona(struct usluga *u, int status);
void uruchom_aplikacje(int apl);
void pokaz_aplikacje(int apl); /* the desktop shows its window (skarb.c) */

/* prosby_pulpitu.c */
void wylacz(int restart);       /* gui asks: the zones close first (strefy_zamyk.c), then wylacz_teraz */
void wylacz_teraz(int restart); /* init powers off (SIGTERM) or restarts (SIGINT) */
void obsluz_gui(void);

/* haslo_ekran.c (0.29.0, ADR 0109): the password screen's channels, and the lock after sleep */
extern int haslo_kanal, haslo_stan;
void haslo_nowy_kanal(void);
void haslo_okresowe(void);     /* the battery and whether K1 can sleep, when they changed */
void obsluz_haslo(void);
int blokada_trwa(void);        /* 1: the session is locked — the password screen over the running desktop */
void blokada_zaloz(void);      /* before sleep, when the vault has a password */
void blokada_zdejmij(const char *powod);
void blokada_dla_ekranu(void); /* ekran has just started */

/* klucz_sen.c (0.31.0, ADR 0121): the key of the data leaves the memory for the time of sleep (with a password) */
int klucz_spi(void);           /* 1: it is gone — skarbiec answers nobody but the password screen */
void klucz_przed_snem(void);   /* the session is locked, sleep comes: the history and the zones' disks are saved */
int klucz_zabierz(void);       /* skarbiec was asked to wipe it (then sen_klucz); 0: nothing to wait for */
void klucz_od_skarbca(int nie_ma); /* its answer (SKARB_KLUCZ) */
void klucz_wrocil(void);       /* the right password */
void klucz_nowa_strefa(int nr); /* a zone started meanwhile is told */

/* sen.c (0.29.0, ADR 0109): sleep */
void sen_klucz(void);          /* skarbiec answered about the key: the computer may sleep */
void sen_prosba(const char *powod); /* log words; refused when this computer cannot sleep now */
void sen_pokrywa(int zamknieta); /* the lid was closed / opened (przyciski.c) */
void sen_przycisk(int zasilania); /* the power button, or the sleep button (0) */
void sen_od_ekranu(int co);    /* SEN_EKRAN from ekran: K1_SEN_EKRAN_* */
void sen_okresowe(double t);
double sen_kiedy(void);        /* when sen_okresowe has work, -1: none */
int sen_stan_komunikat(struct k1_komunikat *k); /* SEN_STAN now; its number changes with every change */
void sen_nowy_gui(void);
void sen_nowe_ustawienia(void);
void sen_zrodla_przed(void);   /* sen_zrodla.c: before the sleep… */
int sen_zrodla_po(char *kto, size_t n); /* …after it: what woke the computer up; 1: the power button */

/* przyciski.c (0.29.0, ADR 0109): the power button, the sleep button and the lid */
extern int przyciski_ep;       /* an epoll of their input devices, -1: none yet */
void przyciski_dodaj(int nr, int fd); /* eventN, open; closed here when it goes */
void obsluz_przyciski(void);
int przyciski_pokrywa(void);   /* 1 closed, 0 open, -1 no lid */

/* logi.c */
void czytaj_log(struct usluga *u);
void zamknij_log(struct usluga *u);

/* urzadzenia.c */
int otworz_karte(int z_ekranem); /* the card node for ekran: the card with the laptop's own screen; -1 none (yet) */
extern int karta_ekranu_nr; /* its N of drm/cardN, -1 none */
void karta_bez_monitora(int profil, int status); /* a service ended: ekran with no monitor → another card next time */
int otworz_partycje_danych(int *ile);
int dane_z_pendrive(int stan); /* 0.22.4: the disk's K1-DANE failed on a start from a stick — use the stick's */
void dane_z_dysku(void);       /* the end of the stick's first start (powitanie.c): the disk's K1-DANE again */
/* zwiad.c — what K1 did not make, read by zwiadowca in its cage (0.31.0, ADR 0122); every answer checked field by field */
struct k1_zwiad_tablica;
struct zwiad_wpis { /* a boot entry of the firmware: `plik` its name in efivarfs, `nr` its number; dobry: 1 read, in `w` */
    char plik[64];
    int nr, dobry;
    struct k1_efi_wpis w;
};
int zwiad_efi(const char *nazwa, struct k1_efi *e); /* partition `nazwa` (sysfs): 0 a K1-EFI, -1 not one (or no answer) */
/* The table of `dysk` with K1-DANE (which starts at sector `od`) to its end, ready to write; its g.wynik as k1_gpt_powieksz.
 * NULL: no answer. */
const struct k1_zwiad_tablica *zwiad_tablica(const char *dysk, uint32_t sektor, uint64_t sektory, uint64_t od);
int zwiad_wpisy(struct zwiad_wpis *w, int n); /* reads the `n` named entries: 0 or -1 */
struct k1_plyta;
const struct k1_plyta *zwiad_plyta(const char *dysk); /* the block of K1's disc in medium `dysk` (ADR 0136), NULL: none */
int dane_puste(const char *dev); /* powieksz.c: 1 K1-DANE `dev` was never used (its first MiB is zeros) */
int otworz_dane(int *ile); /* powieksz.c: the same, K1-DANE first grown to the end of a USB stick when still empty */
int zapas_danych_mib(void);    /* powieksz.c: MiB the stick has after K1-DANE (0: not a stick, under 16 MiB) */
void powieksz_na_prosbe(void); /* powieksz.c: skarbiec's POWIEKSZ_DANE (a gesture in Ustawienia, ADR 0033) */
int czekaj_na_dane(double od_startu);
double od_startu_systemu(void);
int dysk_ze_znakiem(const char *znak); /* a disk-mark of the QEMU tests (serial "k1-test-…") */
int dane_na_dysku(void);               /* 1: skarbiec has the K1-DANE of an internal disk */
int rdzen_wbudowany(void);             /* 1: started from k1.efi, a K1 as released (urzadzenia.c) */
int start_z_pendrive(void);            /* 1: K1 started from a K1 stick (urzadzenia.c) */
int kopia_testowa(void);               /* 1: the kernel's console on the serial port (the test copy, ADR 0059) */
extern int uevent_fd;
extern int uevent_wejscie, uevent_dysk, uevent_zasilanie, uevent_drm, uevent_siec, uevent_podswietlenie,
    uevent_zalegle; /* seen since the last loop pass */
void uevent_otworz(void);
void obsluz_uevent(void);

/* wejscia.c (0.13.0 step 5, ADR 0060): the input devices for wejscie, the consent to a new one from USB */
int otworz_wejscia(int *fd);
int wejscia_czekamy(void); /* 1: no input device yet, at most WEJSCIA_CZEKAJ_S */
void sprawdz_nowe_wejscia(void);
void wejscia_zgoda(int pozwol, int32_t nr_pytania); /* gui's OCHRONA USB_ZGODA */
void wejscia_nowy_gui(void);
int wejscia_po_pulpicie(void);        /* 0.31.0: the first desktop was on screen: new USB devices ask */
void wejscia_pytanie_zmienione(void); /* zgoda_usb.c: what waits for the owner's consent changed */
void wejscia_okresowe(void); /* OCHRONA USB to gui when what waits changed */

/* skarb.c */
extern int skarb_ster;
extern int stan_skarbca;
enum etap_startu { E_DANE, E_STAN, E_HASLO, E_PRZELACZANIE, E_PULPIT };
void przejdz(enum etap_startu nowy, const char *powod);
enum etap_startu etap_startu(void);
extern int skarb_bez_dysku;
extern char skarb_dane[32];
int kanal_do_skarbca(int wlasciciel, int uid);
int kanal_do_skarbca_obrazu(int profil); /* 0.14.0 step 1b: nadzorca's channel that writes a zone's image */
void szukaj_pozno(void);
void zamknij_sesje(void);
void obsluz_skarbiec(void);

/* instalacja.c */
extern int inst_kanal;
extern int akt_kanal; /* 0.10.5 step 1: Ustawienia → Aktualizacje */
extern int inst_ster;
struct usluga *instalator(void);
void inst_nowy_kanal(void);
void akt_nowy_kanal(void);
int otworz_urzadzenie(const char *nazwa, int flagi);
void obsluz_instalacje(void);
void obsluz_aktualizacje(void);
void obsluz_zapis(void);
void inst_koniec(void); /* the writing program ended */
void otworz_aktualizacje(void); /* Ustawienia on Aktualizacje (Instalator's link, gui's window) */
int inst_efi_k1(char *efi, size_t n, int *pendrive); /* the K1-EFI K1 runs from (0.10.5 step 2b) */
int inst_zapis(int okno, int nr, int tryb);         /* the writing program for disk nr of the window's list */
int inst_skanuj(struct k1_dyski *l); /* k1_dyski_skanuj, and with two K1 sticks the one with this release (inst_dyski.c) */
int inst_kontroler_raid(void);       /* 1: a storage controller in RAID mode (Intel RST, VMD) — it may hide the disk */
int inst_bez_uefi(void);             /* 1: K1 started without UEFI, and from a disk it starts only through it (0.33.8) */
void inst_dyski_znane(void);         /* the Instalator window asks for the list now: INST_ZMIANA only after another change */
void inst_dyski_zmiana(double t);    /* a disk may have come or gone: INST_ZMIANA to the window in a moment, if one did */
void inst_dyski_okresowe(double t);
int inst_dysk_teraz(int okno, int nr, struct k1_dyski *teraz); /* disk nr of its list still there: its index, or < 0 */
/* inst_okno.c (0.14.8 step 2, ADR 0076): K1 beside another system / away from its disk through the write window */
int inst_okno(int okno, int nr, int tryb, int mib, int domyslnie); /* 0, or K1_INST_BLAD_* */
int inst_okno_koniec(int udane); /* the job ended: the window away, the boot entry — K1_WPIS_* for INST_WYNIK d */
int inst_okno_test(void);        /* test image only: a window over the in-system test's NVMe disk — its fd, or -1 */
int inst_uruchom(const int *fds, int n, int tryb, int zad, int sektor, int c); /* the writing program for one job */
/* The jobs of the writing program that no window's disk list starts (inst_uruchom `zad`; a window's job: its number) */
#define ZADANIE_SIEC (-2)   /* 0.10.5 step 2b: an update through the network (aktualizacja.c) */
#define ZADANIE_RAPORT (-3) /* 0.13.0 step 3: the rescue mode's report onto a USB stick (ratunek.c) */
#define ZADANIE_SKLEP (-4)  /* 0.14.0 step 2a: the Sklep's catalog checked (sklep_katalog.c) */
#define ZADANIE_MAPA (-5)   /* 0.14.8 step 1: the map of the disks for the Instalator window (inst_mapa.c) */
/* inst_mapa.c (0.14.8 step 1, ADR 0072): the map of the disks, read by the writing program, checked here */
struct k1_mapa;
int inst_mapa_start(const struct k1_dyski *l);         /* 0: the writing program reads the tables of l's disks */
const struct k1_mapa *inst_mapa_wynik(int wynik);      /* its answer checked: the map, or NULL */
const struct k1_mapa *inst_mapa_ostatnia(void);        /* the last map checked (the report), or NULL */
struct k1_mapa_dysk;
const struct k1_mapa_dysk *inst_mapa_dysku(int nr, const char *nazwa); /* disk nr of it, if it is that disk; or NULL */
int inst_mapa_komunikaty(const struct k1_mapa *m, int i, struct k1_komunikat *k, int maks); /* INST_MAPA, INST_CZESC */
void inst_odmowa(int okno, int tryb, int r);        /* a refused job: its result to the window */
/* od_nowa.c (0.10.10 step 1): the Instalator installs anew on the disk of the data in use */
int od_nowa_start(int okno, int nr, int tryb, int mib, int domyslnie, const char *dysk);
void od_nowa_zwolnione(void); /* skarbiec's SKARB_ZWOLNIONO */
void od_nowa_krok(double t);  /* from the main loop */
int od_nowa_bez_danych(void); /* 1: no K1-DANE for skarbiec any more */
/* inst_zadania.c (0.14.8 step 1: out of instalacja.c) */
int inst_siec(int tryb, int zrodlo, int ogl, int c); /* the writing program for updates through the network */
int inst_sklep(int zrodlo, int wynik, int c); /* 0.14.0 step 2a: the writing program checks the Sklep's catalog */

/* aktualizacja.c, aktualizacja_ust.c — updates through the network (0.10.5 step 2b, ADR 0046) */
void akt_okresowe(double t);
void akt_od_zapisu(const struct k1_komunikat *k); /* INST_ETAP, INST_SIEC, INST_GOTOWE of its jobs */
void akt_prosba(int a);           /* AKT_PROSBA a (Ustawienia; gui: ZAINSTALUJ only) */
void akt_nowe_okno(void);         /* Ustawienia connected: the state again */
void akt_nowy_gui(void);          /* gui (re)started: send the last state and announcement again */
void akt_po_probie(void);         /* 0.25.6: rozruch.c settled a trial — the disk's state is read again */
int akt_gniazdo(void);            /* the download zone asks for its end (once): the fd, or -1 */
void akt_strefa_koniec(void);     /* the download zone ended */
void akt_ustawienie(int wlaczone, int galaz); /* "Sprawdzaj sam" and the branch (K1_GALAZ_*) as read from skarbiec */
int akt_ustawienie_wczytane(void);
int akt_sam(void);                 /* 0.14.0 step 2b: "Sprawdzaj sam" is on (and read) — the Sklep's updates too */
int akt_galaz(void);               /* 0.22.0 step 4 (ADR 0090): the update branch K1 listens to, K1_GALAZ_* */
void akt_zapisz_ustawienie(int wlaczone, int galaz);
void akt_ustawienie_okresowe(void);

/* sklep.c — the jobs on the images of the applications from the Sklep in skarbiec (0.14.0 step 1b, ADR 0066 pkt 4; step
 * 2b — two places: sklep_spis.c, sklep_obrazy.c; what they share: sklep_wew.h) */
extern int sklep_czytaj, sklep_skarb; /* the download's socket while we take bytes; the image channel (main.c polls) */
int sklep_zajety(void);        /* 1: a job runs (also the reading of what is installed) */
int sklep_praca(int nr);       /* K1_STREFA_INSTALUJ / _USUN while zone nr's job runs, else 0 */
int sklep_gniazdo(void);       /* the download zone asks for its end (once): the fd, or -1 */
void sklep_strefa_koniec(void); /* the download zone ended */
void obsluz_sklep_pobrane(void);
void obsluz_sklep_skarb(void);
void sklep_okresowe(double t);
/* sklep_spis.c — what skarbiec holds, once after the start (step 2a); what stopped jobs left (step 2b) */
int sklep_spis_gotowy(void);   /* 1: what is installed is known */
void sklep_spis_od_nowa(void);  /* 0.19.0: a new skarbiec — read what is installed again once it is open */
void sklep_spis(void);
/* sklep_obrazy.c — which image an application runs (step 2b, ADR 0066 pkt 6) */
/* K1_STREFA_INSTALUJ / _USUN zone nr's image (z_danymi: its disk in skarbiec too — 0.14.0 step 2a, D3): 0 started (or,
 * not from the test program, waiting for another job), -1 refused */
int sklep_prosba(int nr, int praca, int z_testu, int z_danymi);
int sklep_linia(int nr);       /* a sealed memfd with the line of the image zone nr starts with (its VMM's fd 12), -1 */
void sklep_obraz_w_oknie(int nr); /* zone nr's VMM: the guest's first picture is in the window */
int sklep_strefa_zakonczona(int nr, int powod); /* zone nr ended (K1_STREFA_* or 0): 1 — K1 handles it, no window */
void sklep_obrazy_okresowe(double t);
/* sklep_katalog.c — the Sklep's catalog and what K1 knows of each application from the Sklep (0.14.0 step 2a) */
#include "k1_obraz_strefy.h"
struct sklep_apl {
    char linia[161]; /* the line of the image it runs ("": not installed) — sklep_spis.c, sklep_obrazy.c */
    char nowa[161];  /* step 2b: a new image's line, waiting for its first start ("": none) */
    char odrzucona[161]; /* step 2b: a new image whose first start failed — not again until the catalog has another */
    int miejsce, nowe; /* step 2b: their places in skarbiec (k1_ob_obrazu), -1: none */
    int proba;       /* step 2b: its VMM started with the new image */
    int blad;        /* K1_SKLEP_BL_* of its last job */
    int procent;     /* while its image downloads */
};
extern struct sklep_apl sklep_apl[K1_STREFY_MAKS + 1];
extern int sklep_katalog_stan; /* K1_SKLEP_KAT_* */
extern int sklep_test;         /* the test of the Sklep (disk "k1-test-sklep"; -1: not looked yet) */
int sklep_stan(int nr, int32_t *mib, int32_t *d); /* K1_SKLEP_* of zone nr; its image's MiB, the percent / minutes */
/* The line to install for zone nr — the catalog's, confirmed, for this base and K1, from a recent catalog: its length
 * (into t, NUL ended; where its image is — k1_sklep_cel_obrazu — into cel), or 0. */
size_t sklep_katalog_linia(int nr, char *t, size_t n, struct k1_obraz_strefy *o, char *cel, size_t cel_n);
/* 0.25.0 (ADR 0094): the versions of zone nr's application — of its installed image (0: not installed or not in the
 * catalog) and the catalog's for this K1 (0: none). */
void sklep_katalog_wersje(int nr, uint32_t *zainstalowana, uint32_t *w_katalogu);
int sklep_katalog_gniazdo(void);       /* the download zone's end for the catalog (once), or -1 */
void sklep_katalog_strefa_koniec(void);
void sklep_katalog_wynik(int32_t r);   /* the writing program's result of mode SKLEP (instalacja.c) */
void sklep_katalog_teraz(void);        /* the Sklep window opened: a check unless a recent one */
void sklep_katalog_okresowe(double t);
void sklep_katalog_galaz(void);        /* 0.22.0 step 4: K1 listens to another branch — its catalog, checked anew */
void sklep_katalog_jezyk(void);        /* 0.28.0: K1 speaks another language — the same (jezyk.c) */
void sklep_obrazy_jezyk(void);         /* sklep_obrazy.c: the installed applications may change their image for it */
/* sklep_okno.c — the Sklep window's channel (0.14.0 step 2a) */
extern int sklep_kanal;
void sklep_nowy_kanal(void);
void obsluz_sklep_okno(void);
void sklep_okno_katalog(void);
void sklep_okno_wszystko(void); /* what changed, to the window and gui */
void sklep_okno_okresowe(void);

/* pendrive.c — Pliki's requests, the USB sticks and their czytniki (0.8.0 step 3, ADR 0031; 0.30.0, ADR 0116) */
extern int pen_kanal, pen_ster[K1_PENDRIVE_MAKS + 1], pen_tresc[K1_PENDRIVE_MAKS + 1];
void pliki_wyslij(struct k1_komunikat k, int fd); /* to Pliki's fd 6 */
void pendrive_nowy_kanal(void);
void pendrive_sprawdz(void);
void pendrive_koniec(int nr);
void pisarz_koniec(void);
int pendrive_kanal(int nr); /* our own channel to the czytnik of stick nr (content for a zone), or -1 */
void obsluz_pendrive(void);
void obsluz_czytniki(void);

/* dekoder.c — a picture decoder for Pliki (0.8.0 step 4, ADR 0032), for more clients (0.8.2 step 3: Podgląd, step 4) */
extern int podglad_kanal;     /* our end of Podgląd's fd 6 (its requests for a dekoder) */
void dekoder_otworz(int apl); /* a request of application `apl` (its row in the table of clients) */
void obsluz_podglad(void);
void dekoder_koniec(void);

/* muzyka.c — the music decoder for Muzyka (0.17.5, ADR 0084) */
extern int muzyka_kanal;       /* our end of Muzyka's fd 6 (KANAL_MUZYKI) */
void muzyka_nowy_kanal(void);  /* a new Muzyka: its channel to the sound service again */
void obsluz_muzyke(void);
void muzyka_dekoder_koniec(void);

/* strefy.c (0.10.0, ADR 0042): the VMM of zone `nr` (its row of K1_STREFY); tryb: the guest's test mode (test only);
 * z_testu: the test program asked — the test decides its balloon, not the rozdzielacz (but in test mode 10) */
void strefa_uruchom(int nr, int tryb, int z_testu);
void strefa_uruchom_znowu(int nr); /* 0.14.0 step 2b: as it was started last (its tryb, the test program's or not) */
int strefa_pobierania(const char *cel, int test); /* 0.10.5 step 2b: the download zone, downloading `cel`; 1 started */
/* The VMM of zone nr ended with `status` (waitpid): unless the user closed it, gui says why (0.10.0 step 3, S26);
 * `cicho` — K1 stopped it itself, or a test's hostile guest: only the log. */
void strefa_koniec(int nr, int status, int cicho);
/* strefy_zamyk.c (0.10.2 step 1): closing in the background, opening again while closing (D2), power off (S5) */
void strefa_zamyka(int nr);       /* the VMM said STREFA_ZAMYKA: its window is gone, its machine ends */
void strefa_procesor(int nr, const struct k1_komunikat *k); /* 0.25.1 (strefy.c): STREFA_PROCESOR — to the log and gui */
int strefa_otworz_po_zamknieciu(int nr, int tryb, int z_testu); /* 1: it is closing — it opens when it ended */
int32_t strefy_zamykane(void);    /* bit nr-1: zone nr is closing (STREFY_STAN e) */
int strefa_otwarta(int nr);       /* 1: zone nr runs, or opens by itself in a moment (also: K1 powers off — nothing opens) */
int strefa_na_karte(int nr);      /* 1: it waits for the graphics card's answer before it starts (strefy.c) */
void strefy_przed_wylaczeniem(int restart); /* asks the zones to close; wylacz_teraz follows from strefy_zamykanie
                                             * (zones closed — or 30 s — and the screen "Wyłączanie" shown long enough) */
double strefy_wylaczanie_kiedy(void); /* when the screen "Wyłączanie" has been shown long enough (-1: no power off) */
void strefy_na_karte_anuluj(void); /* 0.25.6: the power off — a waiting session does not open */
void strefy_na_karte(void);       /* 0.25.6: every loop: a session that waited for the card's answer opens */
void strefy_zamykanie(void);      /* every loop: a zone that waited opens; the power off once the zones ended */
/* strefy_siec.c (0.10.0 step 2, ADR 0043 T9): the browser's connections — each running zone's channel (VMM's fd 7) */
/* strefy_ust.c (0.10.0 step 5): the sessions as the user set them — kept in skarbiec, sent to gui, ekran, Ustawienia */
int sesja_pamieta(int nr);        /* 1: zone nr gets its disk (it remembers, the vault is on a disk, they were read) */
const char *sesja_nazwa(int nr);  /* its session's name ("" for a zone without a session) */
int sesja_grafika(int nr);        /* 0.10.9 step 6: 1 — fast graphics and films with the card on in its session */
int sesja_mikrofon(int nr);       /* 0.13.5 step 2: 1 — the switch "Mikrofon" on in its session */
void sesja_zainstalowana(int nr); /* 0.14.0 step 4: an application installed — its switch "Mikrofon" as its row says */
extern int strefa_mikrofon[K1_STREFY_MAKS + 1]; /* strefy.c: zone nr's VMM may hear (as it started) — dzwiek.c */
void sesje_okresowe(void);        /* every loop: read them, send what changed */
void sesje_nowy_kanal(int kto); /* a new channel of gui (0), Ustawienia (1) or Zasoby (2): send everything again */
void sesje_prosba(const struct k1_komunikat *k, int z_testu); /* STREFA_TRWALOSC / _NAZWA / _WYCZYSC / _GRAFIKA */
void sesje_wyczyszczono(const struct k1_komunikat *k);        /* skarbiec's SKARB_WYCZYSZCZONO */
void strefa_dane_usun(int nr); /* 0.14.0 step 2a: an application removed with its data — its disk in skarbiec */
int do_ekranu_fd(void);           /* uslugi.c: our end of ekran's control channel (-1: none) */
extern int strefa_kanal[K1_STREFY_MAKS + 1];
int strefa_kanal_nowy(int nr);  /* a new channel for zone nr: the VMM's end (fd), or -1 */
void strefa_kanal_koniec(int nr); /* the zone ended: its channel goes */
/* strefy_balon.c (0.10.1 step 2, ADR 0044): the zone's memory from its VMM (STREFA_PAMIEC), its balloon's target;
 * step 3 (T6, D3): the rozdzielacz — the computer's memory for K1 and every zone */
void strefa_pamiec_start(int nr, uint32_t granica, uint32_t start, int rozdzielacz); /* 0: a test's zone */
void strefa_pamiec(int nr, const struct k1_komunikat *k);
int strefa_pamiec_koniec(int nr);             /* the last numbers to the log; 1: K1 closed it for memory */
void strefa_balon(int nr, int32_t mib);       /* the test program's target: the test decides from now on */
void strefa_fokus(int nr);                    /* gui: the zone whose window has the focus (0: none) */
int64_t strefy_na_nowa(int64_t dostepna);     /* MiB a session that opens now can count on, when K1 has `dostepna` */
void strefy_przydzial(int fd);                /* every running zone's share (STREFA_PRZYDZIAL) */
void strefy_rozdziel(void);                   /* every loop; works once a second while a zone runs, sooner after a change */
double strefy_rozdziel_kiedy(void);           /* when it wants to work next, -1: no zone */
void strefa_waznosc(int nr, const struct k1_komunikat *k); /* STREFA_WAZNOSC: how much its VMM says the zone matters now */
extern int nacisk_fd;                         /* the kernel's PSI (POLLPRI): programs wait for memory (ADR 0137) */
void nacisk_start(void);
void obsluz_nacisk(void);
int sesja_od_razu(int nr); /* strefy_ust.c (0.28.5, ADR 0104): its downloads go to Pobrane without a question */
/* strefy_pliki.c (0.11.0 step 2, ADR 0052): a file from a zone into Pliki — the VMM, gui's window, skarbiec */
extern int pob_skarb; /* our channel to skarbiec for them (owner K1_WL_POBRANIA), -1 until the first */
void strefa_plik(int nr, const struct k1_komunikat *k, int fd);       /* STREFA_PLIK */
void strefa_plik_dalej(int nr, const struct k1_komunikat *k, int fd); /* STREFA_PLIK_KAWALEK, STREFA_PLIK_KONIEC */
void strefa_pliki_koniec(int nr);                                     /* the zone ended */
void strefy_pliki_okresowe(double t);                                 /* a zone that stopped sending its file */
void pobranie_decyzja(const struct k1_komunikat *k);                  /* POBRANIE_DECYZJA (gui, the test program) */
void obsluz_pobrania_skarb(void);
void pobranie_wynik_skarbca(const struct k1_komunikat *k);           /* DOK_WYNIK on either channel */
void pobranie_skarb_koniec(void);                                     /* the channel K1_WL_DO_STREF ended */
/* strefy_do.c (0.11.0 step 3, ADR 0052, D4: A): a file from Pliki to a zone, the bindings for its changed versions */
extern int do_skarb; /* our channel to skarbiec for them (owner K1_WL_DO_STREF), -1 until the first */
int kanal_do_stref(void);                                             /* opened when needed */
void strefa_do(const struct k1_komunikat *k, int fd);                 /* SKARB_DO_STREFY (the entry's memfd) */
void strefa_do_z_pendrive(int strefa, int pendrive, int tryb, const struct k1_dok_wpis *wpis); /* a file of a stick */
void strefa_do_bez_pendrive(int pendrive);                            /* the stick or its czytnik went away */
void obsluz_pen_tresc(void);
int strefa_do_czeka(int strefa);                                      /* 1: a file waits to be opened in the zone */
void strefa_do_odp(int strefa, const struct k1_komunikat *k);         /* STREFA_DO_ODP from the VMM */
void strefa_do_koniec(int strefa);                                    /* the zone ended */
void strefy_do_okresowe(void);
void obsluz_do_skarb(void);
/* A file K1 gave a zone, while the zone runs (0.28.5, ADR 0104: the consent to write it): its number in Pliki, the content
 * K1 knows (generacja), whether Kosz has the content from before the zone (one copy in a session), its type. */
struct powiazanie {
    int strefa; /* 0: free */
    uint32_t nr, id, folder, gen; /* id 0: a new file of its program, not saved yet (0.28.5, "Zapisz jako": strefy_okno.c) */
    int kopia, typ;
    char nazwa[K1_DOK_NAZWA];
};
struct powiazanie *strefa_powiazanie(int strefa, uint32_t nr); /* NULL: K1 did not give it */
void strefa_do_zapis(const struct k1_komunikat *k, int fd);           /* SKARB_ZAPIS_STREFY (the name's memfd) */
/* strefy_okno.c — K1's window of files for "Otwórz" and "Zapisz jako" of a program in a zone (0.28.5, ADR 0105) */
void strefa_okno(int strefa, const struct k1_komunikat *k, int fd);   /* STREFA_OKNO from the VMM (the name's memfd) */
void strefa_okno_odp(const struct k1_komunikat *k);                   /* OKNO_PLIKOW_ODP from gui */
uint32_t strefa_okno_wybrane(int strefa, int rodzaj);                 /* its request of this kind ends; 0: none waits */
void strefa_okno_miejsce(uint32_t nr, const struct powiazanie *p);    /* where its program saves */
void strefa_okno_koniec(int strefa);                                  /* the zone ended */
void strefy_okno_okresowe(void);
/* strefy_powiad.c — the notifications of a zone's programs (0.32.0, ADR 0128) */
void strefa_powiad(int strefa, const struct k1_komunikat *k, int fd); /* STREFA_POWIAD from the VMM (the text's memfd) */
void strefa_powiad_odp(const struct k1_komunikat *k);                 /* POWIADOMIENIE_ODP from gui */
void strefa_powiad_koniec(int strefa);                                /* the zone ended */
#define X_OBSLUZ_STREFE(n, nr, ...) void obsluz_strefe_##n(void);
K1_STREFY(X_OBSLUZ_STREFE)
#undef X_OBSLUZ_STREFE

/* siec.c — the network cards, the cable, the address siec asks for (0.9.0 step 6, ADR 0039) */
extern int siec_kanal; /* our end of siec's fd 3 */
extern int siec_rt;    /* rtnetlink: the kernel's messages about the cards */
void siec_otworz(void);
void siec_sprawdz(double t);
void siec_nowy_kanal(void);
void obsluz_siec(void);
void obsluz_rt(void);
/* One network card in the list of Ustawienia → Sieć (K1_KOM_SIEC_KARTA). */
struct siec_karta {
    uint32_t id;     /* vendor << 16 | device (PCI, or USB with K1_SIEC_KF_USB) */
    int rodzaj;      /* K1_SIEC_PRZEWODOWA, WIFI, INNA */
    int flagi;       /* K1_SIEC_KF_* */
    char slot[32];   /* its name in sysfs bus/pci/devices ("" for USB) */
    /* wired with a driver only (SIEC_SZCZEGOLY, SIEC_STEROWNIK, SIEC_ADRESY) */
    int predkosc, dupleks;                        /* Mb/s (0: no link), K1_SIEC_DUPLEKS_* */
    uint8_t mac[6];
    char sterownik[K1_SIEC_STEROWNIK_MAKS + 1];   /* "" unknown */
    uint32_t adres, router;                       /* the address set on it (0: none), host order */
    int prefiks;
};
int siec_przewodowe(struct siec_karta *t, int maks); /* the wired cards nadzorca uses */
int siec_usb_karty(struct siec_karta *t, int maks);  /* siec_usb.c: USB cards without a driver; a "driver CD" switched */
int usb_urzadzenie(const char *n); /* siec_usb.c: an entry of /bus/usb/devices that is a device */
struct k1_usb_urzadzenie;
void usb_opis(int kat, const char *urz, struct k1_usb_urzadzenie *u, char *produkt, size_t n); /* k1_usb_siec.h */
void sprzet_brak_wyslij(int nowy); /* sprzet_brak.c: the devices without a driver, to Ustawienia */
/* zgoda_usb.c — a new network or sound card from USB asks first (rodzaj: K1_URZ_KARTA_SIECI, K1_URZ_DZWIEK) */
#define ZGODA_POCZATEK_S 30.0 /* s of K1's work: a card there by then was in the computer when it started */
int zgoda_usb(int rodzaj, const char *nazwa, uint32_t id, const uint8_t znak[6]); /* 1: it may work */
void zgoda_usb_koniec_przegladu(int rodzaj);
int zgoda_usb_czeka(int rodzaj);      /* how many wait */
void zgoda_usb_odpowiedz(int rodzaj, int pozwol);
int siec_przez_kabel(void);                          /* 0.31.0: 1 when a cable works (it has an address) */
int siec_stan(double *od);                           /* K1_SIEC_*; *od: connected since (k1_teraz) or 0 */
int siec_lacze(int *wifi); /* 0.24.0 (Zasoby): Mb/s of the link K1 is connected through: 0 none, -1 unknown */
uint32_t siec_karta_sieci(int *flagi); /* 0.24.1 (Zasoby): vendor:device of K1's network card, 0 none */
int siec_dla_stref(uint32_t *nasz, int *prefiks, uint32_t *router, uint32_t *dns); /* 1: K1 has an address (0.10.0) */
/* siec_stan.c — the network for gui (the top bar) and Ustawienia → Sieć (0.9.0 step 7) */
void siec_stan_karty(void);          /* the cards changed (or a look at them): the PCI list again */
void siec_stan_wyslij(void);         /* what gui and Ustawienia have not got yet */
void siec_stan_nowy_kanal_gui(void); /* a new channel: everything again */
void siec_stan_nowy_kanal_ustawien(void);
void siec_identyfikuj(int kat, const char *nazwa, uint32_t *id, int *usb, char *slot, size_t n_slot); /* PCI/USB id */
/* wifi.c — the Wi-Fi card, its radio, the networks around (0.9.1 step 1, ADR 0041) */
int wifi_stan(void);          /* K1_WIFI_* (k1_wifi.h) */
void wifi_przejrzyj(void);    /* the Wi-Fi card and its radio now (with siec_sprawdz's look at the cards) */
void wifi_czas(double t);     /* a look for networks when due */
void wifi_od_sieci(const struct k1_komunikat *k); /* SIEC_WIFI_SIEC, _NAZWA, _LISTA from siec */
/* wifi_karty.c — which Wi-Fi card K1 uses (0.32.3) */
int wifi_karta_wybrana(int kat, char *nazwa);   /* a look at all of them: its ifindex and name, 0 none */
int wifi_karty(struct siec_karta *t, int maks); /* the Wi-Fi cards with a driver, for the list: how many */
int wifi_wyslij(void);        /* WIFI_STAN and the list to Ustawienia when changed: 0, -1 the channel is full */
void wifi_nowy_kanal_ustawien(void);
void obsluz_ustawienia(void); /* Ustawienia's requests: WIFI_WLACZ, WIFI_SZUKAJ */
/* wifi_nl.c — nl80211 (0.9.1): 0, or -errno */
extern int wifi_nl;           /* the kernel's notices of the "scan" group (main.c) */
int wifi_nl_otworz(void);
int wifi_nl_stacja(int nr);   /* 1: a Wi-Fi card that joins networks */
int wifi_nl_szukaj(int nr);
int wifi_nl_ochrona(int nr);  /* 0.31.0: 1 when the card can protect management frames */
int wifi_nl_predkosc(int nr); /* 0.24.0 (Zasoby): Mb/s of the link to the joined network, -1 unknown */
struct wifi_zdarzenia {
    int koniec_szukania; /* the look finished (or was aborted) */
    int polaczenie;      /* joining ended: 0 joined, the router's status code > 0; -1 no notice */
    int rozlaczenie;     /* the connection ended: its reason code; -1 no notice */
    int podrobione;      /* 0.31.0: frames "disconnected" without the network's key, dropped by the kernel */
};
void wifi_nl_zdarzenia(int nr, struct wifi_zdarzenia *z);
int wifi_nl_wyniki(int nr, uint8_t *buf, size_t maks, int *odpowiedzi, size_t *dl, int *pominiete);
int wifi_nl_polacz(int nr, const uint8_t bssid[6], int mhz, const uint8_t *ssid, size_t n, int tryb);
int wifi_nl_klucz(int nr, const uint8_t *bssid, int id, int szyfr, const uint8_t *klucz, size_t n, const uint8_t *rsc);
int wifi_nl_otworz_port(int nr, const uint8_t bssid[6]);
int wifi_nl_rozlacz(int nr);
void obsluz_wifi_nl(void);
/* wifi.c — what wifi_polacz.c needs of the card */
uint32_t wifi_karta_id(int *usb);       /* 0.24.1: vendor:device of the Wi-Fi card, 0 none */
int wifi_karta_nr(void);                /* the Wi-Fi card (ifindex) when its radio is on, else 0 */
int wifi_karta_mac(uint8_t mac[6]);     /* its address: 0, or -1 */
int wifi_poziom_sieci(int i);           /* bars 1..4 of network i of the list, 0 when there is no such network */
int wifi_indeks_polaczenia(void);       /* the connected network in the list (siec says), -1 */
void wifi_nazwa_polaczenia(uint8_t *t); /* 0.20.7: K1_WIFI_NAZWA_MAKS bytes: the network joined or connected to; 0s: none */
void wifi_szukaj_wkrotce(void);         /* look for networks now (the connection ended) */
void wifi_przelacz(int wlacz);          /* the radio on / off: the person's choice */
/* wifi_radio.c — rfkill (0.31.0: from wifi.c); rfkill: the name of the card's switch, "" none */
#define K1_RFKILL_MAKS 24
int wifi_radio_stan(const char *rfkill); /* K1_WIFI_PRZELACZNIK, _WYLACZONE, _WLACZONE */
void wifi_radio_znajdz(int kat, const char *nazwa, char rfkill[K1_RFKILL_MAKS]);
void wifi_radio_ustaw(const char *rfkill, int wlacz, int wszystkie);
void siec_po_snie(double s);            /* 0.29.0: K1 slept s seconds (sen.c) */
void siec_zmiana(void);                 /* siec.c: look at the cards (and their address) at the next pass */
/* wifi_polacz.c — joining a network on siec's request (0.9.1 step 2, ADR 0041 T3) */
void wifi_polacz_od_sieci(const struct k1_komunikat *k); /* SIEC_WIFI_SSID … _OTWORZ, _RADIO_USTAW */
void wifi_polacz_zdarzenia(const struct wifi_zdarzenia *z); /* the kernel's notices about the card */
void wifi_polacz_czas(double t);        /* joining that takes too long */
void wifi_polacz_koniec(int powod);     /* the card is gone or its radio is off: the connection with it */
int wifi_lacze(void);                   /* the Wi-Fi card when data flows through it (for an address), else 0 */
int wifi_laczy(void);                   /* 1 while joining (the icon: "łączę") */
void wifi_radio_zmienione(int wlacz);   /* the person switched the radio: siec remembers it */
int siec_kanal_ustawien(void);          /* KN_SIEC: a channel from Ustawienia straight to siec (its fd), or -1 */
/* siec_zegar.c — the clock from the internet (0.9.0 step 8): 0, or K1_SIEC_BLAD_* */
extern double siec_zegar_od;                       /* the clock set (or found right) at (k1_teraz), 0: not yet */
int siec_gniazdo_czasu(uint32_t serwer, int *fd);  /* a UDP socket connected to serwer:123 */
int siec_ustaw_zegar(const struct k1_komunikat *k); /* SIEC_ZEGAR, checked by k1_kom_siec.c */
void siec_zegar_https(uint64_t czas);              /* 0.31.0: the time of the HTTPS server, INST_CZAS */
/* siec_jadro.c — the kernel's network settings (rtnetlink): 0, or -errno */
int siec_wlacz_karte(int nr);                                /* switch card `nr` (ifindex) on */
int siec_wylacz_karte(int nr);                               /* 0.32.3: off — its radio is silent */
int siec_adres_karty(int nr, uint32_t a, int pre, int dodaj); /* add / take away address a (host order) of /pre */
int siec_trasa(int nr, uint32_t router);                     /* the default route through `router` on card nr */

/* skarb.c: the start is confirmed — skarbiec may move its vault to format 2 (0.8.2, ADR 0036) */

/* karta.c — the services of the graphics card (0.10.9): the film decoder and the graphics broker */
/* The render node (read-write) of the card K1's film decoder serves (K1_DROGA_DEKODER in K1_RODZINY_KART), or -1. */
int karta_render(void);
/* 0.14.8 step 5 (ADR 0079): the card of the graphics broker — N of its renderD<N> and *rodzina (K1_POSR_RODZINA_*), -1:
 * none; karta_otworz: renderD<N> read-write, or -1. */
int karta_grafiki(int *rodzina);
/* 0.31.5: the card of renderD<nr> said it cannot (its broker's answer NIE): karta_grafiki takes the next one; -1: every
 * card may be asked again (a new one came). */
void karta_odmowila(int nr);
int karta_bez_mostu(void); /* 1: a graphics card of a maker K1 knows is there, but none its broker could serve */
int karta_nr_dla_render(int nr); /* 0.15.5: N of drm/cardN of the card of renderD<nr>, -1: none */
int karta_otworz(int nr);
/* Starts `u` (argument: the zone, 0 for the question at boot; test: the test engine, test image only) with fd 3 = a new
 * channel, fd 4 = the render node `karta_fd` or /dev/null. Returns our end of the channel (the client's), or -1.
 * karta_uruchom_pliki: fd 4 .. 3 + n = karty[0..n-1] (n at most 1 + K1_POSR_GOSCIE; -1 in it: /dev/null); rodzina: the
 * card's family — a broker's sandbox lets through its ioctls alone (0: the test engine; the film decoder: no matter). */
int karta_uruchom(struct usluga *u, int strefa, int test, int karta_fd, int rodzina);
/* pamiec_mib (0.20.0, the GPU report G2): the broker's limit for the zone's card buffers, its third argument (its
 * sandbox's memory grows by as much); 0: none (the profile's K1_POSR_PAMIEC). */
int karta_uruchom_pliki(struct usluga *u, int strefa, int test, const int *karty, int n, int rodzina,
                        uint32_t pamiec_mib);
int32_t karta_pamiec_mib(const struct usluga *u);     /* its cgroup's memory, MiB; 0 when it does not run */
struct usluga *karta_usluga_strefy(int baza, int nr); /* the service of zone nr: profile baza + nr, or NULL */

/* dzwiek.c — sound (ADR 0054): the sound service's channel, its clients' channels */
extern int dzwiek_kanal;
extern int uevent_dzwiek;
void dzwiek_nowy_kanal(void); /* KANAL_DZWIEKU: a new service — the card and the clients again */
void dzwiek_nowy_gui(void);   /* a new gui: its channel again */
void dzwiek_nowe_ustawienia(void);
void dzwiek_nowa_muzyka(void); /* 0.17.5: a new Muzyka (KANAL_MUZYKI): its channel again */
void dzwiek_strefa_koniec(int nr); /* step 3: zone nr's channel ended — its next VMM gets a channel again */ /* 0.12.0 step 2: new Ustawienia (KANAL_USTAWIEN): its channel again */
int dzwiek_dla_testu(int rodzaj, int mikrofon); /* TEST_DZWIEK: the test program's channel (0.13.5: as a row), or -1 */
int dzwiek_dla_bluetooth(void); /* 0.31.5: the channel of bluetooth to the sound service (headphones), or -1 */
void dzwiek_okresowe(double t);
void obsluz_dzwiek(void); /* the service's DZWIEK_OBUDZ — the card's PCM nodes again */
/* bluetooth.c — Bluetooth (0.31.5, ADR 0127): the kernel's sockets and /dev/uhid for the service, its clients' channels */
extern int bt_kanal;
void bt_nowy_kanal(void); /* KANAL_BLUETOOTH: a new service — its sockets and clients again */
void bt_nowy_gui(void);
void bt_nowe_ustawienia(void);
int bt_dla_testu(int rodzaj); /* TEST_BLUETOOTH: the test program's channel (as itself: 0, or as a row), or -1 */
void bt_nowy_dzwiek(void);    /* a new sound service: bluetooth's channel to it again */
void bt_okresowe(void);
void obsluz_bluetooth(void);  /* the service's requests: a connection, a node of /dev/uhid, the radio */
/* dzwiek_karta.c (ADR 0098): the card for the service — when it is ready, its nodes, the codec's sleep */
void dzwiek_karta_nowa_usluga(void);
void dzwiek_karta_prosba(int po_snie);
void dzwiek_karta_odmowa(int wezel);  /* DZWIEK_ODMOWA: the service's card does not take the sound of K1 */
unsigned long long dzwiek_znak_karty(int karta); /* its controls node: another one when it came again, 0 gone */
int dzwiek_karta_koniec(pid_t pid, int status);
void dzwiek_karta_okresowe(double t, int zdarzenie);
double dzwiek_karta_kiedy(double t); /* when the loop has to look again; 0: on an event */
int dzwiek_karta_analogowa(void);    /* 1: an analog output is ready */
/* dzwiek_odmowa.c: the cards from USB that do not take the sound of K1 */
struct k1_wezel_dzwieku;
void dzwiek_odmowil(int wezel, int karta);
int dzwiek_bez_odmow(struct k1_wezel_dzwieku *w, int n, int wezel);
void dzwiek_usb_wyslij(int nowy);    /* DZWIEK_USB to Ustawienia, when it changed (`nowy`: always) */

/* filmy.c — the film decoder (0.10.9 step 2, ADR 0049): the render node of the i915 card for it alone */
extern int filmy_kanal;            /* our end of the question's channel (what the card decodes) */
void filmy_po_starcie(double t);   /* every loop: the question once, after the desktop */
void obsluz_filmy(void);
void filmy_koniec(const struct usluga *u, int status); /* a decoder ended */
void filmy_wyslij_ustawieniom(void);
void filmy_nowy_kanal_ustawien(void);
int filmy_dla_strefy(int nr, int test); /* the client's end of a new decoder of zone nr, or -1 */
void filmy_strefa_koniec(int nr);       /* the zone's VMM ended: its decoder too */
void filmy_strefa_start(int nr, int posrednik, int test); /* 0.13.2 step 3: may this start's VMM ask for a decoder */
int filmy_dla_vmm(int nr);              /* 0.13.2 step 3: the VMM asks (STREFA_POLACZ c=FILMY): its channel, or -1 */
int32_t filmy_pamiec_mib(int nr);       /* T8: its decoder's memory, MiB */
int filmy_sprawdza(void);               /* 0.25.6: the answer at boot is not there yet */
void filmy_pytaj_teraz(void);           /* 0.25.6: a session waits — the question goes now */
void filmy_karta_zmiana(void);          /* 0.25.12 (#123): retry if an i915 render node appeared later */

/* laczniki.c — the zones' connectors (0.31.0, ADR 0124) */
int lacznik_dla_vmm(int nr);  /* its VMM asks (STREFA_POLACZ c=K1_STREFA_LACZNIK): the client's end, -1 (it cannot start), -2
                               * (the one before still ends: ask again) */
void lacznik_koniec(int nr, int status);
void lacznik_strefa_koniec(int nr);
/* posrednik.c — the graphics broker (0.10.9 step 5, ADR 0049 pkt 7): the render node of the i915 card for it */
extern int posrednik_kanal;          /* our end of the question's channel (can the card serve fast graphics) */
void posrednik_po_starcie(double t); /* every loop: the question once, after the desktop */
void obsluz_posrednika(void);
void posrednik_koniec(const struct usluga *u, int status); /* a broker ended: why, in the log */
void posrednik_wyslij_ustawieniom(void);
int posrednik_stan_karty(void); /* K1_POSR_KARTA_* of the question at boot */
void posrednik_nowy_kanal_ustawien(void);
int posrednik_dla_strefy(int nr, int test); /* the client's end of a new broker of zone nr, or -1; test: 1 the test
                                             * engine for the test program, 2 for the test zone's VMM */
void posrednik_strefa_koniec(int nr);       /* the zone's VMM ended: its broker too */
uint32_t posrednik_limit_mib(void);         /* 0.20.0 (G2): a zone's card buffers, MiB (k1_posr_pamiec) */
int32_t posrednik_pamiec_mib(int nr);       /* T14: its broker's memory, MiB */
int posrednik_dziala(int nr);               /* 0.10.9 step 6: zone nr's broker runs (the mark on its frame) */
int posrednik_karta_stan(void); /* K1_POSR_KARTA_*: what the question at boot said of the card */
int posrednik_stary(int nr);       /* 0.25.6: zone nr's broker of its last start still ends (killed now) */
int posrednik_gotowy(void);        /* 0.25.6: a session may open now (the answer is there, about this card) */
void posrednik_pytaj_teraz(void);  /* 0.25.6: a session waits — the question goes now */
void posrednik_karta_zmiana(void); /* 0.25.12 (#123): retry if a supported GPU render node appeared later */
void raport_sieci(int kanal); /* zasoby_siec.c (0.24.0): ZASOBY_SIEC to Zasoby */
struct k1_komunikat siec_sprzet(void); /* zasoby_siec.c: ZASOBY_SPRZET */
void raport_sprzetu(int kanal); /* zasoby_siec.c (0.24.1): ZASOBY_SPRZET to Zasoby */
void strefa_karta_start(int nr);                            /* karta_pomiar.c (0.25.5): a new life of the zone */
void strefa_karta(int nr, const struct k1_komunikat *k);    /* STREFA_KARTA from its VMM: kept for Zasoby, to the log */
void raport_karty(int kanal); /* karta_pomiar.c (0.10.10 step 2): ZASOBY_KARTA to Zasoby; 0.24.2: also ZASOBY_KARTY, _INNA */
void karta_pomiar_odswiez(void); /* #123: a graphics card came or went */
int karta_pomiar_ile(void);
int karta_pomiar_znany_producent(void); /* 1: a card of a maker of K1_RODZINY_KART among them */
struct k1_komunikat karta_pomiar_opis(int i); /* ZASOBY_KARTY of card i */
int karta_pomiar_stan(int i); /* K1_KARTA_STAN_* of card i */
int karta_pomiar_dla_ustawien(int kanal, int od_nowa); /* ZASOBY_KARTY and ZASOBY_KARTA_STAN, what changed; -1: full */
/* karta_stan.c (ADR 0096) — which graphics card sleeps and why */
int karta_slot(int nr, char *slot, size_t n);
int karta_stan(const char *slot, int sesje, int *powod, int *control_on);
void karta_sen_zastosuj(int gpu_sen);
void karta_eco_sprawdz(void);
int karta_eco(void); /* 1: the firmware keeps the second card disconnected */

/* rozruch.c — A/B after a start (0.7.0, ADR 0022) */
extern char ab_nieudana[32];
void obsluz_ekran(void); /* 0.10.9 step 2 (S3): EKRAN_OBRAZ on ekran's control channel */
void rozruch_wydanie(void);
void rozruch_po_starcie(double t);
int rozruch_to_wydanie(const struct k1_manifest *m);
int rozruch_wydanie_jest(void);
int k1efi_otworz(const char *efi, int zapis, struct k1_efi *e, int *fd); /* a K1-EFI with grubenv (also ratunek.c) */
int k1efi_zapisz_env(int fd, const struct k1_efi *p, const struct k1_grubenv *env);
/* tpm.c (0.13.0 step 2, ADR 0057): the generation of K1 and the state of the vaults in the TPM */
void tpm_start(void);
int tpm_blokada(void); /* 1: an older K1 than the TPM knows — skarbiec gets no K1-DANE */
void tpm_potwierdzony(void);
void tpm_epoka(const struct k1_komunikat *k);
void tpm_moje_dane(void);
void tpm_test(int generacja);
void tpm_nowy_gui(void);
void tpm_nowe_ustawienia(void);
void tpm_okresowe(void);
const char *tpm_opis(void);
int tpm_2(void); /* 1: a TPM 2.0 K1 can use */
void logi_zapamietaj(const char *linia, size_t dl); /* logi.c (0.13.0 step 3): the last lines in memory */
size_t logi_ostatnie(char *buf, size_t n);
/* ratunek.c (0.13.0 step 3, ADR 0058): the rescue mode */
extern int tryb_ratunkowy;
void ratunek_sprawdz(void);
void ratunek_obraz(void);
void ratunek_prosba(int a);
void ratunek_raport_wynik(int wynik, int numer);
void ratunek_nowy_ekran(void);
void ratunek_okresowe(void);
/* inst_zadania.c: the writing program with the report and the USB stick; its result to window `okno` (OKNO_USTAWIENIA:
 * INST_WYNIK), or — okno < 0 — to the rescue mode (ratunek_raport_wynik) */
int inst_raport(int fd_raport, uint32_t dl, int okno);
int ratunek_nosnik(int i, struct k1_efi *e, const char **nazwa); /* the media K1 started from (the report) */
/* raport.c (0.13.0 step 4, ADR 0059): the report (the rescue mode: okno < 0; Ustawienia → Informacje: OKNO_USTAWIENIA)
 * — 0: the writing program writes it (0.14.8 step 1d: first it reads the map of the disks), or K1_INST_BLAD_* */
int raport_zapisz(int okno);
int raport_mapa(void);      /* 1: the map the writing program read is the report's (no list for the Instalator window) */
void raport_po_mapie(void); /* the writing program ended: the report waiting for the map goes to the stick now */
size_t raport_dopisz(char *b, size_t n, size_t p, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
size_t raport_sprzet(char *b, size_t n, size_t p); /* raport_sprzet.c (0.14.8 step 1d): the hardware, the disk map */
/* obraz_strefy.c (0.10.9 step 4, ADR 0050): a zone image for the VMM (fd, read only), from the core or from the slot of
 * this build under dm-verity; -1 when there is none that verifies */
int obraz_strefy_otworz(const char *nazwa);
int obraz_sterownikow_otworz(int *dm_minor, char *nazwa_dm, size_t nazwa_dm_n); /* 0.33.0 (ADR 0134) */
int obraz_sterownikow_na_dysku(const char *dysk); /* 1: sterowniki.img was opened from this disk */
void obrazy_stref_po_starcie(void);
void obrazy_stref_zwolnij(void); /* 0.10.10 step 1: the devices let go (od_nowa.c) */

/* plyta.c — K1's disc (the ISO, in a drive or written onto a stick) as a source like a K1 stick (0.33.6, ADR 0136) */
struct k1_pendrive;
const char *plyta_wezel(void); /* its K1-EFI, a name in DEV like a partition's; NULL: no such medium (looked for now) */
void plyta_zwolnij(void);
int plyta_to_naped(const char *wezel); /* 1: `wezel` is the K1-EFI of a disc in a drive (not of the ISO on a stick) */
int plyta_na_dysku(const char *dysk);  /* 1: the disc in use is this medium */
int pendrive_spis(struct k1_pendrive *w, int maks); /* k1_pendrive_spis without the stick with K1's ISO */

/* ladowacz.c — isolated kernel module loader (0.33.0, ADR 0134) */
extern struct usluga ladowacz_usluga;
void ladowacz_przygotuj(void);
void ladowacz_start(void);
void ladowacz_modalias(const char *alias);
void ladowacz_okresowe(void);
extern int lad_kanal;             /* ladowacz's answers (ADR 0138): */
void obsluz_ladowacz(void);
double ladowacz_kiedy(void);      /* when it looks at the devices again; <= 0: no need */
void ladowacz_odblokowano(void);
int ladowacz_koniec(pid_t pid, int status);
void ladowacz_zamknij(void);
void ladowacz_zwolnij_dysk(const char *dysk);

/* klatka_nadzorcy.c — nadzorca's own sandbox (0.29.5, ADR 0112), and what it opens before it closes */
extern int sysfs_zapis; /* the root of a writable clone of sysfs, -1: none (nothing written) */
extern int efi_katalog; /* the root of efivarfs, -1: no UEFI variables */
void klatka_nadzorcy(void);

/* efi.c — Secure Boot and the K1 key (0.7.0, ADR 0022) */
extern int sb_czeka;
struct k1_komunikat sb_komunikat(void);
void sb_przygotuj_klucz(void);
/* The UEFI variables, through efi_katalog (also efi_wpis.c): the list; a variable's data without its 4 bytes of
 * attributes — its length or -1; written with NON_VOLATILE | BOOTSERVICE_ACCESS | RUNTIME_ACCESS (at most 4 KiB) */
#define GLOBALNA "8be4df61-93ca-11d2-aa0d-00e098032b8c"
DIR *efi_lista(void);
ssize_t efi_czytaj(const char *nazwa, uint8_t *buf, size_t maks);
int efi_zapisz(const char *nazwa, const uint8_t *dane, size_t n);
/* efi_wpis.c — the UEFI boot entry "Kons K1" (0.14.8 step 1, ADR 0072) */
int efi_wpis_po_instalacji(const char *dysk, int na_poczatek); /* K1_WPIS_ZAPISANY or K1_WPIS_BRAK; first or at the end */
int efi_wpis_guid(const char *efi, uint8_t guid[16]);         /* the GUID of K1-EFI partition `efi` (sysfs): 0 or -1 */
int efi_wpis_usun(const char *dysk, const uint8_t guid[16]); /* 0.14.8 step 2: K1 away — its entries away; how many */
/* The disk of the partition this start came from (BootCurrent → its HD node): 0; 1 that partition is not here (yet); -1
 * the firmware does not say. */
int efi_dysk_startu(char dysk[32]);
/* The next start is that of the K1 whose K1-EFI is `efi` (BootNext: once; `pierwszy`: its entry also goes first): 0 or -1 */
int efi_wpis_nastepny(const char *efi, int pierwszy);
int efi_start_usb(void); /* 1: BootCurrent's entry is a USB one (also without an HD node: a stick from the boot menu) */
void efi_wpis_przy_starcie(void);

/* jasnosc.c (0.23.0, ADR 0092): the screen's backlight — its file for writing goes to ekran when ekran starts */
void jasnosc_dla_ekranu(void);
void jasnosc_sprawdz_pozno(void); /* 0.25.12 (#123): retry after simpledrm handoff */

/* energia.c (0.25.10, #45; ADR 0096): what sleeps while idle, the power plan */
int energia_zapisz_sys(const char *sciezka, const char *tekst); /* the path from the root of sysfs */
int energia_czytaj_sys(const char *sciezka, char *b, size_t n);
void energia_start(void);
void energia_zasilanie(int obecna, int zasilacz);
int energia_bateria(void); /* 1: this computer has a battery */
void energia_wczytano(int nowy_plan, int nowy_gpu);
void energia_ustaw_prosba(int co, int wartosc);
void energia_nowe_karty(void);
void energia_dla_ekranu(int od_nowa); /* KLATKI_STREF to ekran */

/* jezyk.c — the language and the theme outside the vault (0.28.0, ADR 0100) */
int jezyk_systemu(void);                             /* K1_JEZYK_* in force: the zones start in it */
void jezyk_z_env(const struct k1_grubenv *e);        /* ratunek.c: the medium K1 started from */
void jezyk_dla_ekranu(void);                         /* uslugi.c: ekran started */
void znaki_dla_ekranu(void);                         /* …and the spare characters for every program with a window (ADR 0123) */
void jezyk_od_ekranu(const struct k1_komunikat *k);  /* rozruch.c: JEZYK from ekran */
int nosniki_zapisz_env(void (*zmien)(struct k1_grubenv *e)); /* ratunek.c: grubenv of the media K1 started from; 1: written */
void energia_nowy_kanal_ustawien(void);
void energia_wyslij_ustawieniom(double t);
int energia_gpu_sen(void);
const char *energia_opis(void);
/* energia_plan.c — one row of the plan on this computer; `sys`: where sysfs is */
enum { K1_TURBO_BRAK, K1_TURBO_WL, K1_TURBO_WYL, K1_TURBO_OGRANICZONE /* on, but only to K1_ENERGIA_GORA_KHZ */ };
struct energia_wynik {
    int watki, turbo;   /* the processors set, K1_TURBO_* */
    const char *profil; /* the laptop's profile, "" none */
};
struct k1_plan_nastawy;
void energia_plan_ustaw(const char *sys, const struct k1_plan_nastawy *n, struct energia_wynik *w);
/* raport_energia.c — the report's part "Energia" and its samples of the power draw */
void energia_probka(double t, const struct k1_bateria *b);
size_t raport_energia(char *b, size_t n, size_t p);
/* energia_ust.c — the plan kept in skarbiec (K1_OB_ENERGIA) */
void energia_ust_okresowe(void);
void energia_ust_zapisz(int plan, int gpu_sen);
/* energia_usb.c — USB devices without a driver may sleep */
void energia_usb_okresowe(double t);
void energia_usb_nowe(void);

/* karta_ratunek.c (#123, ADR 0098): a network or a sound card that does not answer */
void karta_ratunek_okresowe(double t);
void karta_ratunek_prosba(void);
int karta_ratunek_koniec(pid_t pid);
int karta_ratunek_flagi(const char *slot);
int karta_ratunek_dzwieku(void);          /* 1: a sound card may still come */
void karta_ratunek_dzwiek_zniknal(void);  /* the service's card is gone: look at it again */

/* dziecko.c: work that may stand in the kernel — `praca` in a child process, with one descriptor (its fd 3; -1 none) */
#define DZIECKO_BLAD 1 /* its exit code when it could not even begin */
pid_t dziecko(void (*praca)(const void *co, int fd), const void *co, int fd);

/* zasoby.c */
extern int zasoby_kanal;
/* A number in a cgroup file: the value of `klucz` ("oom", "usage_usec") in a key-value file, or the file's single number
 * (klucz NULL); -1 if missing. */
long long cgroup_liczba(const char *sciezka, const char *klucz);
long long grupa_uzyta(const char *nazwa); /* a cage's memory without the files the kernel can drop, B */
extern int bateria_kanal;
extern int ustaw_kanal;
extern int plik_kanal[K1_APL_MAKS + 1]; /* uslugi.c: an application's fd 5 — a file to open (Pliki: a place; 0.8.0) */
extern struct k1_bat_historia bat_hist;
void odczytaj_baterie(double t);
void wyslij_baterie(void);
const struct k1_bateria *bateria_odczyt(void); /* the last reading, NULL: none yet */
struct k1_komunikat komunikat_baterii(const struct k1_bateria *b);
extern int bateria_okienko;         /* gui's battery popover is open (0.11.8 step 3) */
void bateria_okienko_prosba(int a); /* K1_KOM_BATERIA_OKIENKO from gui: a = K1_BOK_* */
void ustawienia_miejsce_prosba(int a); /* 0.12.3 step 2: K1_KOM_POKAZ_USTAWIENIA from gui: a = K1_UST_MIEJSCE_* */
int blokada_mozliwa(void);
int zacheta_hasla(void); /* 0.13.0 step 5 (D7): a lasting vault without a password — gui encourages one */
void bateria_nowy_kanal(void);
/* powitanie.c (0.28.0, ADR 0101): the welcome screen of a start from a stick or a disc */
void powitanie_nowy_gui(void);          /* the first message on gui's fd 5 */
/* komputer.c (0.29.0, ADR 0111): "Twój komputer" of the welcome screen */
void komputer_prosba(int a);            /* KOMPUTER from gui: 1 it shows, 0 no more */
void komputer_okresowe(double t);
int powitanie_na_k1(const char *usb);   /* K1 on the computer too: this is the first start of the stick with K1-DANE `usb` */
void powitanie_dysk(void);              /* gui: "Użyj K1 z tego komputera" — the session closes, the disk's vault opens;
                                         * from the disc: a restart, from the disk this time */
void powitanie_instalator(int w_powitaniu); /* before the Instalator starts: in the welcome screen's place or not */
void ustawienia_nowy_kanal(void);
void wyslij_ustawieniom(void);
void bateria_archiwum(double t);
void bateria_archiwum_zapisz(void);
void bateria_archiwum_koniec(void);
void raport_zasobow(void);
long long pamiec_uzyta(const struct sysinfo *si); /* bytes used: all but free and the page cache K1 can drop */
void zasoby_nowy_kanal(void);                     /* Zasoby started: the sessions' names again */

/* test.c */
extern int test_kanal;
extern pid_t test_pid;
void odpowiedz_testowi(int wynik, int fd);
void obsluz_test(void);
void test_przygotuj(void); /* before klatka_nadzorcy: its process, waiting */
void test_uruchom(void);   /* the services started: its program */

#endif
