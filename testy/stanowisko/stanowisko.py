# K1 — the host stand (0.10.1 step 5; the way step 1 found rule 28): the zone's compositor built on the host with ASan
# and Firefox from the zone image (build/strefa-przegladarka) in a chroot, without a machine. The compositor's input is
# a FIFO it opens as /dev/input/event0 (struct input_event, ABS 0…32767 — as the VMM's virtio-input), its display is
# in memory (testy/stanowisko/ekran.c). Firefox reports what it gets with WAYLAND_DEBUG (firefox.log); the test page
# puts how far it is scrolled into its title ("y=N"), which the log shows in xdg_toplevel.set_title.
# Run by scripts/stanowisko.sh, inside its own mount namespace (unshare -m): python3 -I stanowisko.py IMAGE WORK SCEN
import os, re, struct, subprocess, sys, time

obraz, praca, scenariusz = sys.argv[1], sys.argv[2], sys.argv[3]
KOMPOZYTOR = os.environ["K1_KOMPOZYTOR"]
W, H = (int(v) for v in os.environ.get("K1_EKRAN", "1024x700").split("x"))  # testy/stanowisko/ekran.c (0.11.4: K1_EKRAN)
ROOT = "/mnt/k1-stanowisko"  # short: the compositor's socket path must fit in sun_path


def sh(*a):
    subprocess.run(a, check=True)


def korzen_strefy():  # 0.20.17 (K1_PIASKOWNICA): in the child — ROOT as / by pivot_root (not chroot), then user 1000
    import ctypes
    w_sieci_strefy()
    libc = ctypes.CDLL(None, use_errno=True)
    os.setpgid(0, 0)  # as sesja_uruchom (0.20.17): its own process group
    os.unshare(os.CLONE_NEWNS)
    if libc.mount(b"none", b"/", None, 0x4000 | 0x40000, None) != 0:  # MS_REC | MS_PRIVATE
        raise OSError(ctypes.get_errno(), "mount private")
    os.chdir(ROOT)
    if libc.syscall(155, b".", b"tmp/.stary") != 0:  # SYS_pivot_root (x86_64)
        raise OSError(ctypes.get_errno(), "pivot_root")
    if libc.umount2(b"/tmp/.stary", 2) != 0:  # MNT_DETACH
        raise OSError(ctypes.get_errno(), "umount2")
    os.chdir("/")
    os.setgroups([])
    os.setgid(1000)
    os.setuid(1000)


siec_strefy = None  # 0.32.7: the network namespace of the program (its descriptor), when it has one


def siec_jak_w_strefie(proxy, karta):
    """0.32.7: the program's network as in the zone — no card of a real network, only the loopback, where 127.0.0.1:1081
    (HTTP CONNECT) and :1080 (SOCKS5) lead to `proxy` (in the zone: the relay). Chromium asks the kernel for the cards and says "offline" without one, which
    the container's own card hid. karta: the card gosc makes for it (gosc/karta.c). The descriptor of the namespace."""
    import fcntl, socket, threading, urllib.parse
    gora = urllib.parse.urlsplit(proxy)
    wynik = []

    def w_srodku():  # a thread of its own: the namespace of the rest of this process does not change
        os.unshare(os.CLONE_NEWNET)
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

        def karta_ioctl(co, nazwa, dane):
            fcntl.ioctl(s, co, struct.pack("16s", nazwa) + dane.ljust(24, b"\0"))
        karta_ioctl(0x8914, b"lo", struct.pack("h", 0x41))  # SIOCSIFFLAGS: UP | RUNNING
        if karta:
            tun = os.open("/dev/net/tun", os.O_RDWR)
            fcntl.ioctl(tun, 0x400454CA, struct.pack("16sH22x", b"k1siec", 0x1001))  # TUNSETIFF: TUN | NO_PI
            for co, a in ((0x8916, "100.64.0.2"), (0x891C, "255.255.255.255")):  # SIOCSIFADDR, SIOCSIFNETMASK
                karta_ioctl(co, b"k1siec", struct.pack("HH", socket.AF_INET, 0) + socket.inet_aton(a))
            karta_ioctl(0x8914, b"k1siec", struct.pack("h", 0x41))
            wynik.append(tun)
        wynik.append(os.open(f"/proc/self/task/{threading.get_native_id()}/ns/net", os.O_RDONLY))
        wynik.extend(socket.create_server(("127.0.0.1", port), backlog=64) for port in (1081, 1080))

    def rura(a, b):
        try:
            while (d := a.recv(65536)):
                b.sendall(d)
        except OSError:
            pass
        for g in (a, b):
            try:
                g.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass

    def dokladnie(g, n):
        b = g.recv(n, socket.MSG_WAITALL)
        if len(b) != n:
            raise OSError("koniec")
        return b

    def z_socks(c, g):  # SOCKS5 without a password, a host's name or an IPv4 address, as HTTP CONNECT to the proxy
        dokladnie(c, dokladnie(c, 2)[1])
        c.sendall(b"\x05\x00")
        typ = dokladnie(c, 4)[3]
        cel = dokladnie(c, dokladnie(c, 1)[0]).decode() if typ == 3 else socket.inet_ntoa(dokladnie(c, 4))
        cel += ":%d" % struct.unpack(">H", dokladnie(c, 2))
        g.sendall(f"CONNECT {cel} HTTP/1.1\r\nHost: {cel}\r\n\r\n".encode())
        o = b""
        while b"\r\n\r\n" not in o:
            o += dokladnie(g, 1)
        dobrze = o.split()[1] == b"200"
        c.sendall(bytes([5, 0 if dobrze else 2, 0, 1]) + bytes(6))
        if not dobrze:
            raise OSError("odmowa")

    def polacz(c, socks):
        try:
            g = socket.create_connection((gora.hostname, gora.port))
            if socks:
                z_socks(c, g)
        except OSError:
            return c.close()
        threading.Thread(target=rura, args=(c, g), daemon=True).start()
        rura(g, c)

    def przyjmuj(nasluch, socks):
        while True:
            c, _ = nasluch.accept()
            threading.Thread(target=polacz, args=(c, socks), daemon=True).start()
    w = threading.Thread(target=w_srodku)
    w.start()
    w.join()
    for i in (1, 2):
        threading.Thread(target=przyjmuj, args=(wynik[-i], i == 1), daemon=True).start()
    return wynik[-3]


def w_sieci_strefy():  # in the child
    if siec_strefy is not None:
        os.setns(siec_strefy, os.CLONE_NEWNET)


# 0.14.0 step 3: K1_DISCORD=<Discord/ from its package>; 0.32.6: K1_SPOTIFY=<usr/share/spotify from its .deb>
PACZKA = os.environ.get("K1_DISCORD") or os.environ.get("K1_SPOTIFY")
szyna = None  # the session bus (Spotify only)

# the zone's root: the image read-only with tmpfs where gosc puts them (gosc/przegladarka.c)
os.makedirs(ROOT, exist_ok=True)
PRZEGLADARKA = os.environ.get("K1_WARSTWA_PRZEGLADARKI")  # 0.32.7: …with the browser's layer under it (gosc/warstwa.c)
if PRZEGLADARKA:
    sh("mount", "-t", "overlay", "-o", f"ro,lowerdir={obraz}:{PRZEGLADARKA}", "overlay", ROOT)
else:
    sh("mount", "--bind", "-o", "ro", obraz, ROOT)
for d in ("tmp", "run", "home", "dev"):
    # /home as the session's disk (gosc/dysk.c): nothing runs from it, except in a zone of a maker's package (Discord)
    opcje = "mode=1777" if d == "tmp" else "mode=0755,noexec" if d == "home" and not PACZKA else "mode=0755"
    sh("mount", "-t", "tmpfs", "-o", opcje, "tmpfs", f"{ROOT}/{d}")
for n in ("null", "zero", "urandom", "random"):
    open(f"{ROOT}/dev/{n}", "w").close()
    sh("mount", "--bind", f"/dev/{n}", f"{ROOT}/dev/{n}")
os.makedirs(f"{ROOT}/dev/shm")
sh("mount", "-t", "tmpfs", "-o", "mode=1777", "tmpfs", f"{ROOT}/dev/shm")
sh("mount", "-t", "proc", "proc", f"{ROOT}/proc")
os.makedirs(f"{ROOT}/run/k1")
with open(f"{ROOT}/run/machine-id", "w") as f:  # as gosc (id_maszyny): GLib looks for D-Bus with it
    f.write("%032x\n" % int.from_bytes(os.urandom(16), "big"))
os.makedirs(f"{ROOT}/home/k1/profil")
# 0.21.0 step 7: K1_SKALA=150 — Firefox at K1's interface scale, as gosc gives it (gosc/przegladarka.c); Discord keeps
# 100 % (gosc/aplikacja.c: Chromium's scale needs wp_fractional_scale_v1, which our compositor has not got)
SKALA = int(os.environ.get("K1_SKALA", "100"))
if SKALA != 100:
    with open(f"{ROOT}/home/k1/profil/user.js", "w") as f:
        f.write('user_pref("layout.css.devPixelsPerPx", "%d.%02d");\n' % (SKALA // 100, SKALA % 100))
# 0.28.0: K1_JEZYK=en — Firefox in English, as gosc gives it (gosc/przegladarka.c); without it Polish
JEZYK = os.environ.get("K1_JEZYK") or "pl"
with open(f"{ROOT}/home/k1/profil/user.js", "a") as f:
    f.write('user_pref("intl.locale.requested", "%s");\n'
            'user_pref("browser.download.dir", "/home/k1/Pobrane");\n' % ("en-US" if JEZYK == "en" else "pl"))


def motyw(ciemny):  # 0.28.0: K1's theme — the file GTK watches, written as gosc writes it (gosc/motyw.c)
    k = f"{ROOT}/home/k1/.config/glib-2.0/settings"
    os.makedirs(k, exist_ok=True)
    with open(f"{k}/.k1-motyw", "w") as f:
        f.write("[org/gnome/desktop/interface]\ngtk-theme='%s'\n" % ("Adwaita-dark" if ciemny else "Adwaita"))
    os.replace(f"{k}/.k1-motyw", f"{k}/keyfile")
    sh("chown", "-R", "1000:1000", f"{ROOT}/home/k1/.config")


motyw(os.environ.get("K1_MOTYW") == "ciemny")
os.makedirs(f"{ROOT}/home/k1/Pobrane")  # 0.11.0 step 2: the folder of downloads (gosc/przegladarka.c)
os.makedirs(f"{ROOT}/home/k1/Z K1")  # 0.11.0 step 3: files from Pliki (the agent writes there)
sh("chown", "-R", "1000:1000", f"{ROOT}/home/k1")
os.makedirs("/dev/input", exist_ok=True)
sh("mount", "-t", "tmpfs", "tmpfs", "/dev/input")
os.mkfifo("/dev/input/event0")
fifo = os.open("/dev/input/event0", os.O_RDWR)  # a writer for good: no end of file for the compositor

STRONA = ("<!doctype html><html><head><meta charset=utf-8><title>y=0</title></head><body style='margin:0'><script>"
          "for (let i = 0; i < 60; i++) { const d = document.createElement('div'); d.style.height = '200px';"
          " d.style.background = 'hsl(' + (i * 37 % 360) + ',70%,50%)'; d.textContent = 'blok ' + i;"
          " document.body.appendChild(d); }"
          "addEventListener('scroll', () => { document.title = 'y=' + Math.round(scrollY); });</script></body></html>")
with open(f"{ROOT}/tmp/d.html", "w") as f:
    f.write(STRONA)

log_k = open(f"{praca}/kompozytor.log", "w")
komp = subprocess.Popen([KOMPOZYTOR, f"{ROOT}/run/k1/wayland-0", f"{ROOT}/usr/share/k1/klawiatura.xkb"],
                        stdout=log_k, stderr=log_k,
                        env=dict(os.environ, K1_ZRZUT=f"{praca}/zrzut", ASAN_OPTIONS="detect_leaks=0"))
while not os.path.exists(f"{ROOT}/run/k1/wayland-0"):
    time.sleep(0.1)
env_p = {"PATH": "/usr/bin", "HOME": "/home/k1", "XDG_RUNTIME_DIR": "/run/k1", "WAYLAND_DISPLAY": "wayland-0",
         "MOZ_ENABLE_WAYLAND": "1", "LANG": "C.UTF-8", "MOZ_CRASHREPORTER_DISABLE": "1",
         "MOZ_DISABLE_WAYLAND_PROXY": "1", "GSETTINGS_BACKEND": "keyfile",
         "GSETTINGS_SCHEMA_DIR": "/usr/share/k1/schematy", "WAYLAND_DEBUG": "client"}
if os.environ.get("K1_MOZ_LOG"):  # 0.28.0: Firefox's own log, e.g. K1_MOZ_LOG=LookAndFeel:5
    env_p["MOZ_LOG"] = os.environ["K1_MOZ_LOG"]
log_f = open(f"{praca}/firefox.log", "w")
if os.path.basename(scenariusz) == "okno_plikow.py" or os.environ.get("K1_OKNO_PLIKOW"):  # 0.28.5: the socket gosc makes (gosc/sesja.c); the scenario listens
    import socket
    sl = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
    sl.bind(f"{ROOT}/run/k1/okno-plikow")
    sl.listen(4)
    sh("chown", "1000:1000", f"{ROOT}/run/k1/okno-plikow")
    env_p["GTK_MODULES"] = "/usr/lib/k1/libk1-pliki.so"
if os.path.basename(scenariusz) in ("powiadomienia.py", "electron_powiad.py"):  # 0.32.0: gosc's socket of the notifications; the scenario is the agent
    import socket
    sp = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
    sp.bind(f"{ROOT}/run/k1/powiadomienia")
    sp.listen(4)
    sh("chown", "1000:1000", f"{ROOT}/run/k1/powiadomienia")
ELECTRON = os.environ.get("K1_ELECTRON")  # 0.14.0 step 3 (T8): Electron (Discord's engine) instead of Firefox
if ELECTRON:
    # Electron from its release on GitHub and a tiny application (testy/stanowisko/electron/) — what Discord draws with;
    # in the zone as gosc/aplikacja.c starts it. --no-sandbox only here: the stand's kernel may not give the user
    # namespaces Chromium's sandbox wants (the zone's kernel has USER_NS).
    sh("cp", "-a", ELECTRON, f"{ROOT}/tmp/electron")
    sh("cp", "-a", os.path.join(os.path.dirname(scenariusz), "electron"), f"{ROOT}/tmp/app")
    os.makedirs(f"{ROOT}/home/k1/.config", exist_ok=True)
    sh("chown", "-R", "1000:1000", f"{ROOT}/home/k1/.config")
    env_e = {"PATH": "/usr/bin", "HOME": "/home/k1", "XDG_CONFIG_HOME": "/home/k1/.config", "XDG_RUNTIME_DIR": "/run/k1",
             "WAYLAND_DISPLAY": "wayland-0", "XDG_SESSION_TYPE": "wayland", "ELECTRON_OZONE_PLATFORM_HINT": "wayland",
             "LANG": "C.UTF-8", "GSETTINGS_BACKEND": "memory", "WAYLAND_DEBUG": "client", "LD_LIBRARY_PATH": "/usr/lib/k1"}
    ff = subprocess.Popen(["/usr/sbin/chroot", "--userspec=1000:1000", ROOT, "/tmp/electron/electron", "--no-sandbox",
                           "--ozone-platform=wayland", "--disable-gpu", "/tmp/app"], stdout=log_f, stderr=log_f, env=env_e)
elif PACZKA:
    # The package of its maker, unpacked — what gosc/aplikacja.c runs: Discord's (its launcher and updater, from
    # discord.com; with no network on the stand: its own setup window), Spotify's (the whole application)
    SPOTIFY = not os.environ.get("K1_DISCORD")
    PROGRAM = "/tmp/paczka/" + ("spotify" if SPOTIFY else "discord")
    if SPOTIFY:  # nearly 400 MB: not copied into the memory
        os.makedirs(f"{ROOT}/tmp/paczka")
        sh("mount", "--bind", "-o", "ro", PACZKA, f"{ROOT}/tmp/paczka")
        os.makedirs(f"{ROOT}/home/k1/.config/spotify", exist_ok=True)
        with open(f"{ROOT}/home/k1/.config/spotify/prefs", "w") as f:  # as gosc: K1_SPOTIFY_PREFS + K1_SPOTIFY_ZAWSZE
            f.write(os.environ.get("K1_SPOTIFY_PREFS") or
                    'ui.minimize_to_tray=false\nstorage.size=1024\nnetwork.proxy.mode=2\nnetwork.proxy.addr="127.0.0.1:1081@http"\n')
    else:
        sh("cp", "-a", PACZKA, f"{ROOT}/tmp/paczka")
        os.makedirs(f"{ROOT}/home/k1/.config", exist_ok=True)
        # Discord installs itself into ~/.config/discord (~5 min): kept between runs of the stand
        os.makedirs(f"{praca}/../stanowisko-discord-config", exist_ok=True)
        sh("mount", "--bind", f"{praca}/../stanowisko-discord-config", f"{ROOT}/home/k1/.config")
    sh("chown", "-R", "1000:1000", f"{ROOT}/home/k1/.config")
    env_d = {"PATH": "/usr/bin", "HOME": "/home/k1", "XDG_CONFIG_HOME": "/home/k1/.config", "XDG_RUNTIME_DIR": "/run/k1",
             "WAYLAND_DISPLAY": "wayland-0", "XDG_SESSION_TYPE": "wayland", "LANG": "C.UTF-8", "LANGUAGE": JEZYK,
             "GSETTINGS_BACKEND": "memory", "WAYLAND_DEBUG": "client", "LD_LIBRARY_PATH": "/usr/lib/k1",
             "ELECTRON_OZONE_PLATFORM_HINT": "wayland"}
    jezyk_d = ["--lang=en-US" if JEZYK == "en" else "--lang=pl"]  # 0.28.0 (ADR 0103): as gosc/aplikacja.c
    if os.environ.get("K1_PROXY"):  # the stand's own HTTP proxy in place of the zone's relay (HTTP CONNECT, port 1081)
        p = os.environ["K1_PROXY"]
        if os.environ.get("K1_SIEC") != "kontener":  # K1_SIEC=kontener: the container's network, "bez-karty": only lo
            siec_strefy = siec_jak_w_strefie(p, os.environ.get("K1_SIEC") != "bez-karty")
            p = "http://127.0.0.1:1081"
        env_d.update({"HTTPS_PROXY": p, "HTTP_PROXY": p, "https_proxy": p, "http_proxy": p,
                      "NO_PROXY": "127.0.0.1,localhost", "no_proxy": "127.0.0.1,localhost"})
        if os.environ.get("K1_CA"):  # a proxy that reads TLS: its certificate for curl/reqwest and for Chromium's NSS
            sh("cp", os.environ["K1_CA"], f"{ROOT}/tmp/ca.crt")
            env_d["SSL_CERT_FILE"] = env_d["SPOTIFY_SSL_CERT_FILE"] = "/tmp/ca.crt"
            os.makedirs(f"{ROOT}/home/k1/.pki/nssdb")
            sh("certutil", "-N", "-d", f"sql:{ROOT}/home/k1/.pki/nssdb", "--empty-password")
            pem = open(os.environ["K1_CA"]).read().split("-----END CERTIFICATE-----")
            for i, c in enumerate(x + "-----END CERTIFICATE-----\n" for x in pem if "BEGIN CERTIFICATE" in x):
                open(f"{praca}/ca-{i}.pem", "w").write(c[c.index("-----BEGIN"):])  # certutil takes one per file
                sh("certutil", "-A", "-d", f"sql:{ROOT}/home/k1/.pki/nssdb", "-n", f"stanowisko-{i}", "-t", "C,,", "-i",
                   f"{praca}/ca-{i}.pem")
            sh("chown", "-R", "1000:1000", f"{ROOT}/home/k1/.pki")
    if os.environ.get("K1_PULSE"):  # 0.20.17: PulseAudio as gosc/aplikacja.c starts it — null sink / source in place
        # of the zone's sound card (the stand has none); K1_PULSE=mikrofon adds the source as the microphone switch does
        os.makedirs(f"{ROOT}/run/k1/pulse")
        sh("chown", "1000:1000", f"{ROOT}/run/k1/pulse")
        pa = ["/usr/bin/pulseaudio", "-n", "--realtime=no", "--high-priority=no", "--no-cpu-limit=yes",
              "--disallow-exit=yes", "--disallow-module-loading=yes", "--exit-idle-time=-1", "--use-pid-file=no",
              "--daemonize=no", "--log-target=stderr", "--log-level=info",
              "-L", "module-null-sink sink_name=k1_wyjscie rate=48000 channels=2 sink_properties=device.description=K1"]
        if os.environ["K1_PULSE"] == "mikrofon":
            pa += ["-L", "module-null-source source_name=k1_mikrofon rate=48000 channels=2 description=Mikrofon"]
        if os.environ["K1_PULSE"] == "zrodlo":  # a microphone but no output (the zone's output that did not start)
            pa[-1] = "module-null-source source_name=k1_mikrofon rate=48000 channels=2 description=Mikrofon"
        if os.environ["K1_PULSE"] == "alsa":  # devices of the ALSA modules (as in the zone), on ALSA's "null" device
            pa[-1] = ("module-alsa-sink device=null sink_name=k1_wyjscie format=s16le rate=48000 channels=2 fragments=4 "
                      "fragment_size=4096 tsched=0 sink_properties=device.description=K1")
            pa += ["-L", "module-alsa-source device=null source_name=k1_mikrofon format=s16le rate=48000 channels=2 "
                   "fragments=4 fragment_size=4096 tsched=0 source_properties=device.description=Mikrofon"]
        pa += ["-L", "module-native-protocol-unix socket=/run/k1/pulse/native auth-anonymous=1 auth-cookie-enabled=0",
               "-L", "module-suspend-on-idle timeout=1"]
        log_pa = open(f"{praca}/pulse.log", "w")
        subprocess.Popen(["/usr/sbin/chroot", "--userspec=1000:1000", ROOT] + pa, stdout=log_pa, stderr=log_pa,
                         env={"PATH": "/usr/bin", "HOME": "/home/k1", "XDG_RUNTIME_DIR": "/run/k1",
                              "PULSE_RUNTIME_PATH": "/run/k1/pulse", "PULSE_STATE_PATH": "/run/k1/pulse"})
        for _ in range(100):
            if os.path.exists(f"{ROOT}/run/k1/pulse/native"):
                break
            time.sleep(0.1)
        env_d.update({"PULSE_SERVER": "unix:/run/k1/pulse/native", "PULSE_AUTOSPAWN": "no"})
    env_d.update({k: v for k, v in env_p.items() if k == "GTK_MODULES"})  # 0.28.5: K1_OKNO_PLIKOW=1, as in the zone
    if SPOTIFY:  # 0.32.6: the session bus of its layer, as gosc/szyna.c starts it — without it no window comes
        os.makedirs(f"{ROOT}/run/k1/szyna")
        with open(f"{ROOT}/run/k1/szyna/ustawienia", "w") as f:
            f.write('<busconfig><type>session</type><listen>unix:path=/run/k1/szyna/gniazdo</listen><auth>EXTERNAL</auth>'
                    '<policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/>'
                    '<allow own="*"/></policy></busconfig>')
        sh("chown", "-R", "1000:1000", f"{ROOT}/run/k1/szyna")
        szyna = subprocess.Popen(["/usr/sbin/chroot", "--userspec=1000:1000", ROOT, "/usr/bin/dbus-daemon", "--nofork",
                                  "--nopidfile", "--nosyslog", "--config-file=/run/k1/szyna/ustawienia"],
                                 stdout=log_k, stderr=log_k, env={"PATH": "/usr/bin", "HOME": "/home/k1"})
        for _ in range(100):
            if os.path.exists(f"{ROOT}/run/k1/szyna/gniazdo"):
                break
            time.sleep(0.1)
        env_d["DBUS_SESSION_BUS_ADDRESS"] = "unix:path=/run/k1/szyna/gniazdo"
    if PRZEGLADARKA:  # 0.32.7 (ADR 0133): the application's links, as gosc/linki.c — linki() below plays gosc
        os.mkfifo(f"{ROOT}/run/k1/link", 0o620)
        os.chown(f"{ROOT}/run/k1/link", 0, 1000)
        os.chmod(f"{ROOT}/run/k1/link", 0o620)
        env_d.update({"PATH": "/usr/bin:/usr/lib/k1/linki", "XDG_DATA_DIRS": "/usr/lib/k1/linki:/usr/local/share:/usr/share"})
        sh("mount", "--bind", f"{ROOT}/usr/share/k1/k1-linki.js", f"{ROOT}/etc/firefox-esr/k1-sesja.js")
    for z in os.environ.get("K1_PACZKA_ENV", "").split():  # 0.32.6: "NAZWA=wartość", "NAZWA=" — without it
        env_d.pop(z.split("=", 1)[0], None) if z.endswith("=") else env_d.update([z.split("=", 1)])
    # --no-sandbox only on the stand: in a chroot the kernel gives no user namespace (in the zone gosc moves the root as
    # switch_root does, which is not a chroot to the kernel — Chromium's sandbox works there)
    # 0.20.17: K1_PIASKOWNICA=1 — the root moved with pivot_root (as gosc does) and Chromium's sandbox on, as in the zone
    if os.environ.get("K1_PIASKOWNICA"):
        os.makedirs(f"{ROOT}/tmp/.stary")
        ff = subprocess.Popen([PROGRAM, "--ozone-platform=wayland"] + jezyk_d + ["--disable-gpu"] +
                              os.environ.get("K1_DISCORD_ARGS", "").split(), stdout=log_f, stderr=log_f, env=env_d,
                              preexec_fn=korzen_strefy)
    else:
        sledz = os.environ.get("K1_STRACE", "").split()  # 0.32.6: "strace -f -o PLIK …" around the program
        opcje = os.environ.get("K1_PACZKA_ARGS") or "--disable-gpu --no-sandbox"
        ff = subprocess.Popen(sledz + ["/usr/sbin/chroot", "--userspec=1000:1000", ROOT, PROGRAM, "--ozone-platform=wayland"] +
                              jezyk_d + opcje.split(), stdout=log_f, stderr=log_f, env=env_d, preexec_fn=w_sieci_strefy)
elif os.environ.get("K1_LIBREOFFICE"):  # 0.28.5: LibreOffice as gosc/aplikacja.c starts it (DOKUMENTY)
    env_l = {"PATH": "/usr/bin", "HOME": "/home/k1", "XDG_CONFIG_HOME": "/home/k1/.config", "XDG_RUNTIME_DIR": "/run/k1",
             "WAYLAND_DISPLAY": "wayland-0", "XDG_SESSION_TYPE": "wayland", "LANGUAGE": JEZYK,
             "LANG": "en_GB.UTF-8" if JEZYK == "en" else "pl_PL.UTF-8",
             "GSETTINGS_BACKEND": "memory", "WAYLAND_DEBUG": "client", "SAL_USE_VCLPLUGIN": "gtk3",
             "GTK_THEME": "K1:dark" if os.environ.get("K1_MOTYW") == "ciemny" else "K1",
             "K1_MOTYW": os.environ.get("K1_MOTYW") or "jasny"}
    env_l.update({k: v for k, v in env_p.items() if k == "GTK_MODULES"})
    env_l.update(v.split("=", 1) for v in os.environ.get("K1_LO_ENV", "").split())
    os.makedirs(f"{ROOT}/home/k1/.config", exist_ok=True)
    sh("chown", "-R", "1000:1000", f"{ROOT}/home/k1/.config")

    def libreoffice(*pliki, log=None):  # started again with a file, as gosc/aplikacja_pliki.c
        return subprocess.Popen(["/usr/sbin/chroot", "--userspec=1000:1000", ROOT,
                                 "/usr/lib/libreoffice/program/soffice.bin"] + os.environ.get("K1_LO_ARGS", "").split() +
                                list(pliki), stdout=log or log_f, stderr=log or log_f, env=env_l)
    ff = libreoffice()
    # its first start makes the profile and ends with 81 ("start me again"): gosc does (gosc/sesja_petla.c), so does this
    for _ in range(300):
        if ff.poll() in (79, 81):
            ff = libreoffice()
            break
        time.sleep(0.1)
else:
    ff = subprocess.Popen(["/usr/sbin/chroot", "--userspec=1000:1000", ROOT, "/usr/bin/firefox-esr", "--no-remote",
                           "--profile", "/home/k1/profil", "file:///tmp/d.html"], stdout=log_f, stderr=log_f, env=env_p)


def link(adres, dom="linki"):  # 0.32.7: the browser of the application's links, as gosc/linki.c starts it — the process
    d = f"{ROOT}/run/{dom}"
    os.makedirs(f"{d}/profil")
    with open(f"{d}/profil/user.js", "w") as f:
        f.write('user_pref("intl.locale.requested", "%s");\nuser_pref("ui.systemUsesDarkTheme", %d);\n'
                'user_pref("layout.css.devPixelsPerPx", "%d.%02d");\n' %
                ("en-US" if JEZYK == "en" else "pl", os.environ.get("K1_MOTYW") == "ciemny", SKALA // 100, SKALA % 100))
    if os.environ.get("K1_CA"):  # the stand's proxy reads TLS: its certificate for this profile (as for Chromium above)
        sh("cp", "-r", f"{ROOT}/home/k1/.pki/nssdb/.", f"{d}/profil/")
    sh("chown", "-R", "1001:1001", d)
    env = {"PATH": "/usr/bin", "HOME": f"/run/{dom}", "XDG_RUNTIME_DIR": "/run/k1", "WAYLAND_DISPLAY": "wayland-0",
           "MOZ_ENABLE_WAYLAND": "1", "LANG": "C.UTF-8", "MOZ_CRASHREPORTER_DISABLE": "1", "MOZ_DISABLE_WAYLAND_PROXY": "1",
           "GSETTINGS_BACKEND": "memory", "GSETTINGS_SCHEMA_DIR": "/usr/share/k1/schematy", "MOZ_DISABLE_CONTENT_SANDBOX": "1"}
    log_l = open(f"{praca}/{dom}.log", "w")
    return subprocess.Popen(["/usr/sbin/chroot", "--userspec=1001:1001", ROOT, "/usr/lib/firefox-esr/firefox-esr",
                             "--no-remote", "--profile", f"/run/{dom}/profil", adres], stdout=log_l, stderr=log_l, env=env,
                            preexec_fn=w_sieci_strefy)


EV_SYN, EV_KEY, EV_REL, EV_ABS = 0, 1, 2, 3
BTN_LEFT, BTN_TOOL_FINGER, REL_WHEEL, REL_WHEEL_HI_RES = 0x110, 0x145, 8, 11
SRODEK = (500, 400)


def ev(t, c, v):
    os.write(fifo, struct.pack("llHHi", 0, 0, t, c, v))


def syn():
    ev(EV_SYN, 0, 0)


def idz(x, y):
    ev(EV_ABS, 0, x * 32767 // (W - 1))
    ev(EV_ABS, 1, y * 32767 // (H - 1))
    syn()


def kolko(n):  # n notches, > 0 down (REL_WHEEL < 0), as the VMM: the 1/120 parts and the notch in one frame
    for _ in range(abs(n)):
        v = -1 if n > 0 else 1
        ev(EV_REL, REL_WHEEL_HI_RES, v * 120)
        ev(EV_REL, REL_WHEEL, v)
        syn()
        time.sleep(0.05)


def dokladne(dy, kroki=8):  # a precise wheel: parts of a notch with no notch, dy > 0 down
    for _ in range(kroki):
        ev(EV_REL, REL_WHEEL_HI_RES, -dy)
        syn()
        time.sleep(0.03)


def palce(dy, kroki=10):  # two fingers on a touchpad, as the VMM (0.10.1 step 5): BTN_TOOL_FINGER around the parts
    for _ in range(kroki):
        ev(EV_KEY, BTN_TOOL_FINGER, 1)
        ev(EV_REL, REL_WHEEL_HI_RES, -dy)
        ev(EV_KEY, BTN_TOOL_FINGER, 0)
        syn()
        time.sleep(0.016)


def klik(x, y):
    idz(x, y)
    ev(EV_KEY, BTN_LEFT, 1)
    syn()
    time.sleep(0.05)
    ev(EV_KEY, BTN_LEFT, 0)
    syn()


KLAWISZE = dict(zip("1234567890", range(2, 12)))
KLAWISZE.update(zip("qwertyuiop", range(16, 26)))
KLAWISZE.update(zip("asdfghjkl", range(30, 39)))
KLAWISZE.update(zip("zxcvbnm", range(44, 51)))
KLAWISZE.update({".": 52, "/": 53, ";": 39, "\n": 28})


def klawisz(k, shift=False, ctrl=False):
    for m, jest in ((29, ctrl), (42, shift)):
        if jest:
            ev(EV_KEY, m, 1)
            syn()
    ev(EV_KEY, k, 1)
    syn()
    ev(EV_KEY, k, 0)
    syn()
    for m, jest in ((42, shift), (29, ctrl)):
        if jest:
            ev(EV_KEY, m, 0)
            syn()
    time.sleep(0.03)


def pisz(tekst):
    for c in tekst:
        klawisz(39, shift=True) if c == ":" else klawisz(KLAWISZE[c])


def zrzut(nazwa):
    open(f"{praca}/zrzut.prosba", "w").close()
    for i in range(6):  # something to draw (a still window: until the pointer's move is drawn)
        idz(SRODEK[0] + i % 2, SRODEK[1])
        time.sleep(0.5)
        if os.path.exists(f"{praca}/zrzut.ppm"):
            os.replace(f"{praca}/zrzut.ppm", f"{praca}/{nazwa}.ppm")
            break


def przewinieto():  # how far the page shown now is scrolled (its title); None before the first title
    log_f.flush()
    t = re.findall(r'set_title\("y=(\d+)', open(f"{praca}/firefox.log", errors="replace").read())
    return int(t[-1]) if t else None


wyniki = []


def sprawdz(opis, ok):
    wyniki.append(bool(ok))
    print(f"  [{'OK' if ok else 'BŁĄD'}] {opis} (y={przewinieto()})", flush=True)


try:
    time.sleep(float(os.environ.get("K1_NA_START", "25")))  # Firefox's first window
    idz(*SRODEK)
    exec(open(scenariusz).read())
finally:
    ff.terminate()
    try:
        ff.wait(10)
    except subprocess.TimeoutExpired:
        ff.kill()
    if szyna:
        szyna.terminate()
    komp.terminate()
    komp.wait()
bledy_asan = [l for l in open(f"{praca}/kompozytor.log", errors="replace") if "ERROR: AddressSanitizer" in l or
              "runtime error" in l]
sprawdz("kompozytor bez błędów ASan/UBSan", not bledy_asan)
sys.exit(0 if all(wyniki) else 1)
