/* K1 nadzorca — the password screen (logowanie): its two channels, and the lock over a running session (0.29.0, ADR 0109).
 * Part of nadzorca (see main.c).
 *
 * logowanie runs in two situations. At the start, while the vault waits for its password — there is no desktop yet
 * (skarb.c). And over the running desktop, when the computer goes to sleep with a password set, or the user chose
 * "Zablokuj" (0.30.0, ADR 0114): the session is **locked**
 * — ekran draws nothing but the password screen and gives nobody else a key or a click (BLOKADA), the applications and the
 * zones wait underneath with their windows. skarbiec checks the password (the same limit of attempts as at the start)
 * and says so to nadzorca itself, never through logowanie; only that opens the session. Fail closed: a new ekran is told
 * of the lock before its first client, a new skarbiec is locked anyway, and without logowanie there is only the wallpaper.
 * "Wyloguj" is another thing (ADR 0017, 0114): it closes the session and the vault — its key leaves the memory. */
#include "nadzorca.h"

int haslo_kanal = -1; /* our end of its request channel (its fd 4) */
int haslo_stan = -1;  /* our end of its state channel (its fd 5; we only write) */
static int zablokowane;
static struct k1_komunikat bateria_ma; /* what it got on this channel */
static int sen_ma;

void haslo_nowy_kanal(void)
{
    memset(&bateria_ma, 0, sizeof bateria_ma);
    sen_ma = 0;
    ratunek_nowy_ekran(); /* the rescue screen's state */
}

void haslo_okresowe(void)
{
    const struct k1_bateria *b = bateria_odczyt();
    struct k1_komunikat k;
    int n;
    if (haslo_stan < 0)
        return;
    if (b != NULL) {
        k = komunikat_baterii(b);
        if (memcmp(&k, &bateria_ma, sizeof k) != 0 && k1_kanal_wyslij(haslo_stan, &k, sizeof k, -1) == 0)
            bateria_ma = k;
    }
    n = sen_stan_komunikat(&k);
    if (n != sen_ma && k1_kanal_wyslij(haslo_stan, &k, sizeof k, -1) == 0)
        sen_ma = n;
}

void obsluz_haslo(void)
{
    for (int i = 0; i < 16 && haslo_kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(haslo_kanal, K1_UID_LOGOWANIE, K1_KIER_DO_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(haslo_kanal);
            haslo_kanal = -1;
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_OCHRONA && tryb_ratunkowy) {
            ratunek_prosba(k.a);
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_WYLACZ && k.a == 3) {
            sen_prosba("ekran hasła");
        } else if (w == K1_ODB_JEST && k.typ == K1_KOM_WYLACZ && k.a <= 1) {
            wylacz(k.a);
        } else {
            k1_log(TAG, "odrzucono prośbę od ekranu hasła");
        }
    }
}

static int do_ekranu(int zablokuj)
{
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_BLOKADA, 0, zablokuj, 0, 0, 0, 0);
    return do_ekranu_fd() >= 0 ? k1_kanal_wyslij(do_ekranu_fd(), &k, sizeof k, -1) : -1;
}

int blokada_trwa(void)
{
    return zablokowane;
}

void blokada_zaloz(void)
{
    if (zablokowane || !blokada_mozliwa() || etap_startu() != E_PULPIT)
        return; /* no password — nothing to ask for; the password screen of the start is there already */
    zablokowane = 1;
    k1_log(TAG, "blokada: sesja zostaje, nad nią ekran hasła");
    if (do_ekranu(1) != 0 && ekran()->pid > 0) { /* it cannot be told: a new one gets the lock first */
        ekran()->bez_liczenia = 1;
        kill(ekran()->pid, SIGKILL);
    }
    if (usluga_profilu(K1_PROFIL_LOGOWANIE)->pid <= 0)
        usluga_profilu(K1_PROFIL_LOGOWANIE)->nastepny = k1_teraz();
}

void blokada_dla_ekranu(void)
{
    if (zablokowane && do_ekranu(1) != 0)
        k1_log(TAG, "blokada: ekran nie przyjął: %s", strerror(errno));
}

/* The right password (skarbiec said so). */
void blokada_zdejmij(const char *powod)
{
    struct usluga *l = usluga_profilu(K1_PROFIL_LOGOWANIE);
    klucz_wrocil();
    if (!zablokowane)
        return;
    zablokowane = 0;
    k1_log(TAG, "blokada zdjęta (%s)", powod);
    if (l->pid > 0) {
        l->bez_liczenia = 1;
        kill(l->pid, SIGTERM);
    }
    if (do_ekranu(0) != 0 && ekran()->pid > 0) {
        ekran()->bez_liczenia = 1;
        kill(ekran()->pid, SIGTERM);
    }
    ladowacz_odblokowano();
}
