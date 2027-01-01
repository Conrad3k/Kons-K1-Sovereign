/* K1 gosc — the program of the test zone (0.10.0 step 1, ADR 0042): /init of the zone image, run by the zone kernel
 * INSIDE the micro machine (not in K1). Our code, static with musl and the flags of SPEC §11, but no K1 sandbox: the
 * whole machine is its sandbox. It draws a pattern on the guest's display (virtio-gpu, a "dumb" buffer), counts keys
 * and clicks from the guest's input devices and draws them, says "gotowa" to the VMM on the vsock control channel and
 * ends when the VMM says "zamknij". Its lines on the console (hvc0) go to K1's log in the test zone only — counts,
 * never key codes (invariant 8). With k1.tryb=N on its command line it is a HOSTILE guest instead (zlosliwy.c): it
 * drives a device of the VMM itself and breaks its queue — the VMM must end this machine, K1 must live on. */
#ifndef K1_GOSC_H
#define K1_GOSC_H

#include <stdint.h>
#include <sys/types.h>

#define GOSC_TAG "K1-GOSC"

void loguj(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* obraz.c — the display */
int obraz_start(void);                  /* 0, or -1 (logged) */
void obraz_rysuj(unsigned klawisze, unsigned klikniecia, int32_t x, int32_t y); /* pointer x, y in 0..32767 */
int obraz_zmiany_fd(void);              /* 0.10.5 step 4: readable when K1 gave the display a new size (-1: none) */
int obraz_zmiana(void);                 /* 1: a new size (draw again) */
int obraz_rozmiar(uint32_t *w, uint32_t *h); /* 0.10.11 step 2: the display's size; -1: no display */

/* dzwiek.c (0.12.0 step 3): TRYB_DZWIEK — a tone through virtio-snd, then the end */
#define TON_S 40 /* TRYB_DZWIEK */
void dzwiek_ton(int sekundy);
void zlosliwy_dzwiek(void); /* zlosliwy.c: TRYB_DZWIEK_ZLY — a format K1 refuses, then a request with no room for its answer */

/* warstwa.c (0.14.0 step 1, ADR 0066): the application's layer over the base image, as the new root — 0 (also: no layer),
 * -1 (logged: the machine ends — the application would not be there) */
int warstwa_naloz(void);
int dysk_o_id(const char *id, char *urz, size_t n); /* the virtio disk with that id ("/dev/vdX" into urz): 1, 0 none */

/* sesja.c, sesja_petla.c — a session with a window (0.14.0 step 3: split from przegladarka.c): the program of the session
 * (the browser, an application from the Sklep) runs as SESJA_UZYTKOWNIK with its home SESJA_DOM */
#define SESJA_UZYTKOWNIK 1000
#define SESJA_DOM "/home/k1"
struct sesja {
    int ster, dysk, grafika; /* ster: the control channel (-1: none); dysk: the home on the session's disk */
    int okno[2];             /* the compositor's lines */
    pid_t komp, agent;       /* the compositor; the agent (files to and from K1): it ends last (sesja_koniec) */
    int pasek;               /* 0.15.0: the application's own top bar the compositor hides, px (0: none) */
    int proba;               /* 0.20.17 (#19): a try with fast graphics — the program that ends (or shows nothing for
                              * SESJA_PROBA_MS) before its first window ends only this try: bez_okna 1, the VMM hears
                              * nothing of its end */
    int bez_okna, okno_bylo; /* okno_bylo: the session has had a window — no more tries */
    int wznowienia;          /* 0.30.2 (#168): how many times the program may still start itself again (od_nowa.c) — one
                              * that installs itself in the home; 0: its end is the session's end */
    int pliki;               /* 0.28.5: the FIFO of K1's files for the program (aplikacja_pliki.c); -1: none */
    int dokumenty;           /* 0.28.5: a program of documents — asked before its window closes ("pyta", "popros"), and may
                              * be started again: ponownie — the exit code it asked for that with, od_nowa 1 from then on */
    int ponownie, od_nowa;
    int linki;               /* 0.32.7: the FIFO of the application's links (linki.c); -1: none */
};
#define SESJA_PROBA_MS 90000
/* LibreOffice's exit codes for "start me again" (its oosplash does it, desktop/unx/source/start.c): after its first start
 * and a setting that needs it, and after its own crash handler saved the documents (the new process offers them back) */
#define KOD_OD_NOWA 81
#define KOD_OD_NOWA_AWARIA 79
#define KOD_OD_NOWA_SAM 256 /* no exit code: it started itself, K1 starts it with its own arguments */
#define WZNOWIENIA_MAKS 4
#ifndef SESJA_OTWORZ /* the host test has its own */
#define SESJA_OTWORZ "/run/k1/otworz"   /* 0.11.0 step 3: the compositor's FIFO (kompozytor/otworz.c) */
#endif
#define SESJA_OTWORZ_PROGRAM "/run/k1/otworz-program" /* gosc's own (aplikacja_pliki.c) */
/* 0.28.5 (ADR 0105): K1's module of GTK in every program of a session — "Otwórz" and "Zapisz jako" show K1's window */
#define SESJA_MODUL_GTK "GTK_MODULES=/usr/lib/k1/libk1-pliki.so"
int sesja_kompozytor_jest(void);        /* 1: the image has the compositor */
void sesja_przygotuj(struct sesja *s, int ster, int wykonywalny); /* "etap start", tmpfs, the home (wykonywalny: without
                                          * noexec — an application from the Sklep), the loopback, the sound nodes */
void sesja_kompozytor(struct sesja *s); /* the relay, the agent, the compositor (waits for its socket) */
int widocznosc_od_k1(const char *b); /* 0.20.10: "widoczne 0/1" from the VMM in b — 0/1 (logged), -1 none */
pid_t sesja_uruchom(const char *program, char *const argv[], char *const env[], uid_t uid, int fd3); /* fd3 -1: none */
pid_t sesja_uruchom_z(const char *program, char *const argv[], char *const env[], uid_t uid, const int fd[2]); /* on 3, 4 */
void sesja_dzwiek_dla_uzytkownika(void); /* the card's nodes (/dev/snd) for user 1000 — again when they came late */
int sesja_katalog(const char *sciezka); /* a folder of the user (0700): 0, -1 (logged) */
int sesja_linia(char *b, size_t n);     /* the kernel's command line into b (n bytes); 0, or -1 */
int sesja_z_linii(const char *opcja);   /* 1: `opcja` (" k1.grafika=1") is on the kernel's command line */
/* 0.21.0 step 7 (ADR 0089 pkt 9): K1's scale for the session's program, from " k1.skala=N" (the VMM: ekran's scale at the
 * zone's start) — one of K1_SKALE (75, 100, 125, 150); none or anything else: 100 */
int sesja_skala(void);
/* jezyk.c (0.28.0, ADR 0103): K1's language in the session, " k1.jezyk=pl|en" from the VMM at the zone's start;
 * 0.32.12: K1's time zone, " k1.czas=<klucz>" (IANA for Chromium/Firefox ICU, POSIX for glibc apps) */
enum sesja_folder { SESJA_POBRANE, /* the downloads the agent watches (the browser's: przegladarka.c) — "Pobrane", "Downloads" */
                    SESJA_Z_K1,    /* 0.11.0 step 3: files from Pliki ("Wyślij do…", "Otwórz w…") — "Z K1", "From K1" */
                    SESJA_FOLDEROW };
int sesja_angielski(void);              /* 1: English */
const char *sesja_tz_z_linii(const char *linia, int iana); /* "TZ=..." for cmdline `linia` (pure, host test) */
const char *sesja_tz(int iana);         /* cached "TZ=..." from the kernel cmdline (1: IANA, 0: POSIX) */
char *sesja_folder(enum sesja_folder f); /* its whole path, in the session's language */
void sesja_foldery(void);               /* both folders there; those of the other language renamed */
int jezyk_przenies(const char *dom, enum sesja_folder f, int angielski); /* the renaming (1) — also for the host test */
/* motyw.c (0.28.0, ADR 0103): K1's theme for GTK and Firefox, " k1.motyw=jasny|ciemny", then "motyw …" from the VMM */
void motyw_start(void);
int motyw_od_k1(const char *b);         /* the last "motyw jasny|ciemny" in b written: 0/1; -1: none */
int sesja_karta_dla_uzytkownika(void);  /* 0.15.5: /dev/dri/renderD* for SESJA_UZYTKOWNIK; how many nodes */
void sesja_petla(struct sesja *s, pid_t glowny, int zamknij_okna_ms); /* until the program ends or the VMM closes */
void sesja_koniec(struct sesja *s);     /* every process killed, the session's disk unmounted */
void katalog_tmpfs(const char *gdzie, const char *opcje, uid_t wlasciciel); /* a tmpfs mounted there */
void petla_zwrotna(void);               /* the loopback up (the relay listens on 127.0.0.1) */
/* id_maszyny.c (0.32.10): /run/machine-id (/etc/machine-id) — kept on the session's disk when it remembers, new when it
 * forgets; id_maszyny_ustaw (also for the host test): 1 read from disk, 0 new, -1 failed */
void sesja_id_maszyny(int dysk);
int id_maszyny_ustaw(const char *dysk_plik, const char *cel);
/* rozmowy.c (0.14.0 step 4, ADR 0071): the card k1udp of a zone with voice calls (" k1.rozmowy=1"): its TUN
 * descriptor for the relay, -1 without (logged when it fails) */
int rozmowy_jest(void);                 /* 1: such a zone */
int rozmowy_karta(void);
/* karta.c — a TUN card with the zone's address: its descriptor, -1 (logged) */
int karta_zaloz(const char *nazwa, int z_trasa); /* z_trasa: the zone's default route goes through it */
void karta_bez_drogi(void);             /* 0.32.7: k1siec, for Chromium: a card, so it does not think it is offline */

/* przegladarka.c — the browser zone (0.10.0 step 2): the image has the compositor and the browser */
int przegladarka_jest(void);
void przegladarka(int ster);            /* returns when the machine should end */
#define PRZEGLADARKA_ENV 20
void przegladarka_srodowisko(int grafika, int filmy, const char *tz, char *env[PRZEGLADARKA_ENV]); /* przegladarka_env.c */

/* aplikacja.c — the program that starts an application from the Sklep (0.14.0 step 3, ADR 0070): k1.aplikacja=<obraz>
 * from the VMM names its row of K1_APL_STREFY; the application's package from its maker's site (rozpakuj.h), then the
 * application in a session */
int aplikacja_jest(void);               /* 1: this machine is such an application */
void aplikacja(int ster, int test);     /* returns when the machine should end; test: the test server of test-sklep */

/* pobieranie.c — the download zone (0.10.5 step 2, ADR 0046): one file over HTTPS (curl) to K1 */
int pobieranie_cel(char *cel, size_t n); /* 1: k1.pobierz=<what> on the command line (copied into cel) */
void pobieranie(const char *cel, int test); /* returns when the download ended (either way) */

/* pamiec.c — the zone's memory (0.10.0 step 3): compressed swap, who goes first when memory runs out */
void pamiec_zram(void);                 /* logged either way */
unsigned long pamiec_zabite(void);      /* the guest kernel's count of OOM kills */
void pamiec_liczniki(int ster);         /* "liczniki …" to the VMM (0.10.1 step 1): memory, zram, OOM kills */
void pamiec_nacisk(int ster);           /* "nacisk <ms>" to the VMM while the programs wait for memory (ADR 0137) */
void pamiec_chron(pid_t glowny);        /* the browser's main process goes last */
void pamiec_kolejnosc(uid_t uid, pid_t glowny); /* every other process of uid goes first */
void pamiec_pierwszy(pid_t p); /* the browser of the links (linki.c) and what it starts: before all of them */

/* dysk.c — the disk of a zone that remembers (0.10.0 step 5): the virtio disk "k1-strefa-dane" (0.14.0 step 1: by its
 * id, not as /dev/vdb — a layer is another disk), ext4 */
int dysk_montuj(const char *gdzie, int wykonywalny); /* 0: mounted (wykonywalny: without noexec); -1: none (a zone that
                                        * forgets) or it failed (logged) */
void dysk_odmontuj(const char *gdzie);  /* synced and unmounted */
int dysk_licznik(const char *gdzie);    /* the test zone: the counter of starts on the disk, +1; logged */
#define DYSK_ZWALNIAJ_S 90             /* the first time the free space goes back to K1 after the start */
#define DYSK_PILNUJ_S 30               /* how often the free space is looked at */
/* a session, in a process of its own: a disk with less than `zapas` MiB free grows, the space of deleted files goes back
 * to K1-DANE (FITRIM) */
void dysk_pilnuj(const char *gdzie, unsigned zapas);
/* dysk_rosnie.c (0.32.4, ADR 0131): MiB that stay free — a program that installs itself in its home puts the whole next
 * version beside the old one (Discord: over 500 MiB); any other keeps only its data there */
#define DYSK_ZAPAS_PROGRAMU 1024u
#define DYSK_ZAPAS 256u
int dysk_wolne(const char *gdzie, uint64_t *caly, uint64_t *wolne); /* MiB; 0, or -1 */
int dysk_powieksz(const char *gdzie, unsigned zapas); /* 1: it grew, 0: no need or no more room for it, -1: failed (logged) */
/* pure: the GiB to grow to, so that `zapas` MiB are free, or as far as the device goes; 0: stay (all sizes in MiB) */
unsigned dysk_docelowy(uint64_t urzadzenie, uint64_t jest, uint64_t wolne, unsigned zapas);
void dysk_proba_rosniecia(const char *gdzie); /* TRYB_DYSK_ROSNIE: a full disk grows; the next run reads what is there */
void dysk_proba_zwalniania(const char *gdzie); /* the test zone: a big file written, deleted, its space given back */
void dysk_zamkniecie(const char *gdzie); /* the test zone, when it closes: "zamkniecie" on the disk, synced; logged */

/* zlosliwy.c — hostile modes (k1.tryb=1..4, 6..8, the test image only); TRYB_DYSK (5): an honest guest that counts its
 * start on the disk and ends by itself (test-strefa: the zone remembers; after "Wyczyść dane sesji" it starts from 1);
 * 0.10.1 step 2: 6..8 hostile to the balloon (a page outside memory, a block not of whole pages, a list too long),
 * TRYB_PAMIEC (9): an honest guest that takes memory and gives it back (pamiec.c) */
enum { TRYB_ZWYKLY = 0, TRYB_ZLY_ADRES = 1, TRYB_PETLA = 2, TRYB_DLUGOSC = 3, TRYB_ZAPIS_RO = 4, TRYB_MAKS = 4,
       TRYB_DYSK = 5, TRYB_BALON_STRONA = 6, TRYB_BALON_BLOK = 7, TRYB_BALON_LISTA = 8, TRYB_PAMIEC = 9,
       TRYB_ROZDZIELACZ = 10 /* 0.10.1 step 3: as TRYB_ZWYKLY; nadzorca's rozdzielacz decides its balloon */,
       TRYB_OKNO = 11 /* 0.10.2 step 1: as TRYB_ZWYKLY, but "etap start" first and "etap okno" OKNO_PO_S later (the
                       * start screen stays between); closing takes ZAMYKANIE_S, as a browser that saves its session */,
       TRYB_AKTUALIZACJA = 12 /* 0.10.5 step 2: the download zone in the test of updates (pobieranie.c) */,
       TRYB_MOST = 13 /* 0.10.5 step 5: the test of Raptor Bridge (most.c, most_fazy.c), then the end */,
       TRYB_VSOCK_KREDYT = 14, TRYB_VSOCK_ADRES = 15 /* 0.10.5 step 5: hostile to vsock (zlosliwy_vsock.c) */,
       TRYB_GRAFIKA = 16, TRYB_GRAFIKA_ZLA = 17 /* 0.10.9 step 6: fast graphics, honest / hostile (grafika.c) */,
       TRYB_POBRANIE = 18, TRYB_POBRANIE_ZLE = 19 /* 0.11.0 step 2: files into Pliki, honest / hostile (pobrane.c) */,
       TRYB_ODBIOR = 20 /* 0.11.0 step 3: files from K1 and their changed versions back (odbior.c) */,
       TRYB_DZWIEK = 21, TRYB_DZWIEK_ZLY = 22 /* 0.12.0 step 3: a tone (dzwiek.c) / hostile to the sound card (zlosliwy.c) */,
       TRYB_FILMY = 23, TRYB_FILMY_ZLE = 24 /* 0.13.2 step 3: the film context, honest / hostile (filmy.c) */,
       TRYB_MIKROFON = 25, TRYB_MIKROFON_BEZ = 26 /* 0.13.5 step 2: the microphone / NEGATIVE: none (mikrofon.c) */,
       TRYB_SKLEP = 27 /* 0.14.0 step 1b: the test application from the Sklep (sklep.c) */,
       TRYB_APLIKACJA = 28 /* 0.14.0 step 3: an application's starting program with the test server (aplikacja.c) */,
       TRYB_POWIAD = 29 /* 0.32.0: notifications, honest then hostile (powiad_proba.c) */,
       TRYB_DYSK_ROSNIE = 30 /* 0.32.4: as TRYB_DYSK, its full disk grows (dysk_rosnie.c) */ };
#define OKNO_PO_S 8
#define ZAMYKANIE_S 6
int zlosliwy(int tryb);                 /* returns only when the VMM did not stop the machine */
void zlosliwy_vsock(int tryb);          /* TRYB_VSOCK_*: the same, for vsock (0.10.5 step 5) */
void grafika(int zla);                  /* TRYB_GRAFIKA*: the bridge of fast graphics (grafika.c), then the end */
int grafika_zacznij(void);              /* grafika.c: a DRM context with its shared memory, as Mesa: 0, or -1 (logged) */
uint32_t grafika_bufor(uint32_t blob, uint64_t dl, uint32_t *res); /* a buffer of the card: its handle, *res; 0: none */
void *grafika_mapuj(uint32_t uchwyt, uint64_t dl);                 /* mapped into our memory, NULL: not */
void filmy(int zle);                    /* TRYB_FILMY*: the film context (filmy.c, 0.13.2 step 3), then the end */
void mikrofon(int bez);                 /* TRYB_MIKROFON*: record / no input (mikrofon.c, 0.13.5 step 2) */
void sklep_proba(void);                 /* TRYB_SKLEP: the test application's layer, network, sound (sklep.c, 0.14.0) */
void pobrane(int zle);                  /* TRYB_POBRANIE*: the files port (pobrane.c), then the end */
uint8_t pobrane_wzor(uint64_t i);       /* byte i of the honest file's pattern */
void powiad_proba(void);                /* TRYB_POWIAD (powiad_proba.c), then the end */
void odbior(void);                      /* TRYB_ODBIOR (odbior.c), then the end */
void pamiec_proba(void);                /* TRYB_PAMIEC: takes and frees memory (pamiec.c), then ends */
void pamiec_podreczna(void);            /* TRYB_ROZDZIELACZ: the disk read into the page cache (0.10.1 step 3) */

#endif
