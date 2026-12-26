/* K1 nadzorca — the zones' connectors (0.31.0, ADR 0124; src/lacznik): a process for each zone that reads what its pages'
 * connections ask for and what the DNS server answers, so that the zone's VMM does not. Started when the VMM asks
 * (STREFA_POLACZ c=K1_STREFA_LACZNIK — strefy_siec.c), it gets one descriptor, its channel to the VMM, and ends with it. After a
 * crash the VMM asks for a new one: at most one in PRZERWA_S, so that a zone that finds a way to crash it cannot keep nadzorca
 * busy starting processes. Part of nadzorca. */
#include "nadzorca.h"

#include <sys/socket.h>
#include <sys/wait.h>

#define PRZERWA_S 2.0

static double od_awarii[K1_STREFY_MAKS + 1];

int lacznik_dla_vmm(int nr)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_LACZNIK, nr), *vmm;
    int para[2], tak = 1;
    if (u == NULL)
        return -1;
    if (u->pid > 0) { /* the VMM has no use for it any more (it asks for another): it must not wait for its good will */
        kill(u->pid, SIGKILL);
        return -2;
    }
    if (od_awarii[nr] > 0 && k1_teraz() - od_awarii[nr] < PRZERWA_S)
        return -2;
    if (k1_kanal_utworz(para) != 0)
        return -1;
    vmm = usluga_profilu(k1_strefa(nr)->profil);
    snprintf(u->argument, sizeof u->argument, "%d", nr);
    snprintf(u->argument2, sizeof u->argument2, "%s", vmm != NULL ? vmm->argument2 : "0"); /* the VMM's mode */
    if (setsockopt(para[1], SOL_SOCKET, SO_PASSCRED, &tak, sizeof tak) != 0 ||
        uruchom(u, &profile[u->profil], &para[0], 1) <= 0) {
        close(para[0]);
        close(para[1]);
        return -1;
    }
    close(para[0]);
    k1_log(TAG, "%s: pid %d, uid %d", u->nazwa, (int)u->pid, (int)profile[u->profil].uid);
    return para[1];
}

void lacznik_koniec(int nr, int status)
{
    int dobrze = WIFEXITED(status) ? WEXITSTATUS(status) == 0 : WTERMSIG(status) == SIGKILL; /* killed: by us */
    od_awarii[nr] = dobrze ? 0 : k1_teraz();
    if (!dobrze)
        k1_log(TAG, "strefa %d: łącznik sieci zakończył się błędem (kod %d)", nr,
               WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
}

void lacznik_strefa_koniec(int nr)
{
    struct usluga *u = karta_usluga_strefy(K1_PROFIL_LACZNIK, nr);
    if (u != NULL && u->pid > 0)
        kill(u->pid, SIGKILL);
    od_awarii[nr] = 0;
}
