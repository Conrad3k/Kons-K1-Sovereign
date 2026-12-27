#!/usr/bin/env python3
# Odświeża tabele pakietów obrazów stref (0.10.0 krok 2, ADR 0043; od 0.14.0 krok 1, ADR 0066 — dwie tabele):
#   strefy/baza.txt         — obraz bazowy: biblioteki, których potrzebuje każda aplikacja w strefie (GTK, dźwięk,
#                             czcionki, curl i certyfikaty dla strefy pobierania, libdrm/libva dla naszej Mesy i FFmpeg);
#   strefy/przegladarka.txt — warstwa przeglądarki: Firefox i to, czego z jego zależności nie ma w bazie.
#
#   python3 -I scripts/odswiez-strefe.py            — najnowsze wersje z Debiana 13 (trixie, -updates, -security)
#   … --bledy-aplikacji PLIK                         — (robot, 0.14.0 krok 2b) błąd tabeli aplikacji ze Sklepu nie
#                                                      przerywa reszty: jej tabela zostaje, błąd trafia do PLIKU
#   … --aplikacje                                    — same nazwy tabel aplikacji ze Sklepu (po jednej w wierszu)
#   … --tylko-aplikacje [--bledy-aplikacji PLIK]     — (robot aplikacji, 0.25.0, ADR 0094) same tabele aplikacji ze
#                                                      Sklepu, na pakietach obrazu bazowego z strefy/baza.txt (tabeli
#                                                      bazy i przeglądarki nie rusza; aplikacje mają własne wersje)
#   … --mikrokod                                     — (robot, 0.31.0, ADR 0119) nowszy pakiet intel-microcode → wiersze
#                                                      K1_MIKROKOD_* w jadro/wersja.env; tabel stref nie rusza
#   … --czcionki                                     — (człowiek, 0.31.0, ADR 0123) strefy/czcionki.txt: czcionki pisma
#                                                      chińskiego, japońskiego i koreańskiego oraz emoji
#
# Łańcuch zaufania: InRelease każdej gałęzi sprawdza gpgv kluczami Debiana 13 z repo (strefy/klucze/debian-trixie.gpg,
# skąd są — strefy/README.md); spis pakietów (Packages.xz) — sumą SHA-256 z podpisanego InRelease; każdy pakiet — sumą
# z tabeli (scripts/zbuduj-strefe.sh). Zależności: pierwsza możliwa z alternatyw, bez wersji (bierzemy najnowsze);
# zależność, która jest już w obrazie bazowym, nie trafia do warstwy (warstwa leży na bazie: gosc/warstwa.c) — od 0.25.0
# (ADR 0094) z warunkiem wersji sprawdzonym na wersji z bazy (dpkg --compare-versions): aplikacje odświeża osobny robot,
# a ich warstwa działa też na obrazie bazowym starszej wersji K1 tej samej zgodności, więc nie może chcieć nowszej bazy.
# Wynik zmienia się tylko, gdy Debian wyda nowe wersje — wtedy nowa wersja K1 (PATCH, poprawki przeglądarki).
import lzma, os, re, subprocess, sys, tempfile, time, urllib.request, hashlib

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KLUCZE = os.path.join(REPO, "strefy", "klucze", "debian-trixie.gpg")
GALEZIE = [("debian", "https://deb.debian.org/debian", "trixie"),
           ("debian", "https://deb.debian.org/debian", "trixie-updates"),
           ("debian-security", "https://security.debian.org/debian-security", "trixie-security")]
# Obrazy w kolejności: najpierw baza, potem warstwy na niej. (nazwa, korzenie, opis w nagłówku tabeli)
# Baza: dane lokalizacji C.UTF-8 (libc-bin); od 0.10.5 (ADR 0046) curl i zaufane certyfikaty — strefa pobierania
# aktualizacji (sama baza, inny program startowy: gosc/pobieranie.c); od 0.10.9 krok 6 libdrm2 — dla naszej Mesy (szybka
# grafika: scripts/zbuduj-mese.sh; sama Mesa nie jest z Debiana); od 0.13.2 krok 2 libva2 i libva-drm2 — dla naszego
# FFmpeg i sterownika VA strefy (ADR 0063); od 0.14.0 krok 1 (ADR 0066) to, czego okno aplikacji GTK potrzebuje od
# systemu (GTK 3, dźwięk ALSA, D-Bus jako biblioteka, X11/XCB dla GTK, fontconfig z czcionkami); od 0.14.8 krok 5
# libelf1t64 — dla sterownika radeonsi naszej Mesy (karty AMD, ADR 0079).
# Przeglądarka: Firefox ESR i jego polski interfejs.
OBRAZY = [("baza", ["libc-bin", "curl", "ca-certificates", "libdrm2", "libelf1t64", "libva2", "libva-drm2",
                    "libgtk-3-0t64", "libasound2t64", "libdbus-1-3", "libx11-xcb1", "libxcb-shm0", "libxcomposite1",
                    "libxdamage1", "libxext6", "libxfixes3", "libxrandr2", "fontconfig"],
           "obrazu bazowego stref (0.14.0 krok 1, ADR 0066)"),
          ("przegladarka", ["firefox-esr", "firefox-esr-l10n-pl"],
           "warstwy przeglądarki na obrazie bazowym (0.10.0 krok 2, ADR 0043; warstwa od 0.14.0 krok 1, ADR 0066)")]
# 0.14.0 krok 2b (ADR 0066 pkt 6): warstwy aplikacji ze Sklepu — (nazwa = obraz z wiersza K1_STREFY, korzenie, opis); każda
# leży na samej bazie (nie na przeglądarce), więc z jej zależności odpada tylko to, co jest w bazie. Pierwsza — Discord
# (krok 3). Robot odświeża je razem z bazą; błąd jednej (np. pakiet zniknął z Debiana) nie zatrzymuje jądra, bazy ani
# przeglądarki — robot zakłada Issue z nazwą aplikacji (ADR 0064 pkt 6), a jej tabela zostaje.
# Discord (0.14.0 krok 3, ADR 0070): biblioteki Electrona spoza bazy (NSS — sprawdzone `readelf -d` na Electronie 37),
# i te, które wymienia pakiet .deb Discorda (libxss1, libxtst6, libnotify4); samego Discorda w warstwie nie ma (ADR 0064
# pkt 5) — pobiera go program startowy w strefie (gosc/aplikacja.c). 0.20.9: libpulse0 — moduł głosu discord_voice.node
# wymaga libpulse.so.0. 0.20.15 (#15): pulseaudio — discord_voice.node i Chromium wykrywają mikrofon i wyjście dźwięku
# przez serwer PulseAudio; gosc uruchamia go tylko z modułami ALSA (wyjście, a wejście wyłącznie przy włączonym
# mikrofonie), gniazdem lokalnym w /run/k1/pulse/native i usypianiem bezczynnego urządzenia (timeout=1).
# Spotify (0.32.6, ADR 0132): to, czego program i jego libcef.so potrzebują spoza bazy (`readelf -d` na 1.3.4) i co wymienia
# jego pakiet .deb — bez xdg-utils (skrypty powłoki) i libgbm1 (daje ją nasza Mesa); libpulse0 z serwerem jak u Discorda.
# Samego Spotify w warstwie nie ma — paczkę producenta pobiera program startowy w strefie.
# LibreOffice (0.28.5): Writer, Calc, Impress i Math w wersji GTK (ADR 0105: okna plików zastępuje moduł K1), polski
# interfejs (angielski ma w sobie), słowniki polski i angielski oraz czcionki o wymiarach czcionek Worda (Liberation —
# Arial i Times New Roman, Carlito — Calibri, Caladea — Cambria), żeby cudzy dokument miał ten sam układ stron. locales-all
# — język, miary i format strony bierze z ustawień języka systemu; z pakietu zostają dwa (strefy/libreoffice/warstwa.sh).
APLIKACJE = [("discord", ["libnss3", "libxss1", "libxtst6", "libnotify4", "libpulse0", "pulseaudio"],
              "warstwy Discorda na obrazie bazowym — biblioteki bez samego Discorda (0.14.0 krok 3, ADR 0070)"),
             ("spotify", ["libnss3", "libayatana-appindicator3-1", "libxss1", "libxtst6", "libpulse0", "pulseaudio",
                          "dbus-daemon"],  # without a session bus its window never opens (gosc/szyna.c)
              "warstwy Spotify na obrazie bazowym — biblioteki bez samego Spotify (0.32.6, ADR 0132)"),
             ("libreoffice", ["libreoffice-core", "libreoffice-writer", "libreoffice-calc", "libreoffice-impress",
                              "libreoffice-math", "libreoffice-gtk3", "libreoffice-l10n-pl", "hunspell-pl",
                              "hunspell-en-gb", "hunspell-en-us", "hyphen-pl", "mythes-pl", "fonts-liberation",
                              "fonts-crosextra-carlito", "fonts-crosextra-caladea", "locales-all"],
              "warstwy LibreOffice na obrazie bazowym (0.28.5, ADR 0104, 0105)")]
# 0.31.0 (ADR 0123): czcionki — znaki chińskie, japońskie i koreańskie oraz emoji: dla obrazu bazowego stref i dla pliku
# zapasowych znaków K1 (scripts/zbuduj-strefe.sh). Osobna tabela (strefy/czcionki.txt): to dane, od których nie zależy żadna
# aplikacja, więc nie zmieniają zgodności obrazu bazowego (ADR 0073). Odświeża ją człowiek (--czcionki), nie robot.
CZCIONKI = ["fonts-noto-cjk", "fonts-noto-color-emoji"]
# 0.28.0 (ADR 0103): korzenie osobnej wersji angielskiej — {obraz: [pakiety]}, tylko gdy aplikacja nie ma obu języków
# w sobie (np. pakiet językowy w Debianie); jej tabela to strefy/<obraz>-en.txt. Discord ma wszystkie języki w sobie.
APLIKACJE_EN = {}
# Pakiety pomijane tylko dla wybranych aplikacji ze Sklepu (opcjonalne moduły pulseaudio, których K1 nie ładuje:
# GStreamer/RTP, WebRTC AEC, korektor FFTW, SM/ICE dla X11 — sprawdzone `readelf -d` na binariach i użytych modułach).
POMIN_PULSE = {"libgstreamer1.0-0", "libgstreamer-plugins-base1.0-0", "libwebrtc-audio-processing-1-3",
               "libfftw3-single3", "libice6", "libsm6"}
POMIN_APL = {"discord": POMIN_PULSE, "spotify": POMIN_PULSE,
             # 0.28.5: the build without a window; the locale and language lists (the zone has C.UTF-8 and LANGUAGE), the
             # programs of GnuPG (signing documents — its library stays, LibreOffice links it) and Debian's scripts
             "libreoffice": {"libreoffice-core-nogui", "locales", "libc-l10n", "iso-codes", "gnupg", "gnupg-l10n", "gpg",
                             "gpg-agent", "gpgsm", "gpgconf", "dirmngr", "pinentry-curses", "libcap2-bin", "ucf",
                             "dictionaries-common"}}
# Czego nie bierzemy, choć pakiety tego chcą: demony i narzędzia systemu (w strefie nie ma init-u Debiana ani
# instalatora pakietów), powłoka i narzędzia, które jej używają (S14: strefa bez powłoki).
POMIN = {"debconf", "dpkg", "perl-base", "systemd", "systemd-sysv", "dbus", "dbus-user-session", "dbus-bin",
         "dbus-daemon", "dbus-system-bus-common", "dbus-session-bus-common", "libpam-systemd", "procps", "adduser",
         "base-files", "gawk", "mawk", "debianutils", "dash", "bash", "coreutils", "libc-dev-bin", "sensible-utils",
         "init-system-helpers", "passwd", "login",
         "openssl",  # ca-certificates wants it only for its script (the bundle is made by zbuduj-strefe.sh)
         "x11-common", "lsb-base", "sysvinit-utils",  # 0.14.0 step 3: libxss1/libxtst6 want them only for X11's scripts
         "libasound2-plugins", "pulseaudio-utils"}  # 0.20.15 (#15): unused ALSA plugins and CLI tools for pulseaudio


def pobierz(url):
    with urllib.request.urlopen(url, timeout=120) as r:
        return r.read()


def podpisane(dane):
    """The verified text of an InRelease (gpgv with Debian 13's keys), or an exception."""
    with tempfile.TemporaryDirectory() as d:
        we, wy = os.path.join(d, "InRelease"), os.path.join(d, "tresc")
        open(we, "wb").write(dane)
        # gpgv ends with 2 when one of the signatures is by a key we do not keep (Debian 12's, still on Debian 13's
        # files): at least one good signature by Debian 13's keys and no bad one are enough — like apt.
        st = subprocess.run(["gpgv", "--status-fd", "1", "--keyring", KLUCZE, "--output", wy, we],
                            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout.split("\n")
        if not any(w.startswith("[GNUPG:] GOODSIG ") for w in st) or any(w.startswith("[GNUPG:] BADSIG ") for w in st):
            sys.exit("InRelease bez dobrego podpisu Debiana 13")
        return open(wy, encoding="utf-8").read()


def spis(adres, galaz, czesc="main"):
    tresc = podpisane(pobierz(f"{adres}/dists/{galaz}/InRelease"))
    sekcja = tresc.split("\nSHA256:\n", 1)[1]
    for w in sekcja.splitlines():
        if not w.startswith(" "):
            break
        suma, rozmiar, nazwa = w.split()
        if nazwa == f"{czesc}/binary-amd64/Packages.xz":
            dane = pobierz(f"{adres}/dists/{galaz}/{czesc}/binary-amd64/Packages.xz")
            if hashlib.sha256(dane).hexdigest() != suma or len(dane) != int(rozmiar):
                sys.exit(f"{galaz}: Packages.xz niezgodny z InRelease")
            return lzma.decompress(dane).decode("utf-8")
    sys.exit(f"{galaz}: brak {czesc}/binary-amd64/Packages.xz w InRelease")


def wpisy(tekst, archiwum):
    for blok in tekst.split("\n\n"):
        p, klucz = {}, None
        for w in blok.split("\n"):
            if w.startswith(" ") and klucz:
                p[klucz] += "\n" + w
            elif ":" in w:
                klucz, v = w.split(":", 1)
                p[klucz] = v.strip()
        if "Package" in p:
            p["_archiwum"] = archiwum
            yield p


def spelnia(wersja, op, wymagana):
    """Debian's version relation, as dpkg compares versions: `wersja` op `wymagana` (op: << <= = >= >>)."""
    return subprocess.run(["dpkg", "--compare-versions", wersja, op, wymagana]).returncode == 0


def rozwiaz(pakiety, korzenie, juz, pomin=()):
    """The packages `korzenie` need, without those `juz` (an image below) has. A dependency `juz` gives must be met
    by its version there (0.25.0, ADR 0094): a layer never needs a newer image below than the one it is built on."""
    pomin = (POMIN | set(pomin)) - set(korzenie)  # 0.32.6: what an application names itself, it gets (dbus-daemon)
    dostarcza = {}
    for n, p in pakiety.items():
        for d in p.get("Provides", "").split(","):
            d = d.strip().split(" ")[0]
            if d:
                dostarcza.setdefault(d, []).append(n)
    wybrane, kolejka = {}, list(korzenie)
    while kolejka:
        n = kolejka.pop(0)
        if n in wybrane or n in pomin or n in juz:
            continue
        wybrane[n] = pakiety[n]
        for alt in (pakiety[n].get("Pre-Depends", "") + "," + pakiety[n].get("Depends", "")).split(","):
            if not alt.strip():
                continue
            wybor = None
            for a in alt.split("|"):
                warunek = re.search(r"\(\s*([<>=]+)\s*([^)\s]+)\s*\)", a)
                a = re.sub(r"\(.*?\)|\[.*?\]|:any", "", a).strip()
                if warunek and a in juz and not spelnia(juz[a]["Version"], warunek[1], warunek[2]):
                    sys.exit(f"{n} chce {a} ({warunek[1]} {warunek[2]}), a obraz bazowy ma {juz[a]['Version']} — "
                             "czeka na nowy obraz bazowy (robot K1)")
                if a in pomin:
                    wybor = ""
                    break
                if a in wybrane or a in juz or a in pakiety:
                    wybor = a
                    break
                if a in dostarcza:
                    wybor = sorted(dostarcza[a])[0]
                    break
            if wybor is None:
                sys.exit(f"brak zależności „{alt.strip()}” pakietu {n}")
            if wybor:
                kolejka.append(wybor)
    return wybrane


def zapisz(nazwa, opis, wybrane, chwila):
    tabela = os.path.join(REPO, "strefy", f"{nazwa}.txt")
    with open(tabela, "w", encoding="utf-8") as t:
        t.write(f"# Pakiety Debiana 13 {opis}. Nie edytuj ręcznie:\n"
                "# python3 -I scripts/odswiez-strefe.py. Budowa: scripts/zbuduj-strefe.sh (suma każdego pliku).\n"
                f"# migawka {chwila} (zapasowe źródło: snapshot.debian.org/archive/<archiwum>/{chwila}/)\n"
                "# pakiet wersja archiwum sha256 plik\n")
        for n in sorted(wybrane):
            p = wybrane[n]
            t.write(f"{n} {p['Version']} {p['_archiwum']} {p['SHA256']} {p['Filename']}\n")
    print(f"{nazwa}: {len(wybrane)} pakietów, {sum(int(p['Size']) for p in wybrane.values()) >> 20} MiB → {tabela}")


def tabele_aplikacji():
    """Every table of the applications: (table, its image, roots, description) — with the English ones (ADR 0103)."""
    for nazwa, korzenie, opis in APLIKACJE:
        yield nazwa, nazwa, korzenie, opis
        if nazwa in APLIKACJE_EN:
            yield f"{nazwa}-en", nazwa, APLIKACJE_EN[nazwa], f"{opis} (po angielsku)"


def mikrokod():
    """The newest intel-microcode of Debian 13 into jadro/wersja.env (scripts/mikrokod-intela.sh takes it from there)."""
    najnowszy = None
    for archiwum, adres, galaz in GALEZIE:
        for p in wpisy(spis(adres, galaz, "non-free-firmware"), archiwum):
            if p["Package"] == "intel-microcode" and (najnowszy is None or
                                                      spelnia(p["Version"], ">>", najnowszy["Version"])):
                najnowszy = p | {"_adres": adres}
    if najnowszy is None:
        sys.exit("intel-microcode: nie ma go w Debianie 13")
    plik = os.path.join(REPO, "jadro", "wersja.env")
    tekst = open(plik, encoding="utf-8").read()
    stara = re.search(r"^K1_MIKROKOD_WERSJA=(.*)$", tekst, re.M)[1]
    if not spelnia(najnowszy["Version"], ">>", stara):
        print(f"mikrokod Intela: {stara} — bez zmian")
        return
    for nazwa, wartosc in (("WERSJA", najnowszy["Version"]), ("SHA256", najnowszy["SHA256"]),
                           ("URL", najnowszy["_adres"]), ("PLIK", najnowszy["Filename"]),
                           ("MIGAWKA", f"{najnowszy['_archiwum']}/{time.strftime('%Y%m%dT%H%M%SZ', time.gmtime())}")):
        if not re.fullmatch(r"[A-Za-z0-9.+~:/_-]+", wartosc):  # the file is read by the shell
            sys.exit(f"intel-microcode: dziwna wartość pola {nazwa}")
        tekst = re.sub(rf"^K1_MIKROKOD_{nazwa}=.*$", lambda _: f"K1_MIKROKOD_{nazwa}={wartosc}", tekst, count=1, flags=re.M)
    with open(plik, "w", encoding="utf-8") as t:
        t.write(tekst)
    print(f"mikrokod Intela: {stara} → {najnowszy['Version']}")


def main():
    if sys.argv[1:] == ["--mikrokod"]:
        mikrokod()
        return
    if sys.argv[1:] == ["--aplikacje"]:
        for tabela, _, _, _ in tabele_aplikacji():
            print(tabela)
        return
    if sys.argv[1:] == ["--czcionki"]:
        pakiety = {p["Package"]: p for archiwum, adres, galaz in GALEZIE for p in wpisy(spis(adres, galaz), archiwum)}
        zapisz("czcionki", "z czcionkami stref i K1 (0.31.0, ADR 0123)", rozwiaz(pakiety, CZCIONKI, {}),
               time.strftime("%Y%m%dT%H%M%SZ", time.gmtime()))
        return
    argumenty = sys.argv[1:]
    tylko_aplikacje = "--tylko-aplikacje" in argumenty
    if tylko_aplikacje:
        argumenty.remove("--tylko-aplikacje")
    bledy = argumenty[1] if argumenty[:1] == ["--bledy-aplikacji"] and len(argumenty) == 2 else None
    if argumenty and bledy is None:
        sys.exit("użycie: odswiez-strefe.py [--tylko-aplikacje] [--bledy-aplikacji PLIK] | --aplikacje | --mikrokod | --czcionki")
    pakiety = {}
    for archiwum, adres, galaz in GALEZIE:
        for p in wpisy(spis(adres, galaz), archiwum):
            pakiety[p["Package"]] = p
    chwila = time.strftime("%Y%m%dT%H%M%SZ", time.gmtime())
    juz, baza = {}, {}
    if tylko_aplikacje:  # 0.25.0 (ADR 0094): the base as K1 has it — the packages and versions in strefy/baza.txt
        with open(os.path.join(REPO, "strefy", "baza.txt"), encoding="utf-8") as t:
            baza = {w.split()[0]: {"Version": w.split()[1]} for w in t if w.strip() and not w.startswith("#")}
    for nazwa, korzenie, opis in ([] if tylko_aplikacje else OBRAZY):
        wybrane = rozwiaz(pakiety, korzenie, juz)
        zapisz(nazwa, opis, wybrane, chwila)
        juz.update(wybrane)
        if nazwa == "baza":
            baza = dict(wybrane)
    for nazwa, obraz, korzenie, opis in tabele_aplikacji():  # 0.14.0 step 2b: each on the base alone; an error keeps it
        try:
            zapisz(nazwa, opis, rozwiaz(pakiety, korzenie, dict(baza), POMIN_APL.get(obraz, ())), chwila)
        except SystemExit as e:
            if bledy is None:
                raise
            with open(bledy, "a", encoding="utf-8") as b:
                b.write(f"{nazwa}\t{e}\n")
            print(f"{nazwa}: BŁĄD — {e} (tabela bez zmian)")


if __name__ == "__main__":
    main()
