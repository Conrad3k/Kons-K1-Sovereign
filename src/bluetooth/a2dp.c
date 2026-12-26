/* K1 bluetooth — headphones and speakers (the profile A2DP): the talk (avdtp.h) on one channel, the music on a second one, in
 * packets of RTP with a few frames of SBC each. One pair at a time: the sound of K1 goes to one place. */
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "avdtp.h"
#include "bajty.h"
#include "k1_log.h"
#include "k1_teraz.h"
#include "sbc.h"
#include "usluga.h"

#define PIERWSZE_S 2.0      /* the headphones came by themselves: they have this long to lead */
#define KANAL_S 10.0        /* the channel for the music, when they open it */
#define RTP 13              /* the header of RTP and the number of frames */
#define RAMEK_MAKS 15       /* 4 bits */
#define OMTU_MAKS 1024

static struct {
    int zajety;
    struct k1_bt_adres adr;
    int sygn, muz;          /* the talk, the music; -1 */
    int w_drodze;           /* 1: the talk, 2: the music asked for */
    struct avdtp a;
    double termin;          /* an answer, a channel due; 0: nothing */
    double prowadz;         /* when K1 takes the lead; 0 */
    int gra;                /* there is something to play */
    int gotowe;             /* said to urzadzenia.c and glosnik.c */
    int omtu;
    uint16_t nr;
    uint32_t czas;
    unsigned long zgubione;
} s = { .sygn = -1, .muz = -1 };

static void dalej(void);

static void gotowe(int tak)
{
    struct urz *u = urz_znajdz(&s.adr);
    if (s.gotowe == tak)
        return;
    s.gotowe = tak;
    if (!tak && s.zgubione > 0)
        k1_log(TAG, "słuchawki: pakiety bez miejsca w radiu: %lu", s.zgubione);
    s.zgubione = 0;
    glosnik_wlacz(tak);
    if (u != NULL)
        urz_dziala(u, tak);
}

static void zamknij(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

static void koniec(int wynik)
{
    struct urz *u = urz_znajdz(&s.adr);
    if (!s.zajety)
        return;
    pol_przerwij(&s.adr);
    gotowe(0);
    zamknij(&s.muz);
    zamknij(&s.sygn);
    s.zajety = s.w_drodze = s.gra = 0;
    s.termin = s.prowadz = 0;
    if (u != NULL && u->robi == ROBI_LACZY)
        urz_koniec_robi(u, wynik);
}

void a2dp_rozlacz(const struct k1_bt_adres *a)
{
    if (s.zajety && k1_bt_adres_rowny(&s.adr, a))
        koniec(K1_BT_W_NIC);
}

static void nowy(const struct k1_bt_adres *a)
{
    s.zajety = 1;
    s.adr = *a;
    s.gra = s.w_drodze = 0;
    s.termin = s.prowadz = 0;
    s.nr = 0;
    s.czas = 0;
    avdtp_start(&s.a);
}

static void kanal_jest(const struct k1_bt_adres *a, int psm, int fd, int blad);

static int popros(int ktory)
{
    if (pol_otworz(&s.adr, K1_BT_PSM_AVDTP, kanal_jest) != 0)
        return -1;
    s.w_drodze = ktory;
    return 0;
}

/* The channel for the music: how much a packet may hold is the headphones' word. */
static void muzyka(int fd)
{
    uint8_t opcje[32]; /* struct l2cap_options: omtu first */
    socklen_t n = sizeof opcje;
    s.muz = fd;
    s.termin = 0;
    s.omtu = 672;
    memset(opcje, 0, sizeof opcje);
    if (getsockopt(fd, K1_BT_SOL_L2CAP, K1_BT_L2CAP_OPTIONS, opcje, &n) == 0 && n >= 2)
        s.omtu = le16(opcje) < OMTU_MAKS ? le16(opcje) : OMTU_MAKS;
    avdtp_kanal_jest(&s.a);
    k1_log(TAG, "słuchawki gotowe (SBC, pula %d, ramek w pakiecie %d)", s.a.pula,
           (s.omtu - RTP) / (int)sbc_dlugosc(s.a.pula));
    gotowe(1);
}

static void kanal_jest(const struct k1_bt_adres *a, int psm, int fd, int blad)
{
    int ktory = s.w_drodze;
    (void)psm;
    if (!s.zajety || !k1_bt_adres_rowny(&s.adr, a) || ktory == 0 || (ktory == 1 ? s.sygn : s.muz) >= 0) {
        if (fd >= 0)
            close(fd);
        return;
    }
    s.w_drodze = 0;
    if (fd < 0) {
        k1_log(TAG, "słuchawki: %s", strerror(blad));
        koniec(K1_BT_W_BRAK_ODPOWIEDZI);
        return;
    }
    if (ktory == 1) {
        s.sygn = fd;
        avdtp_prowadz(&s.a);
    } else {
        muzyka(fd);
    }
    dalej();
}

/* After anything that may have changed the talk: what follows from its state, then the next command. */
static void dalej(void)
{
    uint8_t b[AVDTP_PAKIET_MAKS];
    size_t n;
    if (!s.zajety || s.sygn < 0)
        return;
    if (s.a.stan == AVDTP_ZLE) {
        k1_log(TAG, "słuchawki nie przyjęły dźwięku K1 (SBC 48 kHz)");
        koniec(K1_BT_W_NIEOBSLUGIWANE);
        return;
    }
    if (s.a.stan == AVDTP_WOLNY && s.muz >= 0) { /* they closed the stream: from the start, when they do not lead */
        gotowe(0);
        zamknij(&s.muz);
        s.prowadz = k1_teraz() + PIERWSZE_S;
    }
    if (s.a.stan >= AVDTP_OTWIERA && s.muz < 0 && !s.w_drodze) {
        if (!s.a.prowadzi)
            s.termin = s.termin > 0 ? s.termin : k1_teraz() + KANAL_S;
        else if (popros(2) != 0) {
            koniec(K1_BT_W_BLAD);
            return;
        }
    }
    avdtp_graj(&s.a, s.gra && s.muz >= 0);
    n = avdtp_wyslij(&s.a, b);
    if (n == 0)
        return;
    if (pol_wyslij(s.sygn, b, n) != 1) {
        koniec(K1_BT_W_BLAD);
        return;
    }
    s.termin = k1_teraz() + AVDTP_ODPOWIEDZ_S;
}

void a2dp_polacz(struct urz *u)
{
    if (s.zajety && k1_bt_adres_rowny(&s.adr, &u->adr) && (s.sygn >= 0 || s.w_drodze))
        return;
    koniec(K1_BT_W_NIC);
    nowy(&u->adr);
    if (popros(1) != 0)
        koniec(K1_BT_W_BLAD);
}

void a2dp_przychodzi(struct urz *u, int fd)
{
    if (s.zajety && !k1_bt_adres_rowny(&s.adr, &u->adr)) { /* others play: these wait for "Połącz" */
        close(fd);
        return;
    }
    if (s.zajety && s.sygn >= 0) {
        if (s.a.stan >= AVDTP_OTWIERA && s.a.stan != AVDTP_ZLE && s.muz < 0 && !s.w_drodze) {
            muzyka(fd);
            dalej();
        } else {
            close(fd);
        }
        return;
    }
    if (s.zajety) /* both called at once: theirs came first */
        pol_przerwij(&s.adr);
    nowy(&u->adr);
    s.sygn = fd;
    s.prowadz = k1_teraz() + PIERWSZE_S;
}

int a2dp_poll(struct pollfd *p)
{
    p[0] = (struct pollfd){ s.sygn, POLLIN, 0 };
    p[1] = (struct pollfd){ s.muz, POLLIN, 0 };
    return 2;
}

void a2dp_obsluz(const struct pollfd *p)
{
    uint8_t b[OMTU_MAKS], odp[AVDTP_PAKIET_MAKS];
    if (s.muz >= 0 && p[1].fd == s.muz && p[1].revents && pol_odbierz(s.muz, b, sizeof b) < 0) {
        gotowe(0);
        zamknij(&s.muz);
        if (s.a.stan != AVDTP_WOLNY) { /* the talk may go on: the stream anew */
            avdtp_start(&s.a);
            s.prowadz = k1_teraz() + PIERWSZE_S;
        }
    }
    for (int i = 0; i < 8 && s.sygn >= 0 && p[0].fd == s.sygn && p[0].revents; i++) {
        size_t n_odp = 0;
        int n = pol_odbierz(s.sygn, b, sizeof b);
        if (n == 0)
            return;
        if (n < 0 || avdtp_odbierz(&s.a, b, (size_t)n, odp, &n_odp) != 0 ||
            (n_odp > 0 && pol_wyslij(s.sygn, odp, n_odp) != 1)) {
            koniec(K1_BT_W_BRAK_ODPOWIEDZI);
            return;
        }
        if (s.a.czeka_na == 0 && s.a.stan != AVDTP_OTWIERA)
            s.termin = 0;
        dalej();
    }
}

double a2dp_czas(double t)
{
    if (!s.zajety)
        return 0;
    if (s.termin > 0 && t >= s.termin) {
        k1_log(TAG, "słuchawki nie odpowiadają");
        koniec(K1_BT_W_BRAK_ODPOWIEDZI);
        return 0;
    }
    if (s.prowadz > 0 && t >= s.prowadz) {
        s.prowadz = 0;
        if (s.a.stan == AVDTP_WOLNY) {
            avdtp_prowadz(&s.a);
            dalej();
        }
    }
    return s.termin > 0 && (s.prowadz <= 0 || s.termin < s.prowadz) ? s.termin : s.prowadz;
}

void a2dp_dzwiek(int gra)
{
    s.gra = gra;
    dalej();
}

int a2dp_pula(void)
{
    return s.a.pula;
}

int a2dp_miejsce(void)
{
    int n;
    if (s.muz < 0 || s.a.stan != AVDTP_GRA)
        return 0;
    n = (s.omtu - RTP) / (int)sbc_dlugosc(s.a.pula);
    return n > RAMEK_MAKS ? RAMEK_MAKS : n;
}

void a2dp_pakiet(const uint8_t *ramki, size_t n, int ile)
{
    uint8_t b[OMTU_MAKS];
    int r;
    if (s.muz < 0 || n > sizeof b - RTP)
        return;
    b[0] = 0x80; /* RTP 2 */
    b[1] = 96;   /* a kind agreed on by the two sides */
    do_be16(b + 2, s.nr);
    do_be16(b + 4, s.czas >> 16);
    do_be16(b + 6, s.czas & 0xFFFF);
    do_be16(b + 8, 0);
    do_be16(b + 10, 1); /* the one source */
    b[12] = (uint8_t)ile;
    memcpy(b + RTP, ramki, n);
    s.czas += (uint32_t)(ile * SBC_PROBKI);
    r = pol_wyslij(s.muz, b, RTP + n);
    if (r == 1)
        s.nr++;
    else if (r == 0)
        s.zgubione++; /* the radio is full: the sound goes on, late sound helps nobody */
}
