/* K1 gosc — the test zone as the agent of a browser's notifications (0.32.0, ADR 0128; scripts/test-powiadomienia.sh), on
 * the VMM's files port (frames: k1_pliki_strefy.h). TRYB_POWIAD, one thing after another, each when K1 has answered the
 * one before — so the script leads it by what it clicks:
 *   1 — said at once; clicked: 2, 3, 4, 5 at once (three of them fit on the screen)
 *   5 clicked: 6; 4 closed with its ×: 6 is taken back
 *   2, 3 closed ("Wyczyść"): 7, which finds K1 told to keep quiet; 7 closed (notifications switched off): 8, refused
 *   then hostile: a text with a control character, one too long, the number 0, an answer K1 never gave the zone the right
 *   to say (each: the VMM closes the port, the zone lives)
 *   a click in the zone's window: 40 at once (most refused); another: the machine ends.
 * Never a pause of its own: under emulated SVM the timer of an idle zone is sometimes lost (docs/PULAPKI.md). */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <linux/input.h>
#include <linux/vm_sockets.h>

#include "gosc.h"
#include "k1_pliki_strefy.h"

#define CZEKAJ_MS 600000
#define ZALEW 40
#define WEJSCIA 4

static int vs = -1;
static struct k1_ps_czytnik cz;
static uint8_t we[256];
static size_t we_n, we_od;

static int polacz(void)
{
    struct sockaddr_vm a = { .svm_family = AF_VSOCK, .svm_cid = VMADDR_CID_HOST, .svm_port = K1_PS_PORT };
    if (vs >= 0)
        close(vs);
    vs = socket(AF_VSOCK, SOCK_STREAM | SOCK_CLOEXEC, 0);
    memset(&cz, 0, sizeof cz);
    we_n = we_od = 0;
    if (vs < 0 || connect(vs, (struct sockaddr *)&a, sizeof a) != 0) {
        loguj("powiadomienia: port plików: %s", strerror(errno));
        return -1;
    }
    return 0;
}

/* A frame as it stands, also one K1 must refuse: type, 0, length, number, the bytes after it. */
static int surowa(uint8_t typ, uint32_t nr, const void *dane, uint32_t dl)
{
    uint8_t b[1024] = { typ, 0, 0, 0 };
    uint32_t n = dl + 4;
    memcpy(b + 4, &n, 4);
    memcpy(b + 8, &nr, 4);
    memcpy(b + 12, dane, dl);
    return write(vs, b, 12 + dl) == (ssize_t)(12 + dl) ? 0 : -1;
}

static int powiedz(uint32_t nr, const char *tytul, const char *tresc)
{
    char t[256];
    size_t a = strlen(tytul) + 1, d = strlen(tresc);
    memcpy(t, tytul, a);
    memcpy(t + a, tresc, d);
    return surowa(K1_PS_POWIAD, nr, t, (uint32_t)(a + d));
}

/* The next frame from K1 within ms: 1, 0 none in time, -1 the port closed (or a bad frame). */
static int czytaj(struct k1_ps_ramka *r, int ms)
{
    for (;;) {
        struct pollfd p = { vs, POLLIN, 0 };
        size_t u;
        ssize_t n;
        if (we_n > we_od) {
            int w = k1_ps_czytaj(&cz, we + we_od, we_n - we_od, &u, r);
            we_od += u;
            if (w != 0)
                return w;
        }
        if (poll(&p, 1, ms) <= 0)
            return 0;
        n = read(vs, we, sizeof we);
        if (n <= 0)
            return -1;
        we_n = (size_t)n, we_od = 0;
    }
}

/* K1's answer to notification nr (the others' come and are logged on the way). */
static int czekaj(uint32_t nr)
{
    struct k1_ps_ramka r;
    while (czytaj(&r, CZEKAJ_MS) > 0) {
        if (r.typ != K1_PS_POWIAD_ODP)
            continue;
        loguj("powiadomienia: %u %s", r.nr, r.wynik == K1_POWIAD_KLIK ? "kliknięte" : "zamknięte");
        if (r.nr == nr)
            return 0;
    }
    loguj("powiadomienia: %u — bez odpowiedzi", nr);
    return -1;
}

static int uczciwe(void)
{
    if (polacz() != 0 || powiedz(1, "Ola: Hej!", "Będziesz jutro na zajęciach? Weź notatki z wykładu o pamięci, "
                                                 "bo swoje zostawiłam w bibliotece.") != 0)
        return -1;
    loguj("powiadomienia: 1 wysłane");
    if (czekaj(1) != 0 || powiedz(2, "Drugie", "Krótka treść") != 0 || powiedz(3, "Trzecie, z długim tytułem, który nie "
        "mieści się w pigułce na ekranie", "") != 0 || powiedz(4, "Czwarte", "Treść") != 0 || powiedz(5, "Piąte", "Treść") != 0)
        return -1;
    loguj("powiadomienia: 2–5 wysłane");
    if (czekaj(5) != 0 || powiedz(6, "Szóste", "Zniknie samo") != 0)
        return -1;
    loguj("powiadomienia: 6 wysłane");
    if (czekaj(4) != 0 || surowa(K1_PS_POWIAD_KONIEC, 6, "", 0) != 0)
        return -1;
    loguj("powiadomienia: 6 wycofane");
    if (czekaj(2) != 0 || powiedz(7, "Siódme", "Po cichu") != 0) /* "Wyczyść": the newest first or the oldest — the last one here */
        return -1;
    loguj("powiadomienia: 7 wysłane");
    if (czekaj(7) != 0 || powiedz(8, "Ósme", "Wyłączone") != 0)
        return -1;
    return czekaj(8);
}

/* Until the user clicks in the zone's window. */
static void klikniecie(void)
{
    struct pollfd p[WEJSCIA];
    struct input_event e;
    char n[32];
    for (int i = 0; i < WEJSCIA; i++) {
        snprintf(n, sizeof n, "/dev/input/event%d", i);
        p[i] = (struct pollfd){ open(n, O_RDONLY | O_NONBLOCK | O_CLOEXEC), POLLIN, 0 };
    }
    for (int klik = 0; !klik && poll(p, WEJSCIA, CZEKAJ_MS) > 0;)
        for (int i = 0; i < WEJSCIA; i++)
            while (p[i].fd >= 0 && read(p[i].fd, &e, sizeof e) == (ssize_t)sizeof e)
                klik |= e.type == EV_KEY && e.code == BTN_LEFT && e.value == 1;
    for (int i = 0; i < WEJSCIA; i++)
        if (p[i].fd >= 0)
            close(p[i].fd);
}

static void zamknieta(const char *co)
{
    struct k1_ps_ramka r;
    int w;
    while ((w = czytaj(&r, 10000)) > 0)
        ;
    loguj("powiadomienia złe, %s: %s", co, w < 0 ? "port zamknięty" : "BŁĄD: port otwarty");
}

static void zle(void)
{
    static const char znak[] = "a\x1b[31m\0b";
    static char dlugi[900];
    memset(dlugi, 'x', sizeof dlugi);
    dlugi[100] = '\0';
    if (polacz() == 0 && surowa(K1_PS_POWIAD, 20, znak, sizeof znak - 1) == 0)
        zamknieta("znak sterujący");
    if (polacz() == 0 && surowa(K1_PS_POWIAD, 21, dlugi, sizeof dlugi) == 0)
        zamknieta("za długi tekst");
    if (polacz() == 0 && surowa(K1_PS_POWIAD, 0, "a\0b", 3) == 0)
        zamknieta("numer zero");
    if (polacz() == 0 && surowa(K1_PS_POWIAD_ODP, 1, "\1\0\0", 4) == 0)
        zamknieta("ramka K1 od strefy");
    klikniecie();
    if (polacz() != 0)
        return;
    for (uint32_t i = 0; i < ZALEW; i++)
        powiedz(200 + i, "Zalew", "x");
    if (surowa(K1_PS_POWIAD, 0, "a\0b", 3) == 0) /* the port closes after them all: K1 has read them */
        zamknieta("zalew");
    klikniecie();
}

void powiad_proba(void)
{
    if (uczciwe() == 0)
        loguj("powiadomienia: rozmowa skończona");
    zle();
}
