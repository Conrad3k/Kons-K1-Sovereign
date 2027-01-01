/* K1 in-system test — 0.33.0 (ADR 0134): signed kernel modules, sterowniki.img, and ladowacz sandbox. */
#include "k1_test.h"

#include "k1_moduly.h"

#define STER_KAT "/rdzen/jadro/sterowniki"
#define BEZ_PODPISU "/rdzen/system/modul-bez-podpisu.ko"

static void pole_statusu(long pid, const char *pole, char *out, size_t size)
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

static void t_klatka_ladowacza(void)
{
    long pid = find_process("ladowacz");
    char v[128], ocz[64], path[96], grupa[64], pids[16];
    int ok_uid, ok_caps = 1, ok_sec, ok_cg;

    if (pid <= 0) {
        check(0, "proces ladowacz działa w swojej klatce", "brak procesu ladowacz");
        return;
    }
    snprintf(ocz, sizeof ocz, "%d\t%d\t%d\t%d", K1_UID_LADOWACZ, K1_UID_LADOWACZ, K1_UID_LADOWACZ, K1_UID_LADOWACZ);
    pole_statusu(pid, "Uid", v, sizeof v);
    ok_uid = strcmp(v, ocz) == 0;
    pole_statusu(pid, "Gid", v, sizeof v);
    ok_uid &= strcmp(v, ocz) == 0;
    pole_statusu(pid, "Groups", v, sizeof v);
    ok_uid &= v[0] == '\0';
    check(ok_uid, "ladowacz: własny UID/GID (116), bez grup dodatkowych", "uid/gid=%s", v);

    snprintf(ocz, sizeof ocz, "%016llx", (unsigned long long)(UINT64_C(1) << CAP_SYS_MODULE));
    {
        static const char *const maja[] = { "CapPrm", "CapEff", "CapBnd" };
        static const char *const puste[] = { "CapInh", "CapAmb" };
        for (size_t i = 0; i < 3; i++) {
            pole_statusu(pid, maja[i], v, sizeof v);
            ok_caps &= strcmp(v, ocz) == 0;
        }
        for (size_t i = 0; i < 2; i++) {
            pole_statusu(pid, puste[i], v, sizeof v);
            ok_caps &= strcmp(v, "0000000000000000") == 0;
        }
    }
    check(ok_caps, "ladowacz: wyłącznie CAP_SYS_MODULE (także w zbiorze granicznym), bez przekazywania dalej", "oczekiwano %s",
          ocz);
    pole_statusu(pid, "NoNewPrivs", v, sizeof v);
    check(strcmp(v, "1") == 0, "ladowacz: PR_SET_NO_NEW_PRIVS", "NoNewPrivs=%s", v);
    pole_statusu(pid, "Seccomp", v, sizeof v);
    ok_sec = strcmp(v, "2") == 0;
    pole_statusu(pid, "Seccomp_filters", v, sizeof v);
    ok_sec &= strcmp(v, "2") == 0;
    check(ok_sec, "ladowacz: seccomp w trybie filtra (własna biała lista + zakaz execve)", "filtry=%s", v);

    snprintf(path, sizeof path, "/rdzen/jadro/proc/%ld/cgroup", pid);
    read_file(path, grupa, sizeof grupa);
    read_file("/rdzen/jadro/sys/fs/cgroup/ladowacz/pids.max", pids, sizeof pids);
    read_file("/rdzen/jadro/sys/fs/cgroup/ladowacz/memory.max", v, sizeof v);
    ok_cg = strcmp(grupa, "0::/ladowacz") == 0 && strtoul(pids, NULL, 10) == 7 && strtoull(v, NULL, 10) > 0;
    check(ok_cg, "ladowacz: własna cgroup z limitem pamięci i procesów (pids.max=7: ten, który pilnuje, i jego pracownicy)", "%s pids.max=%s memory.max=%s", grupa,
          pids, v);
}

static void t_podpis_modulow(const struct k1_mod_indeks *idx)
{
    int fd, out, e;
    long r;
    struct stat st;
    char zrodlo[192], *buf;
    const char *kopia = SCRATCH "/zly-modul.ko";

    /* NEGATIVE: unsigned .ko must be rejected by the kernel (CONFIG_MODULE_SIG_FORCE=y) */
    fd = open(BEZ_PODPISU, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        check(0, "NEGATYWNY: niepodpisany moduł odrzucony przez jądro (EKEYREJECTED)", "open %s: %s", BEZ_PODPISU,
              strerror(errno));
    } else {
        errno = 0;
        r = syscall(SYS_finit_module, fd, "", 0);
        e = errno;
        close(fd);
        check(r == -1 && e == EKEYREJECTED, "NEGATYWNY: niepodpisany moduł odrzucony przez jądro (EKEYREJECTED)",
              "r=%ld errno=%d", r, e);
    }

    /* NEGATIVE: signed .ko with 1 flipped byte must be rejected by the kernel */
    if (idx->n_modulow == 0) {
        check(0, "NEGATYWNY: podpisany moduł ze zmienionym bajtem odrzucony przez jądro", "pusty indeks");
        return;
    }
    snprintf(zrodlo, sizeof zrodlo, STER_KAT "/%s", k1_moduly_sciezka(idx, 0));
    fd = open(zrodlo, O_RDONLY | O_CLOEXEC);
    if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 64) {
        if (fd >= 0)
            close(fd);
        check(0, "NEGATYWNY: podpisany moduł ze zmienionym bajtem odrzucony przez jądro", "open/stat %s", zrodlo);
        return;
    }
    buf = malloc((size_t)st.st_size);
    if (buf == NULL || read(fd, buf, (size_t)st.st_size) != st.st_size) {
        free(buf);
        close(fd);
        check(0, "NEGATYWNY: podpisany moduł ze zmienionym bajtem odrzucony przez jądro", "odczyt %s", zrodlo);
        return;
    }
    close(fd);
    buf[st.st_size / 2] ^= 1;
    out = open(kopia, O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0600);
    if (out < 0 || write(out, buf, (size_t)st.st_size) != st.st_size) {
        free(buf);
        if (out >= 0)
            close(out);
        unlink(kopia);
        check(0, "NEGATYWNY: podpisany moduł ze zmienionym bajtem odrzucony przez jądro", "zapis kopii");
        return;
    }
    free(buf);
    close(out);
    fd = open(kopia, O_RDONLY | O_CLOEXEC);
    errno = 0;
    r = fd >= 0 ? syscall(SYS_finit_module, fd, "", 0) : 0;
    e = errno;
    if (fd >= 0)
        close(fd);
    unlink(kopia);
    check(r == -1 && (e == EKEYREJECTED || e == EBADMSG),
          "NEGATYWNY: podpisany moduł ze zmienionym bajtem odrzucony przez jądro (EKEYREJECTED)", "r=%ld errno=%d", r, e);
}

static void t_zaladowane_moduly(void)
{
    static const char *const ciezkie[] = { "amdgpu ", "i915 ", "iwlwifi ", "rtw89_core ", "mt7921e ", "bluetooth " };
    const char *mnt = SCRATCH "/proc-mod";
    char buf[8192] = "", zle[256] = "";
    if (mkdir(mnt, 0700) != 0 || mount("proc", mnt, "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC, NULL) != 0) {
        check(0, "nieużywane ciężkie sterowniki nie są załadowane w QEMU", "mount proc: %s", strerror(errno));
        return;
    }
    read_file(SCRATCH "/proc-mod/modules", buf, sizeof buf);
    umount2(mnt, 0);
    rmdir(mnt);
    for (size_t i = 0; i < sizeof ciezkie / sizeof ciezkie[0]; i++) {
        if (strncmp(buf, ciezkie[i], strlen(ciezkie[i])) == 0) {
            strncat(zle, ciezkie[i], sizeof zle - strlen(zle) - 1);
            continue;
        }
        char wz[32];
        snprintf(wz, sizeof wz, "\n%s", ciezkie[i]);
        if (strstr(buf, wz) != NULL)
            strncat(zle, ciezkie[i], sizeof zle - strlen(zle) - 1);
    }
    check(zle[0] == '\0', "ciężkie sterowniki innego sprzętu (amdgpu, i915, Wi-Fi, Bluetooth) nie ładują się w QEMU",
          "załadowane: %s", zle[0] ? zle : "(żaden)");
}

void t_moduly(void)
{
    unsigned long f = vfs_flags(STER_KAT);
    struct stat st;
    struct k1_mod_indeks idx;
    void *map = MAP_FAILED;
    int fd, ok_idx = 0;

    memset(&idx, 0, sizeof idx);
    check(fs_type(STER_KAT) == SQUASHFS_MAGIC && f != ~0UL && (f & ST_RDONLY) && (f & ST_NOSUID) && (f & ST_NODEV) &&
              (f & ST_NOEXEC),
          "/rdzen/jadro/sterowniki: SquashFS zamontowany ro,nosuid,nodev,noexec", "f_flag=%#lx", f);
    fd = open(STER_KAT "/indeks.bin", O_RDONLY | O_CLOEXEC);
    if (fd >= 0 && fstat(fd, &st) == 0 && st.st_size > 0 && (uint64_t)st.st_size <= K1_MOD_INDEKS_MAKS) {
        map = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (map != MAP_FAILED && k1_moduly_otworz(map, (size_t)st.st_size, &idx) == 0 && idx.n_modulow > 50 &&
            idx.n_wzorcow > 100)
            ok_idx = 1;
    }
    if (fd >= 0)
        close(fd);
    check(ok_idx, "indeks modułów K1M1 poprawny i kompletny w obrazie sterowników", "modułów=%u wzorców=%u", idx.n_modulow,
          idx.n_wzorcow);
    t_klatka_ladowacza();
    t_podpis_modulow(&idx);
    t_zaladowane_moduly();
    if (map != MAP_FAILED)
        munmap(map, (size_t)st.st_size);
}
