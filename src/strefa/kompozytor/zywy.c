/* K1 kompozytor — does the program still answer (0.28.5)? A program of documents is only asked to close by the X on K1's
 * frame (gosc's "popros": it may show its question about what is not saved), so one that hangs would never go. With the
 * question to close goes xdg_wm_base.ping to every program; a pong from any of them within CZEKAJ_MS means it answers,
 * none — "wisi" to gosc, and the VMM closes the machine as any other. Never asked at another time. */
#include "kompozytor.h"

#define CZEKAJ_MS 5000u
#define WM_PING 0 /* xdg_wm_base.ping */

static uint32_t serial, od_ms;
static int czeka;

void zywy_zapytaj(void)
{
    int n = 0;
    serial = kolejny_serial();
    for (unsigned i = 0; i < KLIENCI_MAKS; i++)
        for (unsigned j = 1; klienci[i] != NULL && j < OBIEKTY_MAKS; j++)
            if (klienci[i]->obiekty[j].typ == IF_WM_BASE) {
                zdarzenie(&klienci[i]->obiekty[j], WM_PING, "u", serial);
                n++;
            }
    czeka = n > 0;
    od_ms = teraz_ms();
}

void zywy_odpowiedz(uint32_t s)
{
    if (czeka && s == serial)
        czeka = 0;
}

int zywy_czekaj(void)
{
    uint32_t minelo = teraz_ms() - od_ms;
    return !czeka ? -1 : minelo >= CZEKAJ_MS ? 0 : (int)(CZEKAJ_MS - minelo);
}

void zywy_czas(void)
{
    if (zywy_czekaj() != 0)
        return;
    czeka = 0;
    kloguj("program nie odpowiada od %u s", CZEKAJ_MS / 1000u);
    zglos("wisi\n", 5);
}
