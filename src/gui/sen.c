/* K1 gui — sleep (0.29.0, ADR 0109): whether this computer can sleep ("Uśpij" in the Start menu and on the security
 * screen) and a short message when it did not fall asleep — before, the screen would only go dark and come back, and
 * nobody would know why. The rest is nadzorca's (sen.c there). */
#include "gui.h"
#include "k1_jezyk.h"
#include "k1_log.h"

int uspij_mozna;

void sen_stan(const struct k1_komunikat *m)
{
    static int znany; /* the first one tells of a sleep before this shell started: no news */
    if (!znany || uspij_mozna != m->a) {
        k1_log(TAG, "%s", m->a ? "komputer umie spać: Uśpij dostępne" : "komputer nie umie spać: bez Uśpij");
        uspij_mozna = m->a;
        menu.brudna = zab.brudna = 1;
    }
    if (znany && m->b == K1_SEN_NIEUDANE)
        wiadomosc_tekst(K1_IK_SEN, T("Komputer nie zasnął"), T("Jedno z urządzeń nie dało się uśpić. Spróbuj jeszcze raz."));
    znany = 1;
}
