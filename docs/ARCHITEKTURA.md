# Architektura K1 — jak to jest zbudowane

Specyfikacja (co i dlaczego): [`SPEC.md`](SPEC.md). Decyzje: [`adr/`](adr/README.md).
Ten plik opisuje **stan obecny**: mapę repo, przebieg budowy i startu, konwencje.

## W jednym zdaniu
K1 = jądro Linux (własna, minimalna konfiguracja) + nasz initramfs, init, nadzorca, usługi grafiki
i wejścia, pulpit i aplikacje — wszystko w C (statycznie z musl), każda usługa w osobnej klatce.
Działa z pendrive'a i z dysku laptopa, w maszynach wirtualnych (ISO) i w testach w QEMU. Nie ma dystrybucji, powłoki ani
bibliotek. Obce aplikacje (przeglądarka) działają w strefach — mikro-maszynach z własnym jądrem.

## Mapa repozytorium

Jeden wiersz na katalog. Szczegóły części (moduły, kanały, klatki, testy) — w jej opisie w `docs/komponenty/`; skrót dla
asystentów — `AGENTS.md` §3, moduły po kolei — `docs/MAPA-KODU.md`.

| Ścieżka | Co tu jest |
|---|---|
| `VERSION`, `CHANGELOG.md` | wersja K1 (SemVer) i historia zmian (każdy wpis ma „Opis w K1:” — pokazuje go Ustawienia → Aktualizacje) |
| `Makefile` | kompilacja programów K1 (musl) i testów na hoście; listy testów `TESTY_HOST` i fuzzerów `FUZZ` |
| `src/wspolne/` | kod wspólny: **`k1_uslugi.h` — jedyne listy usług `K1_SYSTEM`, aplikacji `K1_APLIKACJE` i stref `K1_STREFY`** (nowa usługa albo aplikacja = jeden wiersz), protokół usług `k1_komunikat` (sprawdzanie według kanałów w `k1_kom_<kanał>.c`), kanały, klatka, log, formaty z ustalonym układem (K1-EFI, manifest, ogłoszenie, paczka, opis ekranu), klient skarbca, typy plików `K1_TYPY`, SHA-256, AES, SHA-1 |
| `src/initramfs/`, `src/init/`, `src/ladowacz/` | `/init` w initramfs (rdzeń przez dm-verity, przełączenie korzenia), `/rdzen/init` — PID 1 (`docs/komponenty/initramfs.md`, `init.md`) i `/rdzen/system/ladowacz` — ładowacz podpisanych modułów jądra (`ladowacz.md`, ADR 0134) |
| `src/nadzorca/` | `/rdzen/system/nadzorca` — usługi i aplikacje w klatkach (`KLATKA_<NAZWA>` w `profile.c`), kanały (`kanaly.h`), urządzenia, sieć, strefy, aktualizacje (`docs/komponenty/nadzorca.md`) |
| `src/ekran/`, `src/grafika/`, `src/wejscie/` | jedyny proces z DRM/KMS (składanie okien, kursor, ramka strefy, opis ekranu dla testów), renderer i paleta `K1_*`, klawiatura/mysz/touchpad (`ekran.md`, `wejscie.md`) |
| `src/gui/`, `src/logowanie/` | pulpit: paski, menu Start, ikony, okienka, przełącznik okien (`gui.md`); ekran hasła (`logowanie.md`) |
| `src/przybornik/` | przybornik okien aplikacji: rysowanie, tekst, ikony `K1_IK_*`, przyciski, menu, przeciąganie, zaznaczanie (`aplikacje.md`) |
| `src/aplikacje/` | `/rdzen/aplikacje/<program>` — aplikacje z `K1_APLIKACJE`: Zegar, Notatki, Ustawienia, Zasoby, Instalator, Kalkulator, Pliki, Wybór pliku, Podgląd, Sklep, Muzyka (`aplikacje.md`, `ustawienia.md`, `zasoby.md`, `pliki.md`) |
| `src/skarbiec/` | `/rdzen/system/skarbiec` — zaszyfrowane dane na partycji „K1-DANE” (format 2, ADR 0036), pliki i foldery, dyski stref (`skarbiec.md`) |
| `src/instalator/` | `/rdzen/system/instalator` — program zapisujący: instalacja na dysk (GPT), aktualizacja z pendrive'a i z sieci, pliki startowe (`instalator.md`, `aktualizacja.md`) |
| `src/siec/` | `/rdzen/system/siec` — DHCP, zegar z internetu, Wi-Fi (opisy sieci, logowanie WPA2, zapamiętane sieci); gniazda i karty — nadzorca (`siec.md`) |
| `src/dzwiek/` | `/rdzen/system/dzwiek` — jedyny proces z kartą dźwiękową: mieszanie klientów, słuchawki, korektor, Kons Spatial Audio, mikrofon (`dzwiek.md`) |
| `src/bluetooth/` | `/rdzen/system/bluetooth` — klawiatury, myszy, słuchawki i głośniki bez kabla: parowanie, urządzenia, dźwięk SBC (`bluetooth.md`) |
| `src/strefa/` | `/rdzen/system/strefa` — VMM jednej strefy (KVM, virtio, okno, połączenia stron) i `gosc/` — nasze programy w strefie: `/init`, kompozytor Wayland, przekaźnik, pobieranie aktualizacji (`strefa.md`, `strefa-srodek.md`, `strefa-komunikaty.md`, `raptor-bridge.md`, `szybka-grafika.md`) |
| `src/lacznik/` | `/rdzen/system/lacznik` — czyta za VMM prośby stron o połączenie i odpowiedzi DNS; jeden proces na strefę (`lacznik.md`, ADR 0124) |
| `src/zwiadowca/` | czyta za nadzorcę to, czego K1 nie wytworzył: partycję K1-EFI, tablicę partycji, wpisy startowe UEFI; jeden proces w klatce na pytanie (`zwiadowca.md`, ADR 0122) |
| `src/czytnik/`, `src/pisarz/`, `src/dekoder/`, `src/dekoder_muzyki/` | pendrive dla Plików i otwieranych z niego plików (FAT, exFAT, NTFS; tylko odczyt), zapis na pendrive po geście (FAT16, FAT32, exFAT), jeden obraz → piksele i jeden plik muzyki → opis albo próbki F32 48 kHz, w osobnych klatkach (`czytnik.md`, `pisarz.md`, `dekoder.md`, `dekoder_muzyki.md`) |
| `src/filmy/` | dekoder filmów: film ze strefy → karta graficzna (VA-API, i965) → klatki NV12, jeden na strefę, w klatce (`filmy.md`) |
| `src/posrednik/` | pośrednik grafiki: prośby mostu native context ze strefy → sprawdzone pole po polu → karta graficzna (i915 albo amdgpu), jeden na strefę, w klatce (`posrednik.md`) |
| `src/zewnetrzne/` | Monocypher, Wuffs, dr_libs/stb_vorbis (`muzyka/`, dla `dekoder_muzyki`) i fortify-headers, a także sumy źródeł bibliotek dekodera filmów (`va/zrodla.txt`: libva, i965, libdrm — budowane przez `zbuduj-va.sh`), Mesy dla strefy (`mesa/zrodla.txt`, `zbuduj-mese.sh`) i FFmpeg dla strefy (`ffmpeg/zrodla.txt`, `zbuduj-ffmpeg.sh`) — dwa ostatnie w obrazie strefy, nie w K1 — jedyny obcy kod w programach K1 (`docs/ZALEZNOSCI.md`) |
| `jadro/` | wersja jądra (`wersja.env`, zmienia ją też robot), fragmenty konfiguracji (`k1.config`, `k1-zamkniete.config`, `strefa.config`), listy opcji świadomie odrzuconych, pliki od producentów kart, klucze PGP (`jadro/README.md`, `docs/komponenty/jadro.md`) |
| `musl/` | biblioteka C programów K1: wersja i suma, klucz PGP, łatki (`musl/README.md`) |
| `strefy/` | obrazy stref: tabele pakietów Debiana z sumami — obraz bazowy (`baza.txt`), warstwa przeglądarki (`przegladarka.txt`) i warstwy aplikacji ze Sklepu (`discord.txt`, `spotify.txt`, `libreoffice.txt`; ADR 0066 — zmienia je też robot), ustawienia Firefoksa, klucze archiwum (`strefy/README.md`) |
| `narzedzia/` | narzędzia budowy na hoście: czcionki → bitmapy, plik zapasowych znaków, ekran startowy i karta klucza GRUB-a, podpis manifestów i ogłoszenia wydania, klucz Secure Boot, klucz podpisu modułów (`klucz_modulow.py`) i indeks modułów `K1M1` (`indeks_modulow.py`) |
| `testy/host/`, `testy/system/`, `testy/qemu/` | testy na hoście i fuzzing; program testowy w systemie (obraz testowy); biblioteka testów QEMU `k1qemu.py` (`docs/TESTY.md`) |
| `testy/wzorce/`, `testy/stanowisko/`, `testy/acpi/` | zrzuty wzorcowe okien K1 (zmienia je `scripts/przyjmij-wzorce.sh` po „OK” właściciela); stanowisko na hoście (Firefox z kompozytorem strefy); sztuczna bateria dla QEMU |
| `scripts/` | budowa, QEMU, testy, kontrole, robot (niżej) |
| `docs/` | SPEC, ADR, ten plik, `DO_ZROBIENIA.txt` (plan), plany wersji, TESTY, SLOWNIK, WYGLAD, ZALEZNOSCI, RYZYKA, `INSTRUKCJA.md` (uruchomienie, instalacja, budowa), `komponenty/`, `obrazy/` (logo i zrzuty ekranu do README); zamknięte plany do 0.19.0 — w poprzednim repozytorium (Conrad3k/Kons-OS) |
| `AGENTS.md`, `CLAUDE.md`, `.claude/skills/kons-dev/` | zasady dla asystentów (Claude, Codex) i przewodnik po pracy w repo |
| `.github/workflows/` | `k1.yml` — CI: na PR-ze z etykietą `testy` budowa i pełne testy, na `main` i `beta` sama budowa i wydanie (tag, ISO, obraz USB, ogłoszenie, paczka), gdy `VERSION` ma nową wersję; `sklep.yml` — „Store apps”: warstwy aplikacji i katalog w wydaniu `k1-sklep` (`docs/komponenty/sklep.md`); `ogloszenie.yml` — codzienne odświeżenie ogłoszenia obu gałęzi; `robot.yml` — robot K1, `robot-aplikacje.yml` — robot aplikacji ze Sklepu (`docs/komponenty/robot.md`); `fuzzing.yml` — co noc fuzzing wszystkich parserów (`docs/TESTY.md`); `sprzatanie-artefaktow.yml`, `sprzatanie-przebiegow.yml` (`docs/komponenty/sprzatanie.md`) |
| `.github/ISSUE_TEMPLATE/`, `.github/pull_request_template.md` | szablony zgłoszeń (Feedback z testu, Błąd, Pomysł) i szablon PR-a z sekcją „Drzwi w jedną stronę” (ADR 0090) |
| `build/` | wszystko, co powstaje przy budowie (ignorowane przez git) |

### Skrypty

| Skrypt | Co robi |
|---|---|
| `przygotuj-srodowisko.sh` | instaluje pakiety Ubuntu potrzebne do budowy i testów |
| `zbuduj.sh` | wszystko: `zbuduj-jadro.sh`, `zbuduj-musl.sh`, `zbuduj-obraz.sh` (z nim `zbuduj-mese.sh`, `zbuduj-ffmpeg.sh`, `zbuduj-strefe.sh` i `zbuduj-sterowniki.sh`), `zbuduj-k1efi.sh`, `zbuduj-iso.sh`, `zbuduj-usb.sh`, także `zbuduj-iso.sh --test` i `zbuduj-usb.sh --test` (kopia testowa wydania: obrazy z `k1-test.efi`) |
| `zbuduj-musl.sh` | musl dla programów K1: pobranie (suma, podpis PGP), łatki, budowa → `build/musl` |
| `zbuduj-mese.sh` | Mesa dla strefy przeglądarki (szybka grafika): źródła i meson z sumami w `src/zewnetrzne/mesa/zrodla.txt`; etap 1 — `mesa_clc` z LLVM 18 (tylko budowa), etap 2 — libdrm_amdgpu 2.4.134 statycznie, etap 3 — iris z `intel-virtio-experimental` i radeonsi z `amdgpu-virtio` (ADR 0079), EGL, GBM, bez LLVM → `build/mesa/inst`; pomija budowę przy tym samym znaku (CI na PR-ze: pamięć podręczna) |
| `zbuduj-ffmpeg.sh` | FFmpeg dla strefy przeglądarki (ADR 0063 pkt 7): źródła z sumą w `src/zewnetrzne/ffmpeg/zrodla.txt`; tylko `libavcodec.so.61` i `libavutil.so.59` (H.264, AAC, VA-API, LGPL, bez programów) → `build/ffmpeg/inst`; ok. 1–2 min, pomija budowę przy tym samym znaku |
| `zbuduj-va.sh` | biblioteki dekodera filmów: libdrm, libva, i965 z pakietów Debiana (sumy w `src/zewnetrzne/va/zrodla.txt`), statycznie z naszym musl → `build/va`; woła go `make` |
| `zbuduj-strefe.sh` | obraz bazowy stref i warstwa przeglądarki z pakietów Debiana z `strefy/baza.txt` i `strefy/przegladarka.txt` (sumy) |
| `zbuduj-sterowniki.sh` | (ADR 0134) buduje `sterowniki.img` (i `sterowniki-test.img` z modułami testowymi `mac80211_hwsim` i `hci_vhci`): podpisane `.ko`, binarny indeks `indeks.bin` (`K1M1`) i pliki kart (`firmware/`) w SquashFS + `dm-verity` |
| `odswiez-strefe.py` | odświeża tabele pakietów stref (`strefy/baza.txt`, `strefy/przegladarka.txt`, warstwy aplikacji ze Sklepu — `strefy/discord.txt` i inne) — najnowsze wersje z Debiana; `--tylko-aplikacje` — same warstwy aplikacji na obecnej bazie (zależność z warunkiem wersji sprawdzana na wersji z bazy); używają go oba roboty |
| `aplikacje-sklepu.py` | aplikacje ze Sklepu z warstwą do zbudowania: numer strefy i obraz z `K1_STREFY` (wiersze `SKLEP` z tabelą `strefy/<obraz>.txt`; `--warstwy` — też angielskie `<obraz>-en`, ADR 0103) — dla `zbuduj-strefe.sh`, `zbuduj-aplikacje.sh`, `wersje-aplikacji.py` i `katalog-sklepu.py` |
| `zgodnosc-bazy.py` | (ADR 0073) **zgodność bazy**: SHA-256 wydania Debiana i nazw pakietów `strefy/baza.txt` — dla `zbuduj-obraz.sh` (rdzeń `/rdzen/strefy/baza.zgodnosc`, katalogi testów), `zbuduj-aplikacje.sh` i `robot.sh` |
| `sprawdz-aplikacje.py` | (ADR 0097) **komplet aplikacji** ze Sklepu: mówi, których wierszy i plików brakuje aplikacji z `K1_STREFY` (pakiety, wersja, program, ikona, teksty, test, opis) i gdzie je dopisać; woła go `sprawdz-czytelnosc.py` |
| `sprawdz-karty.py` | (ADR 0126) **komplet rodzin kart graficznych**: mówi, czego brakuje rodzinie z mostem w `K1_RODZINY_KART` (sterownik jądra, format próśb, plik pośrednika, lista ioctl, capset, testy, opis) i gdzie to dopisać; znajduje kod, który wie o karcie poza tabelą; `--plan <sterownik>` — cała praca dla rodziny bez mostu; woła go `sprawdz-czytelnosc.py` |
| `wersje-aplikacji.py` | (ADR 0094) **wersje aplikacji** ze Sklepu — tabela `strefy/sklep.txt` (obraz, wersja, najstarsza wersja K1, suma tabeli pakietów): lista, `--sprawdz` (tabela pakietów nie zmieni się bez nowej wersji — też `sprawdz-czytelnosc` punkt 15), `--nowa OBRAZ [WERSJA]` (robot: PATCH + 1) |
| `zbuduj-aplikacje.sh` | (ADR 0094) same warstwy aplikacji ze Sklepu dla workflow „Store apps”: nagłówki jądra, musl, programy strefy, Mesa, FFmpeg, `zbuduj-strefe.sh`, zgodność bazy → `build/wynik/k1-sklep-<obraz>.img` + `.img.linia` i `strefa-baza.zgodnosc` (bez jądra i obrazu K1) |
| `katalog-sklepu.py` | (ADR 0094) katalog Sklepu gałęzi w wydaniu `k1-sklep`: `plan` (aplikacje bez wpisu swojej wersji dla zgodności bazy drzewa), `zloz` (katalog od nowa: nowe wpisy, najwyżej dwie stare zgodności, podpis; wypisuje obrazy do wgrania; z `en` — katalog angielski na podstawie domyślnego), `odbij` (wpisy Głównej w katalogu Bety — bez cofania wersji), `sprzataj` (obrazy bez wpisu od ponad 8 dni); używa `narzedzia/wydanie` (`sklep`, `pokaz-sklep`) |
| `zbuduj-k1efi.sh` | zamknięte jądro `k1.efi` (linia poleceń z `jadro/cmdline-wydanie` i rdzeń w środku), podpis Secure Boot (ADR 0022); ADR 0059: także `k1-test.efi` z `console=ttyS0` — tylko do kopii testowej wydania |
| `zbuduj-usb.sh` | obraz na pendrive: K1-EFI w formacie 2 (A/B, grubenv, blok układu) + K1-DANE (ADR 0016, 0022); `--test`: `k1-<wersja>-test-usb.img` z `k1-test.efi` (bez paczki i ogłoszeń) |
| `zbuduj-iso.sh`, `plyta.py` | (ADR 0010, 0136) obraz ISO: GRUB (UEFI/BIOS) i cała partycja K1-EFI z obrazu USB, bez pustych miejsc — z płyty K1 startuje, instaluje się i otwiera Przeglądarkę; `plyta.py` dzieli partycję na części i sprawdza, że płyta oddaje ją co do bajtu; `--test`: `k1-<wersja>-test.iso` z `k1-test.efi` |
| `zbuduj-jadro.sh` | pobiera jądro (suma + podpis PGP), konfiguruje, sprawdza fragment, kompiluje `bzImage` i moduły `.ko`, podpisuje je kluczem K1 |
| `zbuduj-obraz.sh` | kompiluje programy, sprawdza binaria, składa `initramfs.cpio`, obrazy SquashFS i `sterowniki.img` |
| `uruchom-qemu.sh` | uruchamia K1 w QEMU (log szeregowy do pliku, monitor do gniazda); `--iso PLIK [--uefi] [--vga virtio]` — start z ISO; `--sterowniki PLIK\|-` — obraz sterowników na dysku virtio (`0x18`) |
| `zrzut-ekranu.sh` | zrzut ekranu działającej maszyny (PNG) |
| `testy.sh`, `test-*.sh` (także `test-ratunek.sh`, `test-tpm.sh`, `test-wydanie.sh`, `test-obok.sh`, `test-powrot.sh`, `test-powitanie.sh`, `test-jezyk.sh`), `stanowisko.sh`, `arkusz-wzorcow.py`, `przyjmij-wzorce.sh` | testy (to uruchamia CI) — co sprawdza każdy skrypt: [`docs/TESTY.md`](TESTY.md) |
| `robot.sh`, `porownaj-jadro.sh` | robot aktualizacji (ADR 0047): nowe jądro i pakiety strefy, porównanie konfiguracji przy nowej linii jądra (`docs/komponenty/robot.md`) |
| `robot-aplikacje.sh` | (ADR 0094) robot aplikacji ze Sklepu (`robot-aplikacje.yml`): tabele pakietów aplikacji na obecnym obrazie bazowym, nowa wersja aplikacji przy zmianie, Issue przy błędzie — bez nowej wersji K1 (`docs/komponenty/robot.md`) |
| `nazwy-kart.py` | `src/zewnetrzne/karty/amdgpu.ids` (libdrm, bez zmian) → `amdgpu_ids.h` dla nazw kart graficznych w Zasobach; uruchamia człowiek po wymianie pliku (`src/zewnetrzne/karty/README.md`), zgodność pilnuje `test_modele` |
| `jezyki.py` | (ADR 0100) teksty po polsku i po angielsku: `sprawdz` (każdy tekst dla użytkownika ma parę w `jezyki/angielski/`, formaty się zgadzają — też `sprawdz-czytelnosc.py`), `brakuje` (gotowe wiersze do wklejenia), `generuj` (tabela dla programów, przy budowie) |
| `opisy-wersji.py` | „Opis w K1:” z `CHANGELOG.md` do ogłoszenia wydania (ADR 0046); sprawdza, że każdy wpis od 0.10.5 go ma, a od 0.30.0 zaczyna się od angielskiego opisu; `--galaz`: ogłoszenie Głównej bez wpisów „BETA” (ADR 0090) |
| `nastepna-wersja.sh` | (ADR 0090) następny wolny numer w MINOR — wspólny licznik obu gałęzi: tagi `k1-v<MINOR>.*` i `VERSION` gałęzi `main` i `beta` |
| `pliki-wydania.sh`, `notatki-wydania.py` | pliki, tytuł i notatki wydania na GitHubie dla `k1.yml` (najpierw po angielsku, niżej po polsku) — Głównego i Beta (tytuł z „BETA”, bez ogłoszenia formatu 1; ogłoszenie i katalog Bety także w `k1-galaz-beta`) |
| `synchronizuj-bete.sh`, `scal-galezie.py`, `beta-rowna-glownej.sh` | (ADR 0090, D6) start sesji na gałęzi Beta: gałąź robocza od `origin/beta` + scalenie `origin/main` z rozstrzyganiem konfliktów `VERSION` (większy) i `CHANGELOG.md` (kolejność numerów); sprawdzenie dla robota, czy Beta ma jakieś zmiany ponad Główną |
| `oprogramowanie-kart.sh` | pliki od producentów kart i baza przepisów radiowych (tabela `jadro/oprogramowanie-kart.txt`, sumy SHA-256): mikrokod procesorów do jądra, pliki kart do `sterowniki.img` |
| `pliki-wzmacniaczy.py` | (ADR 0138) pisze od nowa tabelę `jadro/pliki-wzmacniaczy.txt` — pliki wzmacniaczy głośników laptopów (kilkaset modeli) z rozpakowanego wydania linux-firmware |
| `mikrokod-intela.sh` | mikrokod procesorów Intela dla jądra z pakietu Debiana (tabela `jadro/mikrokod-intela.txt`, wersja i suma w `jadro/wersja.env`; ADR 0119) |
| `latki-jadra.sh` | nakłada łatki K1 z `jadro/latki/` na źródła jądra; niepasującą pomija i zostawia ostrzeżenie dla robota (ADR 0119) |
| `uslugi-systemu.sh` | nazwy usług systemu z `K1_SYSTEM` (dla `Makefile` i `zbuduj-obraz.sh` — jedna lista) |
| `ppm-na-png.py` | podgląd grafiki na hoście: PPM → PNG |
| `sprawdz-binaria.sh`, `sprawdz-konfiguracje-jadra.sh`, `sprawdz-kspp.sh` | kontrole bezpieczeństwa |
| `sprawdz-ioctle.py` | listy ioctl karty graficznej w klatkach (`src/nadzorca/ioctle_karty.h`) porównane z tym, co naprawdę mają w kodzie `ekran`, `filmy` i `posrednik` — przy każdej budowie obrazu (ADR 0097) |
| `sprawdz-wywolania.py` | listy wywołań jądra i `ioctl` nadzorcy, ładowacza i PID 1 (`wywolania.h`) porównane z tym, co naprawdę mają w kodzie — przy każdej budowie obrazu (ADR 0112, 0134) |
| `sprawdz-powtarzalnosc.sh` | drugi build w osobnym katalogu i porównanie sum (powtarzalność) |
| `sprawdz-czytelnosc.py` | zasady czytelności (`AGENTS.md`): limity wielkości plików i funkcji, opis każdej usługi, aplikacji i komunikatu, wpisy „Tymczasowe”, spis ADR, istniejące ścieżki w dokumentach, każdy skrypt, test i fuzzer opisany, stan wersji w instrukcji (`docs/INSTRUKCJA.md`) i planie, przewodnik `AGENTS.md` zgodny ze skillem, dokumenty bez drugiej osoby — pierwszy krok `test-m1.sh` |
| `wspolne.sh` | wspólne funkcje skryptów: `make_jadra` (make w katalogu jądra), `grub_poczatek` (początek każdego grub.cfg), `verity`, `obraz_fat`, `efi_podpisane`, `bateria_aml`, `zamknij_qemu` (koniec maszyny testowej), `log_k1` (log bez komunikatów jądra wpisanych w środek wiersza K1) |

## Jak powstaje obraz

```
jadro/wersja.env ──► pobranie + SHA-256 + podpis PGP ──► allnoconfig + jadro/k1.config ──► bzImage + podpisane .ko
                                                       └► allnoconfig + jadro/strefa.config ──► strefa-jadro ──► /rdzen/strefy/jadro
                                                         (sprawdzenie każdej opcji)    └► nagłówki UAPI, gen_init_cpio
IBM Plex (fonts-ibm-plex) ──► narzedzia/czcionki.c (FreeType, host; style × skale, ADR 0089) ──► build/gen/k1_czcionki_dane.c
IBM Plex + strefy/czcionki.txt (Noto Sans CJK, Noto Color Emoji) ──► narzedzia/znaki.c (host, ADR 0123) ──► /rdzen/czcionki/znaki
musl/wersja.env ──► pobranie + SHA-256 + podpis PGP + musl/latki ──► build/musl (libc.a, musl-gcc)
src/ ──► build/musl/bin/musl-gcc (static-pie, flagi SPEC §11, _FORTIFY_SOURCE=3 z src/zewnetrzne/fortify-headers)
         ──► k1-initramfs, init, ladowacz, nadzorca, usługi z K1_SYSTEM, aplikacje z K1_APLIKACJE, k1-test-systemu
         ──► sprawdzenie ELF i pułapek fortify (sprawdz-binaria.sh)
                     initramfs.cpio  ◄── /init (k1-initramfs)
                     sterowniki.img  ◄── podpisane .ko + indeks.bin (K1M1) + firmware/ (SquashFS zstd + dm-verity, ADR 0134)
                     rdzen.squashfs  ◄── init, system/{nadzorca, ladowacz + usługi z K1_SYSTEM}, aplikacje/{z K1_APLIKACJE},
                                         katalogi jadro/{dev,proc,sys,sterowniki} + plik sterowniki.skrot, strefy/{jadro, baza.skrot,
                                         baza.zgodnosc, przegladarka.skrot (ADR 0050, 0066, 0073), dysk.img — pusty dysk strefy, mke2fs przy budowie}
                     strefa-baza.img, strefa-przegladarka.img, strefa-<aplikacja>.img ◄── pakiety Debiana + gosc,
                                         kompozytor, przekaznik, agent + nasza Mesa i FFmpeg (SquashFS zstd, bloki 128 KiB)
                                         + drzewo dm-verity; sterowniki, baza i przeglądarka w miejscu A/B za k1.efi, aplikacje ze Sklepu
                                         w wydaniu i w skarbcu
                     rdzen-test.squashfs ◄── + system/test-systemu (+ plik ze „#!” i niepodpisany .ko do testów negatywnych)
                     k1.efi ◄── to samo jądro + wbudowana linia poleceń (noinitrd) + initramfs z rdzen.squashfs,
                                podpis Secure Boot (klucz z K1_KLUCZ_PODPISU; bez niego — deweloperski)
                     k1-<wersja>.iso ◄── GRUB (UEFI + BIOS) + cała K1-EFI z obrazu USB bez pustych miejsc (/k1/a.img, /k1/reszta.img)
                                         i blok „K1P1”, który mówi, gdzie leżą jej części (ADR 0136)
                     k1-<wersja>-usb.img ◄── GPT: K1-EFI 1600 MiB (shim, GRUB, MokManager, grubenv, /k1/a.img = FAT z k1.efi
                                                  + sterowniki.img + obraz bazowy + warstwa przeglądarki z drzewami dm-verity; /k1/b.img;
                                                  miejsca po 768 MiB) + K1-DANE; na dysku K1-EFI 3 GiB (z poczekalnią)
                                                  + K1-DANE
                     k1-<wersja>-test.iso, k1-<wersja>-test-usb.img ◄── to samo z k1-test.efi (log na porcie
                                                  szeregowym; ADR 0059) — tylko testy QEMU, nie wydanie
```
Wynik w `build/wynik/` (+ `SHA256SUMS`, `srodowisko.txt`). Build jest powtarzalny: stały
`SOURCE_DATE_EPOCH` (data ostatniego commita), stałe dane budowy jądra, `-frandom-seed`.
**Gałąź budowy** (ADR 0090 pkt 6): zmienna `K1_GALAZ` (`glowna` — domyślnie — albo `beta`; ustawia ją CI, nigdy plik
w repozytorium) trafia do programów jako `K1_GALAZ_BUDOWY` (0 / 1, `Makefile`, plik `build/gen/galaz` — zmiana gałęzi buduje
programy od nowa) i do narzędzia wydania (`--galaz`: flaga w ogłoszeniu i katalogu Sklepu, wydanie Beta bez
`k1-ogloszenie.bin` formatu 1). Powtarzalność sprawdza się dla każdej gałęzi osobno
(`K1_GALAZ=beta scripts/zbuduj.sh && K1_GALAZ=beta scripts/sprawdz-powtarzalnosc.sh`).

## Jak startuje system

```
QEMU (-kernel bzImage -initrd initramfs.cpio, dysk virtio = rdzen.squashfs) — testy
  albo ISO: firmware (UEFI/BIOS) → GRUB (tryb graficzny) → k1.efi
  albo pendrive/dysk: UEFI → shim (MS) → GRUB (Canonical) → grubenv (miejsce A/B, próba raz) →
       (Secure Boot nie zna klucza K1 → karta klucza i MokManager, ADR 0108) →
       loopback /k1/<miejsce>.img → k1.efi (z Secure Boot: podpis sprawdzony przez shim, klucz K1 w MOK)
       (ADR 0058): 1 s na Esc → menu (K1, tryb ratunkowy, poprzednia wersja); dwa starty bez obrazu
       (k1_licznik) → menu z trybem ratunkowym; tryb ratunkowy = ten sam k1.efi z k1_tryb=r w grubenv
 └─ jądro 7.3 ─── otwiera /dev/console w initramfs, uruchamia /init (konsola: testy — port szeregowy ttyS0; wydanie —
                  ttynull, nic na zewnątrz, ADR 0059; błąd krytyczny PID 1 → ekran awarii: panika jądra
                  z opisem K1 na obrazie, po 60 s ponowne uruchomienie)
     └─ k1-initramfs (PID 1)
          /proc/cmdline → k1.rdzen=/dev/vda albo =wbudowany (/rdzen.squashfs przez loop) (walidacja)
          tmpfs → nowy korzeń: aplikacje/ dane_uzytkownika/ rdzen/
          SquashFS przez dm-verity (skrót z linii poleceń) → /rdzen (ro) ; korzeń → ro ;
          usunięcie initramfs ; MS_MOVE + chroot
          execve /rdzen/init
     └─ /rdzen/init (PID 1)
          sysctl bezpieczeństwa → montowania /rdzen/jadro/{dev,proc,sys}, cgroup2, /dane_uzytkownika
          „K1: init OK” → /rdzen/system/nadzorca → pętla sygnałów (sieroty, wyłączanie)
     └─ nadzorca (root we własnej klatce; ADR 0007, 0112) — każda usługa w klatce: UID, 0 capabilities, NO_NEW_PRIVS,
        │  Landlock bez ścieżek, seccomp, cgroup; fd 0/1 = /dev/null, fd 2 = pipe logu → nadzorca → konsola;
        │  fd 3 = kanał od nadzorcy (klient ekranu: do ekranu), kolejne — kanały z wiersza usługi (k1_uslugi.h)
          ├─ ladowacz (uid 116; ADR 0134) — startowany przed klatką nadzorcy: montuje sterowniki.img (dm-verity) w
          │  /rdzen/jadro/sterowniki, zamyka własną klatkę (tylko CAP_SYS_MODULE) i ładuje podpisane moduły jądra;
          │  w trybie ratunkowym albo bez obrazu zapisuje kernel.modules_disabled=1 i kończy pracę
          ├─ skarbiec (uid 103) — partycja K1-DANE (dane zaszyfrowane; nadzorca czeka na nią do 3 s, z pendrive'em do 15 s), potem
          ├─ ekran (101; karta graficzna, składanie okien) → wejscie (100; klawiatura, mysz)
          ├─ gui (102; pulpit) albo logowanie (104), gdy jest hasło
          │  [tryb ratunkowy (ADR 0058): tylko ekran, wejscie i ekran ratunkowy (logowanie --ratunek);
          │   raport na pendrive pisze instalator (105)]
          ├─ siec (108) przy starcie: adres od routera, zegar z internetu, Wi-Fi
          ├─ dzwiek (111) przy starcie: jedyny proces z kartą dźwiękową, mieszanie klientów, słuchawki, mikrofon (ADR 0054, 0065)
          ├─ bluetooth (115) przy starcie: czeka na kartę, paruje i łączy urządzenia, gniazda otwiera nadzorca (ADR 0127)
          ├─ na prośbę gui: aplikacje z K1_APLIKACJE (UID 200+); strefy (300+, VMM — przeglądarka i aplikacje ze Sklepu);
          │  instalator (105) na prośbę okna Instalatora albo Ustawień → Aktualizacje (też po pobraniu wersji z sieci);
          │  czytnik (106, jeden na pendrive) na prośbę Plików; dekoder (107, jeden obraz) na prośbę Plików albo Podglądu;
          │  dekoder_muzyki (112, jeden plik muzyki) na prośbę Muzyki (ADR 0084);
          │  strefa pobierania (bez okna) — sprawdzanie i pobieranie aktualizacji i obrazów Sklepu (aktualizacja.c, sklep.c)
          ├─ filmy (109) i posrednik (110) przy starcie: jednorazowe pytanie, co umie karta (Ustawienia); przy strefie
          │  z przełącznikiem — dekoder filmów (400 + nr) i pośrednik grafiki (500 + nr) tej strefy, jedyne z węzłem
          │  render karty (ADR 0049, 0079)
          restart po awarii (0,2/1/2/4/4 s, maks. 5 na minutę); koniec ekranu → restart klientów;
          potwierdzenie startu A/B (rozruch.c): 15 s pulpitu albo ekranu hasła, liczone od pierwszego obrazu na ekranie
          (EKRAN_OBRAZ)
          szczegóły (kanały, deskryptory, etapy startu): docs/komponenty/nadzorca.md
          [obraz testowy: test-systemu (root, fd 3: kanał testowy) → po jego końcu nadzorca kończy się]
```
Szczegóły i tabela montowań: ADR 0004. Błędy: ADR 0005.

### Kto na co czeka przy starcie
Części startują równolegle, a jądro dodaje urządzenia, kiedy chce. Zasada (ADR 0098): **czeka się na stan albo na zdarzenie,
a czas jest tylko górną granicą** — i każde czekanie ma tu wiersz. Zdarzenia jądra (uevent) nadzorca słucha, zanim
pierwszy raz spojrzy na urządzenia i zanim uruchomi usługi; usługę, która czeka, budzi od razu (`uslugi_obudz`).

| Kto | Na co czeka | Co go budzi | Najdłużej | Gdy się nie doczeka |
|---|---|---|---|---|
| `k1-initramfs` (`k1_czekaj_na_wezel`) | urządzenie z rdzeniem i jego dm-verity | co 0,1 s | 10 s | ekran awarii |
| nadzorca, przed usługami (`ratunek.c`) | nośnik, z którego K1 wystartował (wybór trybu ratunkowego) | co 0,2 s | 3 s, tylko UEFI | zwykły start |
| nadzorca, przed usługami (`tpm.c`) | odpowiedź TPM | odpowiedź | 5 s | start bez TPM |
| nadzorca, przed usługami (`ladowacz.c`) | zamontowanie `sterowniki.img` i skanowanie `modalias` (albo log `modules_disabled=1` bez obrazu) | odpowiedź `ladowacz` / uevent (50 ms ciszy między przebiegami) | do 6 przebiegów, po 20 s na paczkę (bez obrazu: 2 s na log) | start na sterownikach wbudowanych |
| skarbiec (`czekaj_na_dane`) | partycja K1-DANE | zdarzenie dysku, co 0,25 s | 3 s od startu jądra; 15 s, gdy pendrive jest, a jego dysku jeszcze nie ma | dane w pamięci; partycja znaleziona do 120 s uruchamia skarbiec od nowa |
| ekran (`start_ekran`) | etap po skarbcu | zmiana etapu | — (skarbiec ma swoją granicę) | — |
| ekran (`otworz_karte`) | karta graficzna z ekranem albo z obrazem startu | zdarzenie karty | 1,5 s, potem każda karta | po 5 s wpis w logu i próba co 4 s |
| wejscie, gui, logowanie | działający ekran | jego start | — | — |
| nowy program z oknem: pulpit, ekran hasła, aplikacja (`powitaj_nowych` w ekranie) | rozmiar obrazu: zapisane ustawienia i ich rozdzielczość | odpowiedź skarbca, zmiana trybu | 2 s | ekran wita go w rozmiarze, jaki jest |
| wejscie (`wejscia_czekamy`) | pierwsza klawiatura, mysz albo inne urządzenie | zdarzenie wejścia | 2 s | startuje bez urządzeń; pierwsze uruchamia ją od nowa |
| gui | etap „pulpit”: skarbiec powiedział, że magazyn jest otwarty | zmiana etapu | 20 s bez słowa od skarbca | pulpit mimo to |
| dzwiek (`dzwiek_karta.c`) | karta z wyjściem analogowym i jej kontrolki | zdarzenie dźwięku, co 0,5 s | 5 s od startu jądra, a gdy kontroler komputera milczy — do końca ratunku (ok. 35 s) | wyjście monitora albo „brak karty”; karta, która przyjdzie później, uruchamia usługę od nowa |
| dzwiek, pierwszy dźwięk | pierwszy sen kodeka | stan kodeka w sysfs, co 50 ms | 3 s | węzły mimo to (wpis w logu) |
| karta sieciowa albo dźwiękowa, która milczy (`karta_ratunek.c`) | jej interfejs albo węzły | zegar | sieć: 30 s od startu, potem 2 kroki po 20 s; dźwięk: 10 s i 2 kroki po 6 s | „nie odpowiada” (Ustawienia → Sieć), „brak karty dźwiękowej” |
| pytania o karty: filmy (`filmy.c`), szybka grafika (`posrednik.c`) | pulpit, żeby go nie spowalniać | zegar: 3 i 4 s po starcie pulpitu | odpowiedź karty | Ustawienia mówią, że karta tego nie robi |
| sesja uruchomiona zaraz po starcie (`strefy_na_karte`) | odpowiedź na pytanie o szybką grafikę (nadzorca zadaje je wtedy od razu) | odpowiedź | 10 s | rysuje procesorem |
| potwierdzenie wersji (`rozruch.c`) | 15 s pulpitu albo ekranu hasła od pierwszego obrazu | zegar | — | po dwóch startach bez obrazu menu GRUB-a |

## Konwencje
- **Język:** komunikaty w systemie, dokumentacja, PR-y — po polsku; identyfikatory i komentarze
  w kodzie oraz commity — po angielsku.
- **Kod C:** małe moduły, jawne limity długości, sprawdzanie każdego błędu, bez `strcpy/strcat/sprintf`
  (tylko `snprintf`/`strncat` z limitem). Flagi w `Makefile` — zmiana tylko przez ADR.
- **Prefiksy logów:** `K1-INITRAMFS:`, `K1:` (init), `K1-NADZORCA:`, `K1-LADOWACZ:`, `K1-KLATKA:`, a dalej `K1-<NAZWA>:` każdej usługi
  (`K1-SKARBIEC:`, `K1-EKRAN:`, `K1-GUI:`…) i aplikacji (tag z `K1_APLIKACJE`, np. `K1-PLIKI:`), `K1-TEST:`, `K1-PROBA:`;
  błędy krytyczne PID 1 `BŁĄD KRYTYCZNY:` (`k1_awaria` — wyłączenie), błędy usług `BŁĄD:` (`k1_koniec` — wyjście z kodem 1).
- **Kanały usług:** kanał od nadzorcy to zawsze fd 3. Komunikaty: stały rozmiar, wersja, typ, długość,
  pole zarezerwowane = 0, odbiorca sprawdza każde pole (SPEC §12).
- **Wymiary na ekranie** (ADR 0089): układ okien K1, powłoki i ekranu hasła w **pikselach interfejsu** — liczby jak przy
  100 %, siatka 4 px; przybornik i ekran przeliczają je na piksele ekranu w skali obowiązującej (75–150 %). W pikselach
  ekranu: protokół okien, powierzchnie, zdjęcia i miniatury, obraz strefy, opis ekranu dla testów.
- **Ścieżki w systemie** po polsku (`/rdzen`, `/dane_uzytkownika`, `/rdzen/system/…`).
- **Komponent = dokument** w `docs/komponenty/` (cel, granica zaufania, uprawnienia, wejścia/wyjścia,
  zależności, syscalle, błędy, powierzchnia ataku, testy) — SPEC §2.6.
- **Statusy:** ZAIMPLEMENTOWANE / PRZETESTOWANE (z dowodem) / PLANOWANE — SPEC §2.4.

## Wersjonowanie
SemVer od 0.1.0 w `VERSION`; tagi `k1-vX.Y.Z` zakłada CI po udanej budowie na `main`, gdy `VERSION` ma nową wersję
(testy przeszły wcześniej na PR-ze). Wydanie ma ISO, obraz USB,
ogłoszenie i paczkę — K1 na dysku pobiera z niego nową wersję sam (ADR 0046). Wersje PATCH z poprawionym jądrem i
pakietami przeglądarki wydaje robot (ADR 0047); MINOR i kroki planów — ludzie.

**Dwie gałęzie (ADR 0090):** to samo CI buduje też gałąź `beta` — wydanie Beta to wydanie wstępne GitHuba
(tytuł „Kons K1 <wersja> BETA”, nigdy „latest”), jego ogłoszenie i katalog Sklepu idą też do stałego wydania wstępnego
`k1-galaz-beta`. Numer jest jeden na obie gałęzie: następny wolny w MINOR (`scripts/nastepna-wersja.sh`); tag, który już
jest na innym commicie, to czerwone CI. Wpis Bety w `CHANGELOG.md` ma nagłówek `## [0.22.3] BETA — <data>` — ogłoszenie
Głównej go nie opisuje (to, co przeszło do Głównej, opisuje wpis zbiorczy przeniesienia).

| Zmiana | Co podbić |
|---|---|
| nowy temat z mapy drogi (ADR 0035: 0.9 Sieć, 0.10 Strefy…) | MINOR: 0.8.x → 0.9.0 |
| kolejny krok planu wersji, poprawka, aktualizacja jądra | PATCH: 0.8.1 → 0.8.2 (jądro i pakiety strefy w linii — robot) |
| tylko dokumentacja / CI / repo | bez zmiany |

## Ograniczenia środowiska pracy
- Kontener deweloperski bez `/dev/kvm` → QEMU w emulacji TCG (start K1 ~1–2 s, pierwsza klatka ~2 s,
  budowa od zera ok. 5 min, z jądrem dłużej; wszystkie testy ok. 40 min, 4 rdzenie). QEMU: karta `-vga std` (sterownik `bochs`) albo przy ISO `virtio-vga` (simpledrm), PS/2.
- Sieć kontenera: tylko HTTPS przez proxy; dozwolone m.in. apt Ubuntu, deb.debian.org, GitHub,
  cdn/www/git.kernel.org.
- CI (GitHub Actions): PR z etykietą „testy” — budowa i pełne testy (z KVM), `main` i `beta` — sama budowa i wydanie (repo
  publiczne — minuty bez limitu, ADR 0040; przebieg trwa ok. 1 h — budowa ok. 15 min, testy ok. 40 min — więc zmiany łączymy w paczki).

## Najważniejsze mechanizmy
Szczegóły dróg, które przecinają wiele części systemu (skrót: `AGENTS.md` §2; pełne opisy: `docs/komponenty/` i ADR).

### Obrazy stref i aplikacje ze Sklepu
**Strefa startuje z dwóch obrazów tylko do odczytu**, które `gosc` składa overlayfs-em (`docs/komponenty/strefa.md`,
„Obrazy strefy”):

| Obraz | Skąd | Kto sprawdza |
|---|---|---|
| **obraz bazowy** — Debian bez aplikacji, Mesa, nasze programy (`strefy/baza.txt`) | miejsce A/B, za `k1.efi` i `sterowniki.img` | dm-verity nadzorcy, skrót w rdzeniu |
| **warstwa przeglądarki** (`strefy/przegladarka.txt`) | miejsce A/B | jak wyżej |
| **warstwa aplikacji ze Sklepu** (`strefy/<obraz>.txt`) | wydanie `k1-sklep` → skarbiec | VMM strefy: drzewo skrótów blok po bloku; skrót z podpisanego katalogu |

**Aplikacja ze Sklepu** to wiersz `K1_STREFY` z `zrodlo` = `SKLEP`: zgody, pamięć i wygląd są w kodzie K1, z sieci przychodzi
tylko obraz. Ma własną wersję, niezależną od wersji K1 (`strefy/sklep.txt`), a nowe daje robot aplikacji. Katalog, instalacja,
aktualizacje w tle i powrót do starego obrazu: `docs/komponenty/sklep.md`; przepis na nową aplikację: `AGENTS.md` §6.

**Sieć strefy** idzie tylko przez VMM (Raptor Bridge, `docs/komponenty/raptor-bridge.md`); rozmowy przez UDP — tylko ze zgodą
`ROZMOWY` w wierszu. **Karta graficzna** — przez pośrednika strefy (`docs/komponenty/szybka-grafika.md`).

**Pamięć komputera (ADR 0044, 0137, 0139):** nadzorca co sekundę dzieli ją między sesje według planu — najpierw to, czego każda potrzebuje,
potem więcej temu, co widać — i przez balon zostawia każdej jej przydział. Przydziały razem nigdy nie są większe niż to, co komputer ma
(`docs/komponenty/pamiec.md`).

**W testach** QEMU startuje `bzImage` + `initramfs.cpio` z rdzeniem na `/dev/vda` (`test-m1` i część scenariuszy), a obrazy
stref dostaje jako dyski virtio od 0x1b (`uruchom-qemu.sh --obraz-strefy PLIK[,PLIK…]`). Z ISO obrazy
stref i sterowników bierze K1 z partycji K1-EFI złożonej z części na płycie (ADR 0136).

### Aktualizacje, tryb ratunkowy, TPM, łańcuch wydań, obraz wydania, mapa dysku
**Aktualizacje (ADR 0021, 0022, 0046):** wydanie ma manifest z podpisem EdDSA (`narzedzia/podpisz.c`, sekret CI
`K1_KLUCZ_PODPISU`, dostępny tylko przebiegom z `main` i `beta` — ADR 0125; PR ma klucz na jeden przebieg; bez sekretu = wersja deweloperska, `K1_KLUCZ_JEST 0`). K1-EFI (format 2, `k1_uklad.h`):
FAT32 1600 MiB, blok układu, grubenv (`k1_slot/k1_nowy/k1_start/k1_proba`), `/k1/a.img` i `/k1/b.img`
(768 MiB — rozmiar w bloku układu: `k1.efi` + `sterowniki.img` + obrazy stref + manifest
z identyfikatorem wydania w ostatnim MiB; partycja na dysku 3 GiB z poczekalnią; inny rozmiar dysku i wydania →
`K1_INST_BLAD_UKLAD`, instalacja od nowa). Aktualizacja idzie do wolnego miejsca, nowa wersja
startuje raz na próbę, `rozruch.c` w nadzorcy zatwierdza ją po 15 s albo zgłasza wycofanie. Instalator
odmawia niepodpisanych i starszych wersji. Klucz Secure Boot K1 dopisuje człowiek w MokManagerze: przy
pierwszym starcie prowadzi go karta klucza (ADR 0108, `instalator.md`), a z działającego K1 — Instalator (`efi.c`: `MokNew`/`MokAuth`). Pliki startowe (shim, GRUB, `grub.cfg`…) sprawdza **manifest plików startowych** (format 3, obok
manifestu miejsca A: skrót drzewa plików `k1_fat32`, bez grubenv i miejsc); aktualizacja je wymienia, gdy się różnią —
nowe obok starych, przełączenie jednym zapisem sektora startowego FAT (`src/instalator/start.c`, ADR 0038).
**Uśpienie (ADR 0109):** nadzorca (`sen.c`) prosi ekran o ciemność, zapisuje „mem” do `/sys/power/state` i czeka; jądro wybiera S3 albo
S0ix. Budzik zegara sprzętowego pilnuje baterii, a z hasłem po pobudce sesja jest zablokowana (`nadzorca.md`, `ekran.md`).
Na czas snu skarbiec wymazuje klucz do danych i odzyskuje go z hasła (ADR 0121, `skarbiec.md`).
**Tryb ratunkowy (ADR 0058):** `grub.cfg` czeka 1 s na Esc (`sleep --interruptible`), menu na konsoli
firmware (ASCII — gcdx64 nie ma czcionki dla gfxterm); GRUB liczy starty (`k1_licznik`), dwa bez obrazu → menu z trybem
ratunkowym domyślnym; tryb ratunkowy = ten sam `k1.efi`, flaga `k1_tryb=r` w grubenv.
**TPM i SBAT (ADR 0057):** `k1.efi` ma sekcję `.sbat` (`k1,<K1_GENERACJA>`); odwołanie starszych wersji robi
TPM 2.0 (shim nie zna „k1”); TPM 1.2 (X230) — bez PNP niewidoczny, K1 z niego nie korzysta. Generację podnosi człowiek, tylko
przy dziurze, która nie może wrócić. **Łańcuch wydań (ADR 0056):** przez sieć K1 czyta `k1-ogloszenie2.bin` (format 2 z czasem podpisu, ważne 7 dni;
`k1-ogloszenie.bin` format 1 zostaje bajt w bajt dla starszych K1 — zgodność pilnuje zamrożony czytnik w
`testy/host/zgodnosc/`, nigdy nie zmieniaj formatu 1); workflow „Daily announcement” (`ogloszenie.yml`) podpisuje go co dzień
od nowa; strefa pobierania dokleja **stopkę** z czasem `Date` serwera HTTPS (`k1_stopka.h`) — według niego liczone są
terminy; pobrana wersja czeka **20 minut** (zwłoka wydania, D1 właściciela) i dopiero ogłoszenie tego samego wydania po
zwłoce ją potwierdza (znak poczekalni format 2), starsze — wycofuje; „Zainstaluj teraz” w Ustawieniach → Aktualizacje
pomija resztę zwłoki na wybór użytkownika (`K1_AKT_P_ZAINSTALUJ_TERAZ` → `K1_INST_SIEC_TERAZ`, ADR 0074). Akcje GitHuba przypięte skrótem commita (Dependabot).

**Obraz wydania (ADR 0059):** `k1.efi` z `jadro/cmdline-wydanie` (`console=ttynull panic=60`) — nic na port
szeregowy; `scripts/zbuduj-k1efi.sh` składa też **kopię testową wydania** `k1-test.efi` (ta sama linia + `console=ttyS0
panic=-1`) i z niej obrazy `k1-<wersja>-test.iso`, `-test-usb.img` (`zbuduj-iso.sh --test`, `zbuduj-usb.sh --test`) —
testy QEMU z ISO/USB (`test-m4`, `-m5`, `-m5f`, `-m6`, `test-ratunek`) biorą je, wydanie i artefakt PR-a nie. Obraz
wydania sprawdza `test-wydanie.sh` (zrzuty, port pusty). Moduły testowe (`mac80211_hwsim`, `hci_vhci`) trafiają tylko do `sterowniki-test.img` (`k1-zamkniete.config` je wyłącza w wydaniu).
„Zapisz raport na pendrive”: tryb ratunkowy i Ustawienia → Informacje (`src/nadzorca/raport.c`, `INST_START` a =
`K1_INST_RAPORT`; dział „Sprzęt” — `raport_sprzet.c`: DMI, CPUID, PCI, USB, ACPI, I2C, wejście, dźwięk, moduły jądra, mapa dysków;
raport najpierw prosi o mapę dysków). **Mapa dysku i wpis startowy (ADR 0072, korekta ADR 0018):** obce tablice partycji czyta
program zapisujący w trybie `K1_INST_MAPA` (dyski `O_RDONLY`, memfd `k1_mapa.h`, czytnik `src/instalator/gpt_czytaj.c`,
rodzaje — tabela `K1_RODZAJE_CZESCI`), nadzorca `inst_mapa.c` sprawdza (`k1_mapa_sprawdz`) i wysyła oknu `INST_MAPA`/`INST_CZESC`
— nazwy z dysku nigdy poza klatką; okno: pasek + legenda (`mapa_dysku.c`), „Usuń wszystko i zainstaluj” nie domyślny. Po
instalacji nadzorca `efi_wpis.c` (w `inst_koniec`, po `BLKRRPART`) pisze `Boot####` „Kons K1” → HD(GUID K1-EFI)/shim w
`EFI/BOOT`, pierwszy w `BootOrder` (bajty: czyste `k1_efi_wpis.c`, `test_efi_wpis` z `efibootmgr`); przy potwierdzanym starcie
z dysku zgubiony wpis wraca na koniec kolejności. Test: `scripts/test-obok.sh` (OVMF z trwałymi zmiennymi,
`uruchom-qemu.sh --kolejnosc-uefi` — bez bootindex, `virt-fw-vars --print -v` na hoście).
