/* K1 in-system test — M2/M3: screen and input, malicious IPC, service sandboxes, probes,
 * crashes and restarts. */
#include "k1_test.h"

#include <sched.h>

#include <linux/sched/types.h>

void t_screen_input(void)
{
    struct stat st;
    long ekran = 0, wejscie = 0;
    int i, events = 0, fd, r, e;
    char path[64];

    check(stat("/rdzen/jadro/dev/dri/card0", &st) == 0 && S_ISCHR(st.st_mode), "karta graficzna /rdzen/jadro/dev/dri/card0",
          "%s", "");
    for (i = 0; i < 32; i++) {
        snprintf(path, sizeof path, "/rdzen/jadro/dev/input/event%d", i);
        if (stat(path, &st) == 0 && S_ISCHR(st.st_mode))
            events++;
    }
    check(events >= 2, "urządzenia wejścia (klawiatura i mysz PS/2) w /rdzen/jadro/dev/input", "event*: %d", events);
    check(absent("/rdzen/jadro/dev/fb0") && absent("/rdzen/jadro/dev/input/mice") && absent("/rdzen/jadro/dev/input/mouse0"),
          "NEGATYWNY: brak starego fbdev (/dev/fb0) i mousedev (/dev/input/mice)", "%s", "");

    for (i = 0; i < 100 && (ekran == 0 || wejscie == 0 || !holds_card(ekran)); i++) {
        msleep(100);
        ekran = find_process("ekran");
        wejscie = find_process("wejscie");
    }
    check(ekran > 0 && wejscie > 0, "procesy ekran i wejscie działają", "ekran=%ld wejscie=%ld", ekran, wejscie);
    check(ekran > 0 && holds_card(ekran), "ekran ma otwartą kartę graficzną", "%s", "");

    /* Only one process can be DRM master: a second opener (even root) cannot take over the screen. */
    fd = open("/rdzen/jadro/dev/dri/card0", O_RDWR | O_CLOEXEC);
    r = fd >= 0 ? ioctl(fd, (int)DRM_IOCTL_SET_MASTER, 0) : -1;
    e = errno;
    check(fd >= 0 && r < 0 && e == EBUSY, "NEGATYWNY: drugi proces nie przejmie ekranu (SET_MASTER → EBUSY)",
          "fd=%d r=%d errno=%d", fd, r, e);
    if (fd >= 0)
        close(fd);
}

void t_malicious_ipc(void)
{
    long ekran = find_process("ekran");
    struct k1_zdarzenie z;
    unsigned char big[20];
    int fd = polacz(K1_ROLA_WEJSCIE, 0, 0), obcy = polacz(K1_ROLA_WEJSCIE, 0, K1_UID_WEJSCIE), ok;
    if (fd < 0 || obcy < 0) {
        check(0, "NEGATYWNY: złośliwe komunikaty do ekranu są odrzucane", "brak kanału testowego (%d, %d)", fd, obcy);
        return;
    }
    msleep(300);
    memset(&z, 0, sizeof z);
    z.wersja = 9; z.typ = K1_ZD_RUCH; z.dlugosc = sizeof z; z.dx = 5; /* wrong version */
    ok = k1_kanal_wyslij(fd, &z, sizeof z, -1) == 0;
    z.wersja = K1_ZDARZENIE_WERSJA; z.typ = 7;                          /* unknown type */
    ok &= k1_kanal_wyslij(fd, &z, sizeof z, -1) == 0;
    memset(big, 0x41, sizeof big);
    ok &= k1_kanal_wyslij(fd, big, sizeof big, -1) == 0;                /* oversized */
    ok &= k1_kanal_wyslij(fd, big, 3, -1) == 0;                         /* truncated */
    z.typ = K1_ZD_RUCH; z.dx = 1; z.dy = 0;                             /* valid: moves the cursor */
    ok &= k1_kanal_wyslij(fd, &z, sizeof z, -1) == 0;
    ok &= k1_kanal_wyslij(obcy, &z, sizeof z, -1) == 0;                 /* valid, but from a foreign UID */
    msleep(1500); /* ekran logs its status at most twice per second */
    close(fd);
    close(obcy);
    check(ok && find_process("ekran") == ekran,
          "NEGATYWNY: złośliwe komunikaty i komunikat od obcego nadawcy (SO_PASSCRED) są odrzucane, ekran działa dalej",
          "zapis=%d ekran=%ld", ok, find_process("ekran"));
}

/* ---- M3: service sandboxes seen from outside ---- */

/* Value of a "Name:\tvalue" line in /proc/<pid>/status ("" if missing). */
static void status_pole(long pid, const char *pole, char *out, size_t size)
{
    char path[64], buf[4096], *p, *e;
    size_t pl = strlen(pole);
    out[0] = '\0';
    snprintf(path, sizeof path, "/rdzen/jadro/proc/%ld/status", pid);
    if (read_file(path, buf, sizeof buf) != 0)
        return;
    for (p = buf; p != NULL && *p; p = e ? e + 1 : NULL) {
        e = strchr(p, '\n');
        if (strncmp(p, pole, pl) == 0 && p[pl] == ':') {
            p += pl + 1;
            while (*p == '\t' || *p == ' ')
                p++;
            snprintf(out, size, "%.*s", e ? (int)(e - p) : (int)strlen(p), p);
            return;
        }
    }
}

/* Every descriptor of the service is one of the expected kinds (prefixes). */
static int deskryptory_ok(long pid, const char *const *dozwolone, char *zle, size_t zle_size)
{
    char dir[64], link[384], target[128];
    DIR *d;
    struct dirent *de;
    int ok = 1;
    zle[0] = '\0';
    snprintf(dir, sizeof dir, "/rdzen/jadro/proc/%ld/fd", pid);
    d = opendir(dir);
    if (d == NULL)
        return 0;
    while ((de = readdir(d)) != NULL) {
        ssize_t n;
        size_t i;
        int pasuje = 0;
        if (de->d_name[0] == '.')
            continue;
        snprintf(link, sizeof link, "%s/%s", dir, de->d_name);
        n = readlink(link, target, sizeof target - 1);
        if (n <= 0)
            continue;
        target[n] = '\0';
        for (i = 0; dozwolone[i] != NULL; i++)
            if (strncmp(target, dozwolone[i], strlen(dozwolone[i])) == 0)
                pasuje = 1;
        if (!pasuje) {
            ok = 0;
            strncat(zle, target, zle_size - strlen(zle) - 1);
            strncat(zle, " ", zle_size - strlen(zle) - 1);
        }
    }
    closedir(d);
    return ok;
}

/* ADR 0099: the ordinary scheduling class for all; the picture, input, sound, the desktop and a zone's two helpers first
 * (nice -10, a slice of 1 ms), a zone's VMM -4 with the threads of its processors at 0, its connector -4, everything else 0. One more
 * thread of the VMM is at 0: KVM's own worker, which the kernel makes from the processor's thread at its first KVM_RUN
 * (kvm_mmu_start_lpage_recovery: "kvm-nx-lpage-recovery"). */
static void t_pierwszenstwo(const char *nazwa, long pid)
{
    static const char *const pierwsi[] = { "ekran", "wejscie", "gui", "dzwiek", "filmy", "posrednik" };
    struct sched_attr a = { 0 };
    int vmm = strcmp(nazwa, "strefa") == 0, nice = vmm || strcmp(nazwa, "lacznik") == 0 ? -4 : 0, zwykle = 0, r;
    char p[64];
    DIR *d;
    struct dirent *de;
    for (size_t i = 0; i < sizeof pierwsi / sizeof pierwsi[0]; i++)
        nice = strcmp(nazwa, pierwsi[i]) == 0 ? -10 : nice;
    r = (int)syscall(SYS_sched_getattr, (pid_t)pid, &a, (unsigned)sizeof a, 0);
    snprintf(p, sizeof p, "/rdzen/jadro/proc/%ld/task", pid);
    d = opendir(p);
    while (d != NULL && (de = readdir(d)) != NULL) {
        struct sched_attr w = { 0 };
        if (atoi(de->d_name) > 0 && syscall(SYS_sched_getattr, atoi(de->d_name), &w, (unsigned)sizeof w, 0) == 0)
            zwykle += w.sched_nice == 0;
    }
    if (d != NULL)
        closedir(d);
    check(r == 0 && a.sched_policy == SCHED_OTHER && a.sched_nice == nice &&
              (nice != -10 || a.sched_runtime == 1000000u) &&
              (!vmm || zwykle == (int)k1_strefa(K1_STREFA_PROBNA)->procesory + 1),
          "pierwszeństwo procesora: obraz, wejście i dźwięk przed programami, procesory strefy jak programy",
          "%s: nice %d (ma być %d), odcinek %llu µs, wątki z nice 0: %d", nazwa, (int)a.sched_nice, nice,
          (unsigned long long)a.sched_runtime / 1000u, zwykle);
}

/* The sandbox of process `nazwa` in cgroup `grupa` with `watki` threads besides its main one (0.10.0: a zone's VMM). */
void t_klatka_grupy(const char *nazwa, const char *grupa_nazwa, unsigned watki, int uid, const char *const *fds)
{
    long pid = find_process(nazwa);
    char v[128], oczekiwane[64], zle[256], grupa[64], path[96], pids[16];
    int ok_uid, ok_caps, ok_nnp, ok_sec, ok_cg, ok_fd;

    if (pid <= 0) {
        check(0, "klatka usługi", "brak procesu %s", nazwa);
        return;
    }
    snprintf(oczekiwane, sizeof oczekiwane, "%d\t%d\t%d\t%d", uid, uid, uid, uid);
    status_pole(pid, "Uid", v, sizeof v);
    ok_uid = strcmp(v, oczekiwane) == 0;
    status_pole(pid, "Gid", v, sizeof v);
    ok_uid &= strcmp(v, oczekiwane) == 0;
    status_pole(pid, "Groups", v, sizeof v);
    ok_uid &= v[0] == '\0';
    check(ok_uid, "usługa ma własny UID/GID, bez grup dodatkowych", "%s: uid %d", nazwa, uid);

    ok_caps = 1;
    {
        static const char *const pola[] = { "CapInh", "CapPrm", "CapEff", "CapBnd", "CapAmb" };
        size_t i;
        for (i = 0; i < 5; i++) {
            status_pole(pid, pola[i], v, sizeof v);
            ok_caps &= strcmp(v, "0000000000000000") == 0;
        }
    }
    check(ok_caps, "usługa bez żadnych capabilities (także zbiór graniczny)", "%s", nazwa);
    status_pole(pid, "NoNewPrivs", v, sizeof v);
    ok_nnp = strcmp(v, "1") == 0;
    check(ok_nnp, "PR_SET_NO_NEW_PRIVS", "%s: NoNewPrivs=%s", nazwa, v);
    status_pole(pid, "Seccomp", v, sizeof v);
    ok_sec = strcmp(v, "2") == 0;
    status_pole(pid, "Seccomp_filters", v, sizeof v);
    ok_sec &= strcmp(v, "3") == 0;
    check(ok_sec, "seccomp w trybie filtra (lista nadzorcy, własna biała lista, zakaz execve)", "%s: filtry=%s", nazwa, v);

    snprintf(path, sizeof path, "/rdzen/jadro/proc/%ld/cgroup", pid);
    read_file(path, grupa, sizeof grupa);
    snprintf(oczekiwane, sizeof oczekiwane, "0::/%s", grupa_nazwa);
    snprintf(path, sizeof path, "/rdzen/jadro/sys/fs/cgroup/%s/pids.max", grupa_nazwa);
    read_file(path, pids, sizeof pids);
    snprintf(path, sizeof path, "/rdzen/jadro/sys/fs/cgroup/%s/memory.max", grupa_nazwa);
    read_file(path, v, sizeof v);
    ok_cg = strcmp(grupa, oczekiwane) == 0 && strtoul(pids, NULL, 10) == 1 + watki && strtoull(v, NULL, 10) > 0;
    check(ok_cg, "własna cgroup z limitem pamięci i procesów (pids.max=1, VMM strefy: + wątki)",
          "%s: %s pids.max=%s memory.max=%s", nazwa, grupa, pids, v);
    ok_fd = deskryptory_ok(pid, fds, zle, sizeof zle); /* before check(): its arguments have no order (Kons-OS#182) */
    check(ok_fd, "usługa ma tylko przekazane deskryptory (bez konsoli i innych plików)", "%s: %s", nazwa,
          zle[0] ? zle : "OK");
    t_pierwszenstwo(nazwa, pid);
}

/* 0.29.5 (ADR 0112): the two processes that stay root — only the capabilities they need (`upr`, also as the bounding
 * set), no way to get more, the list of system calls. */
static void t_klatka_roota(const char *kto, long pid, uint64_t upr, const char *filtry)
{
    static const char *const maja[] = { "CapPrm", "CapEff", "CapBnd" }, *const puste[] = { "CapInh", "CapAmb" };
    char v[128], u[24];
    int ok = 1;
    snprintf(u, sizeof u, "%016llx", (unsigned long long)upr);
    for (size_t i = 0; i < 3; i++) {
        status_pole(pid, maja[i], v, sizeof v);
        ok &= strcmp(v, u) == 0;
    }
    check(ok, "root tylko z potrzebnymi uprawnieniami (także zbiór graniczny)", "%s: %s (ma być %s)", kto, v, u);
    for (size_t i = 0; i < 2; i++) {
        status_pole(pid, puste[i], v, sizeof v);
        ok &= strcmp(v, "0000000000000000") == 0;
    }
    check(ok, "root nie przekazuje uprawnień dalej", "%s", kto);
    status_pole(pid, "NoNewPrivs", v, sizeof v);
    check(strcmp(v, "1") == 0, "PR_SET_NO_NEW_PRIVS", "%s: NoNewPrivs=%s", kto, v);
    status_pole(pid, "Seccomp_filters", v, sizeof v);
    check(strcmp(v, filtry) == 0, "seccomp: lista wywołań procesu roota", "%s: filtry=%s", kto, v);
}

void t_klatki_roota(void)
{
#define U(cap) (UINT64_C(1) << (cap))
    int r;
    t_klatka_roota("nadzorca", (long)getppid(), U(CAP_SETUID) | U(CAP_SETGID) | U(CAP_SETPCAP) | U(CAP_SYS_NICE) |
                   U(CAP_KILL) | U(CAP_SYS_PTRACE) | U(CAP_NET_ADMIN) | U(CAP_NET_RAW) |
                   U(CAP_NET_BIND_SERVICE) | U(CAP_SYS_TIME) | U(CAP_SYSLOG) |
                   U(CAP_SYS_ADMIN), "1");
    t_klatka_roota("init", 1, U(CAP_KILL) | U(CAP_SYS_BOOT), "2");
#undef U
    r = zapytaj(k1_komunikat_nowy(K1_KOM_TEST_PROBA, 0, 0, 0, 0, 0, 0), NULL, 60);
    check(r == 0, "NEGATYWNY: z klatki nadzorcy nie da się montować, ładować kodu do jądra, dotknąć PID 1 ani wyjść do plików",
          "wynik próby %d (0 = wszystko zablokowane)", r);
}

static void t_klatka(const char *nazwa, int uid, const char *const *fds)
{
    t_klatka_grupy(nazwa, nazwa, 0, uid, fds);
}

/* ADR 0139: the kernel never takes the last 32 MiB of what the desktop needs (its programs' pages too); an application has none */
static void t_chroniona(void)
{
    char e[32], g[32], a[32];
    read_file("/rdzen/jadro/sys/fs/cgroup/ekran/memory.min", e, sizeof e);
    read_file("/rdzen/jadro/sys/fs/cgroup/gui/memory.min", g, sizeof g);
    read_file("/rdzen/jadro/sys/fs/cgroup/skarbiec/memory.min", a, sizeof a);
    check(strtoull(e, NULL, 10) == 32u << 20 && strtoull(g, NULL, 10) == 32u << 20 && strtoull(a, NULL, 10) == 0,
          "pulpit: chroniona pamięć ekranu i gui (memory.min), skarbiec bez niej", "ekran %s, gui %s, skarbiec %s", e, g, a);
}

void t_klatki(void)
{
    /* ekran keeps the core's file of spare characters for its clients (0.31.0, ADR 0123); nadzorca sends it after the
     * start, so a slow machine is checked before it comes, a fast one after */
    static const char *const fd_ekran[] = { "/rdzen/jadro/dev/null", "pipe:", "socket:", "/rdzen/jadro/dev/dri/card",
                                            "/memfd:", "/rdzen/czcionki/znaki", NULL };
    static const char *const fd_wejscie[] = { "/rdzen/jadro/dev/null", "pipe:", "socket:", "/rdzen/jadro/dev/input/event",
                                              NULL };
    static const char *const fd_okna[] = { "/rdzen/jadro/dev/null", "pipe:", "socket:", "/memfd:", NULL };
    /* skarbiec: the K1-DANE partition (sda1 in the test machine) and nothing else */
    static const char *const fd_skarbiec[] = { "/rdzen/jadro/dev/null", "pipe:", "socket:", "/memfd:",
                                               "/rdzen/jadro/dev/sd", NULL };
    /* siec (0.9.0): its channel; the packet socket only with a card that has a cable (none in this machine) */
    static const char *const fd_siec[] = { "/rdzen/jadro/dev/null", "pipe:", "socket:", NULL };
#define X_APL(n, apl_, profil_, uid_, program_, ...) { apl_, program_, uid_ },
    static const struct { int apl; const char *nazwa; int uid; } apl[] = { K1_APLIKACJE(X_APL) };
#undef X_APL
    size_t i;
    int j;
    t_klatka("skarbiec", K1_UID_SKARBIEC, fd_skarbiec);
    t_klatka("ekran", K1_UID_EKRAN, fd_ekran);
    t_klatka("wejscie", K1_UID_WEJSCIE, fd_wejscie);
    t_klatka("siec", K1_UID_SIEC, fd_siec);
    for (j = 0; j < 100 && find_process("gui") == 0; j++)
        msleep(100);
    t_klatka("gui", K1_UID_GUI, fd_okna);
    t_chroniona();
    /* Applications are started on request (here: of the test channel, normally of gui) */
    for (i = 0; i < sizeof apl / sizeof apl[0]; i++)
        zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM, 0, apl[i].apl, 0, 0, 0, 0), NULL, 10);
    for (i = 0; i < sizeof apl / sizeof apl[0]; i++) {
        for (j = 0; j < 150 && find_process(apl[i].nazwa) == 0; j++)
            msleep(100);
        msleep(500);
        t_klatka(apl[i].nazwa, apl[i].uid, fd_okna);
    }
}

/* Probes: this program in the sandbox of a service, trying forbidden things (see proba()). */
void t_proby(void)
{
    int p;
    for (p = 1; p <= K1_PROFIL_MAKS; p++) { /* every profile of k1_uslugi.h */
        int r = zapytaj(k1_komunikat_nowy(K1_KOM_TEST_PROBA, 0, p, 0, 0, 0, 0), NULL, 60);
        check(r == 0, "NEGATYWNY: w klatce usługi nie da się podnieść uprawnień, uciec ani wołać zabronionych funkcji jądra",
              "klatka %s: wynik próby %d (0 = wszystko zablokowane)", k1_profil_program(p), r);
    }
}

void t_screen_crash(void)
{
    long ekran = find_process("ekran"), wejscie = find_process("wejscie"), pp = getppid(), nowy = 0, nowe_wej = 0;
    int killed = ekran > 0 && kill((pid_t)ekran, SIGSEGV) == 0, i;
    msleep(300);
    check(killed && getppid() == pp && kill((pid_t)pp, 0) == 0 && kill(1, 0) == 0,
          "NEGATYWNY: awaria procesu ekran nie zatrzymuje systemu (nadzorca i init działają)", "ekran=%ld", ekran);
    for (i = 0; i < 150; i++) {
        nowy = find_process("ekran");
        nowe_wej = find_process("wejscie");
        if (nowy > 0 && nowy != ekran && holds_card(nowy) && nowe_wej > 0 && nowe_wej != wejscie)
            break;
        msleep(100);
    }
    check(nowy > 0 && nowy != ekran && holds_card(nowy) && nowe_wej > 0 && nowe_wej != wejscie,
          "nadzorca uruchamia ponownie ekran (i jego klientów) po awarii", "ekran %ld → %ld, wejscie %ld → %ld", ekran,
          nowy, wejscie, nowe_wej);
}

/* Restart rules: a service that keeps failing is disabled instead of restarting forever. */
void t_restart_limit(void)
{
    long pid = 0;
    int zabite = 0, i, j;
    for (i = 0; i < K1_RESTARTY_TEST; i++) {
        for (j = 0; j < 120 && (pid = find_process("wejscie")) <= 0; j++)
            msleep(100);
        if (pid <= 0)
            break;
        if (kill((pid_t)pid, SIGKILL) == 0)
            zabite++;
        for (j = 0; j < 50 && find_process("wejscie") == pid; j++)
            msleep(100);
    }
    msleep(6000);
    pid = find_process("wejscie");
    check(zabite == K1_RESTARTY_TEST && pid == 0,
          "usługa, która ciągle pada, zostaje wyłączona (limit restartów)", "zabito %d razy, teraz wejscie=%ld", zabite,
          pid);
}
