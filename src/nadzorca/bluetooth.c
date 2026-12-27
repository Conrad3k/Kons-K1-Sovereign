/* K1 nadzorca — Bluetooth (0.31.5, ADR 0127): what the service `bluetooth` cannot open by itself. Part of nadzorca.
 *
 *  - The kernel's sockets: the control of the adapter (the management interface: pairing, looking around, the keys — the
 *    commands themselves are the service's), the listening sockets for a device that comes by itself (K1_BT_NASLUCHY:
 *    a keyboard, headphones), a connection to a device on request (BT_PROSBA: only the channels of k1_bt_psm_dobry). Each
 *    but the list of services only encrypted with the key of a pairing (BT_SECURITY_MEDIUM), set here: the service has no
 *    setsockopt.
 *  - /dev/uhid on request: a keyboard or a mouse made by the service becomes an input device as if plugged in. No question
 *    as for one on USB (wejscia.c): the owner paired it.
 *  - The soft switches of the computer's radio off, when the user turns Bluetooth on (BT_PROSBA RADIO).
 *  - The clients (K1_BT_KLIENCI): a channel for gui and Ustawienia, as those of the sound service (dzwiek.c); and the
 *    service's own channel to the sound service, for headphones.
 * nadzorca reads nothing that came through the air. */
#include "nadzorca.h"

#include <linux/rfkill.h>

#include "k1_bt.h"
#include "k1_dzwiek.h"

#define PONOW_S 5.0 /* the control socket again (a kernel without Bluetooth: the test of an old kernel) */

int bt_kanal = -1; /* our end of the service's fd 3 */
static int gniazda_wyslane, gui_wyslano, ustawienia_wyslano, dzwiek_wyslano, bez_jadra;

void bt_nowy_kanal(void)
{
    gniazda_wyslane = gui_wyslano = ustawienia_wyslano = dzwiek_wyslano = 0;
}

void bt_nowy_gui(void)
{
    gui_wyslano = 0;
}

void bt_nowe_ustawienia(void)
{
    ustawienia_wyslano = 0;
}

/* Our message to the service with `fd` (closed here, -1: none): 0 when sent. */
static int daj(enum k1_komunikat_typ typ, uint32_t obiekt, int32_t a, int32_t b, int fd)
{
    struct k1_komunikat k = k1_komunikat_nowy(typ, obiekt, a, b, 0, 0, 0);
    int r = k1_kanal_wyslij(bt_kanal, &k, sizeof k, fd);
    if (fd >= 0)
        close(fd);
    return r;
}

/* An L2CAP socket for channel `psm` (K1_BT_PSM_ATT: the fixed one of Low Energy) with its security, bound to any adapter. */
static int gniazdo_l2cap(int32_t psm, int nasluch)
{
    struct k1_bt_sockaddr_l2 tu = { .rodzina = AF_BLUETOOTH, .psm = (uint16_t)(nasluch ? psm : 0) };
    struct k1_bt_ochrona o = { .poziom = psm == K1_BT_PSM_SDP ? K1_BT_OCHRONA_NISKA : K1_BT_OCHRONA_SREDNIA };
    int fd = socket(AF_BLUETOOTH, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, K1_BT_PROTO_L2CAP);
    if (psm == K1_BT_PSM_ATT) {
        tu.typ = K1_BT_ADR_LE_PUBLICZNY;
        tu.cid = K1_BT_CID_ATT;
    }
    if (fd >= 0 && (bind(fd, (const struct sockaddr *)&tu, sizeof tu) != 0 ||
                    setsockopt(fd, K1_BT_SOL_BLUETOOTH, K1_BT_SECURITY, &o, sizeof o) != 0)) {
        int e = errno;
        close(fd);
        errno = e;
        return -1;
    }
    return fd;
}

/* The control of the adapters and the listening sockets, once for each new service. */
static void daj_gniazda(void)
{
    static double ponow;
    struct k1_bt_sockaddr_hci s = { .rodzina = AF_BLUETOOTH, .karta = K1_BT_HCI_BEZ, .kanal = K1_BT_KANAL_STEROWANIA };
    int fd;
    if (k1_teraz() < ponow)
        return;
    fd = socket(AF_BLUETOOTH, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC, K1_BT_PROTO_HCI);
    if (fd < 0 || bind(fd, (const struct sockaddr *)&s, sizeof s) != 0) {
        if (!bez_jadra)
            k1_log(TAG, "bluetooth: sterowanie kartą: %s", strerror(errno));
        bez_jadra = 1;
        ponow = k1_teraz() + PONOW_S;
        if (fd >= 0)
            close(fd);
        return;
    }
    for (int i = 0; i < K1_BT_NASLUCHY; i++) {
        int32_t psm = k1_bt_nasluch_psm(i);
        int n = gniazdo_l2cap(psm, 1);
        if (n < 0 || listen(n, 4) != 0) {
            k1_log(TAG, "bluetooth: nasłuch kanału %d: %s", (int)psm, strerror(errno));
            if (n >= 0)
                close(n);
        } else if (daj(K1_KOM_BT_GNIAZDO, 0, K1_BT_GN_NASLUCH, psm, n) != 0) {
            break;
        }
    }
    gniazda_wyslane = daj(K1_KOM_BT_GNIAZDO, 0, K1_BT_GN_STEROWANIE, 0, fd) == 0;
}

/* BT_PROSBA POLACZENIE: a connection to a device, on its way (the service waits for it). */
static int polacz(const struct k1_komunikat *k)
{
    struct k1_bt_adres a;
    struct k1_bt_sockaddr_l2 tam = { .rodzina = AF_BLUETOOTH };
    int fd;
    if (k1_bt_adres_z_pol(k->c, k->d, &a) != 0 || !k1_bt_psm_dobry(k->b, a.typ)) {
        errno = EINVAL;
        return -1;
    }
    if ((fd = gniazdo_l2cap(k->b, 0)) < 0)
        return -1;
    memcpy(tam.adres, a.b, sizeof tam.adres);
    tam.typ = a.typ;
    tam.psm = (uint16_t)k->b;
    tam.cid = k->b == K1_BT_PSM_ATT ? K1_BT_CID_ATT : 0;
    if (connect(fd, (const struct sockaddr *)&tam, sizeof tam) != 0 && errno != EINPROGRESS && errno != EAGAIN) {
        int e = errno;
        close(fd);
        errno = e;
        return -1;
    }
    return fd;
}

/* The soft switches of every Bluetooth radio off (net/rfkill/core.c: RFKILL_OP_CHANGE_ALL) — another system, or the laptop's
 * key, may have left them on. A hard switch stays: the kernel says so to the service. */
static void radio(void)
{
    struct rfkill_event e = { .op = RFKILL_OP_CHANGE_ALL, .type = RFKILL_TYPE_BLUETOOTH, .soft = 0 };
    int fd = open(DEV "/rfkill", O_WRONLY | O_CLOEXEC);
    if (fd < 0 || write(fd, &e, sizeof e) != (ssize_t)sizeof e)
        k1_log(TAG, "bluetooth: przełącznik radia: %s", strerror(errno));
    if (fd >= 0)
        close(fd);
}

static void prosba(const struct k1_komunikat *k)
{
    int fd;
    if (k->a == K1_BT_GN_RADIO) {
        radio();
        return;
    }
    fd = k->a == K1_BT_GN_HID ? open(DEV "/uhid", O_RDWR | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW) : polacz(k);
    if (fd < 0) {
        int e = errno > 0 && errno < 4096 ? errno : EIO;
        if (k->a == K1_BT_GN_HID)
            k1_log(TAG, "bluetooth: /dev/uhid: %s", strerror(e));
        daj(K1_KOM_BT_ODMOWA, k->obiekt, k->a, e, -1);
        return;
    }
    daj(K1_KOM_BT_GNIAZDO, k->obiekt, k->a, k->a == K1_BT_GN_POLACZENIE ? k->b : 0, fd);
}

void obsluz_bluetooth(void)
{
    for (int i = 0; i < 8 && bt_kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(bt_kanal, K1_UID_BLUETOOTH, K1_KIER_DO_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(bt_kanal);
            bt_kanal = -1;
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_BT_PROSBA) {
            prosba(&k);
        } else {
            k1_log(TAG, "bluetooth: odrzucono prośbę usługi");
        }
    }
}

/* A new channel of client `rodzaj` with UID `uid`: the service gets its end, we return the client's; -1. */
static int kanal_klienta(int rodzaj, int uid)
{
    int para[2], tak = 1;
    if (bt_kanal < 0 || k1_kanal_utworz(para) != 0) /* para[0] checks its sender: the service's end */
        return -1;
    if (setsockopt(para[1], SOL_SOCKET, SO_PASSCRED, &tak, sizeof tak) != 0 ||
        daj(K1_KOM_BT_KLIENT, 0, rodzaj, uid, para[0]) != 0) {
        k1_log(TAG, "bluetooth: kanał klienta %s: %s", k1_bt_klient_nazwa(rodzaj), strerror(errno));
        close(para[1]);
        return -1;
    }
    return para[1];
}

int bt_dla_testu(int rodzaj)
{
    return kanal_klienta(rodzaj ? rodzaj : K1_BT_KLIENT_TEST, 0);
}

/* A client's channel in BT_KANAL on `kanal` (ours to it): 1 when sent; 0: the next loop tries again. */
static int dla_klienta(int kanal, int rodzaj)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_BT_KANAL, 0, 0, 0, 0, 0, 0);
    int fd = kanal >= 0 ? kanal_klienta(rodzaj, k1_bt_klient_uid(rodzaj)) : -1, r;
    if (fd < 0)
        return 0;
    r = k1_kanal_wyslij(kanal, &k, sizeof k, fd);
    close(fd);
    return r == 0;
}

/* Every loop: what a new service, gui or Ustawienia waits for. */
void bt_okresowe(void)
{
    if (bt_kanal < 0)
        return;
    if (!gniazda_wyslane)
        daj_gniazda();
    if (!gniazda_wyslane)
        return;
    if (!gui_wyslano)
        gui_wyslano = dla_klienta(bateria_kanal, K1_BT_KLIENT_GUI);
    if (!ustawienia_wyslano)
        ustawienia_wyslano = dla_klienta(ustaw_kanal, K1_BT_KLIENT_USTAWIENIA);
    if (!dzwiek_wyslano) {
        int fd = dzwiek_dla_bluetooth();
        dzwiek_wyslano = fd >= 0 && daj(K1_KOM_DZWIEK_KANAL, 0, 0, 0, fd) == 0;
    }
}

/* A new sound service: the channel to it again. */
void bt_nowy_dzwiek(void)
{
    dzwiek_wyslano = 0;
}
