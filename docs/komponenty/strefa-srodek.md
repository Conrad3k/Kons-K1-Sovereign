# W środku strefy: `gosc`, kompozytor, przekaźnik, agent, sterownik filmów

Programy K1, które działają **wewnątrz** mikro-maszyny, obok obcej aplikacji. K1 im nie ufa bardziej niż jej samej: granicą
jest VMM ([`strefa.md`](strefa.md)). Leżą w obrazie strefy, nie w rdzeniu K1; budowane statycznie jak reszta (`src/strefa/`), poza
sterownikiem filmów, który jest biblioteką na glibc strefy.

| Program | Kod | Jako kto | Zadanie |
|---|---|---|---|
| `gosc` (`/init`) | `src/strefa/gosc/` | root, PID 1 maszyny | składa korzeń z warstw, przygotowuje sesję, uruchamia resztę, pilnuje jej i zamyka maszynę |
| `kompozytor` | `src/strefa/kompozytor/` | root | serwer Waylanda aplikacji: okna na wyświetlacz gościa, wejście, schowek, przeciąganie |
| `przekaznik` | `src/strefa/przekaznik/` | użytkownik 1000 | jedyna droga do sieci: SOCKS5 i HTTP CONNECT → vsock, datagramy rozmów ([`raptor-bridge.md`](raptor-bridge.md)) |
| `agent` | `src/strefa/agent/` | użytkownik 1000 | pliki i schowek między sesją a K1 |
| sterownik VA | `src/strefa/gosc/va/` | w procesie Firefoksa | filmy kartą na kartach Intela |

## Start sesji z oknem (`sesja.c`, `sesja_petla.c`)
1. `warstwa.c`: warstwa aplikacji na obrazie bazowym, overlayfs tylko do odczytu; u aplikacji z linkami między nimi warstwa przeglądarki.
2. tmpfs na `/tmp`, `/run`, `/dev/shm`; dom użytkownika 1000 na dysku sesji (`dysk.c`: `/dev/vdb`, ext4 z dziennikiem) albo,
   gdy sesja zapomina, w pamięci; `machine-id` (`id_maszyny.c`: sesja pamiętająca trzyma własny losowy w `/home/.k1-machine-id`,
   poza domem użytkownika, a sesja bez dysku dostaje nowy przy każdym starcie); pętla zwrotna; węzły karty graficznej i dźwiękowej dla użytkownika.
   Dysk, na którym jest mało wolnego — mniej niż 1 GiB, gdy program sam się w nim instaluje, inaczej mniej niż 256 MiB — rośnie
   o 1 GiB, najwyżej do 4 GiB (`dysk_rosnie.c`, ADR 0131): przed startem programu i w trakcie, sprawdzany co 30 s. Ten sam osobny
   proces oddaje K1 miejsce po usuniętych plikach (`FITRIM`): 90 s po starcie i co godzinę.
3. Pamięć (`pamiec.c`): zram wielkości pamięci gościa (najwyżej 4 GiB) jako wymiana, `swappiness` 150 i `page-cluster` 0 (powody: `pamiec.md`); wątek nacisku mówi przez port sterowania, ile ms na sekundę programy
   czekają na pamięć („nacisk N”, z `/proc/pressure/memory`; ADR 0137); główny proces programu chroniony, każdy inny proces
   użytkownika idzie pierwszy — przy braku pamięci kończy się karta przeglądarki, nie przeglądarka.
4. Przekaźnik, agent, kompozytor, potem program sesji jako użytkownik 1000.
5. Pętla: zbiera zakończone procesy, przekazuje wiersze kompozytora do VMM-a i VMM-a do kompozytora (sygnały), co 5 s wysyła
   liczniki. Koniec programu = koniec maszyny, z powodem („koniec …”, „kto …”). Wyjątek: aplikacja, która po swojej aktualizacji
   uruchomiła się sama od nowa (niżej, „Aplikacja aktualizuje się sama”).

**Zamykanie** („zamknij” od VMM-a): kompozytor wysyła każdemu oknu `xdg_toplevel.close`, a program kończy się sam i zapisuje
swoje dane. SIGTERM dopiero po czasie z tabeli (przeglądarka 15 s, aplikacje — kolumna `zamknij_ms`), koniec 5 s później,
potem `sync` dysku. Jak się skończył, mówi „zamykanie gotowe|sygnal|po czasie”.

## Język, motyw i strefa czasowa K1 w sesji (`jezyk.c`, `motyw.c`; ADR 0103)
VMM podaje przy starcie `k1.jezyk=pl|en`, `k1.motyw=jasny|ciemny` i `k1.czas=<klucz>`. Bez nich — polski, jasny i `warszawa`.
- **Język** obowiązuje całą sesję, następny — od następnego otwarcia. Firefox: `intl.locale.requested` w `user.js` (angielski jest
  w nim samym, polski z pakietu `firefox-esr-l10n-pl`). Aplikacje: `LANGUAGE` w środowisku, a silnik `CHROMIUM` także `--lang`.
- **Strefa czasowa** obowiązuje od startu sesji (`sesja_tz()`, tabela z `K1_MIASTA`, bez pakietu `tzdata` w obrazie bazowym).
  Silniki z własną bazą ICU (Firefox, `linki.c` i aplikacje `APL_CHROMIUM` — Discord, Spotify) dostają nazwę IANA (np.
  `TZ=America/Sao_Paulo`), bo ICU nie rozpoznaje samych reguł POSIX bez `tzdata`; aplikacje glibc (np. LibreOffice) dostają
  zapis POSIX `TZ` (np. `TZ=BRT3`, `TZ=CET-1CEST,M3.5.0,M10.5.0/3`).
- **Foldery sesji** to „Pobrane” i „Z K1” albo „Downloads” i „From K1” (`sesja_folder()` — jedno miejsce, z którego nazwy bierze
  też agent). Po zmianie języka `jezyk_przenies()` zmienia nazwę istniejącego folderu, więc pliki zostają; gdy pliki są w obu,
  oba zostają.
- **Motyw** zmienia się od razu, także w otwartym oknie: ekran mówi go VMM-owi (`USTAWIENIE`), VMM strefie („motyw ciemny”), a `gosc`
  zapisuje plik ustawień GTK (`~/.config/glib-2.0/settings/keyfile`), na który patrzy GLib (`GSETTINGS_BACKEND=keyfile`). Firefox
  rysuje się wtedy ciemno, z oknami wyboru pliku, i mówi to stronom (`prefers-color-scheme`). Motyw, który użytkownik sam wybrał
  w Firefoksie, zostaje. Schemat i ciemny motyw GTK (`strefy/przegladarka/k1-motyw.gschema.xml`, `adwaita-dark.css`) są tylko w warstwie
  przeglądarki, we własnym folderze (`GSETTINGS_SCHEMA_DIR`). Aplikacje ze Sklepu mają własny wybór motywu i tego schematu nie widzą.
- Dziennik strefy zostaje po polsku. Sprawdza to `test_jezyk_strefy` i scenariusz stanowiska `testy/stanowisko/motyw.py`.

## Przeglądarka (`przegladarka.c`)
Sesje Ogólna, Bank i Prywatna to osobne maszyny z tym samym obrazem.
- **Obraz**: pakiety Debiana z tabel `strefy/baza.txt` i `strefy/przegladarka.txt` (wersje i sumy; odświeża robot),
  rozpakowane bez skryptów pakietów i bez powłoki; do tego nasze programy, Mesa (`scripts/zbuduj-mese.sh`) i FFmpeg
  z filmami H.264 i dźwiękiem AAC (`scripts/zbuduj-ffmpeg.sh`) — tego Firefox na Linuksie sam nie ma, a transmisje na żywo mają dźwięk tylko w AAC.
- **Ustawienia Firefoksa**: stałe w `strefy/przegladarka/k1.js` i `policies.json` (przekaźnik jako jedyna droga, bez
  pytania o zamykanie kart, bez podglądu kart pod kursorem); zależne od sesji `gosc` pisze przy każdym
  starcie do `user.js`: język, folder pobranych, rysowanie kartą, filmy kartą, skala K1 (`layout.css.devPixelsPerPx`).
- **Skala** (ADR 0089): VMM podaje `k1.skala=N`; zmiana działa po ponownym otwarciu sesji. Discord rysuje się w 100 % —
  kompozytor nie ma `wp_fractional_scale_v1`.

## Zegar gościa (`czas.c`)
Gość bierze godzinę od K1 przy starcie i dalej liczy czas sam. Rozchodzi się z K1 w dwóch miejscach: gdy komputer śpi (zegar maszyny strefy
stoi) i gdy K1 poprawi swój zegar z internetu przy otwartej strefie (komputer z rozładowaną baterią BIOS-u startuje z datą sprzed lat). Po pobudce
(`STREFA_POBUDKA`) i po ustawieniu zegara (`STREFA_ZEGAR`) VMM wysyła agentowi wiersz „czas S MS” — chwilę według zegara K1 — a program startowy
sprawdza go (`czas_z_linii`) i ustawia zegar gościa. Gość, który dopiero startuje, czyta wiersz z opóźnieniem, więc VMM powtarza go przy pierwszym oknie.
Bez tego przeglądarka odrzucałaby certyfikat każdej strony.

## Aplikacja ze Sklepu (`aplikacja.c`, tabela w `aplikacja.h`)
VMM podaje `k1.aplikacja=<obraz>`, a wiersz `K1_APL_STREFY` mówi resztę (ADR 0097):

| Kolumna | Znaczenie |
|---|---|
| obraz | ten sam co w `K1_STREFY` |
| skąd | `WARSTWA` — program z pakietów Debiana, od razu w warstwie, dom z `noexec`; `PACZKA` — od producenta, pobierana w strefie |
| program | cała ścieżka w obrazie (`WARSTWA`) albo plik w folderze paczki (`PACZKA`) |
| silnik | `CHROMIUM` — argumenty Waylanda i karty, start z szybką grafiką jest próbą; `ZWYKLY` — bez argumentów |
| ustawienia | plik zapisywany raz w domu, jego treść oraz wiersze pilnowane przy każdym starcie (`aplikacja_ustawienia.c`, np. proxy Spotify) |
| czas na zamknięcie | ile program ma po zamknięciu okien, zanim dostanie SIGTERM |
| pasek | wysokość własnego paska aplikacji, który K1 ukrywa |

- **Program z warstwy**: nic się nie pobiera; nowe wersje przychodzą z obrazem od robota aplikacji.
- **Paczka producenta** (`aplikacja_zrodlo.c`, `aplikacja_paczka.c`; tabela `K1_APL_PACZKI`: źródło, adres, hosty, nazwa, folder, limity):
  curl przez przekaźnik pyta o najnowszą wersję. `PRZEKIEROWANIE` (Discord): każde przekierowanie musi prowadzić po https do hosta
  z wiersza. `SPIS_APT` (Spotify): spis `Packages` repozytorium producenta (`aplikacja_spis.c`) podaje wersję, plik, rozmiar i SHA-256.
  Nowa wersja jest pobierana (ekran startu pokazuje procent) do pliku bez nazwy na dysku sesji, a czytnik (`rozpakuj.c`, `gzip.c`,
  `rozpakuj_deb.c`) przechodzi ją dwa razy, po 64 KiB: najpierw sprawdza całą, potem zapisuje. Paczki nie ma w pamięci strefy.
- **Miejsce na dwie wersje:** nowa wersja leży obok starej, póki się nie zapisze. Dysk w tym celu rośnie (`dysk_rosnie.c`); gdy już nie może,
  stara znika przed zapisem nowej, ale dopiero po sprawdzeniu całej paczki.
  Bez odpowiedzi albo ze złą paczką — wersja z dysku; bez wersji na dysku — „potrzebuje internetu” i pytanie co 10 s.
- **Dźwięk** (`pulse.c`): aplikacja, której warstwa ma serwer PulseAudio, dostaje go na karcie strefy; gdy wyjście karty nie
  wystartuje — ciche zastępcze, bo program bez żadnego wyjścia się wywraca. Z tego samego powodu program czeka na serwer do 40 s.
- **Aplikacja aktualizuje się sama** (`od_nowa.c`, tylko `PACZKA`): Discord pobiera nową wersję, uruchamia ją jako osobny proces (własna
  sesja, bez argumentów) i kończy się kodem 0. Sesja wtedy trwa: `gosc` szuka nowego procesu głównego (rodzic 1, użytkownik sesji,
  plik wykonywalny w domu sesji, bez `--type=` innego niż `relauncher`), kończy go i uruchamia program jeszcze raz sam, z
  argumentami K1 (Wayland, język, karta), których tamten nie ma. Program, który robi tak cztery razy z rzędu w odstępach krótszych niż
  minuta, zostaje przy swoim ostatnim procesie. Kod inny niż 0, brak nowego procesu albo zamykanie sesji = koniec, jak zwykle.
- **Szybka grafika** (silnik `CHROMIUM`): gdy okno się nie pokaże, program startuje drugi raz bez niej („grafika bez”). Po pierwszym
  oknie sesji żaden start nie jest już próbą.
- **Rozmowy** (`rozmowy.c`, zgoda `ROZMOWY`): karta `k1udp` (TUN), której datagramy przekaźnik oddaje VMM-owi; TCP obok
  przekaźnika kończy się odmową.
- **Karta bez drogi na zewnątrz** (`karta.c`): aplikacja na silniku `CHROMIUM` bez zgody `ROZMOWY` dostaje kartę `k1siec` (TUN z adresem, bez
  trasy). Chromium, które widzi samą pętlę zwrotną, mówi stronom „brak internetu” (Spotify: `accounts:4`). Ruch idzie przez przekaźnik.
- **Linki** (`linki.c`, `linki_adres.c`, `src/strefa/link/`; ADR 0133): strefa, która dostała warstwę przeglądarki (`k1_strefa_z_przegladarka`), otwiera linki
  `https` swojej aplikacji w Firefoksie. Biblioteki aplikacji znajdują `otworz-link` jako program do linków, ten pisze adres do kolejki `/run/k1/link`,
  a `gosc` uruchamia Firefoksa jako użytkownika 1001, z profilem w pamięci i bez karty graficznej; kompozytor pomija jego obrazy w pomiarze rysowania sesji. Jego okno zasłania okno aplikacji.
  Gdy w adresie jest miejsce powrotu na `127.0.0.1` (logowanie), `gosc` patrzy w `/proc/net/tcp`, czy ktoś się tam połączył, i 4 s później
  zamyka przeglądarkę. Naraz działa jedna; nowy link zamyka poprzednią. Przy braku pamięci
  kończy się przed aplikacją. Do logu trafia tylko, że się otworzyła i zamknęła.
- **Szyna sesji** (`szyna.c`): aplikacja, której warstwa ma `dbus-daemon` (tylko Spotify), dostaje szynę D-Bus. Zna ją tylko ta sesja, a szyna nie
  uruchamia żadnych programów na życzenie. Spotify pyta ją o swoją nazwę, zanim otworzy okno; bez szyny czekałby bez końca.
- **Spotify**: paczka to cały program (`usr/share/spotify` z pakietu `.deb`); sam się nie aktualizuje. Własnego paska nie ma.
- **Discord**: warstwa ma tylko biblioteki (`strefy/discord.txt`). Paczka to program uruchamiający i instalator, który sam
  pobiera aplikację (ok. 100 MB) z `updates.discord.com` do domu sesji. Pasek 32 px jest ukryty.
- **Aplikacja próbna** (tylko testy): `testy/strefa/okno_probne.c` w warstwie — małe okno na Waylandzie, które reaguje na
  kliknięcie i zamyka się na prośbę kompozytora.

Dodanie aplikacji krok po kroku: `AGENTS.md`, rozdział 6. Co się dzieje po stronie K1: [`sklep.md`](sklep.md).

## Kompozytor
Wayland bez libwayland: tabela interfejsów `K1_INTERFEJSY` (`kompozytor.h`), a każda wiadomość jest sprawdzana według sygnatury.
Klient, który złamie protokół, jest rozłączany z numerem reguły (`K1_REGULY`, numery się nie zmieniają) — VMM zapisuje go
w logu, więc wiadomo, czego dotyczył błąd.

| Moduł | Co robi |
|---|---|
| `protokol.c`, `interfejsy.c` | przewód Waylanda, tabela interfejsów, małe interfejsy (`wl_display`, `wl_registry`, `wl_output`) |
| `powierzchnia.c`, `zawartosc.c`, `bufory.c` | powierzchnie i podpowierzchnie; co staje się z zatwierdzonym buforem; `wl_shm` |
| `dmabuf.c`, `bezposredni.c` | bufory karty (linux-dmabuf v4); bufor na cały wyświetlacz pokazany wprost, bez rysowania sceny |
| `xdg.c`, `pozycjoner.c`, `aktywacja.c`, `dekoracje.c` | okna: pierwsze na cały wyświetlacz (za duże słyszy swój rozmiar jeszcze kilka razy), dialogi na środku i nigdy poza górną krawędzią, menu z pozycjonerem, ukryty pasek aplikacji (`K1_UKRYJ_PASEK`); główne okno o jednym rozmiarze (najmniejszy = największy, np. okno powitalne Discorda) zostaje w nim i stoi na środku, a gdy przestaje być stałe, dostaje cały wyświetlacz; ramkę rysuje K1 (`zxdg_decoration_manager_v1` — zawsze po stronie serwera); program może pokazać inne swoje okno (`xdg_activation_v1`), np. drugi dokument LibreOffice — tylko wewnątrz strefy, okno strefy w K1 się nie rusza |
| `scena.c`, `drm.c`, `pomiar.c` | rysowanie tylko zmienionej części, wyświetlacz gościa (`gosc/kms.c`), pomiar drogi obrazu |
| `wejscie.c`, `palce.c` | klawiatura, mysz, kółko; gest palców na touchpadzie kończy się `axis_stop` |
| `gesty.c` | szczypanie dla programów: `zwp_pointer_gestures_v1` w wersji 1 (ADR 0115); obiekt „swipe” powstaje, ale nic nie dostaje — trzy palce są dla pulpitu K1 |
| `dane.c`, `przeciaganie.c`, `schowek.c` | pliki upuszczone z K1, przeciąganie w strefie (karty, odnośniki), schowek |
| `otworz.c`, `wpis.c` | „Otwórz w…”: adres pliku z „Z K1” wpisany w nową kartę |

Zasady, których pilnuje:
- **„Klatka gotowa” także po zatwierdzeniu bez zmian** — inaczej GTK przestaje rysować. Gdy okna nie widać, wywołania ramek
  czekają, a po pokazaniu kompozytor rysuje cały obraz od razu.
- **Jeden ząbek kółka = jedna ramka `wl_pointer`** (do 16), każda z późniejszym czasem: GTK robi z jednej ramki jeden krok,
  a Firefox pomija kółko z czasem poprzedniego.
- **Rola powierzchni jest na stałe, ale wolno ją nadać drugi raz**, gdy poprzedni obiekt zniknął (podgląd karty w Firefoksie).
- **Bufor, który był wyświetlaczem strefy, wraca do aplikacji dopiero, gdy ekran K1 pokazuje nowszy** („pokazany N”; bez
  odpowiedzi — po 1 s). Samo przełączenie w strefie tego nie mówi.
- **Bufor karty czytany procesorem czeka na kartę** (`VIRTGPU_WAIT`); pokazany wprost — nie, bo tempo daje ekran K1.
- **Rozmiar i tempo wyświetlacza** przychodzą z EDID: kompozytor bierze nowy tryb po zdarzeniu jądra strefy i mówi go
  aplikacjom (`wl_output`, `xdg_toplevel.configure`).

## Agent: pliki i schowek (ADR 0052)
Ramki `src/wspolne/k1_pliki_strefy.h` na porcie vsock 3, jedno połączenie, kredyt 64 KiB. Złamanie zasad zamyka tylko to
połączenie; maszyna żyje. Każdy plik przechodzi za zgodą użytkownika w oknie, które rysuje K1.
- **Ze strefy do Plików**: agent patrzy na folder pobranych i widoczne foldery domu do 3 poziomów (`foldery.c`); zgłasza plik po
  zmianie nazwy `.part` albo po 0,7 s bez kolejnego zapisu. Bajty idą dopiero, gdy K1 o nie poprosi: po geście w oknie strefy od
  razu, inaczej po pytaniu (ADR 0104).
  Pochodzenie pliku zostaje zapisane („z przeglądarki · Ogólna”). Odmówiony, bo cztery inne czekają — zgłoszony znowu.
- **Z Plików do strefy**: „Wyślij do”, „Otwórz za pomocą” albo upuszczenie na okno → kopia w folderze sesji **„Z K1”** („From K1”)
  (`odbior.c`). Zmieniona wersja takiego pliku wraca do oryginału bez pytania; nowy plik zapisany w „Z K1” idzie jak pobrany. Program,
  który zapisuje przez plik tymczasowy i zmianę nazwy (LibreOffice), to dla agenta ta sama nazwa, więc ten sam plik.
- **Plik otwiera sesję** (ADR 0107): gdy strefa rusza dla pliku, nadzorca mówi to VMM-owi, a ten jądru strefy (`k1.otworz=1`). `gosc`
  czeka na plik i daje go programowi jako argument pierwszego startu (`aplikacja_pliki.c`). Plik, który przyjdzie później, przeglądarka
  dostaje w pasku adresu, gdy jej okno bierze już klawisze, a LibreOffice drugim wywołaniem; kilka naraz czeka w kolejce kompozytora.
  Ten sam plik otwarty znowu wraca do swojej kopii, więc do tej samej karty albo okna.
- **Zamykanie**: `gosc` prosi agenta o koniec (SIGTERM) i czeka do 12 s, aż ostatnie zapisy dojdą do K1, dopiero potem kończy resztę.
- **Upuszczenie na okno**: gdy wszystkie pliki są w „Z K1”, kompozytor odgrywa upuszczenie w tym samym punkcie; strona widzi je
  jak zwykłe pliki.
- **Okno plików K1 dla programu** (`okno.c`, ADR 0105): prośbę modułu GTK (niżej) agent przekazuje do K1, najwyżej jedną naraz.
  „Otwórz” daje programowi ścieżkę kopii w „Z K1”. „Zapisz jako” daje ścieżkę w nowym, pustym folderze tej jednej prośby
  (`foldery_miejsce`): pierwszy plik zapisany tam idzie do wybranego miejsca w Plikach, a następne zapisy — do tego samego pliku.
- **Schowek** (`schowek.c`): Ctrl+V — ekran daje tekst przed klawiszem, a VMM wstrzymuje klawisze (do 0,5 s), aż strefa go ma;
  kopia w strefie — tekst do 1 MiB, najwyżej raz na 0,2 s, i ekran bierze go tylko po geście w oknie. Strefa nie ma schowka,
  który strona mogłaby odczytać później.

- **Powiadomienia programów** (`powiadomienia.c`, ADR 0128): słucha na gnieździe `/run/k1/powiadomienia`, które zakłada `gosc`. Z tekstu
  programu robi tekst K1 (jeden wiersz, bez znaków niewidocznych, przycięty), nadaje numer i wysyła ramkę `POWIAD`. Kliknięcie albo
  zamknięcie wraca do programu, który powiadomienie pokazał.

## Powiadomienia Firefoksa i Discorda (`powiad/`, ADR 0128)
`/usr/lib/k1/libnotify.so.4` w obrazie bazowym to nasza biblioteka: ma te funkcje libnotify, o które pytają Firefox i Electron, a zamiast rozmowy
przez D-Bus wysyła tytuł i treść agentowi. Obrazka, dźwięku i przycisków strony nie przekazuje. Nagłówków GLib nie potrzebuje: funkcji szuka
w programie, który ją załadował. Bez gniazda agenta mówi „nie ma powiadomień” i program radzi sobie sam. Firefox trafia do niej dowiązaniem w
warstwie Przeglądarki; Discordowi `gosc` podaje ten folder w `LD_LIBRARY_PATH`, bo w jego warstwie leży biblioteka z Debiana. To wygoda, nie
zabezpieczenie: K1 nie wierzy niczemu, co stąd przychodzi.

## Moduł plików w programach GTK (`modul/`, ADR 0105)
`libk1-pliki.so` w obrazie bazowym; ładuje go każdy program GTK sesji (`GTK_MODULES`). Gdy program pokazuje okno „Otwórz” albo
„Zapisz jako” (`GtkFileChooserDialog`, `GtkFileChooserNative`), moduł nie dopuszcza go na ekran, pyta agenta przez gniazdo
`/run/k1/okno-plikow` (`okno_gniazdo.h`) i oddaje programowi wynik tak, jakby użytkownik wybrał plik w oknie GTK. Układ
prywatnej tabeli funkcji GTK 3.24 sprawdza przy starcie.
- **Zostaje okno programu**, gdy agent nie odpowiada, K1 odmawia (brak gestu, drugie okno naraz), program chce wybrać folder albo
  układ GTK się nie zgadza.
- **Jeden plik naraz:** gdy program przyjąłby kilka, okno K1 i tak daje mu jeden.
- **Format przy zapisie** wynika z końcówki nazwy: „Praca.docx” daje w LibreOffice plik Worda. Nazwa bez końcówki dostaje końcówkę
  wybraną przez program.
- `fokus.c`: gdy okno startowe LibreOffice zamienia się w dokument, oddaje klawiaturę stronie — bez tego pierwsze litery giną.

## Filmy kartą: sterownik VA (`gosc/va/`, ADR 0063)
Tylko karty Intela; na Radeonie filmy rozpakowuje sterownik radeonsi z naszej Mesy (`szybka-grafika.md`, część 6). Firefox wybiera
sterownik po nazwie `virtio_gpu`; nasz `virtio_gpu_drv_video.so` nie mówi z żadną kartą — każdy obraz H.264 zamienia na jedną
prośbę `k1_filmy` w pamięci wspólnej kontekstu filmów. Powierzchnia to bufor karty strefy (liniowy NV12), więc klatka nie jest
kopiowana do przeglądarki. Bez zbioru filmów `vaInitialize` się nie udaje i film idzie procesorem. Czyste części (`h264.c`,
`klatki.c`, `sprawdz.c`) sprawdzają `test_va_strefy` i `fuzz_va_strefy`.

## Gość próbny (obraz testowy)
Strefa próbna rysuje wzór na wyświetlaczu, reaguje na klawisze i kliknięcia, liczy uruchomienia na dysku. Tryb podaje program
testowy (`URUCHOM_STREFE` b → `k1.tryb=N`; `enum` w `gosc.h`):

| Tryby | Co robi gość | Skrypt |
|---|---|---|
| 0, 5, 10, 11 | zwykły gość; dysk; balon prowadzony przez nadzorcę; okno jak u przeglądarki | `test-strefa.sh` |
| 1–4, 6–8 | złośliwy: deskryptor poza pamięcią, pętla, odczyt 8 MiB, zapis do obrazu; balon — strona poza pamięcią, blok pół strony, za długa lista | `test-strefa.sh` |
| 9 | pamięć: oddaje, bierze balon, nagły skok | `test-strefa.sh` |
| 12 | strefa pobierania z serwerem testowym | testy aktualizacji i Sklepu |
| 13–15 | most: połączenia, DNS, UDP, serwer bez odpowiedzi; złośliwy dla vsock | `test-most.sh` |
| 16, 17 | szybka grafika z silnikiem testowym — uczciwa i złośliwa | `test-strefa.sh` |
| 18–20 | pliki: pobranie, złośliwe pobranie, odbiór i zmiany | `test-pobrane.sh` |
| 21, 22, 25, 26 | dźwięk: ton, złośliwy; mikrofon i jego brak | `test-dzwiek.sh` |
| 23, 24 | filmy kartą — uczciwie i złośliwie | `test-strefa.sh` |
| 27, 28 | aplikacja próbna ze Sklepu; program aplikacji z serwerem testowym | `test-sklep.sh`, `test-discord.sh`, `test-spotify.sh` |
| 29 | powiadomienia: rozmowa prowadzona kliknięciami, potem złe ramki i zalew | `test-powiadomienia.sh` |

W trybach złośliwych gość steruje urządzeniem sam, przez `/dev/mem`, z pominięciem swojego jądra.

## Testy
| Test | Co sprawdza |
|---|---|
| `test_linki` | linki aplikacji: port powrotu w adresie, połączenia w `/proc/net/tcp`; NEGATYWNE: adres inny niż `https`, spacje, za długi |
| `test_id_maszyny` | `machine-id` strefy: zapis i odczyt na dysku sesji, osobne dyski i czyszczenie, sesja bez dysku; NEGATYWNE: uszkodzony plik, zera, dowiązanie, brak zapisu |
| `test_aplikacja_ustawienia` | stałe wiersze ustawień aplikacji pilnowane przy każdym starcie: dopisanie, przywrócenie po zmianie i powtórzeniu, zachowanie reszty pliku |
| `test_aplikacja_spis`, `fuzz_aplikacja_spis` | spis repozytorium producenta: porządek wersji Debiana, adres i suma pakietu; NEGATYWNE: ścieżki poza repozytorium, ucięte i podwójne pola |
| `test_rozpakuj`, `fuzz_rozpakuj` | paczka producenta (`.tar.gz`, `.deb`): `..`, dowiązania, urządzenia, zła suma, ucięta, powtórzenia — nic nie zostaje zapisane |
| `test_agent_foldery`, `test_palce` | co agent zgłasza i kiedy; gest palców |
| `test_libnotify` | nasza `libnotify` na prawdziwym GObject: pokazanie, kliknięcie, zamknięcie, koniec agenta, brak gniazda |
| `test_va_strefy`, `fuzz_va_strefy` | sterownik filmów przeciw udawanemu K1 |
| `test_aplikacje_sklepu.sh` | nowy wiersz aplikacji: budowa i komplet |
| stanowisko (`scripts/stanowisko.sh`, `testy/stanowisko/`) | prawdziwy Firefox, Electron, Discord i Spotify w kompozytorze strefy na hoście — ręcznie (`docs/TESTY.md`) |
