/* K1 bluetooth — the remembered devices in skarbiec (fd 4, KANAL_SKARBCA: profile 33 = the owner of the object). While the
 * vault waits for its password the service asks again every PONOW s and the adapter waits (karta.c): the keys of the devices
 * are in there. Without skarbiec (a start without the vault) devices are remembered until power off. Every change is written
 * at once. The keys never go to the log. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_memfd.h"
#include "k1_odbior.h"
#include "k1_skarb_klient.h"
#include "k1_teraz.h"
#include "k1_wymaz.h"
#include "usluga.h"

#define PONOW 2.0

static struct pamiec pam;
static uint8_t bufor[PAM_MAKS];
static int jest = -1, wczytana; /* jest: fd 4 is open (-1: not checked yet) */
static double ponow;

struct pamiec *skarb_pamiec(void)
{
    return wczytana ? &pam : NULL;
}

static void czytaj(void)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKARB_CZYTAJ, K1_OB_BLUETOOTH, 0, 0, 0, 0, 0);
    if (k1_kanal_wyslij(FD_SKARB, &k, sizeof k, -1) != 0)
        jest = 0;
}

void skarb_zapisz(void)
{
    size_t n = pam_buduj(&pam, bufor);
    if (jest > 0 && k1_skarb_zapisz(FD_SKARB, K1_OB_BLUETOOTH, bufor, n) != 0)
        k1_log(TAG, "zapis urządzeń do skarbca nie wysłany");
    k1_wymaz(bufor, sizeof bufor);
}

static void gotowa(void)
{
    if (wczytana)
        return;
    wczytana = 1;
    k1_log(TAG, "zapamiętane urządzenia: %d%s", pam.n, pam.wlaczony ? "" : ", Bluetooth wyłączony");
    karta_pamiec_jest();
}

int skarb_poll(struct pollfd *p)
{
    if (jest < 0) { /* the first time: is there a channel to skarbiec? */
        jest = fcntl(FD_SKARB, F_GETFD) >= 0;
        pam_pusta(&pam);
        if (jest)
            czytaj();
        else
            gotowa();
    }
    p[0] = (struct pollfd){ jest > 0 ? FD_SKARB : -1, POLLIN, 0 };
    return 1;
}

static void dane(const struct k1_komunikat *k, int fd)
{
    if (k->a < 0 || (size_t)k->a > sizeof bufor || k1_memfd_czytaj(fd, bufor, (size_t)k->a) != 0 ||
        pam_czytaj(bufor, (size_t)k->a, &pam) != 0)
        k1_log(TAG, "zapamiętane urządzenia w złym formacie — zaczynam od zera");
    k1_wymaz(bufor, sizeof bufor);
    gotowa();
}

void skarb_obsluz(const struct pollfd *p)
{
    for (int i = 0; i < 8 && jest > 0 && p[0].fd == FD_SKARB && p[0].revents; i++) {
        struct k1_komunikat k;
        int fd = -1;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(FD_SKARB, K1_UID_SKARBIEC, K1_KIER_OD_SKARBCA, &k, &fd);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            jest = 0;
            gotowa();
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_SKARB_DANE && k.obiekt == K1_OB_BLUETOOTH && !wczytana && fd >= 0) {
            dane(&k, fd);
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_SKARB_WYNIK && k.a == K1_KOM_SKARB_CZYTAJ && !wczytana) {
            if (k.c == K1_SKARB_ZABLOKOWANY)
                ponow = k1_teraz() + PONOW; /* the vault waits for its password */
            else
                gotowa(); /* nothing remembered yet */
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_SKARB_WYNIK && k.a == K1_KOM_SKARB_ZAPISZ && k.b < 0) {
            k1_log(TAG, "skarbiec nie zapisał urządzeń (%d)", k.b);
        }
        if (fd >= 0)
            close(fd);
    }
}

double skarb_czas(double t)
{
    if (wczytana || ponow <= 0)
        return 0;
    if (t >= ponow) {
        ponow = 0;
        czytaj();
    }
    return ponow;
}
