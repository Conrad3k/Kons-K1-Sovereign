/* K1 nadzorca — Wi-Fi (0.9.1 step 1, ADR 0041): the Wi-Fi card, its radio and the networks around. Part of nadzorca.
 *
 * Like the cable (siec.c, ADR 0039): nadzorca does what needs privileges, the service siec reads what comes from the air.
 * The radio is in wifi_radio.c; while a cable works it rests (odpoczynek).
 * The card: the first Wi-Fi card (sysfs class/net/<card>/phy80211) that joins networks (nl80211: a station) — one card at
 * a time; switched on unless its radio is off. The radio (rfkill of its phy): off by the switch in the computer (hard,
 * only read) or in Ustawienia (soft — set here through /dev/rfkill on WIFI_WLACZ). Every minute, and when Ustawienia asks (WIFI_SZUKAJ),
 * the card looks for networks (wifi_nl.c) — 0.15.0: every minute only while not connected; a connected card looks only
 * when Ustawienia asks (a look leaves the network's channel for a while: a call — Discord — stalled every minute); what it heard goes to siec as records in a sealed memfd (SIEC_WIFI_WYNIKI);
 * siec answers with the list (SIEC_WIFI_SIEC, SIEC_WIFI_NAZWA, SIEC_WIFI_LISTA), checked here whole before it is taken;
 * Ustawienia gets it (WIFI_STAN, WIFI_SIEC, WIFI_NAZWA). No name of a network ever goes to the log. */
#include "nadzorca.h"

#include <net/if.h>

#include "k1_memfd.h"
#include "k1_wifi.h"

#define KLASA SYS "/class/net"
#define SZUKAJ_CO 60.0       /* s: a look for networks while Wi-Fi is on */
#define SZUKAJ_NA_PROSBE 10.0 /* s: Ustawienia's WIFI_SZUKAJ at most this often */
#define SZUKANIE_MAKS 15.0   /* s: no notice from the kernel — the results anyway */
#define KABEL_PEWNY 5.0      /* s: a cable that has worked this long lets the radio rest */

static struct {
    int nr; /* ifindex, 0: none */
    char nazwa[IFNAMSIZ];
    uint32_t id;
    int usb;
    char slot[32];
    int stan;    /* K1_WIFI_* */
    char rfkill[K1_RFKILL_MAKS]; /* "rfkill3" under phy80211, "" none */
    int ochrona;     /* 0.31.0: it can protect management frames */
} karta;
static int szukam;                 /* a look in progress */
static int na_prosbe;              /* 0.15.0: the next look was asked by Ustawienia (also while connected) */
static double szukam_od, nastepne, ostatnia_prosba;
static struct k1_wifi_siec lista[K1_WIFI_LISTA_MAKS], nowa[K1_WIFI_LISTA_MAKS];
static int n_listy, nowa_ma[K1_WIFI_LISTA_MAKS]; /* bits: 1 the network, 2 name part 0, 4 name part 1 */
static int odpoczywa, mimo_kabla; /* the radio is off because a cable works; on in spite of it */
static double kabel_od;           /* the cable works since, 0: it does not */
static int ust_nowe = 1; /* Ustawienia have not got the state and the list yet */
static int polaczenie, indeks = -1, zapamietane; /* 0.9.1 step 2: from SIEC_WIFI_LISTA c, d, e */
static uint8_t wyniki[K1_WIFI_JADRO_MAKS];

int wifi_stan(void)
{
    return karta.nr != 0 ? karta.stan : K1_WIFI_BRAK;
}

int wifi_karta_nr(void)
{
    return karta.nr != 0 && karta.stan == K1_WIFI_WLACZONE ? karta.nr : 0;
}

/* 0.24.1 (Zasoby): which device the Wi-Fi card is (PCI vendor:device or USB ids, *usb), 0 when there is none. */
uint32_t wifi_karta_id(int *usb)
{
    *usb = karta.nr != 0 && karta.usb;
    return karta.nr != 0 ? karta.id : 0;
}

int wifi_karta_mac(uint8_t mac[6])
{
    char p[64], v[32];
    int kat = open(KLASA, O_RDONLY | O_DIRECTORY | O_CLOEXEC), r = -1;
    snprintf(p, sizeof p, "%s/address", karta.nazwa);
    if (kat >= 0 && karta.nr != 0 && k1_czytaj_plik(kat, p, v, sizeof v) > 0 && k1_siec_mac_z_tekstu(v, mac) == 0 &&
        k1_siec_mac_dobry(mac))
        r = 0;
    if (kat >= 0)
        close(kat);
    return r;
}

void wifi_szukaj_wkrotce(void)
{
    nastepne = 0;
}

/* The first Wi-Fi station card in class/net: its ifindex and name, or 0. */
static int pierwsza_karta(int kat, char *nazwa)
{
    DIR *d = opendir(KLASA);
    struct dirent *e;
    int najlepsza = 0;
    while (d != NULL && (e = readdir(d)) != NULL) {
        char p[64], v[32];
        struct stat st;
        long nr;
        if (e->d_name[0] == '.' || strlen(e->d_name) >= IFNAMSIZ)
            continue;
        snprintf(p, sizeof p, "%s/phy80211", e->d_name);
        if (fstatat(kat, p, &st, 0) != 0)
            continue;
        snprintf(p, sizeof p, "%s/ifindex", e->d_name);
        if (k1_czytaj_plik(kat, p, v, sizeof v) < 0 || (nr = strtol(v, NULL, 10)) <= 0 || nr > K1_SIEC_KARTA_MAKS ||
            (najlepsza != 0 && nr >= najlepsza) || !wifi_nl_stacja((int)nr))
            continue;
        najlepsza = (int)nr;
        snprintf(nazwa, IFNAMSIZ, "%s", e->d_name);
    }
    if (d != NULL)
        closedir(d);
    return najlepsza;
}

static void zmiana_listy(int n)
{
    n_listy = n;
    ust_nowe = 1;
    if (n == 0) {
        polaczenie = K1_WIFI_P_BRAK;
        indeks = -1;
        zapamietane = 0;
    }
}

int wifi_poziom_sieci(int i)
{
    return i >= 0 && i < n_listy ? lista[i].poziom : 0;
}

int wifi_indeks_polaczenia(void)
{
    return polaczenie == K1_WIFI_P_POLACZONO ? indeks : -1;
}

/* 0.20.7: the name (as shown, checked whole when siec's list was taken) of the network K1 is joining or connected to,
 * for gui's popover; all zero when there is none (Wi-Fi off, not joining, or the network not in the list). */
void wifi_nazwa_polaczenia(uint8_t *t)
{
    memset(t, 0, K1_WIFI_NAZWA_MAKS);
    if (karta.nr != 0 && karta.stan == K1_WIFI_WLACZONE &&
        (polaczenie == K1_WIFI_P_LACZE || polaczenie == K1_WIFI_P_POLACZONO) && indeks >= 0 && indeks < n_listy)
        memcpy(t, lista[indeks].nazwa, K1_WIFI_NAZWA_MAKS);
}

/* 0.31.0 (RYZYKA R70): while K1 is connected with a cable, the radio rests — nobody in the street can reach the drivers of
 * the Wi-Fi card. Not a choice of the person: siec does not remember it, and the radio is back as soon as the cable is
 * out. On again in Ustawienia: it stays on until the cable is out. */
static void odpoczynek(void)
{
    int kabel = siec_przez_kabel();
    double t = k1_teraz();
    if (!kabel)
        kabel_od = 0, mimo_kabla = 0;
    else if (kabel_od == 0)
        kabel_od = t;
    if (karta.nr == 0 || karta.rfkill[0] == '\0')
        return;
    if (odpoczywa && !kabel) {
        odpoczywa = 0;
        k1_log(TAG, "wifi: kabel nie działa — radio wraca");
        wifi_radio_ustaw(karta.rfkill, 1, 0);
    } else if (!odpoczywa && kabel && !mimo_kabla && karta.stan == K1_WIFI_WLACZONE && t - kabel_od >= KABEL_PEWNY) {
        odpoczywa = 1;
        k1_log(TAG, "wifi: działa kabel — radio odpoczywa");
        wifi_radio_ustaw(karta.rfkill, 0, 0);
    }
}

/* The Wi-Fi card now (called with siec's look at the cards: a kernel message or every 10 s). */
void wifi_przejrzyj(void)
{
    char nazwa[IFNAMSIZ] = "";
    int kat = open(KLASA, O_RDONLY | O_DIRECTORY | O_CLOEXEC), nr, stan;
    if (kat < 0)
        return;
    if (wifi_nl < 0 && wifi_nl_otworz() != 0) {
        close(kat);
        return;
    }
    nr = pierwsza_karta(kat, nazwa);
    if (nr != karta.nr) {
        if (karta.nr != 0)
            k1_log(TAG, "wifi: karta %s zniknęła", karta.nazwa);
        wifi_polacz_koniec(0);
        memset(&karta, 0, sizeof karta);
        szukam = 0;
        odpoczywa = 0;
        zmiana_listy(0);
        if (nr != 0) {
            karta.nr = nr;
            snprintf(karta.nazwa, sizeof karta.nazwa, "%s", nazwa);
            siec_identyfikuj(kat, nazwa, &karta.id, &karta.usb, karta.slot, sizeof karta.slot);
            wifi_radio_znajdz(kat, nazwa, karta.rfkill);
            karta.stan = -1;
            karta.ochrona = wifi_nl_ochrona(nr);
            k1_log(TAG, "wifi: karta Wi-Fi %s (%s %04x:%04x)%s", nazwa,
                   karta.id == 0 ? "wirtualna" : karta.usb ? "USB" : "PCI", karta.id >> 16, karta.id & 0xffff,
                   karta.ochrona ? "" : " — bez ochrony ramek");
        }
    }
    odpoczynek();
    stan = wifi_radio_stan(karta.rfkill);
    if (odpoczywa && stan == K1_WIFI_WYLACZONE)
        stan = K1_WIFI_ODPOCZYWA;
    if (karta.nr != 0 && stan != karta.stan) {
        static const char *const opis[] = { "", "wyłączone przełącznikiem w komputerze", "wyłączone w Ustawieniach",
                                            "włączone", "odpoczywa (działa kabel)" };
        karta.stan = stan;
        k1_log(TAG, "wifi: radio %s (%s)", opis[stan], karta.nazwa);
        if (stan == K1_WIFI_WLACZONE) {
            int r = siec_wlacz_karte(karta.nr);
            if (r != 0)
                k1_log(TAG, "wifi: włączenie karty: %s", strerror(-r));
            nastepne = 0; /* look now */
        } else {
            szukam = 0;
            wifi_polacz_koniec(0);
        }
        zmiana_listy(0);
    }
    close(kat);
}

/* The look finished (or took too long): what the card heard → siec. */
static void wyniki_do_sieci(void)
{
    int odpowiedzi = 0, pominiete = 0, r, fd;
    size_t dl = 0;
    struct k1_komunikat k;
    szukam = 0;
    ust_nowe = 1;
    r = wifi_nl_wyniki(karta.nr, wyniki, sizeof wyniki, &odpowiedzi, &dl, &pominiete);
    if (r != 0) {
        k1_log(TAG, "wifi: wyniki szukania: %s", strerror(-r));
        return;
    }
    if (siec_kanal < 0 || (fd = k1_memfd_z_danymi("k1-wifi", wyniki, dl)) < 0)
        return;
    k = k1_komunikat_nowy(K1_KOM_SIEC_WIFI_WYNIKI, (uint32_t)karta.nr, odpowiedzi, (int32_t)dl, karta.ochrona, 0, 0);
    if (k1_kanal_wyslij(siec_kanal, &k, sizeof k, fd) != 0)
        k1_log(TAG, "wifi: kanał do usługi sieci: %s", strerror(errno));
    close(fd);
    if (pominiete > 0)
        k1_log(TAG, "wifi: pominięte punkty dostępu: %d (za dużo naraz)", pominiete);
}

void wifi_czas(double t)
{
    int r;
    if (karta.nr == 0 || karta.stan != K1_WIFI_WLACZONE)
        return;
    wifi_polacz_czas(t);
    if (szukam && t - szukam_od >= SZUKANIE_MAKS)
        wyniki_do_sieci();
    if (szukam || t < nastepne)
        return;
    if (wifi_lacze() != 0 && !na_prosbe) { /* 0.15.0: connected — no look in the background */
        nastepne = t + SZUKAJ_CO;
        return;
    }
    na_prosbe = 0;
    r = wifi_nl_szukaj(karta.nr);
    nastepne = t + (r == 0 ? SZUKAJ_CO : 5.0);
    if (r == 0) {
        szukam = 1;
        szukam_od = t;
        ust_nowe = 1;
    } else if (r != -EBUSY) {
        k1_log(TAG, "wifi: szukanie sieci: %s", strerror(-r));
        if (r == -ENETDOWN)
            siec_wlacz_karte(karta.nr);
    }
}

void obsluz_wifi_nl(void)
{
    struct wifi_zdarzenia z;
    wifi_nl_zdarzenia(karta.nr, &z);
    if (z.koniec_szukania && karta.nr != 0 && szukam)
        wyniki_do_sieci();
    if (karta.nr != 0)
        wifi_polacz_zdarzenia(&z); /* 0.9.1 step 2: joined, failed, left */
}

/* SIEC_WIFI_*: the list from siec, network by network; taken whole on SIEC_WIFI_LISTA. */
void wifi_od_sieci(const struct k1_komunikat *k)
{
    int i, n = k->a, dobra = 1;
    if (k->typ == K1_KOM_SIEC_WIFI_SIEC) {
        struct k1_wifi_siec *s = &nowa[k->obiekt];
        s->poziom = k->a;
        s->zabezpieczenie = k->b;
        s->dbm = k->c;
        s->mhz = k->d;
        s->dl = k->e;
        nowa_ma[k->obiekt] |= 1;
        return;
    }
    if (k->typ == K1_KOM_SIEC_WIFI_NAZWA) {
        const int32_t p[5] = { k->a, k->b, k->c, k->d, k->e };
        k1_wifi_nazwa_z_pol(p, (int)(k->obiekt & 1u), nowa[k->obiekt / 2].nazwa);
        nowa_ma[k->obiekt / 2] |= 2 << (k->obiekt & 1u);
        return;
    }
    for (i = 0; i < n; i++)
        dobra &= nowa_ma[i] == 7 && k1_wifi_nazwa_dobra(nowa[i].nazwa, nowa[i].dl);
    if (k->obiekt != (uint32_t)karta.nr || karta.stan != K1_WIFI_WLACZONE || !dobra) {
        if (!dobra)
            k1_log(TAG, "wifi: odrzucono listę sieci od usługi sieci");
    } else if (n != n_listy || memcmp(lista, nowa, sizeof nowa[0] * (size_t)n) != 0 || k->c != polaczenie ||
               k->d != indeks || k->e != zapamietane) {
        memcpy(lista, nowa, sizeof nowa[0] * (size_t)n);
        zmiana_listy(n);
        polaczenie = k->c;
        indeks = k->d;
        zapamietane = k->e;
        siec_zmiana(); /* the icon: the bars of the connected network */
    }
    memset(nowa, 0, sizeof nowa);
    memset(nowa_ma, 0, sizeof nowa_ma);
}

/* The Wi-Fi card for the list of cards in Ustawienia → Sieć (siec_stan.c): 1 when there is one. */
int wifi_karty(struct siec_karta *t)
{
    if (karta.nr == 0)
        return 0;
    memset(t, 0, sizeof *t);
    t->id = karta.id;
    t->rodzaj = K1_SIEC_WIFI;
    t->flagi = K1_SIEC_KF_STEROWNIK | K1_SIEC_KF_AKTYWNA | (karta.usb ? K1_SIEC_KF_USB : 0);
    snprintf(t->slot, sizeof t->slot, "%s", karta.slot);
    return 1;
}

void wifi_nowy_kanal_ustawien(void)
{
    ust_nowe = 1;
}

/* WIFI_STAN and the list to Ustawienia when something changed: 0 sent (or nothing to send), -1 the channel is full. */
int wifi_wyslij(void)
{
    struct k1_komunikat k;
    int i, n = karta.nr != 0 && karta.stan == K1_WIFI_WLACZONE ? n_listy : 0;
    if (!ust_nowe || ustaw_kanal < 0)
        return 0;
    k = k1_komunikat_nowy(K1_KOM_WIFI_STAN, 0, wifi_stan(), n, szukam, 0, 0);
    if (k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) != 0)
        return -1;
    k = k1_komunikat_nowy(K1_KOM_WIFI_POLACZENIE, 0, n > 0 ? polaczenie : 0, n > 0 ? indeks : -1, n > 0 ? zapamietane : 0,
                          0, 0);
    if (k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) != 0)
        return -1;
    for (i = 0; i < n; i++) {
        int32_t p[5];
        int czesc;
        k = k1_komunikat_nowy(K1_KOM_WIFI_SIEC, (uint32_t)i, lista[i].poziom, lista[i].zabezpieczenie, lista[i].dbm,
                              lista[i].mhz, lista[i].dl);
        if (k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) != 0)
            return -1;
        for (czesc = 0; czesc < 2; czesc++) {
            k1_wifi_nazwa_do_pol(lista[i].nazwa, czesc, p);
            k = k1_komunikat_nowy(K1_KOM_WIFI_NAZWA, (uint32_t)(2 * i + czesc), p[0], p[1], p[2], p[3], p[4]);
            if (k1_kanal_wyslij(ustaw_kanal, &k, sizeof k, -1) != 0)
                return -1;
        }
    }
    ust_nowe = 0;
    return 0;
}

/* The switch in Ustawienia. On also while a cable works: the person's own choice stands until the cable is out. */
void wifi_przelacz(int wlacz)
{
    if (karta.nr == 0 || karta.stan == K1_WIFI_PRZELACZNIK)
        return;
    mimo_kabla = wlacz;
    odpoczywa = 0;
    wifi_radio_ustaw(karta.rfkill, wlacz, 1);
    wifi_przejrzyj();
}

/* Ustawienia's requests (fd 4, both ways since 0.9.1): WIFI_WLACZ, WIFI_SZUKAJ; since 0.10.0 step 5 also the sessions
 * of the zones (strefy_ust.c). */
void obsluz_ustawienia(void)
{
    int i;
    for (i = 0; i < 8 && ustaw_kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(ustaw_kanal, K1_UID_USTAWIENIA, K1_KIER_DO_NADZORCY, &k, NULL);
        double t = k1_teraz();
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(ustaw_kanal);
            ustaw_kanal = -1;
            return;
        }
        if (w == K1_ODB_JEST && (k.typ == K1_KOM_STREFA_TRWALOSC || k.typ == K1_KOM_STREFA_NAZWA ||
                                 k.typ == K1_KOM_STREFA_WYCZYSC || k.typ == K1_KOM_STREFA_GRAFIKA)) {
            /* 0.10.0 step 5: Przeglądarka (strefy_ust.c); 0.10.9 step 6: fast graphics */
            sesje_prosba(&k, 0);
            continue;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_ENERGIA_USTAW) {
            energia_ustaw_prosba(k.a, k.b); /* ADR 0096: Bateria → Zasilanie */
            continue;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_SIEC_SZUKAJ) {
            karta_ratunek_prosba(); /* #123: a network card that does not answer */
            continue;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_URUCHOM_STREFE && k.c == K1_STREFA_USUN) {
            sklep_prosba(k.a, k.c, 0, k.d); /* 0.14.0 step 2b: Aplikacje → "Ze Sklepu" → "Usuń" (sklep_obrazy.c) */
            continue;
        }
        if (w != K1_ODB_JEST || (k.typ != K1_KOM_WIFI_WLACZ && k.typ != K1_KOM_WIFI_SZUKAJ)) {
            k1_log(TAG, "odrzucono prośbę Ustawień");
            continue;
        }
        if (k.typ == K1_KOM_WIFI_WLACZ) {
            wifi_przelacz(k.a);
            wifi_radio_zmienione(k.a); /* siec remembers it (0.9.1 step 2) */
        } else if (!szukam && t - ostatnia_prosba >= SZUKAJ_NA_PROSBE) { /* one in progress is new enough */
            ostatnia_prosba = t;
            nastepne = 0;
            na_prosbe = 1;
            wifi_czas(t);
        }
    }
}
