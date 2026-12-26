/* K1 — host tests: the Bluetooth service's simple formats (0.31.5, ADR 0127) — the kernel's management interface (mgmt.h),
 * what a device says about itself (eir.h), the remembered devices (pamiec.h) and the messages of its channels. */
#include <string.h>

#include "eir.h"
#include "k1_bt.h"
#include "k1_dzwiek.h"
#include "k1_komunikat.h"
#include "k1_test_host.h"
#include "k1_wifi.h"
#include "mgmt.h"
#include "pamiec.h"

static const struct k1_bt_adres KLAW = { { 1, 2, 3, 4, 5, 6 }, K1_BT_ADR_KLASYCZNY }, MYSZ = { { 9, 8, 7, 6, 5, 0xC4 }, 2 };

static int zdarzenie(uint16_t kod, const uint8_t *d, size_t n, struct mgmt_zdarzenie *z)
{
    static uint8_t b[512]; /* `z` points into it */
    const uint8_t nagl[] = { (uint8_t)kod, (uint8_t)(kod >> 8), 3, 0, (uint8_t)n, (uint8_t)(n >> 8) };
    memcpy(b, nagl, sizeof nagl);
    memcpy(b + MGMT_NAGLOWEK, d, n);
    return mgmt_czytaj(b, MGMT_NAGLOWEK + n, z);
}

static void t_mgmt(void)
{
    struct mgmt_zdarzenie z;
    struct mgmt_karta k;
    uint8_t b[300] = { 0 }, a[7];
    const uint8_t znaleziony[] = { 1, 2, 3, 4, 5, 6, 0, 0xC4, 1, 0, 0, 0, 3, 0, 2, 9, 'K' };
    const uint8_t kod[] = { 1, 2, 3, 4, 5, 6, 0, 0, 0x40, 0xE2, 1, 0 }; /* 123456 */
    const uint8_t za_duzy[] = { 1, 2, 3, 4, 5, 6, 0, 0, 0x40, 0x42, 0x0F, 0 }; /* 1000000 */
    EXPECT(mgmt_polecenie(b, MGMT_ZASIL, 3, "\1", 1) == 7 && memcmp(b, "\x05\0\x03\0\x01\0\x01", 7) == 0);
    mgmt_adres(a, &MYSZ);
    EXPECT(memcmp(a, "\x09\x08\x07\x06\x05\xC4\x02", 7) == 0);
    EXPECT(zdarzenie(MGMT_Z_ZNALEZIONE, znaleziony, sizeof znaleziony, &z) == 0 && z.karta == 3 && z.rssi == -60 && z.flagi == 1 &&
           z.ma_adres && k1_bt_adres_rowny(&z.adres, &KLAW) && z.dl == 3 && z.dane[2] == 'K');
    EXPECT(zdarzenie(MGMT_Z_ZNALEZIONE, znaleziony, sizeof znaleziony - 1, &z) == -1); /* the description cut off */
    EXPECT(zdarzenie(MGMT_Z_ZNALEZIONE, znaleziony, 12, &z) == -1);
    EXPECT(zdarzenie(MGMT_Z_KOD, kod, sizeof kod, &z) == 0 && z.kod_parowania == 123456 && z.podpowiedz == 0);
    EXPECT(zdarzenie(MGMT_Z_KOD, za_duzy, sizeof za_duzy, &z) == -1);
    EXPECT(zdarzenie(MGMT_Z_KOD, kod, 11, &z) == -1);
    memcpy(b, kod, 7);
    b[6] = 3; /* no such type of an address */
    EXPECT(zdarzenie(MGMT_Z_KOD, b, 12, &z) == -1);
    EXPECT(mgmt_czytaj((const uint8_t *)"\x06\0\0\0\x05\0abcd", 10, &z) == -1); /* the length does not fit */
    EXPECT(zdarzenie(MGMT_Z_WYNIK, (const uint8_t *)"\x05\0\x12xy", 5, &z) == 0 && z.polecenie == MGMT_ZASIL &&
           z.wynik == MGMT_PRZELACZNIK && z.dl == 2);
    EXPECT(zdarzenie(0x7777, b, 3, &z) == 0 && z.kod == 0x7777 && !z.ma_adres); /* a new one of a newer kernel */
    memset(b, 0, sizeof b);
    b[0] = 1; /* worth remembering */
    memcpy(b + 1, a, 7);
    EXPECT(zdarzenie(MGMT_Z_KLUCZ_LE, b, 1 + MGMT_LTK_DL, &z) == 0 && z.dl == MGMT_LTK_DL && z.dane[0] == 9 &&
           k1_bt_adres_rowny(&z.adres, &MYSZ));
    EXPECT(zdarzenie(MGMT_Z_KLUCZ_LE, b, MGMT_LTK_DL, &z) == -1);
    memset(b, 0, sizeof b);
    memcpy(b + 1, "\x11\x22\x33\x44\x55\x66", 6);
    memcpy(b + 7, a, 7);
    EXPECT(zdarzenie(MGMT_Z_TOZSAMOSC, b, 7 + MGMT_IRK_DL, &z) == 0 && z.losowy[5] == 0x66 && k1_bt_adres_rowny(&z.adres, &MYSZ));
    memset(b, 0, sizeof b);
    b[6] = 12;
    b[9] = 0x81;
    b[10] = 2;
    b[13] = 1;
    EXPECT(mgmt_opis_karty(b, 280, &k) == 0 && k.wersja == 12 && k.umie == 0x281 && k.ustawione == 1);
    EXPECT(mgmt_opis_karty(b, 279, &k) == -1);
    EXPECT(mgmt_karta_z_listy((const uint8_t *)"\x02\0\x05\0\x07\0", 6, 1) == 7);
    EXPECT(mgmt_karta_z_listy((const uint8_t *)"\x02\0\x05\0\x07\0", 6, 2) == -1);
    EXPECT(mgmt_karta_z_listy((const uint8_t *)"\x02\0\x05\0", 4, 1) == -1);
}

static void t_eir(void)
{
    struct eir_opis o;
    int umie = -1;
    /* the shortened name, the whole one, the class of a keyboard, HID */
    const uint8_t klaw[] = "\x03\x08Kl\x05\x09Klaw\x04\x0D\x40\x05\x00\x03\x03\x24\x11";
    const uint8_t mysz[] = "\x02\x01\x06\x03\x19\xC2\x03\x03\x03\x12\x18"; /* Low Energy: flags, the appearance, HID over GATT */
    const uint8_t sluch[] = "\x04\x0D\x04\x04\x24\x03\x03\x0B\x11", tel[] = "\x04\x0D\x0C\x02\x5A\x03\x03\x0B\x11";
    const uint8_t dlugi[] = "\x11\x07\xFB\x34\x9B\x5F\x80\x00\x00\x80\x00\x10\x00\x00\x12\x18\x00\x00";
    char n[K1_BT_NAZWA_MAKS + 1];
    eir_czytaj(klaw, sizeof klaw - 1, &o);
    EXPECT(strcmp(o.nazwa, "Klaw") == 0 && o.cala_nazwa && o.klasa == 0x540 && o.hid && !o.hogp);
    EXPECT(eir_rodzaj(&o, &umie) == K1_BT_R_KLAWIATURA && umie == 1);
    eir_czytaj(mysz, sizeof mysz - 1, &o);
    EXPECT(o.nazwa[0] == '\0' && o.wyglad == 0x3C2 && o.hogp && eir_rodzaj(&o, &umie) == K1_BT_R_MYSZ && umie == 1);
    eir_czytaj(sluch, sizeof sluch - 1, &o);
    EXPECT(eir_rodzaj(&o, &umie) == K1_BT_R_SLUCHAWKI && umie == 1);
    eir_czytaj(tel, sizeof tel - 1, &o); /* a phone that takes sound is still a phone */
    EXPECT(eir_rodzaj(&o, &umie) == K1_BT_R_TELEFON && umie == 0);
    eir_czytaj(dlugi, sizeof dlugi - 1, &o);
    EXPECT(o.hogp && eir_rodzaj(&o, &umie) == K1_BT_R_INNE && umie == 1);
    eir_czytaj((const uint8_t *)"\x05\x09" "Kl", 4, &o); /* runs past the end */
    EXPECT(o.nazwa[0] == '\0');
    eir_czytaj((const uint8_t *)"\0\x03\x09Kl", 5, &o); /* zeros: the end */
    EXPECT(o.nazwa[0] == '\0');
    eir_nazwa((const uint8_t *)"Mysz\0\0\0", 7, n);
    EXPECT(strcmp(n, "Mysz") == 0);
    eir_nazwa((const uint8_t *)"Słuchawki żółte z długą nazwą", 38, n); /* cut at a character */
    EXPECT(strlen(n) <= K1_BT_NAZWA_MAKS && strncmp(n, "Słuchawki żółte", 19) == 0 && k1_wifi_nazwa_dobra((const uint8_t *)n, (int)strlen(n)));
    eir_nazwa((const uint8_t *)"A\nB\x1b[31m", 8, n);
    EXPECT(strchr(n, '\n') == NULL && strchr(n, 0x1b) == NULL);
}

static struct pam_wpis wpis(const struct k1_bt_adres *a, uint8_t klucze, uint16_t opis)
{
    struct pam_wpis w;
    memset(&w, 0, sizeof w);
    w.adr = *a;
    w.rodzaj = K1_BT_R_KLAWIATURA;
    memcpy(w.nazwa, "Klawiatura żółta", sizeof "Klawiatura żółta");
    w.klucze = klucze;
    memset(w.klucz, 0x11, sizeof w.klucz);
    memset(w.ltk, 0x22, sizeof w.ltk);
    memset(w.irk, 0x33, sizeof w.irk);
    mgmt_adres(w.klucz, a);
    mgmt_adres(w.ltk[0], a);
    mgmt_adres(w.ltk[1], a);
    mgmt_adres(w.irk, a);
    w.producent = 0x46D;
    w.n_opis = opis;
    memset(w.opis, 5, opis);
    return w;
}

static void t_pamiec(void)
{
    static struct pamiec p, q;
    static uint8_t b[PAM_MAKS];
    struct pam_wpis w = wpis(&KLAW, PAM_KLUCZ, 300);
    size_t n;
    pam_pusta(&p);
    EXPECT(p.wlaczony == 1 && p.n == 0);
    (void)pam_dodaj(&p, &w);
    w = wpis(&MYSZ, PAM_LTK | PAM_IRK, 0);
    (void)pam_dodaj(&p, &w);
    p.wlaczony = 0;
    n = pam_buduj(&p, b);
    EXPECT(n == 8 + 2 * PAM_WPIS_STALY + MGMT_KLUCZ_DL + 300 + MGMT_LTK_DL + MGMT_IRK_DL);
    EXPECT(pam_czytaj(b, n, &q) == 0 && q.n == 2 && q.wlaczony == 0 && strcmp(q.w[0].nazwa, "Klawiatura żółta") == 0 &&
           q.w[0].n_opis == 300 && q.w[0].klucz[10] == 0x11 && q.w[1].klucze == (PAM_LTK | PAM_IRK) && q.w[1].irk[20] == 0x33 &&
           q.w[0].producent == 0x46D);
    for (size_t i = 0; i < n; i++) { /* cut off anywhere: refused whole, nothing kept */
        if (pam_czytaj(b, i, &q) == 0 || q.n != 0 || q.wlaczony != 1)
            EXPECT(!"ucięty zapis przyjęty");
    }
    b[8 + PAM_WPIS_STALY] ^= 1; /* a key of another device */
    EXPECT(pam_czytaj(b, n, &q) == -1);
    b[8 + PAM_WPIS_STALY] ^= 1;
    b[8 + 40] |= 0x10; /* a key K1 does not know */
    EXPECT(pam_czytaj(b, n, &q) == -1);
    EXPECT(pam_na_koniec(&p, &KLAW) == 1 && k1_bt_adres_rowny(&p.w[1].adr, &KLAW) && p.w[1].n_opis == 300 && p.n == 2);
    EXPECT(pam_na_koniec(&p, &KLAW) == 0);
    pam_usun(&p, &KLAW);
    EXPECT(p.n == 1 && pam_znajdz(&p, &KLAW) == NULL && pam_znajdz(&p, &MYSZ) != NULL && p.w[1].klucz[10] == 0);
    for (int i = 0; i < K1_BT_PAMIEC_MAKS + 2; i++) { /* full: the one used the longest ago goes */
        struct k1_bt_adres a = { { (uint8_t)(i + 1), 0, 0, 0, 0, 0x77 }, 0 };
        w = wpis(&a, PAM_KLUCZ, HID_OPIS_MAKS);
        (void)pam_dodaj(&p, &w);
    }
    EXPECT(p.n == K1_BT_PAMIEC_MAKS && pam_znajdz(&p, &MYSZ) == NULL && p.w[0].adr.b[0] == 3);
    n = pam_buduj(&p, b);
    EXPECT(n <= PAM_MAKS && pam_czytaj(b, n, &q) == 0 && q.n == K1_BT_PAMIEC_MAKS);
}

static int ok(enum k1_komunikat_typ t, uint32_t ob, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, enum k1_kanal_kierunek kier)
{
    struct k1_komunikat k = k1_komunikat_nowy(t, ob, a, b, c, d, e);
    struct k1_komunikat w;
    return k1_komunikat_sprawdz(&k, sizeof k, kier, &w) == 0;
}

static void t_komunikaty(void)
{
    const enum k1_kanal_kierunek od = K1_KIER_OD_BLUETOOTH, do_ = K1_KIER_DO_BLUETOOTH, n = K1_KIER_DO_NADZORCY, z = K1_KIER_OD_NADZORCY;
    int32_t p, q, r, s;
    struct k1_bt_adres a;
    k1_bt_adres_do_pol(&KLAW, &p, &q);
    k1_bt_adres_do_pol(&MYSZ, &r, &s);
    EXPECT(k1_bt_adres_z_pol(r, s, &a) == 0 && k1_bt_adres_rowny(&a, &MYSZ));
    EXPECT(k1_bt_adres_z_pol(0, 0, &a) == -1 && k1_bt_adres_z_pol(-1, 0xFFFF, &a) == -1 && k1_bt_adres_z_pol(1, 3 << 16, &a) == -1);
    /* the service asks for a channel: the classic ones only to a classic address, ATT only to Low Energy */
    EXPECT(ok(K1_KOM_BT_PROSBA, 1, K1_BT_GN_POLACZENIE, K1_BT_PSM_HID_STER, p, q, 0, n));
    EXPECT(!ok(K1_KOM_BT_PROSBA, 1, K1_BT_GN_POLACZENIE, K1_BT_PSM_HID_STER, r, s, 0, n));
    EXPECT(ok(K1_KOM_BT_PROSBA, 1, K1_BT_GN_POLACZENIE, K1_BT_PSM_ATT, r, s, 0, n));
    EXPECT(!ok(K1_KOM_BT_PROSBA, 1, K1_BT_GN_POLACZENIE, 3, p, q, 0, n)); /* RFCOMM: nobody needs it */
    EXPECT(!ok(K1_KOM_BT_PROSBA, 0, K1_BT_GN_HID, 0, 0, 0, 0, n) && ok(K1_KOM_BT_PROSBA, 5, K1_BT_GN_HID, 0, 0, 0, 0, n));
    EXPECT(ok(K1_KOM_BT_PROSBA, 5, K1_BT_GN_RADIO, 0, 0, 0, 0, n) && !ok(K1_KOM_BT_PROSBA, 5, K1_BT_GN_RADIO, 1, 0, 0, 0, n));
    EXPECT(!ok(K1_KOM_BT_PROSBA, 5, K1_BT_GN_STEROWANIE, 0, 0, 0, 0, n) && !ok(K1_KOM_BT_PROSBA, 5, K1_BT_GN_HID, 0, 0, 0, 0, z));
    EXPECT(ok(K1_KOM_BT_GNIAZDO, 0, K1_BT_GN_STEROWANIE, 0, 0, 0, 0, z) && !ok(K1_KOM_BT_GNIAZDO, 0, K1_BT_GN_NASLUCH, 1, 0, 0, 0, z));
    EXPECT(ok(K1_KOM_BT_KLIENT, 0, K1_BT_KLIENT_GUI, 102, 0, 0, 0, z) && !ok(K1_KOM_BT_KLIENT, 0, 4, 102, 0, 0, 0, z));
    /* the service to its clients */
    EXPECT(ok(K1_KOM_BT_STAN, 0, K1_BT_WLACZONY, 1, 3, 1, 0, od) && !ok(K1_KOM_BT_STAN, 0, K1_BT_WLACZONY, 1, 3, 4, 0, od));
    EXPECT(!ok(K1_KOM_BT_STAN, 0, K1_BT_WLACZONY, 1, K1_BT_LISTA_MAKS + 1, 0, 0, od) && !ok(K1_KOM_BT_STAN, 0, 1, 0, 0, 0, 0, do_));
    EXPECT(ok(K1_KOM_BT_URZADZENIE, 23, p, q, K1_BT_R_MYSZ, K1_BT_U_BITY | K1_BT_W_BLAD << 8, -1, od));
    EXPECT(!ok(K1_KOM_BT_URZADZENIE, 24, p, q, K1_BT_R_MYSZ, 0, -1, od) && !ok(K1_KOM_BT_URZADZENIE, 0, p, q, 7, 0, -1, od));
    EXPECT(!ok(K1_KOM_BT_URZADZENIE, 0, p, q, 1, 8, -1, od) && !ok(K1_KOM_BT_URZADZENIE, 0, p, q, 1, 0, 101, od));
    EXPECT(ok(K1_KOM_BT_PYTANIE, 1, p, q, K1_BT_P_POROWNAJ, 999999, 0, od) && !ok(K1_KOM_BT_PYTANIE, 1, p, q, K1_BT_P_POROWNAJ, 1000000, 0, od));
    EXPECT(!ok(K1_KOM_BT_PYTANIE, 1, p, q, K1_BT_P_POROWNAJ, 5, 1, od) && ok(K1_KOM_BT_PYTANIE, 1, p, q, K1_BT_P_WPISZ, 5, 6, od));
    /* the clients to the service */
    EXPECT(ok(K1_KOM_BT_USTAW, 0, K1_BT_CO_SZUKAJ, 1, 0, 0, 0, do_) && !ok(K1_KOM_BT_USTAW, 0, 3, 1, 0, 0, 0, do_));
    EXPECT(ok(K1_KOM_BT_DZIALAJ, 0, p, q, K1_BT_D_POLACZ, 0, 0, do_) && !ok(K1_KOM_BT_DZIALAJ, 0, 0, 0, K1_BT_D_POLACZ, 0, 0, do_));
    EXPECT(!ok(K1_KOM_BT_DZIALAJ, 0, p, q, 6, 0, 0, do_) && !ok(K1_KOM_BT_DZIALAJ, 0, p, q, 1, 0, 0, od));
    EXPECT(ok(K1_KOM_BT_ODPOWIEDZ, 7, 1, 0, 0, 0, 0, do_) && !ok(K1_KOM_BT_ODPOWIEDZ, 0, 1, 0, 0, 0, 0, do_));
    EXPECT(k1_bt_klient_paruje(K1_BT_KLIENT_USTAWIENIA) && !k1_bt_klient_paruje(K1_BT_KLIENT_GUI) && !k1_bt_klient_paruje(9));
    /* the sound: the output of K1 only in floats, a state with it */
    EXPECT(ok(K1_KOM_DZWIEK_OTWORZ, 0, K1_DZW_FORMAT_F32, K1_DZW_KIER_WYJSCIE, 0, 0, 0, K1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K1_KOM_DZWIEK_OTWORZ, 0, K1_DZW_FORMAT_S16, K1_DZW_KIER_WYJSCIE, 0, 0, 0, K1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K1_KOM_DZWIEK_OTWORZ, 0, K1_DZW_FORMAT_F32, K1_DZW_KIER_WYJSCIE, 96000, 0, 0, K1_KIER_DO_DZWIEKU));
    EXPECT(ok(K1_KOM_DZWIEK_STAN, 0, K1_DZW_KARTA_JEST, 40, 0, K1_DZW_WYJSCIE_BLUETOOTH, 0, K1_KIER_OD_DZWIEKU));
}

int main(void)
{
    t_mgmt();
    t_eir();
    t_pamiec();
    t_komunikaty();
    return K1_TEST_KONIEC("test_bluetooth_formaty");
}
