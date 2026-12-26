/* K1 przybornik — a client of the Bluetooth service: see k1_bt_klient.h. */
#include "k1_bt_klient.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "k1_jezyk.h"
#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_odbior.h"
#include "k1_uslugi.h"
#include "k1_wifi.h"

static void wyslij(struct k1_btk *k, struct k1_komunikat m)
{
    if (k->fd >= 0 && k1_kanal_wyslij(k->fd, &m, sizeof m, -1) != 0 && errno != EPIPE) /* it ended: a new one comes */
        k1_log(k->tag, "bluetooth: wysłanie nieudane: %s", strerror(errno));
}

static void od_nowa(struct k1_btk *k)
{
    memset(&k->l, 0, sizeof k->l);
    memset(&k->pytanie, 0, sizeof k->pytanie);
    k->czeka = -1;
}

void k1_btk_kanal(struct k1_btk *k, int fd)
{
    int nowy = fcntl(fd, F_DUPFD_CLOEXEC, 0);
    if (nowy < 0 || fcntl(nowy, F_SETFL, O_NONBLOCK) != 0) {
        if (nowy >= 0)
            close(nowy);
        return;
    }
    if (k->fd >= 0)
        close(k->fd);
    k->fd = nowy;
    od_nowa(k);
    k1_log(k->tag, "bluetooth: kanał do usługi");
    if (k->chce_szukac)
        wyslij(k, k1_komunikat_nowy(K1_KOM_BT_USTAW, 0, K1_BT_CO_SZUKAJ, 1, 0, 0, 0));
}

/* The next message of the list; 1: it is whole now. */
static int lista(struct k1_btk *k, const struct k1_komunikat *m)
{
    struct k1_btk_lista *l = &k->nowa;
    struct k1_btk_urz *u;
    int po_kolei = 3 * l->n - k->czeka; /* which one should come: a device, the two parts of its name */
    if (m->typ == K1_KOM_BT_STAN) {
        memset(l, 0, sizeof *l);
        l->stan = m->a, l->szuka = m->b, l->n = m->c, l->polaczone = m->d;
        k->czeka = 3 * l->n;
    } else {
        if (k->czeka <= 0 || po_kolei / 3 >= K1_BT_LISTA_MAKS ||
            (m->typ == K1_KOM_BT_URZADZENIE ? po_kolei % 3 != 0 || (int)m->obiekt != po_kolei / 3
                                            : (int)m->obiekt != po_kolei / 3 * 2 + po_kolei % 3 - 1)) {
            k->czeka = -1; /* out of order: the next list is whole again */
            return 0;
        }
        u = &l->u[po_kolei / 3];
        if (m->typ == K1_KOM_BT_URZADZENIE) {
            (void)k1_bt_adres_z_pol(m->a, m->b, &u->adr); /* checked: k1_komunikat_sprawdz */
            u->rodzaj = m->c, u->bity = m->d & K1_BT_U_BITY, u->wynik = m->d >> 8, u->bateria = m->e;
        } else {
            const int32_t p[5] = { m->a, m->b, m->c, m->d, m->e };
            uint8_t t[K1_WIFI_NAZWA_MAKS];
            memcpy(t, u->nazwa, sizeof t);
            k1_wifi_nazwa_z_pol(p, po_kolei % 3 - 1, t);
            memcpy(u->nazwa, t, sizeof t);
            if (po_kolei % 3 == 2 && u->nazwa[0] != '\0' && !k1_wifi_nazwa_dobra((const uint8_t *)u->nazwa, (int)strlen(u->nazwa)))
                memset(u->nazwa, 0, sizeof u->nazwa); /* not a name to show: what it is instead */
        }
        k->czeka--;
    }
    if (k->czeka != 0)
        return 0;
    k->czeka = -1;
    k->l = *l;
    return 1;
}

static void pytanie(struct k1_btk *k, const struct k1_komunikat *m)
{
    memset(&k->pytanie, 0, sizeof k->pytanie);
    if (m->c == K1_BT_P_KONIEC)
        return;
    k->pytanie.nr = m->obiekt;
    (void)k1_bt_adres_z_pol(m->a, m->b, &k->pytanie.adr);
    k->pytanie.co = m->c, k->pytanie.kod = m->d, k->pytanie.wpisane = m->e;
}

int k1_btk_odbierz(struct k1_btk *k)
{
    int co = 0;
    for (int i = 0; i < 2 * (3 * K1_BT_LISTA_MAKS + 1) && k->fd >= 0; i++) {
        struct k1_komunikat m;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(k->fd, K1_UID_BLUETOOTH, K1_KIER_OD_BLUETOOTH, &m, NULL);
        if (w == K1_ODB_PUSTO)
            break;
        if (w == K1_ODB_KONIEC) {
            close(k->fd);
            k->fd = -1;
            od_nowa(k);
            k1_log(k->tag, "bluetooth: kanał zamknięty");
            return co | K1_BTK_KONIEC | K1_BTK_LISTA | K1_BTK_PYTANIE;
        }
        if (w != K1_ODB_JEST)
            continue;
        if (m.typ == K1_KOM_BT_PYTANIE) {
            pytanie(k, &m);
            co |= K1_BTK_PYTANIE;
        } else if (lista(k, &m)) {
            co |= K1_BTK_LISTA;
        }
    }
    return co;
}

void k1_btk_wlacz(struct k1_btk *k, int tak)
{
    wyslij(k, k1_komunikat_nowy(K1_KOM_BT_USTAW, 0, K1_BT_CO_WLACZ, tak != 0, 0, 0, 0));
}

void k1_btk_szukaj(struct k1_btk *k, int tak)
{
    if (k->chce_szukac == (tak != 0))
        return;
    k->chce_szukac = tak != 0;
    wyslij(k, k1_komunikat_nowy(K1_KOM_BT_USTAW, 0, K1_BT_CO_SZUKAJ, tak != 0, 0, 0, 0));
}

void k1_btk_dzialaj(struct k1_btk *k, const struct k1_bt_adres *a, int co)
{
    int32_t a1, a2;
    k1_bt_adres_do_pol(a, &a1, &a2);
    wyslij(k, k1_komunikat_nowy(K1_KOM_BT_DZIALAJ, 0, a1, a2, co, 0, 0));
}

void k1_btk_odpowiedz(struct k1_btk *k, int tak)
{
    if (k->pytanie.nr != 0)
        wyslij(k, k1_komunikat_nowy(K1_KOM_BT_ODPOWIEDZ, k->pytanie.nr, tak != 0, 0, 0, 0, 0));
}

int k1_btk_jest(const struct k1_btk *k)
{
    return k->l.stan != K1_BT_SZUKA;
}

const struct k1_btk_urz *k1_btk_znajdz(const struct k1_btk *k, const struct k1_bt_adres *a)
{
    for (int i = 0; i < k->l.n; i++)
        if (k1_bt_adres_rowny(&k->l.u[i].adr, a))
            return &k->l.u[i];
    return NULL;
}

const char *k1_btk_nazwa(const struct k1_btk_urz *u)
{
    static const char *const rodzaje[] = { TS("Urządzenie"), TS("Klawiatura"), TS("Mysz"), TS("Słuchawki"), TS("Głośnik"),
                                           TS("Telefon"), TS("Komputer") };
    _Static_assert(sizeof rodzaje / sizeof rodzaje[0] == K1_BT_R_MAKS + 1, "rodzaje urządzeń");
    return u->nazwa[0] != '\0' ? u->nazwa : k1_t(rodzaje[u->rodzaj]);
}

enum k1_ikona k1_btk_ikona(int rodzaj)
{
    static const enum k1_ikona ikony[] = { K1_IK_BLUETOOTH, K1_IK_KLAWIATURA, K1_IK_MYSZ, K1_IK_SLUCHAWKI, K1_IK_GLOSNIK,
                                           K1_IK_BLUETOOTH, K1_IK_EKRAN };
    return rodzaj >= 0 && rodzaj <= K1_BT_R_MAKS ? ikony[rodzaj] : K1_IK_BLUETOOTH;
}

void k1_btk_stan(const struct k1_btk *k, char *buf, size_t n)
{
    static const char *const stany[] = { TS("Nie znaleziono karty Bluetooth"), TS("Wyłączony"), TS("Włączam…"),
                                         TS("Włączony, nic nie jest połączone"), TS("Wyłączony przełącznikiem w komputerze"),
                                         TS("Karta Bluetooth nie odpowiada") };
    _Static_assert(sizeof stany / sizeof stany[0] == K1_BT_STAN_MAKS + 1, "stany radia");
    if (k->l.stan == K1_BT_WLACZONY && k->l.polaczone > 0)
        snprintf(buf, n, T("Połączone urządzenia: %d"), k->l.polaczone);
    else
        snprintf(buf, n, "%s", k1_t(stany[k->l.stan]));
}

const char *k1_btk_wynik(int wynik)
{
    static const char *const wyniki[] = { "", TS("Nie odpowiada. Włącz je i przysuń bliżej."), TS("Zły kod. Spróbuj jeszcze raz."),
                                          TS("Urządzenie odmówiło."), TS("K1 nie obsługuje jeszcze tego urządzenia."),
                                          TS("Nie udało się. Spróbuj jeszcze raz.") };
    _Static_assert(sizeof wyniki / sizeof wyniki[0] == K1_BT_W_MAKS + 1, "wyniki");
    return wynik >= 1 && wynik <= K1_BT_W_MAKS ? k1_t(wyniki[wynik]) : "";
}
