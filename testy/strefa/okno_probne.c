/* K1 — the program of the test application from the Sklep (0.26.0, ADR 0097): a small window on Wayland, in the
 * application's own layer (scripts/zbuduj-obraz.sh) as a program of Debian's packages would be — gosc starts it from there
 * (K1_APL_STREFY: WARSTWA, ZWYKLY) in a whole session, with the compositor, scripts/test-sklep.sh opens it and closes it.
 * It speaks the wire protocol itself (no libwayland: one file, static): binds wl_compositor, wl_shm, xdg_wm_base and
 * wl_seat, shows a field of one colour as large as the compositor says, changes the colour at each click, answers pings
 * and ends when its window is closed. Its lines on standard error go to K1's log in the test zone only. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define LOG(...) (fprintf(stderr, "K1-OKNO: " __VA_ARGS__), fputc('\n', stderr))

/* Our objects by their numbers; from BUFORY on: a pool and a buffer for each size of the window. */
enum { DISPLAY = 1, REJESTR, KONIEC_SPISU, KOMPOZYTOR, SHM, WM, SEAT, POWIERZCHNIA, XDG, OKNO, WSKAZNIK, BUFORY };

static int gniazdo;
static uint32_t nastepny = BUFORY, bufor, szer, wys, klikniecia, *piksele;
static size_t rozmiar;

static _Noreturn void koniec(const char *powod, int kod)
{
    LOG("%s", powod);
    exit(kod);
}

/* One request: its object, its number and n words of arguments; fd ≥ 0 goes with it. */
static void prosba(uint32_t obiekt, uint32_t nr, const uint32_t *slowa, uint32_t n, int fd)
{
    uint32_t b[34] = { obiekt, (8 + 4 * n) << 16 | nr };
    struct iovec v = { b, 8 + 4 * (size_t)n };
    union {
        struct cmsghdr c;
        char b[CMSG_SPACE(sizeof(int))];
    } u = { .c = { .cmsg_len = CMSG_LEN(sizeof(int)), .cmsg_level = SOL_SOCKET, .cmsg_type = SCM_RIGHTS } };
    struct msghdr m = { .msg_iov = &v, .msg_iovlen = 1 };
    if (n > 32)
        koniec("za długa prośba", 1);
    memcpy(b + 2, slowa, 4 * n);
    if (fd >= 0) {
        memcpy(CMSG_DATA(&u.c), &fd, sizeof fd);
        m.msg_control = u.b;
        m.msg_controllen = sizeof u.b;
    }
    if (sendmsg(gniazdo, &m, MSG_NOSIGNAL) != (ssize_t)v.iov_len)
        koniec("kompozytor nie przyjął prośby", 1);
}
#define PROSBA(obiekt, nr, ...) \
    prosba(obiekt, nr, (const uint32_t[]){ __VA_ARGS__ }, sizeof((const uint32_t[]){ __VA_ARGS__ }) / 4, -1)

static void przywiaz(uint32_t nazwa, const char *interfejs, uint32_t id)
{
    uint32_t a[16] = { nazwa, (uint32_t)strlen(interfejs) + 1 }, n = 2 + (a[1] + 3) / 4;
    memcpy(a + 2, interfejs, a[1]);
    a[n++] = 1; /* version 1 of each is enough */
    a[n++] = id;
    prosba(REJESTR, 0, a, n, -1);
}

/* The window's field in one colour, by the number of clicks. */
static void maluj(void)
{
    static const uint32_t kolory[] = { 0xff6a8d8a, 0xffc96442, 0xff4a6fa5 };
    for (size_t i = 0; i < rozmiar / 4; i++)
        piksele[i] = kolory[klikniecia % 3];
    PROSBA(POWIERZCHNIA, 1, bufor, 0, 0);     /* attach */
    PROSBA(POWIERZCHNIA, 2, 0, 0, szer, wys); /* damage */
    prosba(POWIERZCHNIA, 6, NULL, 0, -1);     /* commit */
}

static void nowy_rozmiar(uint32_t w, uint32_t h)
{
    uint32_t pula = nastepny++;
    int fd = memfd_create("okno", MFD_CLOEXEC);
    if (piksele != NULL)
        munmap(piksele, rozmiar);
    rozmiar = (size_t)w * h * 4;
    if (fd < 0 || ftruncate(fd, (off_t)rozmiar) != 0 ||
        (piksele = mmap(NULL, rozmiar, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0)) == MAP_FAILED)
        koniec("brak pamięci na okno", 1);
    prosba(SHM, 0, (const uint32_t[]){ pula, (uint32_t)rozmiar }, 2, fd); /* create_pool */
    close(fd);
    bufor = nastepny++;
    PROSBA(pula, 0, bufor, 0, w, h, w * 4, 1); /* create_buffer: XRGB8888 */
    prosba(pula, 1, NULL, 0, -1);              /* the pool goes, the buffer keeps its memory */
    szer = w;
    wys = h;
    LOG("okno %ux%u", w, h);
}

static void z_rejestru(const uint32_t *a)
{
    static const struct { const char *nazwa; uint32_t id; } potrzebne[] = {
        { "wl_compositor", KOMPOZYTOR }, { "wl_shm", SHM }, { "xdg_wm_base", WM }, { "wl_seat", SEAT } };
    for (size_t i = 0; i < sizeof potrzebne / sizeof potrzebne[0]; i++)
        if (strcmp((const char *)(a + 2), potrzebne[i].nazwa) == 0)
            przywiaz(a[0], potrzebne[i].nazwa, potrzebne[i].id);
}

static void okno(void)
{
    static const char tytul[8] = "Okno K1"; /* with its end: two whole words */
    uint32_t t[3] = { sizeof tytul };
    memcpy(t + 1, tytul, sizeof tytul);
    PROSBA(KOMPOZYTOR, 0, POWIERZCHNIA);  /* create_surface */
    PROSBA(WM, 2, XDG, POWIERZCHNIA);     /* get_xdg_surface */
    PROSBA(XDG, 1, OKNO);                 /* get_toplevel */
    prosba(OKNO, 2, t, 3, -1);            /* set_title */
    PROSBA(SEAT, 0, WSKAZNIK);            /* get_pointer */
    prosba(POWIERZCHNIA, 6, NULL, 0, -1); /* commit: asks for the first size */
}

static void zdarzenie(uint32_t obiekt, uint32_t nr, const uint32_t *a)
{
    static uint32_t w, h;
    if (obiekt == DISPLAY && nr == 0)
        koniec("kompozytor zgłosił błąd", 1);
    if (obiekt == REJESTR && nr == 0)
        z_rejestru(a);
    if (obiekt == KONIEC_SPISU)
        okno();
    if (obiekt == WM && nr == 0)
        PROSBA(WM, 3, a[0]); /* ping → pong */
    if (obiekt == OKNO && nr == 0) {
        w = a[0] ? a[0] : 320;
        h = a[1] ? a[1] : 200;
    }
    if (obiekt == OKNO && nr == 1)
        koniec("zamknięte", 0);
    if (obiekt == XDG && nr == 0) {
        PROSBA(XDG, 4, a[0]); /* ack_configure */
        if (w != szer || h != wys) {
            uint32_t stary = bufor;
            nowy_rozmiar(w, h);
            maluj();
            if (stary != 0)
                prosba(stary, 0, NULL, 0, -1); /* wl_buffer.destroy */
        }
    }
    if (obiekt == WSKAZNIK && nr == 3 && a[3] == 1) { /* a button went down */
        LOG("kliknięcie %u", ++klikniecia);
        maluj();
    }
}

int main(void)
{
    static uint32_t b[4096];
    struct sockaddr_un adres = { .sun_family = AF_UNIX };
    const char *katalog = getenv("XDG_RUNTIME_DIR"), *nazwa = getenv("WAYLAND_DISPLAY");
    size_t ma = 0;
    if (katalog == NULL || nazwa == NULL)
        koniec("brak sesji Wayland", 1);
    snprintf(adres.sun_path, sizeof adres.sun_path, "%s/%s", katalog, nazwa);
    gniazdo = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (gniazdo < 0 || connect(gniazdo, (struct sockaddr *)&adres, sizeof adres) != 0)
        koniec("brak kompozytora", 1);
    PROSBA(DISPLAY, 1, REJESTR);      /* get_registry */
    PROSBA(DISPLAY, 0, KONIEC_SPISU); /* sync: every global was said */
    for (;;) {
        ssize_t n = read(gniazdo, (char *)b + ma, sizeof b - ma);
        size_t od = 0;
        if (n <= 0)
            koniec("kompozytor rozłączył", 1);
        ma += (size_t)n;
        while (ma - od >= 8 && ma - od >= b[od / 4 + 1] >> 16) {
            const uint32_t *z = b + od / 4;
            if ((z[1] >> 16) < 8 || (z[1] >> 16) % 4 != 0)
                koniec("złe zdarzenie", 1);
            zdarzenie(z[0], z[1] & 0xffff, z + 2);
            od += z[1] >> 16;
        }
        memmove(b, (char *)b + od, ma - od);
        ma -= od;
    }
}
