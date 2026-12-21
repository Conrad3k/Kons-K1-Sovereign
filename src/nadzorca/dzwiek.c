/* K1 nadzorca — sound (0.12.0 step 1, ADR 0054 T1): the card for the sound service and its clients' channels.
 *  - The card: the one with the analog playback device (sysfs class sound: pcmC<k>D0p, the lowest card — 0.14.8 step 3,
 *    k1_karta_dzwieku; only HDMI after 5 s: the lowest pcmC<k>D<u>p), found at start and on a kernel event of the
 *    subsystem "sound" (the HDA driver finds its codecs a moment after start). We open its playback node and its
 *    controls and hand both to the service (DZWIEK_KARTA) — nobody else gets a node of /dev/snd (one owner of a
 *    resource, niezmiennik 7; t_sprzet). 0.13.5 (ADR 0065): with them the card's first recording node (pcmC<k>D<u>c, the
 *    microphone) — the service records only while someone hears it. No card 5 s after the start: DZWIEK_BEZ_KARTY (the
 *    popover says so); a card found later still goes to the service. A card that comes later than the first (USB) is
 *    ignored (plan 0.12.0, punkt 6) — except the analog output after an HDMI-only start and a card with only a
 *    microphone after the codec's (0.20.17, #17, #15: the service starts again with them, pozniejsza_karta).
 *  - The clients (k1_dzwiek.h, K1_DZW_KLIENCI): a new socketpair for each, the service's end with the client's row and UID
 *    (DZWIEK_KLIENT), the client's end: gui on its fd 5 (DZWIEK_KANAL), Ustawienia on its fd 4 (step 2: the section Dźwięk),
 *    the test program in TEST_GNIAZDO, and (step 3) the VMM of each zone with a window on its fd 7 (for its guest's
 *    virtio-snd; the zone's number with it; 0.13.5 step 2 — whether it may hear the microphone: its session's switch). Both ends check the sender. A new service, a new gui, new Ustawienia or a
 *    new zone: the channel again. The download zone gets none (no window, nothing to play). */
#include "nadzorca.h"

#include <dirent.h>

#include "k1_dzwiek.h"
#include "k1_karty.h"

int dzwiek_kanal = -1; /* our end of the service's fd 3 (KN_OD since 0.18.1: its only request is DZWIEK_OBUDZ) */
int uevent_dzwiek;      /* a kernel event of "sound" since the last loop pass (urzadzenia.c) */
static int karta_wyslana, bez_karty_wyslano, gui_wyslano, ustawienia_wyslano, muzyka_wyslano;
static int karta_nr = -1, karta_urz; /* 0.18.1: the card sent, for DZWIEK_OBUDZ (its PCM nodes again) */
static int mikrofon_nr = -1;         /* 0.20.17: the card of the microphone sent (-1: none) */
static int strefa_wyslano[K1_STREFY_MAKS + 1];

/* A new service: the card and the clients again (KANAL_DZWIEKU, kanaly.h). */
void dzwiek_nowy_kanal(void)
{
    karta_wyslana = bez_karty_wyslano = gui_wyslano = ustawienia_wyslano = muzyka_wyslano = 0;
    karta_nr = mikrofon_nr = -1;
    memset(strefa_wyslano, 0, sizeof strefa_wyslano);
}

/* Zone nr's channel ended (strefy_siec.c): its next VMM gets a channel of its own. */
void dzwiek_strefa_koniec(int nr)
{
    if (nr >= 1 && nr <= K1_STREFY_MAKS)
        strefa_wyslano[nr] = 0;
}

/* A new gui (KANAL_BATERII's new channel): its channel to the service again. */
void dzwiek_nowy_gui(void)
{
    gui_wyslano = 0;
}

/* New Ustawienia (KANAL_USTAWIEN's new channel): its channel to the service again. */
void dzwiek_nowe_ustawienia(void)
{
    ustawienia_wyslano = 0;
}

/* A new Muzyka (KANAL_MUZYKI's new channel, 0.17.5): its channel to the service again. */
void dzwiek_nowa_muzyka(void)
{
    muzyka_wyslano = 0;
}

/* "pcmC<k>D<u>p" exactly (k, u: 0..K1_DZW_KARTA_NR_MAKS): 0 and the numbers, else -1. */
static int liczba(const char **s, int *v)
{
    int n = 0;
    *v = 0;
    while (**s >= '0' && **s <= '9' && n < 3) {
        *v = *v * 10 + (**s - '0');
        (*s)++;
        n++;
    }
    return n > 0 && *v <= K1_DZW_KARTA_NR_MAKS ? 0 : -1;
}

/* "pcmC<k>D<u><rodzaj>" (rodzaj 'p': playback, 'c': capture — 0.13.5) */
static int wezel(const char *nazwa, char rodzaj, int *karta, int *urz)
{
    const char *s = nazwa;
    if (strncmp(s, "pcmC", 4) != 0)
        return -1;
    s += 4;
    if (liczba(&s, karta) != 0 || *s++ != 'D' || liczba(&s, urz) != 0)
        return -1;
    return s[0] == rodzaj && s[1] == '\0' ? 0 : -1;
}

/* The playback device for the service (0.14.8 step 3, ADR 0077): the analog one — device 0 — of the lowest card
 * (k1_karta_dzwieku: on AMD the HDMI outputs of the graphics cards are cards of their own, often with lower numbers);
 * only HDMI or the like 5 s after the start — the lowest. 0 and *karta, *urz; -1: none (yet). */
static int znajdz_odtwarzanie(int *karta, int *urz)
{
    struct k1_wezel_dzwieku w[32];
    DIR *d = opendir(SYS "/class/sound");
    struct dirent *e;
    int n = 0, j;
    if (d == NULL)
        return -1;
    while ((e = readdir(d)) != NULL && n < 32)
        if (wezel(e->d_name, 'p', &w[n].karta, &w[n].urz) == 0)
            n++;
    closedir(d);
    j = k1_karta_dzwieku(w, n, od_startu_systemu() >= 5.0);
    if (j < 0)
        return -1;
    *karta = w[j].karta, *urz = w[j].urz;
    return 0;
}

/* 0.13.5: the recording device for the microphone — 0.20.17 (#15, k1_mikrofon_dzwieku): a card that only records (the
 * laptop's digital microphone on AMD's coprocessor) first, else the first one of the playback card `karta`. 0 and
 * *nr, *urz; -1: none. */
static int znajdz_nagrywanie(int karta, int *nr, int *urz)
{
    struct k1_wezel_dzwieku nagr[16], odtw[32];
    DIR *d = opendir(SYS "/class/sound");
    struct dirent *e;
    int n = 0, m = 0, j;
    if (d == NULL)
        return -1;
    while ((e = readdir(d)) != NULL) {
        if (n < 16 && wezel(e->d_name, 'c', &nagr[n].karta, &nagr[n].urz) == 0)
            n++;
        else if (m < 32 && wezel(e->d_name, 'p', &odtw[m].karta, &odtw[m].urz) == 0)
            m++;
    }
    closedir(d);
    j = k1_mikrofon_dzwieku(nagr, n, odtw, m, karta);
    if (j < 0)
        return -1;
    *nr = nagr[j].karta, *urz = nagr[j].urz;
    return 0;
}

static int wyslij_wezel(int rodzaj, int karta, int urz, const char *sciezka, int flagi)
{
    static int blad; /* 0.25.6: the last open's error, said once (a node that fails was said every 2 s) */
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_KARTA, 0, rodzaj, karta, urz, 0, 0);
    int fd = open(sciezka, flagi | O_CLOEXEC | O_NOFOLLOW), r;
    if (fd < 0) {
        if (errno != blad)
            k1_log(TAG, "dźwięk: %s: %s", sciezka, strerror(errno));
        blad = errno;
        return -1;
    }
    blad = 0;
    r = k1_kanal_wyslij(dzwiek_kanal, &k, sizeof k, fd);
    close(fd); /* only the service holds it */
    return r;
}

/* The card's PCM nodes: playback, and (0.13.5) the microphone's recording node (znajdz_nagrywanie) — the service
 * records only on request. `log`: say it (at the start; 0.18.1: not each time the service wakes the card). 0 or -1. */
static int wyslij_pcm(int karta, int urz, int log)
{
    char sciezka[64];
    int nr;
    snprintf(sciezka, sizeof sciezka, DEV "/snd/pcmC%dD%dp", karta, urz);
    if (wyslij_wezel(K1_DZW_WEZEL_ODTWARZANIE, karta, urz, sciezka, O_RDWR | O_NONBLOCK) != 0)
        return -1;
    if (znajdz_nagrywanie(karta, &nr, &urz) == 0) {
        snprintf(sciezka, sizeof sciezka, DEV "/snd/pcmC%dD%dc", nr, urz);
        if (wyslij_wezel(K1_DZW_WEZEL_NAGRYWANIE, nr, urz, sciezka, O_RDONLY | O_NONBLOCK) == 0 && (mikrofon_nr = nr, log))
            k1_log(TAG, "dźwięk: mikrofon — karta %d, urządzenie %d%s", nr, urz,
                   nr != karta ? " (sam mikrofon — wbudowany)" : "");
    } else if (log) {
        k1_log(TAG, "dźwięk: karta %d nie ma mikrofonu", karta);
    }
    return 0;
}

static int wyslij_karte(void)
{
    char sciezka[64];
    int karta = 0, urz = 0;
    if (znajdz_odtwarzanie(&karta, &urz) != 0)
        return -1;
    /* 0.25.6: the playback node must open first — the controls go only with it. Before, each try whose node did not
     * open yet sent the controls again, and the service keeps the first ones it got: a card chosen later (the speakers
     * after HDMI) then played with the controls of another card — at its own volume, its outputs never switched on. */
    snprintf(sciezka, sizeof sciezka, DEV "/snd/pcmC%dD%dp", karta, urz);
    int otwarty = open(sciezka, O_RDWR | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (otwarty < 0) {
        static int blad; /* said once per error */
        if (errno != blad)
            k1_log(TAG, "dźwięk: %s: %s", sciezka, strerror(errno));
        blad = errno;
        return -1;
    }
    close(otwarty);
    energia_dzwiek_kodeki(); /* #127: pin Conexant codecs awake before dzwiek can close PCM for the first time */
    snprintf(sciezka, sizeof sciezka, DEV "/snd/controlC%d", karta);
    wyslij_wezel(K1_DZW_WEZEL_KONTROLKI, karta, 0, sciezka, O_RDWR); /* without it the card plays at its own volume */
    if (wyslij_pcm(karta, urz, 1) != 0)
        return -1;
    karta_nr = karta, karta_urz = urz;
    k1_log(TAG, "dźwięk: karta %d, urządzenie %d dla usługi dźwięku%s", karta, urz,
           urz != 0 ? " (bez wyjścia analogowego — czekamy dalej na głośniki)" : "");
    return 0;
}

/* 0.20.17: a card that came after the service got its own: the analog output after an HDMI-only start (#17 — the
 * laptop's speakers; the HDA driver probes its codec in the background, on the Zephyrus G14 it sometimes needed longer
 * than 5 s), or a card that only records — the built-in microphone (#15, AMD's coprocessor) — after the codec's jack.
 * The service starts again (not counted as a failure) and dzwiek_nowy_kanal gives it both. On a kernel event of "sound"
 * and every 2 s; once per card. */
static void pozniejsza_karta(void)
{
    static int sam = -1; /* the microphone-only card the service started again for (never twice: a node that fails) */
    struct usluga *u = usluga_profilu(K1_PROFIL_DZWIEK);
    int karta, urz, nr = -1, mu;
    const char *co = NULL;
    if (karta_nr < 0 || u->pid <= 0)
        return;
    if (karta_urz != 0 && znajdz_odtwarzanie(&karta, &urz) == 0 && urz == 0)
        co = "z wyjściem analogowym", karta_urz = 0;
    else if (znajdz_nagrywanie(karta_nr, &nr, &mu) == 0 && nr != karta_nr && nr != mikrofon_nr && nr != sam)
        co = "z samym mikrofonem", karta = sam = nr;
    if (co == NULL)
        return;
    k1_log(TAG, "dźwięk: karta %d %s pojawiła się później — usługa dźwięku od nowa", karta, co);
    u->bez_liczenia = 1;
    kill(u->pid, SIGTERM);
}

/* 0.24.2: the card did not come back to the service (its node is gone): when the playback device is another one now
 * (the kernel set the card up again under a new number), the service starts again with it — not counted as a failure. */
static void karta_od_nowa(void)
{
    struct usluga *u = usluga_profilu(K1_PROFIL_DZWIEK);
    int karta, urz;
    if (u->pid <= 0 || znajdz_odtwarzanie(&karta, &urz) != 0 || (karta == karta_nr && urz == karta_urz))
        return;
    k1_log(TAG, "dźwięk: odtwarzanie jest teraz na karcie %d, urządzeniu %d — usługa dźwięku od nowa", karta, urz);
    u->bez_liczenia = 1;
    kill(u->pid, SIGTERM);
}

/* 0.18.1: the service's fd 3 — it may only ask for the card's PCM nodes again (DZWIEK_OBUDZ): it closes them after the
 * silence and when a jack changes, so that the codec sleeps (power_save) and the kernel sets it up again when it wakes
 * (with what is in the jacks then — the Zephyrus G14's ALC289 powers its outputs up only there). Once per pass. */
void obsluz_dzwiek(void)
{
    int prosba = 0;
    for (int i = 0; i < 8 && dzwiek_kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(dzwiek_kanal, K1_UID_DZWIEK, K1_KIER_DO_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC) {
            close(dzwiek_kanal);
            dzwiek_kanal = -1;
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_DZWIEK_OBUDZ)
            prosba = 1;
        else
            k1_log(TAG, "dźwięk: odrzucono prośbę usługi");
    }
    if (prosba && karta_wyslana && karta_nr >= 0 && wyslij_pcm(karta_nr, karta_urz, 0) != 0) {
        k1_log(TAG, "dźwięk: karta %d nie wróciła do usługi", karta_nr);
        karta_od_nowa();
    }
}

/* A new channel of client `rodzaj` (K1_DZW_KLIENT_*) with UID `uid` (a zone's: its number, `mikrofon` 1 — it may hear
 * the microphone, 0.13.5 step 2): the service gets its end, we return the client's. */
static int kanal_klienta(int rodzaj, int uid, int strefa, int mikrofon)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_KLIENT, 0, rodzaj, uid, strefa, mikrofon, 0);
    int para[2], tak = 1;
    if (dzwiek_kanal < 0 || k1_kanal_utworz(para) != 0) /* para[0] checks its sender: the service's end */
        return -1;
    if (setsockopt(para[1], SOL_SOCKET, SO_PASSCRED, &tak, sizeof tak) != 0 ||
        k1_kanal_wyslij(dzwiek_kanal, &k, sizeof k, para[0]) != 0) {
        k1_log(TAG, "dźwięk: kanał klienta %s: %s", k1_dzw_klient_nazwa(rodzaj), strerror(errno));
        close(para[0]);
        close(para[1]);
        return -1;
    }
    close(para[0]);
    return para[1];
}

/* TEST_DZWIEK: the test program as a client (its UID 0) — as itself (`rodzaj` 0), or, 0.13.5, as another row, to see
 * what the service refuses it (a zone: zone 1, `mikrofon` as nadzorca would say); -1 without the service. */
int dzwiek_dla_testu(int rodzaj, int mikrofon)
{
    int strefa = rodzaj == K1_DZW_KLIENT_STREFA;
    return kanal_klienta(rodzaj ? rodzaj : K1_DZW_KLIENT_TEST, 0, strefa, strefa ? mikrofon : 0);
}

/* A client's channel in DZWIEK_KANAL on `kanal` (ours to it): 1 when sent (or the client is not there to get one). A
 * zone's (0.13.5 step 2): may it hear the microphone — as its VMM started (strefa_mikrofon, strefy.c). */
static int dla_klienta(int kanal, int rodzaj, int uid, int strefa)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_KANAL, 0, 0, 0, 0, 0, 0);
    int fd;
    if (kanal < 0)
        return 0;
    fd = kanal_klienta(rodzaj, uid, strefa, strefa >= 1 && strefa <= K1_STREFY_MAKS ? strefa_mikrofon[strefa] : 0);
    if (fd < 0)
        return 0;
    if (k1_kanal_wyslij(kanal, &k, sizeof k, fd) != 0) {
        /* 0.25.6: not sent (the client's channel full for a moment) — tried again on the next loop; before, the client
         * stayed without the service until it started again ("Brak karty dźwiękowej" on the pill). Our end closes: the
         * service drops its half. */
        k1_log(TAG, "dźwięk: kanał dla %s: %s — ponowię", k1_dzw_klient_nazwa(rodzaj), strerror(errno));
        close(fd);
        return 0;
    }
    close(fd);
    return 1;
}

/* 0.25.6: how many entries of sysfs class sound begin with `przedrostek` ("card", "pcmC") and, unless `koniec` is 0, end
 * with it ('p': a playback node) — for the log when there is no card. */
static int ile_wezlow(const char *przedrostek, char koniec)
{
    DIR *d = opendir(SYS "/class/sound");
    struct dirent *e;
    int n = 0;
    if (d == NULL)
        return -1;
    while ((e = readdir(d)) != NULL)
        n += strncmp(e->d_name, przedrostek, strlen(przedrostek)) == 0 &&
             (koniec == 0 || e->d_name[strlen(e->d_name) - 1] == koniec);
    closedir(d);
    return n;
}

/* Every loop: the card (at once on a kernel event, else every 2 s until it is found), no card after 5 s, gui's channel. */
void dzwiek_okresowe(double t)
{
    static double nastepne, pozniej; /* own clocks: a new service gets the card at once (not 2 s after the last check) */
    if (dzwiek_kanal < 0) {
        uevent_dzwiek = 0;
        return;
    }
    if (karta_wyslana && (uevent_dzwiek || t >= pozniej)) {
        pozniej = t + 2.0;
        pozniejsza_karta();
    } else if (!karta_wyslana && (uevent_dzwiek || t >= nastepne)) {
        nastepne = t + 2.0;
        if (wyslij_karte() == 0) {
            karta_wyslana = 1;
        } else if (!bez_karty_wyslano && od_startu_systemu() >= 5.0) {
            struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_DZWIEK_BEZ_KARTY, 0, 0, 0, 0, 0, 0);
            k1_kanal_wyslij(dzwiek_kanal, &k, sizeof k, -1);
            k1_log(TAG, "dźwięk: brak karty dźwiękowej (w jądrze: kart %d, węzłów odtwarzania %d)", ile_wezlow("card", 0),
                   ile_wezlow("pcmC", 'p')); /* 0.25.6: none yet, or nodes we cannot use — the report says which */
            bez_karty_wyslano = 1;
        }
    }
    uevent_dzwiek = 0;
    if (!gui_wyslano && gui_kanal_uid == K1_UID_GUI) /* not the password screen */
        gui_wyslano = dla_klienta(bateria_kanal, K1_DZW_KLIENT_GUI, K1_UID_GUI, 0);
    if (!ustawienia_wyslano)
        ustawienia_wyslano = dla_klienta(ustaw_kanal, K1_DZW_KLIENT_USTAWIENIA, K1_UID_USTAWIENIA, 0);
    if (!muzyka_wyslano)
        muzyka_wyslano = dla_klienta(muzyka_kanal, K1_DZW_KLIENT_MUZYKA, K1_UID_MUZYKA, 0);
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++) /* step 3: the VMMs of the zones (0.14.0: whose row lets them play) */
        if (!strefa_wyslano[nr] && k1_strefa_moze(k1_strefa(nr), K1_ZGODA_GLOSNIKI) && strefa_kanal[nr] >= 0)
            strefa_wyslano[nr] = dla_klienta(strefa_kanal[nr], K1_DZW_KLIENT_STREFA, k1_strefa(nr)->uid, nr);
}
