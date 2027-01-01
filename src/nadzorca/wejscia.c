/* K1 nadzorca — the input devices for wejscie and the consent to a new one from USB (0.13.0 step 5, ADR 0060, D6: A).
 * Part of nadzorca (see main.c).
 *
 * nadzorca opens /dev/input/eventN and hands them to wejscie (its fds 4..); a device that appears later restarts
 * wejscie with the full set. Since 0.13.0 a device on USB that appears after the desktop showed for the first time
 * (a "pendrive" that pretends to be a keyboard and types by itself — BadUSB, RYZYKA R33) **waits**: wejscie does not get
 * it, so not one of its keys reaches K1, until the owner clicks "Pozwól" in gui's window (OCHRONA USB → gui, USB_ZGODA
 * back). Always at once: devices that are not on USB (the laptop's keyboard, touchpad, its buttons), USB ones seen
 * before the first desktop (the login screen needs them), the same device again (its mark: ids and name) once the owner
 * allowed it in this boot, and any device when no keyboard nor mouse is allowed any more (a desktop computer with one
 * keyboard must never get stuck). "Nie pozwalaj" — the device stays without access, also when plugged in again, until power off. What
 * a device is comes from sysfs (k1_urz_wejscia.c: the same rules as wejscie's). The consent is of the device, not of the
 * node: another one that took the number eventN over while nadzorca was not looking (the computer slept) has another
 * number of the kernel (inputN) and is a new device. */
#include "nadzorca.h"
#include "k1_urz_wejscia.h"

#define WEJSCIA_CZEKAJ_S 2.0
#define ZNANE_MAKS 32 /* marks remembered in this boot (allowed or refused) */

enum { W_BRAK, W_DOZWOLONE, W_CZEKA, W_ODMOWA, W_PRZYCISK /* 0.29.0: nadzorca's own (przyciski.c) */ };

static struct {
    uint8_t stan, rodzaj; /* W_*, K1_URZ_* */
    int32_t numer;        /* the kernel's number of the device (k1_urz_numer) */
    uint32_t znak;
} w[32];
static struct {
    uint32_t znak;
    uint8_t dozwolone; /* 1: allowed, 0: refused */
} znane[ZNANE_MAKS];
static int n_znanych, po_pulpicie;
static uint32_t wejscia_maska; /* event0..31 handed to the running wejscie */
static int32_t pytanie;        /* the number of the question gui answers (OCHRONA USB d) — a change, a new number */
static int wyslane_pytanie = -1; /* the number gui got on this channel (-1: nothing yet) */

static int otworz_wejscie(int nr)
{
    char sciezka[64];
    snprintf(sciezka, sizeof sciezka, DEV "/input/event%d", nr);
    return open(sciezka, O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
}

/* A file of eventN's device in sysfs, without the newline; "" when missing. */
static void czytaj_urz(int nr, const char *plik, char *buf, size_t n)
{
    char sciezka[96];
    ssize_t r;
    snprintf(sciezka, sizeof sciezka, SYS "/class/input/event%d/device/%s", nr, plik);
    r = k1_czytaj_plik(AT_FDCWD, sciezka, buf, n);
    buf[r > 0 ? (size_t)r : 0] = '\0';
    if (r > 0 && buf[r - 1] == '\n')
        buf[r - 1] = '\0';
}

/* The device behind eventN now: its path in sysfs into `cel` (256 bytes), its number; -1: there is none. */
static int32_t numer(int nr, char *cel)
{
    char sciezka[64];
    ssize_t n;
    snprintf(sciezka, sizeof sciezka, SYS "/class/input/event%d", nr);
    n = readlink(sciezka, cel, 255);
    cel[n > 0 ? (size_t)n : 0] = '\0';
    return k1_urz_numer(cel);
}

/* The device `w[nr]` is about still stands behind eventN. */
static int ten_sam(int nr)
{
    char cel[256];
    return numer(nr, cel) == w[nr].numer;
}

static int znany(uint32_t znak)
{
    for (int i = 0; i < n_znanych; i++)
        if (znane[i].znak == znak)
            return znane[i].dozwolone ? W_DOZWOLONE : W_ODMOWA;
    return W_BRAK;
}

static void zapamietaj(uint32_t znak, int dozwolone)
{
    int i;
    for (i = 0; i < n_znanych && znane[i].znak != znak; i++)
        ;
    if (i == ZNANE_MAKS)
        i = ZNANE_MAKS - 1; /* full: the newest instead of the last */
    else if (i == n_znanych)
        n_znanych++;
    znane[i].znak = znak;
    znane[i].dozwolone = (uint8_t)dozwolone;
}

/* 1: a keyboard or a mouse is allowed now (the owner can answer the window). */
static int jest_dozwolona_klawiatura_albo_mysz(void)
{
    for (int i = 0; i < 32; i++)
        if (w[i].stan == W_DOZWOLONE && (w[i].rodzaj & (K1_URZ_KLAWIATURA | K1_URZ_MYSZ)))
            return 1;
    return 0;
}

/* A node eventN seen for the first time: what it is and what happens to it. Gone or changed while its files were read:
 * nothing yet — it stays W_BRAK and is looked at again. */
static void nowe(int nr)
{
    char ev[40], key[256], rel[40], abs_[40], prop[40], sw[40], v[8], p[8], nazwa[130], cel[256];
    struct k1_urz_bity b = { ev, key, rel, abs_, prop, sw };
    int usb;
    if ((w[nr].numer = numer(nr, cel)) < 0)
        return;
    usb = k1_urz_na_usb(cel);
    czytaj_urz(nr, "capabilities/ev", ev, sizeof ev);
    czytaj_urz(nr, "capabilities/key", key, sizeof key);
    czytaj_urz(nr, "capabilities/rel", rel, sizeof rel);
    czytaj_urz(nr, "capabilities/abs", abs_, sizeof abs_);
    czytaj_urz(nr, "properties", prop, sizeof prop);
    czytaj_urz(nr, "capabilities/sw", sw, sizeof sw);
    czytaj_urz(nr, "id/vendor", v, sizeof v);
    czytaj_urz(nr, "id/product", p, sizeof p);
    czytaj_urz(nr, "name", nazwa, sizeof nazwa);
    if (!ten_sam(nr))
        return;
    w[nr].rodzaj = (uint8_t)k1_urz_rodzaj(&b);
    w[nr].znak = k1_urz_znak(v, p, nazwa);
    if (!usb && k1_urz_przycisk(&b)) { /* the firmware's power button, sleep button, lid */
        int fd = otworz_wejscie(nr);
        w[nr].stan = W_PRZYCISK;
        if (fd >= 0)
            przyciski_dodaj(nr, fd);
        return;
    }
    if (!usb || !po_pulpicie || znany(w[nr].znak) == W_DOZWOLONE) {
        w[nr].stan = W_DOZWOLONE; /* remembered are only the owner's answers: a copy of the ids of a device seen at boot asks */
    } else if (znany(w[nr].znak) == W_ODMOWA) {
        w[nr].stan = W_ODMOWA;
        k1_log(TAG, "urządzenie USB (event%d) bez zgody — wcześniej „Nie pozwalaj”", nr);
    } else if (!jest_dozwolona_klawiatura_albo_mysz()) {
        w[nr].stan = W_DOZWOLONE; /* nobody could answer the window */
        k1_log(TAG, "urządzenie USB (event%d) dopuszczone bez pytania: nie ma innej klawiatury ani myszy", nr);
    } else {
        w[nr].stan = W_CZEKA;
        pytanie = (pytanie + 1) & K1_OCHR_PYTANIE_MAKS;
        k1_log(TAG, "nowe urządzenie USB (event%d, %s) czeka na zgodę", nr,
               w[nr].rodzaj == K1_URZ_KLAWIATURA ? "klawiatura" : w[nr].rodzaj == K1_URZ_MYSZ ? "mysz" : "inne");
    }
}

/* Opens the allowed input devices, up to MAKS_URZADZEN; how many (fds in `fd`). Keyboards and mice first: when there
 * are more nodes than places (laptops with many "keys" nodes — lid, buttons, hotkeys), the ones to type and point with
 * never miss out. */
int otworz_wejscia(int *fd)
{
    int n = 0, i, przebieg;
    wejscia_maska = 0;
    for (przebieg = 0; przebieg < 2; przebieg++)
        for (i = 0; i < 32 && n < MAKS_URZADZEN; i++) {
            if (wejscia_maska & (1u << i))
                continue;
            fd[n] = otworz_wejscie(i);
            if (fd[n] < 0)
                continue;
            if (w[i].stan != W_BRAK && !ten_sam(i)) { /* sprawdz_nowe_wejscia: a new device */
                close(fd[n]);
                continue;
            }
            if (w[i].stan == W_BRAK)
                nowe(i);
            if (w[i].stan != W_DOZWOLONE || (przebieg == 0 && !(w[i].rodzaj & (K1_URZ_KLAWIATURA | K1_URZ_MYSZ)))) {
                close(fd[n]);
                continue;
            }
            wejscia_maska |= 1u << i;
            n++;
        }
    return n;
}

/* The kernel sets the keyboard up in the background: at the start wejscie waits for the first device, but not for long —
 * without any it starts too, and the first one starts it again. */
int wejscia_czekamy(void)
{
    static double od;
    for (int i = 0; i < 32; i++) {
        char p[64];
        struct stat st;
        snprintf(p, sizeof p, DEV "/input/event%d", i);
        if (lstat(p, &st) == 0)
            return 0;
    }
    if (od == 0)
        od = k1_teraz();
    return k1_teraz() - od < WEJSCIA_CZEKAJ_S;
}

/* Devices that are gone (unplugged): forgotten, so the next one under that number of a node is new — also when it is
 * already there. */
static void odlaczone(void)
{
    for (int i = 0; i < 32; i++) {
        if (w[i].stan == W_BRAK || ten_sam(i))
            continue;
        if (w[i].stan == W_CZEKA)
            pytanie = (pytanie + 1) & K1_OCHR_PYTANIE_MAKS;
        if (w[i].stan == W_CZEKA || w[i].stan == W_ODMOWA)
            k1_log(TAG, "urządzenie USB bez zgody odłączone (event%d)", i);
        w[i].stan = W_BRAK;
        if (wejscia_maska & (1u << i))
            k1_log(TAG, "urządzenie wejścia odłączone (event%d)", i);
        wejscia_maska &= ~(1u << i);
    }
}

static void restart_wejscia(struct usluga *u, int nr)
{
    k1_log(TAG, "nowe urządzenie wejścia (event%d) — ponowne uruchomienie wejscie", nr);
    u->bez_liczenia = 1;
    kill(u->pid, SIGTERM);
}

/* Input devices that appear after wejscie started (a fast boot can start us before the kernel has registered the
 * mouse; USB devices plugged in later): an allowed one restarts wejscie with the full set (not counted as a failure). */
void sprawdz_nowe_wejscia(void)
{
    struct usluga *u = usluga_profilu(K1_PROFIL_WEJSCIE);
    int i;
    if (!po_pulpicie && usluga_profilu(K1_PROFIL_GUI)->pid > 0) {
        po_pulpicie = 1;
        k1_log(TAG, "pulpit był: nowe urządzenia wejścia z USB czekają na zgodę");
    }
    odlaczone();
    for (i = 0; i < 32; i++) {
        int fd;
        if (w[i].stan != W_BRAK)
            continue;
        if ((fd = otworz_wejscie(i)) < 0)
            continue;
        close(fd);
        nowe(i);
    }
    if (u->pid <= 0 || u->wylaczona || __builtin_popcount(wejscia_maska) >= MAKS_URZADZEN)
        return;
    for (i = 0; i < 32; i++)
        if (w[i].stan == W_DOZWOLONE && !(wejscia_maska & (1u << i))) {
            restart_wejscia(u, i);
            return;
        }
}

/* 0.31.0: the first desktop was on screen; and: a network or sound card came, or went, that waits as well (zgoda_usb.c). */
int wejscia_po_pulpicie(void)
{
    return po_pulpicie;
}

void wejscia_pytanie_zmienione(void)
{
    pytanie = (pytanie + 1) & K1_OCHR_PYTANIE_MAKS;
}

/* What waits for an answer now: K1_URZ_* (0: nothing) and how many. Input devices first, then the cards, one kind at a time —
 * but the buttons of a headset (INNE) go with its sound: one question for it, not two. */
static int o_czym(int *ile)
{
    int i, rodzaj = 0, n = 0, dzwiek = zgoda_usb_czeka(K1_URZ_DZWIEK);
    for (i = 0; i < 32; i++)
        if (w[i].stan == W_CZEKA) {
            rodzaj |= w[i].rodzaj;
            n++;
        }
    if (rodzaj == K1_URZ_INNE && dzwiek > 0)
        rodzaj = K1_URZ_DZWIEK, n += dzwiek;
    if (n == 0 && (n = zgoda_usb_czeka(K1_URZ_KARTA_SIECI)) > 0)
        rodzaj = K1_URZ_KARTA_SIECI;
    if (n == 0 && (n = dzwiek) > 0)
        rodzaj = K1_URZ_DZWIEK;
    *ile = n > 32 ? 32 : n;
    return rodzaj;
}

/* gui's answer (OCHRONA USB_ZGODA b, c): for the question it showed — a newer one means a device came or went since,
 * and gui shows that one. */
void wejscia_zgoda(int pozwol, int32_t nr_pytania)
{
    struct usluga *u = usluga_profilu(K1_PROFIL_WEJSCIE);
    int i, ile = 0, pierwszy = -1, rodzaj = o_czym(&i);
    if (nr_pytania != pytanie) {
        k1_log(TAG, "zgoda na urządzenie USB do starego pytania — pomijam");
        return;
    }
    for (i = 0; i < 32; i++) {
        if (w[i].stan != W_CZEKA)
            continue;
        w[i].stan = pozwol ? W_DOZWOLONE : W_ODMOWA;
        zapamietaj(w[i].znak, pozwol);
        ile++;
        pierwszy = pierwszy < 0 ? i : pierwszy;
    }
    pytanie = (pytanie + 1) & K1_OCHR_PYTANIE_MAKS;
    if (rodzaj & (K1_URZ_KARTA_SIECI | K1_URZ_DZWIEK))
        zgoda_usb_odpowiedz(rodzaj, pozwol);
    if (ile == 0)
        return;
    k1_log(TAG, "urządzenia USB (%d): %s", ile, pozwol ? "Pozwól — dostają dostęp" : "Nie pozwalaj — bez dostępu");
    if (pozwol && pierwszy >= 0 && u->pid > 0 && !u->wylaczona)
        restart_wejscia(u, pierwszy);
}

void wejscia_nowy_gui(void)
{
    wyslane_pytanie = -1;
}

/* The question to gui (not the password screen): what waits (K1_URZ_* bits) and how many; c = 0 closes the window. */
void wejscia_okresowe(void)
{
    static double wyslano;
    struct k1_komunikat k;
    int rodzaj, ile;
    if (bateria_kanal < 0)
        return;
    rodzaj = o_czym(&ile);
    /* asked already: again after a while while a device still waits — the window may have closed without an answer
     * (a click beside it, Ctrl+Alt+Del; audit 0.16.0, B3); gui does not show it twice */
    if (wyslane_pytanie == pytanie && (ile == 0 || k1_teraz() - wyslano < 30.0))
        return;
    if (wyslane_pytanie < 0 && ile == 0) {
        wyslane_pytanie = pytanie;
        return;
    }
    k = k1_komunikat_nowy(K1_KOM_OCHRONA, 0, K1_OCHR_USB, rodzaj, ile, pytanie, 0);
    if (k1_kanal_wyslij(bateria_kanal, &k, sizeof k, -1) == 0) {
        wyslane_pytanie = pytanie;
        wyslano = k1_teraz();
    }
}
