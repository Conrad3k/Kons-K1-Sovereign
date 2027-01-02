# Komponent: strefa (VMM — mikro-maszyna wirtualna dla obcych aplikacji)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE i PRZETESTOWANE: na hoście (testy i fuzzing niżej), w systemie (`t_kvm`, `t_strefa_klatka`, `t_proby`, `t_skarb_strefy`), w QEMU (`scripts/test-strefa.sh`, `test-most.sh`, `test-pobrane.sh`, `test-sklep.sh`, `test-discord.sh`, `test-dzwiek.sh`) i na laptopach właściciela (przeglądarka, Discord). Pomiary wydajności — tylko na sprzęcie (`docs/DO_ZROBIENIA.txt`, punkt 4) |
| **Kod** | `src/strefa/*.c` — VMM (program `system/strefa`); programy w środku strefy: `src/strefa/gosc/`, `kompozytor/`, `przekaznik/`, `agent/` — opis w [`strefa-srodek.md`](strefa-srodek.md); strona nadzorcy: `strefy*.c`, `sesje.c`, `pamiec_stref.c`, `obraz_strefy.c`, `sklep*.c`; ramka okna: `src/ekran/strefy.c`; tabela stref `K1_STREFY` (`src/wspolne/k1_uslugi.h`); jądro strefy `jadro/strefa.config` |
| **Komunikaty** | [`strefa-komunikaty.md`](strefa-komunikaty.md) — każdy komunikat między VMM-em, nadzorcą, ekranem, pulpitem i skarbcem |
| **Decyzje** | ADR 0020 (kierunek), 0042 (VMM), 0043 (przeglądarka), 0124 (łącznik w osobnym procesie), 0044 (pamięć), 0049 i 0088 (szybka grafika), 0050 i 0066 (obrazy), 0052 (pliki), 0063 i 0093 (filmy), 0070, 0071 i 0094 (aplikacje ze Sklepu), 0096 (klatki), 0097 (dysk, przerwania, programy z warstwy) |
| **Przewodniki** | [`szybka-grafika.md`](szybka-grafika.md) (cała droga obrazu i filmów kartą), [`raptor-bridge.md`](raptor-bridge.md) (cała droga sieci), [`sklep.md`](sklep.md) (aplikacje ze Sklepu) |

## Cel
Obca aplikacja działa w osobnym, małym komputerze udawanym przez procesor (mikro-maszyna, KVM), z własnym jądrem Linux
(jądro strefy), a jej obraz jest oknem K1 w zaufanej ramce. Jeden proces `strefa` = jedna maszyna. Które strefy istnieją,
mówi tabela `K1_STREFY`:

| Strefa | Co w niej działa | Obraz | Pamięta | Zgody |
|---|---|---|---|---|
| Ogólna, Bank, Prywatna | Firefox | baza + warstwa przeglądarki (miejsce A/B) | dwie pierwsze — domyślnie tak, Prywatna — nie | internet, głośniki, mikrofon |
| Discord | Discord (Electron od producenta) | baza + warstwa ze skarbca (Sklep) | tak | internet, głośniki, mikrofon, rozmowy |
| pobieranie | curl — aktualizacje, katalog i obrazy Sklepu | baza | nie, bez okna | tylko serwery wydań K1 |
| strefa próbna, aplikacja próbna | programy testów | własny obraz; baza + warstwa ze Sklepu | tylko w obrazie testowym | jak w teście |

Zgoda, której wiersz nie daje, nie istnieje — nie doda jej ani VMM, ani gość.

## Granica zaufania
**Gość jest wrogi.** Wszystko, co przychodzi z maszyny — jej pamięć, kolejki virtio, dostępy do rejestrów, polecenia
grafiki, pakiety vsock, wiersze konsoli — jest sprawdzane pole po polu. Coś, co robi tylko zepsuty albo wrogi sterownik,
kończy tę maszynę z powodem w logu (`K1-STREFA: strefa N: koniec — <powód>`), nigdy K1. Ekran i nadzorca są zaufane.

Czego z gościa nie ma w logu K1 (niezmiennik 8): treści (także powiadomień), nazw plików i sesji, adresów, kodów klawiszy. Zostaje:
- **konsola** — wiersze tylko strefy próbnej (oczyszczone, najwyżej 3000); w innych strefach liczba bajtów i, raz na
  rodzaj, nazwa ciężkiego błędu jądra gościa z naszej tabeli (`konsola.c`: panika, brak pamięci, zawieszony procesor,
  BUG, padnięty program);
- **program zakończony sygnałem** (`sygnal.c`) — nazwa pliku programu i numer sygnału, najwyżej 4 razy na maszynę; jądro
  gościa mówi je dzięki `print-fatal-signals=1`;
- **wiersze z liczbami** (`linia.c`: słowo, potem dokładnie tyle liczb, każda w limicie): liczniki pamięci, pomiar obrazu,
  dźwięk aplikacji. Gość może je zmyślić — mówi wtedy nieprawdę tylko o sobie.

**Stróż** (`stroz.c`, osobny wątek): gdy pętla główna VMM-a stoi 15 s, raz zapisuje, gdzie jest każdy wątek (`K1-STREFA:
stróż: …`). Tylko patrzy.

## Uprawnienia (klatka `KLATKA_STREFA`, `src/nadzorca/profile.c`)
| | |
|---|---|
| UID | z wiersza strefy (3xx), bez grup i capabilities, `NoNewPrivs`, Landlock bez ścieżek |
| deskryptory od nadzorcy | 3 — ekran (rola `STREFA`), 4 — `/dev/kvm`, 5 — jądro strefy, 6 — obraz bazowy, 7 — kanał do nadzorcy (sieć, dźwięk, pamięć, pliki), 8 — skarbiec i 9 — pusty dysk strefy (tylko sesja, która pamięta), 10 — pośrednik grafiki, 11 — warstwa aplikacji (urządzenie albo kanał do skarbca), 12 — linia obrazu ze Sklepu od K1, 13 — warstwa przeglądarki pod warstwą aplikacji, której linki otwiera Firefox (ADR 0133); miejsce, którego strefa nie ma, to `/dev/null` |
| seccomp (poza bazą) | `ioctl` tylko typu KVM, `memfd_create`, `ftruncate`, `eventfd2`, `futex`, `getrandom`, `pread64`, `clone` tylko wątków, `shutdown`, `getsockopt` tylko `SO_ERROR`, `fallocate` tylko `PUNCH_HOLE \| KEEP_SIZE`; bez `open` i `socket` — gniazda otwiera nadzorca |
| cgroup | pamięć: górna granica gościa + 184 MiB (z pośrednikiem grafiki jeszcze limit pamięci karty strefy: ćwierć pamięci komputera, 768 MiB–4 GiB); zadania: 1 + procesory + 4 czytelników obrazu + 6 (stróż, dysk, warstwa ze skarbca, powiadomienia, most grafiki, zadanie KVM) |
| `RLIMIT_FSIZE` | górna granica pamięci gościa (memfd) |
| argumenty | numer strefy, tryb gościa testowego, pamięć gościa w MiB, nazwa sesji (strefa pobierania: co pobrać), „Mikrofon” |

## Maszyna (`main.c`, `kvm.c`, `start.c`)
- **Start** bez firmware: 64-bitowy protokół startu Linuksa z pliku bzImage — jądro od 1 MiB, strona zerowa (nagłówek,
  e820, linia poleceń), GDT, tablice stron 1:1, tablica MP (procesory, I/O APIC), bez ACPI.
- **Pamięć**: memfd z `MFD_NOEXEC_SEAL`, nigdy wykonywana przez K1. Od adresu 0 do 3 GiB, reszta od 4 GiB
  (`gosc_pamiec.dol`; `gp_wsk` nie przepuszcza zakresu przez dziurę), do 256 GiB. W dużych stronach po 2 MiB, gdy jądro
  K1 je złoży (`MADV_HUGEPAGE`).
- **Granica i balon** (ADR 0044, 0137, 0139; całość: `pamiec.md`): gość dostaje górną granicę — pamięć komputera minus rezerwa K1,
  najwyżej tyle, ile mówi ostatnia kolumna `K1_STREFY` (`pamiec_stref.c`) — a balon zostawia mu przydział;
  K1 trzyma tylko strony, których dotknął. Wolne oddaje balon (`balon.c`, czyste `strony.c`): zgłoszone bloki
  i strony w balonie wracają do K1 przez `fallocate(PUNCH_HOLE)`. Ile ma być w balonie, mówi nadzorca (`STREFA_BALON`),
  a VMM mówi mu, ile strefa zużywa (`STREFA_PAMIEC`: co sekundę przez pierwszą minutę i gdy pamięć się rusza, inaczej co 5 s), a przy
  każdej zmianie — czy ktoś ją widzi albo słyszy i jak długo jej programy czekają na pamięć (`STREFA_WAZNOSC`, `waznosc.c`).
- **Procesory**: wątek na procesor; tyle, ile mówi wiersz strefy, nigdy więcej, niż ma komputer (przeglądarka 8,
  Discord 4). Bezczynny procesor od razu zasypia (`KVM_CAP_HALT_POLL` = 0) — bez czekania czynnego, które grzeje laptop.
  W emulacji QEMU: jeden procesor, a gość z `highres=off`.
- **Koniec**: gość sam (reset), zły dostęp, „zamknij” na pasku okna albo wyłączanie K1. Po „zamknij” okno znika od razu,
  a maszyna kończy się w tle (`STREFA_ZAMYKA`): przeglądarka zapisuje sesję, po 40 s maszyna jest wyłączana.
- **Powód końca** (`kod_wyjscia`; `src/nadzorca/strefy_powod.c`): 0 — zamknął użytkownik albo program zamknął się
  zwyczajnie; `K1_STREFA_KONIEC_PAMIEC`, `_AWARIA` — program strefy powiedział dlaczego; `_BLAD` — maszyna stanęła bez
  słowa; `_LIMIT`, `_PAMIEC_K1` — zabił ją brak pamięci (limit klatki albo pamięć komputera — `memory.events`);
  `_OBRAZ` — zły obraz ze Sklepu. Pulpit pokazuje okienko „<tytuł> zamknęła się”.

### Powiadomienia, przerwania i wątki
Zasada (ADR 0099): w zwykłej pracy żaden odczyt i żadne powiadomienie nie wychodzi z maszyny do VMM-a.
- **Cień rejestrów** (`mmio.c`): strona rejestrów każdego urządzenia to pamięć tylko do odczytu dla gościa
  (`KVM_MEM_READONLY`, `kvm.c`). Odczyt idzie z pamięci; zapis zawsze trafia do VMM-a, który sprawdza go pole po polu
  i odświeża cień (`mmio_odswiez`). Stan przerwania mówi „kolejka” przez cały czas pracy sterownika — zajrzeć do pustej
  kolejki wolno zawsze.
- **Powiadomienie kolejki** (gość → VMM, `powiadomienia.c`): KVM sam sygnalizuje eventfd kolejki (`KVM_IOEVENTFD`),
  procesor wraca od razu do gościa. Dysk, obrazy i karta mają własny wątek i KVM budzi go wprost (`mmio_ops.budzik`);
  resztę wątek powiadomień oddaje urządzeniu pod zamkiem maszyny (`mz.zamek`). Potwierdzenie przerwania połyka KVM.
- **Przerwanie** (VMM → gość, `mmio_uzyte`): irqfd urządzenia, i tylko gdy sterownik gościa go chce. Obie strony piszą,
  przy którym wpisie chcą być obudzone (`VIRTIO_RING_F_EVENT_IDX`); sterownik bez tej cechy — flagą
  `VRING_AVAIL_F_NO_INTERRUPT`. Na końcu maszyny log: `przerwania urządzeń: N wysłane, M zbędne (gość ich nie chciał)`.
- **Pierwszeństwo procesora**: wątki urządzeń VMM-a mają nice −4, procesory gościa same schodzą do 0 (`kvm.c`) — strona
  licząca w tle nie opóźnia dźwięku ani obrazu swojej strefy.
- **Praca, która czeka, nie trzyma zamka.** Pod zamkiem łańcuch tylko się bierze i oddaje. Osobne wątki mają: obrazy
  strefy, dysk sesji, warstwa ze skarbca, most szybkiej grafiki — dlatego wolny nośnik albo karta nie zatrzymuje okna,
  wejścia ani dźwięku.

## Urządzenia virtio-mmio (`K1_URZADZENIA`, okno 4 KiB od 0xd0000000, linia przerwania od 5)
| Urządzenie | Plik | Co robi | Co kończy maszynę |
|---|---|---|---|
| obraz, warstwa (blk, tylko odczyt) | `blk.c` | obraz bazowy i warstwa aplikacji: `BLK_SIZE` 4 KiB, cztery wątki, jeden odczyt na prośbę gościa (w częściach do 1 MiB), z pominięciem pamięci podręcznej K1 (`O_DIRECT`) — blok jest w pamięci raz, u gościa | zapis, odczyt > 4 MiB, prośba bez nagłówka |
| warstwa ze Sklepu (blk) | `warstwa_skarb.c`, `drzewo.c` | to samo urządzenie, ale kawałki ze skarbca, każdy blok sprawdzony drzewem skrótów | jak obraz; blok niezgodny z drzewem (`KONIEC_OBRAZ`) |
| dysk strefy (blk) | `dane.c`, `dysk.c` | dysk sesji, która pamięta: 4 GiB, z czego system plików zajmuje na początku 2 GiB; odczyt, zapis, `FLUSH`, `DISCARD` (całe kawałki, których gość nie potrzebuje, znikają ze skarbca); sesja, która zapomina, ma 0 sektorów | prośba bez nagłówka, > 4 MiB |
| konsola | `konsola.c` | wiersze gościa do logu (strefa próbna) albo licznik | — |
| losowość | `rng.c` | `getrandom` do 4 KiB na prośbę | — |
| klawiatura, wskaźnik | `wejscie.c` | klawisze, położenie bezwzględne, kółko (`*_HI_RES` — z touchpada bez pełnych ząbków), szczypanie (`EV_MSC`/`MSC_GESTURE`: faza i skala, ADR 0115) | — |
| ekran (gpu) | `gpu.c`, `tlo.c`, `edid.c` | 2D: zasoby ≤ 4096 × 4096 (razem ≤ 96 MiB), obraz z pamięci gościa → okno; EDID z trybem dokładnie w rozmiarze okna; z pośrednikiem grafiki także 3D (niżej) | polecenie krótsze niż jego struktura, brak miejsca na odpowiedź, strumień dłuższy niż polecenie |
| vsock | `vsock.c`, `sterowanie.c`, `polaczenia.c`, `pliki*.c`, `schowek.c`, `udp.c` | port 1 — kanał sterujący, 2 — połączenia przeglądarki, 3 — pliki i schowek, 4 — datagramy rozmów; inny port — RST | zły adres albo typ, przekroczony kredyt, za mały bufor gościa |
| balon | `balon.c`, `strony.c` | zgłaszanie wolnych stron, cel od nadzorcy, statystyki co 5 s (co sekundę, gdy balon się rusza); własny wątek — oddawanie stron nie trzyma obrazu ani dźwięku | strona poza pamięcią, lista dłuższa niż 256, złe statystyki |
| dźwięk (snd) | `dzwiek.c`, `dzwiek_prosby.c`, `dzwiek_mikrofon.c` | strumień wyjścia 48 kHz stereo (S16, S32 albo FLOAT) do pierścienia usługi dźwięku; drugi strumień — mikrofon, tylko z przełącznikiem sesji | prośba bez miejsca na odpowiedź |

Wspólne (`virtq.c`, `mmio.c`, czyste — `test_virtio`, `fuzz_virtq`): deskryptor poza pamięcią, pętla deskryptorów,
tablica pośrednia zagnieżdżona, niepełna albo od urządzenia, które jej nie oferuje, do odczytu po do zapisu, skok indeksu,
kolejka niewyrównana, rejestr pisany nie po 4 bajty — koniec maszyny. Trzy dyski strefy sprawdza jeden kod: `blk_prosba.c` (nagłówek czytany raz, zakres, stan w ostatnim bajcie —
`test_blk`); urządzenie dokłada tylko, skąd bierze i gdzie daje bajty.

Szczegóły dźwięku: transfer wraca do gościa dopiero, gdy jego ostatnia ramka została zagrana (postęp co 1024 ramki,
najwyżej 8192 niezagranych). Ostatni oddany czeka na następny od gościa albo 40 ms od chwili, gdy sterownik zabrał poprzednie
(`dzw_wyjscie_oddac`): sterownik zna pozycję tylko modulo cały bufor i pełne okrążenie wziąłby za „nic nowego”
(`docs/PULAPKI.md`, „Dźwięk strefy po postoju gościa”). Prośby w stanach z virtio 5.14.6.6.1 (`BAD_MSG`, `NOT_SUPP`); bez usługi dźwięku albo karty
urządzenie idzie własnym zegarem, a próbki przepadają.

### Kanał sterujący (vsock port 1, wiersze do 160 znaków)
| Od gościa | Znaczenie |
|---|---|
| „gotowa”, „zamykam” | maszyna wstała / kończy się |
| „etap start”, „etap okno” | program pokaże okno (ekran startu czeka) / pierwsze okno jest |
| „etap pobieranie N”, „etap bez-sieci” | aplikacja ze Sklepu pobiera paczkę producenta / potrzebuje internetu |
| „koniec pamiec\|awaria\|sam”, „kto P K R” | dlaczego program strefy skończył się sam; który, kod, reguła kompozytora |
| „pamiec strona” | jądro gościa zabiło stronę z braku pamięci |
| „liczniki A Z K”, „pomiar” + 12 liczb | pamięć w gościu; droga obrazu (niżej) |
| „dzwiek W M” | wyjście i wejście serwera dźwięku aplikacji ze Sklepu |
| „grafika bez” | aplikacja nie pokazała okna z szybką grafiką — uruchomiona bez niej |
| „pelny 1”, „pelny 0” | okno prosi o pełny ekran / wyszło z niego (najwyżej 4 zmiany na sekundę) |
| „zamykanie gotowe\|sygnal\|po czasie” | jak skończyła się przeglądarka po „zamknij” |

Do gościa: „zamknij”, „pelny 0” (K1 zakończył pełny ekran), „widoczne 0 / 1”, „pokazany N” (który bufor karty jest teraz
na ekranie). Każdy inny wiersz od gościa — tylko licznik.

## Obrazy strefy
- **Obraz bazowy i warstwa** (ADR 0066, kolumna `baza`): `/dev/vda` to obraz bazowy (biblioteki wspólne dla aplikacji
  i nasze programy), `k1-strefa-warstwa` — warstwa aplikacji, `k1-strefa-przegl` — warstwa przeglądarki w strefie aplikacji z linkami; gość składa je overlayfs-em tylko do odczytu. Bazowy i przeglądarki leżą
  w miejscu A/B wydania pod dm-verity, a skrót jest w rdzeniu; nadzorca daje urządzenia jako deskryptory
  (`obraz_strefy.c`, ADR 0050).
- **Warstwa ze Sklepu** (kolumna `zrodlo` = `SKLEP`): kawałki po 1 MiB w skarbcu (`K1_OB_OBRAZ`), pisze je tylko nadzorca.
  VMM dostaje kanał do skarbca (fd 11) i zapieczętowaną **linię obrazu od K1** (fd 12, `k1_obraz_strefy.h`) z podpisanego
  katalogu — nigdy nie wierzy słowu samego obrazu. Przed startem sprawdza całe drzewo skrótów od skrótu głównego
  (`drzewo.c`, układ dm-verity), w trakcie — każdy blok, zanim gość go dostanie. Zły blok: koniec z `KONIEC_OBRAZ`, nadzorca
  usuwa obraz; zablokowany skarbiec to tylko błąd odczytu.
- **Dwa miejsca obrazu**: obok obrazu, z którym aplikacja startuje, skarbiec może trzymać nowy, pobrany w tle. Który czytać,
  wybiera nadzorca linią, którą daje. Pierwszy obraz gościa w oknie (`STREFA_OBRAZ_W_OKNIE`) znaczy, że nowy jest dobry.

## Dysk sesji, która pamięta (ADR 0042 T11, 0097 pkt 8)
- **Gdzie leży**: w skarbcu, w kawałkach po 64 KiB właściciela = profil strefy (`K1_OB_DYSK` + numer), szyfrowany jak
  wszystko inne. Kawałek jeszcze niezapisany VMM czyta z pustego dysku `/rdzen/strefy/dysk.img` (ext4 zrobiony przy
  budowie, 2 GiB), a za jego końcem to zera. Sesje nie widzą swoich dysków, a dysk nigdy nie bierze rezerwy, którą pliki
  zostawiają systemowi.
- **Rośnie sam** (ADR 0131): gdy wolnego jest mało, strefa powiększa system plików o 1 GiB, najwyżej do 4 GiB
  (`strefa-srodek.md`). W skarbcu zajmują miejsce tylko zapisane kawałki.
- **Pamięć podręczna** (`dysk.c`, czysta — `test_dysk_strefy`): 256 kawałków (16 MiB). Zapisany kawałek czeka do `FLUSH`
  gościa albo do chwili, gdy zabraknie miejsca. Do skarbca idą **paczkami po 16**; skarbiec dopisuje je i zatwierdza raz
  (`skarbiec.md`). Gość słyszy „zapisane”, gdy wszystko jest na nośniku.
- **Błąd skarbca** = błąd prośby (`VIRTIO_BLK_S_IOERR`), nigdy inne dane; kawałek, którego nie zapisano, zostaje do
  następnej próby. Na końcu maszyny VMM zapisuje resztę (najwyżej 20 s) i loguje liczby kawałków.
- **Sesje** (`src/nadzorca/strefy_ust.c`, format `sesje.{c,h}`): która sesja pamięta, jak się nazywa, czy ma szybką grafikę
  i mikrofon — w skarbcu (`K1_OB_STREFY`); mówi to pulpitowi, ekranowi i Ustawieniom. Zmiana działa od następnego
  otwarcia. „Wyczyść dane sesji”: skarbiec usuwa wszystkie kawałki (`SKARB_WYCZYSC`). Bez K1-DANE każda sesja zapomina.

## Okno (`okno.c`, `ekran_startu.c`, `okno_bufor.c`)
- Klient ekranu z rolą `STREFA`, jedno okno — od razu w rozmiarze, jaki miała sesja (`OKNO_SESJI` z powitaniem), a przy pierwszym
  otwarciu ≤ 1024 × 720 pikseli interfejsu. Ramkę, przyciski i zmianę
  rozmiaru rysuje i prowadzi tylko ekran (`ekran.md`); strefa nie ma komunikatu, którym zmieniłaby swój rozmiar.
- **Ekran startu** (`ekran_startu.c`, samo rysowanie; podgląd na hoście: `podglad_startu`): znak aplikacji z krążącym pierścieniem,
  nazwa, „Uruchamianie · <sesja>”; dla aplikacji ze Sklepu też „Pobieranie: N %”. Co klatkę rysuje się tylko pierścień. Przed
  pierwszym obrazem gościa VMM mówi `OKNO_ZMIANA` i ekran startu płynnie w niego przechodzi. Zostaje do „etap okno”, a u gościa, który nie zapowiedział okna — do pierwszego obrazu; najwyżej 5 min.
- **Obraz**: 2D — zmienione prostokąty kopiowane do wolnej połówki powierzchni; z szybką grafiką bufor karty idzie do
  ekranu bez kopii (`STREFA_BUFOR` raz, `STREFA_OBRAZ` co klatkę).
- **Wejście**: klawisze tylko przy fokusie, utrata fokusu puszcza wszystko; przewijanie idzie do okna pod kursorem.
- **Zmiana rozmiaru** (`ROZMIAR` od ekranu): nowa powierzchnia dokładnie tego rozmiaru, a gość dostaje nowy tryb przez EDID
  i zdarzenie wyświetlacza. **Pełny ekran**: gość tylko prosi (`PELNY_EKRAN`), decyduje ekran.
- **Okno, którego nie widać** (`WIDOCZNOSC`): zminimalizowane albo całe zakryte — gość słyszy „widoczne 0” i przestaje
  rysować klatki; dźwięk, sieć i strony pracują dalej (ADR 0096).
- **Odświeżanie**: tryb w EDID ma odświeżanie ekranu K1 albo niższe z planu zasilania; zmienia się w trakcie pracy.

## Szybka grafika i filmy kartą — strona VMM-a
Cała droga, wybór karty i awarie: [`szybka-grafika.md`](szybka-grafika.md). Tu — co robi VMM.
- **Start** (`gpu_lacze.c`): sesja z przełącznikiem dostaje na fd 10 kanał do swojego pośrednika (`posrednik.md`). Po jego
  pierwszym słowie (`POSR_UMIE`, na Radeonie jeszcze `POSR_CECHY`) VMM daje mu okno strumieni (memfd 4 MiB z pieczęciami)
  i dopiero wtedy pokazuje gościowi kartę 3D: cechy `VIRGL`, `RESOURCE_BLOB`, `CONTEXT_INIT`, zbiór możliwości `DRM`,
  kolejkę 512 miejsc i obszar 5 GiB na bufory karty (od 32 GiB adresów gościa albo nad jego pamięcią). Pośrednik mówi
  „nie” albo milczy 10 s — strefa rysuje procesorem.
- **Polecenia** (`gpu_most.c`, czyste — `test_gpu_most`, `fuzz_gpu_most`): najwyżej 16 kontekstów gościa, zasoby tylko
  z pamięci karty (≤ 512 MiB), mapowanie wyłącznie w obszarze, nigdy wykonywalne i nigdy na innym (`gpu_mapy.c` — jedno
  miejsce pamięci KVM, ADR 0088); `SUBMIT_3D` ≤ 1 MiB idzie potokiem do pośrednika; odpowiedź po jego wyniku,
  a z płotem dopiero, gdy karta skończy. `SET_SCANOUT_BLOB`: bufor karty jako obraz okna.
- **Potok próśb** (`gpu_potok.c` — czysty, `test_gpu_potok`; `gpu_kanal.c`): następny strumień idzie bez czekania na wynik
  poprzedniego — do 64 naraz, każdy ma swoje miejsce w oknie do czasu wyniku. Polecenia, które potrzebują skutku
  wcześniejszych (koniec kontekstu, mapowanie, obraz), czekają na pusty potok.
- **Wątek mostu**: 3D idzie bez zamka maszyny; pełne gniazdo do pośrednika to czekanie (do 10 s, czytając odpowiedzi),
  nie koniec.
- **Koniec pośrednika** (awaria, zawieszenie karty): polecenia dostają błąd, płoty „gotowe”, mapowania zostają — program
  strefy rysuje dalej procesorem, strefa i K1 żyją.
- **Czym naprawdę rysuje sesja** (`rysowanie.c`, `test_rysowanie`): po każdym pomiarze VMM mówi nadzorcy, ile pracy poszło
  do karty (`STREFA_KARTA` → Zasoby), a gdy sesja z szybką grafiką rysuje procesorem — raz mówi dlaczego
  (`STREFA_PROCESOR` → okienko pulpitu).
- **Filmy, karty Intela** (`gpu_filmy.c`, `filmy_lacze.c`): drugi zbiór możliwości `K1_FILMY` w tym samym urządzeniu;
  polecenie to jedna struktura 32 B, klatka trafia do bufora karty strefy, a dekoder (`filmy.md`) rusza przy pierwszym
  filmie. **Radeon**: bez drugiego zbioru — gość dostaje `k1.filmy=2` i rozpakowuje przez ten sam most (ADR 0093).

## Pomiary w logu (same liczby)
- **Liczniki** co 5 s: `liczniki: gość — dostępna A MiB, zram Z MiB, zabite K; pamięć w K1 W MiB, oddane O MiB, balon B
  MiB; grafika: zasoby N, M MiB; połączenia P; vsock czeka Q, odrzucone R`.
- **Droga obrazu** co 10 s, gdy coś się rysuje (`pomiar.c`): `pomiar strefy …` (czekanie na kartę, kopia, scena, wysłanie,
  klatki bez sceny, bufory karty i pamięci) i `pomiar VMM …` (przeniesienie, kopia, czekanie na ekran, most, od wejścia do
  obrazu, rodzaje mapowań). Jak mierzyć na laptopie: `docs/TESTY.md`.
- **Na końcu maszyny**: przerwania wysłane i zbędne, kawałki dysku wczytane i zapisane, polecenia 3D, połączenia.

## Strefa pobierania (ADR 0046)
Jedyny wiersz bez okna: fd 3 to `/dev/null`, a gość nie widzi ekranu, klawiatury ani wskaźnika. Dostaje w argumencie, co
pobrać (`linia_cel_dobry`: a–z, 0–9, `.`, `-`, `/`, bez `..`), pobiera to curl-em i oddaje przez gniazdo
`K1_STREFA_POBRANE` programowi zapisującemu, ze **stopką** z czasem serwera (`k1_stopka.h`). Łącznik tej strefy wpuszcza
tylko nazwy z `K1_HOSTY_POBIERANIA` na porcie 443. Cała droga: [`aktualizacja.md`](aktualizacja.md).

## Testy
| Test | Co sprawdza |
|---|---|
| `test_virtio`, `fuzz_virtq` | łańcuchy, pierścienie, rejestry, cechy, kiedy przerwanie; wrogie łańcuchy (poza pamięcią, pętle, pośrednie, skok indeksu) |
| `test_blk`, `test_blk_watki` | prośba dysku: nagłówek, zakres, zapis do obrazu, za długi odczyt; cztery wątki na raz z resetem urządzenia |
| `test_dysk_strefy` | pamięć podręczna i paczki dysku: losowe zapisy, `FLUSH`, błędy źródła, pełna pamięć |
| `test_strefa_start` | strona zerowa, e820, tablice stron, GDT, tablica MP; złe jądra i pamięci |
| `test_balon`, `fuzz_balon`, `test_pamiec_stref`, `test_pamiec_przebieg` | listy stron, bloki, statystyki, górna granica, podział pamięci między kilka stref |
| `test_tlo`, `test_edid`, `test_sygnal`, `test_sesje`, `test_obraz_strefy` | obraz z pamięci gościa, EDID, wiersz sygnału, format sesji, linia i miejsce obrazu |
| `test_gpu_most`, `fuzz_gpu_most`, `test_rysowanie` | polecenia 3D i filmów, mapowania; czym rysuje sesja |
| `test_virtio_dzwiek`, `fuzz_virtio_dzwiek` | prośby karty dźwiękowej gościa |
| `test_lacznik`, `test_lacze_lacznika`, `fuzz_lacznik`, `fuzz_vsock` | SOCKS5, DNS, cała droga pakietu (`raptor-bridge.md`) |
| `test_pliki_strefy`, `fuzz_pliki_strefy` | ramki portu plików |
| `test_komunikat` | komunikaty stref pole po polu |
| `t_kvm`, `t_strefa_klatka`, `t_proby`, `t_skarb_strefy` (w systemie) | `/dev/kvm` tylko dla roota, klatka VMM-a (deskryptory, wątki, pamięć), zabronione wywołania, dysk jednej sesji niewidoczny dla innej |
| `scripts/test-strefa.sh` | okno w ramce, wejście, rozmiar, zamykanie, złośliwi goście, balon, szybka grafika z silnikiem testowym, zmieniony obraz przeglądarki, komputer bez wirtualizacji |
| `scripts/test-sklep.sh`, `test-discord.sh`, `test-pobrane.sh`, `test-most.sh`, `test-dzwiek.sh` | aplikacje ze Sklepu, Discord, pliki i schowek, sieć, dźwięk |

Strefa próbna i jej tryby (uczciwe i złośliwe) — [`strefa-srodek.md`](strefa-srodek.md), „Gość próbny”.
