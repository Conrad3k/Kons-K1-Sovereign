/* K1 nadzorca — sandbox profiles of the services (ADR 0007). Part of nadzorca (see main.c). */
#include "nadzorca.h"
#include "ioctle_karty.h"
#include "k1_bt.h"

#include <linux/falloc.h>
#include <sound/asound.h>
#include <sched.h>

static const long sc_wejscie[] = { 0 };
static const struct k1_warunek wa_wejscie[] = { { SYS_ioctl, 1, 0xff00u, 'E' << 8 } }; /* evdev only */
/* ekran: + memfd for the settings it saves in skarbiec; the card's ioctls by their numbers (wa_ekran: ioctle_karty.h) */
static const long sc_ekran[] = { SYS_memfd_create };

/* skarbiec: reads/writes its partition (fd from us), randomness for keys, memfd for data,
 * sysinfo for the Argon2 memory size. No open: Landlock without paths. */
static const long sc_skarbiec[] = { SYS_pread64, SYS_pwrite64, SYS_fdatasync, SYS_getrandom, SYS_memfd_create,
                                    SYS_sysinfo };
/* czytnik (0.8.0 step 3, ADR 0031): reads the stick we open for it (read only), hands files over in sealed memfd. */
static const long sc_czytnik[] = { SYS_pread64, SYS_memfd_create };
/* pisarz (0.30.0, ADR 0116): writes onto the stick we open for it after a gesture; it hands nothing over. */
static const long sc_pisarz[] = { SYS_pread64, SYS_pwrite64, SYS_fdatasync };
/* zwiadowca (0.31.0, ADR 0122): reads the partition or the disk it gets (open for reading only) and writes its answer into
 * nadzorca's memfd. */
static const long sc_zwiadowca[] = { SYS_pread64, SYS_pwrite64 };
/* dekoder (0.8.0 step 4, ADR 0032): reads the file and hands the picture over in sealed memfd — nothing else. */
static const long sc_dekoder[] = { SYS_memfd_create };
/* gui and applications: shared memory for their surfaces, nothing else. */
static const long sc_okna[] = { SYS_memfd_create, SYS_ftruncate };
/* instalator: the two devices it gets from us, randomness for the GPT GUIDs. No open. */
static const long sc_instalator[] = { SYS_pread64, SYS_pwrite64, SYS_fdatasync, SYS_getrandom };
/* siec (0.9.0, ADR 0039): randomness for the DHCP transaction numbers. It sends and receives on the packet socket we
 * give it (sendto/recvfrom: the base) — no socket, setsockopt, bind or ioctl: it can neither open another socket nor
 * change the filter on this one (SO_LOCK_FILTER), nor set an address (nadzorca does, on its request). */
static const long sc_siec[] = { SYS_getrandom, SYS_memfd_create }; /* 0.9.1: memfd for its data in skarbiec */

/* lacznik (0.31.0, ADR 0124): randomness for the numbers of its DNS questions; it reads and writes the two sockets it gets (the
 * base) and maps the VMM's window — no socket, connect, memfd or open. */
static const long sc_lacznik[] = { SYS_getrandom };
/* filmy (0.10.9 step 2, ADR 0049 pkt 3): the card through the ioctls of i965 on its render node, the only device it gets
 * (wa_filmy: ioctle_karty.h); getuid/geteuid — libva compares them before it reads its environment (va.c). Its window from
 * the client (mmap, base). No open, no memfd, no socket. */
static const long sc_filmy[] = { SYS_getuid, SYS_geteuid };
/* posrednik (0.10.9 step 5, ADR 0049 pkt 7): the card through the ioctls its requests become, on its render nodes
 * (ioctle_karty.h: in the table every family's; a broker runs with its card's — klatka_posrednika). Its window and the shared memory from the client (mmap, base), the copies of fences
 * (fcntl F_DUPFD_CLOEXEC, base), the dma-buf for the VMM (sendmsg, base). Nothing beyond the base: no open, no memfd, no
 * socket. */
static const long sc_posrednik[] = { 0 };

/* bluetooth (0.31.5, ADR 0127): a device that opens a channel to K1 by itself (accept4 on the listening sockets from
 * nadzorca) and where it calls from; whether a connection stands and how large its packets are (getsockopt: SO_ERROR and
 * L2CAP_OPTIONS only); randomness for the codes a user types on an old keyboard; memfd for its data in skarbiec and for the
 * ring dzwiek fills (ftruncate). No socket,
 * bind, connect or setsockopt: it cannot open a channel nadzorca did not agree to, nor lower the security of one. */
static const long sc_bluetooth[] = { SYS_accept4, SYS_getrandom, SYS_memfd_create, SYS_ftruncate };
static const struct k1_warunek wa_bluetooth[] = { { SYS_getsockopt, 2, 0xffffffffu, SO_ERROR },
                                                   { SYS_getsockopt, 2, 0xffffffffu, K1_BT_L2CAP_OPTIONS } };

/* dzwiek (0.12.0 step 1, ADR 0054 T2): the card through the ALSA ioctls it uses, each by its number — on the playback
 * node: its name, the format, the start values, prepare, write frames, stop and free its buffer; on the controls: the
 * card's name, the list of controls, a control's description, value and dB scale, a new value. Not: ELEM_ADD/REPLACE/
 * REMOVE (no controls of its own), TLV_WRITE/COMMAND, POWER, mmap of the status pages (SYNC_PTR), LINK. Its clients'
 * rings from the clients (mmap read only, base). 0.13.5 (ADR 0065): the recording node of the same card — the same
 * ioctls and READI_FRAMES (read frames; its start is the first read, not START); the ring of a client that hears the
 * microphone mapped for writing (base: never executable). No open, no memfd, no socket. */
static const long sc_dzwiek[] = { 0 };
static const struct k1_warunek wa_dzwiek[] = {
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_PCM_IOCTL_INFO },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_PCM_IOCTL_HW_PARAMS },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_PCM_IOCTL_HW_FREE },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_PCM_IOCTL_SW_PARAMS },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_PCM_IOCTL_PREPARE },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_PCM_IOCTL_WRITEI_FRAMES },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_PCM_IOCTL_READI_FRAMES }, /* 0.13.5: the microphone's frames */
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_PCM_IOCTL_DROP },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_CTL_IOCTL_CARD_INFO },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_CTL_IOCTL_ELEM_LIST },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_CTL_IOCTL_ELEM_INFO },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_CTL_IOCTL_ELEM_READ },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_CTL_IOCTL_ELEM_WRITE },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_CTL_IOCTL_TLV_READ },
    { SYS_ioctl, 1, 0xffffffffu, (uint32_t)SNDRV_CTL_IOCTL_SUBSCRIBE_EVENTS }, /* step 2: the headphone jack's events */
};

/* the VMM of a zone (0.10.0, ADR 0042 T1, T3): the machine through KVM ioctls only (type 0xAE: on /dev/kvm, the machine
 * and its processors — nadzorca gives it no other device, so the type is enough: S2); guest memory and its window from
 * memfd (ftruncate: RLIMIT_FSIZE is the guest's memory); eventfd for the interrupts (irqfd) and to wake its main
 * thread; a thread per processor (clone with CLONE_THREAD only, futex for their lock); getrandom for virtio-rng;
 * pread64 for the zone kernel and image (read only, from nadzorca). No open, no socket: Landlock and the list. */
/* 0.10.0 step 2 (ADR 0043 T9): shutdown — a connection's half-close; getsockopt only SO_ERROR — whether a TCP socket
 * from nadzorca connected (the VMM never opens a socket itself: no socket, connect, bind) */
static const long sc_strefa[] = { SYS_memfd_create, SYS_ftruncate, SYS_eventfd2, SYS_futex, SYS_getrandom, SYS_pread64,
                                  SYS_shutdown };
/* ADR 0099: setpriority only to 0 — the threads of the zone's processors give up the priority of the VMM (kvm.c) — and (ADR 0139)
 * to ST_NICE_UKRYTA while nobody sees or hears the zone: behind what the user sees
 * 0.10.1 step 2 (ADR 0044 T2): fallocate only to punch a hole keeping the size — the balloon gives the guest's free
 * pages back to K1 out of the memfd of its memory (strefa/balon.c); never to grow or to allocate */
static const struct k1_warunek wa_strefa[] = { { SYS_ioctl, 1, 0xff00u, 0xae00u },
                                                { SYS_clone, 0, CLONE_THREAD, CLONE_THREAD },
                                                { SYS_getsockopt, 2, 0xffffffffu, SO_ERROR },
                                                { SYS_setpriority, 2, 0xffffffffu, 0 },
                                                { SYS_setpriority, 2, 0xffffffffu, K1_STREFA_NICE_UKRYTA },
                                                { SYS_fallocate, 1, 0xffffffffu,
                                                  FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE } };

/* The processor's order (ADR 0099): what the user sees, hears and does goes before what computes. PIERWSI — the picture, the
 * input, the sound, the desktop and the two that serve a zone's picture (a frame waits for them): short work on every
 * event, so a large share (nice -10) and a slice of 1 ms, which lets them in at once when a processor is busy. The VMM's own
 * threads (disk, sound, network, window of a zone) — a little before the programs; the zone's processors themselves go
 * back to the ordinary 0 (strefa/kvm.c), as every application. Everything else: 0.
 * ADR 0139: their memory too — when the computer runs short, the kernel drops page cache, and K1's programs are page cache: read
 * from the disk again and again, the whole desktop stood. 32 MiB of each of PIERWSI stays, whatever happens. */
#define PIERWSI .pierwszenstwo = -10, .odcinek_us = 1000, .chronione = 32u << 20
#define PIERWSZENSTWO_STREFY (-4)

/* The sandbox of each system service: KLATKA_<NAME> for every row of K1_SYSTEM (k1_uslugi.h) — its system calls and
 * limits, with the reason; the name and the UID come from the row. A row without its KLATKA_ does not build. */
#define KLATKA_WEJSCIE .wywolania = sc_wejscie, .warunki = wa_wejscie, .n_warunkow = N(wa_wejscie), .pamiec = 8u << 20, \
                       .pliki = 48, PIERWSI
/* ekran: + the wallpaper photo (0.8.0: up to 16 MiB, saved in skarbiec in memfd of 1 MiB); files: its own, a channel of
 * each client and up to K1_STREFA_BUFORY dma-bufs of the card for each zone's window (0.16.5; 0.26.0: with the zones) */
/* 0.29.0 (ADR 0110): 40 MB for the curtain's own picture (4096×2160 × 4 B), held only while it hangs; 0.30.0 (ADR 0113):
 * 40 MB for the last picture of a window that goes, held for a fraction of a second */
#define KLATKA_EKRAN .wywolania = sc_ekran, .n_wywolan = N(sc_ekran), .warunki = wa_ekran, .n_warunkow = N(wa_ekran), \
                     .pamiec = 256u << 20, .pliki = 80 + K1_STREFY_MAKS * (K1_STREFA_BUFORY + 1), .rozmiar_pliku = 2u << 20, \
                     PIERWSI
/* the boot password screen: like the shell, no files; password → skarbiec on fd 6. One full-screen
 * panel: RLIMIT_FSIZE (it limits memfd_create+ftruncate too) fits two halves of 4096×2160 (0.7.5). */
#define KLATKA_LOGOWANIE .wywolania = sc_okna, .n_wywolan = N(sc_okna), .pamiec = 96u << 20, .pliki = 32, \
                         .rozmiar_pliku = 72u << 20
/* skarbiec: Argon2id needs up to 256 MiB (ADR 0015); memfd up to a whole file of 16 MiB (0.8.0, ADR 0029; since 0.8.1
 * a piece of 1 MiB, or a whole picture for dekoder of up to 16 MiB; RLIMIT_FSIZE does not apply to the block device:
 * block/fops.c blkdev_write_iter has no rlimit check). Files: 5 of its own, the client channels (K1_SKARB_NARAZ) and a
 * memfd waiting with a reply for each client whose channel is full (src/skarbiec/zalegle.h). */
#define KLATKA_SKARBIEC .wywolania = sc_skarbiec, .n_wywolan = N(sc_skarbiec), .pamiec = 320u << 20,                 \
                        .pliki = 8 + 2 * K1_SKARB_NARAZ,                                                           \
                        .rozmiar_pliku = 24u << 20
/* gui: the desktop layer (0.7.5) is one full-screen surface — RLIMIT_FSIZE for two halves of 4096×2160,
 * memory for it and the panels. Its arrangement in skarbiec on fd 6. */
#define KLATKA_GUI .wywolania = sc_okna, .n_wywolan = N(sc_okna), .pamiec = 128u << 20, .pliki = 32, \
                   .rozmiar_pliku = 72u << 20, PIERWSI
/* (ADR 0018): the program that writes the disk — no window, no paths, only the source and the
 * target device we open for it; RLIMIT_FSIZE does not apply to block devices (see skarbiec). 128 MiB: the front and the
 * back of an update package (at most 8 + 24 MiB, k1_paczka.h) plus the page cache and dirty pages of the block devices
 * charged to this cgroup on slow disks (as in KLATKA_PISARZ; instalator flushes every 16 MiB). RLIMIT_FSIZE —
 * the announcement it writes into the memfd from nadzorca (at most 8 KiB). */
#define KLATKA_INSTALATOR .wywolania = sc_instalator, .n_wywolan = N(sc_instalator), .pamiec = 128u << 20, .pliki = 16, \
                          .rozmiar_pliku = 16u << 10
/* the USB stick reader: no window, no paths, the stick read only; RLIMIT_FSIZE: since 0.8.1 one piece of 1 MiB + its
 * name (the limit of 0.8.0, one file of 16 MiB, kept: ADR 0034 supplement); memory for the readers of all the sticks
 * (0.30.0: K1_PENDRIVE_MAKS processes, up to 16 MiB each with the entries of two large folders, and the pieces on the way) */
#define KLATKA_CZYTNIK .wywolania = sc_czytnik, .n_wywolan = N(sc_czytnik), .pamiec = 96u << 20, .pliki = 24, \
                       .rozmiar_pliku = 17u << 20
/* the stick writer: its state and tables about 2 MiB, a piece of 1 MiB; the rest of its memory is what waits in the kernel on
 * its way to a slow stick (dirty pages of the block device are charged here). RLIMIT_FSIZE 0: it grows no file, and a block
 * device has no such limit (see skarbiec). Descriptors: its channel, the stick, a piece. */
#define KLATKA_PISARZ .wywolania = sc_pisarz, .n_wywolan = N(sc_pisarz), .pamiec = 96u << 20, .pliki = 16, \
                      .rozmiar_pliku = 0
/* zwiadowca: one question, its answer (at most 34 KiB: RLIMIT_FSIZE 64 KiB) and tables of the same size; 4 MiB; 5 s of processor
 * time (it takes milliseconds); descriptors: its log, the memfd, the source */
#define KLATKA_ZWIADOWCA .wywolania = sc_zwiadowca, .n_wywolan = N(sc_zwiadowca), .pamiec = 4u << 20, .pliki = 8, \
                         .rozmiar_pliku = 64u << 10, .czas_cpu = 5
/* the picture decoder (SPEC §7; limits: k1_dekoder.h, 0.8.2 step 3): the file, the pixels of a photo of up to 100 Mpx
 * and the work area of a progressive JPEG (100 Mpx: 0.8 GiB measured) fit in K1_DEK_PAMIEC; RLIMIT_AS above it, so
 * that a picture too large for it fails as "no memory" (malloc) and not as a killed process; cgroup a little more
 * (page tables, the memfd it gives). dekoder.c lowers both on a computer with less than 8 GB. RLIMIT_FSIZE: the
 * largest picture it gives (2560 × 1600 × 4); 20 s of processor time (100 Mpx progressive: 2.3 s on the build
 * computer) */
#define KLATKA_DEKODER .wywolania = sc_dekoder, .n_wywolan = N(sc_dekoder),                                         \
                       .pamiec = (uint64_t)K1_DEK_PAMIEC + K1_DEK_ZAPAS + (64u << 20), .pliki = 8,                 \
                       .rozmiar_pliku = 17u << 20, .czas_cpu = 20, .przestrzen = (uint64_t)K1_DEK_PAMIEC + K1_DEK_ZAPAS

/* the music decoder (0.17.5, ADR 0084; k1_muzyka.h): the file (up to K1_MUZ_MAKS_BAJTY) and the work of the decoders in
 * its address space (K1_MUZ_PAMIEC + K1_MUZ_ZAPAS: a file too large fails as "no memory", not as a killed process); in
 * its cgroup also the samples it gives (the memfd of each part stays charged to it while Muzyka plays them — Muzyka lets
 * the old track go before it asks for the next one): the same + 64 MiB. RLIMIT_FSIZE: one part (11.5 MB). Processor
 * time: 20 min of 192 kHz through the filter of 576 taps — about 60 s on an X230; 300 s. Descriptors: its channel, a
 * piece, a part. Seccomp: base + memfd_create, as the picture decoder. */
#define KLATKA_DEKODER_MUZYKI .wywolania = sc_dekoder, .n_wywolan = N(sc_dekoder),                                  \
                              .pamiec = (uint64_t)K1_MUZ_PAMIEC + K1_MUZ_ZAPAS + (64u << 20), .pliki = 16,         \
                              .rozmiar_pliku = 16u << 20, .czas_cpu = K1_MUZ_CZAS_CPU,                             \
                              .przestrzen = (uint64_t)K1_MUZ_PAMIEC + K1_MUZ_ZAPAS

/* siec: the channel, the packet socket and (0.9.0 step 8) up to K1_SIEC_ZRODLA_MAKS UDP sockets to time servers from
 * nadzorca; 0.9.1: the channel to skarbiec, Ustawienia's channel, the EAPOL socket, a memfd for skarbiec — 24
 * descriptors; tens of kilobytes of state (the scan result: 132 KiB); 8 MiB like wejscie. RLIMIT_FSIZE (it limits
 * the memfd it writes too — SIGXFSZ): the remembered networks for skarbiec, 1064 B (pamiec.h) — 64 KiB. */
#define KLATKA_SIEC .wywolania = sc_siec, .n_wywolan = N(sc_siec), .pamiec = 8u << 20, .pliki = 24, \
                    .rozmiar_pliku = 64u << 10

/* the sound service: its clients' rings (64 KiB of S16, 128 KiB of F32 — a zone's; 0.13.5: as many again for the
 * microphone: 256 KiB a client at most), its period buffers (0.12.3: floats, 8 KiB each); 16 MiB. Descriptors: its
 * channel, the card's three nodes, the clients (K1_DZW_NARAZ) and a ring while it opens. RLIMIT_FSIZE 0. */
#define KLATKA_DZWIEK .wywolania = sc_dzwiek, .warunki = wa_dzwiek, .n_warunkow = N(wa_dzwiek), .pamiec = 16u << 20, \
                      .pliki = 12 + K1_DZW_NARAZ, .rozmiar_pliku = 0, PIERWSI

/* bluetooth (0.31.5): its log, the two channels, the control of the adapter, the listening sockets, a control and a data channel
 * of each device it can serve at once, /dev/uhid nodes, the clients, the sound's ring, a memfd — 48; state in tens of
 * kilobytes, the descriptors of the remembered keyboards and mice (4 KiB each), the encoder; 16 MiB. RLIMIT_FSIZE: the
 * remembered devices for skarbiec (pamiec.h). Sound goes through it: PIERWSI. */
#define KLATKA_BLUETOOTH .wywolania = sc_bluetooth, .n_wywolan = N(sc_bluetooth), .warunki = wa_bluetooth, \
                         .n_warunkow = N(wa_bluetooth), .pamiec = 16u << 20, .pliki = 48, .rozmiar_pliku = 128u << 10, PIERWSI

/* the film decoder (k1_filmy.h, T8): the card's buffers up to K1_FILMY_PAMIEC (counted in its cgroup: i915 charges them
 * to the process that fills them, mm/shmem.c — S26) + 96 MiB: the code with i965 and libva, the window (25 MiB), its copy
 * of a request (9 MiB), the driver's own buffers. RLIMIT_FSIZE 0: it grows no file. */
#define KLATKA_FILMY .wywolania = sc_filmy, .n_wywolan = N(sc_filmy), .warunki = wa_filmy, .n_warunkow = N(wa_filmy), \
                     .pamiec = K1_FILMY_PAMIEC + (96u << 20), .pliki = 16, .rozmiar_pliku = 0, PIERWSI

/* the graphics broker (k1_posrednik.h, T14): the card's buffers up to K1_POSR_PAMIEC (charged to the cgroup of the
 * process that fills them — the broker when the card binds them, the VMM when the guest touches them through its mapping:
 * S26, plan T14) + K1_POSR_ZAPAS: the code, its copy of a stream (1 MiB), the window and the shared memory (2 MiB), the
 * table of buffers, the card driver's own allocations (0.20.0: 128 MiB, before 32). A zone's broker gets more for its
 * buffers when the computer has it (karta.c: k1_posr_pamiec — 0.20.0, the GPU report G2). RLIMIT_FSIZE 0: it grows no
 * file. Files (0.16.5, the GPU report S3; 0.20.0, G3: 4096, before 1024) — K1_POSR_GOSCIE render nodes of
 * the guest contexts (amdgpu, 0.14.8 step 5), the last fence of each timeline (K1_POSR_GOSCIE × K1_POSR_PIERSCIENIE at
 * most), K1_POSR_PLOTY_MAKS fences waited for and the dma-bufs waiting in its queue to the VMM; without a fd left an
 * amdgpu batch is waited for in place (amdgpu_cs.c), i915 refuses the batch. */
#define KLATKA_POSREDNIK .wywolania = sc_posrednik, .warunki = wa_posrednik, .n_warunkow = N(wa_posrednik), \
                         .pamiec = K1_POSR_PAMIEC + K1_POSR_ZAPAS, .pliki = 4096,                                      \
                         .rozmiar_pliku = 0, PIERWSI

/* a zone's connector (0.31.0, ADR 0124): the window with the first bytes of the zone's connections (read only, 64 KiB), the names
 * it looks up (40 KiB); descriptors: its log, the channel to the VMM, the DNS socket and the one that replaces it; it writes no file.
 * Each new connection of a page waits for it: the priority of the VMM's own threads. */
#define KLATKA_LACZNIK .wywolania = sc_lacznik, .n_wywolan = N(sc_lacznik), .pamiec = 8u << 20, .pliki = 12, \
                       .rozmiar_pliku = 0, .pierwszenstwo = PIERWSZENSTWO_STREFY

const struct k1_profil profile[K1_PROFIL_MAKS + 1] = {
#define X_S(n, profil_, uid_, program_, ...) [K1_PROFIL_##n] = { .nazwa = program_, .uid = uid_, KLATKA_##n },
    K1_SYSTEM(X_S)
#undef X_S
    /* applications (k1_uslugi.h): windows only — what else an application gets comes from us on its
     * channels (k1_uslugi.h, kanaly.h). 32 MiB each; Podgląd 128 MiB (0.8.2, ADR 0037): the picture from dekoder (up to 1600 × 1600,
     * 10 MiB) and the same turned, so that zooming in has pixels to show — two times what fits in 32 MiB with the list
     * of files and the window. Muzyka 64 MiB (0.17.5): the descriptions of its library and the ring; the samples it plays
     * are counted in the music decoder's cgroup (KLATKA_DEKODER_MUZYKI). */
#define X_APL(n, a_, p_, uid_, program_, tag_, tytul_, opis_, ikona_, pasek_, lista_, pamiec_)                 \
    [K1_PROFIL_##n] = { .nazwa = program_, .uid = uid_, .wywolania = sc_okna, .n_wywolan = N(sc_okna),          \
                        .pamiec = (uint64_t)(pamiec_) << 20, .pliki = 32, .rozmiar_pliku = 16u << 20 },
    K1_APLIKACJE(X_APL)
#undef X_APL
    /* zones (k1_uslugi.h K1_STREFY): a thread per processor, the watchman's (strefa/stroz.c), K1_STREFA_WATKI_OBRAZU that
     * read the images (strefa/blk.c, 0.26.0), the disk's (strefa/dane.c,
     * 0.10.0 step 5), the notifications' (strefa/powiadomienia.c, 0.11.2: with an eventfd per queue of each device — at
     * most 9 devices × 4 queues, hence 36 more descriptors; 0.20.0, the GPU report G3: + 512 for the dma-bufs and
     * shared memories of fast graphics), the bridge's of fast graphics (strefa/gpu_lacze.c, 0.10.9
     * step 6 — only with a graphics broker;
     * then nadzorca also adds the zone's card memory to its memory: strefy.c) + 1 task KVM makes in the machine's process itself
     * (the recovery of large pages: a vhost_task,
     * arch/x86/kvm/mmu/mmu.c — counted by the pids controller); the guest's memory + 184 MiB (the resources of
     * virtio-gpu, up to 96 MiB, the window, the VMM itself, KVM's structures; the disk's cache of 16 MiB and its
     * buffer of 4 MiB), RLIMIT_FSIZE = the guest's memory (its memfd; a piece of the disk to skarbiec: 64 KiB);
     * ADR 0137: + the balloon's thread (strefa/balon.c);
     * 0.14.0 step 1b: + the thread of a layer from skarbiec (strefa/warstwa_skarb.c; its tree and pieces: strefy.c adds
     * their memory for a row from the Sklep) */
#define X_Z(n, nr_, profil_, uid_, obraz_, tytul_, sesja_, pamiec_, procesory_, ...)                                 \
    [profil_] = { .nazwa = "strefa-" #nr_, .uid = uid_, .wywolania = sc_strefa, .n_wywolan = N(sc_strefa),          \
                  .warunki = wa_strefa, .n_warunkow = N(wa_strefa), .pamiec = ((uint64_t)(pamiec_) + 184u) << 20,     \
                  .watki = (procesory_) + 7 + K1_STREFA_WATKI_OBRAZU,                                                  \
                  .pliki = 64 + K1_STREFA_POLACZENIA_MAKS + 8 + 36 + 512,                                             \
                  .rozmiar_pliku = (uint64_t)(pamiec_) << 20, .pierwszenstwo = PIERWSZENSTWO_STREFY, .wraca = 1,  \
                  .oom = OOM_TLO },
    K1_STREFY(X_Z)
#undef X_Z
    /* 0.10.9 step 2: the film decoder of each zone — the sandbox of FILMY, its own UID and cgroup */
#define X_F(n, nr_, ...) [K1_PROFIL_FILMY + nr_] = { .nazwa = "filmy-" #nr_, .uid = K1_UID_FILMY_STREF + nr_, KLATKA_FILMY, \
                                                        .oom = OOM_TLO },
    K1_STREFY(X_F)
#undef X_F
    /* 0.10.9 step 5: the graphics broker of each zone — the sandbox of POSREDNIK, its own UID and cgroup */
#define X_P(n, nr_, ...) \
    [K1_PROFIL_POSREDNIK + nr_] = { .nazwa = "posrednik-" #nr_, .uid = K1_UID_POSREDNIK_STREF + nr_, KLATKA_POSREDNIK, \
                                    .oom = OOM_TLO },
    K1_STREFY(X_P)
#undef X_P
    /* 0.31.0 (ADR 0124): the connector of each zone — its own UID and cgroup */
#define X_L(n, nr_, ...) [K1_PROFIL_LACZNIK + nr_] = { .nazwa = "lacznik-" #nr_, .uid = K1_UID_LACZNIK_STREF + nr_, \
                                                       KLATKA_LACZNIK, .oom = OOM_TLO },
    K1_STREFY(X_L)
#undef X_L
};

void klatka_posrednika(struct k1_profil *p, int rodzina)
{
    const struct k1_lista_rodziny *l = &K1_LISTY_RODZIN[rodzina >= 1 && rodzina <= K1_POSR_RODZINA_MAKS ? rodzina : 0];
    p->warunki = l->w;
    p->n_warunkow = l->n;
}
