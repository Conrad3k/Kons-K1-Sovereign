# Mapa kodu — każdy moduł w jednym wierszu

Skrót (jeden wiersz na katalog) jest w `AGENTS.md` §3; tu — każdy plik `.c` z tym, co robi. Szczegóły części — cel, granica
zaufania, uprawnienia, kanały, testy — są w jej opisie w `docs/komponenty/`. Mapa opisuje stan obecny; że żaden moduł jej nie
umknął, sprawdza `scripts/sprawdz-czytelnosc.py`.

**Jak szukać:** aplikacja albo usługa ma katalog o swojej nazwie. „Czyste” znaczy: bez wywołań systemowych i bez stanu — taki
moduł ma test na hoście (`testy/host/test_<nazwa>.c`).

- Start systemu: `src/initramfs/`, `src/init/`, `src/ladowacz/`, `src/nadzorca/`
- Ekran i pulpit: `src/ekran/`, `src/grafika/`, `src/gui/`, `src/logowanie/`, `src/wejscie/`
- Dane: `src/skarbiec/`, `src/czytnik/`, `src/pisarz/`, `src/zwiadowca/`, `src/dekoder/`, `src/dekoder_muzyki/`, `src/instalator/`
- Strefy: `src/strefa/` z programami w strefie, `src/filmy/`, `src/posrednik/`
- Sieć, dźwięk, Bluetooth: `src/siec/`, `src/dzwiek/`, `src/bluetooth/`
- Aplikacje: `src/aplikacje/`, `src/przybornik/`
- Wspólne: `src/wspolne/`, `src/zewnetrzne/`

# Start systemu

## `src/initramfs/` → `/init`
| Moduł | Co robi |
|---|---|
| `main.c` | znajduje dysk z rdzeniem, sprawdza go (SquashFS + dm-verity), montuje i przełącza korzeń |

## `src/init/` → `/rdzen/init`
| Moduł | Co robi |
|---|---|
| `main.c` | PID 1: montowania, sysctl, start nadzorcy, własna klatka (ADR 0112; lista wywołań: `wywolania.h`), sieroty, sygnały, wyłączanie |

## `src/ladowacz/` → `system/ladowacz`
Izolowany ładowacz podpisanych modułów jądra (ADR 0134). Opis: `docs/komponenty/ladowacz.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | montuje `sterowniki.img` w `/rdzen/jadro/sterowniki`, zamyka klatkę (UID 116, tylko `CAP_SYS_MODULE`, Landlock RO, seccomp `wywolania.h`), czyta `indeks.bin` i ładuje moduły przez `finit_module` |

## `src/nadzorca/` → `system/nadzorca`
Usługi w klatkach, kanały, urządzenia. Opis: `docs/komponenty/nadzorca.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | pętla: kanały, sygnały, zegary |
| `uslugi.c` | usługi i aplikacje z tabel (`k1_uslugi.h`): start, kanały, restarty, koniec |
| `profile.c` | klatki (`KLATKA_<NAZWA>`): dozwolone wywołania i limity; numery `ioctl` karty w `ioctle_karty.h` |
| `klatka_nadzorcy.c` | klatka samego nadzorcy (ADR 0112): uprawnienia, Landlock, seccomp; lista wywołań w `wywolania.h` |
| `ladowacz.c` | cykl życia `ladowacz`, skanowanie `modalias` przy starcie (cold-plug), gorące podłączanie (wstrzymane podczas blokady ekranu; ADR 0134) |
| `prosby_pulpitu.c` | prośby pulpitu i ekranu hasła: aplikacja, wyłączenie, „Zablokuj” |
| `dziecko.c` | praca, która może stać w jądrze, w procesie potomnym |
| `logi.c` | wiersze z usług: sprawdzone, oznaczone, z limitem |
| `skarb.c` | skarbiec: jego kanały i stan przy starcie |
| `test.c` | kanał programu testowego (tylko obraz testowy) |
| **Urządzenia** | |
| `uevent.c`, `urzadzenia.c` | zdarzenia jądra; karta graficzna, partycja K1-DANE |
| `wejscia.c` | klawiatury i myszy; zgoda na nową z USB (ADR 0060) |
| `sen.c`, `sen_zasady.c`, `sen_zrodla.c`, `przyciski.c` | uśpienie (ADR 0109): przebieg, reguły budzika i pobudki (czyste), kto obudził komputer, przycisk zasilania i pokrywa |
| `haslo_ekran.c`, `klucz_sen.c` | ekran hasła: jego kanały i blokada sesji po śnie; klucz do danych na czas snu: zapisy przed nim, prośba do skarbca, strefy (ADR 0121) |
| `dyski.c`, `inst_dyski.c`, `inst_mapa.c` | dyski dla Instalatora; z którego pendrive'a kopiować, kontroler RAID, zmiana listy (ADR 0102); mapa dysków |
| `karta.c`, `karta_stan.c`, `karta_pomiar.c` | węzeł karty dla dekodera filmów i pośrednika; która karta śpi; obciążenie w Zasobach |
| `jasnosc.c` | podświetlenie ekranu (ADR 0092) |
| `bateria.c`, `energia.c`, `energia_plan.c`, `energia_usb.c`, `energia_ust.c` | bateria; plany zasilania (ADR 0096), jeden plan na tym komputerze (ADR 0129), sen urządzeń USB, zapis planu |
| `bluetooth.c` | gniazda Bluetooth, węzły klawiatur i kanały klientów usługi `bluetooth` (ADR 0127) |
| `dzwiek.c`, `dzwiek_karta.c`, `dzwiek_odmowa.c` | kanały klientów usługi dźwięku; karta dla niej: kiedy gotowa, jej węzły, sen kodeka (ADR 0098); karty USB, które nie przyjmują dźwięku K1 |
| `karta_ratunek.c` | karta sieciowa albo dźwiękowa, która nie odpowiada: sterownik od nowa, zejście z magistrali |
| `zasoby.c`, `zasoby_siec.c` | liczby dla Zasobów: procesor, pamięć, bateria; sieć |
| **Sieć** | |
| `siec.c`, `siec_jadro.c`, `siec_stan.c` | karty i adresy (ADR 0039); ustawienia przez rtnetlink; stan dla pulpitu |
| `zgoda_usb.c` | zgoda na nową kartę sieciową albo dźwiękową z USB (ADR 0120, 0138) |
| `siec_usb.c` | karty USB bez sterownika na liście; „płyta ze sterownikami” wysunięta (ADR 0130) |
| `sprzet_brak.c` | urządzenia bez sterownika dla Ustawienia → Informacje (ADR 0138) |
| `siec_zegar.c` | gniazda do serwerów czasu, ustawienie zegara, porównanie z czasem serwera HTTPS |
| `wifi.c`, `wifi_karty.c`, `wifi_radio.c`, `wifi_nl.c`, `wifi_polacz.c` | karta i sieci wokół (ADR 0041); która karta Wi-Fi i zgoda na nią (ADR 0130); radio; nl80211; łączenie |
| **Start, aktualizacje, ratunek** | |
| `zwiad.c` | pytania do zwiadowcy: co jest na nośniku (ADR 0122) |
| `plyta.c` | płyta z K1: który nośnik nią jest, partycja K1-EFI z płyty jako urządzenie tylko do odczytu (ADR 0136) |
| `rozruch.c`, `efi.c`, `efi_wpis.c` | miejsca A/B po starcie (ADR 0022); zmienne UEFI; wpis startowy „Kons K1” |
| `aktualizacja.c`, `aktualizacja_ust.c` | aktualizacje przez sieć (ADR 0046); „Sprawdzaj sam” i gałąź |
| `instalacja.c`, `inst_okno.c`, `inst_prawa.c`, `inst_zadania.c`, `od_nowa.c` | Instalator: lista dysków i postęp; okno zapisu na dysku z innym systemem; co wolno któremu oknu; prace bez okna; instalacja od nowa |
| `powieksz.c` | K1-DANE do końca pendrive'a |
| `tpm.c` | TPM: cofnięcie K1 i danych (ADR 0057) |
| `ratunek.c` | tryb ratunkowy (ADR 0058) |
| `jezyk.c`, `powitanie.c`, `komputer.c` | kopia języka i motywu w grubenv (ADR 0100); czy pokazać ekran powitalny i Instalator w jego miejscu (ADR 0101); co K1 widzi w komputerze (ADR 0111) |
| `raport.c`, `raport_energia.c`, `raport_sprzet.c`, `linia_jadra.c` | raport na pendrive: całość, dział „Energia”, sprzęt, wiersz jądra bez adresów |
| **Pomocnicy aplikacji** | |
| `dekoder.c`, `muzyka.c`, `pendrive.c` | dekoder obrazów, dekoder muzyki i czytnik na prośbę aplikacji |
| `filmy.c`, `posrednik.c` | dekoder filmów i pośrednik grafiki: pytanie przy starcie, proces na strefę |
| `laczniki.c` | łączniki sieci stref: proces na prośbę VMM-a (ADR 0124) |
| **Strefy** | |
| `strefy.c`, `strefy_zamyk.c`, `strefy_powod.c` | uruchamianie, zamykanie w tle, powód końca |
| `strefy_ust.c`, `sesje.c` | ustawienia sesji; ich zapis w skarbcu (czyste) |
| `strefy_siec.c` | połączenia stref na zewnątrz, także UDP (ADR 0043) |
| `strefy_balon.c`, `pamiec_stref.c` | rozdzielacz: pamięć stref i całego komputera (`komponenty/pamiec.md`; ADR 0044, 0137, 0139) |
| `strefy_pliki.c`, `strefy_do.c`, `strefy_okno.c` | plik ze strefy do Plików; plik z Plików do strefy (ADR 0052); okno plików K1 dla programu strefy (ADR 0105) |
| `strefy_powiad.c` | powiadomienia programów stref: zgoda, sprawdzenie tekstu, limit (ADR 0128) |
| `obraz_strefy.c` | obrazy stref z miejsca A/B |
| **Sklep** | |
| `sklep_katalog.c` | katalog: kiedy, skąd, stan aplikacji |
| `sklep.c`, `sklep_spis.c`, `sklep_obrazy.c` | prace na obrazach w skarbcu; spis po starcie; który obraz uruchomić |
| `sklep_okno.c` | kanał okna Sklepu, pulpitu i Ustawień |

# Ekran i pulpit

## `src/ekran/` → `system/ekran`
Jedyny właściciel obrazu (DRM master). Opis: `docs/komponenty/ekran.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | pętla, start karty, klienci |
| `drm.c`, `tryby.c` | tryb ekranu i bufory przez ioctl jądra; wybór rozdzielczości i odświeżania |
| `okna.c`, `powierzchnie.c` | klienci i okna, sprawdzone komunikaty; powierzchnie (memfd) klientów |
| `scena.c`, `pomiar.c` | składanie obrazu z uszkodzonych obszarów; ile to trwa |
| `cien.c` | miękki cień pod oknem: krycie z tablicy odległości (czyste) |
| `skala.c` | skala interfejsu na tym ekranie (ADR 0089) |
| `wskaznik.c` | mysz: kursor (szybkości myszy i gładzika: `predkosc.h`), trafienie w okno, chwyt, przeciąganie okien |
| `gladzik.c`, `rozped.c` | gładzik według Ustawień: szybkość, szczypanie do okna, trzy palce do pulpitu (ADR 0115); rozpęd przewijania (czyste) |
| `przeciaganie.c`, `schowek.c` | przeciąganie plików między oknami; schowek w pamięci |
| `zabezpieczenia.c`, `wylaczanie.c` | Ctrl+Alt+Del; ekran „Wyłączanie” |
| `glosnosc.c`, `jasnosc.c` | pigułka głośności i jasności; podświetlenie |
| `zapis.c`, `zdjecie.c` | ustawienia w skarbcu; tapeta ze zdjęcia |
| `zalegle.c` | komunikaty, których klient jeszcze nie odebrał |
| `opis.c` | opis ekranu dla testów (ADR 0045) |
| **Okna stref** | |
| `strefy.c`, `strefy_kolor.c`, `strefy_dzwiek.c` | zaufana ramka; kolor paska z aplikacji; głośnik na pasku |
| `strefy_pliki.c` | przycisk „Pliki” na środku paska; ostatni gest użytkownika w oknie strefy (ADR 0104) |
| `rozmiar.c`, `pelny.c` | zmiana rozmiaru i pełny ekran |
| `strefa_bufor.c`, `odczyt.c` | obraz okna z bufora karty; szybki odczyt go procesorem |
| `warstwa.c`, `pas_warstwy.c` | obraz okna na płaszczyźnie karty bez kopii (ADR 0051); która część się nadaje (czyste) |
| `kurtyna.c`, `sen_ekran.c`, `sen_obraz.c` | tapeta nad pulpitem, póki nie ma hasła, i jej ruch (ADR 0110); obraz gaśnie przed snem i wraca po nim (ADR 0109); reguły „czy obraz już wrócił” (czyste) |
| `animacje.c` | okna przychodzą i odchodzą: wejście, ślad (ADR 0113); wspólny ruch w czasie: `ruch.h` |
| `klatki_stref.c` | wstrzymanie klatek okna, którego nie widać, i limit z planu zasilania |

## `src/grafika/` (linkowane)
| Moduł | Co robi |
|---|---|
| `k1_grafika.c` | piksele, prostokąty, kolory motywu, tapety, znak K1 |
| `k1_skala.c` | skala interfejsu procesu: piksele interfejsu ↔ piksele ekranu |

## `src/gui/` → `system/gui`
Pulpit. Opis: `docs/komponenty/gui.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | pętla, kanały, powierzchnie |
| `pulpit.c`, `pulpit_siatka.c`, `pulpit_zazn.c` | ikony na pulpicie: warstwa, siatka, zaznaczanie wielu |
| `rozmieszczenie.c`, `zapis.c` | przypięte aplikacje i miejsca ikon; zapis w skarbcu |
| `pliki.c` | folder Pulpit i Kosz |
| `pasek_dolny.c`, `pasek_gorny.c`, `menu_start.c`, `kontekst.c` | paski, menu Start, menu pod prawym przyciskiem |
| `okna.c`, `przelacznik.c`, `gesty.c` | okna aplikacji i okienka pulpitu; Alt+Tab; gesty trzema palcami |
| `powitanie.c`, `powitanie_rys.c`, `powitanie_komp.c` | ekran powitalny przy starcie z pendrive'a (ADR 0101): kroki i klawisze; układ i rysowanie; „Twój komputer” (ADR 0111) |
| `sen.c` | „Uśpij” w menu Start i na ekranie zabezpieczeń; co powiedzieć, gdy komputer nie zasnął |
| `sesje.c`, `sklep.c` | „Którą sesję otworzyć?”; aplikacje ze Sklepu |
| `pobranie.c`, `pliki_okna.c`, `pliki_prosba.c`, `wiadomosc.c` | plik ze strefy: od razu albo okienko; panel „Pliki w tym oknie” i „Otwórz w…”; okno plików dla programu strefy; krótka wiadomość po zapisie |
| `siec.c`, `bluetooth.c`, `bateria.c`, `dzwiek.c`, `mikrofon.c`, `jasnosc.c` | ikony i okienka górnego paska |
| `powiadomienia.c`, `powiad_lista.c`, `pigulki.c`, `dzwonek.c` | powiadomienia (ADR 0128): skąd, co wolno i co po kliknięciu; lista bez rysowania; pigułki i karta na ekranie; dzwonek i jego okienko |
| `pamiec.c`, `ochrona.c`, `wersja.c`, `aktualizacja.c` | „Mało pamięci”; okienka ochrony; „Nowa wersja się nie uruchomiła”; nowa wersja czeka (kropka przy Start, tekst powiadomienia) |
| `zabezpieczenia.c`, `haslo.c` | ekran zabezpieczeń i hasło K1 (ADR 0061) |

## `src/logowanie/` → `system/logowanie`
| Moduł | Co robi |
|---|---|
| `main.c` | ekran hasła przy starcie (ADR 0017) |
| `ratunek.c` | ekran trybu ratunkowego |

## `src/wejscie/` → `system/wejscie`
| Moduł | Co robi |
|---|---|
| `main.c` | klawiatury i myszy (evdev) → zdarzenia dla ekranu |
| `touchpad.c`, `gesty.c` | gładzik: ruch, stuknięcia; dwa palce (przewijanie albo szczypanie) i trzy palce |

# Dane

## `src/skarbiec/` → `system/skarbiec`
Jedyny właściciel K1-DANE. Opis: `docs/komponenty/skarbiec.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | pętla, klienci, obiekty aplikacji, zapisy paczkami |
| `magazyn.c`, `naglowek.c`, `odcinki.c`, `spis.c` | format na dysku: funkcje publiczne i indeks; nagłówek i klucz; odcinki; spis obiektów (ADR 0036) |
| `szyfr.c` | szyfr rekordów wektorowo (AVX2, SSE2), zgodny z Monocypherem (ADR 0099) |
| `obiekty.c` | obiekty według właściciela i nazwy — na dysku albo w pamięci |
| `haslo.c`, `klucz_sen.c` | odblokowanie, zmiana hasła, limit prób; klucz wymazany na czas snu (ADR 0121) |
| `przerwy.c`, `miejsce.c` | porządkowanie w przerwach; ile jest miejsca i co je zajmuje |
| `dokumenty.c`, `dok_drzewo.c`, `dok_kosz.c`, `dok_wczytaj.c`, `dok_zapis.c`, `dok_czas.c`, `dok_typy.c` | pliki i foldery: wpisy, drzewo, Kosz, naprawa przy starcie, zapis kawałkami, czas, ponowne rozpoznanie starszych plików |
| `dok_kanal.c`, `dostep.c` | prośby o pliki i prawa klientów; dostęp do pliku po geście |
| `strefy.c` | dyski sesji i obrazy aplikacji ze Sklepu |
| `epoka.c` | generacja magazynu dla TPM |
| `zalegle.c` | odpowiedzi, których klient jeszcze nie odebrał |

## `src/czytnik/`, `src/dekoder/`, `src/dekoder_muzyki/`
Jednorazowe procesy, które czytają obce formaty w klatce. Opisy: `czytnik.md`, `dekoder.md`, `dekoder_muzyki.md`.

| Moduł | Co robi |
|---|---|
| `czytnik/main.c`, `czytnik/znane.c`, `czytnik/klienci.c` | jeden pendrive tylko do odczytu: kanał Plików; wpisy, foldery i treść; aplikacje i strefy, które otwierają z niego plik |
| `dekoder/main.c`, `dekoder/obraz.c`, `dekoder/wuffs.c`, `dekoder/webp.c`, `dekoder/dokument.c` | plik obrazu → piksele: kanał; rodzaj, obrót, część, skala; dekodery Wuffs; obraz z rozszerzonego WebP; podgląd zapisany w dokumencie |
| `dekoder_muzyki/main.c`, `dekoder_muzyki/opis.c`, `dekoder_muzyki/tagi.c` | plik muzyki → opis: kanał, nagłówki, tagi |
| `dekoder_muzyki/graj.c`, `dekoder_muzyki/biblioteki.c` | plik muzyki → próbki w częściach: dekodowanie, wybór częstotliwości, biblioteki formatów |

## `src/pisarz/` → `system/pisarz`
Zapis na pendrive po geście użytkownika. Opis: `docs/komponenty/pisarz.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | prośby Plików po jednej: nowy folder, plik kawałkami, nazwa, usuwanie |

## `src/lacznik/` → `system/lacznik`
Czyta za VMM prośby stron o połączenie i odpowiedzi DNS, jeden proces na strefę. Opis: `docs/komponenty/lacznik.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | kanał do VMM-a: okno z bajtami, gniazdo DNS, pytania |
| `rozmowa.c` | powitanie, prośba, zgody strefy, nazwy, które czekają na DNS |
| `protokoly.c` | SOCKS5 i DNS (czyste) |

## `src/zwiadowca/` → `system/zwiadowca`
Czyta nośniki dla nadzorcy, jeden proces na pytanie. Opis: `docs/komponenty/zwiadowca.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | pytanie z memfd → partycja K1-EFI, tablica partycji albo wpisy startowe → odpowiedź |

## `src/instalator/` → `system/instalator`
Zapis K1 na dysk. Opis: `docs/komponenty/instalator.md`, `aktualizacja.md`.

| Moduł | Co robi |
|---|---|
| `main.c`, `zrodlo.c`, `start.c` | instalacja na cały dysk; sprawdzenie nośnika; pliki startowe |
| `zapis.c`, `urzadzenia.c` | pewna kopia na dysk: kawałki, ponawianie, odczyt i porównanie (czyste); oba urządzenia bez pamięci podręcznej, próba dysku (ADR 0135) |
| `system.c` | system do miejsc A i B, aktualizacja z pendrive'a, naprawa grubenv |
| `mapa.c`, `gpt_czytaj.c` | mapa dysków dla okna Instalatora (ADR 0072) |
| `obok.c`, `gpt_obok.c` | K1 obok innego systemu, usunięcie K1 (ADR 0076) |
| `siec.c`, `siec_instaluj.c` | aktualizacje i katalog Sklepu przez sieć: podpis, zapis, zmiana miejsca A/B |
| `raport.c` | jeden plik raportu na pendrive |

# Strefy

## `src/strefa/` → `system/strefa`
VMM jednej mikro-maszyny. Opis: `docs/komponenty/strefa.md`.

| Moduł | Co robi |
|---|---|
| `main.c`, `stroz.c` | pętla i start; wątek, który zauważa, że główny stoi |
| `kvm.c`, `start.c` | pamięć i procesory maszyny; start jądra strefy bez firmware |
| `mmio.c`, `virtq.c`, `powiadomienia.c` | transport virtio-mmio: cień rejestrów i przerwania; kolejki; powiadomienia gościa bez wyjścia z KVM |
| `konsola.c`, `rng.c` | konsola gościa; losowość |
| **Dyski** | |
| `blk.c`, `blk_prosba.c` | obrazy tylko do odczytu, cztery wątki; sprawdzanie jednej prośby (czyste) |
| `drzewo.c`, `warstwa_skarb.c` | drzewo skrótów obrazu aplikacji (czyste); warstwa ze skarbca |
| `dane.c`, `dysk.c` | dysk sesji, która pamięta; jego pamięć kawałków i paczki (czyste) |
| **Okno** | |
| `okno.c`, `ekran_startu.c`, `okno_bufor.c`, `edid.c` | okno u ekranu; znak aplikacji z pierścieniem, zanim jest jej okno; obraz z bufora karty; EDID gościa |
| `wejscie.c`, `schowek.c` | klawiatura i wskaźnik; schowek |
| `gpu.c`, `tlo.c` | virtio-gpu 2D; pamięć gościa pod obrazem |
| `gpu_most.c`, `gpu_lacze.c`, `gpu_mapy.c` | szybka grafika: polecenia 3D (czyste), wątek mostu i odpowiedzi gościowi, mapowania buforów |
| `gpu_capset.c` | co strefa wie o karcie: zbiór możliwości dla Mesy, część każdej rodziny (czyste) |
| `gpu_kanal.c`, `gpu_potok.c` | kanał do pośrednika: prośby bez czekania na wynik, wyniki po kolei; miejsca strumieni w oknie (czyste) |
| `gpu_filmy.c`, `filmy_lacze.c` | filmy kartą: kontekst filmów, łącze z dekoderem |
| `rysowanie.c`, `pomiar.c` | czy sesja nie rysuje mimo wszystko procesorem (czyste); pomiary |
| **Dźwięk, sieć, pliki** | |
| `dzwiek.c`, `dzwiek_mikrofon.c`, `dzwiek_prosby.c` | karta dźwiękowa gościa: wyjście, mikrofon, polecenia (czyste) |
| `vsock.c`, `sterowanie.c`, `linia.c`, `sygnal.c` | gniazda gościa; kanał sterujący i jego wiersze; który program padł |
| `polaczenia.c`, `lacznik_lacze.c`, `udp.c` | Raptor Bridge: połączenia, pytania do łącznika, rozmowy przez UDP |
| `pliki.c`, `pliki_do.c`, `pliki_okno.c`, `pliki_powiad.c` | pliki ze strefy i do strefy; okno plików K1 dla programu; powiadomienia programów |
| `balon.c`, `strony.c` | pamięć oddawana komputerowi (własny wątek balonu) |
| `waznosc.c` | co strefa mówi o sobie nadzorcy: ile ma pamięci, czy ktoś ją widzi albo słyszy, jak długo jej programy czekają na pamięć |

## `src/strefa/gosc/` → `/init` strefy
Opis programów w strefie: `docs/komponenty/strefa-srodek.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | start maszyny, wybór trybu, koniec |
| `sesja.c`, `sesja_petla.c`, `id_maszyny.c`, `od_nowa.c`, `przegladarka.c`, `przegladarka_env.c` | sesja z oknem: przygotowanie i pętla; `machine-id` sesji; program, który po aktualizacji uruchomił się sam od nowa; Firefox; jego zmienne środowiska |
| `jezyk.c`, `motyw.c`, `czas.c` | język i motyw K1 w sesji: foldery sesji, GTK (ADR 0103); zegar gościa od K1 po śnie komputera |
| `aplikacja.c`, `aplikacja_ustawienia.c`, `aplikacja_pliki.c` | aplikacja ze Sklepu (tabela `aplikacja.h`); wiersze jej ustawień, które obowiązują przy każdym starcie (czyste); pliki z Plików dla programu dokumentów |
| `aplikacja_zrodlo.c`, `aplikacja_spis.c`, `aplikacja_paczka.c` | skąd jest paczka producenta: przekierowanie albo spis jego repozytorium; pobranie i zamiana wersji na dysku |
| `rozpakuj.c`, `gzip.c`, `rozpakuj_deb.c` | czytnik paczki producenta: tar, gzip i pakiet `.deb` |
| `warstwa.c`, `dysk.c`, `dysk_rosnie.c`, `pamiec.c` | warstwa aplikacji; dysk sesji; jego powiększanie, gdy brakuje miejsca; pamięć i zram |
| `kms.c`, `pulse.c`, `szyna.c` | wyświetlacz gościa; serwer dźwięku i szyna sesji aplikacji |
| `karta.c`, `rozmowy.c` | karta sieciowa strefy (z trasą albo bez drogi na zewnątrz); rozmowy |
| `linki.c`, `linki_adres.c` | przeglądarka linków aplikacji (ADR 0133); który adres się otwiera i czy wróciła odpowiedź (czyste) |
| `pobieranie.c` | strefa pobierania: aktualizacje i Sklep |
| **Strefa próbna** | |
| `obraz.c`, `grafika.c`, `filmy.c`, `dzwiek.c`, `mikrofon.c` | wzór na ekranie, szybka grafika, filmy, ton, mikrofon |
| `most.c`, `most_fazy.c`, `most_udp.c` | próby Raptor Bridge |
| `sklep.c`, `pobrane.c`, `odbior.c`, `powiad_proba.c` | aplikacja próbna; pliki ze strefy i do strefy; powiadomienia strefy próbnej |
| `zlosliwy.c` | złośliwy gość dla testów negatywnych |

## `src/strefa/gosc/va/` — sterownik filmów w strefie (Intel)
| Moduł | Co robi |
|---|---|
| `sterownik.c`, `zapytania.c` | wejście libva, konfiguracje i konteksty; co sterownik umie |
| `obraz.c`, `h264.c`, `klatki.c` | jeden obraz H.264 → prośba do dekodera filmów; numery klatek |
| `powierzchnie.c`, `lacze.c`, `sprawdz.c` | bufory karty; virtio-gpu; sprawdzanie odpowiedzi K1 |

## `src/strefa/kompozytor/` — Wayland w strefie
| Moduł | Co robi |
|---|---|
| `main.c`, `protokol.c`, `interfejsy.c` | start i pętla; sprawdzanie komunikatów Waylanda; tabela interfejsów |
| `powierzchnia.c`, `xdg.c`, `pozycjoner.c`, `aktywacja.c`, `zywy.c`, `dekoracje.c` | powierzchnie; okna i menu; miejsce menu; okno na wierzch na prośbę programu; czy program odpowiada; ramkę rysuje K1 |
| `bufory.c`, `dmabuf.c`, `zawartosc.c` | obraz z pamięci, z karty, jego życie |
| `scena.c`, `bezposredni.c`, `drm.c`, `pomiar.c` | składanie; bufor programu prosto na wyświetlacz; wyświetlacz; pomiary |
| `wejscie.c`, `palce.c`, `gesty.c`, `wpis.c` | klawiatura i mysz; przewijanie palcami (czyste); szczypanie dla programów; adres wpisany do przeglądarki |
| `dane.c`, `przeciaganie.c`, `schowek.c`, `otworz.c` | wymiana danych, przeciąganie w strefie, schowek, „Otwórz za pomocą” |

## `src/strefa/przekaznik/`, `src/strefa/agent/`
| Moduł | Co robi |
|---|---|
| `przekaznik/main.c`, `przekaznik/http.c` | sieć programów strefy → vsock; HTTP CONNECT → SOCKS5 (czyste) |
| `przekaznik/udp.c`, `przekaznik/pakiety.c` | rozmowy przez UDP; pakiety karty `k1udp` (czyste) |
| `agent/main.c`, `agent/foldery.c`, `agent/odbior.c`, `agent/okno.c`, `agent/schowek.c`, `agent/powiadomienia.c` | pobrane pliki → K1; które foldery; pliki od K1; okno plików K1 dla programu; schowek; powiadomienia programów |

## `src/strefa/modul/` → `libk1-pliki.so` obrazu bazowego
| Moduł | Co robi |
|---|---|
| `main.c`, `gtk.c` | okno „Otwórz” / „Zapisz jako” programu GTK → okno K1 (ADR 0105); sprawdzenie i podmiana funkcji GTK |
| `fokus.c` | klawiatura dla strony, gdy znika okno startowe LibreOffice |

## `src/strefa/link/` → `otworz-link` w obrazie bazowym
| Moduł | Co robi |
|---|---|
| `main.c` | program do linków aplikacji: oddaje adres programowi startowemu (ADR 0133) |

## `src/strefa/powiad/` → `libnotify.so.4` w obrazie bazowym
| Moduł | Co robi |
|---|---|
| `main.c` | funkcje libnotify, o które pytają Firefox i Discord; powiadomienie idzie do agenta (ADR 0128) |
| `glib.c` | potrzebne funkcje GLib, szukane w programie, który bibliotekę załadował |

## `src/posrednik/` → `system/posrednik`
Opis: `docs/komponenty/posrednik.md`, `szybka-grafika.md`.

| Moduł | Co robi |
|---|---|
| **Wspólne dla każdej karty** | |
| `main.c`, `wysylka.c` | kanał i okno; kolejka do klienta |
| `karta.c`, `rodziny.c` | wywołania karty i która to rodzina; tabela rodzin z mostem |
| `prosby.c` | strumień próśb: kopia, sprawdzenie, wykonanie, odpowiedź |
| `zasoby.c` | pamięć wspólna i bufory strefy; koniec programu strefy |
| **Rodziny kart** (plik nazwany jak sterownik) | |
| `i915.c` | Intel: czy karta oddziela strefy, prośby |
| `amdgpu.c`, `amdgpu_cs.c` | AMD: prośby; paczki pracy |
| **Praca karty** | |
| `plot.c`, `praca.c` | koniec pracy karty i zawieszenie; ile pracy zlecono |
| `testowy.c` | silnik testowy bez karty |

## `src/filmy/` → `system/filmy`
Opis: `docs/komponenty/filmy.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | kanał, okno, prośby strefy |
| `karta.c`, `karta_h264.c`, `obce.c` | dekodowanie kartą Intela przez libva; obraz H.264; czego potrzebują obce biblioteki |
| `testowy.c` | dekoder testowy bez karty |

# Sieć i dźwięk

## `src/siec/` → `system/siec`
Opis: `docs/komponenty/siec.md`.

| Moduł | Co robi |
|---|---|
| `main.c` | pętla, kanał nadzorcy |
| `dhcp.c`, `klient.c` | adres od routera: pakiety; stany i czasy |
| `sntp.c`, `czas.c`, `zegar.c` | czas z internetu: pakiety, zgodność źródeł, rundy |
| `skan.c`, `wifi.c`, `lista.c`, `wybor.c` | odpowiedzi jądra na szukanie sieci; opisy sieci z powietrza; lista; którą wybrać |
| `polacz.c`, `wpa.c`, `eapol.c` | łączenie z Wi-Fi: przebieg, WPA2, ramki klucza |
| `pamiec.c`, `skarb.c` | zapamiętane sieci i ich zapis w skarbcu |

## `src/dzwiek/` → `system/dzwiek`
Opis: `docs/komponenty/dzwiek.md`.

| Moduł | Co robi |
|---|---|
| `main.c`, `klienci.c`, `strumien.c` | pętla i mieszanie; kanały klientów; strumień jednego klienta w częstotliwości karty |
| `karta.c`, `parametry.c`, `kontrolki.c`, `kodek.c` | odtwarzanie; parametry węzła ALSA (też dla `nagrywanie.c`); głośność i wyjścia karty; sen karty |
| `mikrofon.c`, `nagrywanie.c` | kto słyszy mikrofon; nagrywanie z karty |
| `korektor.c`, `przestrzen.c` | korektor i Kons Spatial Audio w torze dźwięku (ADR 0055) |
| `bezprzewodowe.c` | wyjście do słuchawek Bluetooth: pierścień usługi `bluetooth` zamiast karty (ADR 0127) |

## `src/bluetooth/` → `system/bluetooth`
Klawiatury, myszy, słuchawki i głośniki bez kabla (ADR 0127). Opis: `docs/komponenty/bluetooth.md`.

| Moduł | Co robi |
|---|---|
| `main.c`, `klienci.c` | pętla i gniazda od nadzorcy; pasek, Ustawienia i ich prośby |
| `karta.c`, `mgmt.c` | karta: ustawienie, włączanie, szukanie; rozmowa z jądrem (czyste) |
| `urzadzenia.c`, `eir.c` | lista urządzeń, łączenie i zapominanie; co urządzenie mówi o sobie (czyste) |
| `parowanie.c` | parowanie jednego wskazanego urządzenia, klucze |
| `polaczenia.c` | prośby do nadzorcy o połączenie i o węzeł klawiatury |
| `skarb.c`, `pamiec.c` | zapamiętane urządzenia w skarbcu; ich format (czyste) |
| `hid.c`, `uhid.c`, `hid_opis.c` | klawiatury i myszy: węzeł jądra, raporty; sprawdzanie opisu (czyste) |
| `hid_klasyczny.c`, `sdp.c` | klawiatura albo mysz klasyczna; lista usług (czyste) |
| `hid_le.c`, `hogp.c` | klawiatura albo mysz Low Energy; rozmowa HID przez GATT (czyste) |
| `a2dp.c`, `avdtp.c` | słuchawki i głośniki: połączenie; rozmowa o dźwięku (czyste) |
| `glosnik.c`, `sbc.c` | dźwięk K1 z pierścienia do pakietów; koder SBC (czyste) |

# Aplikacje

## `src/aplikacje/` → `aplikacje/<program>`
Opis: `docs/komponenty/aplikacje.md`, `ustawienia.md`, `zasoby.md`, `pliki.md`, `sklep.md`.

| Moduł | Co robi |
|---|---|
| **Zegar** `zegar/main.c`, `zegar/drugi.c` | tarcza i data; drugi zegar |
| **Kalkulator** `kalkulator/main.c`, `kalkulator/liczydlo.c` | okno; liczenie (czyste) |
| **Notatki** `notatki/main.c`, `notatki/spis.c`, `notatki/pliki.c`, `notatki/pendrive.c`, `notatki/tresc.c`, `notatki/tekst.c`, `notatki/schowek.c` | okno, lista, pliki w skarbcu, plik prosto z pendrive'a, tekst w pamięci, edycja tekstu, zaznaczanie |
| **Pliki** `pliki/main.c`, `pliki/rysuj.c`, `pliki/wskaznik.c`, `pliki/przyciski.c`, `pliki/menu.c` | okno, rysowanie, mysz, przyciski, menu |
| `pliki/dane.c`, `pliki/zbiorczo.c`, `pliki/kopia.c`, `pliki/przeciaganie.c`, `pliki/obrazy.c`, `pliki/pendrive.c`, `pliki/import.c`, `pliki/na_pendrive.c` | lista ze skarbca, działania na wielu, kopiowanie, przeciąganie, miniatury, pendrive'y, import z nich, zapis na nich |
| **Wybór pliku** `wybor/main.c`, `wybor/dane.c`, `wybor/zapis.c` | okno wyboru; prośba i lista; „Zapisz jako” programu strefy (nazwa i folder) |
| **Podgląd** `podglad/main.c`, `podglad/widok.c`, `podglad/obraz.c`, `podglad/skala.c`, `podglad/fragment.c`, `podglad/dane.c`, `podglad/kolejnosc.c` | okno, widok, obraz z dekodera, szybkie skalowanie, ostry fragment, pliki, kolejność zdjęć |
| **Muzyka** `muzyka/main.c`, `muzyka/lista.c`, `muzyka/odtwarzacz.c` | okno, biblioteka na ekranie, odtwarzacz |
| `muzyka/biblioteka.c`, `muzyka/dekoder.c`, `muzyka/granie.c`, `muzyka/kolejnosc.c` | pliki ze skarbca, dekoder muzyki, granie, kolejność i nazwy (czyste) |
| **Zasoby** `zasoby/main.c`, `zasoby/plakietki.c`, `zasoby/wykres.c`, `zasoby/urzadzenia.c`, `zasoby/modele.c` | okno, plakietki, wykresy, które urządzenia, ich nazwy |
| `zasoby/system.c`, `zasoby/pamiec.c`, `zasoby/siec.c`, `zasoby/karta.c` | procesor i bateria; pamięć i kto ją zajmuje; sieć; karty graficzne |
| **Instalator** `instalacja/main.c`, `instalacja/ekrany.c`, `instalacja/uklad.c`, `instalacja/mapa_dysku.c`, `instalacja/obok.c`, `instalacja/ocena.c`, `instalacja/awaria.c` | okno, ekrany, układ, mapa dysku, obok innego systemu, co da się zrobić z każdym dyskiem, co powiedzieć po nieudanym zapisie |
| **Sklep** `sklep/main.c`, `sklep/widok.c`, `sklep/karta.c`, `sklep/pytania.c` | okno, lista, karta aplikacji, pytania („Usunąć aplikację…?”, „Co ma otwierać…?”) |
| **Ustawienia** `ustawienia/main.c` | okno i sekcje; każda sekcja to swój plik: |
| `ustawienia/ekran.c`, `ustawienia/wyglad.c`, `ustawienia/czas.c`, `ustawienia/informacje.c`, `ustawienia/miejsce.c`, `ustawienia/haslo.c` | Ekran, Wygląd, Data i czas, Informacje, Miejsce, Hasło |
| `ustawienia/mysz.c` | Mysz: szybkość myszy, gładzik |
| `ustawienia/bateria.c`, `ustawienia/bateria_sen.c`, `ustawienia/bateria_zasilanie.c` | Bateria: Stan, ostatni sen, Zasilanie |
| `ustawienia/siec.c`, `ustawienia/siec_brak.c`, `ustawienia/wifi.c`, `ustawienia/wifi_haslo.c` | Sieć: karty, karta bez odpowiedzi, Wi-Fi, hasło sieci |
| `ustawienia/bluetooth.c`, `ustawienia/bluetooth_kod.c` | Bluetooth: przełącznik i urządzenia; pytanie parowania |
| `ustawienia/powiadomienia.c` | Powiadomienia: przełącznik wszystkich, „Nie przeszkadzać”, źródła |
| `ustawienia/dzwiek.c`, `ustawienia/mikrofon.c`, `ustawienia/korektor.c`, `ustawienia/przestrzen.c`, `ustawienia/scena.c` | Dźwięk: głośność, mikrofon, korektor, Kons Spatial Audio i jego scena |
| `ustawienia/przegladarka.c`, `ustawienia/aplikacje.c`, `ustawienia/aplikacje_sklep.c` | Przeglądarka; Aplikacje: otwieranie plików, „Ze Sklepu” |
| `ustawienia/aktualizacje.c`, `ustawienia/aktualizacje_siec.c`, `ustawienia/aktualizacje_galaz.c` | Aktualizacje: wersje, przez sieć, gałąź |

## `src/przybornik/` (linkowane)
Z czego składa się okno K1. Opis: `docs/komponenty/aplikacje.md`.

| Moduł | Co robi |
|---|---|
| `k1_aplikacja.c`, `k1_klient.c`, `k1_okno.c` | pętla aplikacji i jej funkcje zwrotne; kanał do ekranu; okno i powierzchnia |
| `k1_rysuj.c`, `k1_ikony.c`, `k1_wachlarz.c`, `k1_wycinek.c` | rysowanie kształtów; ikony `K1_IK_*`; ikona Wi-Fi; wycinek z zanikiem brzegów |
| `k1_tekst.c`, `k1_znaki.c` | tekst: szerokość, rysowanie, gdzie łamać wiersz i gdzie kończy się znak; zapasowe znaki (ADR 0123): sprawdzenie pliku, szukanie, rysowanie |
| `k1_lista.c`, `k1_menu.c`, `k1_przewijane.c`, `k1_zaznaczenie.c`, `k1_sciezka.c` | lista rozwijana, menu, przewijana część okna, zaznaczanie wielu i klawisze listy, ścieżka folderu w jednym wierszu |
| `k1_przeciaganie.c`, `k1_prz_okienko.c` | przeciąganie plików i pytania po upuszczeniu |
| `k1_klawiatura.c`, `k1_liczba.c`, `k1_data.c` | klawiatura polska; liczby i odmiana słów; daty (w języku systemu) |
| `k1_zrodlo.c`, `k1_dekodowanie.c`, `k1_dzwiek_klient.c`, `k1_bt_klient.c` | skąd okno bierze pliki: skarbiec albo pendrive; obraz przez dekoder; klient usługi dźwięku; klient usługi `bluetooth` |
| `k1_opis_klient.c`, `k1_raport_opis.c`, `k1_wylaczanie.c` | elementy dla opisu ekranu; wynik raportu słowami; ekran „Wyłączanie” |

# Wspólne

## `src/wspolne/` (linkowane)
Tabele, formaty i ich sprawdzanie. Prawie wszystko tu jest czyste i ma test na hoście.

| Moduł | Co robi |
|---|---|
| **Podstawa usługi** | |
| `k1_uslugi.c` | **tabele systemu**: usługi, aplikacje, strefy (`k1_uslugi.h`); numery sprawdzone przy budowie |
| `k1_klatka.c`, `k1_filtr.c`, `k1_uprawnienia.c` | klatka procesu; filtry wywołań jądra (seccomp), też suma wielu; capabilities i Landlock — wspólne dla klatek usług, nadzorcy i PID 1 |
| `k1_kanal.c`, `k1_odbior.c`, `k1_memfd.c`, `k1_log.c` | kanał, odbiór sprawdzonego komunikatu, dane w memfd z pieczęciami, log |
| `k1_jezyk.c` | polski albo angielski tekst dla użytkownika: `T`, `TS`, odmiana, liczby (ADR 0100; tabela z budowy: `jezyki/angielski/`) |
| `k1_zdarzenie.c`, `k1_cmdline.c`, `k1_czas.c`, `k1_indeks.c`, `k1_moduly.c` | zdarzenia jądra; linia jądra; strefy czasowe i czas lokalny; indeks po kluczu; binarny indeks modułów jądra `K1M1`, wzorce `modalias` i plan zależności (ADR 0134) |
| **Komunikaty** | |
| `k1_komunikat.c` | komunikat 32 B: budowa i sprawdzanie; dalej — plik na grupę: |
| `k1_kom_ekran.c`, `k1_kom_nadzorca.c`, `k1_kom_sen.c`, `k1_kom_skarb.c`, `k1_kom_pliki.c`, `k1_kom_pobrane.c` | okna i wejście; nadzorca; uśpienie i blokada; skarbiec; pendrive i dekoder; pliki stref |
| `k1_kom_strefa.c`, `k1_kom_posrednik.c`, `k1_kom_filmy.c`, `k1_kom_dzwiek.c`, `k1_kom_muzyka.c`, `k1_kom_siec.c`, `k1_kom_wifi.c`, `k1_kom_bluetooth.c`, `k1_kom_lacznik.c`, `k1_kom_powiad.c`, `k1_kom_ladowacz.c` | strefy; pośrednik; filmy; dźwięk; muzyka; sieć; Wi-Fi; Bluetooth; łącznik; powiadomienia; ładowacz modułów |
| **Pliki i dyski** | |
| `k1_dokument.c`, `k1_dok_typ.c`, `k1_dok_biuro.c`, `k1_dok_tekst.c`, `k1_tekst_kod.c`, `k1_otwieranie.c`, `k1_nazwy.c`, `k1_skarb_klient.c` | wpis pliku i tabele typów; typ pliku z jego zawartości (obrazy, muzyka, filmy; dokumenty i rysunki programów biurowych; formaty zapisane tekstem); kodowanie tekstu; czym otworzyć plik (aplikacja K1 albo program strefy); zasady nazw; klient skarbca |
| `k1_wolumin.c`, `k1_partycje.c`, `k1_fat.c`, `k1_exfat.c`, `k1_ntfs.c`, `k1_ntfs_rekord.c` | system plików pendrive'a, jaki by nie był: jedna droga do niego, partycje MBR i GPT, FAT, exFAT, NTFS i jego rekordy |
| `k1_zapis.c`, `k1_fat_zapis.c`, `k1_exfat_zapis.c`, `k1_pisak.c` | zapis na pendrivie: jedna droga do niego, FAT16 i FAT32, exFAT, nośnik do pisania ze sprawdzaniem granic |
| `k1_fat_nazwy.c`, `k1_pendrive.c`, `k1_fat32.c` | nazwy z pendrive'a, lista folderu; FAT32 partycji K1-EFI |
| `k1_zwiad.c` | pytania do zwiadowcy i sprawdzanie jego odpowiedzi |
| `k1_plyta.c` | opis płyty z K1: gdzie na niej leżą części partycji K1-EFI (ADR 0136) |
| `k1_gpt.c`, `k1_mapa.c`, `k1_okno_zapisu.c`, `k1_verity.c` | tablica GPT; mapa dysków; okno zapisu; dm-verity |
| **Aktualizacje, start, Sklep** | |
| `k1_uklad.c`, `k1_efi.c`, `k1_efi_wpis.c`, `k1_manifest.c`, `k1_paczka.c` | miejsca w K1-EFI, co w nich jest, wpis startowy, manifest obrazu, paczka aktualizacji |
| `k1_ogloszenie.c`, `k1_ogloszenie_podpis.c`, `k1_stopka.c` | ogłoszenie wydania i podpis; stopka strefy pobierania |
| `k1_sklep.c`, `k1_sklep_podpis.c`, `k1_obraz_strefy.c` | katalog Sklepu i podpis; obraz strefy poza rdzeniem |
| `k1_tpm.c`, `k1_sha1.c`, `k1_sha256.c`, `k1_aes.c` | ramki TPM; skróty i AES dla WPA2 |
| **Karta graficzna i ekran** | |
| `k1_rodziny_kart.c` | wszystko, co K1 wie o sterowniku karty — jedna tabela |
| `k1_karty.c`, `k1_karta_pomiar.c` | która karta rysuje strefom; liczby dla Zasobów |
| `k1_posrednik.c`, `k1_posr_i915.c`, `k1_posr_amdgpu.c`, `k1_filmy.c` | sprawdzanie próśb: część wspólna, i915, amdgpu; filmy |
| `k1_skala_auto.c`, `k1_skaluj.c`, `k1_ramka.c`, `k1_jasnosc.c`, `k1_opis.c`, `k1_schowek.c`, `k1_powiad.c`, `k1_napis.c` | skala automatyczna; zmiana wielkości obrazu; kolor ramki; jasność; opis ekranu; tekst schowka; tekst powiadomienia; napis z zewnątrz, który K1 pokazuje |
| **Sieć, wejście, energia** | |
| `k1_siec.c`, `k1_usb_siec.c`, `k1_bez_ster.c`, `k1_wifi.c`, `k1_bt.c`, `k1_nl.c`, `k1_udp_strefy.c`, `k1_pliki_strefy.c` | adresy; karty sieciowe na USB (bez sterownika, „płyta”, wybór karty Wi-Fi); czego użytkownikowi brakuje w urządzeniach bez sterownika; Wi-Fi; klienci usługi `bluetooth` i słowa logu; netlink; ramki UDP i plików strefy |
| `k1_urz_wejscia.c`, `k1_energia.c`, `k1_bat_arch.c`, `k1_pomiar.c` | urządzenie wejścia; plany zasilania; historia baterii; pomiar drogi obrazu |
| **Dźwięk** | |
| `k1_dzwiek.c`, `k1_dzw_tor.c`, `k1_przelicz.c`, `k1_korektor.c`, `k1_mikrofon.c`, `k1_muzyka.c` | klienci, pierścienie i częstotliwości; tor dźwięku; zmiana częstotliwości; korektor; mikrofon; opis utworu |
| `k1_przestrzen.c`, `k1_prz_licz.c`, `k1_prz_proba.c` | Kons Spatial Audio: sceny, liczenie, „Posłuchaj” |

Same nagłówki: `k1_bajty.h` (liczby w bajtach), `k1_dekoder.h`, `k1_ikony.h`, `k1_inst_teksty.h`, `k1_io.h`, `k1_maszyna.h` (czy to maszyna wirtualna),
`k1_siec_pomiar.h`, `k1_teraz.h`, `k1_wydania.h` (skąd wydania), `k1_wymaz.h` (wymazanie sekretu).

## `src/zewnetrzne/`
Jedyne obce biblioteki: Monocypher (skarbiec, podpisy), Wuffs (obrazy, gzip), fortify-headers (każdy program), libva z i965
i libdrm (filmy), Mesa i FFmpeg stref, dekodery muzyki. Każda z uzasadnieniem i wersją w `docs/ZALEZNOSCI.md`.

# Poza `src/`

| Katalog | Co w nim jest |
|---|---|
| `jadro/` | konfiguracje jądra K1 i strefy, odrzucone opcje, linie poleceń, pliki kart; `jadro/README.md` |
| `musl/` | biblioteka C: wersja, klucze, łatki; `musl/README.md` |
| `strefy/` | tabele pakietów obrazu bazowego, przeglądarki i aplikacji; `sklep.txt` — ich wersje; `strefy/README.md` |
| `narzedzia/` | programy na komputerze budowy: czcionki, zapasowe znaki, ekran GRUB-a, podpisy, klucz Secure Boot, `wydanie.c` |
| `scripts/` | budowa (`zbuduj*.sh`), testy (`test-*.sh`), sprawdzenia (`sprawdz-*`), roboci, wydania; spis: `docs/ARCHITEKTURA.md` |
| `testy/host/`, `testy/system/`, `testy/qemu/` | testy na hoście i fuzzing; program testowy w systemie; sterowanie QEMU |
| `testy/strefa/`, `testy/stanowisko/`, `testy/wzorce/` | programy próbne w strefie; prawdziwe programy na stanowisku; zrzuty wzorcowe |
| `.github/workflows/` | budowa i wydanie, Sklep, roboci, porządki; spis: `docs/ARCHITEKTURA.md` |
