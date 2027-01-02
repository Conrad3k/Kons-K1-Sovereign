# Kons K1 — instrukcja

Jak uruchomić K1 w maszynie wirtualnej i na laptopie, zainstalować go, aktualizować, włączyć Secure Boot z kluczem K1,
zbudować i przetestować. Opis projektu i polityka bezpieczeństwa: [`README.pl.md`](../README.pl.md)
(po angielsku: [`README.md`](../README.md)), [`SECURITY`](../SECURITY). Plan i testy na sprzęcie: [`DO_ZROBIENIA.txt`](DO_ZROBIENIA.txt).

## Co już jest (0.33.8)
- **Gdzie działa:** maszyna wirtualna, pendrive i dysk laptopa. Sprawdzone laptopy: ThinkPad X230, Lenovo IdeaPad 110, ASUS ROG
  Zephyrus G14 (2022). Instalator bierze cały dysk albo miejsce **obok Windowsa**; Windows zostaje.
- **Język i wygląd:** polski albo angielski, strefa czasowa (34 strefy w Ustawienia → Data i czas, także dla przeglądarki i aplikacji ze Sklepu), motyw jasny albo ciemny, tapeta wbudowana albo z własnego zdjęcia, skala 75–150 %
  (K1 dobiera ją do ekranu sam). Pismo chińskie, japońskie i koreańskie oraz emoji w oknach K1 i na stronach. Pulpit z ikonami, paskiem na dole, menu Start i paskiem na górze: sieć, bateria, jasność, dźwięk, zegar.
- **Aplikacje K1:** Pliki, Notatki, Podgląd zdjęć (PNG, JPEG, GIF, BMP, WebP), Muzyka (MP3, FLAC, WAV, Ogg Vorbis, także Hi-Res),
  Zegar z drugim miastem świata, Kalkulator, Zasoby, Ustawienia, Sklep, Instalator.
- **Pliki:** foldery jak w Windows, Kosz, przeciąganie (także na okna Notatek, Podglądu i Muzyki), „Otwórz za pomocą”. Wszystko leży
  zaszyfrowane na partycji K1-DANE.
- **Pendrive'y i karty SD:** do czterech naraz, pod swoimi nazwami. K1 czyta FAT, exFAT i NTFS, otwiera pliki wprost i zapisuje na FAT i exFAT.
- **Przeglądarka:** Firefox w osobnej mikro-maszynie, sesje Ogólna, Bank i Prywatna. Strony i filmy może rysować karta graficzna
  (Intel od Gen9 do Meteor / Arrow Lake, Radeony zintegrowane i laptopowe). Pobrane pliki trafiają od razu do Plików.
- **Sklep:** LibreOffice, Discord i Spotify, każde w swojej mikro-maszynie, z dostępem pokazanym przed instalacją i z własnymi aktualizacjami.
- **Dźwięk:** głośność każdej sesji osobno, korektor, Kons Spatial Audio, słuchawki przejmują dźwięk same; mikrofon słyszy tylko to,
  czemu użytkownik pozwoli, a K1 pokazuje wtedy znak na pasku.
- **Bluetooth:** klawiatury, myszy, słuchawki i głośniki; znak na górnym pasku, parowanie w Ustawienia → Bluetooth.
- **Powiadomienia:** nowa wersja K1, strony z Przeglądarki i Discord w prawym górnym rogu; lista pod dzwonkiem, „Nie przeszkadzać”, wybór źródeł w
  Ustawienia → Powiadomienia.
- **Sieć:** kabel, Wi-Fi (Intel, Qualcomm do Wi-Fi 7, MediaTek, Realtek, Broadcom, Marvell, Ralink; także karty na USB) i internet z telefonu z Androidem po kablu USB.
- **Laptop:** gładzik z powiększaniem dwoma palcami i gestami trzema palcami, plany zasilania, jasność, **uśpienie** (menu Start, pokrywa, przycisk zasilania), które pilnuje baterii; sterowniki kart i ich pliki ładują się z podpisanego obrazu `sterowniki.img` dopiero pod wykryty sprzęt.
- **Bezpieczeństwo:** Secure Boot z kluczem K1, podpisane moduły jądra ładowane wyłącznie przez izolowany proces `ladowacz`, hasło tylko na ekranie zabezpieczeń (Ctrl+Alt+Del) i przy włączaniu, zgoda na nową
  klawiaturę, kartę sieciową i kartę dźwiękową z USB, klucz do danych poza pamięcią na czas snu, podpisane aktualizacje z możliwością powrotu, tryb ratunkowy.

**Czego jeszcze nie ma:** Rozmów głosowych na stronach (Meet, Teams), kamery, dźwięku przez HDMI
i mikrofonu słuchawek Bluetooth, internetu z iPhone'a po kablu, modemów LTE, dźwięku najnowszych laptopów Intela (SoundWire),
szybkiej grafiki na kartach NVIDIA i Intel Arc, hibernacji, usypiania po bezczynności, zapisu na pendrive'y NTFS. Pełna lista: [`DO_ZROBIENIA.txt`](DO_ZROBIENIA.txt), punkt 3. Wygląd: [`WYGLAD.md`](WYGLAD.md).

## Uruchom w maszynie wirtualnej
1. Pobierz obraz: **Releases** → najnowsze `k1-vX.Y.Z` → plik `k1-X.Y.Z.iso`. Jest w nim cały system: z płyty K1 startuje, otwiera
   Przeglądarkę i instaluje się na dysku maszyny.
   (Albo Actions → „K1 build and tests” → ostatnie zielone uruchomienie → Artifacts → `k1-<wersja>-obraz`.)
2. **VirtualBox** (zalecany): Nowa maszyna → typ *Other Linux (64-bit)*. Dysk twardy jest potrzebny tylko do instalacji (co najmniej 8 GB).
   - Pamięć: co najmniej **2048 MB**, z Przeglądarką **4096 MB**; procesory: **2**.
   - Mysz i klawiatura działają od razu. Urządzenie wskazujące może być myszą PS/2 albo tabletem USB (System → Płyta główna);
     z tabletem kursora nie trzeba „łapać”.
   - **Włącz EFI** (System → Płyta główna), jeśli chcesz zainstalować K1 na dysku maszyny: zainstalowany K1 uruchamia się tylko przez
     UEFI. Z samej płyty K1 działa też bez niego, a Instalator powie, gdy go brakuje.
   - Ekran: kontroler **VMSVGA**, pamięć wideo **64 MB lub więcej** (większe rozdzielczości
     potrzebują więcej pamięci karty). Rozdzielczość wybiera się w K1:
     **Ustawienia → Ekran** (tam też wielkość interfejsu — „Skala”; w maszynie wirtualnej K1 dobiera zwykle 100 %). Gdyby przy VMSVGA obraz w ogóle się nie pojawił, zmień kontroler na
     **VBoxSVGA** — wtedy K1 użyje obrazu z firmware (z EFI tylko 1024×768; większy:
     `"C:\Program Files\Oracle\VirtualBox\VBoxManage.exe" setextradata "NAZWA MASZYNY" VBoxInternal2/EfiGraphicsResolution 1920x1080`).
   - Pamięć masowa: napęd optyczny → wybierz pobrany plik ISO. Sieć i dźwięk działają
     na domyślnych kartach VirtualBoksa (także przy typie *Other/Unknown*); można je wyłączyć.
   - **Instalacja na dysk maszyny:** na ekranie powitalnym *Zainstaluj K1* albo znak K1 → **Instalator**. Po instalacji wyjmij
     płytę z napędu i uruchom maszynę jeszcze raz. Z samej płyty też można pracować, ale dane znikają po wyłączeniu.
   - **Przeglądarka w maszynie wirtualnej** wymaga włączonej wirtualizacji w samej maszynie: System → Procesor →
     „Enable Nested VT-x/AMD-V” (gdy pole jest szare: `VBoxManage modifyvm "NAZWA MASZYNY" --nested-hw-virt on`).
     Przeglądarki w samym VirtualBoksie jeszcze nie sprawdziliśmy; najpewniej działa na prawdziwym komputerze.
3. Uruchom. Po kilku sekundach pojawi się ekran powitalny (najpierw wybór języka), a po nim pulpit. Z myszą PS/2 kliknij w okno maszyny, żeby ją „złapać”
   (prawy Ctrl ją uwalnia). Polskie znaki: prawy Alt + litera (np. prawy Alt + a = ą).
4. Wyłączenie: znak K1 na dolnym pasku → **Wyłącz**.

Działa też w VMware (UEFI lub BIOS; do instalacji na dysku UEFI) i QEMU/virt-manager (karta `std` lub `virtio`; nie `vmware` —
sterownik VMware nie działa z tą kartą QEMU); Hyper-V (generacja 1 tylko z płyty, generacja 2 także z dysku) ma swoje sterowniki od 0.33.6, ale nikt go jeszcze nie sprawdził.

## Uruchom na laptopie; z pendrive'a, z zapisem danych
Na pendrive jest osobny obraz: **`k1-X.Y.Z-usb.img.xz`** (Releases). Ma miejsce na dane użytkownika
(ustawienia, notatki) — **zaszyfrowane, na tym samym pendrivie**. Bez decyzji użytkownika K1 **niczego nie
zapisuje na dysku laptopa** — zmienia go tylko Instalator (punkt 7). Pendrive zostanie w całości nadpisany.
1. Nagraj `k1-X.Y.Z-usb.img.xz` na pendrive (≥ 2 GB): w Windowsie **Rufus** → wybierz plik
   (Rufus sam rozpakuje .xz; jeśli zapyta — tryb obrazu DD) → Start. Albo balenaEtcher.
   (Obraz `.iso` też zadziała z pendrive'a — także instalacja — ale bez zapisu danych: po wyłączeniu wszystko znika,
   a Ustawienia → Hasło piszą „Nie znaleziono miejsca na dane”. Sprawdzisz w Ustawieniach → Informacje:
   „Dane: zaszyfrowane na pendrivie K1 (partycja K1-DANE)”.)
   Pendrive od pierwszego startu ma na dane całą swoją pojemność (ile zajęte, ile zostało: Ustawienia → Miejsce).
2. Włącz laptop, wciskaj **F12** (inne laptopy: Esc, F8, F9 albo F11) i wybierz pendrive (USB HDD). Laptop startuje przez UEFI
   (ThinkPad: Startup → **UEFI/Legacy Boot**: *Both* albo *UEFI Only*).
   **Secure Boot może zostać włączony.** Gdy komputer nie zna jeszcze klucza K1, zamiast systemu pokaże się karta **„Jeszcze jeden
   krok: klucz K1”** — sekcja „Secure Boot z kluczem K1” niżej prowadzi przez nią krok po kroku. Wersje deweloperskie (bez podpisu
   wydania) wymagają wyłączonego Secure Boot.
3. Po kilku sekundach pojawia się **ekran powitalny**: wybierz język (polski albo angielski), motyw (jasny albo ciemny) i to, co dalej —
   *Zainstaluj K1* (Instalator otwiera się od razu w tym samym miejscu; punkt 7) albo *Używaj z pendrive'a*. Po drodze karta
   **„Twój komputer”** mówi, co K1 tu widzi — procesor, karty graficzne, pamięć, dyski, Secure Boot i TPM — i czy będzie szybka
   grafika. Potem jest pulpit. Przy
   następnym starcie tego samego pendrive'a K1 już nie pyta; zainstalować go można w każdej chwili Instalatorem z menu Start.
   Klawiatura, TrackPoint, gładzik (ruch, kliknięcia, przewijanie i powiększanie
   dwoma palcami; trzy palce w górę pokazują okna, w dół pulpit, w bok następne okno) i mysz USB z kółkiem powinny działać. Na górnym pasku przy głośniku — bateria
   (procent; błyskawica, gdy podłączysz zasilacz — zmiana widoczna do 15 s; kliknięcie baterii — okienko z czasem
   i poborem mocy). Obok baterii — **słońce**: kliknięcie otwiera okienko „Jasność” z suwakiem; jasność zmienisz też
   w Ustawieniach → Ekran i klawiszami jasności (Fn) — na środku ekranu pokazuje się wtedy na chwilę pigułka ze słońcem.
   K1 nie zejdzie niżej niż 5 %, żeby ekran nigdy nie zgasł; po ponownym uruchomieniu jasność jest taka, jaką zostawił
   komputer. Na monitorze bez podświetlenia sterowanego przez komputer (i w maszynie wirtualnej) słońca nie ma. **Wielkość interfejsu** K1 dobiera sam do ekranu (skala automatyczna: X230 i IdeaPad — 100 %,
   Zephyrus G14 — 150 %, bo ma dużo pikseli na małym ekranie). Inną wybierzesz w **Ustawieniach → Ekran → Skala**
   (75, 100, 125 albo 150 %; skala za duża dla ekranu jest wyszarzona) — pulpit i okna K1 zmieniają się od razu, sesja
   przeglądarki po ponownym otwarciu. **Odświeżanie** ekranu jest od początku największe, jakie podaje ekran (Zephyrus G14 —
   120 Hz, X230 i IdeaPad — 60 Hz); mniejsze, które oszczędza baterię, wybierzesz w tym samym miejscu, obok rozdzielczości.
4. Wyłączenie: znak K1 → **Wyłącz** (laptop sam się wyłączy), potem wyjmij pendrive.
   **Uśpienie:** znak K1 → **Uśpij**, zamknięcie pokrywy albo krótkie naciśnięcie przycisku zasilania. Budzi klawisz, przycisk zasilania
   albo otwarcie pokrywy; okna i sesje zostają takie, jakie były, a z hasłem K1 pyta o nie po pobudce. K1 pilnuje baterii: we śnie
   zagląda do niej co jakiś czas, a przy 5 % wyłącza komputer czysto. Ile trwał ostatni sen i ile ubyło baterii — Ustawienia → Bateria.
   Gdy po pobudce nic nie widać, naciśnij przycisk zasilania raz: K1 włączy ekran od nowa (drugie naciśnięcie usypia).
   Pendrive'a, z którego K1 działa, nie wyjmuj we śnie. Przytrzymany przycisk zasilania wyłącza komputer jak dotąd.
5. Zapis: zmień tapetę albo motyw (Ustawienia), napisz coś w Notatkach, wyłącz i uruchom ponownie —
   wszystko powinno wrócić. Bez hasła dane są zaszyfrowane, ale ktoś z pendrive'em użytkownika może je
   odczytać.
6. Hasło (tylko na ekranie zabezpieczeń K1): **Ctrl+Alt+Del** → *Hasło* → wpisz hasło dwa razy → Zapisz
   (przy pierwszym starcie K1 sam proponuje „Ustaw hasło”). Przy następnym włączeniu pokazuje się ekran hasła. **Zapomniane
   hasło = nowe konto** (dane zaszyfrowane starym hasłem przepadają — trzeba nagrać pendrive od nowa). Okno, które w
   środku pracy prosi o hasło K1, to podróbka — K1 pyta o nie tylko po Ctrl+Alt+Del i przy włączaniu.
   **Gdy K1 nie wstaje**: przy starcie wciśnij **Esc** w pierwszej sekundzie (albo K1 sam pokaże menu po
   dwóch nieudanych startach) → *Tryb ratunkowy*: *Uruchom poprzednią wersję* (zaraz po instalacji: *Uruchom zapasową kopię*) albo *Zapisz raport na pendrive* (pendrive
   z FAT32 — raport dołącz do zgłoszenia na GitHubie). Gdy po starcie przez 90 s nic się nie pokaże (zostaje logo albo
   czarny ekran), K1 sam zapisze raport na podłączony zwykły pendrive z FAT32.
7. **Instalacja na dysk laptopa** (cały dysk): znak K1 → **Instalator** (albo od razu *Zainstaluj K1* na ekranie
   powitalnym) → wybierz dysk; pod każdym jest napisane, co K1 może na nim zrobić → *Zainstaluj* (na dysku
   z Windowsem: *Cały dysk* → *Dalej*) → wpisz **USUŃ** (po angielsku: **DELETE**) → *Usuń wszystko i zainstaluj*. **Wszystko na tym dysku zostanie usunięte** (Windows,
   pliki). Po „Gotowe”: *Wyłącz komputer*, wyjmij pendrive, włącz laptop — K1 startuje z dysku (jeśli nie:
   F12 → dysk), a zaszyfrowane dane użytkownika mają cały dysk. Język i motyw zostają takie jak
   na pendrivie; innych danych z pendrive'a K1 nie przenosi (nowe konto). **Ustaw hasło** (punkt 6) — bez niego złodziej laptopa może odczytać dane. Dysk: co najmniej 4 GB (K1 zajmuje
   3 GB na system i jego aktualizacje, reszta to dane).
   **Gdy instalacja się nie uda**, okno mówi, co się stało, gdzie (dysk, pendrive albo płyta) i co teraz zrobić; druga próba zaczyna
   tam, gdzie skończyła się pierwsza. „Zapisz raport na pendrive” zbiera wszystko, co potrzebne do zgłoszenia. K1 najpierw próbuje dysku,
   a dopiero potem coś na nim usuwa. Na dysku są dwie kopie systemu: gdy jedna się zepsuje, tryb ratunkowy uruchomi drugą.
   **Instalacja obok Windowsa** (Windows zostaje; K1 bierze tylko wolne miejsce, najmniej 16 GB):
   1. W Windowsie **zapisz klucz odzyskiwania BitLockera**, jeśli dysk jest zaszyfrowany: wyszukaj „Zarządzaj funkcją
      BitLocker” → „Utwórz kopię zapasową klucza odzyskiwania” (albo konto Microsoft → urządzenia). Windows może raz o niego
      poprosić po zmianach w ustawieniach komputera.
   2. **Zrób miejsce:** prawy przycisk na Start → *Zarządzanie dyskami* → prawy przycisk na dysku C: → *Zmniejsz wolumin*
      → wpisz, ile MB oddać (np. 40000 to ok. 40 GB) → *Zmniejsz*. Powstanie „Nieprzydzielone” miejsce — tego nie formatuj.
      K1 nigdy sam nie zmniejsza Windowsa.
   3. *Szybkie uruchamianie* Windowsa K1 nie przeszkadza (K1 nie czyta dysku Windowsa) — nie trzeba go wyłączać.
   4. Uruchom K1 z pendrive'a → **Instalator** → wybierz dysk → *Zainstaluj* → **„Obok innych systemów”** → *Dalej* →
      ustaw przełącznik **„Uruchamiaj K1 domyślnie”** (wyłączony: komputer startuje Windows jak dotąd, K1 wybiera się z menu
      startowego) → *Zainstaluj*.
   5. **Menu startowe:** przy włączaniu wciskaj **F12** (ThinkPad; inne: Esc, F8, F9 albo F11) → *Kons K1* albo *Windows
      Boot Manager*.
   Na dysku z K1 obok Windowsa Instalator proponuje też **„Od nowa w miejscu K1”** (Windows zostaje, dane K1 znikają) i
   **„Usuń K1 z tego dysku”** (po wpisaniu USUŃ; miejsce wraca jako „Nieprzydzielone” — w Windowsie *Rozszerz wolumin*
   je odzyska, a „Kons K1” znika z menu startowego). Jeden K1 na dysk.
   **Aktualizacja przez sieć:** K1 na dysku sam sprawdza (po połączeniu z internetem i co 6 godzin), pobiera
   nową wersję i mówi o niej powiadomieniem „Jest nowa wersja K1” w prawym górnym rogu — instaluje dopiero po *Zainstaluj*; pobrana wersja
   czeka 20 minut, zanim K1 ją zaproponuje (gdyby ktoś przejął konto K1 na GitHubie, jest czas, żeby ją zatrzymać).
   Wszystko w **Ustawieniach → Aktualizacje**: *Sprawdź teraz*, *Sprawdzaj sam*, *Wróć do poprzedniej wersji*. K1 uruchomiony z pendrive'a powie tylko,
   że jest nowsza wersja — nagraj nowy pendrive.
   Nowe wersje wydaje opiekun projektu (nowe funkcje) albo robot na GitHubie (poprawki bezpieczeństwa jądra i przeglądarki, z opisem
   „Ta aktualizacja zawiera istotne poprawki dotyczące bezpieczeństwa i jakości.”) — każda przechodzi pełne testy
   i jest podpisana kluczem K1; K1 przyjmie tylko taką.
   **Gałąź aktualizacji (Główna i Beta):** w **Ustawieniach → Aktualizacje** można wybrać gałąź **Główna** (domyślna,
   zalecana — stabilne wydania i poprawki robota) albo **Beta** (nowe funkcje wcześniej, wersje z dopiskiem „BETA”, mogą
   mieć błędy). Przejście z Bety z powrotem na Główną nie cofa wersji: K1 zostaje przy obecnej wersji Beta z wyjaśnieniem,
   aż Główna wyda nowszą (szybciej można użyć *Wróć do poprzedniej wersji*, jeśli poprzednia była z Głównej). Gdyby zmiany
   na gałęzi Beta zostały odrzucone, opiekun projektu wydaje **wydanie powrotu** (kod Głównej z kolejnym numerem) — laptopy
   na Becie wracają wtedy do kodu Głównej zwykłą aktualizacją, bez utraty danych. Procedury przeniesienia do Głównej,
   wyrzucenia Bety, cofnięcia pojedynczej Bety i pilnej poprawki: [`aktualizacja.md`](komponenty/aktualizacja.md#procedury-gałęzi-beta-adr-0090),
   [`robot.md`](komponenty/robot.md#procedury-gałęzi-beta-i-rola-robota-0220-krok-8-adr-0090).
   **Aktualizacja z pendrive'a** (K1 na dysku bez internetu): nagraj nowszy `k1-…-usb.img.xz` na pendrive, **uruchom K1
   z dysku** (bez F12), podłącz pendrive, **Ustawienia → Aktualizacje** → *Zaktualizuj K1 na dysku do …*. Wymienia tylko
   system — dane użytkownika zostają.
   K1 sprawdza odcisk i podpis systemu i nie pozwoli wrócić do starszej wersji (dlatego lepiej startować z dysku: wtedy
   sprawdza system użytkownika, a nie kod z pendrive'a).
   Nowa wersja trafia **obok** obecnej (A/B): po restarcie startuje na próbę, a gdyby nie wystartowała — wraca
   poprzednia, a K1 napisze o tym w okienku na pulpicie i w Ustawieniach → Aktualizacje. Aktualizacja wymienia też pliki
   startowe (shim, GRUB) — bezpiecznie, nawet gdy w trakcie zabraknie prądu.
8. **Przeglądarka**: menu Start → **Przeglądarka** — prawdziwy Firefox w osobnej maszynie (strefie).
   **Najpierw raz włącz wirtualizację w BIOS-ie:** X230 — F1 → Security → Virtualization → „Intel Virtualization
   Technology” i „Intel VT-d Feature”: *Enabled*; IdeaPad 110 — F2 → Configuration → „Intel Virtual Technology”:
   *Enabled*; laptopy ASUS z procesorem AMD (np. Zephyrus) — F2, tryb zaawansowany (F7) → Advanced → „SVM Mode”
   (bywa w „CPU Configuration”): *Enabled*; F10 zapisuje. Bez tego K1 powie, że przeglądarka nie może ruszyć. Sesje
   (okienko „Którą sesję otworzyć?” po kliknięciu Przeglądarki): **Ogólna** i **Bank** pamiętają zalogowania, zakładki i historię (zaszyfrowane
   w danych K1), **Prywatna** zapomina wszystko po zamknięciu. Ustawienia → **Przeglądarka**: pamięta / zapomina, zmiana
   nazwy, „Wyczyść dane…”. **Pamięć:** K1 dzieli pamięć komputera co sekundę: najpierw każda sesja dostaje to, czego potrzebuje,
   potem więcej ma to, co widać na ekranie. 768 MB na komputerze z 4 GB (1 GB od 6 GB) zostaje dla K1. Na 4 GB zmieszczą się
   Przeglądarka i Discord albo dwie lekkie sesje. Gdy pamięci zaczyna brakować, K1 zabiera po trochu sesjom w tle, potem pokazuje okienko
   „Mało pamięci” z sesjami i „Zamknij”. **Zasoby → Pamięć** pokazują, kto ją zajmuje; jaśniejsza część paska to pliki, które
   sesja trzyma pod ręką, a K1 odbierze, gdy będą potrzebne (więcej: [`pamiec.md`](komponenty/pamiec.md)).

## Klucz podpisu (opiekun repozytorium, jednorazowo)
Wydania K1 podpisuje GitHub kluczem, który zna tylko właściciel repozytorium (i GitHub). **Klucz nie trafia nigdzie
indziej — ani do repozytorium, ani do rozmowy z asystentem.**
1. W Windowsie otwórz **PowerShell** i wklej (generuje 32 losowe bajty):
   `$b = New-Object byte[] 32; [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($b); [Convert]::ToBase64String($b)`
2. Skopiuj wynik (44 znaki, kończy się `=`). Zapisz go też w bezpiecznym miejscu (menedżer haseł) —
   bez niego nie da się wydać aktualizacji, którą przyjmie zainstalowany K1.
3. GitHub → repozytorium projektu → **Settings** → **Environments** → **New environment** → nazwa `release-signing` → **Configure environment**
   (gdy już jest na liście, wystarczy ją otworzyć).
4. **Deployment branches and tags** → **Selected branches and tags** → **Add deployment branch or tag rule** → `main`, potem tak samo `beta`.
   Od tej chwili klucz dostają tylko wydania, nigdy PR (ADR 0125).
5. Niżej **Environment secrets** → **Add environment secret**: Name `K1_KLUCZ_PODPISU`, Value: wklejony wynik → **Add secret**.
6. Jeśli klucz był dotąd sekretem całego repozytorium: gdy na Głównej jest K1 0.31.0 albo nowszy, usuń stary wpis (**Settings** → **Secrets and
   variables** → **Actions** → **Repository secrets** → `K1_KLUCZ_PODPISU` → kosz). Sprawdzenie: **Actions** → **Daily announcement** → **Run
   workflow** na `main` kończy się na zielono.
7. Następne wydanie będzie podpisane (opis wydania: „System: podpisane kluczem K1”). Zainstaluj je
   **od nowa** albo zaktualizuj — od tej chwili zainstalowany K1 przyjmie tylko wersje podpisane tym kluczem.
   Ten sam sekret daje też klucz do Secure Boot — nic więcej nie trzeba.

## Secure Boot z kluczem K1
Z włączonym Secure Boot laptop uruchomi tylko K1 podpisany kluczem K1 — podmieniony albo uszkodzony system nie wstanie. Komputery
znają fabrycznie tylko klucze Microsoftu, więc klucz K1 dopisuje się raz. Robi to człowiek przy klawiaturze; K1 nie może tego zrobić sam.

**Przy pierwszym starcie (pendrive, płyta albo dysk), Secure Boot włączony:**
1. Pokazuje się karta K1 **„Jeszcze jeden krok: klucz K1”** z tymi samymi krokami, co tutaj (klawisz **L** zmienia język). Naciśnij **Enter**.
2. Otwiera się niebieski **MokManager** (jest tylko po angielsku): w ciągu 10 sekund naciśnij dowolny klawisz. Potem strzałkami: **Enroll key from disk** → Enter → pozycja **K1-EFI**
   → Enter → **K1.cer** (pierwszy na liście) → Enter.
3. **Continue** → **Yes** → na końcu **Reboot**.
4. Komputer startuje jeszcze raz i K1 uruchamia się normalnie. Karta już nie wraca — także przy następnych wersjach.

Gdy nie zdążysz w 10 sekund, karta pokaże się znowu. Klawisz **B** otwiera ustawienia BIOS-u, **W** wyłącza komputer.

**Zamiast karty jest błąd firmware'u** („Secure Boot Violation”, „Invalid signature”): komputer nie ufa nawet programowi startowemu
Linuksa. Na części nowszych laptopów (ThinkPady, „Secured-core”) trzeba włączyć w BIOS-ie **Allow Microsoft 3rd Party UEFI CA**; na
starszych, gdzie tej opcji nie ma, wyłączyć Secure Boot, uruchomić K1 i dopisać klucz tak, jak niżej.

**Z działającego K1** (Secure Boot jeszcze wyłączony): menu Start → **Instalator** → na dole **Secure Boot…** → **Przygotuj klucz K1**
→ **Uruchom ponownie**. Na niebieskim ekranie w ciągu 10 sekund naciśnij klawisz → **Enroll MOK** → **Continue** → **Yes** → hasło
**kons** → **Reboot**. Potem włącz Secure Boot w BIOS-ie. Instalator → Secure Boot… pokaże „włączony, klucz K1: wpisany”.

**BitLocker:** jeśli obok jest Windows zaszyfrowany BitLockerem, zmiana ustawień Secure Boot może sprawić, że zapyta o *klucz
odzyskiwania* — miej go pod ręką (konto Microsoft → urządzenia) albo wstrzymaj w Windowsie ochronę BitLocker.

## Zgłaszanie błędów
Luki w zabezpieczeniach — prywatnie, zgodnie z [`SECURITY`](../SECURITY). Pozostałe uwagi: **Issues → New issue**
(szablony: *Feedback z testu*, *Błąd*, *Pomysł*). Do zgłoszenia warto dołączyć wersję K1, model laptopa, wersję BIOS-u
i raport z Ustawień → Informacje → „Zapisz raport na pendrive”. Co sprawdzić w nowej wersji: lista
w [`DO_ZROBIENIA.txt`](DO_ZROBIENIA.txt), punkt 4.

## Jak sprawdzić testy bez instalowania niczego
Każda zmiana w systemie przechodzi pełne testy na GitHubie, zanim trafi do `beta` albo `main`:

1. Zakładka **Pull requests** → zamknięty PR → zakładka **Checks** (albo **Actions** → „K1 build and tests” → przebieg
   z gałęzi PR-a).
2. Zielony ✔ = system się zbudował i przeszedł wszystkie testy (logi i zrzuty ekranu w artefakcie `k1-<wersja>-logi`).
   Po scaleniu CI już tylko buduje i tworzy wydanie.

## Budowanie i testy (dla programisty)
Ubuntu 24.04:
```bash
scripts/przygotuj-srodowisko.sh   # pakiety (raz)
scripts/zbuduj.sh                 # jądro + programy + obrazy + ISO → build/wynik/
scripts/testy.sh                  # wszystkie testy (QEMU, także negatywne)
scripts/uruchom-qemu.sh           # ręczne uruchomienie; log: build/qemu/serial.log
scripts/uruchom-qemu.sh --iso build/wynik/k1-$(cat VERSION).iso --uefi --vga virtio   # jak w VM
```
Szczegóły: [`docs/ARCHITEKTURA.md`](ARCHITEKTURA.md), [`docs/TESTY.md`](TESTY.md).

## Dokumentacja
- [`docs/DO_ZROBIENIA.txt`](DO_ZROBIENIA.txt) — plan: co teraz, co dalej, decyzje właściciela i co sprawdzić na laptopie
- [`docs/SPEC.md`](SPEC.md) — specyfikacja (nadrzędna), [`docs/adr/`](adr/README.md) — decyzje
- [`docs/ARCHITEKTURA.md`](ARCHITEKTURA.md) — jak to jest zbudowane, mapa repo
- [`docs/komponenty/`](komponenty/) — opis każdego elementu systemu
- [`docs/SLOWNIK.md`](SLOWNIK.md) — pojęcia K1 (jedno słowo = jedno znaczenie)
- [`WYGLAD.md`](WYGLAD.md) — ustalenia wyglądu, [`docs/TESTY.md`](TESTY.md) — testy
- [`docs/RYZYKA.md`](RYZYKA.md) — czego system jeszcze nie chroni
- [`docs/ZALEZNOSCI.md`](ZALEZNOSCI.md) — z czego korzystamy i dlaczego
- [`CHANGELOG.md`](../CHANGELOG.md) — co się zmieniło w każdej wersji (historia do 0.18.x — w poprzednim repozytorium
  projektu, [Conrad3k/Kons-OS](https://github.com/Conrad3k/Kons-OS))
