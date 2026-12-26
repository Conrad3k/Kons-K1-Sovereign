/* K1 nadzorca — sleep (0.29.0, ADR 0109). Part of nadzorca (see main.c).
 *
 * "Uśpij" (the Start menu, Ctrl+Alt+Del, the password screen), the sleep key, the power button or the closed lid
 * (przyciski.c) — each comes here as sen_prosba. Then, step by step:
 *   1. a vault with a password: the session is locked (haslo_ekran.c) — whoever opens the lid sees the password screen;
 *   2. ekran makes the picture dark, switches the display off and says so (at most GASNIE_S); with a password, skarbiec
 *      then finishes the writes and wipes the key of the data (0.31.0, klucz_sen.c; at most KLUCZ_S);
 *   3. "mem" into /sys/power/state, through the writable clone of sysfs that energia.c makes for one operation: the
 *      kernel takes the deepest sleep the firmware offers (S3, or S0ix through s2idle), and the write returns when the
 *      computer is awake again — nadzorca, like everything else, slept too;
 *   4. awake: an alarm of the hardware clock woke us to look at the battery, or something did with the lid closed — the
 *      display stays off and K1 sleeps on, or powers off before the battery is empty (sen_zasady.c); otherwise the
 *      picture comes back, the zones set their clocks, the network looks at its cards again.
 * A display switched on under a closed lid may stay dark when the lid opens, and a card may lose its first frame: ekran
 * tells when a frame is on the screen, the lid that opens and the first press of the power button after a wake-up switch
 * the display on from the beginning (0.29.8).
 * How long it slept, what it took from the battery and how much of it was the deepest state (the kernel counts it for
 * S0ix) go to the log, to the report and to Ustawienia → Bateria: a computer that sleeps badly shows it. */
#include "nadzorca.h"

#include <linux/rtc.h>
#include <sys/ioctl.h>

#include "k1_energia.h"
#include "sen_zasady.h"

#define GASNIE_S 4.0        /* ekran's answer: later than this K1 sleeps without it */
#define ZAPISZA_S 1.0       /* from the lock to the wiped key: the applications save what was typed (Notatki: 0.8 s) */
#define KLUCZ_S 6.0         /* skarbiec's answer about the key: later than this K1 sleeps without it, and says so */
#define PROBY 2             /* the kernel refused to sleep: again, this many times */
#define PONOWNIE_S 2.0      /* …after this long */
#define KROTKI_SEN_S 60.0   /* shorter: something woke it at once */
#define PO_POBUDCE_S 1.5    /* the button that woke it up is not a new wish to sleep */
#define NIE_WIDAC_S 10.0    /* this soon after a wake-up the power button says "I see nothing", not "sleep" */
#define NIKT_S 30.0         /* woken by the button, the lid still "closed": nobody touches anything this long → sleep */
#define ZAPIS_S 10.0        /* the lid was closed during a write to the disk: asks again after this */
#define OBRAZ_S 20.0        /* no picture this long after it was asked for: said in the log */

enum { NIE, GASNIE, KLUCZ, CZEKA };

static int stan;
static double kiedy;        /* GASNIE, KLUCZ: the latest time to sleep; CZEKA: the next try */
static double prosba;       /* "Uśpij" (k1_teraz) */
static double obudzony;     /* the last wake-up (k1_teraz) */
static int bylo_nie_widac;  /* since it: the button has asked for the picture already */
static double pokrywa_kiedy; /* the closed lid asks for sleep (again) then; 0: it does not */
static int pokrywa_byla;    /* the lid was closed when the display was switched on, or since */
static double obraz_od;     /* the picture was asked for then, no answer yet; 0: it is there */
static char kto[96];        /* what woke the computer up (sen_zrodla.c) */
static struct {             /* this sleep, from "Uśpij" to the desktop (the looks at the battery in between are part of it) */
    double spal, gleboko;   /* s asleep; of them in the deepest state (-1: the computer does not say) */
    int na_baterii;         /* the whole time without the charger */
    long long energia, pelna; /* mWh at its start, -1 */
    int procent;
    int proby, krotkie;     /* refused; short ones in a row */
    int pokrywa;            /* the closed lid asked for it */
} ten;
static struct k1_komunikat ostatni; /* SEN_STAN as gui and Ustawienia should have it */
static int numer = 1;       /* +1 with every change of it */
static int gui_ma, ust_ma;  /* the number they have */

static double zegar(clockid_t z)
{
    struct timespec t;
    clock_gettime(z, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

/* The driver of the card ekran draws with: the firmware's picture (simpledrm) would not come back after sleep. */
static int karta_umie(void)
{
    char p[96], cel[256], *n;
    ssize_t r;
    if (karta_ekranu_nr < 0)
        return 0;
    snprintf(p, sizeof p, SYS "/class/drm/card%d/device/driver", karta_ekranu_nr);
    r = readlink(p, cel, sizeof cel - 1);
    if (r <= 0)
        return 0;
    cel[r] = '\0';
    n = strrchr(cel, '/');
    return n != NULL && strcmp(n + 1, "simple-framebuffer") != 0;
}

static int umie(void)
{
    char b[64];
    return !tryb_ratunkowy && energia_czytaj_sys(SYS "/power/state", b, sizeof b) == 0 && k1_energia_na_liscie(b, "mem") &&
           karta_umie();
}

/* S0ix (s2idle) or S3 (deep): what the kernel chose for this firmware. */
static int plytki(void)
{
    char b[64];
    return energia_czytaj_sys(SYS "/power/mem_sleep", b, sizeof b) == 0 && strstr(b, "[s2idle]") != NULL;
}

/* Another screen than the laptop's own is connected: the lid may be closed and somebody works. (A virtual machine has only
 * its virtual one; the test gives it a lid.) */
static int inny_monitor(void)
{
    DIR *d = opendir(SYS "/class/drm");
    struct dirent *de;
    int jest = 0;
    while (d != NULL && !jest && (de = readdir(d)) != NULL) {
        char p[320], b[32];
        if (strncmp(de->d_name, "card", 4) != 0 || strchr(de->d_name, '-') == NULL || strstr(de->d_name, "-eDP-") != NULL ||
            strstr(de->d_name, "-LVDS-") != NULL || strstr(de->d_name, "-DSI-") != NULL || strstr(de->d_name, "-Virtual-") != NULL)
            continue;
        snprintf(p, sizeof p, SYS "/class/drm/%s/status", de->d_name);
        jest = energia_czytaj_sys(p, b, sizeof b) == 0 && strncmp(b, "connected", 9) == 0;
    }
    if (d != NULL)
        closedir(d);
    return jest;
}

static int pokrywa_zamknieta(void)
{
    return przyciski_pokrywa() == 1 && !inny_monitor();
}

/* The alarm of the hardware clock in `s` seconds (0: none). */
static int budzik(int s)
{
    struct rtc_wkalrm a;
    struct tm t;
    time_t cel;
    int r = -1, fd = open(DEV "/rtc0", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    memset(&a, 0, sizeof a);
    memset(&t, 0, sizeof t);
    if (ioctl(fd, (int)RTC_RD_TIME, &a.time) == 0) {
        t.tm_sec = a.time.tm_sec, t.tm_min = a.time.tm_min, t.tm_hour = a.time.tm_hour;
        t.tm_mday = a.time.tm_mday, t.tm_mon = a.time.tm_mon, t.tm_year = a.time.tm_year;
        cel = timegm(&t) + (s > 0 ? s : 0);
        if (gmtime_r(&cel, &t) != NULL) {
            a.time.tm_sec = t.tm_sec, a.time.tm_min = t.tm_min, a.time.tm_hour = t.tm_hour;
            a.time.tm_mday = t.tm_mday, a.time.tm_mon = t.tm_mon, a.time.tm_year = t.tm_year;
            a.enabled = s > 0;
            r = ioctl(fd, (int)RTC_WKALM_SET, &a);
        }
    }
    close(fd);
    return r;
}

static void bateria(struct k1_bateria *b, struct sen_bateria *z)
{
    k1_bateria_odczytaj(SYS "/class/power_supply", b);
    *z = (struct sen_bateria){ b->obecna, b->procent, b->zasilacz };
}

/* Tenths of a percent the battery lost since the start of this sleep; -1: unknown, or it was charged. */
static int ubytek(const struct k1_bateria *b)
{
    long long u;
    if (!b->obecna || !ten.na_baterii)
        return -1;
    u = ten.energia >= 0 && ten.pelna > 0 && b->energia_mwh >= 0 ? (ten.energia - b->energia_mwh) * 1000 / ten.pelna
        : ten.procent >= 0 && b->procent >= 0                    ? (ten.procent - b->procent) * 10
                                                                 : -1;
    return u < 0 ? -1 : u > 1000 ? 1000 : (int)u;
}

/* The seconds of the last sleep in the deepest state, as the kernel counted them; -1: it does not (S3 is always that). */
static double gleboko(double spal)
{
    char b[32];
    if (!plytki())
        return spal;
    if (energia_czytaj_sys(SYS "/power/suspend_stats/last_hw_sleep", b, sizeof b) != 0)
        return -1;
    return strtod(b, NULL) / 1e6;
}

static void ustal_stan(int wynik, int sekund, int promile, int udzial)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SEN_STAN, 0, umie(), wynik, sekund, promile, udzial);
    if (memcmp(&k, &ostatni, sizeof k) == 0)
        return;
    ostatni = k;
    numer++;
}

int sen_stan_komunikat(struct k1_komunikat *k)
{
    if (ostatni.typ == 0)
        ustal_stan(K1_SEN_NIE_BYLO, 0, 0, 0);
    *k = ostatni;
    return numer;
}

void sen_nowy_gui(void)
{
    gui_ma = 0;
}

void sen_nowe_ustawienia(void)
{
    ust_ma = 0;
}

static void wyslij_stan(int kanal, int *ma)
{
    struct k1_komunikat k;
    int n;
    if (kanal < 0)
        return;
    n = sen_stan_komunikat(&k);
    if (*ma != n && k1_kanal_wyslij(kanal, &k, sizeof k, -1) == 0)
        *ma = n;
}

static int do_ekranu(int zgas, int od_nowa)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SEN, 0, zgas, od_nowa, 0, 0, 0);
    obraz_od = zgas ? 0 : k1_teraz();
    if (!zgas)
        pokrywa_byla = przyciski_pokrywa() == 1;
    return do_ekranu_fd() >= 0 ? k1_kanal_wyslij(do_ekranu_fd(), &k, sizeof k, -1) : -1;
}

double sen_kiedy(void)
{
    return stan != NIE ? kiedy : pokrywa_kiedy > 0 ? pokrywa_kiedy : -1;
}

void sen_prosba(const char *powod)
{
    double t = k1_teraz();
    const char *nie = strefy_wylaczanie_kiedy() > 0  ? "K1 się wyłącza"
                      : !umie()                      ? "ten komputer nie ma czym usnąć (karta graficzna albo firmware)"
                      : instalator()->pid > 0        ? "trwa zapis na dysku"
                                                     : NULL;
    struct k1_bateria b;
    struct sen_bateria z;
    if (stan != NIE || t - obudzony < PO_POBUDCE_S)
        return;
    if (nie != NULL) {
        k1_log(TAG, "uśpienie (%s) odrzucone: %s", powod, nie);
        return;
    }
    k1_log(TAG, "uśpienie: %s", powod);
    memset(&ten, 0, sizeof ten);
    bateria(&b, &z);
    ten.na_baterii = !z.zasilacz;
    ten.energia = b.energia_mwh, ten.pelna = b.pelna_mwh, ten.procent = b.procent;
    blokada_zaloz();
    klucz_przed_snem();
    stan = GASNIE;
    prosba = t;
    pokrywa_kiedy = 0;
    kiedy = t + (do_ekranu(1, 0) == 0 ? GASNIE_S : 0);
}

/* What the rest of nadzorca does after a sleep of `s` seconds. */
static void po_snie(double s)
{
    int32_t sek = s > K1_SEN_MAKS_S ? K1_SEN_MAKS_S : (int32_t)s;
    uevent_zalegle = 1; /* a device may have come or gone while nobody listened */
    siec_po_snie(s);
    for (int nr = 1; nr <= K1_STREFY_MAKS && sek >= 1; nr++) {
        struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_STREFA_POBUDKA, 0, sek, 0, 0, 0, 0);
        if (strefa_kanal[nr] >= 0)
            k1_kanal_wyslij(strefa_kanal[nr], &k, sizeof k, -1);
    }
}

/* The desktop or the password screen again. */
static void wstan(const char *powod)
{
    struct k1_bateria b;
    struct sen_bateria z;
    int u, udzial;
    char bat[48] = "bez pomiaru baterii", gl[48] = "";
    stan = NIE;
    obudzony = k1_teraz();
    bylo_nie_widac = 0;
    pokrywa_kiedy = pokrywa_zamknieta() ? obudzony + NIKT_S : 0;
    budzik(0);
    do_ekranu(0, 0);
    if (ten.spal <= 0) {
        k1_log(TAG, "uśpienie nieudane: jądro nie uśpiło komputera — ekran wraca");
        ustal_stan(K1_SEN_NIEUDANE, 0, 0, 0);
        return;
    }
    bateria(&b, &z);
    u = ubytek(&b);
    udzial = ten.gleboko < 0 ? -1 : (int)(100 * ten.gleboko / ten.spal + 0.5);
    udzial = udzial > 100 ? 100 : udzial;
    if (u >= 0)
        snprintf(bat, sizeof bat, "z baterii ubyło %d,%d %%", u / 10, u % 10);
    if (udzial >= 0)
        snprintf(gl, sizeof gl, ", najgłębszy stan %d %%", udzial);
    k1_log(TAG, "pobudka (%s): sen %.0f s, %s%s; obudziło: %s", powod, ten.spal, bat, gl, kto);
    ustal_stan(K1_SEN_UDANE, ten.spal > K1_SEN_MAKS_S ? K1_SEN_MAKS_S : (int)ten.spal, u, udzial);
}

/* The kernel refused: which device, from its own statistics (names of drivers and buses, nothing of the user). */
static void odmowa(void)
{
    char krok[64], urz[64];
    energia_czytaj_sys(SYS "/power/suspend_stats/last_failed_step", krok, sizeof krok);
    energia_czytaj_sys(SYS "/power/suspend_stats/last_failed_dev", urz, sizeof urz);
    krok[strcspn(krok, "\n")] = urz[strcspn(urz, "\n")] = '\0';
    k1_log(TAG, "uśpienie: jądro odmówiło (krok %s, urządzenie %s)", krok[0] ? krok : "?", urz[0] ? urz : "-");
}

/* 1: the computer slept, *s seconds, and *alarm says whether our alarm woke it. */
static int uspij(double *s, int *alarm)
{
    struct k1_bateria b;
    struct sen_bateria z;
    double b0, m0, b1, m1;
    int za, r;
    if (sysfs_zapis < 0)
        return 0;
    bateria(&b, &z);
    za = sen_alarm_s(&z, sen_spadek(ubytek(&b), ten.spal));
    if (za > 0 && budzik(za) != 0) {
        k1_log(TAG, "uśpienie: budzik zegara sprzętowego: %s — bez sprawdzania baterii", strerror(errno));
        za = 0;
    }
    k1_log(TAG, "usypiam (%s, %s%.0d%s)", plytki() ? "s2idle" : "S3", za > 0 ? "sprawdzę baterię za " : "bez budzika",
           za / 60, za > 0 ? " min" : "");
    b0 = zegar(CLOCK_BOOTTIME), m0 = zegar(CLOCK_MONOTONIC);
    r = energia_zapisz_sys("power/state", "mem");
    b1 = zegar(CLOCK_BOOTTIME), m1 = zegar(CLOCK_MONOTONIC);
    *s = (b1 - b0) - (m1 - m0); /* the clock stands in sleep… */
    if (plytki() && *s < (b1 - b0) / 2)
        *s = b1 - b0; /* …but in s2idle only when the processor's driver stops the tick: else all of it was sleep */
    *s = *s < 0.001 ? 0.001 : *s;
    *alarm = sen_budzik_to_on(za, b1 - b0);
    if (r != 0)
        odmowa();
    return r == 0;
}

/* The picture is dark: with the session locked the key of the data goes first. 1: skarbiec was asked, sleep waits for it. */
static int klucz_najpierw(void)
{
    if (stan != GASNIE && !(stan == KLUCZ && blokada_mozliwa() && !blokada_trwa()))
        return 0;
    if (blokada_mozliwa()) /* the password came while the picture went dark: locked again */
        blokada_zaloz(), klucz_przed_snem();
    if (!klucz_zabierz())
        return 0;
    stan = KLUCZ;
    kiedy = k1_teraz() + KLUCZ_S;
    return 1;
}

void sen_klucz(void)
{
    if (stan == KLUCZ)
        kiedy = k1_teraz();
}

static void spij(void)
{
    struct sen_pobudka p = { 0, 0, 0 };
    struct k1_bateria b;
    struct sen_bateria z;
    double s = 0, g;
    int spal;
    if (klucz_najpierw())
        return;
    if (stan == KLUCZ && !klucz_spi())
        k1_log(TAG, "usypiam z kluczem danych w pamięci: skarbiec go nie oddał");
    sen_zrodla_przed();
    spal = uspij(&s, &p.alarm);
    p.przycisk = sen_zrodla_po(kto, sizeof kto);
    if (!spal) {
        if (ten.proby++ < PROBY || pokrywa_zamknieta()) { /* the lid closed: again and again, ever slower */
            stan = CZEKA;
            kiedy = k1_teraz() + (ten.proby <= PROBY ? PONOWNIE_S : sen_przerwa_s(ten.proby));
            return;
        }
        wstan("odmowa jądra");
        return;
    }
    ten.proby = 0;
    ten.krotkie = s < KROTKI_SEN_S ? ten.krotkie + 1 : 0;
    ten.spal += s;
    g = gleboko(s);
    ten.gleboko = g < 0 || ten.gleboko < 0 ? -1 : ten.gleboko + g;
    p.pokrywa = pokrywa_zamknieta();
    bateria(&b, &z);
    ten.na_baterii = ten.na_baterii && !z.zasilacz;
    po_snie(s);
    switch (sen_po_pobudce(&p, &z)) {
    case SEN_WYLACZ:
        k1_log(TAG, "bateria %d %% po %.0f s snu — wyłączam komputer, zanim się rozładuje", z.procent, ten.spal);
        stan = NIE;
        budzik(0);
        wylacz(0); /* the display stays off */
        break;
    case SEN_SPIJ:
        stan = CZEKA;
        kiedy = k1_teraz() + sen_przerwa_s(ten.krotkie);
        k1_log(TAG, "pobudka (%s) — śpię dalej; obudziło: %s", p.alarm ? "sprawdzenie baterii" : "pokrywa zamknięta", kto);
        break;
    default:
        wstan("użytkownik");
    }
}

/* The display from the beginning: it is on, but perhaps dark. */
static void swiec(const char *powod)
{
    k1_log(TAG, "obraz od nowa: %s", powod);
    do_ekranu(0, 1);
}

/* The lid is closed (now, or still): sleep, as soon as it may. */
static void pokrywa_prosi(double t)
{
    pokrywa_kiedy = 0;
    if (stan != NIE || !pokrywa_zamknieta())
        return;
    if (t - obudzony < PO_POBUDCE_S) {
        pokrywa_kiedy = obudzony + PO_POBUDCE_S;
    } else if (instalator()->pid > 0) {
        pokrywa_kiedy = t + ZAPIS_S;
    } else {
        sen_prosba("pokrywa zamknięta");
        ten.pokrywa = stan == GASNIE;
    }
}

void sen_pokrywa(int zamknieta)
{
    if (zamknieta) {
        pokrywa_byla = 1;
        if (stan == NIE && !pokrywa_zamknieta())
            k1_log(TAG, "pokrywa zamknięta, ale jest inny monitor — bez uśpienia"); /* the work goes on there */
        else if (stan == NIE && instalator()->pid > 0)
            k1_log(TAG, "pokrywa zamknięta: uśpienie po zapisie na dysku");
        pokrywa_prosi(k1_teraz());
        return;
    }
    pokrywa_kiedy = 0;
    if (stan == CZEKA) {
        wstan("pokrywa otwarta");
    } else if ((stan == GASNIE || stan == KLUCZ) && ten.pokrywa) { /* closed and opened at once */
        k1_log(TAG, "uśpienie przerwane: pokrywa otwarta");
        stan = NIE;
        obudzony = k1_teraz();
        do_ekranu(0, 0);
    } else if (stan == NIE && pokrywa_byla) {
        swiec("pokrywa otwarta");
    }
}

void sen_przycisk(int zasilania)
{
    double t = k1_teraz();
    if (stan == CZEKA) {
        wstan(zasilania ? "przycisk zasilania" : "przycisk uśpienia");
    } else if (stan == NIE && zasilania && !bylo_nie_widac && obudzony > 0 && t - obudzony >= PO_POBUDCE_S &&
               t - obudzony < NIE_WIDAC_S) {
        bylo_nie_widac = 1; /* the next press puts it to sleep, as always */
        swiec("przycisk zasilania tuż po pobudce");
    } else {
        sen_prosba(zasilania ? "przycisk zasilania" : "przycisk uśpienia");
    }
}

void sen_od_ekranu(int co)
{
    if (co == K1_SEN_EKRAN_ZGASZONY && stan == GASNIE) {
        kiedy = k1_teraz();
        if (blokada_trwa() && !klucz_spi() && kiedy < prosba + ZAPISZA_S)
            kiedy = prosba + ZAPISZA_S;
    } else if (co == K1_SEN_EKRAN_KLAWISZ) {
        sen_prosba("klawisz uśpienia"); /* k1: napis do logu */
    } else if (co == K1_SEN_EKRAN_OBRAZ) {
        obraz_od = 0;
    } else if (co == K1_SEN_EKRAN_DOTYK) { /* a key or a button of the mouse: somebody is here */
        if (stan == CZEKA && !pokrywa_zamknieta())
            wstan("klawisz");
        else if (stan == NIE)
            pokrywa_kiedy = 0;
    }
}

void sen_okresowe(double t)
{
    static double nastepne;
    static int karta = -1;
    if (stan != NIE && t >= kiedy)
        spij();
    if (stan == NIE && pokrywa_kiedy > 0 && t >= pokrywa_kiedy)
        pokrywa_prosi(t);
    if (obraz_od > 0 && t - obraz_od >= OBRAZ_S) {
        obraz_od = 0;
        k1_log(TAG, "ekran nie potwierdził obrazu przez %.0f s po śnie", OBRAZ_S);
    }
    if (stan == NIE && (t >= nastepne || karta != karta_ekranu_nr)) { /* another card, or its driver came late */
        nastepne = t + 5.0;
        karta = karta_ekranu_nr;
        if (ostatni.typ != 0 && ostatni.a != umie())
            ustal_stan(ostatni.b, ostatni.c, ostatni.d, ostatni.e);
    }
    wyslij_stan(bateria_kanal, &gui_ma);
    wyslij_stan(ustaw_kanal, &ust_ma);
}
