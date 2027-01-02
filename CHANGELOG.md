# Historia zmian Kons K1

Since 0.30.0 every entry begins in English; the same in Polish follows under “Po polsku”. An entry is also the description
of its release on GitHub.

Format: od 0.30.0 wpis wersji zaczyna się po angielsku, a pod nagłówkiem „Po polsku” jest to samo po polsku. Sekcje:
**Dodane**, **Zmienione**, **Naprawione**, **Usunięte** (tylko potrzebne); wpis jest zarazem opisem wydania na GitHubie. Numeracja: [docs/ARCHITEKTURA.md](docs/ARCHITEKTURA.md#wersjonowanie). Tagi wersji
K1: `k1-vX.Y.Z`. Historia wersji 0.1.0–0.18.1: `CHANGELOG.md` w poprzednim repozytorium projektu,
[Conrad3k/Kons-OS](https://github.com/Conrad3k/Kons-OS/blob/main/CHANGELOG.md).

-----------------------------------------------------------------------------------------------------------------


## [0.34.0] — 2027-01-02

**K1 installs from the ISO image, does not give up on a weak disk, and shares out memory by what you are looking at, so two heavy applications can open at once on a laptop with 4 GB. It also draws its desktop faster and knows a lot more hardware: USB headphones, newer Wi-Fi cards, touchpads, laptop speakers and virtual machines.**

One release on the Main branch from the newest Beta (0.33.8 BETA, collecting 0.33.6, 0.33.7 and 0.33.8 BETA), checked by the owner. These are the three goals of the plan for 0.34.0 (#218): memory, the Installer and hardware. Some of the new drivers have not been tried on real hardware yet (RYZYKA R153), so reports are welcome.

### Added
- **The full ISO (#205, ADR 0136).** K1 can be installed from the disc, in a virtual machine too, with all its drivers and the Browser. The same ISO written to a USB stick works the same way.
- **A spare copy of the system (ADR 0135).** Installing writes K1 to both A/B slots. When one of them cannot be read, the other starts, and the rescue screen offers “Start the spare copy”.
- **USB headphones, microphones and speakers (ADR 0138).** They work after your consent, like a new keyboard. The last one plugged in plays; when it is gone, the computer's own card plays again. When a device cannot play in K1, K1 says why and the sound stays where it was.
- **More hardware (ADR 0138).** Wi-Fi: Qualcomm 6/6E/7, Broadcom, Marvell. Touchpads: Elan, Synaptics over SMBus, Alps. Speaker amplifiers of laptops from about 2021: Cirrus CS35L41 and CS35L56, TI TAS2781. Older USB–Ethernet adapters. The picture, without fast graphics, on Intel Lunar Lake and Arc Battlemage, Radeons older than GCN and NVIDIA up to RTX 30. Virtual machines: Hyper-V, PVSCSI and LSI Logic disks.
- **“No driver” in Settings → About:** the devices of this computer K1 cannot use yet.

### Changed
- **Memory is shared out by a plan (ADR 0137, 0139).** Each session first gets what its programs need, then what is on the screen gets more, and the rest goes to files kept at hand. A session that is opening is protected until it is up, and no session loses more than a quarter of its memory in a second. The window you work in also gets the processor first, and the cursor, the bar and the sound answer even on a full computer.
- **Resources → Memory: “Who uses the memory”.** One bar for the whole computer: K1, every session with everything it costs, and what is free. The lighter part of a session is files K1 takes back when they are needed.
- **Installing and updating a disk (ADR 0135).** The disk is tried before it is wiped: one that refuses writes is turned down with its data untouched. Failed writes are repeated and everything is compared at the end; an interrupted installation goes on where it stopped. When something fails, the window says what, where and why, whether the disk is empty now, and saves a report to a USB stick.
- **Less work for every move of a window, menu and panel.** Measured on the build computer: the shadow of a window takes 0.05 ms instead of 0.87, the background of a panel 0.4 ms instead of 6.5. The pixels are the same as before.
- **Driver loading.** A driver that hangs or fails no longer stops the rest, and the desktop waits for drivers 30 seconds at most.

### Fixed
- **A virtual machine without EFI.** K1 on a disk starts only with UEFI, while VirtualBox sets up a new machine without it. The welcome screen and the Installer now say what to switch on, before anything is written, and the welcome screen says when there is too little memory.
- **The disc left in the drive after an installation.** The welcome screen says that K1 is already on this computer, and “Use the K1 on this computer” restarts straight from the disk.
- **A USB device found at the very end of the start** (the Bluetooth of many laptops is on USB) no longer stays without a driver until the next start.
- A damaged `grubenv` no longer stops an update from a USB stick, and an update over the network repeats failed writes of the boot files.
- Settings → Updates shows the whole reason of a failed write instead of cutting it.

### Under the hood
- The code is that of 0.33.8 BETA; the details of each step are in the Beta entries below.
- No change to what K1 keeps in the vault, in K1-EFI or in the announcements: from 0.34.0 one can go back to 0.33.5.
- Housekeeping: one document about memory (`docs/komponenty/pamiec.md`), one planner instead of reactions in several places, one file for the parameters of sound cards and one for the shadow of windows; the documents were compared with the code and corrected.
- Not in this version: internet from an iPhone and from LTE modems, the sound of the newest Intel laptops (SOF), cameras.

### Po polsku

**K1 instaluje się z obrazu ISO, nie poddaje się na słabym dysku i dzieli pamięć według tego, na co patrzysz, więc dwie ciężkie aplikacje można otworzyć naraz na laptopie z 4 GB. Szybciej rysuje też pulpit i zna dużo więcej sprzętu: słuchawki na USB, nowsze karty Wi-Fi, gładziki, głośniki laptopów i maszyny wirtualne.**

Jedno wydanie na gałęzi Głównej z najnowszej Bety (0.33.8 BETA, zbierającej 0.33.6, 0.33.7 i 0.33.8 BETA), sprawdzone przez właściciela. To trzy cele planu 0.34.0 (#218): pamięć, Instalator i sprzęt. Części nowych sterowników nikt jeszcze nie sprawdził na prawdziwym sprzęcie (RYZYKA R153), więc zgłoszenia mile widziane.

Opis w K1: Instalacja z obrazu ISO, pewniejszy Instalator z zapasową kopią systemu, pamięć dzielona według tego, co widać, szybsze rysowanie pulpitu, słuchawki na USB i sterowniki do wielu nowych kart Wi-Fi, gładzików i głośników.

### Dodane
- **Pełne ISO (#205, ADR 0136).** K1 można zainstalować z płyty, także w maszynie wirtualnej, ze wszystkimi sterownikami i Przeglądarką. To samo ISO nagrane na pendrive działa tak samo.
- **Zapasowa kopia systemu (ADR 0135).** Instalacja zapisuje K1 w obu miejscach A/B. Gdy jednego nie da się odczytać, startuje drugie, a ekran ratunkowy ma „Uruchom zapasową kopię”.
- **Słuchawki, mikrofony i głośniki na USB (ADR 0138).** Działają po zgodzie, jak nowa klawiatura. Gra to, co podłączono ostatnio, a po wyjęciu znów karta komputera. Gdy urządzenie nie zagra w K1, K1 mówi dlaczego, a dźwięk zostaje tam, gdzie był.
- **Więcej sprzętu (ADR 0138).** Wi-Fi: Qualcomm 6/6E/7, Broadcom, Marvell. Gładziki: Elan, Synaptics przez SMBus, Alps. Wzmacniacze głośników laptopów od ok. 2021 r.: Cirrus CS35L41 i CS35L56, TI TAS2781. Starsze przejściówki USB–Ethernet. Sam obraz, bez szybkiej grafiki: Intel Lunar Lake i Arc Battlemage, Radeony sprzed GCN, NVIDIA do RTX 30. Maszyny wirtualne: Hyper-V, dyski PVSCSI i LSI Logic.
- **„Bez sterownika” w Ustawieniach → Informacje:** urządzenia tego komputera, których K1 jeszcze nie umie użyć.

### Zmienione
- **Pamięć dzielona według planu (ADR 0137, 0139).** Każda sesja dostaje najpierw to, czego potrzebują jej programy, potem więcej ma to, co widać, a reszta idzie na pliki pod ręką. Otwierająca się sesja jest chroniona, dopóki nie wstanie, i żadna nie traci więcej niż jednej czwartej swojej pamięci na sekundę. Okno, w którym się pracuje, ma też pierwszeństwo do procesora, a kursor, pasek i dźwięk odpowiadają nawet na pełnym komputerze.
- **Zasoby → Pamięć: „Kto zajmuje pamięć”.** Jeden pasek na cały komputer: K1, każda sesja ze wszystkim, co kosztuje, i to, co wolne. Jaśniejsza część sesji to pliki, które K1 odbierze, gdy będą potrzebne.
- **Instalacja i aktualizacja dysku (ADR 0135).** Dysk jest próbowany przed czyszczeniem: taki, który odmawia zapisu, odpada z nietkniętymi danymi. Nieudane zapisy się powtarzają, a na końcu wszystko jest porównywane; przerwana instalacja idzie dalej od miejsca, w którym stanęła. Gdy coś zawiedzie, okno mówi co, gdzie i dlaczego, czy dysk jest teraz pusty, i zapisuje raport na pendrive.
- **Mniej pracy przy każdym ruchu okna, menu i panelu.** Zmierzone na komputerze, który buduje K1: cień okna zajmuje 0,05 ms zamiast 0,87, a tło panelu 0,4 ms zamiast 6,5. Piksele są te same co przedtem.
- **Ładowanie sterowników.** Sterownik, który się zawiesi albo padnie, nie zatrzymuje reszty, a pulpit czeka na sterowniki najwyżej 30 sekund.

### Naprawione
- **Maszyna wirtualna bez EFI.** K1 z dysku uruchamia się tylko przez UEFI, a VirtualBox ustawia nową maszynę bez niego. Ekran powitalny i Instalator mówią teraz, co włączyć, zanim cokolwiek zostanie zapisane, a ekran powitalny ostrzega też, gdy pamięci jest za mało.
- **Płyta zostawiona w napędzie po instalacji.** Ekran powitalny mówi, że K1 jest już na tym komputerze, a „Użyj K1 z tego komputera” uruchamia go od razu z dysku.
- **Urządzenie USB znalezione pod sam koniec startu** (Bluetooth wielu laptopów jest na USB) nie zostaje już bez sterownika do następnego uruchomienia.
- Uszkodzony `grubenv` nie zatrzymuje już aktualizacji z pendrive'a, a aktualizacja przez sieć powtarza nieudane zapisy plików startowych.
- Ustawienia → Aktualizacje pokazują cały powód nieudanego zapisu zamiast uciętego.

### Od środka
- Kod jest ten sam co w 0.33.8 BETA; szczegóły kolejnych kroków są we wpisach Bety niżej.
- Bez zmian w tym, co K1 trzyma w skarbcu, w K1-EFI i w ogłoszeniach: z 0.34.0 można wrócić do 0.33.5.
- Porządki: jeden dokument o pamięci (`docs/komponenty/pamiec.md`), jeden plan zamiast reakcji w kilku miejscach, jeden plik z parametrami kart dźwiękowych i jeden z cieniem okien; dokumenty porównane z kodem i poprawione.
- Nie w tej wersji: internet z iPhone'a i z modemów LTE, dźwięk najnowszych laptopów Intela (SOF), kamery.


## [0.33.8] BETA — 2027-01-02

**The Installer no longer puts K1 where it could not start: in a virtual machine without EFI it says what to switch on, before it touches the disk. K1 also draws its desktop faster, with every pixel the same as before, and a device that shows up at the very end of the start gets its driver.**

The second audit before 0.34.0 (#218) and the owner's report from VirtualBox: the code of 0.33.6 and 0.33.7 read once more, the documents compared with the code, and the work the processor does for every picture of the desktop made cheaper.

### Changed
- **Less work for every move of a window, menu and panel.** Measured on the build computer: the shadow of a window takes 0.05 ms instead of 0.87, the background of a panel 0.4 ms instead of 6.5, the cross-fade from the password screen 1.9 ms instead of 3.8, and the whole window of Resources half of what it did. A weak laptop gains the most, above all without fast graphics.

### Fixed
- **Installing in a virtual machine without EFI led nowhere.** K1 on a disk starts only with UEFI, but its disc also starts without it, and that is how VirtualBox sets up a new machine. The installation went through, the disk did not start, and the welcome screen came back from the disc. Now “Your computer” on the welcome screen says that UEFI is missing, and the Installer shows what to switch on instead of the list of disks. Nothing is written to the disk.
- **The disc left in the drive after an installation.** The welcome screen looked the same as before the installation. Now it says that K1 is already on this computer, and “Use the K1 on this computer” restarts straight from the disk, disc or no disc.
- **“Your computer” says when there is too little memory** (below 2 GB). K1 itself starts even with 512 MB, but the Browser and the apps do not.
- **A USB device found at the end of the start no longer stays without a driver.** The kernel looks for USB devices while K1 starts; one it told of a moment after the last look (the Bluetooth of many laptops is on USB) was forgotten until the next start. Now K1 looks again at the desktop, and also when the kernel tells of more devices at once than its queue holds.

### Under the hood
- The same pixels: the new drawing is compared with the old formulas, value by value, in `test_cien` and `test_nakladanie`, and the reference pictures of the windows did not change.
- The shadow of windows has its own file (`src/ekran/cien.c`); rows of pixels are drawn four at a time (`src/grafika/k1_nakladanie.h`).
- All of K1's code went through the static analyzer of Clang for the first time; every warning was checked by hand and none was a bug.
- The documents say again what the code does: numbers of the sandboxes, the memory alarm, the texts of windows. They no longer repeat the version of the kernel, which the robot changes.

### Po polsku

**Instalator nie zapisuje już K1 tam, skąd by nie wystartował: w maszynie wirtualnej bez EFI mówi, co włączyć, zanim dotknie dysku. Poza tym K1 szybciej rysuje pulpit, a każdy piksel jest ten sam co przedtem, i urządzenie, które zgłosi się na samym końcu startu, dostaje swój sterownik.**

Drugi audyt przed 0.34.0 (#218) i zgłoszenie właściciela z VirtualBoksa: kod 0.33.6 i 0.33.7 przeczytany jeszcze raz, dokumenty porównane z kodem, a praca, którą procesor wykonuje przy każdym obrazie pulpitu, jest tańsza.

Opis w K1: Instalator mówi, gdy brakuje UEFI, zanim dotknie dysku, okna, menu i panele rysują się szybciej, a urządzenia USB zgłoszone pod koniec startu dostają sterownik.

### Zmienione
- **Mniej pracy przy każdym ruchu okna, menu i panelu.** Zmierzone na komputerze, który buduje K1: cień okna zajmuje 0,05 ms zamiast 0,87, tło panelu 0,4 ms zamiast 6,5, przenikanie z ekranu hasła 1,9 ms zamiast 3,8, a całe okno Zasobów połowę tego co dawniej. Najwięcej zyskuje słaby laptop, zwłaszcza bez szybkiej grafiki.

### Naprawione
- **Instalacja w maszynie wirtualnej bez EFI prowadziła donikąd.** K1 z dysku uruchamia się tylko przez UEFI, a jego płyta także bez niego, i tak właśnie VirtualBox ustawia nową maszynę. Instalacja się udawała, dysk nie startował, a z płyty wracał ekran powitalny. Teraz „Twój komputer” na ekranie powitalnym mówi, że brakuje UEFI, a Instalator zamiast listy dysków pokazuje, co włączyć. Na dysku nic się nie zmienia.
- **Płyta zostawiona w napędzie po instalacji.** Ekran powitalny wyglądał tak samo jak przed instalacją. Teraz mówi, że K1 jest już na tym komputerze, a „Użyj K1 z tego komputera” uruchamia go od razu z dysku, z płytą czy bez.
- **„Twój komputer” mówi, gdy pamięci jest za mało** (poniżej 2 GB). Sam K1 startuje nawet z 512 MB, ale Przeglądarka i aplikacje już nie.
- **Urządzenie USB znalezione pod koniec startu nie zostaje już bez sterownika.** Jądro szuka urządzeń USB jeszcze w trakcie startu K1; o takim, które zgłosiło chwilę po ostatnim przeglądzie (Bluetooth wielu laptopów jest na USB), K1 zapominał do następnego startu. Teraz szuka jeszcze raz przy pulpicie, a także wtedy, gdy jądro zgłosi naraz więcej urządzeń, niż mieści jego kolejka.

### Od środka
- Te same piksele: nowe rysowanie jest porównywane z dawnymi wzorami wartość po wartości w `test_cien` i `test_nakladanie`, a zrzuty wzorcowe okien się nie zmieniły.
- Cień okien ma własny plik (`src/ekran/cien.c`); wiersze pikseli rysują się po cztery naraz (`src/grafika/k1_nakladanie.h`).
- Cały kod K1 przeszedł po raz pierwszy przez analizator statyczny Clanga; każde ostrzeżenie zostało sprawdzone ręcznie i żadne nie było błędem.
- Dokumenty znów mówią to, co robi kod: liczby klatek, alarm pamięci, teksty okien. Nie powtarzają już wersji jądra, którą zmienia robot.


## [0.33.7] BETA — 2027-01-01

**Two heavy applications can open at once on a 4 GB laptop without bringing it to its knees. K1 now plans the computer's memory instead of reacting to the lack of it: what you see comes first, nobody is promised memory the computer does not have, and no application loses a large piece of it at once. Resources shows who uses the memory, and the numbers add up. Also: USB sound cards K1 cannot play on are told so, and network updates repeat failed writes.**

The fixes from the audit of 0.33.6 BETA and from the owner's stress test on an IdeaPad with 4 GB: the Browser and Discord opened together (#218). How smooth it feels can only be judged on a real laptop, so reports are welcome.

### Changed
- **Memory is shared out by a plan (ADR 0139).** Every second, and the moment something changes, each session first gets what its programs need; then what is on the screen gets more; the rest goes to files kept at hand. Before, every session believed it had about 3 GB and filled it with files while starting, so two of them took the whole computer.
- **A session that is opening is protected.** It gets the room it needed the last time at once, K1 looks a few seconds ahead at how fast it grows, and nobody takes memory from it until it is up.
- **Memory is taken little by little.** At most a quarter of what a session holds goes back in a second, and taking stops when its programs start to wait.
- **The window you work in also gets the processor first.** Sessions nobody sees or hears give way.
- **Resources → Memory: “Who uses the memory”.** One bar for the whole computer: K1, every session with everything it costs (its machine, graphics and films too), and what is free. The lighter part of a session is files K1 takes back when they are needed.

### Fixed
- **K1 reacts to a lack of memory at once.** The kernel's alarm described in 0.33.6 never rang: the kernel refused it, and only a line in the log said so. Now it works, and a test checks that it rings.
- The cursor, the bar and the sound keep a part of memory the kernel never takes, so the desktop answers even on a full computer.
- **USB headphones that do not play 48 kHz stereo** no longer silence the computer: the sound stays where it was, and K1 says why, on the desktop and in Settings → Sound.
- An update over the network repeats failed writes of the boot files, as updates from a stick already do.
- Resources: the list of services no longer counts files K1 can drop at any moment, so a session shows the same number there, under the bar and in the “Low memory” window.
- The log no longer says that a zone “reports its memory too often” when it does not.

### Under the hood
- One document about memory for everyone who works on K1: `docs/komponenty/pamiec.md`. It also explains why Discord shows more here than in the Windows task manager: measured with the real Discord, 321 MB is its own memory and 227 MB its program files, which Windows counts elsewhere.
- `pamiec_stref.c` is a pure planner with 20,000 random cases in its test, and 5,000 layouts must come to rest (no memory moved back and forth); a new model opens two applications at once (`test_pamiec_starty`). In that model the time Discord's programs spend short of memory falls to zero.
- Cages: `memory.min` for what is seen and heard, `RLIMIT_NICE` for the zones. Inside a zone: `swappiness` 150 and `page-cluster` 0.
- Housekeeping: playing and recording share one file for the parameters of a sound card (`src/dzwiek/parametry.c`); the memory panel has its own file in Resources; documents say again what the code does (drivers and the Browser on the ISO, sizes, licences).

### Po polsku

**Dwie ciężkie aplikacje można otworzyć naraz na laptopie z 4 GB i komputer przy tym nie klęka. K1 planuje teraz pamięć, zamiast reagować na jej brak: pierwsze jest to, co widać, nikt nie dostaje obietnicy bez pokrycia i żadna aplikacja nie traci dużego kawałka naraz. Zasoby pokazują, kto zajmuje pamięć, a liczby się zgadzają. Poza tym: karty dźwiękowe USB, na których K1 nie zagra, są o tym nazwane wprost, a aktualizacja przez sieć powtarza nieudane zapisy.**

Poprawki z audytu 0.33.6 BETA i z testu właściciela na IdeaPadzie z 4 GB: Przeglądarka i Discord otwarte razem (#218). Płynność widać dopiero na prawdziwym laptopie, więc zgłoszenia mile widziane.

Opis w K1: Spokojniejszy start kilku aplikacji naraz, pamięć dzielona z planem według tego, co widać, Zasoby mówią, kto ją zajmuje, i słuchawki USB, które nie pasują, nie wyciszają komputera.

### Zmienione
- **Pamięć dzielona według planu (ADR 0139).** Co sekundę i od razu, gdy coś się zmieni, każda sesja dostaje najpierw to, czego potrzebują jej programy, potem więcej ma to, co widać, a reszta idzie na pliki pod ręką. Przedtem każda sesja myślała, że ma ok. 3 GB, i przy starcie zapełniała je plikami, więc dwie zajmowały cały komputer.
- **Otwierająca się sesja jest chroniona.** Od razu dostaje miejsce, którego potrzebowała poprzednio, K1 patrzy kilka sekund naprzód, jak szybko rośnie, i nikt nie zabiera jej pamięci, dopóki nie wstanie.
- **Pamięć zabiera się po trochu.** Najwyżej jedna czwarta tego, co sesja trzyma, na sekundę, a gdy jej programy zaczynają czekać, zabieranie staje.
- **Okno, w którym się pracuje, ma też pierwszeństwo do procesora.** Sesje, których nikt nie widzi ani nie słyszy, ustępują.
- **Zasoby → Pamięć: „Kto zajmuje pamięć”.** Jeden pasek na cały komputer: K1, każda sesja ze wszystkim, co kosztuje (także jej maszyna, grafika i filmy), i to, co wolne. Jaśniejsza część sesji to pliki, które K1 odbierze, gdy będą potrzebne.

### Naprawione
- **K1 od razu reaguje na brak pamięci.** Alarm jądra opisany przy 0.33.6 nigdy nie zadzwonił: jądro go odrzucało, a mówił o tym tylko wiersz w logu. Teraz działa, a test sprawdza, że dzwoni.
- Kursor, pasek i dźwięk mają część pamięci, której jądro nie zabiera, więc pulpit odpowiada także na pełnym komputerze.
- **Słuchawki USB, które nie grają 48 kHz stereo,** nie wyciszają już komputera: dźwięk zostaje tam, gdzie był, a K1 mówi dlaczego, na pulpicie i w Ustawieniach → Dźwięk.
- Aktualizacja przez sieć powtarza nieudane zapisy plików startowych, tak jak ta z pendrive'a.
- Zasoby: lista usług nie liczy już plików, które K1 może w każdej chwili zrzucić, więc sesja ma tę samą liczbę tam, pod paskiem i w okienku „Mało pamięci”.
- Log nie twierdzi już, że strefa „podaje pamięć za często”, gdy tak nie jest.

### Od środka
- Jeden dokument o pamięci dla każdego, kto pracuje nad K1: `docs/komponenty/pamiec.md`. Wyjaśnia też, dlaczego Discord pokazuje tu więcej niż w menedżerze zadań Windows: zmierzone na prawdziwym Discordzie 321 MB to jego własna pamięć, a 227 MB jego pliki, które Windows liczy gdzie indziej.
- `pamiec_stref.c` to czysty plan z 20 000 losowych układów w teście, a 5000 układów musi się uspokoić (żadnego przerzucania pamięci tam i z powrotem); nowy model otwiera dwie aplikacje naraz (`test_pamiec_starty`). W tym modelu czas, w którym programom Discorda brakuje pamięci, spada do zera.
- Klatki: `memory.min` dla tego, co widać i słychać, `RLIMIT_NICE` dla stref. Wewnątrz strefy: `swappiness` 150 i `page-cluster` 0.
- Porządki: odtwarzanie i nagrywanie mają jeden plik z parametrami karty dźwiękowej (`src/dzwiek/parametry.c`); panel pamięci w Zasobach ma własny plik; dokumenty znów mówią to, co robi kod (sterowniki i Przeglądarka na ISO, rozmiary, licencje).


## [0.33.6] BETA — 2027-01-01

**An installer that does not give up on a weak disk, memory that follows the window you are looking at, and a lot more hardware. K1 tries the disk before it wipes anything, repeats failed writes, goes on after an interruption and keeps a second copy of the system. The ISO image now holds everything: you can install from it, with the drivers and the Browser. Sessions get memory at once, by importance. New: USB headphones and sound cards, more Wi-Fi cards, touchpads, laptop speakers and virtual machines.**

The last big step before 0.34.0 (#218). Many of the new drivers have not been tried on real hardware yet (RYZYKA R153): reports are welcome, and Settings → About now says which devices have no driver.

### Added
- **The full ISO (#205, ADR 0136).** The disc holds the same K1-EFI partition as the USB image: K1 can be installed from it, in a virtual machine too, and has all its drivers and the Browser. The same ISO written to a USB stick works the same way.
- **A spare copy of the system (ADR 0135).** Installing writes K1 to both A/B slots. When one of them cannot be read, GRUB starts the other, and the rescue screen offers “Start the spare copy”.
- **USB headphones, microphones and speakers (ADR 0138).** They work after your consent, like a new keyboard; the last one plugged in plays, and when it is gone the computer's own card plays again.
- **More hardware (ADR 0138).** Wi-Fi: Qualcomm 6/6E/7 (ath11k, ath12k), Broadcom (brcmfmac), Marvell. Touchpads: Elan, Synaptics over SMBus, Alps. Speaker amplifiers of laptops from about 2021: Cirrus CS35L41 and CS35L56, TI TAS2781. Older USB–Ethernet adapters. The picture, without fast graphics, on Intel Lunar Lake and Arc Battlemage, Radeons older than GCN and NVIDIA up to RTX 30. Virtual machines: Hyper-V, PVSCSI and LSI Logic disks.
- **“No driver” in Settings → About:** the devices of this computer K1 cannot use yet.

### Changed
- **Installing and updating a disk (ADR 0135).** The disk is tried before it is wiped: one that refuses writes is turned down with its data untouched. Writes go straight to the disk, are repeated up to four times and compared at the end; an interrupted installation goes on where it stopped. Only the used part of the system is copied. When something fails, the window says what, where and why, whether the disk is empty now, and saves a report to a USB stick. A disk that stays silent is named while K1 waits for it.
- **Memory of sessions (ADR 0137).** The session in front has priority, then those you can see, those that play sound, and hidden ones. K1 divides memory the moment you change windows or programs start waiting for it, not once a second. A hidden session packs its memory before K1 closes anything, and is asked to close before it is ended. One balloon that does not answer no longer holds up the others.
- **Driver loading (ADR 0138).** A driver that hangs or fails no longer stops the rest, and the desktop waits for drivers 30 seconds at most. I2C touchpads are built into the kernel, so they also work on the rescue screen.

### Fixed
- A damaged `grubenv` no longer stops an update from a USB stick; it is written anew.
- Settings → Updates shows the whole reason of a failed write instead of cutting it.

### Under the hood
- New modules `src/instalator/zapis.c`, `src/nadzorca/plyta.c`, `zgoda_usb.c`, `sprzet_brak.c`, `src/strefa/waznosc.c`; new messages `STREFA_WAZNOSC` and `SPRZET_BRAK`; PSI in both kernels; the disc's “K1P1” block with fuzzing. A new test installs K1 on a disk that refuses writes, breaks in one place, loses power or stays silent (`scripts/test-awaria-zapisu.sh`).
- `jadro/pliki-wzmacniaczy.txt`: the amplifiers' files, separate for each laptop model, written by `scripts/pliki-wzmacniaczy.py`.
- Not in this version: internet from an iPhone and from LTE modems (they need their own pairing and login programs), Intel SOF sound, cameras.

### Po polsku

**Instalator, który nie poddaje się na słabym dysku, pamięć, która idzie za oknem, na które patrzysz, i dużo więcej sprzętu. K1 próbuje dysk, zanim cokolwiek z niego zniknie, powtarza nieudane zapisy, po przerwaniu idzie dalej i trzyma drugą kopię systemu. Obraz ISO ma teraz wszystko: można z niego instalować, ze sterownikami i Przeglądarką. Sesje dostają pamięć od razu, według ważności. Nowe: słuchawki i karty dźwiękowe na USB, więcej kart Wi-Fi, gładzików, głośników laptopów i maszyn wirtualnych.**

Ostatni duży krok przed 0.34.0 (#218). Wielu nowych sterowników nikt jeszcze nie sprawdził na prawdziwym sprzęcie (RYZYKA R153): zgłoszenia mile widziane, a Ustawienia → Informacje mówią teraz, które urządzenia nie mają sterownika.

Opis w K1: Pewniejszy instalator z zapasową kopią systemu, instalacja z obrazu ISO, pamięć sesji według ważności okien, słuchawki na USB i sterowniki do wielu nowych kart Wi-Fi, gładzików i głośników.

### Dodane
- **Pełne ISO (#205, ADR 0136).** Płyta ma tę samą partycję K1-EFI co obraz USB: można z niej zainstalować K1, także w maszynie wirtualnej, i ma wszystkie sterowniki oraz Przeglądarkę. To samo ISO nagrane na pendrive działa tak samo.
- **Zapasowa kopia systemu (ADR 0135).** Instalacja zapisuje K1 w obu miejscach A/B. Gdy jednego nie da się odczytać, GRUB uruchamia drugie, a ekran ratunkowy ma „Uruchom zapasową kopię”.
- **Słuchawki, mikrofony i głośniki na USB (ADR 0138).** Działają po zgodzie, jak nowa klawiatura; gra to, co podłączono ostatnio, a po wyjęciu znów karta komputera.
- **Więcej sprzętu (ADR 0138).** Wi-Fi: Qualcomm 6/6E/7 (ath11k, ath12k), Broadcom (brcmfmac), Marvell. Gładziki: Elan, Synaptics przez SMBus, Alps. Wzmacniacze głośników laptopów od ok. 2021 r.: Cirrus CS35L41 i CS35L56, TI TAS2781. Starsze przejściówki USB–Ethernet. Sam obraz, bez szybkiej grafiki: Intel Lunar Lake i Arc Battlemage, Radeony sprzed GCN, NVIDIA do RTX 30. Maszyny wirtualne: Hyper-V, dyski PVSCSI i LSI Logic.
- **„Bez sterownika” w Ustawieniach → Informacje:** urządzenia tego komputera, których K1 jeszcze nie umie użyć.

### Zmienione
- **Instalacja i aktualizacja dysku (ADR 0135).** Dysk jest próbowany przed czyszczeniem: taki, który odmawia zapisu, odpada z nietkniętymi danymi. Zapis idzie prosto na dysk, powtarza się do czterech razy i jest na końcu porównywany; przerwana instalacja idzie dalej od miejsca, w którym stanęła. Kopiuje się tylko zajęta część systemu. Gdy coś zawiedzie, okno mówi co, gdzie i dlaczego, czy dysk jest teraz pusty, i zapisuje raport na pendrive. O dysku, który milczy, mówi już w trakcie.
- **Pamięć sesji (ADR 0137).** Pierwszeństwo ma sesja z przodu, potem te, które widać, te, które grają, i schowane. K1 dzieli pamięć w chwili zmiany okna albo gdy programy zaczynają na nią czekać, a nie raz na sekundę. Schowana sesja pakuje swoją pamięć, zanim K1 cokolwiek zamknie, i dostaje prośbę o zamknięcie, zanim zostanie zakończona. Jeden balon, który nie odpowiada, nie wstrzymuje już pozostałych.
- **Ładowanie sterowników (ADR 0138).** Sterownik, który się zawiesi albo padnie, nie zatrzymuje reszty, a pulpit czeka na sterowniki najwyżej 30 sekund. Gładziki I2C są w jądrze, więc działają też na ekranie ratunkowym.

### Naprawione
- Uszkodzony `grubenv` nie zatrzymuje już aktualizacji z pendrive'a; zapisuje się od nowa.
- Ustawienia → Aktualizacje pokazują cały powód nieudanego zapisu zamiast uciętego.

### Od środka
- Nowe moduły `src/instalator/zapis.c`, `src/nadzorca/plyta.c`, `zgoda_usb.c`, `sprzet_brak.c`, `src/strefa/waznosc.c`; nowe komunikaty `STREFA_WAZNOSC` i `SPRZET_BRAK`; PSI w obu jądrach; blok „K1P1” płyty z fuzzingiem. Nowy test instaluje K1 na dysku, który odmawia zapisu, psuje się w jednym miejscu, traci prąd albo milczy (`scripts/test-awaria-zapisu.sh`).
- `jadro/pliki-wzmacniaczy.txt`: pliki wzmacniaczy, osobne dla każdego modelu laptopa; pisze je `scripts/pliki-wzmacniaczy.py`.
- Nie w tej wersji: internet z iPhone'a i z modemów LTE (potrzebują własnych programów do parowania i logowania), dźwięk Intel SOF, kamery.


## [0.33.5] — 2026-12-30

**More reliable installation and updates on real SATA SSDs and USB sticks, plus modular kernel polish: periodic flushing prevents installer memory-limit stalls during large writes, USB read errors are clearly separated from disk write errors, laptop mute LEDs load with HD Audio, and booting from a USB stick keeps using its own `sterowniki.img` during disk reinstalls.**

This is the newest Beta (0.33.4 BETA, collecting 0.33.3 BETA and 0.33.4 BETA) on the Main branch, verified on real hardware (fixes #215, ADR 0134).

### Added
- **QEMU test for kernel module hotplug and lock/password-screen pausing (`scripts/test-moduly.sh`).** Verifies that hot-plugging a USB Ethernet adapter loads its signed modules immediately on an unlocked desktop, stays paused on both the boot password screen and the locked session screen, and loads pending modules as soon as the session is unlocked.

### Fixed
- **Preventing installer sandbox memory pressure on real disks (#215).** `instalator` now flushes target writes with `fdatasync()` every 16 MiB during installation, A/B slot updates, and network update downloads (`src/instalator/{main,siec,siec_instaluj}.c`), and its cgroup memory limit (`KLATKA_INSTALATOR`) is raised from 64 MiB to 128 MiB so dirty pages and read cache cannot exhaust `memory.max` on slower SSDs.
- **Draining the installer control channel on exit.** `inst_koniec()` in `src/nadzorca/instalacja.c` drains all remaining messages from `inst_ster` before closing it, ensuring a queued `INST_GOTOWE` result is never dropped behind `INST_ETAP` progress updates.
- **Distinguishing USB source read errors from target disk errors.** Added `K1_INST_BLAD_ODCZYT` (`-16`) so a failing read from the K1 USB stick during verification or copying reports a dedicated USB stick read error instead of blaming the target disk.
- **Accurate empty-disk warning on the Installer error screen.** `rysuj_blad()` in `src/aplikacje/instalacja/ekrany.c` now warns that the disk may be empty only for whole-disk installs (`CEL_CALY`) and error codes that can occur after wiping begins.
- **Audio mute / mic-mute LEDs on HD Audio laptops.** Added `snd_ctl_led` as an explicit pre-softdep of `snd_hda_intel` in `narzedzia/indeks_modulow.py` and removed dead `dell_smbios_wmi` softdep entries.
- **Preferring the boot medium for `sterowniki.img` and keeping hotplug alive during reinstalls from USB.** `obraz_sterownikow_otworz()` prefers the booted disk or USB stick over internal disks, and `nadzorca` closes `ladowacz` before wiping a disk only when `sterowniki.img` actually came from that target disk.
- **Cleaner `ladowacz` error handling and updated modular kernel documentation.** `EOPNOTSUPP` is treated as a permanent skip alongside `ENODEV`, pre-sandbox mount failures exit cleanly without sending an IPC reply as UID 0, and modular kernel docs and config comments match the shipped implementation.

### Under the hood
- Combines Beta PRs #214 (`0.33.3 BETA`) and #216 (`0.33.4 BETA`) with no new syscalls, ioctls, or on-disk format changes.

### Po polsku

**Stabilniejsza instalacja i aktualizacje na prawdziwych dyskach SATA SSD i pendrive'ach oraz dopracowanie modularnego jądra: okresowy zapis co 16 MiB zapobiega zapełnianiu limitu pamięci instalatora, błędy odczytu pendrive'a są oddzielone od błędów dysku, diody wyciszenia dźwięku ładują się razem z HD Audio, a start z pendrive'a korzysta z własnego `sterowniki.img` przy ponownej instalacji na dysku.**

To najnowsza Beta (0.33.4 BETA, zbierająca 0.33.3 BETA i 0.33.4 BETA) na gałęzi Głównej, sprawdzona na prawdziwym sprzęcie (naprawia #215, ADR 0134).

Opis w K1: Stabilniejszy instalator na dyskach SSD i dopracowane modularne jądro — okresowy zapis co 16 MiB, większy zapas pamięci, diody wyciszenia dźwięku i bezpieczniejszy start z pendrive'a.

### Dodane
- **Test QEMU gorącego podłączania modułów i pauzy na ekranie hasła oraz blokady (`scripts/test-moduly.sh`).** Sprawdza, że podłączenie karty sieciowej USB na odblokowanym pulpicie od razu ładuje podpisane moduły, na ekranie hasła przy starcie oraz przy zablokowanej sesji ładowanie jest wstrzymane, a po wpisaniu hasła doskanowanie ładuje zaległe moduły.

### Naprawione
- **Ochrona klatki instalatora przed zapełnieniem pamięci brudnymi stronami (#215).** Program `instalator` wywołuje `fdatasync()` co 16 MiB podczas instalacji, aktualizacji A/B oraz pobierania aktualizacji przez sieć (`src/instalator/{main,siec,siec_instaluj}.c`), a jego limit pamięci cgroup (`KLATKA_INSTALATOR`) podniesiono z 64 MiB do 128 MiB, dzięki czemu bufor zapisu na wolniejszych dyskach SSD nie przekracza `memory.max`.
- **Doczytywanie kanału instalatora przed zamknięciem.** `inst_koniec()` w `src/nadzorca/instalacja.c` odbiera wszystkie zaległe komunikaty z `inst_ster` przed zamknięciem gniazda, więc wynik `INST_GOTOWE` nie ginie za kolejką komunikatów postępu `INST_ETAP`.
- **Osobny kod błędu dla odczytu z pendrive'a (`K1_INST_BLAD_ODCZYT`).** Błąd odczytu nośnika źródłowego w trakcie sprawdzania lub kopiowania zgłasza teraz osobny komunikat o problemie z pendrive'em zamiast błędnie wskazywać uszkodzenie dysku docelowego.
- **Poprawny warunek ostrzeżenia o pustym dysku na ekranie błędu Instalatora.** `rysuj_blad()` w `src/aplikacje/instalacja/ekrany.c` ostrzega, że dysk może być pusty, wyłącznie przy instalacji na cały dysk (`CEL_CALY`) i błędach mogących wystąpić po wyczyszczeniu tablicy partycji.
- **Diody wyciszenia dźwięku i mikrofonu na laptopach z HD Audio.** Dodano `snd_ctl_led` jako jawny pre-softdep `snd_hda_intel` w `narzedzia/indeks_modulow.py` i usunięto martwe wpisy `dell_smbios_wmi`.
- **Preferowanie nośnika startowego dla `sterowniki.img` i utrzymanie `ladowacz` przy instalacji z pendrive'a.** `obraz_sterownikow_otworz()` sprawdza najpierw nośnik startowy, a przed zapisem na dysk `nadzorca` zamyka `ladowacz` tylko wtedy, gdy `sterowniki.img` pochodził z zapisywanego dysku.
- **Czystsza obsługa błędów w `ladowacz` i ujednolicona dokumentacja modularnego jądra.** Błąd `EOPNOTSUPP` jest traktowany jako trwałe pominięcie na równi z `ENODEV`, błąd montowania przed zamknięciem klatki kończy proces czysto bez wysyłania odpowiedzi jako UID 0, a dokumentacja i komentarze konfiguracji odpowiadają stanowi kodu.

### Od środka
- Łączy PR-y Bety #214 (`0.33.3 BETA`) i #216 (`0.33.4 BETA`) bez nowych wywołań systemowych, `ioctl` ani zmian formatu na dysku.


## [0.33.4] BETA — 2026-12-30

**More reliable installation and updates on real SATA SSDs and USB sticks: periodic flushing prevents the installer's memory sandbox from filling with dirty pages during large writes, finished results are always drained before closing the channel, USB read errors are clearly separated from disk write errors, and the error screen warns that the disk may be empty only when a whole-disk wipe could have started.**

Follow-up Beta release to 0.33.3 (investigates #215).

### Fixed
- **Preventing installer sandbox memory pressure on real disks.** `instalator` now flushes target writes with `fdatasync()` every 16 MiB during installation, A/B slot updates, and network update downloads (`src/instalator/{main,siec,siec_instaluj}.c`), and its cgroup memory limit (`KLATKA_INSTALATOR`) is raised from 64 MiB to 128 MiB so dirty pages and read cache cannot exhaust `memory.max` on slower SSDs.
- **Draining the installer control channel on exit.** `inst_koniec()` in `src/nadzorca/instalacja.c` now drains all remaining messages from `inst_ster` before closing it, ensuring a queued `INST_GOTOWE` result is never dropped behind `INST_ETAP` progress updates.
- **Distinguishing USB source read errors from target disk errors.** Added `K1_INST_BLAD_ODCZYT` (`-16`) so a failing read from the K1 USB stick during verification or copying reports a dedicated USB stick read error instead of blaming the target disk, with separate diagnostic logs for source vs target reads.
- **Accurate empty-disk warning on the Installer error screen.** `rysuj_blad()` in `src/aplikacje/instalacja/ekrany.c` now shows “The disk may be empty now. Try again.” only for whole-disk installs (`CEL_CALY`) and error codes that can occur after wiping begins, instead of also showing it for pre-write refusals (`PODPIS`, `STARSZA`, `UKLAD`, `TABLICA`) or dual-boot installs.

### Under the hood
- Updated `src/instalator/{main,zrodlo,siec,siec_instaluj}.c`, `src/nadzorca/{instalacja,profile}.c`, `src/aplikacje/instalacja/ekrany.c`, `src/wspolne/{k1_komunikat,k1_inst_teksty}.h`, `jezyki/angielski/wspolne.txt`, `testy/host/test_komunikat_pliki.c`, and `docs/komponenty/{instalator,nadzorca}.md`. No new syscalls or on-disk format changes.

### Po polsku

**Stabilniejsza instalacja i aktualizacje na prawdziwych dyskach SATA SSD i pendrive'ach: okresowa synchronizacja zapobiega zapełnianiu limitu pamięci instalatora brudnymi stronami podczas długiego zapisu, kanał wyników jest zawsze doczytywany do końca, błędy odczytu pendrive'a są oddzielone od błędów dysku, a ostrzeżenie o pustym dysku pojawia się tylko wtedy, gdy czyszczenie całego dysku mogło się rozpocząć.**

Wydanie Beta po 0.33.3 (zgłoszenie #215).

Opis w K1: Stabilniejszy instalator na prawdziwych dyskach SSD — okresowy zapis co 16 MiB, większy zapas pamięci i dokładniejsze komunikaty błędów.

### Naprawione
- **Ochrona klatki instalatora przed zapełnieniem pamięci brudnymi stronami.** Program `instalator` wywołuje `fdatasync()` co 16 MiB podczas instalacji, aktualizacji A/B oraz pobierania aktualizacji przez sieć (`src/instalator/{main,siec,siec_instaluj}.c`), a jego limit pamięci cgroup (`KLATKA_INSTALATOR`) podniesiono z 64 MiB do 128 MiB, dzięki czemu bufor zapisu na wolniejszych dyskach SSD nie przekracza `memory.max`.
- **Doczytywanie kanału instalatora przed zamknięciem.** `inst_koniec()` w `src/nadzorca/instalacja.c` odbiera wszystkie zaległe komunikaty z `inst_ster` przed zamknięciem gniazda, więc wynik `INST_GOTOWE` nie ginie za kolejką komunikatów postępu `INST_ETAP`.
- **Osobny kod błędu dla odczytu z pendrive'a (`K1_INST_BLAD_ODCZYT`).** Błąd odczytu nośnika źródłowego w trakcie sprawdzania lub kopiowania zgłasza teraz osobny komunikat o problemie z pendrive'em zamiast błędnie wskazywać uszkodzenie dysku docelowego, z rozdzielonymi wpisami w logu.
- **Poprawny warunek ostrzeżenia o pustym dysku na ekranie błędu Instalatora.** `rysuj_blad()` w `src/aplikacje/instalacja/ekrany.c` pokazuje „Dysk może być teraz pusty. Spróbuj jeszcze raz.” wyłącznie przy instalacji na cały dysk (`CEL_CALY`) i błędach mogących wystąpić po wyczyszczeniu tablicy partycji, a nie przy odmowach przed zapisem (`PODPIS`, `STARSZA`, `UKLAD`, `TABLICA`) ani przy instalacji obok innego systemu.

### Od środka
- Zmieniono `src/instalator/{main,zrodlo,siec,siec_instaluj}.c`, `src/nadzorca/{instalacja,profile}.c`, `src/aplikacje/instalacja/ekrany.c`, `src/wspolne/{k1_komunikat,k1_inst_teksty}.h`, `jezyki/angielski/wspolne.txt`, `testy/host/test_komunikat_pliki.c` oraz `docs/komponenty/{instalator,nadzorca}.md`. Bez nowych wywołań systemowych ani zmian formatu na dysku.


## [0.33.3] BETA — 2026-12-29

**Modular kernel polish and verification: laptop mute LEDs now load with HD Audio, booting from a USB stick prefers its own `sterowniki.img` during disk reinstalls, hotplug and lock-screen module pausing are covered by a dedicated QEMU test, and documentation is brought up to date.**

Follow-up Beta release to 0.33.2 (ADR 0134).

### Added
- **QEMU test for kernel module hotplug and lock/password-screen pausing (`scripts/test-moduly.sh`).** Verifies that hot-plugging a USB Ethernet adapter (`usb-net` → `usbnet` + `cdc_ether`) loads its signed modules immediately on an unlocked desktop, stays paused on both the boot password screen (`etap_startu() != E_PULPIT`, release `sterowniki.img`) and the locked session screen (`Start → Lock`, `blokada_trwa()`), and loads the pending modules as soon as the session is unlocked.

### Fixed
- **Audio mute / mic-mute LEDs on HD Audio laptops.** Added `snd_ctl_led` as an explicit pre-softdep of `snd_hda_intel` in `narzedzia/indeks_modulow.py` so the kernel LED trigger module (`snd-ctl-led.ko`) is loaded alongside HD Audio codecs instead of remaining unused in `sterowniki.img`, and removed dead `dell_smbios_wmi` softdep entries (compiled into `dell-smbios.ko`).
- **Preferring the boot medium for `sterowniki.img` and keeping hotplug alive during reinstalls from USB.** `obraz_sterownikow_otworz()` now checks the booted disk (`efi_dysk_startu()`) or USB medium (`efi_start_usb()`) before internal disks, and `nadzorca` closes `ladowacz` before wiping/reinstalling a disk (`ladowacz_zwolnij_dysk()`) only when `sterowniki.img` actually came from that target disk.
- **Cleaner `ladowacz` error handling.** `EOPNOTSUPP` (e.g., `kvm_intel`/`kvm_amd` when virtualization is disabled in BIOS) is treated as a permanent skip alongside `ENODEV` instead of retrying after every subsequent module load, and pre-sandbox mount failures exit cleanly without sending an IPC reply as UID 0.
- **Modular kernel documentation and config comments.** Updated `AGENTS.md`, `docs/ARCHITEKTURA.md`, `docs/ENGLISH/{ARCHITECTURE,RISKS,MANUAL}.md`, `docs/RYZYKA.md`, `docs/TESTY.md`, `docs/INSTRUKCJA.md`, `docs/komponenty/{ladowacz,jadro,nadzorca,ratunek,bluetooth}.md`, `docs/adr/0134-modularnosc-jadra.md`, `docs/adr/README.md`, and `jadro/k1.config` comments to match the shipped modular kernel implementation.

### Under the hood
- Updated `narzedzia/indeks_modulow.py`, `src/ladowacz/main.c`, and `src/nadzorca/{obraz_strefy.c,ladowacz.c,od_nowa.c,instalacja.c,inst_okno.c,nadzorca.h}`. No new syscalls or ioctls in `nadzorca` or `ladowacz`.
- Added `scripts/test-moduly.sh` and registered it in `scripts/testy.sh`.

### Po polsku

**Dopracowanie i testy modularnego jądra: diody wyciszenia dźwięku na laptopach ładują się razem z HD Audio, start z pendrive'a korzysta z własnego `sterowniki.img` przy ponownej instalacji na dysku, gorące podłączanie i pauza przy blokadzie mają własny test QEMU, a dokumentacja została ujednolicona ze stanem kodu.**

Wydanie Beta po 0.33.2 (ADR 0134).

Opis w K1: Dopracowanie modularnego jądra — diody wyciszenia dźwięku, bezpieczniejszy start z pendrive'a i test gorącego podłączania.

### Dodane
- **Test QEMU gorącego podłączania modułów i pauzy na ekranie hasła oraz blokady (`scripts/test-moduly.sh`).** Sprawdza, że podłączenie karty sieciowej USB (`usb-net` → `usbnet` + `cdc_ether`) na odblokowanym pulpicie od razu ładuje podpisane moduły, na ekranie hasła przy starcie (`etap_startu() != E_PULPIT`, wydaniowy `sterowniki.img`) oraz przy zablokowanej sesji (`Start → Zablokuj`, `blokada_trwa()`) ładowanie jest wstrzymane, a po wpisaniu hasła doskanowanie ładuje zaległe moduły.

### Naprawione
- **Diody wyciszenia dźwięku i mikrofonu na laptopach z HD Audio.** Dodano `snd_ctl_led` jako jawny pre-softdep `snd_hda_intel` w `narzedzia/indeks_modulow.py`, dzięki czemu moduł `snd-ctl-led.ko` ładuje się razem z kodekami HD Audio zamiast zostawać nieużywany w `sterowniki.img`, oraz usunięto martwe wpisy `dell_smbios_wmi` (wkompilowany w `dell-smbios.ko`).
- **Preferowanie nośnika startowego dla `sterowniki.img` i utrzymanie `ladowacz` przy instalacji z pendrive'a.** `obraz_sterownikow_otworz()` sprawdza teraz w pierwszej kolejności nośnik, z którego nastąpił start (`efi_dysk_startu()` / `efi_start_usb()`), a przed zapisem na dysk (instalacja od nowa, usuwanie K1) `nadzorca` zamyka `ladowacz` (`ladowacz_zwolnij_dysk()`) tylko wtedy, gdy `sterowniki.img` pochodził z zapisywanego dysku.
- **Czystsza obsługa błędów w `ladowacz`.** Błąd `EOPNOTSUPP` (np. `kvm_intel`/`kvm_amd` przy wyłączonej wirtualizacji w BIOS-ie) jest traktowany jako trwałe pominięcie na równi z `ENODEV`, a błąd montowania przed zamknięciem klatki kończy proces czysto bez wysyłania odpowiedzi jako UID 0.
- **Uzupełnienie dokumentacji modularnego jądra i komentarzy konfiguracji.** Zaktualizowano `AGENTS.md`, `docs/ARCHITEKTURA.md`, `docs/ENGLISH/{ARCHITECTURE,RISKS,MANUAL}.md`, `docs/RYZYKA.md`, `docs/TESTY.md`, `docs/INSTRUKCJA.md`, `docs/komponenty/{ladowacz,jadro,nadzorca,ratunek,bluetooth}.md`, `docs/adr/0134-modularnosc-jadra.md`, `docs/adr/README.md` oraz komentarz przy `CONFIG_MAC80211_HWSIM` w `jadro/k1.config`.

### Technika
- Zmieniono `narzedzia/indeks_modulow.py`, `src/ladowacz/main.c` oraz `src/nadzorca/{obraz_strefy.c,ladowacz.c,od_nowa.c,instalacja.c,inst_okno.c,nadzorca.h}`. Bez nowych wywołań jądra ani `ioctl` w `nadzorca` i `ladowacz`.
- Dodano `scripts/test-moduly.sh` i dopisano go do `scripts/testy.sh`.

## [0.33.2] — 2026-12-29

**K1 now loads hardware drivers and vendor card firmware on demand from a signed, `dm-verity`-verified `sterowniki.img` image instead of packing every driver and every vendor firmware blob into `k1.efi` and every laptop's RAM.**

This is the newest Beta (0.33.1 BETA, collecting 0.33.0 BETA and 0.33.1 BETA) on the Main branch, verified on real hardware. Addresses kernel modularity from issue #209 (ADR 0134).

### Added
- **Signed kernel modules and external `sterowniki.img` image.** Hardware-specific drivers (Intel/AMD GPUs, Wi-Fi, Bluetooth, wired Ethernet, USB network/tethering, audio codecs, laptop ACPI/WMI, I2C touchpads, KVM) and vendor card firmware (plus signed `regulatory.db`) now live in `sterowniki.img` inside slot A/B, protected by `dm-verity` (root hash embedded in the signed `rdzen` image) and mandatory RSA-2048/SHA-512 kernel module signatures (`CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_UNLOAD=n`).
- **Isolated driver loader (`ladowacz`, UID 116).** A dedicated self-sandboxed process holds `CAP_SYS_MODULE` alone, reads only `/rdzen/jadro/sterowniki` (read-only Landlock), runs in its own cgroup (`128 MiB`, `pids.max=1`), and is limited by seccomp to `openat` (`O_RDONLY`) and `finit_module(flags == 0)`. `nadzorca` matches hardware `modalias` entries from `sysfs` and kernel `uevent` messages against the binary `K1M1` index (`indeks.bin`) and loads only the drivers for hardware actually present — both at startup and on hotplug once on the unlocked desktop (paused on the lock screen and boot/logout password screen, rescanned on unlock/login).
- **Loaded kernel modules in the diagnostic report.** The pendrive diagnostic report (`K1RAPORT.TXT`) now includes a `Moduły jądra` section listing every dynamically loaded module and its size from `sysfs` (`/sys/module/*/initstate` and `coresize`), or `Moduły jądra (0): brak` in rescue mode / without `sterowniki.img`.

### Changed
- **Much smaller `k1.efi` and more available RAM after startup.** Only CPU microcode (Intel and AMD) and core boot/storage/input/VM drivers remain built into the kernel (shrinking the ISO from ~76 MB to ~42 MB and freeing ~100–120 MiB of RAM previously reserved by unused drivers and card firmware).
- **Seamless updates and locked fallback.** Existing K1 installations receive `sterowniki.img` automatically inside slot A/B during a normal update with no one-way doors. Rescue mode, ISO boots, and tampered `sterowniki.img` images fall back to built-in drivers and irreversibly lock `kernel.modules_disabled=1` before services start.
- **Deterministic builds preserved.** The module signing key is derived deterministically from `K1_KLUCZ_PODPISU` during the build and wiped immediately after signing, keeping `k1.efi` and `sterowniki.img` bit-for-bit reproducible.

### Under the hood
- Added ADR 0134 (`docs/adr/0134-modularnosc-jadra.md`), `narzedzia/klucz_modulow.py`, `narzedzia/indeks_modulow.py`, and `scripts/zbuduj-sterowniki.sh`; updated `scripts/oprogramowanie-kart.sh`, `scripts/zbuduj-jadro.sh`, `scripts/zbuduj-obraz.sh`, `scripts/zbuduj-usb.sh`, `scripts/uruchom-qemu.sh`, `scripts/sprawdz-powtarzalnosc.sh`, and `.github/workflows/k1.yml`.
- Updated `jadro/k1.config` (188 drivers switched to `=m`, `CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_UNLOAD=n`), `jadro/k1-odrzucone.txt`, `jadro/cmdline`, and `jadro/cmdline-wydanie` (`firmware_class.path=/rdzen/jadro/sterowniki/firmware`).
- Added `src/wspolne/k1_moduly.{h,c}`, `src/wspolne/k1_kom_ladowacz.c`, `src/ladowacz/{main.c,wywolania.h}`, and `src/nadzorca/ladowacz.c`; extended `src/nadzorca/{uevent.{h,c},obraz_strefy.c,urzadzenia.c,haslo_ekran.c,skarb.c,raport_sprzet.c,main.c}`. `nadzorca` gains zero new syscalls or ioctls.
- Added host tests and fuzzers (`test_moduly`, `fuzz_moduly`, `test_komunikat_ladowacz`, `ladowacz_filtr`), in-system checks (`testy/system/t_moduly.c`, `t_system.c`), and QEMU negative/integration coverage (`neg-sterowniki-zmienione` in `test-m1.sh`, `test-ratunek.sh`, `test-wydanie.sh`, `test-wifi.sh`, `test-bluetooth.sh`, `test-zgodnosc.sh`).

### Po polsku

**K1 ładuje teraz sterowniki sprzętu i pliki od producentów kart na żądanie z podpisanego obrazu `sterowniki.img` pod `dm-verity`, zamiast trzymać wszystkie sterowniki i pliki wszystkich kart w `k1.efi` oraz w pamięci RAM każdego laptopa.**

To najnowsza Beta (0.33.1 BETA, zbierająca 0.33.0 BETA i 0.33.1 BETA) na gałęzi Głównej, sprawdzona na prawdziwym sprzęcie. Realizuje modularność jądra ze zgłoszenia #209 (ADR 0134).

Opis w K1: Modularne jądro — sterowniki kart i ich pliki ładują się z obrazu sterowniki.img dopiero pod wykryty sprzęt.

### Dodane
- **Podpisane moduły jądra i osobny obraz `sterowniki.img`.** Sterowniki konkretnego sprzętu (karty graficzne Intel/AMD, Wi-Fi, Bluetooth, karty sieciowe, tethering USB, kodeki dźwięku, sterowniki laptopów ACPI/WMI, gładziki I2C, KVM) oraz pliki od producentów kart (wraz z podpisaną bazą `regulatory.db`) leżą teraz w obrazie `sterowniki.img` w miejscu A/B, chronionym przez `dm-verity` (skrót w podpisanym `rdzen`) i obowiązkowe podpisy modułów RSA-2048/SHA-512 (`CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_UNLOAD=n`).
- **Izolowany ładowacz modułów (`ladowacz`, UID 116).** Osobny proces we własnej klatce ma jako jedyny `CAP_SYS_MODULE`, widzi wyłącznie katalog `/rdzen/jadro/sterowniki` tylko do odczytu (Landlock), działa w swojej cgroupie (`128 MiB`, `pids.max=1`) i w seccomp ma poza bazą wyłącznie `openat` (`O_RDONLY`) oraz `finit_module(flags == 0)`. `nadzorca` dobiera sterowniki po `modalias` z `sysfs` i zdarzeń `uevent` jądra na podstawie binarnego indeksu `K1M1` (`indeks.bin`) i ładuje wyłącznie sterowniki obecnego sprzętu — przy starcie oraz po podłączeniu urządzenia na odblokowanym pulpicie (na ekranie blokady oraz ekranie hasła ładowanie jest wstrzymane i wznawiane po odblokowaniu lub wejściu na pulpit).
- **Załadowane moduły jądra w raporcie diagnostycznym.** Raport na pendrive (`K1RAPORT.TXT`) ma teraz sekcję `Moduły jądra` z listą i rozmiarem wszystkich dynamicznie załadowanych modułów z `sysfs` (`/sys/module/*/initstate` i `coresize`), albo `Moduły jądra (0): brak` w trybie ratunkowym i bez `sterowniki.img`.

### Zmienione
- **Znacznie mniejsze `k1.efi` i więcej dostępnego RAM-u po starcie.** W samym jądrze zostaje mikrokod procesorów (Intel i AMD) oraz sterowniki potrzebne do startu, dysków, wejścia i maszyn wirtualnych (ISO schudło z ok. 76 MB do ok. 42 MB, a ok. 100–120 MiB RAM-u nie jest już zajmowane przez nieużywane sterowniki i pliki obcych kart).
- **Zwykła aktualizacja bez drzwi w jedną stronę i zablokowany start zapasowy.** Istniejące instalacje dostają `sterowniki.img` automatycznie w miejscu A/B podczas normalnej aktualizacji. Tryb ratunkowy, start z ISO oraz uszkodzony `sterowniki.img` działają na sterownikach wbudowanych i przed startem usług nieodwracalnie blokują `kernel.modules_disabled=1`.
- **Zachowana powtarzalność budowy.** Klucz podpisu modułów powstaje deterministycznie z `K1_KLUCZ_PODPISU` w czasie budowy i jest kasowany zaraz po podpisaniu, dzięki czemu `k1.efi` i `sterowniki.img` pozostają powtarzalne bit w bit.

### Technika
- Dodano ADR 0134 (`docs/adr/0134-modularnosc-jadra.md`), `narzedzia/klucz_modulow.py`, `narzedzia/indeks_modulow.py` oraz `scripts/zbuduj-sterowniki.sh`; zaktualizowano `scripts/oprogramowanie-kart.sh`, `scripts/zbuduj-jadro.sh`, `scripts/zbuduj-obraz.sh`, `scripts/zbuduj-usb.sh`, `scripts/uruchom-qemu.sh`, `scripts/sprawdz-powtarzalnosc.sh` i `.github/workflows/k1.yml`.
- Zaktualizowano `jadro/k1.config` (188 sterowników przeniesionych na `=m`, `CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_UNLOAD=n`), `jadro/k1-odrzucone.txt`, `jadro/cmdline` i `jadro/cmdline-wydanie` (`firmware_class.path=/rdzen/jadro/sterowniki/firmware`).
- Dodano `src/wspolne/k1_moduly.{h,c}`, `src/wspolne/k1_kom_ladowacz.c`, `src/ladowacz/{main.c,wywolania.h}` i `src/nadzorca/ladowacz.c`; rozszerzono `src/nadzorca/{uevent.{h,c},obraz_strefy.c,urzadzenia.c,haslo_ekran.c,skarb.c,raport_sprzet.c,main.c}`. `nadzorca` nie dostał ani jednego nowego wywołania jądra ani `ioctl`.
- Dodano testy na hoście i fuzzing (`test_moduly`, `fuzz_moduly`, `test_komunikat_ladowacz`, `ladowacz_filtr`), sprawdzenia w systemie (`testy/system/t_moduly.c`, `t_system.c`) oraz testy QEMU (`neg-sterowniki-zmienione` w `test-m1.sh`, `test-ratunek.sh`, `test-wydanie.sh`, `test-wifi.sh`, `test-bluetooth.sh`, `test-zgodnosc.sh`).

## [0.33.1] BETA — 2026-12-29

**Follow-up fixes to kernel modularity: fallback boots now genuinely lock `kernel.modules_disabled=1`, hotplug driver loading stays paused on the boot/logout password screen, module dependency handling is stricter, and the diagnostic report lists loaded kernel modules.**

Follow-up to 0.33.0 BETA (ADR 0134, issue #209).

### Added
- **Loaded kernel modules in the diagnostic report.** The pendrive diagnostic report (`K1RAPORT.TXT`) now includes a `Moduły jądra` section listing dynamically loaded modules and their sizes from `sysfs` (`/sys/module/*/initstate` and `coresize`), or `Moduły jądra (0): brak` in rescue mode / without `sterowniki.img`.

### Fixed
- **Actual `kernel.modules_disabled=1` lock on fallback boots.** When K1 boots into rescue mode, from an ISO without `sterowniki.img`, or when `sterowniki.img` fails `dm-verity` verification, `ladowacz` now mounts a private detached `proc` instance before exiting and writes `1` to `sys/kernel/modules_disabled`, while `nadzorca` waits for `ladowacz` to finish and flush its log before starting services.
- **Hotplug module loading paused on the boot/logout password screen.** Previously only the lock screen (`blokada_trwa()`) paused hotplug loading; now `nadzorca` pauses it whenever `etap_startu() != E_PULPIT` as well, and rescans connected devices immediately once the desktop starts.
- **Stricter module dependency checks and error logging in `ladowacz`.** `ladowacz` verifies that all hard dependencies are already loaded before invoking `finit_module`, logs `ENOENT` (missing symbol or firmware) instead of silently skipping it, and distinguishes permanent `ENODEV` skips from retryable errors cleared whenever another module finishes loading.
- **Documentation and config comment accuracy.** Removed stale references to built-in GPU/Wi-Fi/Bluetooth firmware and `KLATKA_LADOWACZ` across `docs/komponenty/{jadro,ladowacz,siec,instalator}.md`, `docs/ARCHITEKTURA.md`, `docs/ENGLISH/{ARCHITECTURE,RISKS}.md`, `docs/RYZYKA.md`, `docs/ZALEZNOSCI.md`, `jadro/README.md`, and comments in `jadro/k1.config`.

### Under the hood
- Added startup-only `SYS_fsopen`, `SYS_fsconfig`, and `SYS_fsmount` to `sc_ladowacz_przed` in `src/ladowacz/wywolania.h` (blocked by seccomp after lockdown, verified by `ladowacz_filtr` in `testy/host/test_filtr.c`); `nadzorca` gains zero new syscalls or ioctls.
- Updated `src/ladowacz/main.c`, `src/nadzorca/ladowacz.c`, `src/nadzorca/skarb.c`, and `src/nadzorca/raport_sprzet.c`.
- Extended `scripts/test-m1.sh` (`neg-sterowniki-zmienione`), `scripts/test-ratunek.sh`, and `scripts/test-wydanie.sh` to verify the `modules_disabled=1` log line and the `Moduły jądra` report section.

### Po polsku

**Poprawki do modularnego jądra: starty zapasowe naprawdę blokują `kernel.modules_disabled=1`, ładowanie sterowników po podłączeniu sprzętu jest wstrzymane także na ekranie hasła, sprawdzanie zależności modułów jest dokładniejsze, a raport diagnostyczny pokazuje załadowane moduły jądra.**

Poprawka do 0.33.0 BETA (ADR 0134, zgłoszenie #209).

Opis w K1: Poprawki modularnego jądra — blokada ładowania w trybie zapasowym, pauza na ekranie hasła i lista modułów w raporcie.

### Dodane
- **Załadowane moduły jądra w raporcie diagnostycznym.** Raport na pendrive (`K1RAPORT.TXT`) ma teraz sekcję `Moduły jądra` z listą dynamicznie załadowanych modułów i ich rozmiarem z `sysfs` (`/sys/module/*/initstate` i `coresize`), albo `Moduły jądra (0): brak` w trybie ratunkowym i bez `sterowniki.img`.

### Naprawione
- **Rzeczywista blokada `kernel.modules_disabled=1` przy starcie zapasowym.** W trybie ratunkowym, przy starcie z ISO bez `sterowniki.img` albo gdy `sterowniki.img` nie przejdzie sprawdzenia `dm-verity`, `ladowacz` montuje prywatną instancję `proc` przed zakończeniem pracy i zapisuje `1` do `sys/kernel/modules_disabled`, a `nadzorca` czeka na zakończenie ładowacza i zapis jego logu przed uruchomieniem usług.
- **Wstrzymanie ładowania modułów także na ekranie hasła przy starcie i po wylogowaniu.** Wcześniej ładowanie po podłączeniu sprzętu zatrzymywał tylko ekran blokady (`blokada_trwa()`); teraz `nadzorca` wstrzymuje je także przed wejściem na pulpit (`etap_startu() != E_PULPIT`) i skanuje urządzenia od razu po przejściu na pulpit.
- **Dokładniejsze sprawdzanie zależności i logowanie błędów w `ladowacz`.** Ładowacz sprawdza przed wywołaniem `finit_module`, czy wszystkie twarde zależności są już załadowane, loguje `ENOENT` (brakujący symbol albo plik producenta) zamiast po cichu go pomijać i rozróżnia trwałe pominięcie przy `ENODEV` od błędów tymczasowych, które można ponowić po załadowaniu innego modułu.
- **Porządki w dokumentacji i komentarzach konfiguracji jądra.** Usunięto nieaktualne opisy wbudowanych plików kart graficznych/Wi-Fi/Bluetooth i nieistniejącej stałej `KLATKA_LADOWACZ` w `docs/komponenty/{jadro,ladowacz,siec,instalator}.md`, `docs/ARCHITEKTURA.md`, `docs/ENGLISH/{ARCHITECTURE,RISKS}.md`, `docs/RYZYKA.md`, `docs/ZALEZNOSCI.md`, `jadro/README.md` oraz komentarzach `jadro/k1.config`.

### Technika
- Dodano startowe `SYS_fsopen`, `SYS_fsconfig` i `SYS_fsmount` do `sc_ladowacz_przed` w `src/ladowacz/wywolania.h` (zablokowane po nałożeniu seccompa, sprawdzone w `ladowacz_filtr` w `testy/host/test_filtr.c`); `nadzorca` nie dostał żadnych nowych wywołań jądra ani `ioctl`.
- Zmieniono `src/ladowacz/main.c`, `src/nadzorca/ladowacz.c`, `src/nadzorca/skarb.c` i `src/nadzorca/raport_sprzet.c`.
- Rozszerzono `scripts/test-m1.sh` (`neg-sterowniki-zmienione`), `scripts/test-ratunek.sh` i `scripts/test-wydanie.sh` o sprawdzenie wpisu `modules_disabled=1` w logu i sekcji `Moduły jądra` w raporcie.

## [0.33.0] BETA — 2026-12-29

**K1 now loads hardware drivers and card firmware on demand from a signed, dm-verity-verified `sterowniki.img` image instead of packing every driver and every vendor firmware blob into `k1.efi` and every laptop's RAM.**

Addresses kernel modularity from issue #209 (ADR 0134).

### Added
- **Signed kernel modules and external `sterowniki.img` image.** Hardware-specific drivers (Intel/AMD GPUs, Wi-Fi, Bluetooth, wired Ethernet, USB network/tethering, audio codecs, laptop ACPI/WMI, I2C touchpads, SD card readers) and card firmware (plus signed `regulatory.db`) now live in `sterowniki.img` inside slot A/B, protected by `dm-verity` (root hash embedded in the signed `rdzen` image) and mandatory RSA-2048/SHA-512 kernel module signatures (`CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_UNLOAD=n`).
- **Isolated driver loader (`ladowacz`, UID 116).** A dedicated sandboxed process (`KLATKA_LADOWACZ`) holds `CAP_SYS_MODULE`, reads only `/rdzen/jadro/sterowniki` (read-only Landlock), and is limited by seccomp to `openat` (`O_RDONLY`) and `finit_module(flags == 0)`. `nadzorca` matches hardware `modalias` entries from `sysfs` and kernel `uevent` messages against the binary `K1M1` index (`indeks.bin`) and asks `ladowacz` to load only the drivers for hardware actually present — both at startup and on hotplug while unlocked (paused while the screen is locked, rescanned upon unlock).

### Changed
- **Much smaller `k1.efi` and less RAM used at startup.** Only CPU microcode (Intel and AMD) and the core boot/storage/input/VM drivers remain built into the kernel; drivers and firmware for other brands of GPUs, Wi-Fi cards, or laptops are no longer loaded into RAM.
- **Zero-change updates and clean fallback.** Existing K1 installations receive `sterowniki.img` automatically inside slot A/B during a normal update with no one-way doors. Rescue mode and ISO boots skip `sterowniki.img`, run on built-in drivers, and lock kernel module loading (`modules_disabled=1`).
- **Deterministic builds preserved.** The module signing key is derived deterministically from `K1_KLUCZ_PODPISU` during the build and wiped immediately after signing, keeping `k1.efi` and `sterowniki.img` bit-for-bit reproducible.

### Under the hood
- Added ADR 0134 (`docs/adr/0134-modularnosc-jadra.md`), `narzedzia/klucz_modulow.py`, `narzedzia/indeks_modulow.py`, and `scripts/zbuduj-sterowniki.sh`; updated `scripts/oprogramowanie-kart.sh`, `scripts/zbuduj-jadro.sh`, `scripts/zbuduj-obraz.sh`, `scripts/zbuduj-usb.sh`, `scripts/uruchom-qemu.sh`, `scripts/sprawdz-powtarzalnosc.sh`, and `.github/workflows/k1.yml`.
- Updated `jadro/k1.config` (188 drivers switched to `=m`, `CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_UNLOAD=n`), `jadro/k1-odrzucone.txt`, `jadro/cmdline`, and `jadro/cmdline-wydanie` (`firmware_class.path=/rdzen/jadro/sterowniki/firmware`).
- Added `src/wspolne/k1_moduly.{h,c}`, `src/wspolne/k1_kom_ladowacz.c`, `src/ladowacz/{main.c,wywolania.h}`, and `src/nadzorca/ladowacz.c`; extended `src/nadzorca/{uevent.{h,c},obraz_strefy.c,urzadzenia.c,haslo_ekran.c,main.c}`. `nadzorca` gains zero new syscalls or ioctls.
- Added host tests and fuzzers (`test_moduly`, `fuzz_moduly`, `test_komunikat_ladowacz`, `ladowacz_filtr`), in-system checks (`testy/system/t_moduly.c`, `t_system.c`), and QEMU negative/integration coverage (`neg-sterowniki-zmienione` in `test-m1.sh`, `k1-test-wifi` marker disk in `test-wifi.sh`, rescue mode check in `test-ratunek.sh`).

### Po polsku

**K1 ładuje teraz sterowniki sprzętu i pliki od producentów kart na żądanie z podpisanego obrazu `sterowniki.img` pod `dm-verity`, zamiast trzymać wszystkie sterowniki i pliki wszystkich kart w `k1.efi` oraz w pamięci RAM każdego laptopa.**

Realizuje modularność jądra ze zgłoszenia #209 (ADR 0134).

Opis w K1: Modularne jądro — sterowniki kart i ich pliki ładują się z obrazu sterowniki.img dopiero pod wykryty sprzęt.

### Dodane
- **Podpisane moduły jądra i osobny obraz `sterowniki.img`.** Sterowniki konkretnego sprzętu (karty graficzne Intel/AMD, Wi-Fi, Bluetooth, karty sieciowe, tethering USB, kodeki dźwięku, sterowniki laptopów ACPI/WMI, gładziki I2C, czytniki kart SD) oraz pliki od producentów kart (wraz z podpisaną bazą `regulatory.db`) leżą teraz w obrazie `sterowniki.img` w miejscu A/B, chronionym przez `dm-verity` (skrót w podpisanym `rdzen`) i obowiązkowe podpisy modułów RSA-2048/SHA-512 (`CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_UNLOAD=n`).
- **Izolowany ładowacz modułów (`ladowacz`, UID 116).** Osobny proces w klatce (`KLATKA_LADOWACZ`) ma jako jedyny `CAP_SYS_MODULE`, widzi wyłącznie katalog `/rdzen/jadro/sterowniki` tylko do odczytu (Landlock) i w seccomp ma poza bazą wyłącznie `openat` (`O_RDONLY`) oraz `finit_module(flags == 0)`. `nadzorca` dobiera sterowniki po `modalias` z `sysfs` i zdarzeń `uevent` jądra na podstawie binarnego indeksu `K1M1` (`indeks.bin`) i prosi `ladowacz` wyłącznie o sterowniki wykrytego sprzętu — przy starcie oraz po podłączeniu urządzenia na odblokowanym pulpicie (na ekranie blokady ładowanie jest wstrzymane i wznawiane po odblokowaniu).

### Zmienione
- **Znacznie mniejsze `k1.efi` i mniejsze zużycie RAM-u po starcie.** W samym jądrze zostaje mikrokod procesorów (Intel i AMD) oraz sterowniki potrzebne do startu, dysków, wejścia i maszyn wirtualnych; sterowniki i pliki nieobecnych marek kart graficznych, Wi-Fi czy laptopów nie zajmują już pamięci.
- **Zwykła aktualizacja bez drzwi w jedną stronę i bezpieczny start zapasowy.** Istniejące instalacje dostają `sterowniki.img` automatycznie w miejscu A/B podczas normalnej aktualizacji. Tryb ratunkowy i start z ISO pomijają `sterowniki.img`, działają na sterownikach wbudowanych i blokują ładowanie modułów (`modules_disabled=1`).
- **Zachowana powtarzalność budowy.** Klucz podpisu modułów powstaje deterministycznie z `K1_KLUCZ_PODPISU` w czasie budowy i jest kasowany zaraz po podpisaniu, dzięki czemu `k1.efi` i `sterowniki.img` pozostają powtarzalne bit w bit.

### Technika
- Dodano ADR 0134 (`docs/adr/0134-modularnosc-jadra.md`), `narzedzia/klucz_modulow.py`, `narzedzia/indeks_modulow.py` oraz `scripts/zbuduj-sterowniki.sh`; zaktualizowano `scripts/oprogramowanie-kart.sh`, `scripts/zbuduj-jadro.sh`, `scripts/zbuduj-obraz.sh`, `scripts/zbuduj-usb.sh`, `scripts/uruchom-qemu.sh`, `scripts/sprawdz-powtarzalnosc.sh` i `.github/workflows/k1.yml`.
- Zaktualizowano `jadro/k1.config` (188 sterowników przeniesionych na `=m`, `CONFIG_MODULE_SIG_FORCE=y`, `CONFIG_MODULE_UNLOAD=n`), `jadro/k1-odrzucone.txt`, `jadro/cmdline` i `jadro/cmdline-wydanie` (`firmware_class.path=/rdzen/jadro/sterowniki/firmware`).
- Dodano `src/wspolne/k1_moduly.{h,c}`, `src/wspolne/k1_kom_ladowacz.c`, `src/ladowacz/{main.c,wywolania.h}` i `src/nadzorca/ladowacz.c`; rozszerzono `src/nadzorca/{uevent.{h,c},obraz_strefy.c,urzadzenia.c,haslo_ekran.c,main.c}`. `nadzorca` nie dostał ani jednego nowego wywołania jądra ani `ioctl`.
- Dodano testy na hoście i fuzzing (`test_moduly`, `fuzz_moduly`, `test_komunikat_ladowacz`, `ladowacz_filtr`), sprawdzenia w systemie (`testy/system/t_moduly.c`, `t_system.c`) oraz testy QEMU (`neg-sterowniki-zmienione` w `test-m1.sh`, znacznik dysku `k1-test-wifi` w `test-wifi.sh`, sprawdzenie trybu ratunkowego w `test-ratunek.sh`).

## [0.32.13] — 2026-12-29

**You can now pick your time zone in Settings → Date and time, and K1 updates clocks, dates, and apps to match.**

This is the newest Beta (0.32.12) on the Main branch, checked on laptops. Addresses the time zone request from issue #199.

### Added
- **Time zone selector in Settings → Date and time.** Choose from 34 time zones arranged west to east (default: Warsaw), with clear season-independent UTC labels (for example `UTC+1 / +2` or `UTC−3`). The selected zone is saved in the encrypted vault and applies immediately across K1's top bar, lock screen, Clock (and its second clock comparison), file dates, notifications, and Settings timestamps.
- **Time zone support for the browser and Store apps.** Newly opened micro-VM sessions (Firefox, Discord, Spotify, LibreOffice) now start in the chosen time zone without needing a system `tzdata` package inside the base image.

### Changed
- The Clock app now displays the active time zone name and offset (with automatic daylight saving / standard time switching where applicable) instead of always showing Poland.
- On a cold boot with a password set, the initial password screen shows the default time zone until the vault is unlocked; the lock screen after sleep already uses the selected zone.

### Under the hood
- Expanded `K1_MIASTA` in `src/wspolne/k1_czas.h` from 18 to 34 zones with permanent numeric IDs (`0..33`, `0 = warszawa`), IANA names, and POSIX `TZ` strings. Added process-wide active zone helpers (`k1_strefa_czasu_ustaw`, `k1_czas_lokalny`, `k1_czas_na_utc`, `k1_strefa_utc_tekst`, `k1_strefa_zakres_tekst`).
- Added `K1_UST_STREFA_CZASU` (restricted to `Ustawienia`), persisted in slot 3 of `K1_OB_USTAWIENIA_RESZTA` (`K1R1`), and propagated to windowed clients via `k1_klient.c`.
- Added `src/aplikacje/ustawienia/czas.c`, raised `K1_LISTA_MAKS` from 20 to 48, and switched all native UI callers, `k1_data.c`, `k1_wolumin.c`, and `k1_zapis.c` (signed 15-minute exFAT offset) from `k1_czas_warszawa` to `k1_czas_lokalny`.
- Passed `k1.czas=<key>` from the VMM (`src/strefa/main.c`) to `gosc`: Firefox (`przegladarka_env.c`, `linki.c`) and `APL_CHROMIUM` apps (`aplikacja.c`) receive IANA `TZ` names for ICU, while glibc apps (LibreOffice and others) receive POSIX `TZ` strings.
- Added host test `test_strefa_czasu` plus assertions in `test_komunikat_powiad.c`, `test_klient_start.c`, `test_jezyk_strefy.c`, `test_zapis.c`, and `scripts/test-m4.sh`.

### Po polsku

**Można już wybrać strefę czasową w Ustawienia → Data i czas — K1 przestawia zegary, daty i otwierane aplikacje.**

To najnowsza Beta (0.32.12) na gałęzi Głównej, sprawdzona na laptopach. Rozwiązuje prośbę o strefę czasową ze zgłoszenia #199.

Opis w K1: Wybór strefy czasowej (34 strefy) w Ustawieniach (Data i czas); działa w K1, przeglądarce i aplikacjach.

### Dodane
- **Wybór strefy czasowej w Ustawienia → Data i czas.** Dostępne są 34 strefy od zachodu na wschód (domyślnie Warszawa) ze stałymi oznaczeniami względem UTC (np. `UTC+1 / +2` albo `UTC−3`). Wybór zapisuje się w zaszyfrowanym skarbcu i od razu przestawia górny pasek, ekran blokady, Zegar (oraz porównanie w drugim zegarze), daty plików, powiadomienia i godziny w Ustawieniach.
- **Strefa czasowa w przeglądarce i aplikacjach ze Sklepu.** Nowo otwarte sesje w mikro-maszynach (Firefox, Discord, Spotify, LibreOffice) startują w wybranej strefie czasowej bez dokładania pakietu `tzdata` do obrazu bazowego.

### Zmienione
- Aplikacja Zegar pokazuje teraz nazwę aktywnej strefy czasowej i jej odstęp od UTC (z automatycznym czasem letnim i zimowym tam, gdzie obowiązuje), zamiast zawsze pokazywać Polskę.
- Przy zimnym starcie z włączonym hasłem ekran hasła pokazuje domyślną strefę aż do odblokowania skarbca; ekran blokady po uśpieniu używa już wybranej strefy.

### Technika
- Rozszerzono `K1_MIASTA` w `src/wspolne/k1_czas.h` z 18 do 34 stref ze stałymi numerami (`0..33`, `0 = warszawa`), nazwami IANA i zapisami POSIX `TZ`. Dodano funkcje aktywnej strefy procesu (`k1_strefa_czasu_ustaw`, `k1_czas_lokalny`, `k1_czas_na_utc`, `k1_strefa_utc_tekst`, `k1_strefa_zakres_tekst`).
- Dodano ustawienie `K1_UST_STREFA_CZASU` (tylko dla `Ustawienia`), zapisywane na miejscu 3 w `K1_OB_USTAWIENIA_RESZTA` (`K1R1`) i rozsyłane do klientów z oknem w `k1_klient.c`.
- Dodano `src/aplikacje/ustawienia/czas.c`, zwiększono `K1_LISTA_MAKS` z 20 do 48 oraz przestawiono wszystkie miejsca w interfejsie, `k1_data.c`, `k1_wolumin.c` i `k1_zapis.c` (15-minutowy znakowany odstęp exFAT) z `k1_czas_warszawa` na `k1_czas_lokalny`.
- VMM (`src/strefa/main.c`) przekazuje `k1.czas=<klucz>` do `gosc`: Firefox (`przegladarka_env.c`, `linki.c`) i aplikacje `APL_CHROMIUM` (`aplikacja.c`) dostają nazwy IANA `TZ` dla ICU, a programy glibc (LibreOffice i inne) — zapisy POSIX `TZ`.
- Dodano test na hoście `test_strefa_czasu` oraz sprawdzenia w `test_komunikat_powiad.c`, `test_klient_start.c`, `test_jezyk_strefy.c`, `test_zapis.c` i `scripts/test-m4.sh`.

## [0.32.12] BETA — 2026-12-28

**You can now pick your time zone in Settings → Date and time, and K1 updates clocks, dates, and apps to match.**

Addresses the time zone request from issue #199.

### Added
- **Time zone selector in Settings → Date and time.** Choose from 34 time zones arranged west to east (default: Warsaw), with clear season-independent UTC labels (for example `UTC+1 / +2` or `UTC−3`). The selected zone is saved in the encrypted vault and applies immediately across K1's top bar, lock screen, Clock (and its second clock comparison), file dates, notifications, and Settings timestamps.
- **Time zone support for the browser and Store apps.** Newly opened micro-VM sessions (Firefox, Discord, Spotify, LibreOffice) now start in the chosen time zone without needing a system `tzdata` package inside the base image.

### Changed
- The Clock app now displays the active time zone name and offset (with automatic daylight saving / standard time switching where applicable) instead of always showing Poland.
- On a cold boot with a password set, the initial password screen shows the default time zone until the vault is unlocked; the lock screen after sleep already uses the selected zone.

### Under the hood
- Expanded `K1_MIASTA` in `src/wspolne/k1_czas.h` from 18 to 34 zones with permanent numeric IDs (`0..33`, `0 = warszawa`), IANA names, and POSIX `TZ` strings. Added process-wide active zone helpers (`k1_strefa_czasu_ustaw`, `k1_czas_lokalny`, `k1_czas_na_utc`, `k1_strefa_utc_tekst`, `k1_strefa_zakres_tekst`).
- Added `K1_UST_STREFA_CZASU` (restricted to `Ustawienia`), persisted in slot 3 of `K1_OB_USTAWIENIA_RESZTA` (`K1R1`) with zero one-way doors for `main`, and propagated to windowed clients via `k1_klient.c`.
- Added `src/aplikacje/ustawienia/czas.c`, raised `K1_LISTA_MAKS` from 20 to 48, and switched all native UI callers, `k1_data.c`, `k1_wolumin.c`, and `k1_zapis.c` (signed 15-minute exFAT offset) from `k1_czas_warszawa` to `k1_czas_lokalny`.
- Passed `k1.czas=<key>` from the VMM (`src/strefa/main.c`) to `gosc`: Firefox (`przegladarka_env.c`, `linki.c`) and `APL_CHROMIUM` apps (`aplikacja.c`) receive IANA `TZ` names for ICU, while glibc apps (LibreOffice and others) receive POSIX `TZ` strings.
- Added host test `test_strefa_czasu` plus assertions in `test_komunikat_powiad.c`, `test_klient_start.c`, `test_jezyk_strefy.c`, `test_zapis.c`, and `scripts/test-m4.sh`.

### Po polsku

**Można już wybrać strefę czasową w Ustawienia → Data i czas — K1 przestawia zegary, daty i otwierane aplikacje.**

Rozwiązuje prośbę o strefę czasową ze zgłoszenia #199.

Opis w K1: Wybór strefy czasowej (34 strefy) w Ustawieniach (Data i czas); działa w K1, przeglądarce i aplikacjach.

### Dodane
- **Wybór strefy czasowej w Ustawienia → Data i czas.** Dostępne są 34 strefy od zachodu na wschód (domyślnie Warszawa) ze stałymi oznaczeniami względem UTC (np. `UTC+1 / +2` albo `UTC−3`). Wybór zapisuje się w zaszyfrowanym skarbcu i od razu przestawia górny pasek, ekran blokady, Zegar (oraz porównanie w drugim zegarze), daty plików, powiadomienia i godziny w Ustawieniach.
- **Strefa czasowa w przeglądarce i aplikacjach ze Sklepu.** Nowo otwarte sesje w mikro-maszynach (Firefox, Discord, Spotify, LibreOffice) startują w wybranej strefie czasowej bez dokładania pakietu `tzdata` do obrazu bazowego.

### Zmienione
- Aplikacja Zegar pokazuje teraz nazwę aktywnej strefy czasowej i jej odstęp od UTC (z automatycznym czasem letnim i zimowym tam, gdzie obowiązuje), zamiast zawsze pokazywać Polskę.
- Przy zimnym starcie z włączonym hasłem ekran hasła pokazuje domyślną strefę aż do odblokowania skarbca; ekran blokady po uśpieniu używa już wybranej strefy.

### Technika
- Rozszerzono `K1_MIASTA` w `src/wspolne/k1_czas.h` z 18 do 34 stref ze stałymi numerami (`0..33`, `0 = warszawa`), nazwami IANA i zapisami POSIX `TZ`. Dodano funkcje aktywnej strefy procesu (`k1_strefa_czasu_ustaw`, `k1_czas_lokalny`, `k1_czas_na_utc`, `k1_strefa_utc_tekst`, `k1_strefa_zakres_tekst`).
- Dodano ustawienie `K1_UST_STREFA_CZASU` (tylko dla `Ustawienia`), zapisywane na miejscu 3 w `K1_OB_USTAWIENIA_RESZTA` (`K1R1`) bez drzwi w jedną stronę dla gałęzi `main` i rozsyłane do klientów z oknem w `k1_klient.c`.
- Dodano `src/aplikacje/ustawienia/czas.c`, zwiększono `K1_LISTA_MAKS` z 20 do 48 oraz przestawiono wszystkie miejsca w interfejsie, `k1_data.c`, `k1_wolumin.c` i `k1_zapis.c` (15-minutowy znakowany odstęp exFAT) z `k1_czas_warszawa` na `k1_czas_lokalny`.
- VMM (`src/strefa/main.c`) przekazuje `k1.czas=<klucz>` do `gosc`: Firefox (`przegladarka_env.c`, `linki.c`) i aplikacje `APL_CHROMIUM` (`aplikacja.c`) dostają nazwy IANA `TZ` dla ICU, a programy glibc (LibreOffice i inne) — zapisy POSIX `TZ`.
- Dodano test na hoście `test_strefa_czasu` oraz sprawdzenia w `test_komunikat_powiad.c`, `test_klient_start.c`, `test_jezyk_strefy.c`, `test_zapis.c` i `scripts/test-m4.sh`.

## [0.32.11] — 2026-12-28

**Spotify stays signed in after you close it: no more signing in again every time you open the app.**

This is the newest Beta (0.32.10) on the Main branch, checked on laptops.

### Fixed
- **Spotify remembers your login across restarts.** Spotify encrypts its saved login credentials using the micro-machine's `/etc/machine-id`. Until now K1 generated a brand-new random `machine-id` on every launch, so Spotify could not decrypt its own credentials after closing and reset back to the login screen. Sessions that remember now keep their own random `machine-id` on their session disk, while ephemeral sessions (such as Private browsing) still get a fresh one every time, and clearing a session's data generates a new one.

### Under the hood
- New module `src/strefa/gosc/id_maszyny.c` (`sesja_id_maszyny`, host test `test_id_maszyny`): when a session has its own disk (`s->dysk`), `gosc` keeps the 32-hex `machine-id` at `/home/.k1-machine-id` (root-only `0600`, outside the user's home `/home/k1`, written atomically with `fsync` + `rename` and validated strictly on read without following symlinks) and copies it to `/run/machine-id` (`0444`). Sessions without a disk always get a fresh random `/run/machine-id`. Each persistent zone has its own disk in `skarbiec`, so zones never share a `machine-id`.
- `testy/strefa/spotify_probny.c` and `scripts/test-spotify.sh` verify that `/etc/machine-id` stays identical across all restarts and package updates while `/home/.k1-machine-id` stays inaccessible to the application (UID 1000).

### Po polsku

**Spotify pamięta logowanie po zamknięciu: po ponownym otwarciu nie trzeba już logować się od nowa.**

To najnowsza Beta (0.32.10) na gałęzi Głównej, sprawdzona na laptopach.

Opis w K1: Spotify pamięta logowanie po zamknięciu i nie prosi już o ponowne zalogowanie przy każdym uruchomieniu.

### Naprawione
- **Spotify nie zeruje już logowania po zamknięciu.** Spotify szyfruje zapisane dane logowania kluczem wyliczonym z identyfikatora maszyny (`/etc/machine-id`). Dotąd K1 losował nowy `machine-id` przy każdym otwarciu strefy, więc po zamknięciu Spotify nie mogło odszyfrować własnych danych logowania i wracało do ekranu logowania. Pamiętające sesje trzymają teraz własny losowy `machine-id` na swoim dysku sesji, sesje jednorazowe (jak Prywatna) dalej dostają nowy przy każdym starcie, a wyczyszczenie danych sesji tworzy nowy.

### Technika
- Nowy moduł `src/strefa/gosc/id_maszyny.c` (`sesja_id_maszyny`, test na hoście `test_id_maszyny`): gdy sesja ma własny dysk (`s->dysk`), `gosc` przechowuje 32-znakowy `machine-id` w `/home/.k1-machine-id` (tylko dla roota, `0600`, poza katalogiem użytkownika `/home/k1`, zapis atomowy z `fsync` + `rename`, ścisła walidacja przy odczycie z `O_NOFOLLOW`) i wpisuje go do `/run/machine-id` (`0444`). Sesje bez dysku zawsze dostają nowy losowy `/run/machine-id`. Każda stała strefa ma osobny dysk w skarbcu, więc strefy nigdy nie dzielą tego samego `machine-id`.
- `testy/strefa/spotify_probny.c` i `scripts/test-spotify.sh` sprawdzają, że `/etc/machine-id` pozostaje taki sam we wszystkich kolejnych uruchomieniach i po aktualizacjach paczki, a `/home/.k1-machine-id` pozostaje niedostępny dla aplikacji (UID 1000).

## [0.32.10] BETA — 2026-12-28

**Spotify stays signed in after you close it: no more signing in again every time you open the app.**

### Fixed
- **Spotify remembers your login across restarts.** Spotify encrypts its saved login credentials using the micro-machine's `/etc/machine-id`. Until now K1 generated a brand-new random `machine-id` on every launch, so Spotify could not decrypt its own credentials after closing and reset back to the login screen. Sessions that remember now keep their own random `machine-id` on their session disk, while ephemeral sessions (such as Private browsing) still get a fresh one every time, and clearing a session's data generates a new one.

### Under the hood
- New module `src/strefa/gosc/id_maszyny.c` (`sesja_id_maszyny`, host test `test_id_maszyny`): when a session has its own disk (`s->dysk`), `gosc` keeps the 32-hex `machine-id` at `/home/.k1-machine-id` (root-only `0600`, outside the user's home `/home/k1`, written atomically with `fsync` + `rename` and validated strictly on read without following symlinks) and copies it to `/run/machine-id` (`0444`). Sessions without a disk always get a fresh random `/run/machine-id`. Each persistent zone has its own disk in `skarbiec`, so zones never share a `machine-id`.
- `testy/strefa/spotify_probny.c` and `scripts/test-spotify.sh` verify that `/etc/machine-id` stays identical across all restarts and package updates while `/home/.k1-machine-id` stays inaccessible to the application (UID 1000).

### Po polsku

**Spotify pamięta logowanie po zamknięciu: po ponownym otwarciu nie trzeba już logować się od nowa.**

Opis w K1: Spotify pamięta logowanie po zamknięciu i nie prosi już o ponowne zalogowanie przy każdym uruchomieniu.

### Naprawione
- **Spotify nie zeruje już logowania po zamknięciu.** Spotify szyfruje zapisane dane logowania kluczem wyliczonym z identyfikatora maszyny (`/etc/machine-id`). Dotąd K1 losował nowy `machine-id` przy każdym otwarciu strefy, więc po zamknięciu Spotify nie mogło odszyfrować własnych danych logowania i wracało do ekranu logowania. Pamiętające sesje trzymają teraz własny losowy `machine-id` na swoim dysku sesji, sesje jednorazowe (jak Prywatna) dalej dostają nowy przy każdym starcie, a wyczyszczenie danych sesji tworzy nowy.

### Technika
- Nowy moduł `src/strefa/gosc/id_maszyny.c` (`sesja_id_maszyny`, test na hoście `test_id_maszyny`): gdy sesja ma własny dysk (`s->dysk`), `gosc` przechowuje 32-znakowy `machine-id` w `/home/.k1-machine-id` (tylko dla roota, `0600`, poza katalogiem użytkownika `/home/k1`, zapis atomowy z `fsync` + `rename`, ścisła walidacja przy odczycie z `O_NOFOLLOW`) i wpisuje go do `/run/machine-id` (`0444`). Sesje bez dysku zawsze dostają nowy losowy `/run/machine-id`. Każda stała strefa ma osobny dysk w skarbcu, więc strefy nigdy nie dzielą tego samego `machine-id`.
- `testy/strefa/spotify_probny.c` i `scripts/test-spotify.sh` sprawdzają, że `/etc/machine-id` pozostaje taki sam we wszystkich kolejnych uruchomieniach i po aktualizacjach paczki, a `/home/.k1-machine-id` pozostaje niedostępny dla aplikacji (UID 1000).

## [0.32.9] — 2026-12-28

**Spotify comes to the Store on the Main branch: your music and podcasts in a window of their own, with sign-in from your phone or in a browser.**

This is the newest Beta (0.32.8, with 0.32.6 and 0.32.7) on the Main branch, checked on laptops.

### Added
- **Spotify** in the Store. On its first start K1 downloads it from Spotify itself (about 180 MB) and shows the progress. It runs in its own micro-machine: it may use the internet and the speakers, and sees neither your files nor your microphone.
- **Sign in both ways:** scan the QR code on Spotify's first screen with your phone, or click “Log in” to open a browser right inside Spotify's window (password, Google, Facebook or Apple). Once signed in, the browser closes by itself and Spotify carries on; “Sign up” and Spotify's other links open the same way.
- Spotify speaks the language of K1, Polish or English, and closing its window ends it.

### Changed
- **Updates of Store apps always find room.** Before Spotify or Discord starts, K1 checks for a newer version and places it beside the old one; the app's disk grows from 2 GB up to 4 GB for that. If even that is not enough, the old version makes room, but only after the whole new one has been downloaded and checked. A broken download never costs you the app you have.
- **Packages of Discord and Spotify go straight to the disk** instead of memory, so a download no longer takes hundreds of megabytes of RAM.

### Fixed
- **The bar and the desktop keep their layout when you go back to an older K1.** Until now one pinned app that the older version does not know, such as a new one from the Store, brought back the default layout. From this version on only that app is missing. Versions before this one still show the default layout.

### Good to know
- Signing in with “Log in” uses the same Firefox that K1 already has — nothing extra to download. That browser remembers nothing and disappears when it closes, while Spotify itself stays signed in.
- To go back without signing in, close the browser's tab. The cross in the window's frame closes all of Spotify.
- Spotify is not open source; the Store says so on its card.

### Under the hood
- K1 reads the package list of Spotify's Debian repository, takes the newest version, checks its size and SHA-256, and extracts only the program's folder; installation scripts are never read or run (ADR 0132). The reader works in 64 KB pieces in two passes (verify first, then write) and has new host tests and fuzzing.
- Spotify's layer includes a D-Bus session bus (only inside Spotify's micro-machine), Chromium apps without voice calls get a dummy TUN card so pages see a network interface while traffic stays on the relay, and `K1_APL_STREFY` enforces `network.proxy.*` in `.config/spotify/prefs` at every start (`aplikacja_ustawienia.c`).
- For `https` links, Spotify's zone gets K1's browser layer as a third read-only disk (ADR 0133); Firefox runs as another user (UID 1001) with a profile in memory, closes once Spotify gets its answer on `127.0.0.1`, and its frames are excluded from the session's drawing counters in the compositor (`SO_PEERCRED`, 64 clients).

### Po polsku

**Spotify trafia do Sklepu na gałęzi Głównej: muzyka i podcasty we własnym oknie, z logowaniem telefonem albo w przeglądarce.**

To najnowsza Beta (0.32.8, a z nią 0.32.6 i 0.32.7) na gałęzi Głównej, sprawdzona na laptopach.

Opis w K1: Spotify w Sklepie: muzyka i podcasty we własnym oknie, z logowaniem kodem z telefonu albo przyciskiem „Zaloguj się” w przeglądarce. Aktualizacje Spotify i Discorda zawsze znajdą miejsce na dysku.

### Dodane
- **Spotify** w Sklepie. Przy pierwszym uruchomieniu K1 pobiera go od samego Spotify (ok. 180 MB) i pokazuje postęp. Działa we własnej mikro-maszynie: ma dostęp do internetu i głośników, a nie widzi plików w K1 ani mikrofonu.
- **Logowanie na oba sposoby:** zeskanuj kod QR telefonem z pierwszego ekranu Spotify albo kliknij „Zaloguj się”, żeby otworzyć przeglądarkę w tym samym oknie (hasło, Google, Facebook lub Apple). Po zalogowaniu przeglądarka sama się zamyka, a Spotify działa dalej; tak samo otwiera się „Zarejestruj się” i inne linki.
- Spotify mówi w języku K1, po polsku albo po angielsku, a zamknięcie okna kończy program.

### Zmienione
- **Aktualizacje aplikacji ze Sklepu zawsze znajdą miejsce.** Przy każdym otwarciu Spotify albo Discorda K1 sprawdza, czy jest nowsza wersja, i kładzie ją obok starej; dysk aplikacji rośnie po to od 2 do 4 GB. Gdy i to nie wystarczy, stara wersja robi miejsce, ale dopiero wtedy, gdy cała nowa jest pobrana i sprawdzona. Zepsute pobieranie nigdy nie zabierze działającej aplikacji.
- **Paczki Discorda i Spotify trafiają od razu na dysk**, a nie do pamięci, więc pobieranie nie zajmuje już setek megabajtów RAM-u.

### Naprawione
- **Pasek i pulpit zachowują układ po powrocie do starszej K1.** Dotąd wystarczyła jedna przypięta aplikacja, której starsza wersja nie zna, np. nowa ze Sklepu, a wracał układ domyślny. Od tej wersji brakuje tylko tej aplikacji. Wersje sprzed tej dalej pokazują układ domyślny.

### Warto wiedzieć
- Logowanie przyciskiem „Zaloguj się” korzysta z tego samego Firefoksa, którego K1 już ma — niczego nie trzeba dodatkowo pobierać. Ta przeglądarka niczego nie zapamiętuje i znika po zamknięciu, a samo Spotify pozostaje zalogowane.
- Żeby wrócić bez logowania, zamknij kartę przeglądarki. Krzyżyk w ramce okna zamyka całe Spotify.
- Spotify ma zamknięty kod; mówi o tym jego karta w Sklepie.

### Technika
- K1 czyta spis pakietów z repozytorium Spotify dla Debiana, bierze najnowszą wersję, sprawdza rozmiar i SHA-256 oraz wypakowuje tylko folder programu; skryptów instalacyjnych nikt nie czyta ani nie uruchamia (ADR 0132). Czytnik pracuje kawałkami po 64 KB w dwóch przejściach (najpierw sprawdzenie, potem zapis) i ma nowe testy na hoście oraz fuzzing.
- Warstwa Spotify zawiera szynę sesji D-Bus (tylko w mikro-maszynie Spotify), aplikacje na Chromium bez zgody na rozmowy dostają kartę TUN bez trasy (ruch zostaje na przekaźniku), a `K1_APL_STREFY` pilnuje wierszy `network.proxy.*` w `.config/spotify/prefs` przy każdym starcie (`aplikacja_ustawienia.c`).
- Dla linków `https` strefa Spotify dostaje warstwę przeglądarki K1 jako trzeci dysk tylko do odczytu (ADR 0133); Firefox działa jako inny użytkownik (UID 1001) z profilem w pamięci, zamyka się po odpowiedzi dla Spotify na `127.0.0.1`, a jego klatki są wyłączone z liczników rysowania sesji w kompozytorze (`SO_PEERCRED`, 64 klientów).

## [0.32.8] BETA — 2026-12-28

**Signing in to Spotify goes all the way through: no “accesspoint:31” error, and no false warning that Spotify draws with the processor.**

### Fixed
- **Spotify no longer ends sign-in with “accesspoint:31”** — both with the phone code and with a password. After sign-in Spotify connects to its own servers using code that reads a proxy only from its settings file, not from the environment, so without it it tried DNS directly, which a micro-machine does not have. K1 now keeps its relay in Spotify's settings at every start, so sessions from earlier versions get it as well.
- **No false “Spotify draws with the processor” warning during sign-in.** The browser that opens inside Spotify's window for “Log in” draws with the processor on purpose. K1 counted its frames as Spotify's own, so signing in with a password triggered the warning. Those frames are now left out of the measurement.

### Under the hood
- `K1_APL_STREFY` gains a column of settings lines enforced at every start (`src/strefa/gosc/aplikacja_ustawienia.c`, host test `test_aplikacja_ustawienia`): `network.proxy.mode=2` and `network.proxy.addr="127.0.0.1:1081@http"` are added or restored in `.config/spotify/prefs` while keeping the rest of the file untouched.
- The zone's compositor marks connections from the link-browser user (`SO_PEERCRED`, UID 1001) as excluded from the session's card and memory buffer counters (`zawartosc.c`, host test `test_zawartosc`).

### Po polsku

**Logowanie do Spotify przechodzi do końca: znika błąd „accesspoint:31” i fałszywe okienko, że Spotify rysuje procesorem.**

Opis w K1: Logowanie do Spotify działa bez błędu „accesspoint:31” (kodem z telefonu i hasłem). Zniknęło też fałszywe ostrzeżenie, że Spotify rysuje procesorem podczas logowania w przeglądarce.

### Naprawione
- **Logowanie do Spotify nie kończy się już błędem „accesspoint:31”** — ani przy kodzie z telefonu, ani przy haśle. Po zalogowaniu Spotify łączy się ze swoimi serwerami własnym kodem, który czyta proxy tylko ze swojego pliku ustawień, a nie ze środowiska, więc bez niego pytał wprost o DNS, którego w mikro-maszynie nie ma. K1 pilnuje teraz wpisu przekaźnika w ustawieniach Spotify przy każdym uruchomieniu, dzięki czemu dostają go także sesje z wcześniejszych wersji.
- **Koniec fałszywego ostrzeżenia „Spotify rysuje procesorem” podczas logowania.** Przeglądarka otwierana w oknie Spotify po kliknięciu „Zaloguj się” celowo rysuje procesorem. K1 wliczał jej klatki do pomiaru samego Spotify, więc wpisywanie hasła wywoływało ostrzeżenie. Jej klatki nie liczą się już do tego pomiaru.

### Technika
- `K1_APL_STREFY` dostaje kolumnę wierszy ustawień pilnowanych przy każdym starcie (`src/strefa/gosc/aplikacja_ustawienia.c`, test na hoście `test_aplikacja_ustawienia`): `network.proxy.mode=2` i `network.proxy.addr="127.0.0.1:1081@http"` są dopisywane albo przywracane w `.config/spotify/prefs` bez ruszania reszty pliku.
- Kompozytor strefy oznacza połączenia użytkownika przeglądarki linków (`SO_PEERCRED`, UID 1001) jako wyłączone z liczników buforów karty i pamięci sesji (`zawartosc.c`, test na hoście `test_zawartosc`).

## [0.32.7] BETA — 2026-12-28

**Signing in to Spotify works, both ways: with the code on your phone, and with the “Log in” button, which now opens a browser right there.**

### Fixed
- **Spotify no longer claims there is no internet** (“accounts:4”). It had internet all along, but looked for a network card, and its micro-machine had none to show.
- **The “Log in” button works.** It opens a browser in Spotify's own window. Sign in with your password, or with Google, Facebook or Apple; then the browser closes by itself and Spotify carries on. “Sign up” and Spotify's other links open the same way.

### Good to know
- There is nothing new to download and nothing to install again: it is the same Firefox that K1 already has.
- That browser remembers nothing and disappears when it closes. Spotify itself stays signed in.
- To go back without signing in, close the browser's tab. The cross in the window's frame closes all of Spotify.

### Under the hood
- A zone sees no other zone, and Spotify waits for the answer on 127.0.0.1 of its own computer, so the page has to open in Spotify's zone. The zone gets K1's browser layer as one more read-only disk (ADR 0133).
- The browser runs as another user than Spotify, so Spotify's processes cannot reach what is typed into it. Only `https` links open, and an address never reaches K1's log.
- Zones of apps built on Chromium get a network card with no way out of it; their traffic goes through the relay, as before.
- The zone's compositor takes up to 64 programs at a time instead of 8, because every process of Firefox and Spotify counts as one.

### Po polsku

**Logowanie do Spotify działa na oba sposoby: kodem z telefonu i przyciskiem „Zaloguj się”, który teraz od razu otwiera przeglądarkę.**

Opis w K1: Logowanie do Spotify działa: kodem z telefonu albo przyciskiem „Zaloguj się”, który otwiera przeglądarkę w tym samym oknie. Zniknął błąd „Brak połączenia z internetem”.

### Naprawione
- **Spotify nie mówi już, że nie ma internetu** („accounts:4”). Internet miał cały czas, ale szukał karty sieciowej, a jego mikro-maszyna nie miała żadnej do pokazania.
- **Przycisk „Zaloguj się” działa.** Otwiera przeglądarkę w oknie Spotify. Zaloguj się hasłem albo przez Google, Facebooka lub Apple; potem przeglądarka sama się zamyka, a Spotify działa dalej. Tak samo otwiera się „Zarejestruj się” i inne linki ze Spotify.

### Warto wiedzieć
- Niczego nie trzeba dodatkowo pobierać ani instalować od nowa: to ten sam Firefox, którego K1 już ma.
- Ta przeglądarka niczego nie zapamiętuje i znika po zamknięciu. Samo Spotify pozostaje zalogowane.
- Żeby wrócić bez logowania, zamknij kartę przeglądarki. Krzyżyk w ramce okna zamyka całe Spotify.

### Technika
- Strefy się nie widzą, a Spotify czeka na odpowiedź pod adresem 127.0.0.1 własnego komputera, więc strona musi otworzyć się w strefie Spotify. Strefa dostaje warstwę przeglądarki K1 jako jeszcze jeden dysk tylko do odczytu (ADR 0133).
- Przeglądarka działa jako inny użytkownik niż Spotify, więc jego procesy nie sięgną do tego, co się w niej wpisuje. Otwierają się tylko linki `https`, a adres nigdy nie trafia do dziennika K1.
- Strefy aplikacji zbudowanych na Chromium dostają kartę sieciową, z której nie ma wyjścia; ruch idzie jak dotąd przez przekaźnik.
- Kompozytor strefy przyjmuje naraz do 64 programów zamiast 8, bo liczy się każdy proces Firefoksa i Spotify.

## [0.32.6] BETA — 2026-12-27

**Spotify comes to the Store: your music and podcasts in a window of their own, with sign-in from your phone.**

### Added
- **Spotify** in the Store. On its first start K1 downloads it from Spotify itself (about 180 MB) and shows the progress. It runs in its own micro-machine: it may use the internet and the speakers, and sees neither your files nor your microphone.
- **Sign in with your phone:** scan the code on Spotify's first screen. Nothing to type.
- Spotify speaks the language of K1, Polish or English, and closing its window ends it.

### Changed
- **Updates of apps always find room.** Every time you open Spotify, K1 looks for a newer version and puts it beside the old one; the app's disk grows from 2 GB up to 4 GB for that. If even that is not enough, the old version makes room, but only after the whole new one has been downloaded and checked. A broken download never costs you the app you have. The same now holds for Discord.
- **Packages of Discord and Spotify go straight to the disk** instead of the memory, so a download no longer takes hundreds of megabytes of RAM.

### Fixed
- **The bar and the desktop keep their layout when you go back to an older K1.** Until now one pinned app that the older version does not know, such as a new one from the Store, brought back the default layout. From this version on only that app is missing. Versions before this one still show the default layout.

### Good to know
- The button “Log in” on Spotify's screen only says that a browser is opening; Spotify's micro-machine has none. The code beside it keeps working.
- Spotify is not open source; the Store says so on its card.

### Under the hood
- K1 reads the package list of Spotify's own Debian repository, takes the newest version and checks its size and SHA-256. From the package it takes only the program's folder; installation scripts are never read or run (ADR 0132).
- Spotify opens no window without a D-Bus session bus, so its layer has one. It exists only in Spotify's micro-machine; no other app gets it.
- The reader of packages works in pieces of 64 KB and goes through a package twice: first it checks everything, then it writes. New host tests and fuzzing cover the list and the `.deb` format, and `scripts/test-spotify.sh` fills the disk to its end and updates the app on it.

### Po polsku

**Spotify jest w Sklepie: muzyka i podcasty we własnym oknie, z logowaniem telefonem.**

Opis w K1: Spotify w Sklepie: muzyka i podcasty we własnym oknie. Zalogujesz się telefonem, skanując kod z ekranu. Aktualizacje Spotify i Discorda zawsze znajdą miejsce na dysku.

### Dodane
- **Spotify** w Sklepie. Przy pierwszym uruchomieniu K1 pobiera go od samego Spotify (ok. 180 MB) i pokazuje postęp. Działa we własnej mikro-maszynie: ma dostęp do internetu i głośników, a nie widzi plików w K1 ani mikrofonu.
- **Logowanie telefonem:** zeskanuj kod z pierwszego ekranu Spotify. Niczego nie wpisujesz.
- Spotify mówi w języku K1, po polsku albo po angielsku, a zamknięcie okna kończy program.

### Zmienione
- **Aktualizacje aplikacji zawsze znajdą miejsce.** Przy każdym otwarciu Spotify K1 sprawdza, czy jest nowsza wersja, i kładzie ją obok starej; dysk aplikacji rośnie po to od 2 do 4 GB. Gdy i to nie wystarczy, stara wersja robi miejsce, ale dopiero wtedy, gdy cała nowa jest pobrana i sprawdzona. Zepsute pobieranie nigdy nie zabierze działającej aplikacji. Od teraz tak samo jest z Discordem.
- **Paczki Discorda i Spotify trafiają od razu na dysk**, a nie do pamięci, więc pobieranie nie zajmuje już setek megabajtów RAM-u.

### Naprawione
- **Pasek i pulpit zachowują układ po powrocie do starszej K1.** Dotąd wystarczyła jedna przypięta aplikacja, której starsza wersja nie zna, np. nowa ze Sklepu, a wracał układ domyślny. Od tej wersji brakuje tylko tej aplikacji. Wersje sprzed tej dalej pokazują układ domyślny.

### Warto wiedzieć
- Przycisk „Zaloguj się” na ekranie Spotify mówi tylko, że otwiera przeglądarkę, a mikro-maszyna Spotify jej nie ma. Kod obok dalej działa.
- Spotify ma zamknięty kod; mówi o tym jego karta w Sklepie.

### Technika
- K1 czyta spis pakietów z repozytorium Spotify dla Debiana, bierze najnowszą wersję i sprawdza jej rozmiar i SHA-256. Z pakietu bierze tylko folder programu; skryptów instalacyjnych nikt nie czyta ani nie uruchamia (ADR 0132).
- Bez szyny sesji D-Bus Spotify nie otwiera okna, więc jego warstwa ją ma. Istnieje tylko w mikro-maszynie Spotify; inne aplikacje jej nie dostają.
- Czytnik paczek pracuje kawałkami po 64 KB i przechodzi paczkę dwa razy: najpierw wszystko sprawdza, potem zapisuje. Nowe testy na hoście i fuzzing obejmują spis i format `.deb`, a `scripts/test-spotify.sh` zapełnia dysk do końca i aktualizuje na nim aplikację.

## [0.32.5] — 2026-12-27

**K1 runs on many more computers, Discord updates again and shows its messages: everything from the last three Betas, now on the Main branch.**

This is the newest Beta (0.32.4, with 0.32.2 and 0.32.3) on the Main branch, checked on laptops.

### Added
- **Notifications from Discord**, in the same place as those of the browser: a pill at the top right, the whole message under the pointer, the list under the bell, and a click brings Discord to the front. They show while Discord is open, also minimised. Settings → Notifications has a switch for it.
- **USB Wi-Fi cards** from Atheros, Ralink, MediaTek and Realtek. K1 asks before it uses a new one, and prefers it to the built-in card. The common ones that first pretend to be a CD with Windows drivers are switched over by themselves.
- **Internet from an Android phone** over a USB cable: turn on USB tethering in the phone, connect it, click “Allow”.
- **Built-in Wi-Fi that never started:** Intel 7260, 3160, 3168, the first 7265 and cards from before 2011, older Atheros, MediaTek and Realtek cards, and also Ralink and some Broadcom ones.
- **SD cards** in a laptop's reader show in Files like a USB stick: open, copy both ways, eject. The installer never offers them as a disk.
- **Disks K1 could not see before:** eMMC memory of inexpensive laptops, NVMe disks behind Intel VMD and disks behind older IDE controllers.
- **Laptop drivers** for Lenovo, HP, Dell, Acer, MSI, Samsung, Huawei, LG, Fujitsu, Sony, Eee PC, Xiaomi and Redmi: their Fn keys reach K1, and on many of them the power plan also sets the laptop's own mode (fans, power limits).
- **The sleep key** (Fn+F4 on a ThinkPad, Fn+F11 on a ROG Zephyrus) puts the computer to sleep.
- **Radeon HD 7000, R7 and R9 200 and processors like Kaveri and Kabini:** full screen resolution, brightness and sleep.
- **More older hardware:** sound chips from seven more makers, microphones of Ryzen laptops, touchpads of older Intel laptops, mice and keyboards on USB 1.1, Apple keyboards, Aquantia network cards and more USB network adapters.
- **The Store says where its apps come from:** K1's public repository on GitHub. Each app also says whether its code is open: LibreOffice is open source, Discord is not.

### Changed
- **The disk of an app grows by itself** when it runs out of room, from 2 GB up to 4 GB. The same goes for every session that remembers its data, the browser too. A bigger disk takes no more of your computer than what is really stored on it.
- **Saving power on thin laptops:** many of their processors run at 1–2 GHz without turbo, and the saving plan made them crawl. There K1 now keeps turbo and stops at 2.4 GHz.
- **Settings → Network** also lists a USB card K1 has no driver for, with its identifier. **Settings → Apps** lists everything an app may use.

### Fixed
- **Discord repeating “Update failed — retrying”** ([#191](https://github.com/Conrad3k/Kons-K1-Sovereign/issues/191)): the new version no longer fit on a disk that had filled up over time. Now the disk grows and the update goes through. Nothing is lost and you stay signed in.
- The Balanced plan could not leave High performance on some older processors.
- A laptop that does not report its charger saved power even while charging. K1 now asks the battery, and knows USB-C chargers.
- When Intel RST hides the only disk, the installer says so and tells you what to change in the BIOS, also where it did not recognise this before.
- Realtek wired cards get the maker's fixes; without them the 2.5 Gb/s ones could lose the connection.

### Good to know
- An older K1 cannot open a disk that has grown: after going back to 0.32.3 or earlier the app starts as if it were new. Its data waits untouched for a newer K1.
- K1 was tried on three laptops. The drivers for other hardware come straight from Linux, so reports from people who have it are welcome.

### Not yet
- Internet from an iPhone over a cable, new Qualcomm and most Broadcom Wi-Fi cards, sound of the newest Intel laptops, speakers with Cirrus or TI amplifiers, NVIDIA cards. Fast graphics in the browser does not work yet on the Radeons listed above.

### Under the hood
- What a power plan sets lives in one file and is tested against pretended computers (ADR 0129). The kernel grew by about 3 MB and takes about 14 MB more memory (ADR 0130).
- The zone sees a 4 GB disk; its file system starts at 2 GB and takes the next one when less than 1 GB is free, or 256 MB for programs that do not install themselves. The format of the vault is the same (ADR 0131).
- Discord gets K1's own `libnotify`, the one the browser already uses (ADR 0128).
- New QEMU tests read and write an SD card, plug in a phone, a card pretending to be a CD and a card without a driver, start K1 on a computer with an IDE disk and USB 1.1, and fill the disk of a zone until it grows.

### Po polsku

**K1 działa na dużo większej liczbie komputerów, a Discord znów się aktualizuje i pokazuje wiadomości: wszystko z trzech ostatnich Bet, teraz na gałęzi Głównej.**

To najnowsza Beta (0.32.4, a z nią 0.32.2 i 0.32.3) na gałęzi Głównej, sprawdzona na laptopach.

Opis w K1: K1 działa na większej liczbie komputerów: karty Wi-Fi na USB, internet z telefonu z Androidem, karty SD, więcej dysków, laptopów i starszych kart. Discord znów się aktualizuje, a jego wiadomości widać w prawym górnym rogu.

### Dodane
- **Powiadomienia z Discorda**, tam gdzie te z przeglądarki: pigułka w prawym górnym rogu, cała wiadomość pod kursorem, lista pod dzwonkiem, a kliknięcie pokazuje okno Discorda. Pokazują się, gdy Discord jest otwarty, także zminimalizowany. Przełącznik jest w Ustawienia → Powiadomienia.
- **Karty Wi-Fi na USB** firm Atheros, Ralink, MediaTek i Realtek. K1 pyta, zanim użyje nowej, i woli ją od wbudowanej. Popularne karty, które najpierw udają płytę ze sterownikami dla Windowsa, przełącza sam.
- **Internet z telefonu z Androidem** po kablu USB: w telefonie „Tethering przez USB”, kabel, w K1 „Pozwól”.
- **Wbudowane Wi-Fi, które dotąd nie ruszało:** Intel 7260, 3160, 3168, pierwsze 7265 i karty sprzed 2011, starsze karty Atheros, MediaTek i Realtek, a także Ralink i część kart Broadcom.
- **Karty SD** w czytniku laptopa są w Plikach jak pendrive: otwieranie, kopiowanie w obie strony, „Wysuń”. Instalator nigdy nie proponuje ich jako dysku.
- **Dyski, których K1 dotąd nie widział:** pamięć eMMC tanich laptopów, dyski NVMe za Intel VMD i dyski za starszymi kontrolerami IDE.
- **Sterowniki laptopów** Lenovo, HP, Dell, Acer, MSI, Samsung, Huawei, LG, Fujitsu, Sony, Eee PC, Xiaomi i Redmi: klawisze Fn docierają do K1, a na wielu z nich plan zasilania ustawia też własny tryb laptopa (wentylatory, limity mocy).
- **Klawisz uśpienia** (Fn+F4 w ThinkPadzie, Fn+F11 w ROG Zephyrusie) usypia komputer.
- **Radeony HD 7000, R7 i R9 200 oraz procesory takie jak Kaveri i Kabini:** pełna rozdzielczość, jasność i sen.
- **Więcej starszego sprzętu:** układy dźwiękowe siedmiu kolejnych producentów, mikrofony laptopów z Ryzenem, gładziki starszych laptopów z Intelem, myszy i klawiatury na USB 1.1, klawiatury Apple, karty sieciowe Aquantia i więcej przejściówek sieciowych na USB.
- **Sklep mówi, skąd są aplikacje:** z publicznego repozytorium K1 na GitHubie. Przy każdej widać też, czy jej kod jest otwarty: LibreOffice jest open source, Discord nie.

### Zmienione
- **Dysk aplikacji rośnie sam**, gdy kończy się na nim miejsce, z 2 GB najwyżej do 4 GB. Tak samo rośnie każda sesja, która pamięta dane, także w przeglądarce. Większy dysk zajmuje na komputerze tylko tyle, ile naprawdę na nim zapisano.
- **Oszczędzanie na cienkich laptopach:** wiele ich procesorów ma bez turbo 1–2 GHz i plan oszczędny bardzo je spowalniał. Teraz K1 zostawia tam turbo i zatrzymuje się na 2,4 GHz.
- **Ustawienia → Sieć** pokazują też kartę USB, do której K1 nie ma sterownika, z jej identyfikatorem. **Ustawienia → Aplikacje** pokazują wszystko, do czego aplikacja ma dostęp.

### Naprawione
- **Discord powtarzający „Update failed — retrying”** ([#191](https://github.com/Conrad3k/Kons-K1-Sovereign/issues/191)): nowa wersja nie mieściła się na dysku, który z czasem się zapełnił. Teraz dysk rośnie i aktualizacja przechodzi. Nic nie ginie i nie trzeba się logować od nowa.
- Plan Zrównoważony na części starszych procesorów nie umiał wyjść z Wysokiej wydajności.
- Laptop, który nie mówi o zasilaczu, oszczędzał energię także przy ładowaniu. Teraz K1 pyta baterię, a do tego zna ładowarki USB-C.
- Gdy Intel RST ukrywa jedyny dysk, Instalator mówi o tym i podpowiada, co zmienić w BIOS-ie, także tam, gdzie dotąd tego nie rozpoznawał.
- Karty przewodowe Realteka dostają poprawki producenta; bez nich te 2,5 Gb/s mogły gubić połączenie.

### Warto wiedzieć
- Starsze K1 nie otworzy dysku, który urósł: po powrocie do 0.32.3 albo starszej aplikacja startuje jak nowa. Jej dane czekają nietknięte na nowsze K1.
- K1 był sprawdzany na trzech laptopach. Sterowniki innego sprzętu są prosto z Linuksa, więc głosy osób, które go mają, bardzo pomogą.

### Jeszcze nie
- Internet z iPhone'a po kablu, nowe karty Wi-Fi Qualcomma i większość kart Broadcoma, dźwięk najnowszych laptopów z Intelem, głośniki ze wzmacniaczami Cirrus albo TI, karty NVIDIA. Szybka grafika w przeglądarce nie działa jeszcze na wymienionych wyżej Radeonach.

### Technika
- To, co ustawia plan zasilania, jest w jednym pliku i ma test na udawanych komputerach (ADR 0129). Jądro urosło o ok. 3 MB i zajmuje ok. 14 MB pamięci więcej (ADR 0130).
- Strefa widzi dysk 4 GB; system plików zaczyna od 2 GB i bierze następny, gdy wolne jest mniej niż 1 GB, a dla programów, które nie instalują się same, 256 MB. Format skarbca się nie zmienia (ADR 0131).
- Discord dostaje własną `libnotify` K1, tę samą co Przeglądarka (ADR 0128).
- Nowe testy w QEMU czytają i zapisują kartę SD, wkładają telefon, kartę udającą płytę i kartę bez sterownika, uruchamiają K1 na komputerze z dyskiem IDE i USB 1.1 oraz zapełniają dysk strefy, aż urośnie.

## [0.32.4] — 2026-12-27

**Discord updates again, and its messages show at the top right: the disk of an app now grows when it runs out of room.**

### Added
- **Notifications from Discord**, in the same place as those of the browser: a pill at the top right, the whole message under the pointer, the list under the bell, and a click brings Discord to the front. They show while Discord is open, also minimised. Settings → Notifications has a switch for it; in Discord itself you choose which messages it tells you about.

### Fixed
- **Discord repeating “Update failed — retrying”** ([#191](https://github.com/Conrad3k/Kons-K1-Sovereign/issues/191)): every app had a disk of exactly 2 GB. An update puts the whole new version, over 500 MB, beside the old one, and on a disk that had filled up over time it no longer fit. Now the disk grows by itself, before the app starts and while it runs, up to 4 GB. Nothing is lost and you stay signed in.
- **Settings → Apps** lists everything an app may use. Discord's list was cut after the second line.

### Changed
- Every session that remembers its data can grow the same way, the browser too. A bigger disk takes no more of your computer than what is really stored on it.

### Good to know
- An older K1 cannot open a disk that has grown: after going back to 0.32.3 or earlier the app starts as if it were new. Its data waits untouched for a newer K1.

### Under the hood
- The zone sees a 4 GB disk, its file system starts at 2 GB and takes the next one when less than 1 GB is free (256 MB for programs that do not install themselves). The format of the vault is the same (ADR 0131). A new test fills the disk of the test zone and reads a file from behind its old end after a restart.
- Discord gets K1's own `libnotify`, the one the browser already uses, with the three functions Electron asks for besides (ADR 0128).

### Po polsku

**Discord znów się aktualizuje, a jego wiadomości widać w prawym górnym rogu: dysk aplikacji rośnie, gdy kończy się na nim miejsce.**

Opis w K1: Powiadomienia z Discorda w prawym górnym rogu. Discord znów się aktualizuje, zamiast powtarzać „Update failed”: dysk aplikacji rośnie, gdy kończy się miejsce.

### Dodane
- **Powiadomienia z Discorda**, tam gdzie te z przeglądarki: pigułka w prawym górnym rogu, cała wiadomość pod kursorem, lista pod dzwonkiem, a kliknięcie pokazuje okno Discorda. Pokazują się, gdy Discord jest otwarty, także zminimalizowany. Przełącznik jest w Ustawienia → Powiadomienia, a o czym Discord ma mówić, wybiera się w nim samym.

### Naprawione
- **Discord powtarzający „Update failed — retrying”** ([#191](https://github.com/Conrad3k/Kons-K1-Sovereign/issues/191)): każda aplikacja miała dysk równo 2 GB. Aktualizacja kładzie całą nową wersję, ponad 500 MB, obok starej, a na dysku, który z czasem się zapełnił, już się nie mieściła. Teraz dysk rośnie sam, przed startem aplikacji i w trakcie, najwyżej do 4 GB. Nic nie ginie i nie trzeba się logować od nowa.
- **Ustawienia → Aplikacje** pokazują wszystko, do czego aplikacja ma dostęp. Lista Discorda urywała się po drugim wierszu.

### Zmienione
- Tak samo rośnie każda sesja, która pamięta dane, także w przeglądarce. Większy dysk zajmuje na komputerze tylko tyle, ile naprawdę na nim zapisano.

### Warto wiedzieć
- Starsze K1 nie otworzy dysku, który urósł: po powrocie do 0.32.3 albo starszej aplikacja startuje jak nowa. Jej dane czekają nietknięte na nowsze K1.

### Technika
- Strefa widzi dysk 4 GB, system plików zaczyna od 2 GB i bierze następny, gdy wolne jest mniej niż 1 GB (256 MB dla programów, które nie instalują się same). Format skarbca się nie zmienia (ADR 0131). Nowy test zapełnia dysk strefy próbnej i po ponownym otwarciu czyta plik zza jego dawnego końca.
- Discord dostaje własną `libnotify` K1, tę samą co Przeglądarka, z trzema funkcjami, o które pyta dodatkowo Electron (ADR 0128).

## [0.32.3] — 2026-12-27

**More computers get online: USB Wi-Fi cards, the internet of an Android phone, and the Intel Wi-Fi of many laptops from 2013–2016. Older disks and Radeons too.**

### Added
- **USB Wi-Fi cards** from Atheros, Ralink, MediaTek and Realtek. K1 asks before it uses a new one, and prefers it to the built-in card. The common ones that first pretend to be a CD with Windows drivers are switched over by themselves.
- **Internet from an Android phone** over a USB cable: turn on USB tethering in the phone, connect it, click “Allow”.
- **Intel Wi-Fi 7260, 3160, 3168, the first 7265 and cards from before 2011:** K1 knew these cards but did not carry their files, so Wi-Fi never started. Now it does. The same goes for older Atheros, MediaTek and Realtek cards.
- **Radeon HD 7000, R7 and R9 200 and processors like Kaveri and Kabini:** full screen resolution, brightness and sleep. Fast graphics in the browser does not work on them yet, and Settings say so.
- **Older computers:** disks behind IDE controllers, mice and keyboards on USB 1.1, the keys of Sony, Eee PC, Xiaomi and Redmi laptops, Apple keyboards, more USB network adapters.

### Changed
- **Settings → Network** also lists a USB card K1 has no driver for, with its identifier, instead of showing nothing.
- Realtek wired cards get the maker's fixes; without them the 2.5 Gb/s ones could lose the connection.

### Not yet
- Internet from an iPhone over a cable, new Qualcomm and most Broadcom Wi-Fi cards, sound of the newest Intel laptops, NVIDIA cards. The new drivers come straight from Linux; K1 was not tried on this hardware yet, so reports from people who have it are welcome.

### Under the hood
- The kernel grew by about 3 MB and takes about 14 MB more memory (ADR 0130). A new QEMU test plugs in a phone, a card pretending to be a CD and a card without a driver, and starts K1 on a computer with an IDE disk and USB 1.1.

### Po polsku

**Więcej komputerów z internetem: karty Wi-Fi na USB, internet z telefonu z Androidem i Wi-Fi Intela w wielu laptopach z lat 2013–2016. Do tego starsze dyski i Radeony.**

Opis w K1: Internet na większej liczbie komputerów: karty Wi-Fi na USB, telefon z Androidem po kablu i Wi-Fi Intela w wielu laptopach z lat 2013–2016. Także starsze dyski i Radeony.

### Dodane
- **Karty Wi-Fi na USB** firm Atheros, Ralink, MediaTek i Realtek. K1 pyta, zanim użyje nowej, i woli ją od wbudowanej. Popularne karty, które najpierw udają płytę ze sterownikami dla Windowsa, przełącza sam.
- **Internet z telefonu z Androidem** po kablu USB: w telefonie „Tethering przez USB”, kabel, w K1 „Pozwól”.
- **Wi-Fi Intel 7260, 3160, 3168, pierwsze 7265 i karty sprzed 2011:** K1 znał te karty, ale nie miał ich plików, więc Wi-Fi nie ruszało. Teraz rusza. Tak samo starsze karty Atheros, MediaTek i Realtek.
- **Radeony HD 7000, R7 i R9 200 oraz procesory takie jak Kaveri i Kabini:** pełna rozdzielczość, jasność i sen. Szybka grafika w przeglądarce jeszcze na nich nie działa i Ustawienia to mówią.
- **Starsze komputery:** dyski za kontrolerami IDE, myszy i klawiatury na USB 1.1, klawisze laptopów Sony, Eee PC, Xiaomi i Redmi, klawiatury Apple, więcej przejściówek sieciowych na USB.

### Zmienione
- **Ustawienia → Sieć** pokazują też kartę USB, do której K1 nie ma sterownika, z jej identyfikatorem. Dotąd nie było tam nic.
- Karty przewodowe Realteka dostają poprawki producenta; bez nich te 2,5 Gb/s mogły gubić połączenie.

### Jeszcze nie
- Internet z iPhone'a po kablu, nowe karty Wi-Fi Qualcomm i większość Broadcom, dźwięk najnowszych laptopów Intela, karty NVIDIA. Nowe sterowniki są prosto z Linuksa; na tym sprzęcie K1 nie był jeszcze sprawdzony, więc głosy osób, które go mają, bardzo pomogą.

### Technika
- Jądro urosło o ok. 3 MB i zajmuje ok. 14 MB pamięci więcej (ADR 0130). Nowy test w QEMU wkłada telefon, kartę udającą płytę i kartę bez sterownika oraz uruchamia K1 na komputerze z dyskiem IDE i USB 1.1.

## [0.32.2] — 2026-12-27

**K1 gets along with more computers: power plans, batteries, the keys of many laptops, SD cards, older Wi-Fi and sound cards.**

### Added
- **SD cards** in a laptop's reader show in Files like a USB stick: open, copy both ways, eject. The installer never offers them as a disk.
- **Disks K1 could not see before:** eMMC memory of inexpensive laptops and NVMe disks behind Intel VMD.
- **Laptop drivers** for Lenovo, HP, Dell, Acer, MSI, Samsung, Huawei, LG and Fujitsu: the power plan now also sets their own mode (fans, power limits), and their Fn keys reach K1.
- **The sleep key** (Fn+F4 on a ThinkPad, Fn+F11 on a ROG Zephyrus) puts the computer to sleep.
- **The Store says where its apps come from:** K1's public repository on GitHub. Each app also says whether its code is open: LibreOffice is open source, Discord is not.
- **Older hardware:** Wi-Fi cards from Ralink, some from Broadcom and more from Realtek, sound chips from seven more makers, microphones of Ryzen laptops, touchpads of older Intel laptops, Aquantia network cards.

### Changed
- **Saving power on thin laptops:** many of their processors run at 1–2 GHz without turbo, and the saving plan made them crawl. There K1 now keeps turbo and stops at 2.4 GHz.

### Fixed
- The Balanced plan could not leave High performance on some older processors.
- A laptop that does not report its charger saved power even while charging. K1 now asks the battery, and knows USB-C chargers.
- When Intel RST hides the only disk, the installer says so and tells you what to change in the BIOS, also where it did not recognise this before.

### Not yet
- New Qualcomm and most Broadcom Wi-Fi cards, sound of the newest Intel laptops, speakers with Cirrus or TI amplifiers, NVIDIA cards. K1 was tried on three laptops; the drivers for the others come straight from Linux and wait for someone who has them.

### Under the hood
- What a plan sets lives in one file and is tested on the host against pretended computers (ADR 0129). A new QEMU test reads and writes an SD card.
- Two findings of the nightly fuzzing are closed (#184): a message checked in place was refused by the test program, and a 34-megapixel input was only slow.

### Po polsku

**K1 dogaduje się z większą liczbą komputerów: plany zasilania, baterie, klawisze wielu laptopów, karty SD, starsze karty Wi-Fi i dźwiękowe.**

Opis w K1: K1 działa na większej liczbie komputerów. Plany zasilania znają laptopy Lenovo, HP, Dell, Acer, MSI i innych, klawisz uśpienia usypia, a karty SD są w Plikach jak pendrive. Doszły dyski eMMC i dyski za Intel VMD oraz starsze karty Wi-Fi i dźwiękowe.

### Dodane
- **Karty SD** w czytniku laptopa są w Plikach jak pendrive: otwieranie, kopiowanie w obie strony, „Wysuń”. Instalator nigdy nie proponuje ich jako dysku.
- **Dyski, których K1 dotąd nie widział:** pamięć eMMC tanich laptopów i dyski NVMe za Intel VMD.
- **Sterowniki laptopów** Lenovo, HP, Dell, Acer, MSI, Samsung, Huawei, LG i Fujitsu: plan zasilania ustawia też ich własny tryb (wentylatory, limity mocy), a klawisze Fn docierają do K1.
- **Klawisz uśpienia** (Fn+F4 w ThinkPadzie, Fn+F11 w ROG Zephyrusie) usypia komputer.
- **Sklep mówi, skąd są aplikacje:** z publicznego repozytorium K1 na GitHubie. Przy każdej widać też, czy jej kod jest otwarty: LibreOffice jest open source, Discord nie.
- **Starszy sprzęt:** karty Wi-Fi Ralink, część kart Broadcom i więcej kart Realtek, układy dźwiękowe siedmiu kolejnych producentów, mikrofony laptopów z Ryzenem, gładziki starszych laptopów z Intelem, karty sieciowe Aquantia.

### Zmienione
- **Oszczędzanie na cienkich laptopach:** wiele ich procesorów ma bez turbo 1–2 GHz i plan oszczędny bardzo je spowalniał. Teraz K1 zostawia tam turbo i zatrzymuje się na 2,4 GHz.

### Naprawione
- Plan Zrównoważony na części starszych procesorów nie umiał wyjść z Wysokiej wydajności.
- Laptop, który nie mówi o zasilaczu, oszczędzał energię także przy ładowaniu. Teraz K1 pyta baterię, a do tego zna ładowarki USB-C.
- Gdy Intel RST ukrywa jedyny dysk, Instalator mówi o tym i podpowiada, co zmienić w BIOS-ie, także tam, gdzie dotąd tego nie rozpoznawał.

### Jeszcze nie
- Nowe karty Wi-Fi Qualcomma i większość kart Broadcoma, dźwięk najnowszych laptopów z Intelem, głośniki ze wzmacniaczami Cirrus albo TI, karty NVIDIA. K1 był sprawdzany na trzech laptopach; sterowniki pozostałych są prosto z Linuksa i czekają na kogoś, kto takie ma.

### Technika
- To, co ustawia plan, jest w jednym pliku i ma test na hoście na udawanych komputerach (ADR 0129). Nowy test w QEMU czyta i zapisuje kartę SD.
- Dwa znaleziska nocnego fuzzingu są zamknięte (#184): komunikat sprawdzany w miejscu odrzucał sam program testowy, a obraz 34 Mpx był tylko powolny.

## [0.32.1] — 2026-12-27

**Bluetooth and notifications on the Main branch: wireless keyboards, mice and headphones, and a bell for what is new.**

This is the newest Beta (0.32.0, with 0.31.5) on the Main branch, checked on laptops.

### Added
- **Bluetooth:** a keyboard, a mouse, headphones or a speaker connects without a cable. The sign on the top bar opens a small window with a switch and your devices: click one to connect or disconnect it, and see its battery when it tells it.
- **Settings → Bluetooth** finds devices nearby, pairs them and forgets them. A keyboard gets a number to type, headphones with a button a number to compare. Paired devices connect by themselves after the next start.
- **Sound moves to the headphones** as soon as they connect, with their own volume, and returns to the computer when they disconnect.
- **Notifications** show as a small pill at the top right. Point at it and it opens into a card with the text. It goes away after 8 seconds, but waits while the pointer is on it. A click takes you to the window it came from.
- **Pages in the Browser** can notify you when you allow them to in Firefox. K1 itself says which session a notification is from, in its own words and with the session's colour, so a page cannot pose as someone else.
- **The bell on the top bar** keeps the ones you have not closed. **Do not disturb** sends them there without showing them, and **Clear** empties the list. **Settings → Notifications** chooses what may show them; the Bank and Private sessions start switched off.
- **Drivers and firmware** for the Bluetooth cards of most laptops: Intel, Qualcomm (IdeaPad 110), Realtek and MediaTek (Zephyrus G14). Without a Bluetooth card nothing new shows up.

### Changed
- **“A new version of K1 is here”** is now a notification with “Install” and “Later”. It no longer covers the middle of the desktop.
- Nothing shows above a full-screen film or the password screen: it waits under the bell.
- **Fast graphics on a card K1 knows but cannot use yet** (new Intel cards with the `xe` driver, NVIDIA): Settings now say so instead of “no card”. In a laptop with two cards K1 asks the second one when the first cannot keep sessions apart.

### Fixed
- **Live broadcasts on YouTube** ended with an error. Their sound is AAC, and K1 could not decode it; now it can (#179).

### Not yet
- The microphone and the buttons of Bluetooth headphones, and a Bluetooth keyboard on the password screen: its key lies in your locked data, so type the password on the laptop's own keyboard.
- A page can notify you only while its session is open, and Firefox does not tell K1 which page it was. Discord and other apps from the Store cannot notify you yet.
- Fast graphics on NVIDIA and on Intel's `xe`: K1 has the place for them ready, the drivers themselves are not there.

### Under the hood
- The kernel only runs the Bluetooth radio. Everything a device says is read by a service of its own, in a sandbox that cannot open a connection, see your files or hear the microphone. Names, addresses and pairing numbers never reach the log (ADR 0127).
- For a notification the zone hands over a title and a text, nothing more. The zone's machine, the supervisor and the desktop each check them, and the text stays in the desktop's memory only (ADR 0128).
- Everything K1 knows about a family of graphics cards is in one table, and a script lists what a new family still lacks (ADR 0126).

### Po polsku

**Bluetooth i powiadomienia na gałęzi Głównej: klawiatury, myszy i słuchawki bez kabla oraz dzwonek, pod którym czeka to, co nowe.**

To najnowsza Beta (0.32.0, a z nią 0.31.5) na gałęzi Głównej, sprawdzona na laptopach.

Opis w K1: Bluetooth i powiadomienia. Klawiatury, myszy, słuchawki i głośniki łączą się bez kabla. Nowa wersja K1 i strony z Przeglądarki odzywają się w prawym górnym rogu, a lista czeka pod dzwonkiem. Transmisje na żywo z YouTube znów grają.

### Dodane
- **Bluetooth:** klawiatura, mysz, słuchawki albo głośnik łączą się bez kabla. Znak na górnym pasku otwiera okienko z przełącznikiem i sparowanymi urządzeniami: kliknięcie łączy albo rozłącza, a obok widać baterię, gdy urządzenie ją podaje.
- **Ustawienia → Bluetooth** znajduje urządzenia w pobliżu, paruje je i zapomina. Klawiatura dostaje numer do wpisania, słuchawki z przyciskiem numer do porównania. Po następnym starcie sparowane urządzenia łączą się same.
- **Dźwięk przechodzi do słuchawek**, gdy tylko się połączą, z własną głośnością, i wraca do komputera, gdy się rozłączą.
- **Powiadomienia** pokazują się jako mała pigułka w prawym górnym rogu. Pod kursorem rozwija się w kartę z treścią. Znika po 8 sekundach, ale czeka, póki jest na niej kursor. Kliknięcie prowadzi do okna, z którego przyszło.
- **Strony w Przeglądarce** mogą się odezwać, gdy pozwolisz im na to w Firefoksie. Z której sesji jest powiadomienie, mówi samo K1, własnymi słowami i kolorem sesji, więc strona nie poda się za kogoś innego.
- **Dzwonek na górnym pasku** trzyma te, których nie zamknięto. **Nie przeszkadzać** odsyła je tam bez pokazywania, a **Wyczyść** opróżnia listę. **Ustawienia → Powiadomienia** wybierają, co może je pokazywać; sesje Bank i Prywatna są na start wyłączone.
- **Sterowniki i pliki od producentów** dla kart Bluetooth większości laptopów: Intel, Qualcomm (IdeaPad 110), Realtek i MediaTek (Zephyrus G14). Bez karty Bluetooth nic nowego się nie pojawia.

### Zmienione
- **„Jest nowa wersja K1”** to teraz powiadomienie z „Zainstaluj” i „Później”. Nie zasłania już środka pulpitu.
- Nic nie pokazuje się nad filmem na pełnym ekranie ani nad ekranem hasła: czeka pod dzwonkiem.
- **Szybka grafika na karcie, którą K1 zna, ale jeszcze nie umie użyć** (nowe karty Intela ze sterownikiem `xe`, NVIDIA): Ustawienia mówią to wprost zamiast „brak karty”. W laptopie z dwiema kartami K1 pyta drugą, gdy pierwsza nie potrafi oddzielić sesji.

### Naprawione
- **Transmisje na żywo z YouTube** kończyły się błędem. Ich dźwięk to AAC, którego K1 nie umiał odczytać; teraz umie (#179).

### Jeszcze nie
- Mikrofon i przyciski słuchawek Bluetooth oraz klawiatura Bluetooth na ekranie hasła: jej klucz leży w zamkniętych danych, więc hasło wpisz na klawiaturze laptopa.
- Strona odzywa się tylko wtedy, gdy jej sesja jest otwarta, a Firefox nie mówi K1, która to strona. Discord i inne aplikacje ze Sklepu jeszcze nie mają powiadomień.
- Szybka grafika na NVIDII i na `xe` Intela: K1 ma na nie gotowe miejsce, samych sterowników jeszcze nie ma.

### Technika
- Jądro prowadzi tylko radio Bluetooth. Wszystko, co mówi urządzenie, czyta osobna usługa w klatce, która nie otworzy połączenia, nie widzi plików i nie słyszy mikrofonu. Nazwy, adresy i numery parowania nigdy nie trafiają do logu (ADR 0127).
- Strefa podaje do powiadomienia tytuł i treść, nic więcej. Sprawdzają je maszyna strefy, nadzorca i pulpit, a treść jest tylko w pamięci pulpitu (ADR 0128).
- Wszystko, co K1 wie o rodzinie kart graficznych, jest w jednej tabeli, a skrypt wypisuje, czego brakuje nowej rodzinie (ADR 0126).

## [0.32.0] — 2026-12-27

**Notifications: a new version of K1 and pages in the Browser speak up at the top right. Live broadcasts on YouTube play again.**

### Added
- **Notifications** show as a small pill at the top right. Point at it and it opens into a card with the text. It goes away after 8 seconds, but waits while the pointer is on it. A click takes you to the window it came from.
- **Pages in the Browser** can notify you when you allow them to in Firefox. K1 itself says which session a notification is from, in its own words and with the session's colour, so a page cannot pose as someone else.
- **The bell on the top bar** keeps the ones you have not closed; a dot says there is something new. **Do not disturb** sends them there without showing them, and **Clear** empties the list.
- **Settings → Notifications** chooses what may show them. The Bank and Private sessions start switched off.

### Changed
- **“A new version of K1 is here”** is now a notification too, with “Install” and “Later”. It no longer covers the middle of the desktop.
- Nothing shows above a full-screen film or the password screen: it waits under the bell.

### Fixed
- **Live broadcasts on YouTube** ended with an error. Their sound is AAC, and K1 could not decode it; now it can (#179).

### Not yet
- A page can notify you only while its session is open, and Firefox does not tell K1 which page it was.
- Notifications from Discord and other apps from the Store.

### Under the hood
- The zone hands over a title and a text, nothing more. The zone's machine, the supervisor and the desktop each check them, there is a limit on how many may come, and the text stays in the desktop's memory only: never on the disk, never in the log (ADR 0128).
- Firefox finds a small `libnotify` written for K1 instead of the usual service with D-Bus.
- Tidying up: the window about a new version is gone together with its code, and checking a text from outside lives in one place for names, the description of the screen and notifications.

### Po polsku

**Powiadomienia: nowa wersja K1 i strony z Przeglądarki odzywają się w prawym górnym rogu. Transmisje na żywo z YouTube znów grają.**

Opis w K1: Powiadomienia. Nowa wersja K1 i strony z Przeglądarki odzywają się w prawym górnym rogu, a lista czeka pod dzwonkiem. Ustawienia, sekcja Powiadomienia, wybierają, co może je pokazywać. Transmisje na żywo z YouTube znów grają.

### Dodane
- **Powiadomienia** pokazują się jako mała pigułka w prawym górnym rogu. Pod kursorem rozwija się w kartę z treścią. Znika po 8 sekundach, ale czeka, póki jest na niej kursor. Kliknięcie prowadzi do okna, z którego przyszło.
- **Strony w Przeglądarce** mogą się odezwać, gdy pozwolisz im na to w Firefoksie. Z której sesji jest powiadomienie, mówi samo K1, własnymi słowami i kolorem sesji, więc strona nie poda się za kogoś innego.
- **Dzwonek na górnym pasku** trzyma te, których nie zamknięto; kropka mówi, że jest coś nowego. **Nie przeszkadzać** odsyła je tam bez pokazywania, a **Wyczyść** opróżnia listę.
- **Ustawienia → Powiadomienia** wybierają, co może je pokazywać. Sesje Bank i Prywatna są na start wyłączone.

### Zmienione
- **„Jest nowa wersja K1”** to teraz też powiadomienie, z „Zainstaluj” i „Później”. Nie zasłania już środka pulpitu.
- Nic nie pokazuje się nad filmem na pełnym ekranie ani nad ekranem hasła: czeka pod dzwonkiem.

### Naprawione
- **Transmisje na żywo z YouTube** kończyły się błędem. Ich dźwięk to AAC, którego K1 nie umiał odczytać; teraz umie (#179).

### Jeszcze nie
- Strona odzywa się tylko wtedy, gdy jej sesja jest otwarta, a Firefox nie mówi K1, która to strona.
- Powiadomienia z Discorda i innych aplikacji ze Sklepu.

### Technika
- Strefa podaje tytuł i treść, nic więcej. Sprawdza je maszyna strefy, nadzorca i pulpit, liczba ma limit, a treść zostaje tylko w pamięci pulpitu: nigdy na dysku ani w logu (ADR 0128).
- Firefox znajduje małą bibliotekę `libnotify` napisaną dla K1 zamiast zwykłej usługi z D-Bus.
- Porządki: okienko o nowej wersji zniknęło razem ze swoim kodem, a tekst z zewnątrz sprawdza jedno miejsce — dla nazw, opisu ekranu i powiadomień.

## [0.31.5] — 2026-12-26

**Bluetooth: wireless keyboards, mice, headphones and speakers work in K1.**

### Added
- **Bluetooth:** a keyboard, a mouse, headphones or a speaker connects without a cable. The sign on the top bar opens a small window with a switch and your devices: click one to connect or disconnect it, and see its battery when it tells it.
- **Settings → Bluetooth** finds devices nearby, pairs them and forgets them. A keyboard gets a number to type, headphones with a button a number to compare. Paired devices connect by themselves after the next start.
- **Sound moves to the headphones** as soon as they connect, with their own volume, and returns to the computer when they disconnect.
- **Drivers and firmware** for the Bluetooth cards of most laptops: Intel, Qualcomm (IdeaPad 110), Realtek and MediaTek (Zephyrus G14). Without a Bluetooth card nothing new shows up.

### Changed
- **Fast graphics on a card K1 knows but cannot use yet** (new Intel cards with the `xe` driver, NVIDIA): Settings now say so instead of “no card”. In a laptop with two cards K1 asks the second one when the first cannot keep sessions apart.

### Not yet
- The microphone and the buttons of Bluetooth headphones, and a Bluetooth keyboard on the password screen: its key lies in your locked data, so type the password on the laptop's own keyboard.
- Fast graphics on NVIDIA and on Intel's `xe`: K1 has the place for them ready, the drivers themselves are not there.

### Under the hood
- The kernel only runs the radio. Everything a device says is read by a service of its own, in a sandbox that cannot open a connection, see your files or hear the microphone. Only the device you point at in Settings can pair; names, addresses and pairing numbers never reach the log (ADR 0127).
- Everything K1 knows about a family of graphics cards is in one table, and a script lists what a new family still lacks (ADR 0126).
- A new test plays a whole Bluetooth card with a keyboard, a mouse and headphones around it.

### Po polsku

**Bluetooth: w K1 działają klawiatury, myszy, słuchawki i głośniki bez kabla.**

Opis w K1: Bluetooth. Klawiatury, myszy, słuchawki i głośniki łączą się bez kabla. Znak na górnym pasku pokazuje urządzenia i włącza radio, a parowanie jest w Ustawieniach. Dźwięk sam przechodzi do słuchawek i wraca po ich rozłączeniu.

### Dodane
- **Bluetooth:** klawiatura, mysz, słuchawki albo głośnik łączą się bez kabla. Znak na górnym pasku otwiera okienko z przełącznikiem i sparowanymi urządzeniami: kliknięcie łączy albo rozłącza, a obok widać baterię, gdy urządzenie ją podaje.
- **Ustawienia → Bluetooth** znajduje urządzenia w pobliżu, paruje je i zapomina. Klawiatura dostaje numer do wpisania, słuchawki z przyciskiem numer do porównania. Po następnym starcie sparowane urządzenia łączą się same.
- **Dźwięk przechodzi do słuchawek**, gdy tylko się połączą, z własną głośnością, i wraca do komputera, gdy się rozłączą.
- **Sterowniki i pliki od producentów** dla kart Bluetooth większości laptopów: Intel, Qualcomm (IdeaPad 110), Realtek i MediaTek (Zephyrus G14). Bez karty Bluetooth nic nowego się nie pojawia.

### Zmienione
- **Szybka grafika na karcie, którą K1 zna, ale jeszcze nie umie użyć** (nowe karty Intela ze sterownikiem `xe`, NVIDIA): Ustawienia mówią to wprost zamiast „brak karty”. W laptopie z dwiema kartami K1 pyta drugą, gdy pierwsza nie potrafi oddzielić sesji.

### Jeszcze nie
- Mikrofon i przyciski słuchawek Bluetooth oraz klawiatura Bluetooth na ekranie hasła: jej klucz leży w zamkniętych danych, więc hasło wpisz na klawiaturze laptopa.
- Szybka grafika na NVIDII i na `xe` Intela: K1 ma na nie gotowe miejsce, samych sterowników jeszcze nie ma.

### Technika
- Jądro prowadzi tylko radio. Wszystko, co mówi urządzenie, czyta osobna usługa w klatce, która nie otworzy połączenia, nie widzi plików i nie słyszy mikrofonu. Paruje się tylko urządzenie wskazane w Ustawieniach; nazwy, adresy i numery parowania nigdy nie trafiają do logu (ADR 0127).
- Wszystko, co K1 wie o rodzinie kart graficznych, jest w jednej tabeli, a skrypt wypisuje, czego brakuje nowej rodzinie (ADR 0126).
- Nowy test udaje całą kartę Bluetooth, a wokół niej klawiaturę, mysz i słuchawki.

## [0.31.1] — 2026-12-26

**K1 is harder to break into, Notes and browser sessions show Chinese, Japanese, Korean and emoji, and Browser settings have room again.**

This is the newest Beta (0.31.0) on the Main branch, checked on laptops.

### Added
- **Chinese, Japanese, Korean and emoji:** Notes, Files, Viewer and every other K1 window show them, and so do pages in the browser and apps from the Store. Until now you saw empty boxes or question marks. Pictures of flags and combined emoji come in the browser; K1 windows show them as separate signs.
- **A new USB network card asks first**, the same as a new keyboard does. A stick that only pretends to be storage can no longer become your way to the internet without a word. Cards connected at the start work right away.
- **The welcome screen also appears when you start K1 from the ISO in a virtual machine**, so you choose your language there right away.
- **VirtualBox:** sound works with the card every new machine gets, and so does the network in machines of the type “Other”.

### Changed
- **Settings → Browser** has a tab for each session: General, Bank and Private. Every switch has its own line with a short explanation.
- **Sleep with a password:** before the computer falls asleep, the key to your data leaves its memory. It comes back when you type the password, so a stolen sleeping laptop does not give your files away. Open windows stay where they were.
- **Bank, Private and apps from the Store see only the internet**, no longer your router. The General session still opens the router's page.
- **Wi-Fi rests while the cable works** and comes back a few seconds after you unplug it. If you turn Wi-Fi on yourself, it stays on.
- **A browser that cannot start says why.** From the ISO: the browser is not on it, you need the USB image or an installed K1. In a virtual machine: where to turn virtualization on, instead of advice about the BIOS.
- **Big windows** (Resources, Music) no longer open partly under the bottom bar at 1280 × 800.

### Fixed
- **Discord's welcome window** with the logo opens in the middle of the screen, not in the corner.
- **A session left open while the computer changed networks**, for example from the cable to Wi-Fi, could not find any new page until you closed it. Now it goes on by itself.

### Security
- **Wi-Fi:** K1 uses protected management frames when the router has them, so a stranger cannot disconnect you with a forged one.
- **Processor fixes:** K1 brings the newest microcode for home Intel processors itself. Older laptops get fixes their BIOS never will. AMD processors had this before.
- **The first bytes of every connection and the answers of DNS** are read by a small process of its own, one for each session, without access to the session's memory, disk or window. Pages load as fast as before.
- **The most trusted part of K1** no longer reads anything K1 did not write, such as partitions of other systems or boot entries. A separate process does it, one for each question.
- **The clock** from the internet is compared with the time of a secure server, so nobody on the way can move it far.
- **K1 is silent on the network:** a try to connect to it gets no answer at all.
- **Release images** no longer have a serial port. A stolen laptop has one way in less.

### Under the hood
- K1 can carry small kernel patches of its own (two today). A patch never holds back a new kernel: when it does not fit, the build leaves it out and the robot reports it.
- The key that signs releases is given only to builds of Main and Beta. Test builds of pull requests use a key made for that one run.
- Every night, each of the 52 parsers in K1 gets five minutes of broken data.
- The ISO is about 64 MB, 10 MB more, because of the new characters and microcode.
- Tidying up: drawing text has a module of its own, the zone's VMM lost two parsers, and a search of the whole code found no unused functions.

### Po polsku

**K1 trudniej złamać, Notatki i sesje przeglądarki pokazują pismo chińskie, japońskie, koreańskie i emoji, a ustawienia Przeglądarki znów się mieszczą.**

To najnowsza Beta (0.31.0) na gałęzi Głównej, sprawdzona na laptopach.

Opis w K1: Notatki, Pliki i strony pokazują pismo chińskie, japońskie i koreańskie oraz emoji. Ustawienia Przeglądarki mają zakładki. Klucz do danych znika z pamięci na czas snu, nowa karta sieciowa z USB pyta o zgodę, a Bank i Prywatna widzą sam internet, bez routera. Do tego dużo zabezpieczeń, których nie widać.

### Dodane
- **Pismo chińskie, japońskie i koreańskie oraz emoji:** pokazują je Notatki, Pliki, Podgląd i każde inne okno K1, a także strony w przeglądarce i aplikacje ze Sklepu. Dotąd były tam puste kratki albo znaki zapytania. Flagi i emoji złożone z kilku znaków przeglądarka rysuje w całości, a okna K1 jako osobne znaki.
- **Nowa karta sieciowa z USB najpierw pyta**, tak jak nowa klawiatura. Pendrive, który tylko udaje pendrive, nie stanie się po cichu drogą do internetu. Karty podłączone przy starcie działają od razu.
- **Ekran powitalny pojawia się też, gdy uruchomisz K1 z ISO w maszynie wirtualnej**, więc język wybierasz tam od razu.
- **VirtualBox:** dźwięk działa na karcie, którą dostaje każda nowa maszyna, a w maszynach typu „Other” działa też sieć.

### Zmienione
- **Ustawienia → Przeglądarka** mają zakładkę dla każdej sesji: Ogólna, Bank i Prywatna. Każdy przełącznik ma swój wiersz z krótkim wyjaśnieniem.
- **Uśpienie z hasłem:** zanim komputer zaśnie, klucz do danych znika z pamięci. Wraca, gdy wpiszesz hasło, więc skradziony uśpiony laptop nie odda plików. Otwarte okna zostają na swoich miejscach.
- **Bank, Prywatna i aplikacje ze Sklepu widzą tylko internet**, a routera już nie. Strona routera otwiera się dalej w sesji Ogólnej.
- **Wi-Fi odpoczywa, gdy działa kabel**, i wraca kilka sekund po jego wyjęciu. Włączone ręcznie zostaje włączone.
- **Przeglądarka, która nie może ruszyć, mówi dlaczego.** Z ISO: nie ma jej na płycie, potrzebny jest obraz na pendrive'a albo zainstalowany K1. W maszynie wirtualnej: gdzie włączyć wirtualizację, zamiast rady o BIOS-ie.
- **Duże okna** (Zasoby, Muzyka) przy 1280 × 800 nie otwierają się już częściowo pod dolnym paskiem.

### Naprawione
- **Okno powitalne Discorda** z logo otwiera się na środku ekranu, a nie w rogu.
- **Sesja otwarta podczas zmiany sieci**, na przykład z kabla na Wi-Fi, nie znajdowała żadnej nowej strony, dopóki się jej nie zamknęło. Teraz działa dalej sama.

### Bezpieczeństwo
- **Wi-Fi:** gdy router ma ochronę ramek zarządzających, K1 z niej korzysta, więc nikt obcy nie rozłączy Cię podrobioną ramką.
- **Poprawki procesora:** K1 sam przynosi najnowszy mikrokod domowych procesorów Intela. Starsze laptopy dostają poprawki, których nie dostaną już z BIOS-em. Procesory AMD miały to wcześniej.
- **Pierwsze bajty każdego połączenia i odpowiedzi DNS** czyta mały osobny proces, jeden na sesję, bez dostępu do jej pamięci, dysku i okna. Strony wczytują się tak samo szybko.
- **Najbardziej zaufana część K1** nie czyta już niczego, czego K1 nie zapisał, na przykład partycji innych systemów albo wpisów startowych. Robi to osobny proces, nowy na każde pytanie.
- **Zegar** z internetu jest porównywany z czasem bezpiecznego serwera, więc nikt po drodze nie przestawi go daleko.
- **K1 milczy w sieci:** próba połączenia się z nim nie dostaje żadnej odpowiedzi.
- **Obrazy wydań** nie mają już portu szeregowego. Skradziony laptop ma o jedną drogę do środka mniej.

### Pod spodem
- K1 może mieć własne małe łatki jądra (dziś dwie). Łatka nigdy nie wstrzyma nowego jądra: gdy nie pasuje, budowa ją pomija, a robot to zgłasza.
- Klucz, który podpisuje wydania, dostają tylko budowy Głównej i Bety. Budowy testowe PR-ów mają klucz na jeden przebieg.
- Co noc każdy z 52 parserów K1 dostaje pięć minut zepsutych danych.
- ISO ma ok. 64 MB, o 10 MB więcej, przez nowe znaki i mikrokod.
- Porządki: rysowanie tekstu ma własny moduł, z VMM-a strefy zniknęły dwa parsery, a przegląd całego kodu nie znalazł nieużywanych funkcji.


## [0.31.0] BETA — 2026-12-26

**Beta release: K1 is harder to break into, Notes and browser sessions show Chinese, Japanese, Korean and emoji, and Browser settings have room again.**

### Added
- **Chinese, Japanese, Korean and emoji:** Notes, Files, Viewer and every other K1 window show them, and so do pages in the browser and apps from the Store. Until now you saw empty boxes or question marks. Pictures of flags and combined emoji come in the browser; K1 windows show them as separate signs.
- **A new USB network card asks first**, the same as a new keyboard does. A stick that only pretends to be storage can no longer become your way to the internet without a word. Cards connected at the start work right away.
- **The welcome screen also appears when you start K1 from the ISO in a virtual machine**, so you choose your language there right away.
- **VirtualBox:** sound works with the card every new machine gets, and so does the network in machines of the type “Other”.

### Changed
- **Settings → Browser** has a tab for each session: General, Bank and Private. Every switch has its own line with a short explanation.
- **Sleep with a password:** before the computer falls asleep, the key to your data leaves its memory. It comes back when you type the password, so a stolen sleeping laptop does not give your files away. Open windows stay where they were.
- **Bank, Private and apps from the Store see only the internet**, no longer your router. The General session still opens the router's page.
- **Wi-Fi rests while the cable works** and comes back a few seconds after you unplug it. If you turn Wi-Fi on yourself, it stays on.
- **A browser that cannot start says why.** From the ISO: the browser is not on it, you need the USB image or an installed K1. In a virtual machine: where to turn virtualization on, instead of advice about the BIOS.
- **Big windows** (Resources, Music) no longer open partly under the bottom bar at 1280 × 800.

### Fixed
- **Discord's welcome window** with the logo opens in the middle of the screen, not in the corner.
- **A session left open while the computer changed networks**, for example from the cable to Wi-Fi, could not find any new page until you closed it. Now it goes on by itself.

### Security
- **Wi-Fi:** K1 uses protected management frames when the router has them, so a stranger cannot disconnect you with a forged one.
- **Processor fixes:** K1 brings the newest microcode for home Intel processors itself. Older laptops get fixes their BIOS never will. AMD processors had this before.
- **The first bytes of every connection and the answers of DNS** are read by a small process of its own, one for each session, without access to the session's memory, disk or window. Pages load as fast as before.
- **The most trusted part of K1** no longer reads anything K1 did not write, such as partitions of other systems or boot entries. A separate process does it, one for each question.
- **The clock** from the internet is compared with the time of a secure server, so nobody on the way can move it far.
- **K1 is silent on the network:** a try to connect to it gets no answer at all.
- **Release images** no longer have a serial port. A stolen laptop has one way in less.

### Under the hood
- K1 can carry small kernel patches of its own (two today). A patch never holds back a new kernel: when it does not fit, the build leaves it out and the robot reports it.
- The key that signs releases is given only to builds of Main and Beta. Test builds of pull requests use a key made for that one run.
- Every night, each of the 52 parsers in K1 gets five minutes of broken data.
- The ISO is about 64 MB, 10 MB more, because of the new characters and microcode.
- Tidying up: drawing text has a module of its own, the zone's VMM lost two parsers, and a search of the whole code found no unused functions.

### Po polsku

**Wydanie Beta: K1 trudniej złamać, Notatki i sesje przeglądarki pokazują pismo chińskie, japońskie, koreańskie i emoji, a ustawienia Przeglądarki znów się mieszczą.**

Opis w K1: Notatki, Pliki i strony pokazują pismo chińskie, japońskie i koreańskie oraz emoji. Ustawienia Przeglądarki mają zakładki. Klucz do danych znika z pamięci na czas snu, nowa karta sieciowa z USB pyta o zgodę, a Bank i Prywatna widzą sam internet, bez routera. Do tego dużo zabezpieczeń, których nie widać.

### Dodane
- **Pismo chińskie, japońskie i koreańskie oraz emoji:** pokazują je Notatki, Pliki, Podgląd i każde inne okno K1, a także strony w przeglądarce i aplikacje ze Sklepu. Dotąd były tam puste kratki albo znaki zapytania. Flagi i emoji złożone z kilku znaków przeglądarka rysuje w całości, a okna K1 jako osobne znaki.
- **Nowa karta sieciowa z USB najpierw pyta**, tak jak nowa klawiatura. Pendrive, który tylko udaje pendrive, nie stanie się po cichu drogą do internetu. Karty podłączone przy starcie działają od razu.
- **Ekran powitalny pojawia się też, gdy uruchomisz K1 z ISO w maszynie wirtualnej**, więc język wybierasz tam od razu.
- **VirtualBox:** dźwięk działa na karcie, którą dostaje każda nowa maszyna, a w maszynach typu „Other” działa też sieć.

### Zmienione
- **Ustawienia → Przeglądarka** mają zakładkę dla każdej sesji: Ogólna, Bank i Prywatna. Każdy przełącznik ma swój wiersz z krótkim wyjaśnieniem.
- **Uśpienie z hasłem:** zanim komputer zaśnie, klucz do danych znika z pamięci. Wraca, gdy wpiszesz hasło, więc skradziony uśpiony laptop nie odda plików. Otwarte okna zostają na swoich miejscach.
- **Bank, Prywatna i aplikacje ze Sklepu widzą tylko internet**, a routera już nie. Strona routera otwiera się dalej w sesji Ogólnej.
- **Wi-Fi odpoczywa, gdy działa kabel**, i wraca kilka sekund po jego wyjęciu. Włączone ręcznie zostaje włączone.
- **Przeglądarka, która nie może ruszyć, mówi dlaczego.** Z ISO: nie ma jej na płycie, potrzebny jest obraz na pendrive'a albo zainstalowany K1. W maszynie wirtualnej: gdzie włączyć wirtualizację, zamiast rady o BIOS-ie.
- **Duże okna** (Zasoby, Muzyka) przy 1280 × 800 nie otwierają się już częściowo pod dolnym paskiem.

### Naprawione
- **Okno powitalne Discorda** z logo otwiera się na środku ekranu, a nie w rogu.
- **Sesja otwarta podczas zmiany sieci**, na przykład z kabla na Wi-Fi, nie znajdowała żadnej nowej strony, dopóki się jej nie zamknęło. Teraz działa dalej sama.

### Bezpieczeństwo
- **Wi-Fi:** gdy router ma ochronę ramek zarządzających, K1 z niej korzysta, więc nikt obcy nie rozłączy Cię podrobioną ramką.
- **Poprawki procesora:** K1 sam przynosi najnowszy mikrokod domowych procesorów Intela. Starsze laptopy dostają poprawki, których nie dostaną już z BIOS-em. Procesory AMD miały to wcześniej.
- **Pierwsze bajty każdego połączenia i odpowiedzi DNS** czyta mały osobny proces, jeden na sesję, bez dostępu do jej pamięci, dysku i okna. Strony wczytują się tak samo szybko.
- **Najbardziej zaufana część K1** nie czyta już niczego, czego K1 nie zapisał, na przykład partycji innych systemów albo wpisów startowych. Robi to osobny proces, nowy na każde pytanie.
- **Zegar** z internetu jest porównywany z czasem bezpiecznego serwera, więc nikt po drodze nie przestawi go daleko.
- **K1 milczy w sieci:** próba połączenia się z nim nie dostaje żadnej odpowiedzi.
- **Obrazy wydań** nie mają już portu szeregowego. Skradziony laptop ma o jedną drogę do środka mniej.

### Pod spodem
- K1 może mieć własne małe łatki jądra (dziś dwie). Łatka nigdy nie wstrzyma nowego jądra: gdy nie pasuje, budowa ją pomija, a robot to zgłasza.
- Klucz, który podpisuje wydania, dostają tylko budowy Głównej i Bety. Budowy testowe PR-ów mają klucz na jeden przebieg.
- Co noc każdy z 52 parserów K1 dostaje pięć minut zepsutych danych.
- ISO ma ok. 64 MB, o 10 MB więcej, przez nowe znaki i mikrokod.
- Porządki: rysowanie tekstu ma własny moduł, z VMM-a strefy zniknęły dwa parsery, a przegląd całego kodu nie znalazł nieużywanych funkcji.


## [0.30.3] — 2026-12-26

**Discord updates itself again, animated WebP pictures open, and K1 fits small screens and more virtual machines.**

This is the newest Beta (0.30.2) on the Main branch, checked on laptops. It is the result of a night of trying to break K1.

### Fixed
- **Discord after a longer break** ([#168](https://github.com/Conrad3k/Kons-K1-Sovereign/issues/168)): Discord downloaded its new version, started it and quit the old one. K1 took that for the end of the app and closed the session, so the next start began the same update again. Now the session stays open, and the new version starts in it.
- **WebP pictures:** animated ones (stickers, for example) and lossless ones with a color profile or photo data opened as “damaged”. Now they open; an animation shows its first frame.
- **Virtual machines with a USB tablet:** virt-manager and some VirtualBox setups give K1 a tablet in place of a mouse, and the pointer did not move. Now it does, and there is no need to capture it.
- **Small screens:** at 1280 × 800 with the interface at 125%, and at 800 × 600, Viewer and Music did not open at all. Now they fit between the bars, and so does Files. On screens under 1280 × 800, 1366 × 768 laptops included, a new window no longer opens partly under the bottom bar or past the right edge.
- **Computers with a dead clock battery:** they start with a date from years ago, and K1 corrects it from the internet. A browser opened before that kept the old date and refused every secure page. Now open sessions get the right time as well.
- **Songs with a large cover** (over 1 MB, common in hi-res files): Music listed them without a length or a title until you played them. Now both are there at once. ADPCM WAV recordings show their real length.
- **Deep folders in Files:** a folder more than 16 levels down on a USB stick did not open, without a word why. Now Files goes 32 levels down, and a long path always shows the folder you are in.
- **Sound at the start of Discord on a slow computer:** Discord waits for its sound server up to 40 seconds, up from 10. Without the server it crashed.

### Added
- **Page Up, Page Down, Home and End** move along the list in Files and in the file picker.

### Under the hood
- The manual gives the real size of the ISO, about 55 MB.
- New tests: an app that restarts itself after an update, the tablet of a virtual machine, every K1 window on small screens, and a session whose computer gets its time from the internet late.

### Po polsku

**Discord znów sam się aktualizuje, animowane obrazy WebP się otwierają, a K1 mieści się na małych ekranach i działa w większej liczbie maszyn wirtualnych.**

To najnowsza Beta (0.30.2) na gałęzi Głównej, sprawdzona na laptopach. Jest wynikiem nocy, w której K1 był celowo psuty na różne sposoby.

Opis w K1: Discord po dłuższej przerwie znów sam się aktualizuje, zamiast zamykać się w kółko. Otwierają się animowane obrazy WebP i naklejki. Okna mieszczą się na małych ekranach, a kursor działa też w maszynach wirtualnych, które mają tablet USB zamiast myszy.

### Naprawione
- **Discord po dłuższej przerwie** ([#168](https://github.com/Conrad3k/Kons-K1-Sovereign/issues/168)): Discord pobierał nową wersję, uruchamiał ją i kończył starą. K1 brał to za koniec aplikacji i zamykał sesję, więc następny start zaczynał tę samą aktualizację od nowa. Teraz sesja trwa, a nowa wersja uruchamia się w niej.
- **Obrazy WebP:** animowane (na przykład naklejki) i bezstratne z profilem kolorów albo danymi zdjęcia otwierały się jako „uszkodzone”. Teraz się otwierają; animacja pokazuje swoją pierwszą klatkę.
- **Maszyny wirtualne z tabletem USB:** virt-manager i część ustawień VirtualBoksa dają K1 tablet zamiast myszy, a kursor się wtedy nie ruszał. Teraz się rusza i nie trzeba go „łapać”.
- **Małe ekrany:** przy 1280 × 800 i skali 125% oraz przy 800 × 600 Podgląd i Muzyka w ogóle się nie otwierały. Teraz mieszczą się między paskami, a Pliki razem z nimi. Na ekranach mniejszych niż 1280 × 800, także w laptopach 1366 × 768, nowe okno nie otwiera się już częściowo pod dolnym paskiem ani za prawą krawędzią.
- **Komputery z rozładowaną baterią zegara:** startują z datą sprzed lat, a K1 poprawia ją z internetu. Przeglądarka otwarta wcześniej zostawała ze starą datą i odrzucała każdą bezpieczną stronę. Teraz właściwą godzinę dostają też otwarte sesje.
- **Utwory z dużą okładką** (ponad 1 MB, częste w plikach hi-res): Muzyka pokazywała je bez długości albo tytułu, dopóki się ich nie włączyło. Teraz widać je od razu. Nagrania WAV w ADPCM mają swoją prawdziwą długość.
- **Głębokie foldery w Plikach:** folder ponad 16 poziomów w głąb pendrive'a nie otwierał się i nic nie mówiło dlaczego. Teraz Pliki wchodzą 32 poziomy w głąb, a długa ścieżka zawsze pokazuje folder, w którym jesteś.
- **Dźwięk przy starcie Discorda na wolnym komputerze:** Discord czeka na swój serwer dźwięku do 40 sekund zamiast 10. Bez niego się wywracał.

### Dodane
- **Page Up, Page Down, Home i End** przesuwają się po liście w Plikach i w oknie wyboru pliku.

### Pod spodem
- Instrukcja podaje prawdziwy rozmiar ISO, ok. 55 MB.
- Nowe testy: aplikacja, która po aktualizacji uruchamia się od nowa, tablet maszyny wirtualnej, każde okno K1 na małych ekranach i sesja otwarta, zanim komputer poznał godzinę z internetu.


## [0.30.2] BETA — 2026-12-26

**Beta release: Discord updates itself again, animated WebP pictures open, and the pointer works in more virtual machines.**

This release is the result of a night of trying to break K1. The faults found on the way are fixed below.

### Fixed
- **Discord after a longer break** ([#168](https://github.com/Conrad3k/Kons-K1-Sovereign/issues/168)): Discord downloaded its new version, started it and quit the old one. K1 took that for the end of the app and closed the session, so the next start began the same update again. Now the session stays open, and the new version starts in it.
- **WebP pictures:** animated ones (stickers, for example) and lossless ones with a color profile or photo data opened as “damaged”. Now they open; an animation shows its first frame.
- **Virtual machines with a USB tablet:** virt-manager and some VirtualBox setups give K1 a tablet in place of a mouse, and the pointer did not move. Now it does, and there is no need to capture it.
- **Songs with a large cover** (over 1 MB, common in hi-res files): Music listed them without a length or a title until you played them. Now both are there at once.
- **Computers with a dead clock battery:** they start with a date from years ago, and K1 corrects it from the internet. A browser opened before that kept the old date and refused every secure page. Now open sessions get the right time as well.
- **Small screens:** at 1280 × 800 with the interface at 125%, and at 800 × 600, Viewer and Music did not open at all. Now they fit between the bars, and so does Files. On screens under 1280 × 800, 1366 × 768 laptops included, a new window no longer opens partly under the bottom bar or past the right edge.
- **Deep folders in Files:** a folder more than 16 levels down on a USB stick did not open, without a word why. Now Files goes 32 levels down, and a long path always shows the folder you are in.
- **Length of ADPCM WAV recordings:** Music showed a wrong time for them.
- **Sound at the start of Discord on a slow computer:** Discord waits for its sound server up to 40 seconds, up from 10. Without the server it crashed.

### Added
- **Page Up, Page Down, Home and End** move along the list in Files and in the file picker.

### Under the hood
- The manual gave the wrong size of the ISO. It is about 55 MB.
- New tests: an app that restarts itself after an update, the tablet of a virtual machine, every K1 window on small screens, and a session whose computer gets its time from the internet late.

### Po polsku

**Wydanie Beta: Discord znów sam się aktualizuje, animowane obrazy WebP się otwierają, a kursor działa w większej liczbie maszyn wirtualnych.**

To wydanie jest wynikiem nocy, w której K1 był celowo psuty na różne sposoby. Znalezione przy tym błędy są naprawione niżej.

Opis w K1: Discord po dłuższej przerwie znów sam się aktualizuje, zamiast zamykać się w kółko. Otwierają się animowane obrazy WebP i naklejki. Kursor działa też w maszynach wirtualnych, które mają tablet USB zamiast myszy.

### Naprawione
- **Discord po dłuższej przerwie** ([#168](https://github.com/Conrad3k/Kons-K1-Sovereign/issues/168)): Discord pobierał nową wersję, uruchamiał ją i kończył starą. K1 brał to za koniec aplikacji i zamykał sesję, więc następny start zaczynał tę samą aktualizację od nowa. Teraz sesja trwa, a nowa wersja uruchamia się w niej.
- **Obrazy WebP:** animowane (na przykład naklejki) i bezstratne z profilem kolorów albo danymi zdjęcia otwierały się jako „uszkodzone”. Teraz się otwierają; animacja pokazuje swoją pierwszą klatkę.
- **Maszyny wirtualne z tabletem USB:** virt-manager i część ustawień VirtualBoksa dają K1 tablet zamiast myszy, a kursor się wtedy nie ruszał. Teraz się rusza i nie trzeba go „łapać”.
- **Utwory z dużą okładką** (ponad 1 MB, częste w plikach hi-res): Muzyka pokazywała je bez długości albo tytułu, dopóki się ich nie włączyło. Teraz widać je od razu.
- **Komputery z rozładowaną baterią zegara:** startują z datą sprzed lat, a K1 poprawia ją z internetu. Przeglądarka otwarta wcześniej zostawała ze starą datą i odrzucała każdą bezpieczną stronę. Teraz właściwą godzinę dostają też otwarte sesje.
- **Małe ekrany:** przy 1280 × 800 i skali 125% oraz przy 800 × 600 Podgląd i Muzyka w ogóle się nie otwierały. Teraz mieszczą się między paskami, a Pliki razem z nimi. Na ekranach mniejszych niż 1280 × 800, także w laptopach 1366 × 768, nowe okno nie otwiera się już częściowo pod dolnym paskiem ani za prawą krawędzią.
- **Głębokie foldery w Plikach:** folder ponad 16 poziomów w głąb pendrive'a nie otwierał się i nic nie mówiło dlaczego. Teraz Pliki wchodzą 32 poziomy w głąb, a długa ścieżka zawsze pokazuje folder, w którym jesteś.
- **Długość nagrań WAV w ADPCM:** Muzyka pokazywała dla nich zły czas.
- **Dźwięk przy starcie Discorda na wolnym komputerze:** Discord czeka na swój serwer dźwięku do 40 sekund zamiast 10. Bez niego się wywracał.

### Dodane
- **Page Up, Page Down, Home i End** przesuwają się po liście w Plikach i w oknie wyboru pliku.

### Pod spodem
- Instrukcja podawała zły rozmiar ISO. Ma ok. 55 MB.
- Nowe testy: aplikacja, która po aktualizacji uruchamia się od nowa, tablet maszyny wirtualnej, każde okno K1 na małych ekranach i sesja otwarta, zanim komputer poznał godzinę z internetu.


## [0.30.1] — 2026-12-26

**A touchpad that zooms and swipes, USB sticks that open and save, sharper photos, music above 48 kHz, and calmer windows.**

This is the newest Beta (0.30.0) on the Main branch, checked on laptops, with a faster touchpad.

**Touchpad:** spread or pinch two fingers to zoom a web page, a document in LibreOffice or a photo. Scrolling glides on for a moment after you lift your fingers. Three fingers up show all windows, down the desktop, sideways the next window. **USB sticks** appear under their own names, up to four at once. K1 now reads exFAT and NTFS too, opens files straight from the stick, and saves to FAT and exFAT sticks; NTFS stays read-only. **Lock** no longer closes anything: the password screen slides down like a curtain, and your windows are there when you come back. **Windows** open, close and minimize with a light motion, and the browser starts at its final size right away. **Photos** stay sharp when you zoom in, down to their own pixels. **Notes** opens older Polish texts and files up to 1 MB. **Music** plays files up to 192 kHz without resampling, in wired headphones.

### Added
- **Touchpad gestures:** pinch to zoom, momentum scrolling and three-finger swipes. Settings → Mouse → Touchpad has its own speed (Slow, Medium, Fast) and a switch for each of them. After the update the touchpad keeps the speed you chose for the mouse.
- **USB sticks:** names, up to four at once, exFAT and NTFS. Photos, music and notes open straight from the stick, with the next ones from the same folder. A document or a film opens in its app as a copy.
- **Saving to USB sticks** (FAT16, FAT32, exFAT): copy from Files, new folder, rename, delete. **Eject** ends the work with the stick.
- **Dropping a file on a window** of Notes, Viewer or Music opens it there. The label by the pointer says what will happen.
- **Thumbnails of documents** (ODT, ODS, ODP, ODG, DOCX, XLSX, PPTX) that carry a picture of themselves. Others keep their icon.
- **Log out** closes all programs and locks the data, as Lock did before.
- **Music above 48 kHz:** 88.2, 96, 176.4 and 192 kHz files reach the sound card as they are, in wired headphones, with the equalizer flat and Kons Spatial Audio off. When a track plays lower, Music shows, for example, “96 → 48 kHz”; point at it to see why.

### Changed
- **Lock keeps your windows open.** The password screen slides over the running desktop, without a moment of black.
- **Opening windows:** a light motion for K1 programs and sessions. A session closed as maximized opens maximized. The screen shown while an app starts is new, and says what is happening.
- **Zooming in Viewer:** with the mouse wheel or two fingers, at the pointer. The part in view is read again from the file at full resolution.
- **Notes** opens Windows-1250, ISO 8859-2 and UTF-16 texts and always saves UTF-8. The limit is 1 MB, up from 16 KB.

### Fixed
- **Touchpad speed:** in 0.30.0 BETA the pointer was slower than before, and Fast felt like Medium. All three speeds are higher now.
- **Sound after a short gap:** when a busy computer left the sound card without data, K1 dropped the next 21 ms of sound. Now it plays them.
- **Music on battery:** the player redrew its whole window without a break while a track played. Now it does so four times a second.

### Under the hood
- Decisions: ADR 0113–0118. exFAT and NTFS are read by K1's own code, inside the same sandbox as before; the kernel has no driver for them. Saving is the job of a separate program (`pisarz`), started for one task on one stick, only after your click.
- Tidying: functions and texts that nothing used any more are gone (reading FAT files, the catalog of the Store, scenes of Kons Spatial Audio).
- The runs in GitHub Actions and the robots' pull requests and issues are described in English.

### Po polsku

**Gładzik, który powiększa i przełącza okna, pendrive'y z otwieraniem i zapisem, ostrzejsze zdjęcia, muzyka ponad 48 kHz i spokojniejsze okna.**

To najnowsza Beta (0.30.0) na gałęzi Głównej, sprawdzona na laptopach, z szybszym gładzikiem.

**Gładzik:** dwa palce rozsuwane i zsuwane powiększają stronę, dokument w LibreOffice i zdjęcie. Przewijanie toczy się jeszcze chwilę po puszczeniu palców. Trzy palce w górę pokazują wszystkie okna, w dół pulpit, w bok następne okno. **Pendrive'y** widać pod ich nazwami, do czterech naraz. K1 czyta też exFAT i NTFS, otwiera pliki wprost z pendrive'a i zapisuje na FAT i exFAT; NTFS zostaje tylko do odczytu. **„Zablokuj”** niczego już nie zamyka: ekran hasła opada jak kurtyna, a po powrocie okna są tam, gdzie były. **Okna** otwierają się, zamykają i minimalizują lekkim ruchem, a przeglądarka od razu ma swój rozmiar. **Zdjęcia** po powiększeniu są ostre, aż do własnych pikseli. **Notatki** otwierają dawne polskie teksty i pliki do 1 MB. **Muzyka** gra pliki do 192 kHz bez przeliczania, w słuchawkach na kablu.

Opis w K1: Gładzik powiększa dwoma palcami, a trzema przełącza okna. Pendrive ma nazwę, pliki otwierają się z niego wprost, można na nim zapisywać. „Zablokuj” zostawia otwarte okna. Zdjęcia są ostre w powiększeniu, a muzyka gra do 192 kHz w słuchawkach na kablu.

### Dodane
- **Gesty gładzika:** powiększanie dwoma palcami, rozpęd przewijania i trzy palce. Ustawienia → Mysz → Gładzik mają osobną szybkość (Wolno, Średnio, Szybko) i wyłącznik każdego z nich. Po aktualizacji gładzik zachowuje szybkość wybraną dla myszy.
- **Pendrive'y:** nazwy, do czterech naraz, exFAT i NTFS. Zdjęcia, muzyka i notatki otwierają się wprost, razem z następnymi z tego samego folderu. Dokument albo film idzie do swojego programu jako kopia.
- **Zapis na pendrive** (FAT16, FAT32, exFAT): kopiowanie z Plików, nowy folder, zmiana nazwy, usuwanie. **„Wysuń”** kończy pracę z pendrive'em.
- **Plik upuszczony na okno** Notatek, Podglądu albo Muzyki otwiera się w nim. Napis przy kursorze mówi, co się stanie.
- **Miniatury dokumentów** (ODT, ODS, ODP, ODG, DOCX, XLSX, PPTX), które mają w sobie swój obrazek. Pozostałe zachowują ikonę.
- **„Wyloguj”** zamyka wszystkie programy i blokuje dane, tak jak dotąd „Zablokuj”.
- **Muzyka ponad 48 kHz:** pliki 88,2, 96, 176,4 i 192 kHz docierają do karty dźwiękowej takie, jakie są, w słuchawkach na kablu, z płaskim korektorem i wyłączonym Kons Spatial Audio. Gdy utwór gra niżej, Muzyka pisze na przykład „96 → 48 kHz”, a po wskazaniu mówi czemu.

### Zmienione
- **„Zablokuj” zostawia otwarte okna.** Ekran hasła nasuwa się na działający pulpit, bez chwili czerni.
- **Otwieranie okien:** lekki ruch w programach K1 i sesjach. Sesja zamknięta jako zmaksymalizowana od razu otwiera się zmaksymalizowana. Ekran uruchamiania jest nowy i mówi, co się dzieje.
- **Powiększanie w Podglądzie:** kółkiem myszy albo dwoma palcami, w miejscu kursora. Widoczną część K1 czyta z pliku jeszcze raz, w pełnej rozdzielczości.
- **Notatki** otwierają teksty Windows-1250, ISO 8859-2 i UTF-16, a zapisują zawsze UTF-8. Limit to 1 MB zamiast 16 KB.

### Naprawione
- **Szybkość gładzika:** w 0.30.0 BETA kursor był wolniejszy niż wcześniej, a „Szybko” działało jak „Średnio”. Teraz wszystkie trzy szybkości są większe.
- **Dźwięk po krótkiej przerwie:** gdy zajęty komputer nie dał karcie dźwięku na czas, K1 gubił jego następne 21 ms. Teraz je odtwarza.
- **Muzyka na baterii:** podczas grania odtwarzacz rysował całe okno od nowa bez przerwy. Teraz robi to cztery razy na sekundę.

### Pod spodem
- Decyzje: ADR 0113–0118. exFAT i NTFS czyta własny kod K1, w tej samej klatce co dotąd; sterowników w jądrze nie ma. Zapisuje osobny program (`pisarz`), uruchamiany do jednego zadania na jednym pendrivie, dopiero po geście użytkownika.
- Porządki: zniknęły funkcje i teksty, z których nic już nie korzystało (odczyt FAT, katalog Sklepu, sceny Kons Spatial Audio).
- Przebiegi w GitHub Actions oraz PR-y i zgłoszenia robotów mają opisy po angielsku.

## [0.30.0] BETA — 2026-12-26

**Beta release: a touchpad that zooms and swipes, USB sticks that open and save, sharper photos, music above 48 kHz, and calmer windows.**

**Touchpad:** spread or pinch two fingers to zoom a web page, a document in LibreOffice or a photo. Scrolling glides on for a moment after you lift your fingers. Three fingers up show all windows, down the desktop, sideways the next window. **USB sticks** appear under their own names, up to four at once. K1 now reads exFAT and NTFS too, opens files straight from the stick, and saves to FAT and exFAT sticks; NTFS stays read-only. **Lock** no longer closes anything: the password screen slides down like a curtain, and your windows are there when you come back. **Windows** open, close and minimize with a light motion, and the browser starts at its final size right away. **Photos** stay sharp when you zoom in, down to their own pixels. **Notes** opens older Polish texts and files up to 1 MB. **Music** plays files up to 192 kHz without resampling, in wired headphones.

### Added
- **Touchpad gestures:** pinch to zoom, momentum scrolling and three-finger swipes. Settings → Mouse → Touchpad has a separate speed and a switch for each of them.
- **USB sticks:** names, up to four at once, exFAT and NTFS. Photos, music and notes open straight from the stick, with the next ones from the same folder. A document or a film opens in its app as a copy.
- **Saving to USB sticks** (FAT16, FAT32, exFAT): copy from Files, new folder, rename, delete. **Eject** ends the work with the stick.
- **Dropping a file on a window** of Notes, Viewer or Music opens it there. The label by the pointer says what will happen.
- **Thumbnails of documents** (ODT, ODS, ODP, ODG, DOCX, XLSX, PPTX) that carry a picture of themselves. Others keep their icon.
- **Log out** closes all programs and locks the data, as Lock did before.
- **Music above 48 kHz:** 88.2, 96, 176.4 and 192 kHz files reach the sound card as they are, in wired headphones, with the equalizer flat and Kons Spatial Audio off. When a track plays lower, Music shows, for example, “96 → 48 kHz”; point at it to see why.

### Changed
- **Lock keeps your windows open.** The password screen slides over the running desktop, without a moment of black.
- **Opening windows:** a light motion for K1 programs and sessions. A session closed as maximized opens maximized. The screen shown while an app starts is new, and says what is happening.
- **Zooming in Viewer:** with the mouse wheel or two fingers, at the pointer. The part in view is read again from the file at full resolution.
- **Notes** opens Windows-1250, ISO 8859-2 and UTF-16 texts and always saves UTF-8. The limit is 1 MB, up from 16 KB.

### Fixed
- **Sound after a short gap:** when a busy computer left the sound card without data, K1 dropped the next 21 ms of sound. Now it plays them.
- **Music on battery:** the player redrew its whole window without a break while a track played. Now it does so four times a second.

### Under the hood
- Decisions: ADR 0113–0118. exFAT and NTFS are read by K1's own code, inside the same sandbox as before; the kernel has no driver for them. Saving is the job of a separate program (`pisarz`), started for one task on one stick, only after your click.
- Tidying: functions and texts that nothing used any more are gone (reading FAT files, the catalog of the Store, scenes of Kons Spatial Audio).
- The runs in GitHub Actions and the robots' pull requests and issues are described in English.
- Nothing in this version is a one-way door: the Main branch can read everything it writes.

### Po polsku

**Wydanie gałęzi Beta: gładzik, który powiększa i przełącza okna, pendrive'y z otwieraniem i zapisem, ostrzejsze zdjęcia, muzyka ponad 48 kHz i spokojniejsze okna.**

**Gładzik:** dwa palce rozsuwane i zsuwane powiększają stronę, dokument w LibreOffice i zdjęcie. Przewijanie toczy się jeszcze chwilę po puszczeniu palców. Trzy palce w górę pokazują wszystkie okna, w dół pulpit, w bok następne okno. **Pendrive'y** widać pod ich nazwami, do czterech naraz. K1 czyta też exFAT i NTFS, otwiera pliki wprost z pendrive'a i zapisuje na FAT i exFAT; NTFS zostaje tylko do odczytu. **„Zablokuj”** niczego już nie zamyka: ekran hasła opada jak kurtyna, a po powrocie okna są tam, gdzie były. **Okna** otwierają się, zamykają i minimalizują lekkim ruchem, a przeglądarka od razu ma swój rozmiar. **Zdjęcia** po powiększeniu są ostre, aż do własnych pikseli. **Notatki** otwierają dawne polskie teksty i pliki do 1 MB. **Muzyka** gra pliki do 192 kHz bez przeliczania, w słuchawkach na kablu.

Opis w K1: Gładzik powiększa dwoma palcami, a trzema przełącza okna. Pendrive ma nazwę, pliki otwierają się z niego wprost, można na nim zapisywać. „Zablokuj” zostawia otwarte okna. Zdjęcia są ostre w powiększeniu, a muzyka gra do 192 kHz w słuchawkach na kablu.

### Dodane
- **Gesty gładzika:** powiększanie dwoma palcami, rozpęd przewijania i trzy palce. Ustawienia → Mysz → Gładzik mają osobną szybkość i wyłącznik każdego z nich.
- **Pendrive'y:** nazwy, do czterech naraz, exFAT i NTFS. Zdjęcia, muzyka i notatki otwierają się wprost, razem z następnymi z tego samego folderu. Dokument albo film idzie do swojego programu jako kopia.
- **Zapis na pendrive** (FAT16, FAT32, exFAT): kopiowanie z Plików, nowy folder, zmiana nazwy, usuwanie. **„Wysuń”** kończy pracę z pendrive'em.
- **Plik upuszczony na okno** Notatek, Podglądu albo Muzyki otwiera się w nim. Napis przy kursorze mówi, co się stanie.
- **Miniatury dokumentów** (ODT, ODS, ODP, ODG, DOCX, XLSX, PPTX), które mają w sobie swój obrazek. Pozostałe zachowują ikonę.
- **„Wyloguj”** zamyka wszystkie programy i blokuje dane, tak jak dotąd „Zablokuj”.
- **Muzyka ponad 48 kHz:** pliki 88,2, 96, 176,4 i 192 kHz docierają do karty dźwiękowej takie, jakie są, w słuchawkach na kablu, z płaskim korektorem i wyłączonym Kons Spatial Audio. Gdy utwór gra niżej, Muzyka pisze na przykład „96 → 48 kHz”, a po wskazaniu mówi czemu.

### Zmienione
- **„Zablokuj” zostawia otwarte okna.** Ekran hasła nasuwa się na działający pulpit, bez chwili czerni.
- **Otwieranie okien:** lekki ruch w programach K1 i sesjach. Sesja zamknięta jako zmaksymalizowana od razu otwiera się zmaksymalizowana. Ekran uruchamiania jest nowy i mówi, co się dzieje.
- **Powiększanie w Podglądzie:** kółkiem myszy albo dwoma palcami, w miejscu kursora. Widoczną część K1 czyta z pliku jeszcze raz, w pełnej rozdzielczości.
- **Notatki** otwierają teksty Windows-1250, ISO 8859-2 i UTF-16, a zapisują zawsze UTF-8. Limit to 1 MB zamiast 16 KB.

### Naprawione
- **Dźwięk po krótkiej przerwie:** gdy zajęty komputer nie dał karcie dźwięku na czas, K1 gubił jego następne 21 ms. Teraz je odtwarza.
- **Muzyka na baterii:** podczas grania odtwarzacz rysował całe okno od nowa bez przerwy. Teraz robi to cztery razy na sekundę.

### Pod spodem
- Decyzje: ADR 0113–0118. exFAT i NTFS czyta własny kod K1, w tej samej klatce co dotąd; sterowników w jądrze nie ma. Zapisuje osobny program (`pisarz`), uruchamiany do jednego zadania na jednym pendrivie, dopiero po geście użytkownika.
- Porządki: zniknęły funkcje i teksty, z których nic już nie korzystało (odczyt FAT, katalog Sklepu, sceny Kons Spatial Audio).
- Przebiegi w GitHub Actions oraz PR-y i zgłoszenia robotów mają opisy po angielsku.
- Drzwi w jedną stronę: brak. Gałąź Główna przeczyta wszystko, co ta wersja zapisze.

## [0.29.10] — 2026-12-25

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Jądro Linux 7.3.11** — poprawki bezpieczeństwa i błędów (było 7.3.10).

## [0.29.9] — 2026-12-24

**Przeniesienie z Bety (`0.29.7 BETA` i `0.29.8 BETA`): laptop po uśpieniu wraca z obrazem, a dźwięk w przeglądarce i Discordzie nie milknie, gdy komputer jest zajęty.**

Wydanie gałęzi Głównej z najnowszą wersją Beta `0.29.8 BETA`, bez zmian w systemie. **Czarny ekran po wybudzeniu:** laptop obudzony z zamkniętą pokrywą włączał pod nią ekran, już nie zasypiał, a po otwarciu mógł zostać ciemny. Teraz śpi dalej, a otwarcie pokrywy zawsze włącza obraz od początku. Gdy karta graficzna po śnie nie pokaże obrazu, K1 włącza ekran jeszcze raz. **Dalej nic nie widać?** Jedno naciśnięcie przycisku zasilania do 10 sekund po wybudzeniu włącza obraz od nowa. Drugie usypia, jak dotąd. **Dźwięk sesji** mógł umilknąć aż do jej zamknięcia, gdy zajęty komputer zatrzymał ją na ułamek sekundy. Teraz słychać najwyżej krótką przerwę. **Rozmowy głosowe** gubią przy tym mniej pakietów. **Raport** mówi, co obudziło komputer i czy karta pokazała obraz.

Opis w K1: Laptop po uśpieniu wraca z obrazem, a zamknięty śpi dalej. Gdy po wybudzeniu nic nie widać, naciśnij raz przycisk zasilania. Dźwięk w przeglądarce i Discordzie gra dalej, gdy komputer jest zajęty.

## [0.29.8] BETA — 2026-12-24

**Wydanie gałęzi Beta: laptop po uśpieniu wraca z obrazem. Zamknięty w torbie śpi dalej, zamiast włączać ekran i się rozładowywać.**

**Czarny ekran po wybudzeniu:** gdy cokolwiek obudziło laptop z zamkniętą pokrywą (urządzenie, zegar sprawdzający baterię), K1 brał to za naciśnięcie przycisku zasilania i włączał ekran pod zamkniętą pokrywą. Laptop już nie zasypiał, a po otwarciu ekran mógł zostać czarny, bo nikt nie włączał go drugi raz. Teraz K1 śpi wtedy dalej, a otwarcie pokrywy zawsze włącza obraz od początku. **Karta graficzna, która po śnie się pogubi:** K1 czekał na jej pierwszą klatkę bez końca. Teraz po 3 sekundach włącza ekran od nowa. **Dalej nic nie widać?** Jedno naciśnięcie przycisku zasilania zaraz po wybudzeniu (do 10 sekund) włącza obraz od nowa. Drugie usypia, jak dotąd.

Opis w K1: Laptop po uśpieniu wraca z obrazem, a zamknięty w torbie śpi dalej. Gdy po wybudzeniu nic nie widać, naciśnij raz przycisk zasilania: K1 włączy ekran od nowa.

### Naprawione
- **Pobudka przy zamkniętej pokrywie** (`src/nadzorca/przyciski.c`): sterownik przycisku zasilania wysyła po każdym śnie `KEY_WAKEUP`, kto by komputera nie obudził. Nadzorca liczył to jako naciśnięcie, więc „śpię dalej” trwało ułamek sekundy, a sprawdzanie baterii we śnie kończyło sen.
- **Obraz po śnie** (`src/ekran/sen_obraz.c`, `sen_ekran.c`): wyświetlacz liczy się jako włączony dopiero po klatce, którą karta pokazała. Odmowa trybu i zgubiona klatka to ponowne włączenie, a po 15 s nowy ekran. W próbie z jedną zgubioną klatką ekran był czarny na stałe, teraz wraca po 3,1 s.
- **Budzik, który nie obudził:** sen dłuższy niż nastawiony budzik kończy się teraz obrazem, bo obudził go ktoś.
- **Pokrywa zamknięta tuż po pobudce albo w trakcie zapisu na dysku** nie ginie: komputer zasypia, gdy może. Otwarta, zanim zasnął, przerywa uśpienie.

### Dodane
- **Kto obudził komputer** (`src/nadzorca/sen_zrodla.c`): nazwy urządzeń przy każdej pobudce w logu i raporcie.
- **Przycisk zasilania budzi zawsze**, także gdy firmware po śnie dalej mówi „pokrywa zamknięta”. Gdy przez 30 s nikt niczego nie dotknie, komputer śpi dalej.

### Testy
- `test-sen.sh`, scenariusz `pokrywa`: laptop bez S3 z pokrywą ACPI (`testy/acpi/pokrywa.asl`). Na poprzedniej wersji nie przechodzi. `test_sen_obraz` (nowy) i nowe reguły w `test_sen_zasady`.

## [0.29.7] BETA — 2026-12-24

**Wydanie gałęzi Beta: dźwięk w przeglądarce i Discordzie nie milknie już na dobre, gdy komputer jest przez chwilę bardzo zajęty. Rozmowy głosowe nie gubią przy tym pakietów.**

**Odtwarzanie:** gdy zajęty komputer zatrzymał sesję na ułamek sekundy, a karta dźwiękowa zagrała w tym czasie wszystko, co miała, dźwięk sesji mógł umilknąć aż do jej zamknięcia. To ten sam błąd, który w `0.29.5 BETA` został naprawiony w mikrofonie. Teraz słychać najwyżej krótką przerwę i dźwięk gra dalej. **Rozmowy głosowe:** gdy sesja przez chwilę nie nadążała odbierać, K1 wyrzucał część przychodzących pakietów, choć mogły poczekać. Teraz czekają.

Opis w K1: Dźwięk w przeglądarce i Discordzie gra dalej, gdy komputer jest przez chwilę bardzo zajęty. Wcześniej mógł umilknąć aż do zamknięcia sesji. Rozmowy głosowe gubią mniej pakietów.

### Naprawione
- **Odtwarzanie w sesji po postoju gościa** (`src/strefa/dzwiek.c`, `dzw_wyjscie_oddac`): sterownik dźwięku w sesji zna swoją pozycję tylko w obrębie jednego bufora (w przeglądarce 85 ms). Gdy dostał z powrotem wszystkie kawałki naraz, brał pełne okrążenie za „nic nowego” i czekał bez końca. Ostatni kawałek wraca teraz z następnym od sesji albo 40 ms po tym, jak sterownik zabrał poprzednie (`vq_zabrane`), bo koniec dźwięku na niego czeka. W próbie z procesorem sesji zatrzymywanym co 1,2 s na 90–300 ms ton milkł po 5–6 z 40 sekund, a teraz gra do końca.
- **Pakiety rozmów przy pełnym buforze** (`src/strefa/udp.c`): VMM czytał do 16 datagramów naraz, choć miejsce było na jeden, i resztę wyrzucał. Teraz czyta tylko tyle, ile się mieści, a reszta czeka w gnieździe. To była przyczyna czerwonego `test-most` w PR-ze robota z jądrem 7.3.11 (#153).

### Testy
- `test_virtio_dzwiek`: gość, który staje na 0–1000 ms przy 2–8 okresach bufora, gra dalej, a koniec dźwięku nie czeka dłużej niż 40 ms. `test_udp_port` (nowy): seria datagramów większa niż bufor dochodzi cała i po kolei. `test-dzwiek.sh` sprawdza, że ton sesji nie stanął po drodze.

## [0.29.6] — 2026-12-24

**Przeniesienie z Bety (`0.29.5 BETA`): nadzorca, czyli program, który uruchamia wszystko inne w K1, sam pracuje teraz w klatce. Do tego cztery poprawki z przeglądu bezpieczeństwa i jedna w mikrofonie.**

Wydanie gałęzi Głównej z najnowszą wersją Beta `0.29.5 BETA`, bez zmian w systemie. Na ekranie wszystko jest jak dotąd. **Klatka nadzorcy:** był jedynym programem K1 bez żadnych ograniczeń. Teraz ma 11 z 41 uprawnień roota, otwiera tylko pliki jądra i rdzenia K1 i woła tylko te funkcje jądra, które są na jego liście. Ktoś, kto znajdzie w nim błąd, nie zamontuje dysku, nie doda niczego do jądra i nie uruchomi obcego programu. **Pierwszy proces systemu** też ma swoją klatkę. **Klawiatura USB**, której jeszcze nie znasz, zawsze zapyta o zgodę, także wtedy, gdy zajmie miejsce poprzedniej. **Zapisywanie pliku** z jednego okna nie czeka już na drugie, które przestało odpowiadać. **Mikrofon** w przeglądarce i Discordzie nagrywa dalej, gdy zajęty komputer na chwilę zatrzyma sesję.

Opis w K1: Nadzorca, czyli program, który uruchamia resztę K1, sam pracuje teraz w klatce. Nowa klawiatura USB zawsze pyta o zgodę, a mikrofon w sesji nie milknie, gdy komputer jest zajęty.

## [0.29.5] BETA — 2026-12-24

**Wydanie gałęzi Beta: nadzorca, czyli program, który uruchamia wszystko inne w K1, sam pracuje teraz w klatce. Do tego cztery poprawki z przeglądu bezpieczeństwa i jedna w mikrofonie.**

Na ekranie nic się nie zmienia. Zmienia się to, ile może ktoś, kto znajdzie błąd w środku K1. **Klatka nadzorcy:** był jedynym programem K1 bez żadnych ograniczeń. Teraz ma 11 z 41 uprawnień roota, otwiera tylko pliki jądra i rdzenia K1 i woła tylko te funkcje jądra, które są na jego liście. Nie zamontuje dysku, nie doda niczego do jądra i nie uruchomi obcego programu. **Pierwszy proces systemu** po uruchomieniu nadzorcy zostaje z dwoma uprawnieniami: do kończenia programów i do wyłączenia komputera. **Klawiatura USB**, której jeszcze nie znasz, zawsze zapyta o zgodę, także wtedy, gdy zajmie miejsce poprzedniej. **Zapisywanie pliku** z jednego okna nie zatrzyma się już przez drugie, które przestało odpowiadać.

Opis w K1: Nadzorca, czyli program, który uruchamia resztę K1, sam pracuje teraz w klatce. Nowa klawiatura USB zawsze pyta o zgodę, a zapis pliku z jednego okna nie czeka na drugie, które przestało odpowiadać.

### Dodane
- **Klatka nadzorcy** (`src/nadzorca/klatka_nadzorcy.c`; ADR 0112): zamyka się przed pierwszym urządzeniem i pierwszym komunikatem. Uprawnienia, Landlock i lista wywołań jądra; zapis do sysfs i zmiennych UEFI idzie przez dwa deskryptory zrobione wcześniej, więc po starcie nic w K1 nie umie montować. Usługi dziedziczą tę klatkę pod swoją własną, dużo ciaśniejszą.
- **Klatka PID 1** (`src/init/main.c`): `CAP_KILL`, `CAP_SYS_BOOT`, żadnych plików, żadnych nowych programów.
- **Sprawdzenie list przy każdej budowie** (`scripts/sprawdz-wywolania.py`): czyta z gotowego programu każde wywołanie jądra. Brak na liście i pozycja bez użycia zatrzymują budowę.
- **Testy:** program testowy w klatce nadzorcy próbuje ok. 40 zakazanych rzeczy; `test_nl` i nowe części `test_filtr` oraz `test_urz_wejscia` na hoście.

### Naprawione
- **Zgoda na urządzenie USB** należała do numeru węzła (`eventN`), a jądro daje zwolniony numer następnemu urządzeniu. Szybko podmieniona klawiatura mogła wejść ze zgodą poprzedniej. Teraz zgoda należy do urządzenia i jest sprawdzana jeszcze raz tuż przed oddaniem go do pracy. Urządzenie, którego miejsca nie da się odczytać, nie wchodzi.
- **Zapis pliku ze strefy** czekał bez końca na strefę, która zaczęła wysyłać plik i zamilkła, a z nim pliki wszystkich innych okien. Po minucie ciszy (dłużej przy dużym pliku) nadzorca porzuca taki plik i bierze następny.
- **Odpowiedzi jądra o sieci** (netlink): ostatnia, ucięta wiadomość mogła przesunąć odczyt poza bufor. Długość każdej jest teraz sprawdzana przed odczytem.
- **Krytyczny brak pamięci:** nadzorca wybierał sesję do zamknięcia według liczby, którą podaje jej własna maszyna. Teraz liczy też to, co naprawdę zajmuje, więc zaniżona liczba nie ochroni sesji kosztem innej.
- **Mikrofon w przeglądarce i Discordzie** mógł zamilknąć na dobre, gdy zajęty komputer na chwilę zatrzymał sesję. Teraz po takiej
  przerwie nagrywa dalej (Kons-OS#272).

## [0.29.1] — 2026-12-24

**Przeniesienie z Bety (`0.29.0 BETA`): K1 sam prowadzi przez dopisanie klucza Secure Boot, umie spać i spokojniej się budzi. Przed instalacją pokazuje, co widzi w komputerze.**

Wydanie gałęzi Głównej z najnowszą wersją Beta `0.29.0 BETA`, bez zmian w systemie. **Secure Boot od pierwszego startu:** komputer, który nie zna jeszcze klucza K1, pokazuje kartę „Jeszcze jeden krok: klucz K1” z siedmioma krokami, a Enter otwiera MokManagera. Pomyłka niczego nie psuje: karta po prostu wraca. **Uśpienie:** „Uśpij” jest w menu Start, na ekranie hasła i pod Ctrl+Alt+Del; działa też zamknięcie pokrywy, przycisk zasilania i klawisz uśpienia. Po przebudzeniu wszystkie okna są na miejscu, a gdy jest hasło, najpierw trzeba je wpisać. K1 pilnuje baterii także we śnie. **Ekran hasła:** wychodzi łagodnie z ciemności, za każdym razem z inną tapetą, a po haśle odsłania gotowy pulpit. **„Twój komputer”:** przy starcie z pendrive'a K1 mówi przed instalacją, czy będzie szybka grafika i jaki procesor, pamięć, karty, dyski i sieć widzi.

Opis w K1: „Uśpij” w menu Start i pod pokrywą laptopa: okna czekają, bateria też. Ekran hasła z losową tapetą i płynnym przejściem do pulpitu. Na komputerze z Secure Boot K1 sam prowadzi przez dopisanie swojego klucza.

## [0.29.0] BETA — 2026-12-23

**Wydanie gałęzi Beta: K1 sam prowadzi przez dopisanie klucza Secure Boot, umie spać i spokojniej się budzi. Przed instalacją pokazuje, co widzi w komputerze.**

**Secure Boot od pierwszego startu:** komputer, który nie zna jeszcze klucza K1, pokazuje kartę „Jeszcze jeden krok: klucz K1” z siedmioma krokami (po polsku i po angielsku), a Enter otwiera MokManagera. Pomyłka niczego nie psuje: karta po prostu wraca. Tak samo na pendrivie, płycie i dysku. **Uśpienie:** „Uśpij” jest w menu Start, na ekranie hasła i pod Ctrl+Alt+Del; działa też zamknięcie pokrywy, przycisk zasilania i klawisz uśpienia. Po przebudzeniu wszystkie okna są na miejscu, a gdy jest hasło, najpierw trzeba je wpisać. K1 pilnuje baterii także we śnie. **Ekran hasła:** wychodzi łagodnie z ciemności, za każdym razem z inną tapetą, a po haśle odsłania gotowy pulpit. **„Twój komputer”:** przy starcie z pendrive'a jeden krok ekranu powitalnego mówi, czy będzie szybka grafika i jaki procesor, pamięć, karty, dyski i sieć widzi K1.

Opis w K1: „Uśpij” w menu Start i pod pokrywą laptopa: okna czekają, bateria też. Ekran hasła z losową tapetą i płynnym przejściem do pulpitu. Na komputerze z Secure Boot K1 sam prowadzi przez dopisanie swojego klucza.

### Dodane
- **Karta klucza K1** (`narzedzia/ekran_klucza.c`, `boot/grub/klucz.cfg`; ADR 0108): GRUB sprawdza klucz małym podpisanym programem (`k1/klucz.efi`), a gdy komputer go nie zna, pokazuje kartę w czterech wielkościach i otwiera MokManagera. Z karty można też zmienić język (L), wejść do ustawień BIOS-u (B) i wyłączyć komputer (W). Edytor i konsola GRUB-a są przy karcie zamknięte.
- **Uśpienie** (`src/nadzorca/sen.c`, `przyciski.c`; ADR 0109): jądro wybiera S3 albo S0ix, a K1 ma sterowniki, dzięki którym nowsze laptopy naprawdę schodzą do najgłębszego spoczynku (`AMD_PMC`, `INTEL_PMC_CORE`, `USB4`). Budzik co jakiś czas zagląda do baterii i przy 5 % wyłącza komputer. Pobudka przy zamkniętej pokrywie nie zapala ekranu: K1 śpi dalej. Ustawienia → Bateria pokazują, ile trwał ostatni sen, ile kosztował baterii i jaka jego część była głęboka.
- **Blokada po śnie** (ADR 0109): z hasłem sesja czeka zamknięta pod ekranem hasła. Nikt poza nim nie dostaje klawiszy ani kliknięć, a obraz okien nie pokazuje się nawet na chwilę.
- **Kurtyna ekranu hasła** (`src/ekran/kurtyna.c`; ADR 0110, #113): losowa tapeta, wejście z ciemności, panel hasła, który lekko się podnosi, i odsłonięcie pulpitu dopiero wtedy, gdy jest cały.
- **„Twój komputer”** na ekranie powitalnym (`src/gui/powitanie_komp.c`; ADR 0111): szybka grafika (tak, nie albo „włącz wirtualizację w BIOS-ie”), procesor, pamięć, karty graficzne, dyski, sieć, Secure Boot i TPM.
- **Raport na pendrive** ma dział o śnie: jakie stany zna komputer, ile razy zasnął, co go zatrzymało.
- **Test `test-sen.sh`** (S3 i s2idle): sen z każdego miejsca, blokada, złe hasło, obraz po pobudce.

### Zmienione
- **Menu Start** jest szersze (496 px), żeby zmieścić cztery przyciski: „Zablokuj”, „Uśpij”, „Uruchom ponownie” i „Wyłącz”.
- **Krótkie naciśnięcie przycisku zasilania** usypia komputer. Dotąd nic nie robiło; przytrzymany wyłącza go jak zawsze.

### Porządki
- README po polsku i po angielsku opisuje to, co K1 umie dziś; instrukcja ma nowe sekcje o Secure Boot, uśpieniu i „Twoim komputerze”.
- Z dokumentów zniknęły listy sprawdzeń sprzed wielu wersji, załatane ryzyka i odrzucone szkice. Zostało to, co nadal otwarte albo ważne dla bezpieczeństwa.

## [0.28.9] — 2026-12-23

**Przeniesienie z Bety (`0.28.8 BETA`): LibreOffice w Sklepie i pliki bez pytań. Jeden plik w Plikach i w każdym programie, Ctrl+S zapisuje w oryginale, a na pasku okna jest przycisk „Pliki”.**
Wydanie gałęzi Głównej z najnowszą wersją Beta `0.28.8 BETA` (razem z tym, co przyniosły 0.28.5, 0.28.6 i 0.28.7). **LibreOffice** instaluje się ze Sklepu jak Discord i działa bez internetu: teksty, arkusze, prezentacje, PDF-y i starsze formaty. Przed instalacją Sklep pyta, co ma otwierać; wybór można zmienić w Ustawieniach → Aplikacje. **Jeden plik:** dwuklik w Plikach otwiera dokument w jego programie, także wtedy, gdy program był zamknięty, a Ctrl+S zapisuje go od razu w tym samym miejscu. W Koszu zostaje wersja sprzed otwarcia. **Okna programów:** „Otwórz” i „Zapisz jako” w LibreOffice, Firefoksie i Discordzie pokazują foldery K1. **Przycisk „Pliki”** na środku paska okna mówi, co jest zapisane, i dodaje do programu plik z Plików. **Pobrane** trafiają do Plików od razu po kliknięciu. **Firefox** idzie za trybem ciemnym K1 także z szybką grafiką. **Ekran powitalny** wita przy każdym pierwszym starcie z pendrive'a, także na komputerze, który ma już K1. Szczegóły: ADR 0104–0107 i wpisy wersji Beta niżej. Formaty danych bez zmian.

Opis w K1: LibreOffice w Sklepie, a pliki bez pytań: Ctrl+S zapisuje w oryginale, pobrane trafiają od razu do Plików, a dwuklik otwiera plik w jego programie. Przycisk „Pliki” na pasku okna mówi, co jest zapisane.

## [0.28.8] BETA — 2026-12-23

**Wydanie gałęzi Beta: przycisk „Pliki” na pasku okna działa w każdym programie, a PDF otwiera się w LibreOffice także za pierwszym razem.**

**Przycisk „Pliki”:** „Otwórz plik z Plików…” i „Dodaj plik z Plików…” dają programowi wybrany plik, a pulpit już się przy tym nie wywraca. **PDF i LibreOffice:** pierwsze otwarcie pokazuje dokument, nie ekran startowy, a gdy LibreOffice już działa, jego okno wychodzi na wierzch.

Opis w K1: Przycisk „Pliki” na pasku okna działa w przeglądarce, Discordzie i LibreOffice. PDF otwiera się w LibreOffice od pierwszego razu, a otwarte okno programu wychodzi na wierzch. Lista „Otwieranie plików” zaczyna się od góry.

### Naprawione
- **Przycisk „Pliki” wywracał pulpit** (`src/gui/pliki_okna.c`, `src/gui/kontekst.c`): zamykany panel rysował się jeszcze raz dla okna, którego już nie znał. Pulpit startował od nowa, a okno „Wybór pliku” zostawało samo i na każdy plik mówiło „Tego pliku nie można wybrać”. Zgłoszenie właściciela.
- **Osierocone okno „Wybór pliku” zamyka się samo** (`src/skarbiec/dostep.c`), gdy nikt już nie czeka na wybór.
- **PDF w LibreOffice za pierwszym razem** (`src/strefa/gosc/aplikacja.c`): program zakłada przy pierwszym starcie swój profil i prosi o drugi start. K1 uruchamiał go wtedy bez pliku. Zgłoszenie właściciela.
- **Plik otwarty w działającym programie:** jego okno wychodzi na wierzch; dotąd zostawało schowane za Plikami i wyglądało to, jakby nic się nie stało.
- **Plik dla programu, który nie ruszył, nie blokuje pozostałych** (`src/nadzorca/strefy_do.c`): każda strefa ma swoją kolejkę, a plik bez strefy odpada po minucie. Dotąd jeden taki plik zatrzymywał otwieranie wszystkich następnych aż do restartu. Program w trakcie zamykania otwiera się dla pliku od nowa.
- **Ustawienia → Aplikacje:** lista zaczyna się zawsze od góry. Pamiętała przewinięcie, więc PDF i zdjęcia bywały schowane nad pierwszym widocznym wierszem.

### Zmienione
- Testy: awaria programu K1 (także pulpitu, który sam wstaje) oblewa każdy test w maszynie. Cała droga przycisku „Pliki” jest w `test-sklep.sh`, a pierwszy start LibreOffice z PDF-em, panel i okno na wierzchu — w `test-libreoffice.sh`. Kolejkę plików sprawdza `test_strefy_do`.
- Testy bez KVM: jeden emulowany procesor w testach stref, pewniejsze sprawdzenia w `test-m6.sh` i `test-pobrane.sh`.

## [0.28.7] BETA — 2026-12-23

**Wydanie gałęzi Beta: LibreOffice otwiera PDF-y i wszystko, co umie, przed instalacją Sklep pyta, co ma otwierać, a plik otwiera się także wtedy, gdy jego program był zamknięty.**

**PDF przy zamkniętej przeglądarce** otwiera się od razu z jej startem, a nie ginie. **LibreOffice** jest teraz na liście przy PDF-ach, zdjęciach, rysunkach, stronach HTML, arkuszach CSV i przy starych formatach Office, WordPerfecta i innych programów. **Sklep** przed instalacją pyta „Co ma otwierać LibreOffice?” i mówi, co otwiera te pliki dziś; wybór można potem zmienić w Ustawieniach → Aplikacje. **Kilka zaznaczonych plików** otwiera jedno „Otwórz” albo Enter.

Opis w K1: LibreOffice otwiera PDF-y, rysunki, zdjęcia i starsze formaty, a Sklep przed instalacją pyta, co ma otwierać. PDF otwiera się także wtedy, gdy przeglądarka była zamknięta. Kilka zaznaczonych plików otwiera jeden Enter.

### Naprawione
- **Plik otwarty przy zamkniętym programie** (`src/strefa/gosc/aplikacja_pliki.c`): K1 wpisywał adres pliku do okna, którego jeszcze nie było. Sesja startuje teraz od razu z plikiem, także w LibreOffice. Zgłoszenie właściciela.
- **Kilka plików otwartych jeden po drugim** czeka na swoją kolej; dotąd drugi i trzeci w tej samej sekundzie ginęły.
- **Ten sam plik otwarty drugi raz** wraca do swojej karty albo okna, zamiast dostać kopię „nazwa (2)”.

### Dodane
- **Pytanie w Sklepie przed instalacją** (ADR 0107; `src/aplikacje/sklep/pytania.c`): „Co ma otwierać LibreOffice?”: PDF, zdjęcia, rysunki SVG, strony HTML i tekst, każde z dopiskiem, co otwiera je teraz. Nic nie jest zaznaczone z góry.
- **LibreOffice przy każdym formacie, który otwiera:** PDF, zdjęcia, rysunki (SVG, ODG, EMF, WMF, EPS, Visio, TIFF), HTML, CSV, szablony i stare formaty Worda, Excela, PowerPointa, WordPerfecta i Lotusa. **Przeglądarka** dostała SVG, AVIF, HTML i muzykę Opus.
- **K1 rozpoznaje więcej plików po zawartości** (`src/wspolne/k1_dok_biuro.c`, `k1_dok_tekst.c`): 14 nowych typów, rodzina „rysunki” z własną ikoną, nazwy dla EPUB, HEIC i M4A.
- **„Otwórz” dla kilku zaznaczonych plików** (do 8), także Enter: każdy w swoim programie.

### Zmienione
- **Ustawienia → Aplikacje:** wiersze przewijają się, a przy dokumentach i rysunkach widać najczęstsze formaty.
- Testy: pytanie przed instalacją w `test-sklep.sh`, scenariusz stanowiska z prawdziwym Firefoksem (`testy/stanowisko/otworz_pdf.py`), większy bufor serwera UDP w `test-most.sh`. Na obciążonej maszynie serwer testu gubił koniec serii, a test zgłaszał to jako błąd mostu.
- Budowa: po zmianie numeru wersji także usługi systemu budują się od nowa; dotąd przy budowie przyrostowej zostawał w nich stary numer.

## [0.28.6] BETA — 2026-12-23

**Wydanie gałęzi Beta: pasek okna przeglądarki, Discorda i LibreOffice znowu ma jeden kolor na całej szerokości.**

Po 0.28.5 na ekranach ze skalą inną niż 100 % (tak K1 ustawia sam większość laptopów) prawa część paska zostawała niepomalowana i miała kolor tego, co było pod oknem.

Opis w K1: Pasek okna przeglądarki, Discorda i LibreOffice znowu ma jeden kolor na całej szerokości, także na ekranach z większą skalą.

### Naprawione
- **Pasek okna strefy w jednym kolorze** (`src/ekran/skala.c`): pomiar napisu „Pliki” w trakcie rysowania ramki przestawiał skalę na 100 %, więc tło, tytuł i obwódka wychodziły mniejsze od okna. Pomiar zostawia teraz skalę, jaką zastał. Błąd z 0.28.5, zgłoszony przez właściciela.
- **LibreOffice w katalogu Sklepu:** budowa warstw aplikacji nie znała programów potrzebnych jej obrazowi i kończyła się błędem, więc aplikacji nie było na liście. Spis tych programów jest teraz w jednym miejscu (`make programy-strefy`).
- **Log usługi mieści 100 wierszy naraz zamiast 40** (`src/nadzorca/logi.c`): strefa próbna na szybkiej maszynie wypisuje cały start w pół sekundy, a wycięty wiersz zatrzymywał test Sklepu w CI. Stałe tempo 20 wierszy na sekundę, które chroni przed zalewem, jest bez zmian.

### Dodane
- Test paska okna strefy na hoście (`test_pasek_strefy`): każda strefa, każda skala 75–150 %, okno zwykłe i na cały ekran, z przyciskiem „Pliki” i bez. Pasek ma być jednego koloru od brzegu do brzegu i taki sam, gdy ekran rysuje go kawałkami.

## [0.28.5] BETA — 2026-12-23

**Wydanie gałęzi Beta: LibreOffice w Sklepie i pliki bez pytań. Jeden plik w Plikach i w każdym programie, Ctrl+S zapisuje w oryginale, a na pasku okna jest przycisk „Pliki”.**

**LibreOffice:** teksty, arkusze i prezentacje, także z Worda, Excela i PowerPointa; instaluje się ze Sklepu jak Discord i działa bez internetu. **Jeden plik:** dwuklik w dokument w Plikach otwiera go w LibreOffice, a Ctrl+S zapisuje go od razu w tym samym miejscu, bez pytania. W Koszu zostaje jedna wersja sprzed otwarcia, a gdy plik zmienił się w międzyczasie w K1, nowa wersja staje obok i nic nie ginie. **Okna programów:** „Otwórz” i „Zapisz jako” w LibreOffice, Firefoksie i Discordzie pokazują foldery K1, a nie nieznane foldery programu. **Przycisk „Pliki”** na środku paska okna mówi, co jest zapisane, a co zostało tylko w programie, i dodaje do programu plik z Plików. **Pobrane** trafiają do Plików od razu po kliknięciu, z krótką wiadomością zamiast okienka. **Firefox** idzie za trybem ciemnym K1 także z szybką grafiką. **Ekran powitalny** wita przy każdym pierwszym starcie z pendrive'a, także na komputerze, który ma już K1.

Opis w K1: LibreOffice w Sklepie, a pliki bez pytań: Ctrl+S zapisuje w oryginale, pobrane trafiają od razu do Plików, a przycisk „Pliki” na pasku okna mówi, co jest zapisane. Firefox idzie za trybem ciemnym K1.

### Dodane
- **LibreOffice w Sklepie** (ADR 0104, 0105; `strefy/libreoffice/`): Writer, Calc i Impress po polsku i po angielsku, w motywie K1. Osobna strefa bez internetu, dźwięku i mikrofonu; ok. 160 MB.
- **Rozpoznawanie plików po zawartości** (`src/wspolne/k1_dok_typ.c`): dokumenty, arkusze i prezentacje (ODF, nowe i stare formaty Microsoftu, RTF), filmy (MP4, MKV, WebM, AVI) i archiwa. Mają własne ikony i nazwy, także pliki zapisane przed tą wersją.
- **Programy stref jako domyślne:** Ustawienia → Aplikacje → „Otwieranie plików” ma też przeglądarkę i aplikacje ze Sklepu. „Wyślij do” i „Otwórz za pomocą” pokazują każdą zainstalowaną aplikację, także Discorda.
- **Przycisk „Pliki” na pasku okna strefy** (`src/ekran/strefy_pliki.c`, `src/gui/pliki_okna.c`) i jego panel: pliki tego okna, „Zapisz w Plikach”, „Otwórz plik z Plików…”.
- **Okno K1 dla „Otwórz” i „Zapisz jako”** programów w strefach (ADR 0105; `src/strefa/modul/`). Strefa dostaje jeden plik po geście użytkownika, nazw folderów z Plików nie poznaje.
- **„Otwórz w…”** przy pobranym pliku i przełącznik „Pobrane od razu w Plikach” przy każdej sesji i aplikacji.
- **Powitanie na komputerze z K1** (ADR 0106): mówi, że K1 już tu jest, i pyta, czy używać go dalej, czy zainstalować od nowa. Działa też, gdy magazyn na dysku ma hasło, którego nikt nie pamięta.

### Zmienione
- **Zmieniony plik wraca do oryginału bez okienka.** W Koszu zostaje jedna wersja sprzed otwarcia zamiast kopii po każdym zapisie; gdy oryginał zmienił się albo zniknął, nowa wersja staje obok.
- **Pobrane po kliknięciu trafiają do Pobranych od razu.** Bez kliknięcia w oknie i w sesji Prywatnej K1 pyta jak dotąd.
- Zamknięcie okna programu z dokumentami czeka na jego pytanie o niezapisany plik.

### Naprawione
- Tryb ciemny K1 zmienia Firefoksa także w sesji z szybką grafiką (`src/strefa/gosc/przegladarka_env.c`).
- Program w strefie może pokazać inne swoje okno (`src/strefa/kompozytor/aktywacja.c`): z dwoma dokumentami naraz działa menu „Okno” LibreOffice i ponowny dwuklik w dokument, który leży pod innym.
- Okno rusza dopiero z kompletem ustawień od ekranu (`k1_klient_start`), więc od pierwszej klatki ma język i motyw użytkownika. Pulpit po awarii zna też od razu wszystkie otwarte okna.
- Discorda nie było w „Wyślij do”, a okienko pobrania z niego mówiło „Zostaw w przeglądarce”.

### Porządki
- Typy plików i to, co je otwiera, są w osobnych plikach (`k1_dok_typ.c`, `k1_otwieranie.c`), każdy typ to jeden wiersz tabeli.
- Okienko „Zapisać zmiany w oryginale?” usunięte razem z jego drogą w pulpicie.

## [0.28.1] — 2026-12-22

**Przeniesienie z Bety (`0.28.0 BETA`): K1 po polsku albo po angielsku, ekran powitalny przy starcie z pendrive'a i Instalator, który przy każdym dysku mówi, co da się na nim zrobić.**
Wydanie gałęzi Głównej z najnowszą wersją Beta `0.28.0 BETA`. **Dwa języki:** język wybiera się na ekranie powitalnym albo w Ustawieniach → Wygląd, a zmiana działa od razu we wszystkich oknach; K1 już zainstalowany zostaje po polsku, dopóki nikt go nie zmieni. **Ekran powitalny:** pierwszy start z pendrive'a pyta o język, motyw i o to, czy zainstalować K1, czy używać go z pendrive'a. **Instalator:** ocena każdego dysku, dokończenie albo usunięcie resztek po przerwanej instalacji i lista, która odświeża się po włożeniu albo wyjęciu dysku. **Aplikacje:** Firefox i Discord w języku K1, Firefox także w jego jasnym albo ciemnym motywie; Sklep pobiera aplikację w języku systemu, gdy ma ona osobną wersję. **ThinkPad X230:** sesja nie ostrzega już o szybkiej grafice, której karta tego laptopa nie ma. Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian. Szczegóły — wpis wersji Beta niżej (ADR 0100–0103).

Opis w K1: K1 mówi teraz także po angielsku (wybór w Ustawieniach, sekcja Wygląd), a przeglądarka bierze jego język i motyw. Start z pendrive'a wita wyborem języka i motywu, a Instalator mówi przy każdym dysku, co da się na nim zrobić.

## [0.28.0] BETA — 2026-12-22

**Wydanie gałęzi Beta: K1 po angielsku, ekran powitalny przy starcie z pendrive'a i Instalator, który przy każdym dysku mówi, co da się na nim zrobić.**

**Dwa języki:** cały K1 mówi po polsku albo po angielsku — wybór na ekranie powitalnym i w Ustawieniach → Wygląd, zmiana działa od razu we wszystkich oknach. Firefox, Discord i foldery pobranych plików idą za językiem K1, a Firefox bierze też jego jasny albo ciemny motyw, także przy otwartym oknie. **Ekran powitalny:** pierwszy start z pendrive'a pyta o język, motyw i o to, czy zainstalować K1, czy używać go z pendrive'a; Instalator otwiera się w tym samym miejscu. **Instalator:** pod każdym dyskiem jest zdanie, co K1 może na nim zrobić, lista odświeża się sama, a wybrany język i motyw przechodzą na zainstalowany dysk. **Przeglądarka na X230:** sesja nie ostrzega już o szybkiej grafice, której karta tego laptopa nie ma.

Opis w K1: K1 mówi teraz także po angielsku (wybór w Ustawieniach, sekcja Wygląd), a przeglądarka bierze jego język i motyw. Start z pendrive'a wita wyborem języka i motywu, a Instalator mówi przy każdym dysku, co da się na nim zrobić.

### Dodane
- **Język angielski** (ADR 0100; `src/wspolne/k1_jezyk.c`, `jezyki/angielski/`): polski tekst zostaje w kodzie, angielski stoi w tabeli obok. Budowa odmawia, gdy choć jeden tekst nie ma pary (`scripts/jezyki.py`). Kod, dziennik, raport i nazwy części systemu są nadal po polsku.
- **Język i motyw przed otwarciem danych** (`src/nadzorca/jezyk.c`): kopia obu na partycji startowej, więc ekran hasła, ekran ratunkowy i pierwszy start po instalacji są od razu takie, jak wybrano. Menu startowe i ekran awarii pokazują oba języki.
- **Ekran powitalny** (#114, ADR 0101; `src/gui/powitanie.c`): język, motyw, „Zainstaluj K1” albo „Używaj z pendrive'a”; mysz i klawiatura, lekkie animacje. Pokazuje się tylko, dopóki na pendrivie nie ma danych.
- **Ocena dysków w Instalatorze** (ADR 0102; `ocena.c`): czy K1 zmieści się obok obecnego systemu, ile brakuje, w której partycji albo dlaczego tylko cały dysk; podpowiedź, gdy dyski chowa kontroler RAID.
- **Język i motyw K1 w sesjach** (ADR 0103; `src/strefa/gosc/jezyk.c`, `motyw.c`): Firefox i Discord po polsku albo po angielsku, foldery „Pobrane” / „Downloads” z tymi samymi plikami, motyw bez ponownego otwierania okna.
- **Wersje językowe w Sklepie:** osobny katalog angielski i druga tabela pakietów dla aplikacji, która ma osobną wersję angielską. K1 pobiera wersję swojego języka w tle, a gdy jej nie ma — domyślną.
- **`README.en.md`** i angielska część `SECURITY`; zasada dwóch języków i przepis w `AGENTS.md`.

### Zmienione
- **Lista dysków w Instalatorze** przewija się i odświeża po włożeniu albo wyjęciu dysku; z góry zaznacza dysk, na którym K1 nikomu nic nie zabiera. System kopiuje z tego pendrive'a, z którego wystartował, także gdy włożone są dwa.
- **Słowo potwierdzenia** przy kasowaniu dysku to po angielsku „DELETE”.

### Naprawione
- Okienko „rysuje procesorem” nie pokazuje się na komputerze, którego karta nie ma szybkiej grafiki (ThinkPad X230) — mówią o tym Ustawienia → Przeglądarka.
- Strefa w maszynie wirtualnej bez wsparcia procesora (emulacja) nie kończy się już sama po kilku sekundach pracy: ponowienia dostępu do urządzenia liczą się na sekundę (`src/strefa/kvm.c`). Na laptopach nic się nie zmienia.
- Resztka po przerwanej instalacji (jedna z dwóch partycji K1) jest rozpoznawana: można zainstalować K1 w jej miejscu albo ją usunąć.

### Porządki
- Sprawdzanie komunikatów od nadzorcy i jego test podzielone na mniejsze części (`k1_kom_nadzorca.c`, `test_komunikat_jezyk.c`).
- Nazwy folderów sesji są w jednym miejscu (`sesja_folder`), zamiast w ustawieniach Firefoksa, agencie i kompozytorze osobno.

## [0.27.1] — 2026-12-22

**Przeniesienie z Bety (`0.27.0 BETA`): szybsze sesje przeglądarki i Discorda, płynniejsza grafika kartą, szybszy zapis danych i pierwszeństwo dla obrazu, myszy i dźwięku.**
Wydanie gałęzi Głównej z najnowszą wersją Beta `0.27.0 BETA`. **Sesje:** zwykła praca w przeglądarce i Discordzie — dysk, sieć, dźwięk, grafika — dużo rzadziej przerywa maszynę strefy. **Grafika kartą:** strefa wysyła karcie następną klatkę, nie czekając na odpowiedź o poprzedniej. **Dane:** szyfrowanie skarbca i sprawdzanie aplikacji ze Sklepu używa szybkich instrukcji procesora. **Miejsce:** pliki usunięte w sesji oddają miejsce na dysku K1. **Płynność:** obraz, mysz i dźwięk mają pierwszeństwo przed pracą w tle. **Jądro:** włączone opcje, które przyspieszają codzienną pracę i lepiej radzą sobie z małą ilością wolnej pamięci, oraz sterowniki trackpointa, wentylatora i kontrolerów USB AMD. Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian. Szczegóły — wpis wersji Beta niżej (ADR 0099).

Opis w K1: Szybsze sesje przeglądarki i Discorda, płynniejsza grafika kartą i szybszy zapis danych. Obraz, mysz i dźwięk mają pierwszeństwo przed pracą w tle, a pliki usunięte w sesji oddają miejsce na dysku.

## [0.27.0] BETA — 2026-12-22

**Wydanie gałęzi Beta: szybsze sesje przeglądarki i Discorda, płynniejsza grafika kartą, szybszy zapis danych i pierwszeństwo dla obrazu, myszy i dźwięku.**

**Sesje:** przeglądarka i Discord działają w osobnej maszynie, a każde wyjście z niej do K1 kosztuje czas; teraz zwykła praca — dysk, sieć, dźwięk, grafika — prawie wcale z niej nie wychodzi. **Grafika kartą:** strefa wysyła karcie następną klatkę, nie czekając na odpowiedź o poprzedniej. **Dane:** szyfrowanie i sprawdzanie danych używa szybkich instrukcji procesora; zapisane bajty są dokładnie takie same. **Miejsce:** pliki usunięte w sesji oddają miejsce na dysku K1. **Płynność:** gdy strona w tle liczy na wszystkich procesorach, mysz, okna i dźwięk mają pierwszeństwo. **Jądro:** włączone opcje, które przyspieszają codzienną pracę i lepiej radzą sobie z małą ilością wolnej pamięci.

Opis w K1: Szybsze sesje przeglądarki i Discorda, płynniejsza grafika kartą i szybszy zapis danych. Obraz, mysz i dźwięk mają pierwszeństwo przed pracą w tle, a pliki usunięte w sesji oddają miejsce na dysku.

### Dodane
- **Cień rejestrów virtio** (ADR 0099; `src/strefa/mmio.c`, `kvm.c`): strefa czyta rejestry urządzeń z pamięci tylko do odczytu, bez wychodzenia do VMM-a; zapis nadal sprawdza VMM.
- **`VIRTIO_RING_F_EVENT_IDX` i `VIRTIO_RING_F_INDIRECT_DESC`** (`virtq.c`): obie strony mówią dokładnie, kiedy je obudzić, a długa prośba dysku zajmuje jedno miejsce kolejki.
- **Potok próśb do karty** (`gpu_potok.c`, `gpu_kanal.c`): do 64 strumieni i 4 MiB w drodze między VMM-em a pośrednikiem grafiki; wyniki po kolei.
- **Szyfr skarbca w AVX2 i SSE2** (`src/skarbiec/szyfr.c`): XChaCha20-Poly1305 bajt w bajt zgodny z Monocypherem, który zostaje wzorcem w teście. Format skarbca bez zmian.
- **Zwalnianie miejsca** (`VIRTIO_BLK_F_DISCARD`; `dysk.c`, `dane.c`, `gosc/dysk.c`): strefa zgłasza wolne miejsce 90 s po starcie i co godzinę, a skarbiec usuwa całe kawałki paczkami (zamyka lukę z R87).
- **Pierwszeństwo procesora** (`k1_klatka`, `profile.c`): wejście, ekran, pulpit, dźwięk, dekoder filmów i pośrednik grafiki — nice −10 i odcinek 1 ms; wątki urządzeń VMM-a −4; procesory strefy i programy 0.

### Zmienione
- **Opcje jądra K1 i stref** (na zgodę właściciela także z list odrzuconych): `PREEMPT`, `JUMP_LABEL`, `LRU_GEN`, `BQL`, `CRC_OPTIMIZATIONS`, a w K1 także `SQUASHFS_FILE_DIRECT` z dekompresją na każdym procesorze, `X86_X2APIC` z `IRQ_REMAP`, `MQ_IOSCHED_DEADLINE`, `X86_UMIP`, `X86_MCE` oraz sterowniki trackpointa, wentylatora ACPI i kontrolerów USB AMD.
- **Budzenie dysku i karty strefy** (`powiadomienia.c`): KVM budzi ich wątki wprost, bez pośredniego wątku.
- **Składanie obrazu** (`src/grafika/k1_nakladanie.h`): mieszanie pikseli w SSE2, wynik co do bitu ten sam.
- **SHA-256** (`k1_sha256.c`): instrukcje procesora, gdy je ma, i szybszy zwykły kod — tym skrótem VMM sprawdza aplikacje ze Sklepu.

### Porządki
- Łącze VMM-a z pośrednikiem grafiki podzielone na trzy małe pliki: łącze (`gpu_lacze.c`), kanał (`gpu_kanal.c`) i potok (`gpu_potok.c`).
- Z list odrzuconych opcji jądra usunięte wpisy, których powód już nie istnieje; powód każdej włączonej opcji stoi przy niej w `jadro/*.config`.
- Programy K1 budują się na wszystkich procesorach (`scripts/zbuduj-obraz.sh`), a nie na jednym.

## [0.26.1] — 2026-12-22

**Przeniesienie z Bety (`0.26.0 BETA`): dźwięk po każdym starcie, plany zasilania i wybór odświeżania ekranu, sprawniejsze sesje i Sklep gotowy na nowe aplikacje.**
Wydanie gałęzi Głównej z najnowszą wersją Beta `0.26.0 BETA` (ma w sobie też zmiany z `0.25.12 BETA`). **Dźwięk:** K1 bierze kartę dźwiękową dopiero wtedy, gdy jest gotowa, i uruchamia ją od nowa, gdy zniknie albo nie odpowie; jądro ma sterownik kodeka HDMI Intela, bez którego IdeaPad wyciszał głośniki (#127). **Start:** części systemu budzą się na zdarzenia zamiast czekać stały czas, a pulpit po haśle rysuje się raz, od razu w zapisanej rozdzielczości. **Zasilanie i ekran:** plany zasilania w Ustawieniach → Bateria, wybór odświeżania w Ustawieniach → Ekran, stan każdej karty graficznej (pracuje, śpi, odłączona). **Sieć:** karta, która po Windowsie nie odpowiada, jest uruchamiana ponownie, a Ustawienia mówią o niej wprost (#123). **Sesje:** większe odczyty obrazów w osobnych wątkach i zapis danych sesji paczkami; okno sesji całe pod innym oknem przestaje rysować; serwer, który milczy, daje błąd po 20 sekundach. **Sklep:** przyjmie też zwykłe programy z pakietów Debiana, a długie listy się przewijają. **Bezpieczeństwo:** programy, które mówią z kartą graficzną, mogą użyć tylko 21–33 potrzebnych wywołań jądra zamiast około 150. Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian; plan zasilania to osobny obiekt w skarbcu, który starsze wersje pomijają. Szczegóły — wpisy wersji Beta niżej.

Opis w K1: Dźwięk po każdym starcie, także na IdeaPadzie. Plany zasilania i wybór odświeżania ekranu w Ustawieniach, stan kart graficznych, ponowne uruchamianie karty sieciowej, która nie odpowiada. Sprawniejsze sesje przeglądarki i Discorda, niższy pobór mocy oraz Sklep przygotowany na nowe aplikacje.

## [0.26.0] BETA — 2026-12-22

**Wydanie gałęzi Beta: dźwięk po każdym starcie, Sklep gotowy na nowe aplikacje, sprawniejszy dysk przeglądarki i Discorda, ciaśniejsze klatki programów z kartą graficzną i uporządkowana dokumentacja.**

**Dźwięk po starcie:** jądro włącza kartę dźwiękową wyciszoną i dopiero na końcu pozwala ją włączyć; K1 brał ją czasem o chwilę za wcześnie i grał w wyciszoną kartę do następnego startu. Teraz bierze ją dopiero gotową, a gdy karta zniknie i wróci albo nie odpowie za pierwszym razem, uruchamia ją od nowa sam. **Start:** części systemu budzą się na zdarzenia zamiast czekać po stałe ułamki sekundy, a nadzorca nie stoi już za kartą graficzną, klawiaturą ani kartą dźwiękową. **Sklep:** każda nowa aplikacja to teraz wiersze w tabelach — także zwykły program z pakietów Debiana, nie tylko paczka producenta jak Discord. Okno Sklepu i Ustawienia → Aplikacje przewijają listę, gdy się nie mieści. **Sesje:** VMM czyta obraz przeglądarki i aplikacji większymi porcjami i w osobnych wątkach, więc wolny dysk albo pendrive nie zatrzymuje okna, myszy ani dźwięku; dane sesji, która pamięta, zapisują się paczkami po 16 kawałków zamiast po jednym. Strona, której serwer milczy, dostaje błąd po 20 sekundach zamiast po ponad dwóch minutach. **Bezpieczeństwo:** programy, które mówią z kartą graficzną, mogą użyć tylko tych wywołań jądra, których naprawdę potrzebują (21–33 zamiast całego zbioru około 150); pięć pozycji z listy ryzyk zamkniętych. Wygląd K1 bez zmian; ile zyskują sesje na prawdziwym dysku, powie pomiar na laptopach.

Opis w K1: Dźwięk po każdym starcie (karta dźwiękowa brana dopiero gotowa), Sklep przygotowany na nowe aplikacje, sprawniejszy dysk przeglądarki i Discorda oraz węższe uprawnienia programów, które używają karty graficznej.

### Dodane
- **Program aplikacji ze Sklepu z warstwy albo z paczki** (ADR 0097; `src/strefa/gosc/aplikacja.h`): wiersz `K1_APL_STREFY` mówi, skąd jest program (`WARSTWA` — pakiety Debiana, `PACZKA` — producent, dane w `K1_APL_PACZKI`), i jaki ma silnik (`CHROMIUM` z argumentami i osłonami Chromium albo `ZWYKLY`). Aplikacja próbna ma prawdziwe okno na Waylandzie (`testy/strefa/okno_probne.c`), a `test-sklep.sh` przechodzi z nią całą drogę: instalacja, okno, kliknięcie, aktualizacja, usunięcie.
- **Komplet aplikacji** (`scripts/sprawdz-aplikacje.py`): mówi, czego nowej aplikacji brakuje (ikona, tabela pakietów, wersja, program, test, opis) i gdzie to dopisać; przepis w `AGENTS.md` sprawdza `testy/host/test_aplikacje_sklepu.sh`. `wersje-aplikacji.py --nowa` zakłada wiersz, a katalog testowy powstaje dla każdej aplikacji.
- **Przewijane listy** (`src/przybornik/k1_przewijane.{h,c}`): Sklep i Ustawienia → Aplikacje — kółko myszy i dwa palce na touchpadzie, cienki pasek pokazuje miejsce na liście; elementy poza widokiem nie trafiają do opisu ekranu (`k1_el_widok`).
- **Listy wywołań karty graficznej** (`src/nadzorca/ioctle_karty.h`): `ekran` 23, `filmy` 21, `posrednik` 33 numery `ioctl` zamiast całego typu; `scripts/sprawdz-ioctle.py` porównuje je z gotowymi programami przy każdej budowie. Filtr wywołań to osobny moduł `k1_filtr` z testem na hoście.

### Zmienione
- **Obrazy stref** (`src/strefa/blk.c`, `blk_prosba.{h,c}`): cztery wątki odczytu, jeden odczyt na prośbę gościa (do 1 MiB w części) zamiast po 4 KiB, bez trzymania zamka maszyny. Jedna sprawdzana prośba dla obrazu, warstwy ze Sklepu i dysku sesji.
- **Przerwania urządzeń strefy** (`virtq.c`, `mmio.c`): tylko gdy gość ich chce (`VRING_AVAIL_F_NO_INTERRUPT`); licznik wysłanych i zbędnych w logu na końcu maszyny.
- **Zapis dysku sesji** (`src/strefa/dysk.c`, `src/skarbiec/magazyn.c`): 16 kawałków w paczce i jedno zatwierdzenie na dysku dla całej paczki; odpowiedź „zapisane” idzie dopiero po nim. Format skarbca bez zmian; przerwanie zasilania w środku paczki zostawia stan sprzed niej (`test_odcinki`: 605 przerwań).
- **Połączenia stref** (`src/strefa/polaczenia.c`): limit łączenia 20 sekund (`test-most.sh`: serwer, który nigdy nie odpowiada).
- **Numery dekoderów filmów i pośredników** liczone z tabel usług, aplikacji i stref; numer powtórzony albo pominięty zatrzymuje budowę (granica: 30 stref).
- **Pliki od producentów kart** (`scripts/oprogramowanie-kart.sh`): gdy serwery z pojedynczymi plikami nie odpowiadają, budowa bierze je z całego wydania linux-firmware na kernel.org; sumy sprawdza tak samo.

### Naprawione
- **Brak dźwięku po niektórych startach** (ADR 0098; `src/nadzorca/dzwiek_karta.c`): karta jest gotowa dopiero ze swoim ostatnim węzłem — kontrolkami; usługa dźwięku dostaje je razem z węzłem odtwarzania albo nic. Test `test-karta-dzwieku.sh` odłącza i podłącza sterownik dziesięć razy i czyta z karty, czy gra.
- **Karta dźwiękowa, która zniknęła i wróciła,** zostawała wyciszona, a usługa kręciła się w kółko na jej starym węźle: teraz zamyka go i startuje z nową kartą.
- **Kontroler dźwięku, którego kodek nie odpowiedział przy starcie,** dostaje dwie kolejne próby (`karta_ratunek.c` — ta sama droga co dla karty sieciowej).

### Zmienione przy starcie (ADR 0098)
- Sen kodeka (pierwszy dźwięk, zmiana w gnieździe) sprawdzany w stanie urządzenia zamiast stałych 1,5 s: `DZWIEK_OBUDZ` z a = 1. Kontrolki karty zapisywane przy każdym jej obudzeniu. Gniazdo, które miga, nie przerywa dźwięku za każdym razem.
- Pulpit po haśle rysuje się raz, od razu w zapisanej rozdzielczości: ekran wita nowe programy dopiero, gdy zna rozmiar obrazu (`powitaj_nowych`). Wcześniej zdarzało się, że najpierw rysował się w starej, a Ctrl+Alt+Del w tej chwili nic nie robił.
- Zdarzenia jądra słuchane przed startem usług; ekran, pulpit i wejście budzi to, na co czekają (`uslugi_obudz`); karta graficzna bez ekranu wchodzi w grę dopiero po 1,5 s. Węzły karty dźwiękowej otwiera proces potomny (`dziecko.c`).
- „Kto na co czeka przy starcie” — jedna tabela w `docs/ARCHITEKTURA.md`.

### Porządki
- Lista ryzyk: R56, R81, R88, R95 i R133 zamknięte, R18, R82, R98, R100, R128 i R135 zawężone, kolumna „Plan” bez wersji, które minęły.
- Dokumenty nadzorcy, pulpitu, aplikacji, strefy, szybkiej grafiki, pośrednika, Sklepu i skarbca opisują stan zamiast historii wersji (ADR 0095). Ustawienia, Zasoby oraz Pliki z Podglądem mają własne dokumenty; tabela uprawnień każdej klatki jest spisana od nowa z kodu.
- Prośby pulpitu do nadzorcy w osobnym module (`prosby_pulpitu.c`), karta dźwiękowa osobno od kanałów klientów.
- `docs/MAPA-KODU.md` ma każdy moduł w jednym wierszu, czego pilnuje `sprawdz-czytelnosc.py`.
- Powtarzalna budowa (#57): biblioteki Mesy i FFmpega dostają w obrazach stref czas commita, a nie chwili swojej budowy, więc ten sam commit daje te same obrazy bajt w bajt.
- `scripts/sprawdz-powtarzalnosc.sh` nie pobiera drugi raz plików kart: druga budowa bierze je z pierwszej i sprawdza te same sumy.

## [0.25.12] BETA — 2026-12-21

**Wydanie gałęzi Beta: plany zasilania i karty graficzne w Ustawieniach, wybór odświeżania ekranu, dźwięk na IdeaPadzie, sieć po zmianie trybu kart w Windowsie i mniej pracy karty, której nikt nie widzi.**
**Plany zasilania (#123):** Ustawienia → Bateria ma zakładki „Stan” i „Zasilanie”, a na komputerze bez baterii jest sekcja „Zasilanie”. Plan wybiera się z listy tak jak Skalę: Automatyczny (na baterii oszczędza, z zasilaczem zrównoważony), Oszczędzanie energii, Zrównoważony, Wysoka wydajność. Plan ustawia procesor, turbo, tryb wentylatorów laptopa i to, ile klatek na sekundę rysują okna sesji; wybór zostaje w skarbcu. **Odświeżanie ekranu:** Ustawienia → Ekran mają obok rozdzielczości listę „Odświeżanie”; domyślnie jest największe, jakie podaje ekran — także gdy sam ekran zaleca niższe. **Karty graficzne:** ta sama sekcja i Zasoby mówią o każdej karcie, czy pracuje, czy śpi i dlaczego — także o śpiącej, bez sterownika i odłączonej trybem „Eco” z Windowsa; druga karta może spać (domyślnie) albo być zawsze gotowa. **Sieć (#123):** karta, która po Windowsie nie odpowiada, dostaje od K1 ponowne uruchomienie; gdy to nie pomoże, Ustawienia → Sieć mówią o niej wprost i mają przycisk „Uruchom kartę ponownie”. **Dźwięk (#127):** jądro ma sterownik kodeka HDMI Intela, bez którego IdeaPad widział słuchawki w pustym gnieździe i wyciszał głośniki. **Pobór mocy:** okno sesji całe pod innym oknem przestaje rysować, otwarte Zasoby nie trzymają już drugiej karty obudzonej, kamera i Bluetooth bez sterownika śpią. **Raport** ma dział „Energia”: co ustawił plan, jak głęboko śpi procesor i ile mocy biorą laptop, procesor i karty. Formaty danych na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian; w skarbcu dochodzi osobny obiekt z planem i wartość odświeżania w wolnym miejscu ustawień — starsze wersje K1 oba pomijają.

Opis w K1: Plany zasilania i wybór odświeżania ekranu w Ustawieniach, stan każdej karty graficznej, dźwięk na IdeaPadzie, ponowne uruchamianie karty sieciowej, która nie odpowiada, i niższy pobór mocy sesji.

### Dodane
- **Plany zasilania** (ADR 0096; `k1_energia.{h,c}`, `src/nadzorca/energia.c`, `energia_ust.c`, `src/aplikacje/ustawienia/bateria_zasilanie.c`): plan to jeden wiersz tabeli — EPP albo governor, turbo (`no_turbo` / `boost`), `platform_profile` i klatki stref. Komunikaty `ENERGIA_STAN`, `ENERGIA_USTAW`, `KLATKI_STREF`, `ZASOBY_KARTA_STAN`, `SIEC_KARTA` (typy 281–285). Jądro: `ASUS_WMI`, `ASUS_NB_WMI`, `ASUS_ARMOURY` (z ustawień firmware K1 tylko czyta, czy druga karta jest odłączona).
- **Wybór odświeżania ekranu** (`src/ekran/tryby.{h,c}`, `drm.c`, `src/aplikacje/ustawienia/ekran.c`): lista „Odświeżanie” z wartościami, które karta podaje przy obecnej rozdzielczości, i „Największe (N Hz)” na górze. Tryb, którego karta nie przyjmie, K1 pomija i bierze wolniejszy. Ustawienie `K1_UST_ODSWIEZANIE`, komunikat `ODSWIEZANIE` (typ 286), test `test_tryby`.
- **Stan kart graficznych** (`karta_stan.c`, `karta_pomiar.c`): lista kart z magistrali PCI (także bez sterownika), odświeżana, gdy karta pojawi się albo zniknie; stan z plików, których odczyt karty nie budzi.
- **Karta sieciowa, która nie odpowiada** (`siec_ratunek.c`, `src/aplikacje/ustawienia/siec_brak.c`): pół minuty po starcie K1 uruchamia od nowa sterownik karty z jej resetem, a potem odłącza ją od magistrali PCI i szuka jeszcze raz; po nieudanych próbach — komunikat i przycisk.
- **Raport** (`raport_energia.c`, `raport_sprzet.c`, `linia_jadra.c`): dział „Energia” z próbkami poboru mocy z ostatnich 5 minut, przełączniki radia i ostatnie wiersze jądra o kartach; adresy MAC i IP są z nich usuwane (`test_linia_jadra`).

### Zmienione
- **Tryb ekranu przy starcie:** największe odświeżanie zalecanej rozdzielczości zamiast trybu zalecanego przez monitor (`drm.c`).
- **Klatki stref** (`src/ekran/klatki_stref.c`, `src/strefa/okno.c`, `gosc/kms.c`, kompozytor): okno strefy zakryte w całości przez sekundę wstrzymuje klatki jak zminimalizowane; plan ogranicza je niższym odświeżaniem ekranu gościa (EDID), więc strefa w ogóle nie rysuje nadmiarowych klatek.
- **Składanie ekranu** (`scena.c`): pod nieprzezroczystym oknem ekran nie składa tapety ani niższych okien.
- **Podświetlenie, filmy i szybka grafika** po późnym starcie sterownika karty: sprawdzane jeszcze raz, gdy karta się pojawi, zamiast tylko przy starcie.
- **Pobór mocy w Zasobach i okienku baterii** — odczyt co 2 s (było co 5 s), liczba bez wygładzania.
- **USB** (`energia_usb.c`): urządzenia bez sterownika (kamera, Bluetooth, czytnik linii papilarnych) śpią; klawiatury, myszy i koncentratory — nigdy.

### Naprawione
- **IdeaPad bez dźwięku (#127)** (`jadro/k1.config`): `SND_HDA_CODEC_HDMI_INTEL`.
- **Zasoby budziły drugą kartę graficzną AMD** (`karta_pomiar.c`): każde pytanie o taktowanie odsuwa sen karty o 5 s, a Zasoby pytały co sekundę — obudzona raz nie zasypiała, póki okno było otwarte. Teraz pytana jest tylko karta ekranu i ta, która pracuje.
- **Obciążenie i taktowanie kart Intela w Zasobach** nieznane od 0.25.7 — katalog karty otwierał się tylko dla AMD.

### Porządki
- Nazwy modeli kart w jednym miejscu (`src/aplikacje/zasoby/modele.c`) dla Zasobów i Ustawień; okresowe odpytywanie kart i sieci zastąpione zdarzeniami jądra (`uevent.c`).

## [0.25.11] — 2026-12-21

**Przeniesienie z Bety (`0.25.10 BETA`): niższy pobór mocy na pulpicie i w strefach oraz szybsza, płynniejsza akceleracja GPU (także domyślnie w Discordzie).**
Wydanie gałęzi Głównej z wersją `0.25.10 BETA` (z jądrem Linux 7.3.10 z wydania 0.25.9). **Energia (#45):** procesor z dynamicznym taktowaniem (`schedutil` / `powersave` zamiast stałego `performance`), oszczędzanie łączy SATA, usypianie bezczynnych urządzeń PCI według bezpiecznej listy klas (bez kart graficznych i mostków), na baterii oszczędny, na zasilaczu wydajny procesor; Zasoby nie budzą uśpionej drugiej karty; nadzorca, ekran, pulpit, VMM strefy i program w strefie bez pustych wybudzeń. **Grafika:** zmaksymalizowane okno strefy w 100 % na warstwie karty bez przerysowywania reszty ekranu, na AMD bez podwójnego PRIME, płot karty w tej samej prośbie, kolejka `virtio-gpu` 512, równe tempo klatek przy 144 Hz; Discord domyślnie z szybką grafiką. Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian.

Opis w K1: Niższy pobór mocy: dynamiczne taktowanie procesora, usypianie urządzeń, mniej pustych wybudzeń. Szybsza i płynniejsza akceleracja grafiki, także w Discordzie.

## [0.25.10] BETA — 2026-12-21

**Wydanie gałęzi Beta: niższy pobór mocy na pulpicie i w strefach oraz szybszy, płynniejszy tor akceleracji GPU (także domyślnie w Discordzie).**
**Energia (#45):** jądro K1 przełącza procesor w tryb dynamicznego taktowania (`schedutil` / `powersave` — wcześniej przez błąd konfiguracji trzymało procesory stale w trybie `performance`) i włącza oszczędzanie energii łączy SATA (`LPM`). Nadzorca włącza usypianie nieaktywnych urządzeń PCI (dyski, sieć, dźwięk, kontrolery USB — bez kart graficznych i mostków) oraz przełącza preferencję energii procesora (EPP) na `balance_power` na baterii i `balance_performance` na zasilaczu. Zasoby nie budzą uśpionej drugiej karty graficznej co sekundę. Usunięto puste okresowe wybudzenia w nadzorcy, ekranie, pulpicie, VMM-ie stref i programie startowym stref (`gosc`), a zminimalizowane strefy odpytują balon rzadziej. **Akceleracja GPU:** zmaksymalizowane okno przeglądarki lub Discorda idzie w 100 % warstwą karty bez kopiowania dolnych wierszy przez procesor i bez zbędnego odświeżania płaszczyzny głównej, gdy pulpit się nie zmienia; próbkowanie koloru paska okna na karcie AMD używa ładowania strumieniowego. Pośrednik grafiki AMD nie eksportuje i nie importuje każdego nowego bufora dwa razy przez PRIME, sprawdzenie zawieszenia karty przy płotach nie wywołuje ioctl przy każdym pojedynczym płocie, płoty `SUBMIT_3D` jadą w jednym komunikacie `POSR_PROSBY`, kolejka sterująca `virtio-gpu` ma 512 miejsc (było 128), a kompozytor strefy odmierza klatki z dokładnością do mikrosekund (`ppoll`, bez drżenia 144 Hz). **Discord:** domyślnie włączona szybka grafika w wierszu `K1_STREFY`, żeby nie rysował procesorem (Chromium). Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian.

Opis w K1: Niższy pobór mocy (taktowanie procesora, usypianie urządzeń PCI, mniej pustych wybudzeń, uśpiona druga karta nietknięta przez Zasoby) i szybsza, płynniejsza akceleracja GPU (bez kopiowania zmaksymalizowanych okien, szybszy most AMD, kolejka 512, równe tempo 144 Hz, szybka grafika w Discordzie).

### Dodane
- **Zarządzanie energią w nadzorcy** (`src/wspolne/k1_energia.{h,c}`, `src/nadzorca/energia.c`): przy starcie nadzorca ustawia `power/control = auto` dla bezpiecznej listy klas PCI (SATA, NVMe, sieci, dźwięku, kontrolerów USB, SMBus, I2C, SDHC — nigdy kart graficznych, mostków ani urządzeń HID) przez tymczasową odłączoną kopię montowania sysfs (`open_tree` + `mount_setattr`) oraz ustawia `scaling_governor = powersave` i dynamiczny `energy_performance_preference` (`balance_power` na baterii, `balance_performance` na zasilaczu) dla procesorów z aktywnym HWP / `amd-pstate-epp`. Test na hoście `test_energia`.
- **Ochrona snu dGPU w Zasobach** (`k1_karta_uspiona` w `k1_karta_pomiar.{h,c}`, `src/nadzorca/karta_pomiar.c`): przed odczytem taktowania i obciążenia karty AMD nadzorca sprawdza `device/power/runtime_status` — uśpionej karty (`suspended`) nie budzi. Rozszerzony `test_karta_pomiar`.

### Zmienione
- **Konfiguracja jądra** (`jadro/k1.config`): `CONFIG_CPU_FREQ_DEFAULT_GOV_SCHEDUTIL=y`, `CONFIG_CPU_FREQ_GOV_POWERSAVE=y` (wcześniej `allnoconfig` wybierał `PERFORMANCE` jako domyślny) oraz `CONFIG_SATA_MOBILE_LPM_POLICY=3` (`med_power_with_dipm`). Bez `CONFIG_AMD_PMC` (wymaga `CONFIG_SUSPEND`, wyłączonego w K1) i bez osłabiania KSPP.
- **Zerokopiowanie warstwy karty** (`src/ekran/warstwa.c`, `scena.c`, `strefy_kolor.c`): margines cienia dolnego paska (`K1_PANEL_MARGINES`) nie przycina już pasa warstwy zmaksymalizowanego okna strefy; przy czystej płaszczyźnie głównej ekran wykonuje atomową wymianę samej nakładki bez zapisu płaszczyzny głównej (`warstwa_moze_bez_glownej`, `warstwa_wymiana(..., 1)`); próbkowanie koloru paska ramki na buforach `amdgpu` używa ładowania strumieniowego (`odczyt_strumieniem`).
- **Szybszy most GPU i kolejka 512** (`k1_posrednik.{h,c}`, `src/posrednik/{amd.c,main.c,prosby.c,plot.c}`, `k1_kom_posrednik.c`, `src/strefa/{virtq.{h,c},mmio.{h,c},gpu.c,gpu_most.{h,c},gpu_lacze.c}`):
  - bufory AMD (`GEM_NEW`) zostają bezpośrednio w pliku karty kontekstu gościa (`o->gdzie = g`) bez podwójnego eksportu/importu PRIME — promocja do pliku domowego dopiero przy użyciu przez inny kontekst albo zamknięciu kontekstu twórcy;
  - `rodzina->winny()` przy zwykłym zakończeniu płotu wywoływane najwyżej raz na sekundę na kontekst gościa (przy błędach płotu i w testach — natychmiast);
  - płot `SUBMIT_3D` sklejony w polach `b, c, d` komunikatu `K1_KOM_POSR_PROSBY` (jedna wiadomość zamiast dwóch na każde zgłoszenie z płotem; samodzielny `K1_KOM_POSR_PLOT` zostaje zgodny);
  - `virtio-gpu` oferuje kolejkę 512 miejsc (`VQ_GPU_MAKS`, przy zachowaniu limitu 128 deskryptorów w jednym łańcuchu i zwartym `struct czeka` w `gpu_lacze.c`).
- **Tempo klatek kompozytora strefy** (`src/strefa/kompozytor/main.c`): odliczanie klatek w mikrosekundach (`KLATKA_US`, `ppoll`) zamiast zaokrąglenia do pełnych milisekund (eliminuje drżenie rytmu na 144 Hz).
- **Discord** (`src/wspolne/k1_uslugi.h`): domyślna wartość `grafika = 1` w wierszu `DISCORD` (nowa instalacja uruchamia szybką grafikę od razu; wcześniej ręczne włączenie w Ustawieniach → Aplikacje).

### Naprawione
- **Puste wybudzenia w spoczynku (#45):**
  - `nadzorca/main.c`: `czas_czekania()` wydłuża `poll` z 1 s do 10 s na cichym pulpicie (bez otwartych Ustawień, Zasobów i Instalatora);
  - `ekran/main.c`, `pomiar.c`: `poll(..., -1)` zamiast budzenia co 250 ms, z dokładnym terminem logu kursora i pomiaru;
  - `gui/main.c`, `dzwiek.c`: przy wyłączonych sekundach zegara sen do pełnej minuty zamiast co sekundę;
  - `strefa/powiadomienia.c`, `gpu_lacze.c`: nieskończony `poll(..., -1)` zamiast wybudzeń co 1 s (w `powiadomienia.c` z osobnym `eventfd` końca);
  - `strefa/main.c`, `balon.c`, `okno.c`: zminimalizowana i spokojna strefa budzi się co 5 s (statystyki balonu co 15 s) zamiast co 1 s;
  - `strefa/gosc/sesja_petla.c`: `signalfd(SIGCHLD)` i zegar monotoniczny 5 s dla `pilnuj()` zamiast stałego 200 ms `poll` (koniec z wybudzeniami 5 Hz w spoczynku i skanami `/proc` w tempie 12–28 Hz przy 60–144 Hz).

## [0.25.9] — 2026-12-21

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Jądro Linux 7.3.10** — poprawki bezpieczeństwa i błędów (było 7.3.9).

## [0.25.8] — 2026-12-21

**Przeniesienie z Bety (`0.25.5 BETA`–`0.25.7 BETA`): prawdziwe obciążenie karty w Zasobach, „Czym rysują sesje”, Aktualizacje bez widoku z pendrive'a, mniej wyścigów w dźwięku i szybkiej grafice, znak Firefoksa i dolny pasek bliżej krawędzi.**
Wydanie gałęzi Głównej z wersją `0.25.7 BETA` (zawiera `0.25.5 BETA` i `0.25.6 BETA`). **Zasoby:** obciążenie karty Intela liczy cały jej sen (X230 nie stoi już na 100 % na pustym pulpicie), a karty AMD — czas, przez który karta naprawdę pracowała nad prośbami K1 (bez skoków 0 ↔ 100 %); część „Czym rysują sesje” mówi dla każdej sesji z szybką grafiką, czy rysuje kartą (ile pracy poszło do karty w 10 s) czy procesorem i dlaczego; wiersz pod procentem na każdej plakietce. **Aktualizacje:** zaraz po starcie i po aktualizacji przez sieć Ustawienia → Aktualizacje nie pokazują widoku z pendrive'a — w czasie próby piszą „Nowa wersja działa na próbę.”, po jej zatwierdzeniu K1 od razu czyta dysk jeszcze raz. **Dźwięk:** pierwszy pełny sen kodeka po starcie, kontrolki tylko z kartą, która się otwiera, ponawiany kanał klienta; przy braku karty log i raport na pendrive mówią, co widzi jądro. **Szybka grafika:** sesja otwarta zaraz po starcie pulpitu czeka (do 10 s) na odpowiedź karty i na koniec poprzedniego pośrednika, zamiast rysować procesorem do zamknięcia. **Wygląd:** znak Firefoksa (bez tła, w kolorze ikon K1) wszędzie, także w Ustawieniach; dolny pasek 4 px nad krawędzią ekranu. **Roboci:** czytelne nazwy przebiegów w Actions. Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian.

Opis w K1: Zasoby pokazują prawdziwe obciążenie karty i czym rysuje każda sesja. Aktualizacje bez widoku z pendrive'a po starcie i po aktualizacji. Mniej wyścigów w dźwięku i szybkiej grafice. Znak Firefoksa, dolny pasek bliżej krawędzi.

## [0.25.7] BETA — 2026-12-20

**Wydanie gałęzi Beta: płynne obciążenie karty AMD w Zasobach, wiersz opisu na każdej plakietce Zasobów, znak przeglądarki w Ustawieniach i dolny pasek bliżej krawędzi.**
**Zasoby:** obciążenie karty AMD skakało co sekundę między 0 a 100 % — K1 brał jedno chwilowe spojrzenie firmware karty. Teraz liczy czas, przez który karta naprawdę pracowała nad prośbami K1 od poprzedniego pomiaru (jądro liczy go osobno dla każdego otwartego pliku karty pośredników grafiki stref): najbardziej zajęta część karty — 3D, filmy albo kopiowanie. Pusty pulpit to 0 %, film i gra — tyle, ile karta faktycznie pracuje. Wiersz pod procentem (rdzenie, pamięć, łącze, taktowanie, stan baterii) jest teraz na każdej plakietce, nie tylko na wybranej. **Ustawienia → Przeglądarka:** znak Firefoksa jak wszędzie indziej zamiast starego globusa (#115). **Dolny pasek** unosi się 4 px nad krawędzią ekranu zamiast 8 px — zmaksymalizowane okno i menu Start zyskują te 4 px (#116). Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian.

Opis w K1: Zasoby: płynne obciążenie karty AMD i wiersz opisu na każdej plakietce. Ustawienia ze znakiem przeglądarki. Dolny pasek bliżej krawędzi.

### Naprawione
- **Obciążenie karty amdgpu** (`k1_karta_pomiar.c`, `karta_pomiar.c`): `k1_karta_fdinfo` czyta liczniki jądra otwartego pliku karty (`drm-engine-<część>: N ns`, plik po `drm-client-id`, karta po `drm-pdev`), nadzorca zbiera je z `/proc/<pid>/fdinfo` pośredników grafiki stref, `k1_karta_obciazenie_pracy` daje najbardziej zajętą część karty w czasie między raportami (plik otwarty w międzyczasie liczony od 0, zamknięty — pominięty). `gpu_busy_percent` / `vcn_busy_percent` zostają tylko na pierwszy raport i po przerwie dłuższej niż 5 s. Test `test_karta_pomiar` (fdinfo amdgpu, dwa pliki, ta sama karta po adresie PCI, „dec” dwa razy, pełna lista).
- **Ustawienia → Przeglądarka** (`src/aplikacje/ustawienia/main.c`): `K1_IK_PRZEGLADARKA` (#115).

### Zmienione
- **Zasoby** (`plakietki.c`): wiersz opisu na każdej plakietce (niewybrana — `tekst3`), nazwa i procent zawsze w górnym wierszu.
- **Dolny pasek** (`src/gui/gui.h`, `main.c`, `menu_start.c`): `DOK_DOL` = 4 px nad krawędzią ekranu (było 8); `test-strefa.sh` — obszar roboczy 800 − 4 − 60 (#116).
- Zrzuty wzorcowe Zasobów, Ustawień i paska po decyzji właściciela.

### Usunięte
- `K1_IK_GLOBUS` (liniowy globus — nikt go już nie rysuje).

## [0.25.6] BETA — 2026-12-20

**Wydanie gałęzi Beta: prawdziwe obciążenie karty w Zasobach, Aktualizacje bez „z pendrive'a” po aktualizacji przez sieć, mniej wyścigów w dźwięku i szybkiej grafice.**
**Zasoby:** obciążenie karty Intela liczy cały jej sen — ThinkPad X230 (Ivy Bridge) w bezczynności śpi w głębszym stanie RC6p, którego K1 nie liczył, więc karta pokazywała 100 % nawet na pustym pulpicie. Karta AMD pokazuje bardziej zajętą część: 3D albo filmy (VCN, gdzie sterownik to podaje — Radeon 680M w Zephyrusie), więc film na YouTube rozpakowywany kartą wreszcie podnosi obciążenie. **Aktualizacje:** po aktualizacji przez sieć nowa wersja startuje na próbę; Ustawienia → Aktualizacje pisały wtedy „z pendrive'a” aż do następnego sprawdzenia. Teraz w trakcie próby piszą „Nowa wersja działa na próbę”, a po jej zatwierdzeniu K1 od razu czyta dysk jeszcze raz i pokazuje aktualizacje przez internet. **Dźwięk:** pierwsze uśpienie kodeka po starcie jest pełne (dźwięk zaraz po starcie budził kodek, zanim ten choć raz zasnął, i Zephyrus potrafił zostać bez głośników do następnego startu); kontrolki karty idą do usługi dźwięku dopiero z kartą, która naprawdę się otwiera; kanał do usługi dźwięku, którego nie udało się wysłać, idzie znowu (pulpit mógł zostać z „Brak karty dźwiękowej” do ponownego startu usługi). Gdy karty nie ma, log i raport na pendrive mówią, co jądro widzi (karty, węzły odtwarzania). **Szybka grafika:** sesja otwarta w pierwszych sekundach po starcie pulpitu — zanim nadzorca zapytał kartę — czeka na odpowiedź (do 10 s, pytanie idzie od razu), zamiast rysować i odtwarzać filmy procesorem do zamknięcia; tak samo czeka, gdy pośrednik jej poprzedniego otwarcia jeszcze się kończy. Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian.

Opis w K1: Zasoby pokazują prawdziwe obciążenie karty (X230 nie stoi już na 100 %, filmy na AMD się liczą). Aktualizacje po aktualizacji przez sieć bez widoku z pendrive'a. Mniej wyścigów: dźwięk po starcie i szybka grafika w sesji otwartej zaraz po starcie.

### Naprawione
- **Obciążenie karty i915** (`k1_karta_pomiar.c`, `karta_pomiar.c`): `k1_karta_sen` sumuje `rc6_residency_ms`, `rc6p_residency_ms` i `rc6pp_residency_ms` (te dwa tylko na kartach z RC6p — Sandy i Ivy Bridge; `gt/gt0/` albo `power/`); test `test_karta_pomiar` (karta śpiąca w RC6p → 0,5 %, zepsuty plik RC6p, brak RC6).
- **Obciążenie karty amdgpu**: większe z `device/gpu_busy_percent` i `device/vcn_busy_percent` (APU z VCN, np. Rembrandt).
- **Aktualizacje po próbie** (`aktualizacja.c`, `rozruch.c`, Ustawienia `aktualizacje.c`, `aktualizacje_siec.c`): `rozruch.c` po rozstrzygnięciu próby woła `akt_po_probie` — nadzorca czyta stan dysku od nowa (`K1_INST_SIEC_STAN`) i do tego czasu wysyła `K1_AKT_FL_SPRAWDZA`; Ustawienia przy `K1_AKT_FL_PROBA` z dyskiem piszą „Nowa wersja działa na próbę.”; `test-m5f.sh` (po aktualizacji): po potwierdzeniu stan bez „próby w toku”.
- **Dźwięk** (`src/dzwiek/kodek.c`): pierwsze zamknięcie węzłów po otrzymaniu karty to pełny sen kodeka (`KODEK_PO_GNIEZDZIE_S`), strumień czekający na pierwsze węzły najpierw je zamyka („pierwszy sen kodeka”).
- **Dźwięk** (`src/nadzorca/dzwiek.c`): kontrolki karty dopiero po udanym otwarciu jej węzła odtwarzania; kanał klienta (gui, Ustawienia, Muzyka, strefa) niewysłany → ponowiony w następnym obiegu; błąd otwarcia węzła w logu raz na rodzaj błędu; „brak karty dźwiękowej (w jądrze: kart N, węzłów odtwarzania M)”.
- **Szybka grafika** (`strefy.c`, `posrednik.c`, `filmy.c`): sesja z szybką grafiką czeka (`czeka_na_karte`, do 10 s, `strefy_na_karte` w pętli) na odpowiedź pytania przy starcie (`posrednik_gotowy`, `filmy_sprawdza`; pytania idą od razu — `posrednik_pytaj_teraz`, `filmy_pytaj_teraz`, pośrednika nigdy naraz z dekoderem filmów), na nowe pytanie, gdy karta szybkiej grafiki jest inna niż ta, o którą pytano, i na koniec pośrednika poprzedniego otwarcia (`posrednik_stary`).

### Dodane
- Raport na pendrive, dział „Dźwięk”: węzły PCM (`pcmC<k>D<u>p|c`) z sysfs.

## [0.25.5] BETA — 2026-12-20

**Wydanie gałęzi Beta: Zasoby mówią, czym naprawdę rysuje każda sesja, Ustawienia → Aktualizacje bez mignięcia „z pendrive'a” po starcie, przeglądarka ze znakiem Firefoksa i nazwy robotów w Actions.**
**Czy sesja rysuje kartą:** Zasoby → Karta graficzna mają teraz część „Czym rysują sesje” — wiersz na każdą otwartą sesję z szybką grafiką i to, co mówi jej ostatni pomiar: „kartą · w 10 s N zgłoszeń pracy karty” (i filmy kartą), „procesorem …” z liczbą obrazów okna, „procesorem: karta nie dała szybkiej grafiki przy starcie”, „procesorem: pośrednik grafiki się zakończył” albo „nic teraz: okno się nie zmienia”. To liczby pracy, którą pośrednik grafiki naprawdę wysłał do karty — wcześniej lista pokazywała sesję już wtedy, gdy jej pośrednik tylko działał. Obciążenie karty AMD w Zasobach to tylko część 3D: 0 % przy stojącym oknie albo filmie rozpakowywanym kartą nie znaczy, że sesja rysuje procesorem. Każda zmiana trafia też do logu nadzorcy, więc „Zapisz raport na pendrive” ją pokazuje. **Aktualizacje:** zaraz po starcie, gdy strefa pobierania pobiera jeszcze katalog Sklepu, Ustawienia → Aktualizacje pokazują „Sprawdzam…”, a nie widok aktualizacji z pendrive'a (#70 tego nie łapał). **Przeglądarka:** zamiast globusa — znak Firefoksa w kolorze ikon K1 (w ciemnym motywie biały), bez tła, w menu Start, na pasku, pulpicie, w przełączniku okien i na ramce okna. **Roboci:** przebiegi w Actions nazywają się „Robot K1 — aktualizacja systemu (jądro i przeglądarka)” i „Robot Sklepu — aktualizacja aplikacji”, a przebiegi, które roboci uruchamiają sami, mówią, czyje są. Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian.

Opis w K1: Zasoby pokazują, czym naprawdę rysuje każda sesja: kartą (ile pracy poszło do karty) albo procesorem i dlaczego. Aktualizacje po starcie bez mignięcia widoku z pendrive'a. Przeglądarka ze znakiem Firefoksa.

### Dodane
- **Komunikat `STREFA_KARTA` (typ 280):** VMM → nadzorca po każdym pomiarze kompozytora strefy (zgłoszenia rysowania i filmów wysłane do karty od poprzedniego pomiaru, obrazy okna z karty i z pamięci, bity: most, pośrednik zakończony) i nadzorca → Zasoby co sekundę przed `ZASOBY_KARTA` (ostatni pomiar każdej strefy z oknem i szybką grafiką, bit „stare” po 25 s bez pomiaru). Sprawdzanie pole po polu w `k1_kom_strefa.c`, testy w `test_komunikat_strefy.c`, fuzzing `fuzz_vsock`; nadzorca `karta_pomiar.c` loguje zmianę rodzaju („rysuje kartą / procesorem / nic”).
- `POSR_WYNIK` pole `e`: zgłoszenia filmów (VCN) wykonane przez pośrednika w strumieniu `POSR_PROSBY` (`posr_filmy`, `praca.c`); VMM sumuje je razem z klatkami dekodera filmów Intela (`filmy_lacze_klatki`).
- `AGENTS.md` i skill `kons-dev`: przepis „Nowa aplikacja ze Sklepu” (wiersz `K1_STREFY`, znak, warstwa, wersja, program od producenta, test) i co zawsze wymaga wydania K1.
- `run-name` w workflow robotów (`robot.yml`, `robot-aplikacje.yml`) i w przebiegach, które roboci uruchamiają (`k1.yml`, `sklep.yml`); opis w `docs/komponenty/robot.md`.

### Zmienione
- Zasoby → Karta graficzna: „Sesje rysujące kartą” → „Czym rysują sesje” (`src/aplikacje/zasoby/karta.c`).
- Ikona przeglądarki (`K1_IK_PRZEGLADARKA`): znak Firefoksa (Simple Icons, CC0) w tabeli znaków `k1_ikony.c` obok znaku Discorda, rysowany jak każda ikona K1 — w kolorze tekstu, bez koła. Ustawienia → Przeglądarka zostają przy liniowym globusie (`K1_IK_GLOBUS`). Zrzuty wzorcowe z tą ikoną — nowe, po zgodzie właściciela.
- Nazwy workflow: „Robot K1 — aktualizacja systemu”, „Robot Sklepu — aktualizacja aplikacji” (dokumenty i przewodnik zaktualizowane).

### Naprawione
- Ustawienia → Aktualizacje po starcie: nadzorca wysyła `K1_AKT_FL_SPRAWDZA` także wtedy, gdy pierwsze sprawdzenie dysku czeka na swoją kolej za pobieraniem katalogu Sklepu (`src/nadzorca/aktualizacja.c`).

### Usunięte
- `docs/PLAN-0.24.2.txt` — zamknięty plan (oba kroki wydane; zostaje w historii git, ADR 0035).

## [0.25.4] — 2026-12-20

**Przeniesienie z Bety (`0.25.3 BETA`): poprawki akceleracji GPU w strefach (AMD i Intel), działające okienko „rysuje procesorem” oraz porządki w dokumentacji i skillach.**
Wydanie gałęzi Głównej z wersją `0.25.3 BETA`. **Akceleracja GPU w strefach (AMD i Intel):** strefa z włączoną szybką grafiką wymusza ścieżkę EGL/GLES2 w Firefoksie (Mesa w strefie nie zawiera `libGL.so.1`), usuwa kolidujące wczesne `gfx.webrender.software=true` z `k1.js`, kompozytor strefy akceptuje `DRM_FORMAT_MOD_INVALID` i poprawnie ogłasza zdarzenia `format` v1–v3, limit kontekstów karty gościa rośnie z 8 do 16, a Discord uruchamia się z `--ignore-gpu-blocklist`. **Rysowanie procesorem:** okienko „`<nazwa>` rysuje procesorem” wykrywa teraz także Software WebRender rysujący procesorem do `dmabuf` (przy 0 zgłoszeń karty), zgłasza brak mostu także bez `fd 10`, nie obcina przycisku „Rozumiem” i wraca po kliknięciu obok. **Dokumentacja i skille:** ujednolicenie z obiegiem gałęzi Beta (ADR 0090) oraz usunięcie podwójnego ładowania `kons-dev` z `CLAUDE.md`. Szczegóły techniczne — wpis 0.25.3 BETA niżej. Formaty danych w skarbcu, na dysku, w ogłoszeniu i w katalogu Sklepu bez zmian.

Opis w K1: Poprawki akceleracji GPU w strefach AMD i Intel (EGL/GLES2, dmabuf, więcej kontekstów karty). Naprawione okienko „rysuje procesorem” wykrywa rysowanie programowe przez dmabuf, nie obcina przycisku i nie znika po kliknięciu obok.

## [0.25.3] BETA — 2026-12-20

**Wydanie gałęzi Beta: poprawki akceleracji GPU w strefach (AMD i Intel), działające okienko „rysuje procesorem” oraz porządki w dokumentacji i skillach.**
Strefa z włączoną szybką grafiką wymusza ścieżkę EGL/GLES2 w Firefoksie (Mesa w strefie nie zawiera `libGL.so.1`), kompozytor strefy akceptuje niejawny modyfikator `dmabuf` i poprawnie ogłasza formaty w wersji v1–v3, a limit jednoczesnych kontekstów karty gościa rośnie z 8 do 16. Okienko „`<nazwa>` rysuje procesorem” wykrywa teraz także Software WebRender rysujący procesorem do `dmabuf`, nie obcina przycisku „Rozumiem”, nie znika po kliknięciu obok i zgłasza brak mostu także wtedy, gdy `nadzorca` nie uruchomił pośrednika. Dokumentacja i skille zostały ujednolicone z obiegiem gałęzi Beta (ADR 0090), a `CLAUDE.md` nie ładuje już drugi raz treści `kons-dev`.

Opis w K1: Poprawki akceleracji GPU w strefach AMD i Intel (EGL/GLES2, dmabuf, wiecej kontekstow karty). Okienko "rysuje procesorem" wykrywa SW-WR, nie obcina przycisku i nie znika po kliknieciu.

### Naprawione
- **Akceleracja GPU w strefach (AMD i Intel):**
  - `src/strefa/gosc/przegladarka.c`: dodano `gfx.egl.prefer-gles.enabled = true` (gdy szybka grafika jest włączona; obraz strefy ma `libEGL.so.1` i `libGLESv2.so.2`, bez `libGL.so.1`) oraz zmienne `MOZ_WEBRENDER=1` i `MOZ_ACCELERATED=1`.
  - `strefy/przegladarka/k1.js`: usunięto kolidujące wczesne `pref("gfx.webrender.software", true)`, `widget.dmabuf.force-enabled=false` i `media.hardware-video-decoding.enabled=false` (ustawia je `user.js` przy każdym starcie sesji).
  - `src/strefa/kompozytor/dmabuf.c`: `p_dodaj()` akceptuje `DRM_FORMAT_MOD_INVALID` obok liniowego `0`, a `d_przywiaz()` dla wersji `< 4` wysyła zdarzenia `format` (opcode 0) i dla v3 zdarzenia `modifier` (opcode 1).
  - `src/wspolne/k1_posrednik.h`: `K1_POSR_GOSCIE` zwiększono z `8` do `16`, aby wieloprocesowa przeglądarka nie wyczerpywała kontekstów karty.
  - `src/strefa/gosc/aplikacja.c`: dodano `--ignore-gpu-blocklist` dla aplikacji Chromium/Electron (Discord) przy włączonej szybkiej grafice.
- **Okienko „`<nazwa>` rysuje procesorem”:**
  - `src/posrednik/{praca,prosby,main}.c`, `src/wspolne/k1_kom_posrednik.c`, `src/strefa/gpu_lacze.c`: pośrednik zwraca w polu `d` komunikatu `K1_KOM_POSR_WYNIK` liczbę rzeczywistych zgłoszeń rysowania do karty (bez filmów).
  - `src/strefa/{rysowanie.h,rysowanie.c,sterowanie.c}`: wykrywa teraz także Software WebRender rysujący procesorem do `dmabuf` (≥ 20 obrazów w 10 s przy 0 zgłoszeń rysowania karty), a ciche okresy (< 5 obrazów) nie zerują licznika.
  - `src/nadzorca/strefy.c`: zgłasza powód 5 (`K1_STREFA_PROC_BEZ_MOSTU`) również wtedy, gdy szybka grafika była włączona, ale `nadzorca` nie podał kanału pośrednika `fd 10`.
  - `src/gui/{okna.c,gui.h,main.c}`: zamieniono ucinane `kontekst_okienko()` (`KONT_WYS = 360`) na trwałe `okienko_wlasne` 440×296 z zawijaniem wierszy i kolejką, które wraca po kliknięciu poza nim aż do kliknięcia „Rozumiem”.

### Zmienione
- **Dokumentacja i skille:** `CLAUDE.md` nie każe już osobno ładować `.claude/skills/kons-dev/SKILL.md` (pełny przewodnik jest już dołączony przez `@AGENTS.md` — oszczędność ok. 80 KB kontekstu na sesję) i kieruje do `scripts/synchronizuj-bete.sh` (ADR 0090); zaktualizowano `.claude/skills/porzadki-k1/SKILL.md`, `AGENTS.md` (bez nieaktualnych skrótów o `main`), `docs/DO_ZROBIENIA.txt` i `docs/komponenty/szybka-grafika.md`.

## [0.25.2] — 2026-12-20

**Przeniesienie z Bety (`0.25.0 BETA` i `0.25.1 BETA`): aplikacje ze Sklepu z własnymi wersjami, właściwa karta graficzna
na laptopie z dwiema kartami, mniej prądu przy filmach i okienko, gdy sesja z szybką grafiką i tak rysuje procesorem.**
Wydanie gałęzi Głównej z wersją `0.25.1 BETA`. **Wersje aplikacji:** Discord i każda następna aplikacja ze Sklepu ma
własny numer wersji, niezależny od K1 — nowa wersja aplikacji pobiera się sama w tle bez nowego wydania K1 i bez
ponownego uruchamiania komputera; okno Sklepu i Ustawienia → Aplikacje → „Ze Sklepu” pokazują jej wersję. **Karta
graficzna:** na laptopie z dwiema kartami (Zephyrus G14) K1 rysuje pulpit na karcie, na której firmware pokazał obraz przy
starcie (w trybie Eco i hybrydowym — Radeon 680M), a nieużywana karta osobna wyłącza się całkiem. **Filmy:** okno
przeglądarki zmaksymalizowane albo z filmem pod paskami trafia na warstwę karty — procesor nie kopiuje już całego obrazu
w każdej klatce. **Rysowanie procesorem:** gdy przełącznik „Szybka grafika” jest włączony, a sesja i tak rysuje
procesorem, K1 pokazuje raz okienko „<nazwa> rysuje procesorem” z kodem powodu i liczbą obrazów z karty i z pamięci.
Szczegóły techniczne — wpisy `0.25.1 BETA` i `0.25.0 BETA` niżej. Od tego wydania nowe wersje aplikacji ze Sklepu daje
osobny robot aplikacji (raz dziennie, bez wydania K1). Formaty danych w skarbcu, na dysku i w ogłoszeniu bez zmian;
katalog Sklepu formatu 2 leży obok dawnego (K1 do 0.24 czyta dalej swój).

Opis w K1: Aplikacje ze Sklepu mają własne wersje i aktualizują się bez nowego K1. Właściwa karta graficzna na laptopie z dwiema kartami, mniej prądu przy filmach. Okienko, gdy sesja z szybką grafiką rysuje procesorem.

### Naprawione
- Test `test-m4` (przebieg „hasło”): po ponownym odblokowaniu czekał na pulpit, który był gotowy już przed zablokowaniem,
  i wysyłał Ctrl+Alt+Del, zanim pulpit wrócił — trzy sprawdzenia padały losowo (bieg robota z jądrem 7.3.10, PR #102).
  Test czeka teraz na nowy pulpit. K1 bez zmian.

## [0.25.1] BETA — 2026-12-20

**K1 mówi, gdy sesja z szybką grafiką i tak rysuje procesorem — i dlaczego.** Gdy przełącznik „Szybka grafika” jest
włączony, a obraz okna sesji wypełnia procesor (strony i filmy zużywają wtedy więcej prądu), K1 pokazuje raz okienko
„<nazwa> rysuje procesorem” z kodem powodu i jego opisem: pośrednik grafiki się zakończył (1), program w strefie ani razu
nie otworzył karty (2), przestał z niej korzystać w trakcie pracy — tak przeglądarka przechodzi na procesor po błędzie
karty (3), ma kartę, a obraz wypełnia sam (4), karta nie dała sesji szybkiej grafiki przy starcie (5); do tego liczba
obrazów z karty i z pamięci w ostatnich 10 s. Ten sam wiersz trafia do logu i raportu. Do tej pory taki powrót na
procesor był cichy — tak wyglądał zgłoszony pobór ponad 30 W przy YouTube z szybką grafiką i bez. Przy okazji: sprzątanie
obrazów Sklepu nie wysyła już pustego pliku (#101). Formaty danych w skarbcu, na dysku i w ogłoszeniu bez zmian.

Opis w K1: Gdy sesja z szybką grafiką i tak rysuje procesorem, K1 mówi o tym okienkiem z kodem powodu.

### Dodane
- **Rysowanie procesorem mimo szybkiej grafiki** — czysta reguła `src/strefa/rysowanie.c` (`test_rysowanie`): pomiar
  kompozytora strefy co 10 s z co najmniej 20 obrazami okien z pamięci i mniej niż ćwiercią tego z karty, dwa pod rząd,
  raz w życiu strefy; powód z tego, co VMM wie o karcie (`gpu_lacze_karta`: most, koniec pośrednika, konteksty karty
  gościa teraz i od startu — liczniki w `gpu_most.c`). Log VMM „szybka grafika: sesja rysuje procesorem — powód N: …”.
- Komunikat `STREFA_PROCESOR` (typ 279): VMM → nadzorca (powód, obrazy z karty i z pamięci, konteksty) i nadzorca → gui
  (strefa, powód, liczby); nadzorca przekazuje go raz w życiu strefy, tylko strefom z oknem; okienko gui w `okna.c`.

### Zmienione
- Kompozytor strefy nie liczy kursora w obrazach okien z karty i z pamięci (`pomiar`): kursor jest zawsze w pamięci
  i nie mówi nic o tym, czym rysuje program w strefie.

### Naprawione
- Workflow „Sklep — aplikacje”: lista obrazów do usunięcia bez wpisów była pustym plikiem, a GitHub odrzuca pusty plik
  wydania (HTTP 400) — krok sprzątania padał po udanym złożeniu katalogu (#101). Lista ma teraz wiersz nagłówka
  (`katalog-sklepu.py`, `test_katalog_sklepu.sh`).

### Porządki
- Ustawienie Firefoksa `gfx.webrender.fallback.software` sprawdzone i pominięte: Firefox przechodzi z karty na procesor
  po błędzie karty bez pytania o nie (`gfxPlatform::FallbackFromAcceleration`) — taki powrót łapie teraz reguła (powód 3).

## [0.25.0] BETA — 2026-12-19

**Aplikacje ze Sklepu z własnymi wersjami, właściwa karta graficzna na laptopie z dwiema kartami i mniej prądu przy
filmach.** **Wersje aplikacji (ADR 0094):** Discord i każda następna aplikacja ze Sklepu ma własny numer wersji,
niezależny od K1. Nowa wersja aplikacji trafia do Sklepu bez nowego wydania K1 i pobiera się sama w tle na już
zainstalowanym K1 — bez ponownego uruchamiania komputera. Okno Sklepu pokazuje wersję aplikacji obok nazwy i to, że nowsza
pobiera się w tle; Ustawienia → Aplikacje → „Ze Sklepu” — wersję zainstalowaną. **Karta graficzna:** na laptopie z dwiema
kartami (Zephyrus G14) K1 rysuje pulpit na karcie, na której firmware pokazał obraz przy starcie — w trybie Eco
i hybrydowym to Radeon 680M — zamiast najpierw próbować karty osobnej. Nieużywana karta osobna (RX 6700S) wyłącza się teraz
całkiem; do tej pory tylko zasypiała z zasilaniem na szynie i w pamięci. **Filmy i pobór mocy:** okno przeglądarki
zmaksymalizowane albo z filmem pod paskami trafia na warstwę karty: obraz pokazuje sama karta, a procesor nie kopiuje już
całego obrazu z pamięci karty w każdej klatce. To była przyczyna tego samego użycia procesora z szybką grafiką i bez
oraz ponad 30 W przy YouTube. Formaty danych w skarbcu, na dysku i w ogłoszeniu bez zmian; katalog Sklepu formatu 2 leży
obok dawnego (K1 do 0.24 czyta dalej swój).

Opis w K1: Aplikacje ze Sklepu mają własne wersje i aktualizują się bez nowego K1. Właściwa karta graficzna na laptopie z dwiema kartami. Mniej prądu przy filmach.

### Dodane
- **Wersje aplikacji ze Sklepu** (ADR 0094): tabela `strefy/sklep.txt` (wersja, najstarsza wersja K1, suma tabeli pakietów;
  `scripts/wersje-aplikacji.py`), katalog Sklepu format 2 (`k1_sklep.h`: wpis na aplikację i zgodność bazy, obecna
  zgodność i dwie wcześniejsze) w stałym wydaniu wstępnym `k1-sklep` (`k1-sklep2.bin`, `k1-sklep2-beta.bin`, obrazy
  `k1-sklep-<obraz>-<16 cyfr skrótu>.img`), workflow „Sklep — aplikacje” (`sklep.yml`: plan, budowa warstw, złożenie,
  podpis, sprzątanie), **robot aplikacji** (`robot-aplikacje.yml`, `scripts/robot-aplikacje.sh`), komunikat
  `SKLEP_WERSJA` (typ 278) do okna Sklepu i Ustawień.
- **Karta startu** (`k1_obraz_startu`, `k1_okno_obejmuje` w `src/wspolne/k1_karty.c`, nadzorca `urzadzenia.c`): adres
  obrazu firmware z `/sys/kernel/boot_params/data` porównany z oknami pamięci karty; w rankingu karty ekranu — za kartą
  z ekranem laptopa, przed kartą z monitorem. Log „karta ekranu: cardN (…), z obrazem startu”.
- **Pas warstwy** (`src/ekran/pas_warstwy.c`, `test_pas_warstwy`): warstwa karty pokazuje najdłuższy ciąg wierszy obrazu
  sesji, nad którym nic nie leży (co najmniej połowę obrazu); resztę wierszy składa procesor (`warstwa_poza`). Log „okno N
  na warstwie karty (…; pas: X z Y wierszy)”.
- Log nadzorcy dla każdej sesji: „strefa N: szybka grafika na renderD… (rodzina, karta ekranu …)”.

### Zmienione
- **Jądro:** `CONFIG_HOTPLUG_PCI` i `CONFIG_HOTPLUG_PCI_PCIE` — porty PCIe w trybie gorącego podłączania pozwalają karcie
  osobnej amdgpu zasnąć w BOCO (wyłączone zasilanie; log jądra „Using BOCO for runtime pm”); bez nich tylko BACO.
  Opis z 0.20.10 („wyłącza się całkiem”) był nieścisły — `docs/komponenty/jadro.md`, `docs/RYZYKA.md` R136.
- **Robot K1** zmienia tabele aplikacji tylko razem z nowym obrazem bazowym; wydanie K1 nie niesie już obrazów aplikacji
  ani katalogu formatu 2 (przenosi tylko zamrożony `k1-sklep.bin` formatu 1 dla K1 do 0.24).
- Pośrednik strefy dostaje kartę tylko po pytaniu przy starcie o tę samą kartę; gdy karta szybkiej grafiki zmieni się
  później (druga karta doszła po starcie), nadzorca pyta od nowa.

### Naprawione
- Okno sesji zmaksymalizowane (dół obrazu pod dolnym paskiem, `K1_PANEL_MARGINES`) nigdy nie trafiało na warstwę karty —
  ekran czytał cały obraz z pamięci karty co klatkę.
- Na laptopie z dwiema kartami bez ekranu laptopa na żadnej z nich (stan złączy nieznany przy starcie) ekran K1 próbował
  najpierw karty osobnej.

### Porządki
- `struct prost` w osobnym nagłówku `src/ekran/prost.h` (wspólny dla `ekran.h` i czystego `pas_warstwy.c`).
- `warstwa_przed_klatka`: po nieudanej próbie `TEST_ONLY` nie czyta już powierzchni spod indeksu -1.
- Wydanie K1 bez budowy obrazów aplikacji (krótsza budowa), jedno miejsce wersji aplikacji (`strefy/sklep.txt`).

## [0.24.5] — 2026-12-19

**Przeniesienie z Bety (`0.24.4 BETA`): mniej prądu przy otwartej przeglądarce albo Discordzie i filmy kartą AMD bez
wyłączania się na stałe.** Wydanie gałęzi Głównej z wersją `0.24.4 BETA`. **Pobór mocy:** bezczynna sesja przeglądarki
albo Discorda nie trzyma już procesora komputera w ciągłej gotowości — jej bezczynne procesory zasypiają od razu, sesja
przeglądarki ma najwyżej 8 procesorów, Discord 4, a sesja bez szybkiej grafiki dostaje obraz najwyżej 60 razy na sekundę.
**Filmy kartą AMD:** przeglądarka, która raz nie zdołała rozpakować filmu kartą, nie przechodzi już na stałe na procesor —
przy każdym starcie sesji próbuje karty od nowa, a filmy VP9 i AV1 (YouTube) idą przez kartę. Pośrednik grafiki zapisuje
w logu, ile pracy dostały silniki karty (rysowanie, filmy) — raport z Ustawień → Informacje pokazuje, czy filmy naprawdę
rozpakowuje karta. Szczegóły techniczne — wpis `0.24.4 BETA` niżej. Formaty danych w skarbcu, na dysku i w sieci bez zmian.

Opis w K1: Mniej prądu przy otwartej przeglądarce i Discordzie: bezczynne procesory sesji zasypiają od razu. Filmy kartą AMD nie wyłączają się po jednym błędzie.

## [0.24.4] BETA — 2026-12-19

**Mniej prądu przy otwartej przeglądarce albo Discordzie (#45) i filmy kartą AMD bez wyłączania się na stałe (#68).**
Sesja przeglądarki albo Discord w spoczynku nie trzyma już procesora komputera w ciągłej gotowości. Do tej pory każdy
bezczynny procesor sesji przed zaśnięciem przez chwilę „kręcił się w miejscu” (do 50 µs w sesji, a K1 czekał za niego
jeszcze do 200 µs), a sesja przeglądarki miała tyle procesorów, ile komputer (Zephyrus G14 — 16) — więc rdzenie komputera
prawie nigdy nie zasypiały głęboko i pobór mocy zostawał wysoki, nawet gdy nic się nie działo. Teraz bezczynny procesor
sesji zasypia od razu, sesja przeglądarki ma najwyżej 8 procesorów, a Discord 4. Sesja rysowana procesorem (bez szybkiej
grafiki) dostaje obraz najwyżej 60 razy na sekundę, a nie tyle, ile ekran laptopa (120–144 Hz). **Filmy kartą AMD:**
przeglądarka, która raz nie zdołała rozpakować filmu kartą, zapisywała to w profilu i od tej pory zawsze używała
procesora — teraz przy każdym starcie sesji próbuje karty od nowa, a filmy VP9 i AV1 (YouTube) idą przez kartę także
wbudowanym dekoderem Firefoksa. Pośrednik grafiki zapisuje w logu, ile pracy dostały silniki karty (rysowanie, filmy) —
raport z Ustawień → Informacje pokazuje, czy filmy naprawdę rozpakowuje karta. Formaty danych w skarbcu, na dysku i w sieci
bez zmian.

Opis w K1: Mniej prądu przy otwartej przeglądarce i Discordzie: bezczynne procesory sesji zasypiają od razu. Filmy kartą AMD nie wyłączają się po jednym błędzie.

### Zmienione
- **Procesory sesji** (`K1_STREFY`, `src/wspolne/k1_uslugi.h`): Ogólna, Bank i Prywatna — 8 zamiast
  `K1_STREFA_PROCESORY_MAKS` (wszystkie procesory komputera), Discord — 4; dalej najwyżej tyle, ile komputer
  (`KVM_CAP_NR_VCPUS`), a w emulacji QEMU 1 (`procesory_strefy`, `src/strefa/kvm.c`).
- **Bez czekania czynnego** (#45): jądro strefy bez `CONFIG_HALTPOLL_CPUIDLE` (wyłączone wprost w `jadro/strefa.config`;
  0.11.3–0.24.3 do 50 µs przed HLT), VMM bez `cpuidle_haltpoll.force=1` w linii poleceń gościa i z `KVM_CAP_HALT_POLL` = 0
  dla maszyny strefy (`bez_czekania_czynnego`, `kvm.c`; domyślnie KVM czeka do 200 µs, zanim uśpi wątek procesora gościa).
  W emulacji QEMU (testy bez KVM) K1 czeka jak dotąd: tam procesor strefy bez czekania budził się z uśpienia po minutach
  (`sleep(40)` gościa w `test-pobrane` — ok. 8 minut zamiast 40 s).
- **Odświeżanie obrazu sesji bez szybkiej grafiki** — najwyżej 60 Hz w EDID gościa (`edid_hz_strefy`, `src/strefa/edid.c`,
  `t_odswiezanie_procesora` w `test_edid`); z szybką grafiką, jak od 0.20.11, odświeżanie ekranu K1.
- **Filmy kartą w przeglądarce** (`src/strefa/gosc/przegladarka.c`, `user.js`): `media.hardware-video-decoding.failed`
  = false przy filmach kartą (Intel i AMD) — Firefox po jednej awarii procesu RDD zapisywał tę flagę w `prefs.js`
  zapamiętanego profilu i już nigdy nie próbował karty; przy karcie AMD też `media.ffvpx-hw.enabled` (VP9 i AV1 przez
  ffvpx kartą, H.264 — jak dotąd przez nasze FFmpeg).
- Opisy: `docs/komponenty/strefa.md`, `jadro.md`, `posrednik.md`, `szybka-grafika.md` (jak sprawdzić, czy filmy rozpakowuje
  karta), słownik („praca karty”, „czekanie czynne”).

### Dodane
- **Praca karty w logu pośrednika grafiki** (`src/posrednik/praca.c`): liczniki zgłoszeń pracy według silników — grafika,
  obliczenia, kopiowanie, filmy (na AMD z typu IB: GFX, COMPUTE, DMA, VCN; na Intelu każde `execbuffer` to grafika);
  wiersz „praca karty …” najwyżej co 10 s, gdy coś przybyło, i „razem” na końcu pośrednika.

### Naprawione
- `test-pobrane` czasem padał bez błędu w K1: złośliwy gość wysyłał zgłoszenie pliku i jego bajty dwoma zapisami, a „Zapisz”
  programu testowego mogło trafić między nie — port plików nie był wtedy zamykany i brakowało trzeciego złamania; teraz
  zgłoszenie i bajty idą jednym zapisem (`zglos_z_bajtami`, `gosc/pobrane.c`).
- Kontekst błędu testów QEMU (`k1qemu.py`) i ostatnie wiersze logu w CI (`k1.yml`) bez wierszy powtarzanych co 10 s
  („K1-EKRAN: pomiar”, „K1-STREFA: liczniki”) — zasłaniały zdarzenia sprzed błędu.
- `test-m4` (Alt+Tab) czasem padał bez błędu w K1: wybrany kafelek brał z opisu ekranu o klatkę wcześniejszego niż ostatni
  wybór pulpitu (opis — Zegar, pulpit — już Notatki); teraz czeka, aż opis zgodzi się z ostatnim wyborem z logu pulpitu.

### Porządki
- Usunięte: stała `HALTPOLL_GOSCIA` i jej trzy parametry gościa (`src/strefa/main.c`), `CONFIG_HALTPOLL_CPUIDLE` w jądrze
  strefy; liczba procesorów strefy w jednej funkcji (`procesory_strefy`) zamiast warunków w `kvm_maszyna`.
- Liczby: procesory sesji przeglądarki na Zephyrusie G14 16 → 8, Discorda 16 → 4; czekanie czynne przed snem procesora
  sesji 50 µs w sesji + 200 µs w K1 → 0; obraz sesji bez szybkiej grafiki 120–144 Hz → 60 Hz. Pobór mocy na sprzęcie
  sprawdza właściciel (`docs/DO_ZROBIENIA.txt`, punkt 4).

## [0.24.3] — 2026-12-19

**Przeniesienie z Bety (`0.24.2 BETA`): Zasoby z plakietkami i nazwami urządzeń, nowy Sklep, dźwięk i filmy na laptopach
z kartą AMD.** Wydanie gałęzi Głównej z wersją `0.24.2 BETA`, sprawdzoną przez właściciela na sprzęcie. **Zasoby** mają
plakietki Procesor, Pamięć, Sieć, Karta graficzna i Bateria — każda z procentem wykorzystania, wybrana z wykresem
i szczegółami — a w panelach nazwy urządzeń (procesor, ilość pamięci, model karty sieciowej). Przy dwóch kartach graficznych
są dwie plakietki, a nazwy kart pochodzą z tabel libdrm i Mesy (np. „AMD Radeon 680M”, „AMD Radeon RX 6700S”). **Sklep**
ma nowy wygląd: lista aplikacji i karta aplikacji. **Dźwięk** wraca sam, gdy karta dźwiękowa utknie albo nie odpowie przy
starcie. **Filmy kartą AMD** w przeglądarce, bez fałszywego „resetu karty”; przeglądarka z filmem nie zamyka się przy
zmianie rozmiaru okna. Szczegóły techniczne — wpisy `0.24.0 BETA`–`0.24.2 BETA` niżej. Formaty danych w skarbcu, na dysku
i w sieci bez zmian.

Opis w K1: Zasoby: plakietki i nazwy urządzeń, obie karty graficzne. Nowy wygląd Sklepu. Dźwięk wraca sam po błędzie karty. Filmy kartą AMD.

## [0.24.2] BETA — 2026-12-19

**Poprawki Bety z Zephyrusa: dźwięk, filmy i obie karty graficzne w Zasobach.** **Dźwięk** wraca sam, gdy karta
dźwiękowa utknie albo nie odpowie przy starcie: usługa dźwięku otwiera ją od nowa (najwyżej 3 razy w minucie), a potem
próbuje co 15 sekund — wcześniej jeden błąd karty zostawiał system bez dźwięku do ponownego uruchomienia, a gra
i przeglądarka czekały bez końca. **Filmy w przeglądarce** na karcie AMD: drobny błąd przy zwalnianiu pamięci karty nie
jest już zgłaszany sesji jako „reset karty” — przeglądarka brała go za utratę karty i film kończył się komunikatem „coś
poszło nie tak”. **Zasoby** pokazują każdą kartę graficzną — przy dwóch „Karta graficzna 1” (ta, którą rysują sesje)
i „Karta graficzna 2”, każda z obciążeniem i taktowaniem. Nazwy kart są zgodne z prawdą: pochodzą z tych samych tabel,
których używa każdy Linux (libdrm i Mesa) — Zephyrus G14 pokazuje „AMD Radeon 680M” i „AMD Radeon RX 6700S”; karta spoza
tabel dostaje ogólną nazwę producenta, np. „AMD Radeon”.

Opis w K1: Dźwięk wraca sam po błędzie karty. Filmy bez fałszywego resetu karty. Zasoby pokazują obie karty graficzne.

### Dodane
- **Strażnik karty dźwiękowej** (`src/dzwiek/kodek.c`): karta, która przy graniu przez 2 s nie przyjęła okresu, błąd
  zapisu albo parametrów, strumień czekający 6 s na węzły — węzły zamknięte i po 1,5 s otwarte od nowa (`kodek_awaria`, do
  3 razy w minucie); potem stan „błąd” (`kodek_zawiodla`): strumienie klientów zakończone (`klienci_zerwij`, strefa wraca do
  własnego zegara), stan do klientów, prośba o węzły co 15 s. Nadzorca (`src/nadzorca/dzwiek.c`, `karta_od_nowa`): gdy
  odtwarzanie jest teraz na innej karcie albo urządzeniu — usługa dźwięku od nowa.
- **Komunikaty `ZASOBY_KARTY`** (typ 276: numer karty, producent, urządzenie, rewizja PCI, ile kart) i
  **`ZASOBY_KARTA_INNA`** (typ 277: obciążenie i taktowanie drugiej karty), nadzorca → Zasoby co sekundę
  (`karta_pomiar.c`: każda karta z urządzeniem PCI, najwyżej `K1_ZASOBY_KARTY_MAKS` = 2, najpierw karta mierzona; i915 —
  RC6, amdgpu — `gpu_busy_percent`, `pp_dpm_sclk`). Sprawdzanie pole po polu w `k1_kom_nadzorca.c`, przypadki
  w `test_komunikat_zasoby.c`.
- **Tabele nazw kart graficznych** (`src/zewnetrzne/karty/`, bez zmian, MIT): `amdgpu.ids` z libdrm 2.4.134 (karty AMD po
  urządzeniu i rewizji), `iris_pci_ids.h` i `crocus_pci_ids.h` z Mesy 26.2.6 (Intel); `amdgpu_ids.h` generuje
  `scripts/nazwy-kart.py`, `test_modele` porównuje go z `amdgpu.ids` co do wiersza. Wpis w `docs/ZALEZNOSCI.md`.
- Pośrednik grafiki AMD: każdy powód, który strefa widzi jako reset karty, w logu („gość N: <powód> — błąd E, strefa widzi
  reset karty”; pierwsze 10, potem co 100.).

### Zmienione
- **Zasoby**: plakietka „Karta graficzna 2”, gdy komputer ma drugą kartę (przy jednej wygląd bez zmian); nazwy kart
  z tabel libdrm i Mesy (`model_karty`, `modele.c`), poza nimi „AMD Radeon”, „Intel Graphics”, „NVIDIA”; tabela `K1_MODELE`
  ma już tylko karty sieciowe i QEMU. `ZASOBY_SPRZET` niesie już tylko kartę sieciową (a = b = 0). Log Zasobów: „karta 0 z 2:
  1002:1681 rew. c8 — AMD Radeon 680M”, „urządzenia: sieć …” (sprawdza `test-m4`).

### Naprawione
- Dźwięk czasem nie startował z systemem na Zephyrusie G14: błąd zapisu albo parametrów karty zostawiał stan „błąd” do
  ponownego uruchomienia, a karta, która przestała przyjmować dźwięk, wstrzymywała klientów bez końca.
- Film w przeglądarce kończył się „coś poszło nie tak” (YouTube, Zephyrus G14): nieudane odmapowanie bufora w pośredniku
  AMD ustawiało błąd asynchroniczny, który Mesa w strefie zgłasza jako reset karty (`VRAMLOST`); teraz tylko wpis w logu.
- Zasoby na Zephyrusie G14 pokazywały „Radeon 660M / 680M” (jeden numer PCI, dwie karty) i tylko jedną kartę graficzną.

## [0.24.1] BETA — 2026-12-19

**Modele urządzeń w Zasobach i nowy wygląd Sklepu.** Każdy panel **Zasobów** zaczyna się wierszem tytułu z nazwą
urządzenia, jak w menedżerze zadań Windowsa: **Procesor** — jego pełna nazwa, tak jak podaje ją sam procesor,
**Pamięć** — ile jej jest, **Karta graficzna** i **Sieć** — model karty (np. „Intel HD Graphics 4000”, „MediaTek MT7922”). Karty, których K1 jeszcze nie zna z nazwy, pokazują producenta i numer urządzenia. Nagłówki w panelach są
krótsze („Wykorzystanie”, „W użyciu”, „Ruch”, „Obciążenie”). **Sklep** ma nowy wygląd: z lewej lista aplikacji (ikona,
nazwa, stan), z prawej karta wybranej aplikacji — duża ikona i nazwa, przycisk zawsze w tym samym miejscu, pola
„Rozmiar”, „Pamięć na start” i „Po zamknięciu”, opis oraz dwie kolumny: co aplikacja **może używać** i czego **nigdy nie
dostanie**. Pusty Sklep (bez internetu) pokazuje wyśrodkowaną informację.

Opis w K1: Zasoby pokazują modele procesora, pamięci i kart. Nowy wygląd Sklepu.

### Dodane
- **Modele urządzeń w Zasobach** (`src/aplikacje/zasoby/urzadzenia.c`, `modele.c` — czyste, `test_modele`): nazwa
  procesora z CPUID (`__get_cpuid` 0x80000002–4, bez pliku; „(R)”, „(TM)”, znaki spoza ASCII i podwójne spacje usunięte),
  nazwy kart z tabeli `K1_MODELE` (nazwy z bazy pci.ids: karty X230, IdeaPada, Zephyrusa, QEMU i kilka częstych), inaczej
  producent z `K1_PRODUCENCI` i numer urządzenia; karta USB — „Karta USB …”. Wiersz tytułu panelu (`tytul_panelu`) z modelem
  jako miejsce zmienne w opisie ekranu.
- **Komunikat `ZASOBY_SPRZET`** (typ 275, nadzorca → Zasoby co sekundę): numery PCI karty graficznej mierzonej przez
  `ZASOBY_KARTA` (`karta_model`, `karta_pomiar.c`) i karty sieciowej (`siec_karta_sieci`: z adresem przez kabel, inaczej
  Wi-Fi, inaczej pierwsza; `wifi_karta_id`), bity USB i Wi-Fi. Same numery — nazwy zna tylko okno. Sprawdzanie pole po polu
  w `k1_kom_nadzorca.c`, przypadki w `test_komunikat_zasoby.c`; log Zasobów przy zmianie: „urządzenia: karta …, sieć …”
  (sprawdza `test-m4`).

### Zmienione
- **Okno Sklepu** 760 × 520 (było 720 × 520): lista aplikacji zamiast kafelków, karta aplikacji z polami faktów
  i uprawnieniami (`src/aplikacje/sklep/karta.c` nowy, `widok.c` przepisany, układ w stałych `sklep.h`). Nazwy elementów dla
  testów bez zmian.
- **Zasoby**: wiersz tytułu nad każdym panelem, usług najwyżej 10 wierszy (okno dalej 788 × 500).
- Zrzuty wzorcowe Zasobów i Sklepu — nowe (przyjęte przez właściciela 2026-12-19).

## [0.24.0] BETA — 2026-12-18

**Zasoby z plakietkami i poprawki zgłoszonych błędów.** **Zasoby** mają po lewej kolumnę plakietek: **Procesor**,
**Pamięć**, nowa **Sieć**, **Karta graficzna** i — na laptopie — **Bateria**. Każda plakietka pokazuje tylko procent
wykorzystania; wybrana mówi wiersz więcej (rdzenie, ile pamięci, łącze, taktowanie, stan baterii), a obok niej stoi jej
panel z wykresem z ostatniej minuty i szczegółami. **Sieć** pokazuje pobieranie i wysyłanie całego K1 (także sesji
przeglądarki i aplikacji ze Sklepu), rodzaj i prędkość łącza (kabel albo Wi-Fi) i wykorzystanie łącza w procentach.
**Filmy kartą AMD** — na Radeonie (Zephyrus G14) przeglądarka z włączoną szybką grafiką rozpakowuje filmy kartą, a nie
procesorem. **Przeglądarka z filmem** nie zamyka się już przy zmianie rozmiaru okna. **Muzyka** — przyciski Odtwórz, Poprzedni i Następny mają gładkie krawędzie, bez schodków i pasków.
**Ustawienia → Aktualizacje** od razu pokazują „Sprawdzam aktualizacje…”, zamiast mignąć widokiem aktualizacji
z pendrive'a. Budowa obrazu przeglądarki ma zapasowy adres źródeł Mesy.

Opis w K1: Zasoby: plakietki Procesor, Pamięć, Sieć, Karta graficzna i Bateria. Filmy kartą AMD. Przeglądarka z filmem nie zamyka się przy zmianie rozmiaru okna.

### Dodane
- **Plakietki Zasobów** (`src/aplikacje/zasoby/plakietki.c`, tabela `K1_PLAKIETKI`; panele `system.c`, `siec.c`,
  `karta.c`, wspólne rysowanie `wykres.c`): plakietka w opisie ekranu to zakładka (`K1_EL_ZAKLADKA`) — testy klikają ją po
  nazwie; okno 788 × 500. Plakietka „Bateria” tylko przy baterii laptopa.
- **Pomiar sieci dla Zasobów** (`src/nadzorca/zasoby_siec.c`, czyste reguły `src/wspolne/k1_siec_pomiar.h`,
  `test_siec_pomiar`): nadzorca co sekundę sumuje liczniki bajtów kart (`class/net/*/statistics`, bez `lo`) i wysyła nowy
  komunikat `ZASOBY_SIEC` (typ 274: KiB/s pobierania i wysyłania, prędkość łącza w Mb/s, rodzaj łącza). Prędkość kabla —
  z sysfs (`siec_lacze`), Wi-Fi — z nl80211 (`NL80211_CMD_GET_STATION`, `TX_BITRATE`; `wifi_nl_predkosc`).
- **Filmy kartą AMD** (ADR 0093, #68): pośrednik grafiki przyjmuje pracę silników wideo VCN (`K1_POSR_AMD_IP_DOZWOLONE`
  z `VCN_DEC` i `VCN_ENC`), Mesa w strefie ma sterownik VA radeonsi (`-Dgallium-va=enabled`, kodeki H.264, H.265, VP9,
  AV1), VMM z kartą AMD daje gościowi `k1.filmy=2`, a przeglądarka bierze wtedy VA-API z `LIBVA_DRIVER_NAME=radeonsi`.
  Przegląd całej akceleracji kart Intel i AMD — tabela i uwagi U1–U5 w ADR 0093; ryzyko R135.
- `k1_trojkat` w przyborniku — trójkąt wygładzony z odległości od krawędzi (`t_trojkat` w `test_przybornik`).

### Zmienione
- `scripts/zbuduj-mese.sh`: kilka adresów źródła w tabeli (`|`), próbowane po kolei; nazwy `handle_table_*` z libdrm_amdgpu
  zmienione `objcopy` na `k1drm_handle_table_*` (gallium ma własne o tych nazwach — frontend VA łączy oba).
- Sprawdzanie komunikatów Zasobów wydzielone do `zasoby()` w `k1_kom_nadzorca.c`.

### Naprawione
- **#85** — adres źródeł Mesy 26.2.6 zwracał 404: zapasowy adres snapshot.debian.org w `src/zewnetrzne/mesa/zrodla.txt`.
- **#71** — przyciski Muzyki rysowane wierszami z zaokrągleniem dawały paski i schodki: rysuje je `k1_trojkat`.
- **#70** — Ustawienia → Aktualizacje pokazywały najpierw widok pendrive'a: nadzorca wysyła flagę `K1_AKT_FL_SPRAWDZA`
  w `AKT_STAN`, a Ustawienia do pierwszego stanu pokazują „Sprawdzam aktualizacje…”.
- **#67** — przeglądarka zamykała się przy zmianie rozmiaru okna, gdy grał film: kompozytor strefy rysował obszar zebrany
  przy starym, większym rozmiarze poza nowym, mniejszym buforem ekranu sesji i padał, a z nim przeglądarka (`scena.c` —
  obszar przycinany do ekranu przed rysowaniem). Odtworzone na stanowisku nowym scenariuszem
  `testy/stanowisko/film_rozmiar.py` (film w pętli, 131 zmian rozmiaru): przed poprawką ASan i koniec Firefoksa, po — bez błędów.
- **#68** — filmy na Radeonie grał procesor (wyżej, „Dodane”).

### Porządki
- Zasoby podzielone na małe pliki (plakietki, system, sieć, karta, wykres) zamiast jednego `main.c` z rysowaniem wszystkiego;
  wspólne rysowanie wykresu i nagłówka panelu w jednym miejscu (`wykres.c`) zamiast kopii w `karta.c`.
- Zamknięty punkt „filmy kartą AMD — Później” z poprzednich wersji.

## [0.23.1] — 2026-12-18

**Przeniesienie z Bety (`0.23.0 BETA`): jasność ekranu i nowa ikona Sklepu.** Zbiorcze wydanie gałęzi Głównej przenoszące
zmiany sprawdzone w `0.23.0 BETA` na sprzęcie. Na laptopie jasność ekranu zmienisz w K1: suwakiem w **Ustawieniach → Ekran
→ Jasność**, ze **słońca na górnym pasku** (okienko „Jasność” z suwakiem) i **klawiszami jasności** (Fn) — na środku u góry
ekranu pokazuje się wtedy na chwilę pigułka ze słońcem. K1 nie schodzi niżej niż 5 %, żeby ekran nigdy nie zgasł; na
monitorze bez podświetlenia sterowanego przez komputer słońca nie ma. **Nowa ikona Sklepu** — witryna sklepu z markizą
zamiast torby, łatwa do odróżnienia od kłódki. **Bateria na pasku** — białe wypełnienie stoi dokładnie na środku obrysu
w każdej skali interfejsu. Szczegóły techniczne — wpis `0.23.0 BETA` niżej (ADR 0092). Formaty danych w skarbcu, na dysku
i w sieci nie uległy zmianie (jasność nie jest zapisywana).

Opis w K1: Jasność ekranu laptopa: w Ustawieniach (Ekran), ze słońca na górnym pasku i klawiszami jasności. Nowa ikona Sklepu.

## [0.23.0] BETA — 2026-12-18

**Jasność ekranu.** Na laptopie jasność ekranu zmienisz teraz w K1: suwakiem w **Ustawieniach → Ekran → Jasność**, ze
**słońca na górnym pasku** (kliknięcie otwiera okienko „Jasność” z suwakiem) i **klawiszami jasności** (Fn) — na środku
u góry ekranu pokazuje się wtedy na chwilę pigułka ze słońcem, jak przy głośności. K1 nie schodzi niżej niż 5 %, żeby ekran
nigdy nie zgasł. Na monitorze bez podświetlenia sterowanego przez komputer słońca nie ma. **Nowa ikona Sklepu** — witryna
sklepu z markizą zamiast torby, łatwa do odróżnienia od kłódki. **Bateria na pasku** — białe wypełnienie stoi teraz
dokładnie na środku obrysu w każdej skali interfejsu.

Opis w K1: Jasność ekranu laptopa: w Ustawieniach (Ekran), ze słońca na górnym pasku i klawiszami jasności. Nowa ikona Sklepu.

### Dodane
- **Jasność ekranu** (ADR 0092; `src/nadzorca/jasnosc.c`, `src/ekran/jasnosc.c`, `src/gui/jasnosc.c`,
  `src/aplikacje/ustawienia/ekran.c`, czyste reguły `src/wspolne/k1_jasnosc.c`): nadzorca przy starcie ekranu wybiera
  podświetlenie (`class/backlight`: „firmware”, potem „platform”, potem „raw”), otwiera jego plik `brightness` do zapisu
  przez odłączoną kopię montowania sysfs (`open_tree` + `mount_setattr` tylko na kopii) i daje go ekranowi nowym
  komunikatem `PODSWIETLENIE` (typ 273). Ekran trzyma jasność jako ustawienie `K1_UST_JASNOSC` (5–100 %, 0 = brak
  podświetlenia) i rozsyła je jak inne; `USTAW` przyjmuje od Ustawień i od powłoki. Jasność nie jest zapisywana w skarbcu —
  zapis ustawień zostaje czytelny dla gałęzi Głównej; po starcie jasność jest taka, jaką zostawił firmware.
- **Klawisze jasności** (`src/wejscie/main.c`, `src/ekran/wskaznik.c`, `src/ekran/glosnosc.c`): `wejscie` zostawia
  urządzenie z samymi klawiszami głośności i jasności (np. „Video Bus”), ekran zmienia jasność do następnych 10 % i pokazuje
  pigułkę jasności; jądro dostaje `video.brightness_switch_enabled=0`, żeby nie zmieniało jasności drugi raz samo.
- **Ikona `K1_IK_JASNOSC`** (słońce) w przyborniku.
- **Testy:** na hoście `test_jasnosc` (wybór podświetlenia, poziom ↔ procent, krok klawiszy) i `test_komunikat`
  (`PODSWIETLENIE`, `USTAW` jasności); w QEMU `scripts/test-jasnosc.sh` (udawane podświetlenie z dyskiem-znakiem
  „k1-test-opis-jasnosc”: słońce, okienko, suwaki, najniżej 5 %; negatywnie — ekran bez podświetlenia); w systemie
  `t_sys_dev` — zapis do sysfs kończy się `EROFS` także dla roota.

### Zmienione
- **sysfs** (`src/init/main.c`, korekta ADR 0004): montowany z zapisywalnym superblokiem i od razu ponownie tylko do
  odczytu (`MS_REMOUNT | MS_BIND`) — dla każdego procesu nadal tylko do odczytu; nieudane drugie montowanie zatrzymuje start.
- **Ikona Sklepu** (`src/przybornik/k1_ikony.c`): witryna sklepu — markiza z trzema łukami, ściany i drzwi — zamiast torby,
  która przypominała kłódkę.

### Naprawione
- **Wypełnienie baterii** (`src/przybornik/k1_rysuj.c`): w skalach innych niż 100 % obrys, przerwa i wypełnienie były
  zaokrąglane osobno, więc wypełnienie stało piksel obok środka. Teraz `k1_bateria_rysuj` liczy je razem w pikselach ekranu
  (tabela kształtów dla paska i okienka baterii); przy 100 % obraz bez zmian co do piksela.

## [0.22.7] — 2026-12-18

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Aplikacja ze Sklepu (discord):** biblioteki z Debiana 13 — poprawki bezpieczeństwa, nowy obraz w Sklepie (pakietów zmienionych: 1).

## [0.22.6] — 2026-12-16

**Laptopy z dwiema kartami graficznymi znowu pokazują obraz.** Na ASUS Zephyrus G14 z włączonym Radeonem K1 wybierał kartę bez
ekranu laptopa i zostawało logo. Teraz, gdy na wybranej karcie nie ma monitora, K1 próbuje drugiej.

Opis w K1: Laptopy z dwiema kartami graficznymi (np. ASUS Zephyrus G14) znowu pokazują obraz zamiast samego logo.

### Naprawione
- **Karta ekranu bez monitora** (`src/nadzorca/urzadzenia.c`, `src/ekran/drm.c`, `src/wspolne/k1_karty.h`): bez konsoli jądra
  nikt nie sprawdza wyjść przed usługą ekranu, więc sysfs często pokazuje na każdej karcie stan „unknown” zamiast „connected” —
  reguła `k1_karta_ekranu` brała wtedy kartę o najniższym numerze (Zephyrus G14: Radeon RX 6700S jako card0, ekran laptopa na
  zintegrowanym 680M jako card1). Ekran kończył się kodem 1 („brak podłączonego monitora”), ponawiany na tej samej karcie,
  aż nadzorca go wyłączył — system działał, obraz nie. Teraz ekran kończy się kodem `K1_EKRAN_BEZ_MONITORA` (4), nadzorca
  zapamiętuje tę kartę i przy następnym starcie ekranu daje inną; gdy żadna nie ma monitora, próbuje znowu wszystkich.
  Przyczynę pokazał raport bez obrazu z 0.22.5.

## [0.22.5] — 2026-12-16

**Raport, gdy ekran zostaje czarny.** Gdy przez 90 sekund od startu K1 nic nie narysuje (zostaje logo albo czarny ekran),
zapisuje sam raport na podłączony zwykły pendrive z FAT32 — log startu i sprzęt, jak w trybie ratunkowym.

Opis w K1: Gdy po starcie przez 90 sekund nic się nie pokaże, K1 sam zapisze raport na podłączony pendrive z FAT32.

### Dodane
- **Raport bez obrazu** (`src/nadzorca/rozruch.c`): brak pierwszej klatki ekranu (`EKRAN_OBRAZ`) 90 s po starcie → jeden raport
  (`raport_zapisz`, ta sama droga co w trybie ratunkowym) na zwykły pendrive z FAT32, nigdy na pendrive K1. Do szukania
  przyczyny startu bez obrazu na nowym sprzęcie (ASUS Zephyrus G14: logo K1 zostaje, K1 nie rysuje pulpitu).

## [0.22.4] — 2026-12-16

**Pilna poprawka: uszkodzone dane na dysku nie blokują już startu.** Po uszkodzeniu partycji danych K1 z hasłem
pokazywał „Złe hasło” w kółko — także po starcie z pendrive'a, bo pendrive brał dane z dysku (ADR 0091).

Opis w K1: Uszkodzone dane na dysku ani zawieszony TPM nie blokują już startu: K1 uruchamia się bez nich, a z pendrive'a — z danymi pendrive'a.

### Naprawione
- **„Złe hasło” przy uszkodzonych danych** (`src/skarbiec/haslo.c`, `src/logowanie/main.c`): gdy hasło jest poprawne,
  a magazynu nie da się odczytać, ekran logowania pisze „Dane na dysku są uszkodzone. Uruchamiam bez nich…” i pulpit
  startuje z danymi tylko w pamięci; partycja zostaje nietknięta, następny start próbuje znowu. Inne błędy — „Nie udało
  się odblokować”, nie „Złe hasło”.
- **Start z pendrive'a przy uszkodzonych danych na dysku** (`src/nadzorca/urzadzenia.c`, `skarb.c`; korekta ADR 0018):
  gdy K1-DANE z dysku nie daje się otworzyć, a K1 wystartował z pendrive'a, skarbiec uruchamia się ponownie z K1-DANE
  pendrive'a. Partycja na dysku zostaje nietknięta, a Instalator może zainstalować K1 na dysku od nowa.
- **Start nie czeka na TPM** (`src/nadzorca/tpm.c`): nadzorca pyta TPM, zanim cokolwiek narysuje (także w trybie
  ratunkowym). Polecenie do TPM idzie teraz bez blokowania, z limitem 5 s; TPM, który milczy, jest pomijany do
  następnego startu, a K1 startuje bez niego (bez licznika wersji i sprawdzania danych). Wcześniej zawieszony TPM
  zatrzymywał start na logo.

## [0.22.3] — 2026-12-16

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Jądro Linux 7.3.9** — poprawki bezpieczeństwa i błędów (było 7.3.8).
- **Przeglądarka: Firefox ESR 153.9.0esr-1~deb13u1** i biblioteki z Debiana 13 — poprawki bezpieczeństwa (pakietów zmienionych: 2).
- **Aplikacja ze Sklepu (discord):** biblioteki z Debiana 13 — poprawki bezpieczeństwa, nowy obraz w Sklepie (pakietów zmienionych: 1).

## [0.22.2] — 2026-12-14

**Przeniesienie z Bety (`0.22.1 BETA`): poprawki po audycie i porządki.** Zbiorcze wydanie gałęzi Głównej przenoszące
zmiany sprawdzone w `0.22.1 BETA`: uszczelnienie granic sprawdzania danych (start rdzenia, TPM, arytmetyka czasu
i sektorów, odbiór w instalatorze sieciowym i wejściu), domknięcie wymazywania sekretów na ścieżkach błędu, usunięcie
wycieków deskryptorów oraz uporządkowanie kierunku zależności wspólnych modułów (przeniesienie współdzielonych części
do `src/wspolne/`). Formaty danych w skarbcu, na dysku i w sieci nie uległy zmianie.

Opis w K1: Poprawki bezpieczeństwa i stabilności po audycie systemu: dokładniejsze sprawdzanie danych, wymazywanie haseł przy błędach i porządki w kodzie.

### Naprawione
- **Sprawdzanie granic, czasu i `lseek` / `EINTR`** (`src/initramfs/main.c`, `src/nadzorca/inst_okno.c`,
  `src/nadzorca/tpm.c`, `src/wspolne/k1_io.h`, `src/wejscie/main.c`, `src/instalator/siec.c`, `src/instalator/gpt_czytaj.c`,
  `src/wspolne/k1_paczka.c`, `k1_ogloszenie.c`, `k1_sklep.c`, `k1_okno_zapisu.c`, `k1_mapa.c`): sprawdzenie ujemnego wyniku
  `lseek` przed rzutowaniem bez znaku i ochrona przed przepełnieniem rozmiaru rdzenia przed dm-verity; zerowanie struktury
  odpowiedzi TPM na wejściu `rozmowa()` i ponawianie po `EINTR`; arytmetyka czasu i sektorów bez przepełnienia dodawania
  i mnożenia; ochrona `n < 2` i `EINTR` w `k1_czytaj_plik`; obsługa `poll` + `EINTR` i pełnego zapisu `k1_pisz_calosc`
  w instalatorze sieciowym; poszerzenie arytmetyki osi i kółka myszy w `wejscie` do `int64_t`; osłona przed `memset(NULL, 0, 0)`
  dla pustego wiersza BMP RLE w `src/dekoder/wuffs.c` (znalezione przez `fuzz_dekoder`, plik Wuffs bez zmian; test regresji
  w `testy/host/test_dekoder.c`).
- **Wymazywanie sekretów na ścieżkach błędu** (`src/skarbiec/haslo.c`, `src/ekran/schowek.c`, `src/siec/wybor.c`,
  `src/siec/pamiec.c`, `src/nadzorca/wifi_polacz.c`, `src/gui/haslo.c`, `src/logowanie/main.c`): czyszczenie buforów haseł,
  kluczy Wi-Fi i odrzuconego schowka na wszystkich ścieżkach błędu, zerowanie stanu `klucz_ma` i `ssid` przy wczesnych
  zwrotach oraz zastąpienie ręcznych pętli `volatile` wspólnym `k1_wymaz()`.
- **Wycieki deskryptorów, błędy zapisu i komunikacja `ekran`** (`src/skarbiec/dok_kanal.c`,
  `src/wspolne/k1_skarb_klient.c`, `src/ekran/zdjecie.c`, `src/ekran/okna.c`, `src/ekran/main.c`,
  `src/nadzorca/aktualizacja.c`, `zasoby.c`, `sklep_katalog.c`, `strefy_pliki.c`, `obraz_strefy.c`): domykanie deskryptorów
  w ścieżkach błędu i przy niezgodnym `obiekt` w `k1_skarb_czytaj`, przerwanie zapisu tapety przy błędzie kawałka,
  wykrywanie nowego `gui` wywołaniem `akt_nowy_gui()`, zamknięcie slotu transferu pliku strefy przy błędzie memfd,
  poszerzenie bufora nazwy obrazu strefy (`nazwa[32]`) oraz ujednolicenie odbioru komunikatów w `ekran`.

### Porządki
- **Kierunek zależności (6 → 0 krawędzi pod prąd i w bok poza `src/strefa/`)**: przeniesiono wspólne definicje i czyste
  moduły (`k1_skala_auto.h`, `k1_ikony.h`, `K1_WYLACZANIE_OBIEG`, `k1_czas.{c,h}`, `k1_gpt.{c,h}`, `k1_fat.{c,h}`,
  `k1_fat_nazwy.c`) do `src/wspolne/` z aktualizacją `Makefile`, testów i dokumentacji komponentów.
- **Usunięcie martwego kodu, duplikacji, wyjątków i zbędnych komentarzy**: usunięto nieużywaną funkcję `k1_mag_kompaktuj()`
  i pustą pętlę samokopiowania w `src/nadzorca/raport.c`; dodano wspólne `k1_same_zera()` w `src/wspolne/k1_bajty.h`;
  przeniesiono limit pamięci aplikacji `pamiec_mib` do tabeli `K1_APLIKACJE`; usunięto 89 zbędnych komentarzy i dodano
  testy brzegowe oraz regresji w `testy/host/`.

## [0.22.1] BETA — 2026-12-14

**Poprawki po audycie i porządki.** Pierwsze wydanie na gałęzi Beta: uszczelnienie granic sprawdzania danych (start
rdzenia, TPM, arytmetyka czasu i sektorów, odbiór w instalatorze sieciowym i wejściu), domknięcie wymazywania sekretów
na ścieżkach błędu, usunięcie wycieków deskryptorów oraz uporządkowanie kierunku zależności wspólnych modułów
(przeniesienie współdzielonych części do `src/wspolne/`). Formaty danych w skarbcu, na dysku i w sieci nie uległy
zmianie (zgodność z powrotem na gałąź Główną).

Opis w K1: Poprawki bezpieczeństwa i stabilności po audycie systemu: dokładniejsze sprawdzanie danych, wymazywanie haseł przy błędach i porządki w kodzie.

### Naprawione
- **Sprawdzanie granic, czasu i `lseek` / `EINTR`** (`src/initramfs/main.c`, `src/nadzorca/inst_okno.c`,
  `src/nadzorca/tpm.c`, `src/wspolne/k1_io.h`, `src/wejscie/main.c`, `src/instalator/siec.c`, `src/instalator/gpt_czytaj.c`,
  `src/wspolne/k1_paczka.c`, `k1_ogloszenie.c`, `k1_sklep.c`, `k1_okno_zapisu.c`, `k1_mapa.c`): sprawdzenie ujemnego wyniku
  `lseek` przed rzutowaniem bez znaku i ochrona przed przepełnieniem rozmiaru rdzenia przed dm-verity; zerowanie struktury
  odpowiedzi TPM na wejściu `rozmowa()` i ponawianie po `EINTR`; arytmetyka czasu i sektorów bez przepełnienia dodawania
  i mnożenia; ochrona `n < 2` i `EINTR` w `k1_czytaj_plik`; obsługa `poll` + `EINTR` i pełnego zapisu `k1_pisz_calosc`
  w instalatorze sieciowym; poszerzenie arytmetyki osi i kółka myszy w `wejscie` do `int64_t` (brak UB dla `INT32_MIN`).
- **Wymazywanie sekretów na ścieżkach błędu** (`src/skarbiec/haslo.c`, `src/ekran/schowek.c`, `src/siec/wybor.c`,
  `src/siec/pamiec.c`, `src/nadzorca/wifi_polacz.c`, `src/gui/haslo.c`, `src/logowanie/main.c`): czyszczenie buforów haseł,
  kluczy Wi-Fi i odrzuconego schowka na wszystkich ścieżkach błędu, zerowanie stanu `klucz_ma` i `ssid` przy wczesnych
  zwrotach oraz zastąpienie ręcznych pętli `volatile` wspólnym `k1_wymaz()`.
- **Wycieki deskryptorów, błędy zapisu i komunikacja `ekran`** (`src/skarbiec/dok_kanal.c`,
  `src/wspolne/k1_skarb_klient.c`, `src/ekran/zdjecie.c`, `src/ekran/okna.c`, `src/ekran/main.c`,
  `src/nadzorca/aktualizacja.c`, `zasoby.c`, `sklep_katalog.c`, `strefy_pliki.c`, `obraz_strefy.c`): domykanie deskryptorów
  w ścieżkach błędu i przy niezgodnym `obiekt` w `k1_skarb_czytaj`, przerwanie zapisu tapety przy błędzie kawałka zamiast
  nadpisania nagłówka, wykrywanie nowego `gui` wywołaniem `akt_nowy_gui()` zamiast porównywania numerów fd, zamknięcie
  slotu transferu pliku strefy przy błędzie memfd, poszerzenie bufora nazwy obrazu strefy (`nazwa[32]`) oraz ujednolicenie
  odbioru komunikatów w `ekran` przez `k1_komunikat_z_deskryptorem()` i `k1_odbierz_komunikat()`.

### Porządki
- **Kierunek zależności (6 → 0 krawędzi pod prąd i w bok poza `src/strefa/`)**: przeniesiono współdzielone definicje
  i czyste moduły do `src/wspolne/` — `k1_skala_auto.h` (z `src/grafika/k1_skala.h`), `k1_ikony.h` (z
  `src/przybornik/k1_rysuj.h`), `K1_WYLACZANIE_OBIEG` (do `src/wspolne/k1_komunikat.h`), `k1_czas.{c,h}` (z
  `src/przybornik/`), `k1_gpt.{c,h}` (z `src/instalator/gpt.{c,h}`) oraz `k1_fat.{c,h}` i `k1_fat_nazwy.c` (z
  `src/czytnik/`), z aktualizacją `Makefile`, testów i dokumentacji komponentów.
- **Usunięcie martwego kodu, duplikacji i wyjątków**: usunięto nieużywaną funkcję `k1_mag_kompaktuj()` z
  `src/skarbiec/magazyn.{c,h}` oraz pustą pętlę samokopiowania w `src/nadzorca/raport.c`; dodano wspólne `k1_same_zera()`
  w `src/wspolne/k1_bajty.h` (zastąpiło 5 lokalnych kopii `zera()`); przeniesiono limit pamięci aplikacji `pamiec_mib` do
  tabeli `K1_APLIKACJE` (`src/wspolne/k1_uslugi.h`, usunięto wyjątek `if` w `src/nadzorca/profile.c`).
- **Komentarze i testy regresji**: usunięto 89 zbędnych komentarzy znacznikowych i powtarzających kod; dodano testy
  brzegowe i regresji w `testy/host/` (`test_odbior.c`, `test_wifi_polacz.c`, `test_gpt_obok.c`, `test_gpt.c`,
  `test_paczka.c`, `test_ogloszenie.c`, `test_sklep.c`).

## [0.22.0] — 2026-12-14

**Gałąź Beta.** K1 zyskuje drugą gałąź aktualizacji: obok **gałęzi Głównej** (zalecanej, którą automatycznie utrzymuje
robot aktualizacji) pojawia się **gałąź Beta**, na którą będą trafiać nowe zmiany do wcześniejszego sprawdzenia na
sprzęcie, zanim wejdą do Głównej. W Ustawieniach → Aktualizacje pojawiła się lista rozwijana „Gałąź aktualizacji”
z wyborem „Główna (zalecana)” albo „Beta — nowości wcześniej, mogą mieć błędy” (przełączenie na Betę wymaga
potwierdzenia w okienku). K1 pobiera ogłoszenia wydań i katalog Sklepu wyłącznie z wybranej gałęzi, każda wersja Beta
nosi dopisek „BETA” (w Ustawieniach, okienku aktualizacji, ekranie ratunkowym i raporcie), a powrót na Główną zostawia
wszystkie dane nienaruszone. Sama gałąź `beta` w repozytorium i pierwsze próbne wydanie Beta zostaną otwarte po
opublikowaniu 0.22.0.

Opis w K1: Gałąź aktualizacji w Ustawieniach (Aktualizacje): można zostać przy Głównej albo włączyć Betę z nowościami wcześniej, bez ryzyka dla danych.

### Dodane
- **Architektura i zasady gałęzi Beta** (ADR 0090, `docs/SLOWNIK.md`, `docs/RYZYKA.md`): podział na gałąź Główną
  (`main`) i Betę (`beta`), wspólny licznik numerów w MINOR (unikatowe tagi `k1-vX.Y.Z`), zasada „drzwi w jedną stronę”
  (Z1: Beta nie zostawia w skarbcu ani układzie dysku niczego, czego Główna nie przeczyta), brak automatycznego cofania
  wersji przy powrocie na Główną (D3) oraz procedury przeniesienia do Głównej (D4), wyrzucenia Bety przez wydanie
  powrotu (Z2), cofnięcia pojedynczej złej Bety (Z3) i pilnej poprawki (D5) w `docs/komponenty/robot.md`,
  `docs/komponenty/aktualizacja.md` i `docs/INSTRUKCJA.md`.
- **Flaga gałęzi w podpisanych formatach** (`src/wspolne/k1_ogloszenie.h`, `k1_sklep.h`, `k1_wydania.h`,
  `narzedzia/wydanie.c`, `scripts/wspolne.sh`): flaga `K1_OGL_BETA` w ogłoszeniu formatu 2 i `K1_SKLEP_BETA` w katalogu
  Sklepu (w podpisanej części — starsze K1 do 0.21.x odrzucają Betę), gałąź budowy `K1_GALAZ` (`K1_GALAZ_BUDOWY`),
  polecenie `wydanie na-bete` (przepisanie ogłoszenia Głównego na Betę przy D6 i Z2).
- **Obsługa wybranej gałęzi w systemie** (`src/nadzorca/aktualizacja.c`, `aktualizacja_ust.c`, `sklep_katalog.c`,
  `src/instalator/siec.c`, `src/wspolne/k1_kom_nadzorca.c`): zapis wyboru w skarbcu w formacie `K1S2` (z zachowaniem
  odczytu starszego `K1S1` jako Głównej; bez zapisu domyślnie gałąź budowy — D2), adresy obu gałęzi (`latest/download/…`
  oraz `download/k1-galaz-beta/…`), sprawdzanie flagi gałęzi dla ogłoszeń i katalogu Sklepu oraz usuwanie nieinstalowanej
  wersji z poczekalni po zmianie gałęzi.
- **Wybór gałęzi i oznaczenia „BETA” w interfejsie** (`src/aplikacje/ustawienia/aktualizacje_galaz.c`,
  `aktualizacje_siec.c`, `informacje.c`, `src/gui/aktualizacja.c`, `src/nadzorca/raport.c`, `src/nadzorca/ratunek.c`):
  lista „Gałąź aktualizacji”, okienko potwierdzenia „Przełączyć na gałąź Beta?”, zdanie wyjaśniające powrót bez cofania
  wersji (D3), oznaczenie „BETA” w wersji oraz nowe zrzuty wzorcowe (jasny, ciemny, 150 % — D7).
- **Wydania obu gałęzi, synchronizacja i robot** (`.github/workflows/k1.yml`, `ogloszenie.yml`, `robot.yml`,
  `scripts/nastepna-wersja.sh`, `opisy-wersji.py`, `notatki-wydania.py`, `pliki-wydania.sh`, `scal-galezie.py`,
  `synchronizuj-bete.sh`, `beta-rowna-glownej.sh`, `robot.sh`): wydania wstępne Bety z zapisem do `k1-galaz-beta`
  i strażą „latest”, codzienne odświeżanie podpisu ogłoszenia i katalogu Bety, wspólny licznik numerów u robota,
  odświeżanie ogłoszenia Bety przez `na-bete`, gdy Beta nie ma własnych zmian ponad Główną, oraz narzędzia synchronizacji
  `main` → `beta`.
- **Test powrotu z Bety i szablon PR-a** (`scripts/test-powrot.sh`, `testy/system/t_powrot.c`,
  `.github/pull_request_template.md`): dwufazowy test QEMU (w `scripts/testy.sh`) sprawdzający zapis plików, ustawień,
  sesji i aplikacji ze Sklepu na Becie, aktualizację powrotu przez sieć do kodu Głównej o wyższym numerze i pełną
  czytelność wszystkich danych po powrocie (w tym test negatywny katalogu Bety pod `latest`); szablon PR-a z sekcją
  „Drzwi w jedną stronę”.

### Zmienione
- `scripts/test-aktualizacja-siec.sh`, `scripts/zbuduj-obraz.sh`, `scripts/zbuduj-usb.sh`, `testy/host/test_wydania.sh`,
  `testy/host/test_synchronizacja.sh`, `testy/host/test_ogloszenie.c`, `testy/host/test_sklep.c`,
  `testy/host/test_siec_instalatora.c`: pokrycie testami flag gałęzi, wyboru gałęzi z listy, odmowy ogłoszeń i katalogów
  drugiej gałęzi, wzorców D7, skryptów wydania i synchronizacji.

### Porządki
- `src/instalator/siec.c`: usunięto podwójny odczyt i podwójną weryfikację podpisu ogłoszenia z poczekalni w `stan()`,
  ujednolicono zapis znaku poczekalni w `pobierz()` przez `zapisz_znak()` oraz nazwę gałęzi w logach przez
  `galaz_nazwa()`.
- `src/nadzorca/aktualizacja.c`, `aktualizacja_ust.c`: nazwano stany zmiany gałęzi (`GZ_NIC`, `GZ_WYBOR`, `GZ_ODCZYT`),
  wydzielono ponowne wysyłanie stanu do `gui` (`wyslij_gui()`) z `akt_okresowe()`, uaktualniono komentarz obiektu
  `K1_OB_AKTUALIZACJE`.
- `src/aplikacje/ustawienia/aktualizacje_siec.c`: przestano powtarzać wiersz logu `aktualizacje: sieć — pobieram` przy
  każdym procencie postępu (log powstaje przy zmianie etapu, wyniku sprawdzenia, stanu albo gałęzi).
- Przegląd wpisów tymczasowych (`docs/DO_ZROBIENIA.txt` pkt 6, `k1: tymczasowe`): brak zaległych pozycji; robot
  aktualizacji włączony.

## [0.21.5] — 2026-12-13

Cztery zgłoszenia z GitHuba (etykiety „Warte poprawy” i „Błąd”). Po wpisaniu hasła ekran już nie gaśnie na chwilę, a od
włączenia do pulpitu widać jedno tło — to z ekranu hasła. Na pulpicie można zaznaczyć kilka ikon ramką (przeciągając po
pustym miejscu) i przesunąć je razem, przenieść do Kosza albo usunąć z pulpitu jednym poleceniem. W Notatkach tekst
zaznacza się, przeciągając myszą (i Shift + kliknięciem). W przeglądarce karty da się znowu przestawiać, przeciągając je po
pasku kart, a karta przeciągnięta poza pasek otwiera się w nowym oknie.

Opis w K1: Ekran nie gaśnie po haśle, ikony pulpitu zaznaczysz ramką, tekst w Notatkach — myszą, a karty przeglądarki przestawisz, przeciągając je.

### Naprawione
- **Przestawianie kart w przeglądarce** (#42; `src/strefa/kompozytor/przeciaganie.c`, `dane.c`, `wejscie.c`): kompozytor
  strefy anulował od razu każde przeciąganie zaczęte w strefie (`wl_data_device.start_drag`), więc kart, odnośników ani
  obrazków nie dało się przeciągać. Teraz prowadzi je według protokołu, póki lewy przycisk jest wciśnięty: oferta typów
  źródła dla powierzchni pod kursorem (`data_offer`, `enter`, `motion`, `leave`), `target` i `action` do źródła, przy
  puszczeniu `drop` albo `cancelled`. Dane idą prosto od źródła do celu (`receive` → `send` z tym samym deskryptorem);
  oferty dostają tylko powierzchnie tego samego klienta — nic nie wychodzi tą drogą ze strefy (pliki dalej tylko przez
  agenta K1, ADR 0052). Wpisywanie adresu („Otwórz w…”) przeniesione do `wpis.c`.
- **Ciemny ekran po haśle** (#21; `src/nadzorca/skarb.c`, `src/ekran/zapis.c`, `zdjecie.c`, `src/przybornik/k1_rysuj.c`):
  po odblokowaniu skarbca nadzorca zatrzymywał ekran, żeby nowy wczytał zapisane ustawienia — z nim znikały bufory obrazu
  i ekran był ciemny przez ok. 1 s. Teraz nadzorca wysyła ekranowi `SKARB_STAN` kanałem sterowania (dozwolony też w tę
  stronę, `k1_kom_skarb.c`), a ekran wczytuje ustawienia i stosuje je bez restartu. Gdy skarbiec jest zablokowany hasłem,
  ekran rysuje tło ekranu hasła (`k1_tlo_hasla`, wspólne z `logowanie`) zamiast tapety domyślnej — przy starcie nie
  mignie już inna tapeta.

### Dodane
- **Ramka zaznaczenia na pulpicie** (#22; `src/gui/pulpit_zazn.c`, `pulpit.c`, `rozmieszczenie.c`, `kontekst.c`):
  przeciągnięcie po pustym miejscu pulpitu rysuje ramkę i zaznacza ikony w niej (z Ctrl — dodaje do zaznaczenia).
  Zaznaczone ikony przesuwa się razem (wszystkie albo żadna — gdy któraś się nie mieści, zostają), a upuszczone na folder
  albo Kosz idą tam razem. Menu pod prawym przyciskiem na zaznaczonych: „Przenieś do Kosza” (pliki) i „Usuń z pulpitu”
  (aplikacje i sesje). Siatka pulpitu wydzielona do `pulpit_siatka.c`. Nowe pojęcie: **ramka zaznaczenia**
  (`docs/SLOWNIK.md`).
- **Zaznaczanie tekstu myszą w Notatkach** (#23; `src/aplikacje/notatki/main.c`, `schowek.c`): wciśnięcie lewego przycisku
  stawia kursor, przeciąganie zaznacza (przy górnej i dolnej krawędzi tekst się przewija), Shift + kliknięcie zaznacza od
  kursora do miejsca kliknięcia.

### Zmienione
- `scripts/test-m4.sh`: sprawdza, że ekran startuje raz przed pierwszym pulpitem (przebieg z hasłem), ramkę zaznaczenia,
  menu zaznaczonych, przesunięcie dwóch ikon razem, zaznaczanie myszą i Shift + kliknięciem w Notatkach; limit przebiegu
  pulpitu — trzy razy czas podstawowy. Stanowisko: scenariusz `karty.py` (karta przeciągnięta po pasku zmienia miejsce —
  ze zrzutów; przeciągnięta poza pasek — przeglądarka działa dalej).

## [0.21.0] — 2026-12-13

**Skalowanie interfejsu.** K1 dopasowuje wielkość tekstu, okien i ikon do ekranu. Na gęstych ekranach (Zephyrus G14,
laptopy Full HD i 4K) wszystko jest większe i wygodne do czytania, a na IdeaPadzie i X230 zostaje jak dotąd — większa
rozdzielczość dalej daje więcej miejsca, tylko bez drobnego tekstu. Domyślnie skalę dobiera K1 sam z wymiarów ekranu;
w Ustawieniach → Ekran można wybrać 75, 100, 125 albo 150 %, a rozdzielczość i skalę wybiera się teraz z listy
rozwijanej. Skala obejmuje pulpit, paski, menu Start, wszystkie aplikacje K1, ekran hasła, ekran zabezpieczeń, ramkę
okien przeglądarki i Discorda oraz kursor. Strona w przeglądarce przyjmuje nową skalę po ponownym otwarciu sesji.

Opis w K1: Interfejs w skali ekranu — K1 sam dobiera wielkość tekstu, okien i ikon, a w Ustawieniach (Ekran) można wybrać 75–150 %.

### Dodane
- **Skala interfejsu** (ADR 0089): 75, 100, 125 albo 150 %, jedna dla całego ekranu. Przybornik, powłoka i ekran hasła
  rysują w **pikselach interfejsu** (te same liczby w każdej skali, siatka 4 px przechodzi w całe piksele 3 / 4 / 5 / 6),
  ekran składa w pikselach ekranu. Cztery komplety czcionek IBM Plex wypalone przy budowie (`narzedzia/czcionki.c`) —
  tekst ma w każdej skali tę samą szerokość co przy 100 %. Zdjęcia, miniatury i wykresy rysowane w pikselach ekranu
  (ostrzej przy 125 i 150 %).
- **Skala automatyczna:** z gęstości ekranu (milimetry z EDID), pierwiastek z gęstości / 100 ppi, najbliższy krok
  100–150 %, ekran w pikselach interfejsu co najmniej 1280 × 720 (`k1_skala_auto`). IdeaPad 110 i X230 — 100 %,
  15,6″ Full HD — 125 %, Zephyrus G14 — 150 %. Raport K1 (Ustawienia → Informacje) ma dział „Ekrany” z wierszem
  „skala automatyczna: N % (P ppi)”.
- **Ustawienia → Ekran:** listy rozwijane „Rozdzielczość” (tryby ekranu, zalecana podpisana) i „Skala”
  („Automatycznie (N %)”, 75–150 %); skala, która przy danej rozdzielczości się nie mieści (ekran w pikselach interfejsu
  mniejszy niż 1024 × 640), jest wyszarzona z dopiskiem „za duża dla ekranu”. Wybór zostaje w skarbcu. Nowa część
  przybornika: lista rozwijana (`k1_lista`).
- **Ekran w skali:** ramka okna strefy, przyciski i uchwyty, pigułka głośności, pasek pełnego ekranu, „Wyłączanie”,
  kursor; obszar roboczy i maksymalizacja liczone w skali, zapamiętany rozmiar okna sesji w pikselach interfejsu.
- **Strefy w skali:** VMM podaje skalę gościowi przy starcie (`k1.skala`); Firefox rysuje strony i menu w skali K1
  (`layout.css.devPixelsPerPx`), strefa próbna loguje skalę, którą dostała.

### Zmienione
- Po zmianie rozdzielczości wybrana skala, która się nie mieści, ustępuje najbliższej mniejszej (ekran mówi o tym
  w logu, Ustawienia — w liście); zapis ustawień ekranu `K1U5` z polem skali (`K1U4` czytany dalej).
- Budżet pamięci powierzchni powłoki rośnie z kwadratem skali; gui usuwa stare panele przed utworzeniem nowych.
- Nowe okno w skali innej niż 100 % staje od razu nad dolnym paskiem; okna w skali zostają w obszarze roboczym.
- Menu Start i menu kontekstowe pokazują się dopiero po narysowaniu nowej listy (wcześniej przez klatkę było widać
  poprzednią).

### Naprawione
- `k1_tekst` z szerokością węższą niż „…” rysował cały tekst poza ramką — teraz nic.

### Porządki
- Rozwiązania tymczasowe: przegląd 0.21.0 — w kodzie żadnego, w `docs/DO_ZROBIENIA.txt` żadnego wpisu.
- Kroki skali w jednej tabeli `K1_SKALE`: lista „Skala” w Ustawieniach i sprawdzanie skali automatycznej w komunikacie
  biorą je z tabeli (wcześniej powtórzone liczby); szerokość dolnego paska liczona z najwęższego ekranu, który K1
  układa (`K1_SKALA_MIN_SZER`), tej samej stałej co reguła „skala się mieści”.
- Przełącznik testowy „k1-test-opis-s<skala>” zostaje — używa go `scripts/test-skala.sh`.
- Słownik: „piksel interfejsu”, „piksel ekranu”, „skala”, „skala obowiązująca”, „lista rozwijana”.
- Testy: `scripts/test-skala.sh` (aplikacje, powłoka, ekran i strefa próbna przy 150, 125 i 75 %), `test-m4` (zmiana
  skali i rozdzielczości w Ustawieniach), zrzuty wzorcowe 125 i 150 % (Ustawienia → Ekran, menu Start, Kalkulator),
  `test_lista`, `test_skala_auto`.
- Zostaje na później: Discord i okna GTK Firefoksa w 100 % (kompozytor strefy bez `wp_fractional_scale_v1`), zmiana
  skali strefy bez ponownego otwarcia sesji, kroki ponad 150 %.

## [0.20.18] — 2026-12-12

Discord znowu startuje i ma dźwięk. Od 0.20.15 serwer dźwięku w strefie Discorda nie mógł otworzyć karty strefy, a
Discord bez żadnego wyjścia dźwięku zamykał okno zaraz po „Uruchamianie” (Zephyrus) albo pokazywał pasek „instalacja
uszkodzona” (IdeaPad). Karta strefy znowu działa, a gdyby kiedyś nie wystartowała, serwer dostaje ciche wyjście
zastępcze i Discord działa dalej.

Opis w K1: Discord znowu startuje i ma dźwięk — okno nie zamyka się już po „Uruchamianie”, a pasek „instalacja uszkodzona” nie wraca.

### Naprawione
- **Wyjście karty w strefie Discorda** (`scripts/zbuduj-strefe.sh`, `jadro/strefa.config`): nie startowało od 0.20.15
  z dwóch powodów. Plik `99-pulse.conf` z pakietu pulseaudio kazał ALSA ładować wtyczkę z libasound2-plugins, której
  w obrazie nie ma, więc cała konfiguracja ALSA nie działała („Unknown PCM”) — budowa obrazów strefy go usuwa. Jądro
  strefy nie miało zegara PCM, o który PulseAudio przy karcie virtio-snd (flaga BATCH) zawsze prosi, więc
  `snd_pcm_sw_params` kończyło się ENOENT — jądro strefy ma teraz `SND_PCM_TIMER` (węzeł `/dev/snd/timer`).
- **Discord bez wyjścia dźwięku** (`src/strefa/gosc/pulse.c`, `aplikacja.c`, `sesja.c`, `src/strefa/sterowanie.c`):
  serwer PulseAudio aplikacji po nieudanym module wyjścia działał dalej bez żadnego wyjścia, a Discord kończył wtedy
  okno dwiema awariami procesu strony (sygnał 11). Teraz serwer ma zawsze wyjście — kartę strefy albo ciche zastępcze
  (`module-null-sink`), gdy wyjście karty nie wystartowało albo strefa nie ma karty; mikrofon, który nie wystartuje,
  pomija. `gosc` czeka do 3 s na węzły karty. Co dostał serwer, gość mówi VMM-owi wierszem „dzwiek W M”, a VMM zapisuje
  to raz w logu K1 („gość: dźwięk aplikacji — wyjście: …; mikrofon: …”) — widać to w raporcie z Ustawień → Informacje.

### Zmienione
- **Prawdziwy Discord na stanowisku przed wydaniem** (decyzja właściciela 2026-12-12; `AGENTS.md`, `docs/TESTY.md`,
  `scripts/stanowisko.sh`, `testy/stanowisko/`): wydanie, które zmienia Discorda albo strefy, czeka na przebieg
  prawdziwego Discorda na stanowisku z serwerem dźwięku i piaskownicą jak w strefie (`K1_PULSE=1`,
  `K1_PIASKOWNICA=1` — korzeń przeniesiony `pivot_root`, piaskownica Chromium włączona) — do okna logowania, bez awarii
  okna. Wydania robota — bez tego.
- `scripts/test-discord.sh` sprawdza wyjście karty strefy i wpis o dźwięku aplikacji; Ustawienia otwiera z paska
  (z zainstalowanym Discordem lista menu Start przewijała się po pierwszym opisie i kliknięcie trafiało w Podgląd).

## [0.20.17] — 2026-12-11

Druga połowa zgłoszonych błędów. Przeglądarka z szybką grafiką na Radeonach nie pokazuje już czarnych pasków: strefa
oddaje Firefoksowi bufor okna dopiero wtedy, gdy ekran K1 potwierdzi, że pokazuje nowszy (#28, #32). Wbudowany
mikrofon laptopów z Ryzenem 6000 (Zephyrus G14 2022) działa w K1 i w Discordzie — K1 obsługuje mikrofon cyfrowy
koprocesora dźwięku AMD (#15). Gdy po starcie Zephyrusa jest tylko HDMI, a głośniki laptopa zgłoszą się później,
dźwięk przełącza się na nie (#17). Discord z szybką grafiką startuje bez osobnej piaskownicy procesu GPU, a jeśli
mimo to nie pokaże okna, uruchamia się od nowa bez szybkiej grafiki (#19).

Opis w K1: Przeglądarka bez czarnych pasków przy szybkiej grafice na kartach AMD, wbudowany mikrofon laptopów z Ryzenem 6000 w K1 i w Discordzie, głośniki Zephyrusa po każdym starcie, Discord z szybką grafiką.

### Naprawione
- **Czarne paski w przeglądarce z szybką grafiką** (`src/strefa/okno_bufor.c`, `src/strefa/okno.c`,
  `src/strefa/vsock.c`, `src/strefa/gosc/sesja_petla.c`, `src/strefa/kompozytor/zawartosc.c`, `dmabuf.c`, `main.c`,
  `test_zawartosc`; zamyka #28, #32): 0.20.15 zwalniała wypchnięty bufor po `PAGE_FLIP` w strefie, ale jądro strefy
  kończy przełączenie na buforze blob karty od razu (`virtgpu_plane.c`: płot tylko dla buforów dumb i importowanych),
  więc Firefox rysował w buforze, który ekran K1 wciąż wyświetlał. Teraz VMM po każdym `K1_KOM_RAMKA` mówi gościowi,
  który zasób karty jest na ekranie K1 (`pokazany <zasób>` na porcie 1 vsock; 0 — własne piksele okna), `gosc`
  przekazuje to kompozytorowi sygnałem `SIGRTMIN + 2`, a kompozytor oddaje (`wl_buffer.release`) bufor, który był
  wyświetlaczem, dopiero gdy K1 pokazuje nowszy (zasób z `VIRTGPU_RESOURCE_INFO`); bufor odczytany tylko przez scenę
  wraca po najbliższym przełączeniu, bez potwierdzenia — po 1 s (wpis w logu kompozytora).
- **Wbudowany mikrofon na Zephyrusie G14 2022** (`jadro/k1.config`, `src/wspolne/k1_karty.c`, `src/nadzorca/dzwiek.c`,
  `test_karty`; zamyka #15): mikrofon tych laptopów to mikrofon cyfrowy (PDM) koprocesora dźwięku AMD ACP 6.x, nie
  kodeka HDA — K1 nagrywał z gniazda słuchawek. Jądro ma `SND_SOC`, `SND_SOC_AMD_ACP6x` i `SND_SOC_AMD_YC_MACH`
  (karta „acp6x” powstaje tylko, gdy ACPI albo tabela DMI mówi o mikrofonie); nadzorca wybiera kartę, która tylko
  nagrywa, przed nagrywaniem karty odtwarzania (czysta reguła `k1_mikrofon_dzwieku`), a gdy pojawi się później —
  uruchamia usługę dźwięku od nowa (nie liczy się jako awaria). Format 48 kHz, S32_LE, stereo usługa już obsługuje.
- **Discord bez mikrofonu przy błędzie wejścia** (`src/strefa/gosc/aplikacja.c`): moduł PulseAudio podany przez `-L`,
  który się nie załaduje, kończy cały serwer — teraz strefa uruchamia go od nowa bez wejścia (dźwięk działa, w logu
  „wejście PulseAudio (mikrofon) nie wystartowało”) i nie czeka 5 s na serwer, który już się zakończył.
- **Głośniki Zephyrusa po starcie** (`src/nadzorca/dzwiek.c`; zamyka #17): po 5 s bez karty analogowej nadzorca daje
  usłudze dźwięku HDMI i dotąd nie wracał do tego wyboru; gdy kodek ALC289 zgłosi się później, usługa dźwięku startuje
  od nowa z głośnikami laptopa (`pozniejsza_karta`, wpis „karta … z wyjściem analogowym pojawiła się później”).
- **Discord z szybką grafiką** (`src/strefa/gosc/aplikacja.c`, `sesja_petla.c`, `sesja.c`, `src/strefa/sterowanie.c`;
  zamyka #19): z szybką grafiką Discord dostaje `--disable-gpu-sandbox` (strefa jest jego piaskownicą — osobna maszyna);
  jeśli program skończy się przed pierwszym oknem albo nie pokaże go w 90 s, strefa kończy jego grupę procesów
  i uruchamia go od nowa z `--disable-gpu` — VMM zapisuje w logu K1 „aplikacja nie pokazała okna z szybką grafiką”
  (raport z Ustawień → Informacje pokaże, czy tak było).

## [0.20.16] — 2026-12-11

Trzy poprawki zgłoszonych błędów. „Otwórz…” w Muzyce otwiera okno wyboru pliku (#18). Po usunięciu K1 z dysku
wpis „Kons K1” nie wraca do menu startowego komputera przy kolejnym starcie z tego dysku (#14). Przed logo przy starcie
nie widać już kilku linijek tekstu z błędami GRUB-a (#16).

Opis w K1: Muzyka otwiera pliki przyciskiem „Otwórz…”, usunięty K1 nie wraca do menu startowego komputera, a przed logo przy starcie nie widać już linijek tekstu.

### Naprawione
- **„Otwórz…” w Muzyce** (`src/skarbiec/dok_kanal.c`, `scripts/test-muzyka.sh`; zamyka #18): tabela praw skarbca nie
  dawała Muzyce prawa `P_WYBIERZ`, więc skarbiec odmawiał prośby o okno wyboru pliku. `test-muzyka.sh` klika teraz
  „Otwórz…”, czeka na prośbę o okno wyboru od aplikacji 11, zamyka je Esc i sprawdza, że skarbiec niczego nie odmówił.
- **Wpis startowy po usunięciu K1** (`src/nadzorca/efi_wpis.c`, `docs/komponenty/nadzorca.md`; zamyka #14): nadzorca
  pamięta dysk, z którego w tej sesji usunięto K1, i przy potwierdzanym starcie z tego dysku nie odtwarza wpisu
  `Boot####`; nowa instalacja na ten dysk zeruje tę pamięć.
- **Tekst przed logo przy starcie** (`scripts/wspolne.sh`, `testy/qemu/k1qemu.py`; zamyka #16): konsola EFI GRUB-a 2.12
  przyjmuje kolor dopiero po pierwszym znaku (`term/efi/console.c`), więc `color_normal=black/black` przepadał,
  a nieudane próby trybów ekranu zostawiały szare wiersze „error: invalid video mode specification”. `grub.cfg`
  wypisuje teraz pusty wiersz przed kolorem i drugi po nim (na porcie szeregowym kolor idzie sekwencją ANSI bez końca
  wiersza); `k1qemu.py` nie bierze samego `\r` (GRUB kończy wiersze `\n\r`) za tekst wiersza, w który wpisało się jądro.

## [0.20.15] — 2026-12-09

**Oba błędy wciąż występują, mimo wprowadzonych w tej wersji poprawek.** W strefie Discorda działa teraz lekki serwer
dźwięku PulseAudio (tylko moduły ALSA, gniazdo lokalne i usypianie po sekundzie ciszy), więc moduł głosu Discorda widzi
mikrofon i wyjście dźwięku K1 (#15). Przy włączonej szybkiej grafice na Radeonach (Zephyrus G14) zamknięto trzy luki
synchronizacji klatek: Mesa przekazuje teraz uchwyty współdzielonych buforów do `VIRTGPU_EXECBUFFER` (jądro strefy
zakłada na nich płoty `dma_resv`), kompozytor strefy zwalnia zastąpione bufory i kończy wywołania klatki dopiero po
zakończeniu przełączenia ekranu (`PAGE_FLIP`), a ekran K1 odsyła `K1_KOM_RAMKA` dla okna na warstwie karty dopiero po
zakończeniu atomowego przełączenia płaszczyzn (#28).

Opis w K1: Próba poprawki mikrofonu w Discordzie i migania przeglądarki przy szybkiej grafice na kartach AMD — oba błędy wciąż występują.

### Zmienione
- **Mikrofon w Discordzie** (`strefy/discord.txt`, `scripts/odswiez-strefe.py`, `scripts/zbuduj-strefe.sh`,
  `src/strefa/gosc/aplikacja.c`, `testy/strefa/discord_probny.c`, `scripts/test-discord.sh`; zamyka #15): sam pakiet
  `libpulse0` (0.20.9) pozwalał załadować `discord_voice.node`, lecz bez działającego serwera PulseAudio moduł głosu
  i Chromium nie znajdowały mikrofonu. Warstwa Discorda zawiera teraz pakiet `pulseaudio` (bez nieużywanych modułów
  GStreamer/WebRTC/FFTW/X11 i bez skryptu `start-pulseaudio-x11`, S14), a `gosc/aplikacja.c` uruchamia serwer bez
  `default.pa` i bez ładowania modułów przez klientów, wyłącznie z wyjściem ALSA (`hw:0,0`), wejściem ALSA tylko przy
  obecności `/dev/snd/pcmC0D0c` (zgoda „Mikrofon”), gniazdem `/run/k1/pulse/native` i `module-suspend-on-idle timeout=1`
  (zachowany niezmiennik T4: karta nagrywania pozostaje zamknięta poza rozmową).
- **Miganie przeglądarki przy szybkiej grafice na kartach AMD** (`src/zewnetrzne/mesa/latki/04-amdgpu-virtio-uchwyty-buforow.patch`,
  `src/strefa/kompozytor/`, `src/ekran/scena.c`, `src/ekran/main.c`, `test_zawartosc`; zamyka #28):
  - **Mesa `amdgpu-virtio`** (łatka `04`): `amdvgpu_cs_submit_raw2` wysyłało `handles = NULL, num_handles = 0`, przez co
    jądro gościa (`virtio_gpu_init_submit`) nie tworzyło `out_fence` i nie wpinało płotu w `dma_resv` buforów okna
    — `PAGE_FLIP` i `VIRTGPU_WAIT` wyświetlały nieukończoną albo nadpisywaną klatkę. Łatka prowadzi tabelę `res_id →
    uchwyt GEM` dla buforów współdzielonych, eksportowanych i importowanych oraz przekazuje ich uchwyty w
    `vdrm_execbuf`.
  - **Kompozytor strefy** (`zawartosc.c`, `scena.c`, `bezposredni.c`, `main.c`, `test_zawartosc`): wywołania klatki
    (`wl_callback.done`) i zwolnienie wypchniętego bufora (`do_zwolnienia`) czekają na zakończenie `PAGE_FLIP`
    (`scena_po_flipie`), a historia `poprzedni[]` przesuwa się dopiero po pokazaniu `trzymany` (niepokazane zatwierdzenie
    zwalnia się od razu, nie wypychając buforów wciąż wyświetlanych na ekranie K1).
  - **Ekran K1** (`src/ekran/scena.c`, `src/ekran/main.c`): gdy okno strefy leży bezpośrednio na warstwie karty
    (`warstwa_pokazuje`), `K1_KOM_RAMKA` idzie do VMM-a dopiero po zdarzeniu `DRM_EVENT_FLIP_COMPLETE`
    (`ramki_po_flipie`).

## [0.20.14] — 2026-12-09

**Niezawodne upuszczanie plików na okno strefy i poprawki bezpieczeństwa bibliotek Debiana.** Przy przeciąganiu pliku
z pulpitu albo z Plików na okno przeglądarki lub aplikacji ze Sklepu VMM mógł wysłać gościowi nagłówek pliku zanim
odebrał od ekranu punkt upuszczenia — wtedy strefa odrzucała upuszczenie. Wyścig ujawnił przebieg robota aktualizacji
(#29). Wydanie zawiera też trzy poprawki bezpieczeństwa bibliotek Debiana 13 z tego przebiegu robota.

Opis w K1: Poprawka kolejności komunikatów przy upuszczaniu plików na okno przeglądarki oraz poprawki bezpieczeństwa bibliotek Debiana 13.

### Naprawione
- **Kolejność ramek `UPUSC` i `PLIK` przy upuszczaniu plików na okno strefy** (`src/strefa/pliki_do.c`,
  `src/strefa/main.c`, `test_pliki_do`; zamyka #29): w pętli głównej VMM-a kanał od nadzorcy (`pol_obsluz`) był
  obsługiwany przed kanałem od ekranu (`okno_odbierz`), więc gdy `UPUSC_STREFA` od ekranu i `STREFA_DO_PLIK` od
  nadzorcy przyszły razem (albo w odwrotnej kolejności), `pliki_do_dalej` wysyłało `K1_PS_PLIK` w trybie `UPUSC`
  przed ramką `K1_PS_UPUSC`. VMM wstrzymuje teraz wysłanie `K1_PS_PLIK` w trybie upuszczenia do czasu wysłania
  odpowiadającej mu ramki `K1_PS_UPUSC` (licznik `up.oczekuje`), a w pętli głównej odbiera wiadomości ekranu przed
  obsługą kanału nadzorcy i wcześniej opróżnia budzik (`eventfd`).

### Zmienione
- **Obraz bazowy stref** (`strefy/baza.txt`, `strefy/przegladarka.txt`): poprawki bezpieczeństwa Debiana 13 z PR-a
  robota #27 (`libc6` i `libc-bin` 2.41-12+deb13u6, `libdbus-1-3` 1.16.6-0+deb13u1).

## [0.20.13] — 2026-12-09

**Szybsza grafika w strefie na procesorach AMD.** Jądro strefy ma teraz włączoną obsługę typów pamięci procesora (PAT
i MTRR), tak jak jądro K1. Dotąd bez PAT bufory karty graficznej mapowane w strefie jako łączone przy zapisie (WC)
spadały w tablicach stron gościa do pamięci całkowicie niebuforowanej (UC). Na procesorach Intela KVM domyślnie to
ignorował, ale na procesorach AMD (SVM/NPT — Zephyrus G14) każdy zapis sterownika grafiki w przeglądarce do pamięci
karty szedł bez buforowania, kilkunastokrotnie spowalniając akcelerację GPU.

Opis w K1: Poprawka jądra strefy przyspieszająca grafikę w przeglądarce na laptopach z procesorem AMD (prawidłowe buforowanie zapisu pamięci karty).

### Naprawione
- **Jądro strefy — `MTRR` i `X86_PAT`** (`jadro/strefa.config`, zdjęte z `jadro/strefa-odrzucone.txt`; `MTRR_SANITIZER`
  zostaje odrzucony): bez `X86_PAT` jądro gościa nie programuje rejestru `MSR_IA32_CR_PAT` (zostaje wartość startowa KVM
  bez wpisu `WC`), więc `virtio_gpu_vram_mmap` (`VIRTIO_GPU_MAP_CACHE_WC` → `pgprot_writecombine`) przekierowuje bufory
  karty na `UC-`. Pod AMD SVM sprzętowe NPT zawsze łączy PAT gościa z pamięcią hosta (`UC-` + `WC`/`WB` → efektywne
  `UC`), co spowalnia każdy zapis Mesy `radeonsi` i wyłącza ładowanie strumieniowe (`MOVNTDQA`) w kompozytorze strefy.
  Porównanie jądra (`scripts/porownaj-jadro.sh`) — bez nowych pytań.

Zysku nie widać w emulacji (QEMU) — mierzy się na sprzęcie z procesorem AMD (Zephyrus G14): Zasoby, płynność w
przeglądarce i raport z Ustawień → Informacje.

## [0.20.12] — 2026-12-08

<!-- k1: poprawki -->
**Poprawki** (robot, ADR 0047): nowe wersje tego, co K1 bierze z zewnątrz — bez zmian w kodzie K1.

### Zmienione
- **Jądro Linux 7.3.8** — poprawki bezpieczeństwa i błędów (było 7.3.7).

## [0.20.11] — 2026-12-08

**Szybka grafika z mniejszym narzutem.** Przeglądarka z szybką grafiką traci mniej czasu na pracę między kartą graficzną
a strefą. Zwolnienie każdego bufora karty nie zmusza już maszyny strefy do odbudowy całej mapy pamięci — dotąd działo
się to wiele razy na sekundę przy przewijaniu i grach. Obraz przeglądarki trafia na ekran strefy bez czekania w jedynym
wątku jej kompozytora, a strefa rysuje w tempie ekranu laptopa: na ekranie 120 albo 144 Hz (Zephyrus) przeglądarka nie
jest już ograniczona do 60 klatek na sekundę. Na Radeonie każda paczka pracy karty kosztuje dwa wywołania jądra mniej.
Propozycję uproszczeń sprawdzono w kodzie i w źródłach jądra — trzy punkty odrzucono, bo psułyby wyświetlanie,
wykrywanie zawieszeń karty albo ochronę pamięci (ADR 0088).

Opis w K1: Przeglądarka z szybką grafiką ma mniejszy narzut i rysuje w tempie ekranu laptopa (także 120/144 Hz).

### Zmienione
- **Stałe okno buforów karty w pamięci maszyny strefy** (`src/strefa/gpu_mapy.c`, ADR 0088 pkt 1): obszar widoczny dla
  gościa to jedna rezerwa niedostępnej pamięci (`PROT_NONE`, `MAP_NORESERVE`) i jedno miejsce pamięci KVM
  (`MOST_SLOT_OKNA`) na całe życie maszyny; bufor karty mapowany `MAP_FIXED` w swoim miejscu, odmapowanie oddaje miejsce
  rezerwie. Dotąd każdy bufor był osobnym miejscem pamięci KVM, a usunięcie miejsca czekało na wszystkie procesory
  gościa i przy domyślnym `KVM_X86_QUIRK_SLOT_ZAP_ALL` zrzucało tablice stron całego gościa. Nieudane `MAP_FIXED` może
  zostawić dziurę w rezerwie (`vms_abort_munmap_vmas`) — VMM próbuje najpierw `mmap` bez adresu i od razu odtwarza
  rezerwę. Okno ma teraz 5 GiB adresów gościa (`K1_POSR_PAMIEC_MAKS` + 1 GiB; było 1 GiB — mniej niż pamięć buforów
  pośrednika). Gość sięgający do miejsca bez bufora kończy strefę (`KVM_RUN` → `EFAULT`).
- **Trwały syncobj płotu wyjścia amdgpu** (`src/posrednik/amd_cs.c`, pkt 2): jeden na oś kontekstu gościa, niszczony
  z kontekstem (`amd_cs_gosc_koniec`); jądro podmienia jego płot przy każdej paczce, sync_file dalej z każdej paczki.
- **Wyświetlacz strefy bez czekania** (`src/strefa/gosc/kms.c`, `src/strefa/kompozytor/`, pkt 3): bufor przeglądarki
  idzie na wyświetlacz gościa przez `PAGE_FLIP` ze zdarzeniem (było blokujące `SETCRTC`: płoty i udawane wygaszanie
  pionowe w jedynym wątku kompozytora); następny czeka na zdarzenie, bez zdarzenia przez 200 ms albo przy odmowie — po
  staremu. `VIRTGPU_WAIT` już nie przy każdym `commit`, tylko gdy procesor czyta bufor (scena, kopia); scena czyta
  bufor karty ładowaniem strumieniowym (SSE4.1 `MOVNTDQA`, `odczyt_strumieniem` wspólne z ekranem K1).
- **Odświeżanie ekranu K1 do strefy** (pkt 4): `WITAJ` niesie w polu `e` odświeżanie trybu ekranu (0…`K1_HZ_MAKS`;
  `k1_kom_ekran.c`, `test_komunikat`), VMM buduje z niego EDID (30…240 Hz, nieznane — 60; `edid.c`, `test_edid`),
  kompozytor strefy rysuje w rytmie trybu i ogłasza go w `wl_output`.
- **Odrzucone z propozycji** (ADR 0088): `VM_ALWAYS_VALID` (takiego bufora nie da się wydać jako dma-buf),
  `QUERY_STATE2` tylko po błędzie (rozpoznaje kontekst winny zawieszenia karty), wyłączenie `INIT_ON_ALLOC/FREE`
  w jądrze strefy. Odłożone — `docs/DO_ZROBIENIA.txt`, „Później”.

Zysku nie widać w emulacji (QEMU) — mierzy się na sprzęcie: Zasoby i linie „pomiar strefy” / „pomiar VMM” w raporcie.

## [0.20.10] — 2026-12-07

**Mniejszy pobór prądu i lepszy podział pracy procesora.** Druga karta graficzna laptopa (na Zephyrusie Radeon RX 6700S)
wyłącza się teraz całkiem, gdy nic z niej nie korzysta — dotąd zostawała pod napięciem i grzała laptopa nawet przy
pustym pulpicie. Łącza między procesorem a dyskiem, kartą Wi-Fi i kartami graficznymi przechodzą w stany oszczędne,
a karta Wi-Fi drzemie między sygnałami routera — to dotyczy każdego laptopa, także z Intelem. System zna teraz budowę
procesora: najszybsze rdzenie Ryzena i rdzenie wydajnościowe nowszych Inteli dostają pracę pierwsze, a rdzenie dzielące
pamięć podręczną są używane razem. Zminimalizowana przeglądarka albo Discord nie rysują już klatek, których nikt nie widzi
(dźwięk, rozmowy i strony działają dalej), a bezczynne procesory przeglądarki krócej „czekają czynnie”, zanim zasną.

Opis w K1: Druga karta graficzna wyłącza się, gdy jest niepotrzebna, a zminimalizowane okna przeglądarki nie rysują w tle.

### Zmienione
- **Jądro — porty i łącza PCIe** (`jadro/k1.config`, zdjęte z `jadro/k1-odrzucone.txt` tam, gdzie tam były):
  `PCIEPORTBUS` — sterownik portów PCIe; bez niego port nad drugą kartą miał zablokowane usypianie (`pm_runtime_forbid`
  w `pci_pm_init`, sysfs w K1 tylko do odczytu), a amdgpu usypia kartę z `_PR3` trybem BOCO — prąd odcina ACPI dopiero
  przy uśpionym porcie, więc karta stała w D3hot pod napięciem. `PCIEASPM` z zasadami firmware (`PCIEASPM_DEFAULT`) —
  stany L0s/L1/L1.x łączy. `PCI_MMCONFIG` — rozszerzona przestrzeń konfiguracji (L1 Substates, LTR, Resizable BAR —
  zapisywane i odtwarzane przy utracie prądu urządzenia). `PCI_QUIRKS` — poprawki sprzętu PCI potrzebne przy usypianiu
  (`quirk_gpu_hda`, `quirk_ryzen_xhci_d3hot`, `quirk_d3hot_delay`). Bez usług portu AER, DPC i gorącego podłączania.
- **Jądro — Wi-Fi:** `CFG80211_DEFAULT_PS` — oszczędzanie energii karty po połączeniu (mac80211 wyłącza je sam przy ruchu).
- **Jądro — planista:** `SCHED_MC` (rdzenie ze wspólną pamięcią podręczną ostatniego poziomu; dotąd planista widział
  tylko pary SMT), `SCHED_MC_PRIO` (ranking rdzeni: amd-pstate „prefcore” — `sched_set_itmt_core_prio`, Intel Turbo
  Boost Max 3.0, rdzenie P przed E), `SCHED_CLUSTER` (grupy rdzeni E Intela ze wspólną L2). Porównanie jądra
  (`scripts/porownaj-jadro.sh`) — bez nowych pytań.
- **Wstrzymane klatki zminimalizowanego okna sesji:** nowy komunikat `WIDOCZNOSC` (ekran → VMM strefy, typ 272;
  `k1_kom_ekran.c`, `test_komunikat_strefy`), VMM mówi gościowi „widoczne 0/1” (vsock, port 1), `gosc` daje znać
  kompozytorowi strefy (SIGRTMIN / SIGRTMIN + 1). Póki okno jest ukryte, kompozytor nie rysuje sceny i nie oddaje
  `wl_callback.done` — przeglądarka i Discord nie rysują; po pokazaniu cały obraz od razu. Test: `test-strefa`
  (zminimalizowanie i przywrócenie — linie VMM i gościa).
- **Czekanie czynne procesorów strefy** (`haltpoll` gościa): najwyżej 50 µs zamiast domyślnych 200 µs, od 10 µs
  (`haltpoll.guest_halt_poll_ns`, `guest_halt_poll_grow_start` w linii poleceń gościa — `src/strefa/main.c`). Szybkie
  obudzenia między wątkami nadal omijają wyjście z gościa; dłuższa bezczynność od razu idzie do HLT.

Efekt w poborze mocy widać tylko na sprzęcie (QEMU go nie ma): Zasoby — pobór mocy, raport z Ustawień → Informacje.

## [0.20.9] — 2026-12-07

**Rozmowy w Discordzie i spokojniejsze karty w przeglądarce.** Discord nie pokazuje już czerwonego paska „instalacja
uszkodzona”, mikrofon da się odciszyć, a rozmowa głosowa łączy się z serwerem. Przyczyną była jedna brakująca biblioteka
dźwięku, bez której Discord nie ładował swojego modułu rozmów (z siecią, Wi-Fi ani maszyną wirtualną nie miało to związku).
Najechanie myszą na inną kartę przeglądarki nie otwiera już jej podglądu (okienka z miniaturą strony) ani nie rysuje jej
po cichu z góry. Dotąd samo przesunięcie kursora po pasku kart zmuszało grafikę do narysowania tamtej strony
i przeglądarka na chwilę się przycinała. Pod kursorem zostaje zwykła podpowiedź z tytułem karty.

Opis w K1: Discord łączy rozmowy i odcisza mikrofon, a najechanie na kartę przeglądarki nie otwiera jej podglądu.

### Naprawione
- **Discord: rozmowy, mikrofon, pasek „instalacja uszkodzona”.** Moduł głosu Discorda `discord_voice.node` (Discord 1.0.172)
  jest powiązany z `libpulse.so.0` (`readelf -d`), a warstwa Discorda (`strefy/discord.txt`) jej nie miała — moduł się nie
  ładował (sprawdzone ładowarką glibc Debiana 13 w chroot z pakietów obrazu bazowego i warstwy: „libpulse.so.0: cannot
  open shared object file”). Warstwa ma teraz `libpulse0` i jego zależności (libsndfile i kodeki, libasyncns — razem
  ok. 6 MiB; `scripts/odswiez-strefe.py`, korzenie Discorda); po zmianie moduły `discord_voice`, `discord_utils`
  i `discord_krisp` rozwiązują wszystkie biblioteki. Demona PulseAudio w strefie nie ma: biblioteka nie znajduje
  serwera i moduł gra i nagrywa przez ALSA, jak dźwięki powiadomień. Nowa warstwa trafia do laptopów jak każde
  wydanie obrazu Discorda (Sklep pobiera ją w tle). Punkt #3 raportu Gemini (plan 0.20.5: „NIEPOTWIERDZONE”) był więc
  trafny co do biblioteki.

### Zmienione
- **Przeglądarka** (`strefy/przegladarka/k1.js`): `browser.tabs.hoverPreview.enabled` i
  `browser.tabs.hoverPreview.showThumbnails` wyłączone (podgląd karty z miniaturą — Firefox rysuje do niej całą kartę),
  `browser.tabs.remote.warmup.enabled` wyłączone (Firefox rysował kartę pod kursorem z wyprzedzeniem, na wypadek
  kliknięcia). Nazwy i wartości domyślne sprawdzone w `omni.ja` Firefoksa ESR 153.8 z obrazu strefy. Ustawienia nie są
  zablokowane — podgląd da się włączyć w ustawieniach przeglądarki.

## [0.20.7] — 2026-12-07

**Okienko sieci z nazwą Wi-Fi i ostre logo przy starcie.** Okienko „Sieć” na górnym pasku pokazuje teraz, z którą
siecią Wi-Fi K1 jest połączony (albo z którą właśnie się łączy) — w wierszu „Sieć”, zamiast samego „Połączenie: Wi-Fi”.
Logo przy starcie jest rysowane w rozdzielczości ekranu: na ekranach większych niż 1366×768 (np. 1920×1200 albo
2560×1600 Zephyrusa) i w każdych proporcjach (16:9, 16:10, 3:2, 21:9) znak K1 jest ostry i okrągły, a nie rozmyty
i rozciągnięty.

Opis w K1: Okienko sieci pokazuje nazwę połączonej sieci Wi-Fi, a logo przy starcie jest ostre na każdym ekranie.

### Zmienione
- **Okienko „Sieć”** (górny pasek): przy połączeniu Wi-Fi i w trakcie łączenia wiersz „Sieć” z nazwą sieci (za długa
  kończy się „…”); kabel i brak połączenia — jak dotąd. Nazwę podaje gui nadzorca nowym komunikatem `SIEC_NAZWA` (dwie
  części, jak w Ustawieniach); to tekst z powietrza — oczyszczony przez usługę `siec`, sprawdzony w całości przez gui
  (`k1_wifi_nazwa_dobra`), nigdy w logu (log podaje tylko jej długość).
- **Logo przy starcie**: zamiast jednego obrazu 1320×780 rozciąganego przez GRUB — osobny obraz dla każdego z 19 trybów
  ekranu z tabeli (od 1024×768 do 3840×2400, też 3:2 i 21:9), rysowany przy budowie w dokładnie tym rozmiarze (znak
  wektorowo, napis z FreeType w swojej wielkości). GRUB wybiera tryb z tej tabeli: na komputerze od największego
  (firmware daje tryb panelu i mniejsze — dotąd GRUB brał 1280×800 albo 1024×768, a panel rozciągał obraz), w maszynie
  wirtualnej (SMBIOS) jak dotąd od 1280×800. Tryb spoza tabeli — dawny obraz rozciągnięty. Na ekranach bez sterownika
  K1 (obraz z firmware, simpledrm) także cały K1 działa teraz w trybie panelu, a nie w mniejszym rozciągniętym.

## [0.20.5] — 2026-12-07

**Rozmowy w Discordzie po sprawdzeniu raportu i drugi zegar.** Rozmowa głosowa w Discordzie nie urywa się już, gdy most
sieci strefy na chwilę zamknie i otworzy drogę rozmów — serwer rozmowy widzi dalej ten sam adres i port K1. Raport
o zrywanych rozmowach (analiza Gemini) został sprawdzony punkt po punkcie w kodzie: co się potwierdziło, jest poprawione,
reszta jest opisana w planie wersji, a raport z Ustawień → Informacje pokazuje teraz to, czego brakowało do
rozstrzygnięcia. Zegar ma pod tarczą **drugi zegar**: godzinę w wybranym mieście świata (Nowy Jork, Tokio, Londyn
i inne), z różnicą względem Polski — miasto zmienia się strzałkami, a Zegar je pamięta.

Opis w K1: Zegar pokazuje też godzinę w wybranym mieście, a rozmowy w Discordzie nie urywają się po chwili przerwy w sieci strefy.

### Dodane
- **Drugi zegar** w Zegarze: karta pod tarczą z godziną w wybranym mieście, jego odstępem od UTC, różnicą względem Polski
  („6 godz. wcześniej”) i „dziś / jutro / wczoraj”. Miasto zmienia się strzałkami na karcie, klawiszami ← → i kółkiem nad
  kartą; skarbiec pamięta wybór (Zegar dostaje kanał do skarbca — tylko na to). 18 miast od Honolulu do Auckland;
  K1 nie ma bazy stref czasowych, więc miasto to wiersz tabeli `K1_MIASTA` (`k1_czas.h`) z odstępem i regułą czasu
  letniego (UE, USA, Australia, Nowa Zelandia). Godzina K1 (pasek, daty plików) zostaje polska — drugi zegar jest
  tylko informacją.

### Naprawione
- Rozmowy (Raptor Bridge, UDP): gdy przekaźnik strefy zamknął port rozmów i połączył się znowu, VMM zamykał gniazda
  wszystkich przepływów — ten sam przepływ wychodził potem z nowego portu K1, a serwer rozmowy, który zna klienta po
  adresie i porcie, przestawał wysyłać dźwięk. Teraz przepływy zostają z gniazdami; wszystkie kończy tylko ramka wbrew
  zasadom albo reset urządzenia (nowy gość). Test: `test-most` sprawdza, że serwer echa widzi ten sam port przed
  i po powrocie portu.
- Przepływ UDP, którego prośba do nadzorcy się nie wysłała, czekał na gniazdo bez końca (zajmował miejsce, a gość nie
  dostawał odpowiedzi) — teraz od razu odmowa i wolne miejsce.

### Zmienione
- Raport (Ustawienia → Informacje) pokazuje więcej o rozmowach: VMM — liczbę za dużych datagramów („za duże”) w wierszu
  „rozmowy co minutę”; nadzorca — pierwszą odmowę gniazda UDP osobno („pierwsza odmowa UDP (powód N)”) i liczbę odmów UDP
  w podsumowaniu strefy.

### Porządki
- Raport Gemini „Dlaczego Discord gubi połączenie przy próbie rozmowy głosowej” sprawdzony w kodzie
  (`docs/PLAN-0.20.5.txt`, „Raport a kod”): potwierdzone i poprawione — utrata przepływów przy powrocie portu
  i zawieszony przepływ; trafny mechanizm, ale bez skutku dla Discorda — osobne gniazdo na cel (Discord wysyła IP
  Discovery i dźwięk na ten sam adres i port); zamierzone — brak DNS w strefie i ICMP dla TCP z pominięciem przekaźnika
  (ADR 0071); niepotwierdzone — brak PulseAudio (WebRTC przechodzi na ALSA), do sprawdzenia raportem z rozmowy;
  nieprawdziwe — „brak SNTP” (K1 ma zegar z internetu od 0.9.0).
- Zamknięty plan 0.20.0 usunięty z repozytorium (zostaje w historii git).

## [0.20.0] — 2026-12-06

**Stabilniejsza szybka grafika i pasek okna w kolorze aplikacji.** Przeglądarka z szybką grafiką lepiej znosi ciężkie
strony i gry: zmiana rozmiaru okna w czasie gry nie przełącza już rysowania na procesor, chwilowe zatory w moście grafiki
nie kończą szybkiej grafiki strefy, a komputer z dużą pamięcią daje kartom więcej miejsca na bufory. Pasek tytułu okien
przeglądarki, Discorda i innych aplikacji ze Sklepu ma teraz kolor górnej krawędzi tego, co pokazuje aplikacja — okno
wygląda jak jedna całość, a kolor zmienia się płynnie razem z treścią. K1 pobiera aktualizacje i aplikacje już tylko
z repozytorium Kons-K1-Sovereign.

Opis w K1: Pasek okien aplikacji przyjmuje ich kolor, a szybka grafika lepiej znosi ciężkie strony i gry.

### Dodane
- **Pasek okna w kolorze aplikacji** (ADR 0086): ekran próbkuje górną krawędź obrazu strefy (64 próbki, najwyżej co 250 ms
  i tylko po nowej klatce), wybiera kolor większości i przechodzi do niego płynnie w 200 ms. Napis, ikona i przyciski biorą
  kolory jasnego albo ciemnego motywu według jasności paska; okno bez fokusu ma pasek przygaszony. Kropka sesji zostaje
  (z pierścieniem, żeby było ją widać). Ramkę dalej rysuje tylko K1, poza obrazem strefy (R80).
- **Limit pamięci kart strefy zależny od komputera:** ćwierć pamięci komputera, od 768 MiB do 4 GiB (wcześniej zawsze
  768 MiB); nadzorca podaje go pośrednikowi grafiki i powiększa o niego pamięć VMM-a.

### Naprawione
- Szybka grafika po zmianie rozmiaru okna: VMM pomija klatkę starego rozmiaru zamiast zgłaszać błąd (kompozytor strefy
  przełączał wtedy bufor na rysowanie procesorem do końca jego życia); kompozytor próbuje wyświetlać bufory karty znów po
  chwili; klienci strefy dostają nowy rozmiar wyświetlacza (`wl_output`), więc menu i okna Firefoksa mieszczą się
  w nowym oknie; `set_window_geometry` z zerem w trakcie zmiany rozmiaru nie kończy już Firefoksa; wyświetlacz gościa nie
  gubi buforów przy nieudanej zmianie.
- Warstwa karty ekranu: jedna odmowa zatwierdzenia nie wyłącza jej na zawsze (tylko dla tego bufora; całkiem po 8 odmowach
  z rzędu), przesunięte okno sprawdza położenie nakładki od nowa.
- Pośrednik grafiki czekający na płoty wypycha też odpowiedzi do VMM-a (wcześniej most mógł stanąć na 10 s i wyłączyć
  szybką grafikę strefy); płot amdgpu czeka najwyżej 2 s zamiast bez końca.
- VMM odrzuca od razu identyfikator bufora ≥ 2³¹ (pośrednik milczał, a VMM czekał 10 s); pośrednik amdgpu przyjmuje
  najwyżej jeden płot na zgłoszenie.
- Kompozytor strefy: 64 deskryptory w kolejce i 1 MiB bufora wyjścia (gra z wieloma buforami kończyła klienta).
- Limity deskryptorów: pośrednik grafiki 4096 (było 1024), VMM strefy o 512 więcej; zapas pamięci pośrednika 128 MiB.

### Zmienione
- Kompozytor strefy mapuje bufor karty dopiero, gdy pierwszy raz musi go czytać — bufory wyświetlane wprost nie zajmują
  okna mapowań VMM-a; VMM szuka miejsca na mapowanie tylko wśród zmapowanych buforów.
- **Jedno źródło wydań** (ADR 0087): `K1_WYDANIA` ma tylko repozytorium Kons-K1-Sovereign — K1 nie pyta już starego
  repozytorium (Kons-OS) o nic. Testy aktualizacji przez sieć i Sklepu sprawdzają, że żadna prośba nie wychodzi poza
  to jedno źródło.

### Porządki
- Rozwiązania tymczasowe: przegląd 0.20.0 — w kodzie żadnego; wpis o starym źródle wydań (termin: porządki 0.20)
  zamknięty usunięciem źródła.
- Raport o akceleracji GPU sprawdzony znalezisko po znalezisku: dwa okazały się nieprawdziwe (R2.3, R2.4), jedno było już
  poprawione; przebudowy (stałe okno KVM, pierścień zamiast komunikatów, tempo klatek od ekranu, rozbicie mostu) — do
  „Później” w `docs/DO_ZROBIENIA.txt`, po pomiarach na sprzęcie.
- Słownik: „kolor aplikacji”, „limit pamięci kart strefy”; „źródło wydań” — jedno.
- Wzorce ramki strefy (jasny i ciemny) odświeżone pod pasek w kolorze aplikacji.

## [0.19.1] — 2026-12-06

**Pierwsze wydanie w repozytorium Kons-K1-Sovereign — koniec przeprowadzki** (ADR 0085). K1 0.19.0 pobiera tę wersję
sam: nowe repozytorium jest dla niego pierwszym źródłem wydań. Wydania podpisuje ten sam klucz, więc klucz K1 i klucz
Secure Boot (MOK) działają bez zmian, a dane w skarbcu zostają. Od tej wersji aktualizacje jądra i przeglądarki (robot),
codzienne „Ogłoszenie dnia” i katalog Sklepu pochodzą tylko stąd. W samym systemie zmienia się jeden komunikat:
K1 uruchomiony z pendrive'a odsyła po nowszą wersję do wydań na GitHubie.

Opis w K1: K1 aktualizuje się teraz z nowego repozytorium projektu, Kons-K1-Sovereign.

### Zmienione
- **Repozytorium:** kod, skrypty, testy i workflow przeniesione z Conrad3k/Kons-OS. Robot aktualizacji, „Ogłoszenie dnia”
  i „Sprzątanie artefaktów” znów działają według harmonogramu, Dependabot proponuje aktualizacje akcji raz w miesiącu.
- **Opis wydania** na GitHubie składa workflow budowy z wpisu wersji w `CHANGELOG.md` i tabeli plików wydania (do czego
  służy obraz USB, ISO, paczka aktualizacji, sumy kontrolne) wraz ze stanem podpisu.
- **Dokumentacja:** przeniesiona dokumentacja projektu (specyfikacja, decyzje architektoniczne, opisy komponentów, plan,
  słownik, testy, wygląd, ryzyka, zależności) bez historii kroków; instrukcja uruchomienia, instalacji, Secure Boot,
  budowy i testów — nowy `docs/INSTRUKCJA.md` (README i SECURITY pisze opiekun projektu). Odwołania do zamkniętych planów
  i zgłoszeń poprzedniego repozytorium mają postać „plan X (Kons-OS)” i `Kons-OS#N`. `AGENTS.md` i skill `kons-dev`:
  adresy nowego repozytorium i konwencje publicznego repozytorium (commity, PR-y, opisy wydań).
- Szablony zgłoszeń: odnośnik do prywatnego zgłaszania luk (SECURITY), wybór „Dysk komputera (po instalacji)”.
- Komunikaty K1: „Jest nowsza wersja K1 X. Nagraj nowy pendrive z wydania na GitHubie.” (Ustawienia → Aktualizacje, K1
  z pendrive'a); okno Secure Boot w wersji deweloperskiej odsyła do `docs/INSTRUKCJA.md`.

### Usunięte
- Zamknięte plany wersji, dawny CHANGELOG i motyw Claude Code w stylu K1 — zostają w repozytorium Kons-OS.

## [0.19.0] — 2026-12-06

**Pomost przeprowadzki do nowego repozytorium** (ADR 0085) i **Discord, który znikał
po restarcie**. K1 pobiera teraz aktualizacje i aplikacje ze Sklepu z dwóch miejsc: najpierw z nowego repozytorium
projektu (Kons-K1-Sovereign), a ze starego tylko wtedy, gdy nowe nie ma danego pliku. Następna wersja, 0.19.1, wyjdzie
już tylko w nowym repozytorium i K1 weźmie ją sam. Zaufanie się nie zmienia: K1 instaluje tylko pliki podpisane kluczem
wydań. To ostatnie wydanie w repozytorium Kons-OS — robot, „Ogłoszenie dnia” i sprzątanie działają tam już tylko ręcznie.
Na Zephyrusie Discord po każdym restarcie znikał: przy starcie z hasłem K1 czytał listę zainstalowanych aplikacji, zanim
skarbiec się otworzył, brał odmowę za „nie zainstalowana” i po zalogowaniu usuwał obraz aplikacji jako „pozostałość” —
już nie.

Opis w K1: Discord zostaje po restarcie; aktualizacje także z nowego repozytorium K1.

### Naprawione
- **Discord (i każda aplikacja ze Sklepu) znikał po restarcie przy haśle K1**: spis zainstalowanych aplikacji
  (`src/nadzorca/sklep_spis.c`) startował zaraz po starcie, gdy skarbiec jeszcze czekał na hasło. Skarbiec odpowiadał
  wtedy błędem (`K1_MAG_HASLO`), a krok odczytu (`sklep.c`, `K_CZYTAJ`) brał każdy błąd za „nie ma takiego obiektu”:
  aplikacja wychodziła na niezainstalowaną, a praca sprzątania po przerwanych pracach — która ruszała już po
  zalogowaniu — usuwała linię i kawałki jej obrazu. Teraz spis czyta tylko otwarty skarbiec (czysta reguła
  `k1_sklep_spis_mozna`: na dysku albo w pamięci), nowy skarbiec (późna K1-DANE, „Zablokuj”) — spis od nowa, a odczyt
  zakończony błędem innym niż `K1_SKARB_BRAK` przerywa pracę (spis próbuje znowu po 5 s) i nigdy nie znaczy „nie ma”.
  Test na hoście: `test_sklep` (NEGATYWNE: zablokowany skarbiec, skarbiec bez stanu). Obraz Discorda usunięty przez
  wcześniejsze wersje trzeba zainstalować raz jeszcze (Sklep).

### Dodane
- **Dwa źródła wydań** (ADR 0085): jedna tabela `K1_WYDANIA` (`src/wspolne/k1_wydania.h`) — jedyne miejsce adresu
  repozytorium w kodzie K1. Strefa pobierania (`src/strefa/gosc/pobieranie.c`) pyta o każdy plik (ogłoszenie, paczkę,
  katalog Sklepu, obraz aplikacji) najpierw nowe repozytorium, a stare tylko, gdy curl zgłosi błąd HTTP (kod 22 — nic
  nie zostało zapisane do K1); każdy inny błąd kończy pobieranie jak dotąd. W logu tylko kod curl i numer źródła.
- Testy z dwoma udawanymi repozytoriami (`K1_WYDANIA_TESTU`): `scripts/test-aktualizacja-siec.sh` — nowe bez wydań,
  każdy plik najpierw z nowego (404), potem ze starego; `scripts/test-sklep.sh` — katalog tylko z nowego (o stare K1 nie
  pyta), obraz po 404 nowego ze starego.

### Zmienione
- Stare repozytorium bez automatów: harmonogramy workflow „Robot — poprawki jądra i przeglądarki”, „Ogłoszenie dnia”
  i „Sprzątanie artefaktów” zdjęte (zostaje uruchomienie ręczne), Dependabot nie otwiera PR-ów. W 0.19.1 działają w nowym
  repozytorium. K1 starszy niż 0.19.0 zna tylko stare repozytorium: dostaje 0.19.0, póki jego ogłoszenie jest w terminie
  (7 dni od wydania), później — aktualizacja z pendrive'a.
- Adres w sekcji `.sbat` k1.efi: nowe repozytorium.
