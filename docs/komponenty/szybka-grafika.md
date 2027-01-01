# Szybka grafika i filmy kartą — cała droga (przewodnik)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE; PRZETESTOWANE na hoście i w QEMU z silnikiem testowym (CI nie ma karty Intela ani Radeona); prawdziwe karty sprawdza właściciel (IdeaPad — Intel, Zephyrus — Radeon; X230 szybkiej grafiki nie ma) |
| **Czym jest ten dokument** | przewodnik po całości: od programu w strefie do płaszczyzny ekranu. Szczegóły każdej części: [`posrednik.md`](posrednik.md) (pośrednik grafiki), [`strefa.md`](strefa.md) (urządzenie w VMM-ie), [`strefa-srodek.md`](strefa-srodek.md) (Mesa, kompozytor, sterownik filmów), [`filmy.md`](filmy.md) (dekoder filmów), [`ekran.md`](ekran.md) (warstwa karty) |
| **Decyzje** | ADR 0049 (most native context, dekoder filmów, pośrednik), ADR 0051 (bufor karty jako obraz okna, warstwa karty), ADR 0063 (filmy kartą w strefie), ADR 0079 (karty AMD), ADR 0080 (karta ekranu dla stref, węzeł render dla programu sesji, warstwa na amdgpu), ADR 0088 (mapowania, płoty, rytm klatek), ADR 0093 (filmy kartą AMD, przegląd całej drogi), ADR 0097 (lista wywołań karty), ADR 0126 (rodziny kart w jednej tabeli) |
| **Ryzyka** | `docs/RYZYKA.md` R100 (i915 w zasięgu strefy), R128 (amdgpu w zasięgu strefy), R135 (silniki wideo Radeona) |

## Po co i dlaczego tak
Przeglądarka i aplikacje ze Sklepu działają w strefach — mikro-maszynach bez dostępu do sprzętu. Bez karty graficznej
każda klatka strony, WebGL i każdy film liczy procesor. Szybka grafika daje strefie moc karty, **nie dając jej karty**:

- w strefie działa zwykły sterownik karty z Mesy (iris dla Intela, radeonsi dla Radeona) w trybie „virtio” — sam
  przygotowuje pracę dla karty (bufory, paczki poleceń, shadery), tak jak na zwykłym Linuksie;
- przez virtio-gpu do K1 idą tylko **proste prośby** o działania na karcie: utwórz bufor, zmapuj go, wykonaj paczkę
  pracy, powiedz, kiedy skończona (most „native context”);
- w K1 każdą prośbę sprawdza pole po polu mały proces w klatce — **pośrednik grafiki** strefy — i dopiero wtedy przekazuje
  ją sterownikowi karty w jądrze K1. Od pracy innych stref i ekranu oddziela ją sama karta (osobna przestrzeń adresów
  karty dla każdego klienta).

Odrzucone drogi (ADR 0049 pkt 7): most na poleceniach rysowania (virgl, Venus) — K1 musiałby rozumieć cały język grafiki
(OpenGL, Vulkan); oddanie karty strefie (VFIO) — laptop ma jedną kartę, a obraz musi zostać u `ekranu`. Wzorem (nie
biblioteką) jest virglrenderer 1.3.0: układ próśb jest bajt w bajt jego, bo pisze je Mesa, a K1 przepuszcza **mniej** niż on.

## Cała droga w jednym obrazku
```
 STREFA (obcy kod)                       K1 — VMM strefy (UID 300+nr)         K1 — pośrednik (500+nr)     jądro K1
 ─────────────────                       ────────────────────────────         ───────────────────────     ────────
 Firefox / Discord                                                                                        i915 /
   └ Mesa iris / radeonsi (virtio)                                                                        amdgpu
       └ /dev/dri/renderD128 (jądro strefy, virtio-gpu)
            │ CONTEXT_INIT (capset DRM), RESOURCE_CREATE_BLOB, MAP_BLOB, SUBMIT_3D (+płot)
            ▼
         kolejka virtio-gpu  ───────────►  gpu.c / gpu_most.c (sprawdza polecenia 3D)
                                           gpu_lacze.c, gpu_kanal.c (potok, fd 10)  ── POSR_* ──► main.c, prosby.c ──► ioctl DRM
                                           gpu_mapy.c (bufory karty jako pamięć KVM,  ◄── dma-buf ──  (i915.c / amdgpu.c)    
                                                      nigdy wykonywalnie)          ◄── POSR_PLOT_GOTOWY ── plot.c (sync_file)
 kompozytor strefy (Wayland)
   dmabuf.c ← bufor karty od Firefoksa
   bezposredni.c + gosc/kms.c: SET_SCANOUT_BLOB ──► okno_bufor.c ── STREFA_BUFOR / STREFA_OBRAZ ──► ekran: strefa_bufor.c
                                                                                                    warstwa.c (płaszczyzna
                                                                                                    karty, bez kopii)
 sterownik VA strefy (gosc/va) ── kontekst filmów (capset K1_FILMY) ──► gpu_filmy.c, filmy_lacze.c ──► dekoder filmów
                                                                                                       (400+nr, i915)
```

## Części po kolei

### 1. Strefa: Mesa, kompozytor, przeglądarka
- **Mesa** (`scripts/zbuduj-mese.sh`, sumy źródeł `src/zewnetrzne/mesa/zrodla.txt`; Mesa 26.2.6 bez LLVM): iris
  z `intel-virtio-experimental`, radeonsi z `amdgpu-virtio` (libdrm_amdgpu 2.4.134 statycznie). Leży w obrazie bazowym
  stref — dostaje ją każda strefa, ale działa tylko z kanałem do pośrednika. **Nasze łatki** (`src/zewnetrzne/mesa/latki/`,
  opis każdej w `docs/ZALEZNOSCI.md`): 01 — tryb mapowania i915 przed mapowaniem; 02 — radeonsi zna modyfikatory buforów,
  choć wyświetlacz strefy ich nie ma (bez tego nie powstaje bufor okna); 03 — nieudany przydział bufora okna to
  `EGL_BAD_ALLOC`, a nie pusty wskaźnik; 04 — amdgpu przekazuje jądru strefy uchwyty buforów współdzielonych, żeby płot
  pracy wpiął się w bufor (niejawna synchronizacja dla `PAGE_FLIP` i `VIRTGPU_WAIT`).
- **Węzeł render dla programu sesji** (ADR 0080 pkt 1): jądro strefy nie ma udev i daje węzły `/dev/dri/*` tylko
  rootowi. Przy szybkiej grafice (`k1.grafika=1` w linii gościa) `gosc` oddaje `/dev/dri/renderD*` użytkownikowi sesji
  (`sesja_karta_dla_uzytkownika`, `src/strefa/gosc/sesja.c`); `card0` zostaje kompozytora.
- **Firefox** (`src/strefa/gosc/przegladarka.c`): `user.js` pisany przy każdym starcie, w obie strony. Z szybką grafiką:
  WebRender na karcie, `gfx.webrender.all`, `gfx.canvas.accelerated` (+ `.force-enabled`), `webgl.force-enabled` — strefa
  nie ma szyny PCI, więc lista blokad Firefoksa nie widzi karty i bez wymuszenia trzymałaby rysowanie na procesorze.
  Z filmami kartą (`k1.filmy=1`): dekodowanie VA-API włączone, VP9 i AV1 w MSE wyłączone (strony wysyłają H.264).
  Z kartą AMD (`k1.filmy=2`): `LIBVA_DRIVER_NAME=radeonsi`, VA-API włączone, VP9 i AV1 zostają (ADR 0093).
- **Kompozytor strefy** (`src/strefa/kompozytor/`):
  - przyjmuje bufory karty przez `zwp_linux_dmabuf_v1` w wersji 4 (`dmabuf.c`; liniowe XRGB8888 i ARGB8888, tylko
    z `K1_GRAFIKA=1`) i ich nie kopiuje (`zawartosc.c` — scena czyta bufor na miejscu, ładowaniem strumieniowym);
  - na kartę (`VIRTGPU_WAIT`) czeka dopiero, gdy procesor ma czytać bufor; mapuje go też dopiero wtedy;
  - gdy na wierzchu jest bufor na cały wyświetlacz, sceny nie składa wcale (`bezposredni.c`): bufor przeglądarki staje się
    wyświetlaczem gościa (`gosc/kms.c`, `PAGE_FLIP` ze zdarzeniem; jądro strefy wysyła `SET_SCANOUT_BLOB`);
  - bufor, który był wyświetlaczem, wraca do programu dopiero, gdy ekran K1 potwierdzi nowszy („pokazany N” od VMM-a);
  - rytm klatek to odświeżanie ekranu K1 z EDID (30…240 Hz), odmierzane w mikrosekundach; `wl_callback.done` idzie po
    zakończeniu `PAGE_FLIP`.

### 2. VMM strefy: urządzenie virtio-gpu z mostem
- **Start** (`src/strefa/gpu_lacze.c`): VMM dostaje od nadzorcy kanał do pośrednika na **fd 10**. Pierwsze słowo
  pośrednika `POSR_UMIE` (rodzina karty, numer karty PCI, rewizja, wersja sterownika), a gdy rodzina ma własne liczby dla
  Mesy — zaraz potem `POSR_CECHY` (amdgpu: `address32_hi`). Capset składa z nich `gpu_capset.c`. Dopiero wtedy urządzenie ogłasza cechy `VIRGL`, `RESOURCE_BLOB`, `CONTEXT_INIT`, zbiór możliwości
  DRM (capset 6, 592 bajty jak `virgl_renderer_capset_drm`) i **okno karty**: 5 GiB adresów gościa od 32 GiB albo tuż nad
  jego pamięcią (`most_okno_baza`) — 4 GiB na bufory (`K1_POSR_PAMIEC_MAKS`) i 1 GiB na pamięci wspólne. Pośrednik mówi
  „nie” albo milczy 10 s — urządzenie zostaje 2D, a strefa rysuje procesorem.
- **Polecenia 3D** (`src/strefa/gpu_most.c`, czyste — `test_gpu_most`, `fuzz_gpu_most`): konteksty z capsetem DRM
  (najwyżej `K1_POSR_GOSCIE` = 16 — każdy proces strefy z otwartą kartą to jeden), zasoby blob tylko z pamięci karty
  (≤ 512 MiB, całe strony; blob 0 = pamięć wspólna mostu kontekstu, 4 KiB…1 MiB), `MAP_BLOB` (tylko w obszarze, nigdy na
  innym mapowaniu), `SUBMIT_3D` (strumień ≤ 1 MiB do swojego miejsca w oknie pośrednika), `UNMAP`, `UNREF`. Polecenia 3D virgl — błąd.
  Kolejka sterująca virtio-gpu ma głębokość 512 (`VQ_GPU_MAKS`).
- **Mapowania** (`src/strefa/gpu_mapy.c`, ADR 0088): obszar to jedna rezerwa niedostępnej pamięci (`PROT_NONE`) i jedno
  miejsce pamięci KVM na całe życie maszyny (`MOST_SLOT_OKNA`). Bufor karty przychodzi od pośrednika jako dma-buf
  (`POSR_BUFOR`) i jest mapowany `MAP_FIXED` w swoim miejscu rezerwy — do odczytu i zapisu, **nigdy wykonywalnie**
  (niezmiennik 1); odmapowanie oddaje miejsce rezerwie. KVM zrzuca wtedy tylko strony tego bufora,
  a nie tablice stron całego gościa. Gość, który sięgnie do miejsca
  bez bufora — koniec strefy (`KVM_RUN` → `EFAULT`). Najwyżej 2048 mapowań naraz (`MOST_MAPY_MAKS`).
- **Wątek mostu**: kolejkę sterującą virtio-gpu obsługuje osobny wątek — płot może czekać na kartę, a procesor gościa
  nie może stać. Odpowiedzi idą nie po kolei (virtio na to pozwala): `SUBMIT_3D` z płotem przekazuje numer płotu
  i osi od razu w komunikacie `K1_KOM_POSR_PROSBY` (bez osobnego `K1_KOM_POSR_PLOT`) i dostaje odpowiedź dopiero po
  `POSR_PLOT_GOTOWY`.
- **Potok próśb** (ADR 0099; `gpu_potok.c`, `gpu_kanal.c`): VMM nie czeka na wynik strumienia, zanim wyśle następny — do 64
  strumieni i 4 MiB w drodze. Każdy leży w oknie w swoim miejscu (pole `e` w `POSR_PROSBY`), aż przyjdzie jego `POSR_WYNIK`;
  wyniki przychodzą po kolei. Zwolnienie zasobu i nowy bufor idą tym samym potokiem, za strumieniami. Dzięki temu pośrednik
  przygotowuje następną klatkę, gdy karta rysuje poprzednią. Pośrednik, który milczy 10 s przy najstarszej prośbie, kończy
  szybką grafikę tej strefy.
- Gdy nie ma nic do wysłania, wątek śpi w `poll(..., -1)` bez okresowych wybudzeń. Pełne gniazdo
  do pośrednika to nie koniec mostu: wątek czeka do 10 s i w tym czasie czyta odpowiedzi (`do_posrednika`).
- **Obraz okna** (`src/strefa/okno_bufor.c`, ADR 0051): `SET_SCANOUT_BLOB` sprawdzony pole po polu (bufor tej strefy,
  XRGB8888/ARGB8888, jedna płaszczyzna, cały obraz w buforze, nie większy niż okno). VMM nic nie kopiuje: daje dma-buf
  ekranowi K1 raz (`STREFA_BUFOR`, numery 1…`K1_STREFA_BUFORY` = 6) i co klatkę mówi, który pokazać (`STREFA_OBRAZ`).
  `SET_SCANOUT` zwykłego zasobu 2D wraca do kopii przez procesor (droga 2D, `GPU_PAMIEC` 96 MiB).

### 3. Pośrednik grafiki (`src/posrednik/`, opis: `docs/komponenty/posrednik.md`)
- Jeden na strefę, UID 500 + numer strefy, własna cgroup; uruchamiany razem z VMM-em sesji z włączonym przełącznikiem,
  kończy się z nim. Bez `open`, `memfd_create`, `socket`; seccomp: tylko numery `ioctl` rodziny jego karty
  i trzy wspólne. Węzeł render otwiera mu nadzorca.
- Strumień próśb z okna (memfd 4 MiB z pieczęciami, `K1_POSR_OKNO`) **najpierw kopiuje**, potem sprawdza
  (`k1_posr_sprawdz` — nagłówek, wspólny; pola — `src/wspolne/k1_posr_<sterownik>.c`), potem wykonuje. Żadnego wskaźnika gościa nie używa: każdy wskaźnik dla jądra buduje sam z pól, które przeszły sprawdzenie.
- Przepuszcza mniej niż virglrenderer: bez relokacji, płotów i wskaźników gościa, `SECURE`, liczników wydajności,
  parametrów spoza listy; kontekst zawsze do zablokowania (`BANNABLE`). Odmowa K1 wraca do gościa jak odmowa jądra
  (`EINVAL`) — Mesa czeka na każdą prośbę z odpowiedzią, więc cisza zawiesiłaby program.
- Rodzina karty — `struct rodzina` (`posrednik.h`), plik nazwany jak sterownik: `i915.c`, `amdgpu.c` + `amdgpu_cs.c` (każdy
  kontekst gościa z własnym plikiem węzła render — fd 5–20 — czyli własną przestrzenią adresów karty). W `amdgpu.c`
  nowy bufor (`GEM_NEW`) powstaje od razu na pliku kontekstu gościa — bez podwójnego eksportu/importu PRIME;
  eksport dma-buf odbywa się leniwie dopiero na żądanie `POSR_BUFOR` (bufor do mapowania albo skanowania).
- **Płoty** (`plot.c`): każda paczka pracy daje sync_file; pośrednik trzyma ostatni na każdej osi, odpowiada
  `POSR_PLOT_GOTOWY` w kolejności pytań danej osi (jądro gościa bierze odpowiedź za wszystkie wcześniejsze), najwyżej
  `K1_POSR_PLOTY_MAKS` = 256 pytań naraz (ponad to czeka na najstarszy). Sprawdzenie zawieszenia karty (`winny`)
  odbywa się najwyżej raz na sekundę (albo natychmiast przy błędzie płotu), bez dodatkowego ioctl dla każdej klatki.
- **Kolejka do klienta** (`wysylka.c`, 1024 miejsca): komunikat, którego gniazdo nie przyjęło, czeka — nic nie ginie
  (zgubiony `POSR_PLOT_GOTOWY` zostawiał Mesę czekającą bez końca).
- **Pamięć**: wszystkie bufory strefy razem najwyżej ćwierć pamięci komputera (`k1_posr_pamiec`, 768 MiB–4 GiB), liczone
  przed utworzeniem bufora.

### 4. Nadzorca: która karta, kto dostaje węzeł
- **Pytanie przy starcie** (`src/nadzorca/posrednik.c`): kilka sekund po pulpicie nadzorca uruchamia pośrednika bez
  strefy (UID 110), ten sprawdza kartę (rodzina: `karta` — na Intelu pełne PPGTT, izolacja kontekstów, przypięte adresy,
  płoty wyjścia) i kończy się z odpowiedzią „umie / nie umie”. Po „nie umie” nadzorca pyta następną kartę laptopa, a gdy
  żadnej nie ma — zostaje powód pierwszej. Karta znanego producenta, dla której nie ma mostu, to powód `K1_POSR_NIE_MOST`.
  Wynik idzie do Ustawień (`POSR_KARTA`). Sesja otwierana
  przed odpowiedzią czeka na nią do 10 s (pytanie idzie wtedy od razu) — nie dostaje „bez karty” na całe życie.
- **Wybór karty** (`src/nadzorca/karta.c`, czysta reguła `k1_karta_grafiki` w `src/wspolne/k1_karty.c`, tabela
  `K1_RODZINY_KART`; ADR 0080): najpierw karta, do której podłączony jest ekran — jej bufor trafia na warstwę karty bez
  kopii przez PCIe; potem silniejsza rodzina, więcej własnej pamięci, niższy numer. Na Zephyrusie strefy rysują więc
  Radeonem 680M (z ekranem), nie RX 6700S; przełącznik BIOS-u „tylko karta osobna” daje ekran i strefy RX 6700S.
  Przy dwóch kartach bez widocznego ekranu laptopa (stan złączy jeszcze nieznany) kartą ekranu jest **karta
  startu** — ta, na której firmware pokazał obraz (adres obrazu z `/sys/kernel/boot_params/data` w oknie pamięci karty;
  `k1_obraz_startu`, `k1_okno_obejmuje`). Nadzorca zapisuje w logu dla każdej sesji „strefa N: szybka grafika na
  renderD… (rodzina, karta ekranu …)”; gdy karta szybkiej grafiki zmieni się po pytaniu przy starcie (druga karta
  doszła później), pyta od nowa zamiast dawać sesji niesprawdzoną kartę.
- **Druga karta wyłączona** (`CONFIG_HOTPLUG_PCI_PCIE`, `docs/komponenty/jadro.md`): nieużywany Radeon
  RX 6700S zasypia w BOCO (wyłączone zasilanie, log jądra „Using BOCO for runtime pm”), a nie tylko w BACO.
- **Kto ma węzeł render** (niezmiennik 7): tylko dekoder filmów (karty z `K1_DROGA_DEKODER`) i pośrednik grafiki — nigdy ekran,
  aplikacja ani VMM. Węzeł `card` (obraz, DRM master) ma tylko `ekran`.
- **Pamięć** (`src/nadzorca/strefy_balon.c`): VMM z pośrednikiem dostaje limit większy o pamięć karty strefy (zmapowane
  bufory liczą się do jego cgroup), rozdzielacz dolicza pamięć pośrednika do strefy; przy braku pamięci jądro zabija
  pośrednika strefy przed usługą K1.
- **Zasoby** (`src/nadzorca/karta_pomiar.c`): „Karta graficzna” mierzy kartę szybkiej grafiki (bez niej — kartę ekranu)
  i pomija odczyty urządzeń, których `runtime_status` to `suspended`, żeby nie budzić uśpionej drugiej karty.

### 5. Ekran K1: obraz okna z bufora karty
- `src/ekran/strefa_bufor.c`: bufor tylko od VMM-a tej strefy (rola `STREFA`), rozmiar i położenie obrazu sprawdzone
  (`lseek` na dma-buf), mapowany tylko do odczytu i tylko część z obrazem.
- `src/ekran/warstwa.c` (**warstwa karty**): obraz okna strefy idzie na osobną płaszczyznę karty — bez żadnej kopii.
  Które sterowniki ją mają — kolumna w `K1_RODZINY_KART`. Nowy bufor na warstwie najpierw próbą (`TEST_ONLY`);
  bufor, którego karta nie przyjmie, składa procesor; zatwierdzenie odrzucone w biegu wyłącza warstwę na dobre (log raz).
  Okno na warstwie karty dostaje `K1_KOM_RAMKA` dopiero po zakończeniu atomowego przełączenia płaszczyzn
  (`DRM_EVENT_FLIP_COMPLETE`, `ramki_po_flipie`).
  Warstwa pokazuje **pas warstwy** (czyste `src/ekran/pas_warstwy.c`, `test_pas_warstwy`): najdłuższy ciąg
  wierszy obrazu, nad którym nic nie leży, jeśli to co najmniej połowa obrazu (`SRC_Y`/`CRTC_Y` płaszczyzny);
  okno zmaksymalizowane kończy się na widocznej krawędzi dolnego paska (z pominięciem przezroczystego marginesu
  `K1_PANEL_MARGINES`), więc w całości (100% wierszy) trafia na warstwę karty bez żadnego czytania przez procesor.
  Gdy w danej klatce zmienił się wyłącznie obraz okna na warstwie karty (a nie pulpit ani inne okna), `scena.c`
  pomija przełączanie płaszczyzny głównej i aktualizuje samą płaszczyznę warstwy. Log:
  „okno N na warstwie karty (…; pas: X z Y wierszy)”.
- Składanie procesorem na amdgpu (`strefa_bufor.c`, `odczyt.c`): bez `DMA_BUF_IOCTL_SYNC`, przy którym amdgpu przenosi
  bufor z VRAM do GTT co klatkę; ekran czeka `poll` na koniec rysowania i czyta ładowaniem
  strumieniowym (`odczyt_strumieniem`, także przy próbkowaniu koloru paska tytułu w `strefy_kolor.c`). Ile klatek idzie
  warstwą, a ile procesorem — linia „pomiar okien stref” w logu ekranu (co 10 s, tylko przy aktywnych zmianach).
- Ramka okna (`src/ekran/strefy.c`) jest zawsze rysowana przez K1 poza prostokątem strefy; mały znak układu scalonego
  za nazwą sesji mówi, że strefa działa z pośrednikiem (`STREFY_GRAFIKA`).
- Kursor zostaje na swojej płaszczyźnie; ekran nigdy nie zleca karcie pracy.

### 6. Filmy kartą (ADR 0063, opis: `docs/komponenty/filmy.md`, `docs/komponenty/strefa.md`)
- Firefox rozpakowuje H.264 przez VA-API; w strefie libva ładuje nasz sterownik `virtio_gpu_drv_video.so`
  (`src/strefa/gosc/va/`) — nie mówi on z kartą, tylko wysyła prośby `k1_filmy` przez **kontekst filmów** urządzenia
  virtio-gpu (drugi capset, `K1_FILMY` = 20; najwyżej `K1_KF_KONTEKSTY` = 4).
- VMM (`gpu_filmy.c`, `filmy_lacze.c`) sprawdza polecenia pole po polu i przy pierwszym filmie prosi nadzorcę o **dekoder
  filmów strefy** (UID 400 + nr, `src/filmy/`, libva + i965 statycznie, tylko karty i915). Klatki NV12 trafiają prosto do
  bufora karty strefy (z pośrednika), więc film nie przechodzi przez procesor.
- **Na Radeonie (ADR 0093)** filmy nie idą przez dekoder filmów K1: sterownik VA radeonsi z naszej Mesy
  (`radeonsi_drv_video.so`, `-Dgallium-va=enabled`; H.264, H.265, VP9, AV1) wysyła paczki pracy na silniki wideo karty
  (VCN) **tym samym mostem native context** co rysowanie — pośrednik przepuszcza w kawałku IB silniki z tabeli
  `K1_POSR_AMD_IP_DOZWOLONE` (GFX, obliczenia, SDMA, `VCN_DEC`, `VCN_ENC`; nigdy UVD/VCE z adresami fizycznymi). VMM daje
  gościowi `k1.filmy=2` (`gpu_lacze_droga_filmow`), przeglądarka — `LIBVA_DRIVER_NAME=radeonsi`.
- Nowsze karty Intela (od ok. 10. generacji) — filmy procesorem (i965 ich nie zna; ADR 0093 U2, „Później”).

## Rodziny kart
Wszystko, co K1 wie o karcie, stoi w jednym wierszu tabeli `K1_RODZINY_KART` (`src/wspolne/k1_rodziny_kart.h`, ADR 0126).
Reszta systemu pyta tabelę i nie zna nazw sterowników (pilnuje `scripts/sprawdz-karty.py`).

| Sterownik | Karty | Most | Filmy | Uwagi |
|---|---|---|---|---|
| `i915` | Intel od ok. 9. generacji (Skylake) do Meteor / Arrow Lake | jest | dekoder filmów K1 (i965, do ok. 9. generacji), nowsze procesorem | jeden plik karty na strefę; starsze (X230) nie oddzielają stref |
| `amdgpu` | Radeon od GCN 3, także w procesorach Ryzen | jest | silniki wideo karty przez most | osobny plik karty na każdy program strefy; bufory czytane bez `DMA_BUF_IOCTL_SYNC` |
| `xe` | Intel od Lunar Lake, Arc Battlemage | nie ma — brak w Mesie | procesor | sam obraz K1; strefy rysuje procesor |
| `nouveau` | NVIDIA do RTX 30 | nie ma — brak w Mesie | procesor | sam obraz K1, bez plików producenta; nowsze zostają na obrazie z UEFI |
| `radeon` | Radeon sprzed GCN (R100 – HD 6000, układy A z lat 2011–2013) | nie ma — brak w Mesie | procesor | sam obraz K1 |

Sterownik bez mostu dostaje tylko karta, na której jest ekran startowy (sysfs `boot_vga`): na drugiej karcie laptopa K1 nic by nie
narysował, a jej budzenie to miejsce, w którym te sterowniki się zawieszają (`k1_moduly_dopasuj`, ADR 0138).

### Jak dodać nową rodzinę kart
**Nowa karta rodziny z mostem** nie wymaga zmian w kodzie: zna ją sterownik jądra i Mesa. Potrzebuje najwyżej plików producenta
(`jadro/oprogramowanie-kart.txt`) i nazwy w Zasobach (`src/aplikacje/zasoby/modele.c`).

**Nowy sterownik:** `python3 -I scripts/sprawdz-karty.py --plan <sterownik>` wypisuje, czego brakuje i gdzie to dopisać. Po kolei:
1. Most musi istnieć w Mesie (typ `VIRTGPU_DRM_CONTEXT_*`, sterownik „virtio”) — sprawdzić w źródłach i włączyć w `scripts/zbuduj-mese.sh`.
2. Sterownik jądra w `jadro/k1.config` i pliki producenta.
3. Format próśb i ich sprawdzanie: `src/wspolne/k1_posr_<sterownik>.{h,c}` (układ bajt w bajt z virglrenderera, `_Static_assert`, białe
   listy) — tabela próśb i funkcja pól dla `k1_posr_sprawdz`; test i fuzzing.
4. Plik rodziny `src/posrednik/<sterownik>.c` z `struct rodzina` (czego się od niej oczekuje, mówi komentarz w `posrednik.h`).
5. Lista wywołań `K1_IOCTLE_POSR_<NAZWA>` (`src/nadzorca/ioctle_karty.h`) i część capsetu `czesc_<NAZWA>` (`src/strefa/gpu_capset.c`).
6. Prośby rodziny i jej udawana karta w teście kontraktu (`testy/host/test_rodziny_kart.c`, `karta_falszywa.h`).
7. `BEZ` → `MOST` w wierszu tabeli. Bez którejkolwiek części program się nie zbuduje albo skrypt zgłosi brak.
8. ADR i ryzyko w `docs/RYZYKA.md` (nowy sterownik w zasięgu strefy); punkt „do sprawdzenia na sprzęcie” w `docs/DO_ZROBIENIA.txt`.

## Przełącznik i ustawienia
- **„Szybka grafika i filmy”** — przy każdej sesji przeglądarki (Ustawienia → Przeglądarka, `przegladarka.c`) i każdej
  aplikacji ze Sklepu (Ustawienia → Aplikacje → „Ze Sklepu”, `aplikacje_sklep.c`), tylko gdy pytanie przy starcie dało
  „umie”. Domyślnie według kolumny `grafika` wiersza `K1_STREFY`: włączony dla sesji Ogólna i Discorda;
  Bank i Prywatna — wyłączone. Zapis w skarbcu (`sesje.c`, format `K1Z2`), działa od następnego otwarcia sesji.
- Pod listą sesji cicha linia o karcie: „obsługuje szybką grafikę”, „nie obsługuje: karta nie oddziela pracy stref”
  (X230), „Pośrednik grafiki nie uruchomił się (kod N)…”.

## Gdy coś pójdzie źle
| Zdarzenie | Co się dzieje | Co widać |
|---|---|---|
| Karta bez pełnego PPGTT, izolacji kontekstów, płotów (X230) | pośrednik odpowiada „nie umie” | brak przełącznika, linia w Ustawieniach; strefy rysują procesorem |
| Pośrednik nie odpowiada 10 s przy starcie strefy | urządzenie zostaje 2D | strona działa, wolniej; brak znaku na ramce |
| Prośba odrzucona przez K1 | odmowa `EINVAL` dla tej prośby, strumień idzie dalej | Mesa dostaje błąd, zwykle wraca do procesora; log pośrednika „prośba … odrzucona” |
| Kontekst strefy zawiesza kartę | i915 resetuje silnik i blokuje kontekst, pośrednik kończy się kodem 3 (`K1_POSR_KONIEC_ZAWIESZENIE`) | nadzorca: „kontekst strefy zawiesił kartę — koniec szybkiej grafiki tej strefy”; znak znika; strefa i K1 żyją, do następnego otwarcia sesji bez szybkiej grafiki |
| Awaria pośrednika | polecenia 3D dostają błąd, czekające płoty — od razu „gotowe”, mapowania zostają | Firefox rysuje dalej procesorem |
| Bufory ponad limit pamięci karty strefy | `K1_POSR_BLAD_PAMIEC`, prośba odrzucona | Firefox wraca do procesora |
| Mesa nie przydzieli bufora okna (np. przy zmianie rozmiaru) | `EGL_BAD_ALLOC` (łatka 03), następna klatka próbuje znowu | klatka później |
| Karta odrzuca bufor na płaszczyźnie | obraz okna składa procesor ekranu | wolniej, bez błędów; log „warstwa karty: zatwierdzenie odrzucone” |
| Sesja z włączoną szybką grafiką i tak rysuje procesorem | VMM porównuje co 10 s obrazy okien z karty i z pamięci (`pomiar` kompozytora strefy, bez kursora) oraz rzeczywiste zgłoszenia rysowania do karty (`POSR_WYNIK` pole `d`, bez filmów); dwa pomiary z co najmniej 20 obrazami z pamięci i mniej niż ćwiercią z karty **albo** ≥ 20 obrazami (także `dmabuf`) przy 0 zgłoszeń rysowania karty → **powód** (czysta reguła `src/strefa/rysowanie.c`, `test_rysowanie`; ciche okna < 5 obrazów nie zerują licznika), raz w życiu strefy: 1 pośrednik się zakończył, 2 program nie otworzył kontekstu karty, 3 zamknął wszystkie (`gfxPlatform::FallbackFromAcceleration`), 4 ma kontekst, a obraz wypełnia sam (np. Software WebRender do `dmabuf`), 5 brak mostu przy starcie (także gdy `nadzorca` nie dał kanału `fd 10`) | trwałe okienko „<nazwa> rysuje procesorem” (`okienko_wlasne` 440×296 w `src/gui/okna.c` — przycisk „Rozumiem” nie jest obcinany, nie znika od kliknięć poza nim) z kodem powodu i liczbami (`STREFA_PROCESOR`); log VMM „szybka grafika: sesja rysuje procesorem — powód N: …; bufory w 10 s: …; konteksty karty gościa: …; zgłoszenia karty razem …” i nadzorcy „strefa N: rysuje procesorem mimo szybkiej grafiki — powód N” (raport) |
| Czy sesja **teraz** rysuje kartą | VMM po każdym pomiarze kompozytora wysyła `STREFA_KARTA`: zgłoszenia rysowania i filmów, które pośrednik naprawdę wysłał do karty od poprzedniego pomiaru, i obrazy okna z karty i z pamięci | Zasoby → Karta graficzna → „Czym rysują sesje”: wiersz na sesję („kartą · w 10 s N zgłoszeń pracy karty”, „procesorem …”, „nic teraz: okno się nie zmienia”); nadzorca loguje każdą zmianę („strefa N: szybka grafika — rysuje kartą; w 10 s: zgłoszenia karty …”) — raport na pendrive. Obciążenie karty AMD w Zasobach to czas pracy karty nad prośbami pośredników (liczniki jądra `fdinfo`, najbardziej zajęta część karty — 3D albo filmy): niskie przy stojącym oknie nie znaczy „bez karty” |
| amdgpu przy zawieszeniu resetuje całą kartę | pulpit może mignąć, inne strefy z szybką grafiką tracą konteksty | R128; sprawdza właściciel na Zephyrusie |

## Diagnostyka (same liczby — niezmiennik 8)
- Raport na pendrive (Ustawienia → Informacje): wiersze `szybka grafika: N węzłów render karty dla programu sesji` (gość),
  `warstwa karty (amdgpu|i915): płaszczyzna …`, `okno N na warstwie karty`, linia pytania przy starcie, powód końca pośrednika.
- VMM co 10 s: `pomiar VMM (10 s, średnio/95%): …; most N próśb, …; mapy karty WB …, UC …, WC …` i wiersz kompozytora
  `pomiar strefy … bufory karty …, pamięci …` (czy przeglądarka naprawdę rysuje kartą) — `docs/komponenty/strefa.md`,
  „Pomiary w logu”; jak mierzyć na laptopie — `docs/TESTY.md`.
- Na końcu strefy: `szybka grafika: polecenia 3D …, płoty …, mapowania …, czekania na miejsce w kanale …` i u pośrednika
  liczby kolejki (`płoty bez miejsca`); filmy — `filmy kartą: polecenia N (błędy M)`.
- **Praca karty** (#45, #68): pośrednik strefy co 10 s, póki strefa coś zleca karcie, zapisuje
  `praca karty w ostatnich N s (zgłoszeń): grafika …, filmy …`, a na końcu `praca karty razem (zgłoszeń): …` (rodzaje —
  tabela w `src/posrednik/praca.c`: grafika, obliczenia, kopiowanie, filmy). **Tak sprawdza się na sprzęcie, czy karta
  naprawdę rysuje i rozpakowuje filmy:** przeglądarka z YouTube — rosnące „grafika” to strony rysowane kartą; „filmy”
  (AMD: silnik VCN karty) rośnie tylko wtedy, gdy film rozpakowuje karta — bez „filmy” robi to procesor. Intel rozpakowuje
  filmy dekoderem filmów K1 (`filmy kartą: polecenia N` na końcu strefy), nie przez pośrednika.
- W strefie: `about:support` w Firefoksie (sekcja „Grafika”: WebRender, „Compositing”; „Media”: dekodowanie sprzętowe).
  Firefox po nieudanym rozpakowaniu kartą zapisuje w profilu `media.hardware-video-decoding.failed` i już nie próbuje —
  `user.js` kasuje to przy każdym starcie sesji (`src/strefa/gosc/przegladarka.c`).

## Sprawdzone i niezachodzące w K1 (nie szukać ponownie)
Każde sprawdzone w źródłach jądra 7.x, Mesy 26.2.6 i virglrenderera 1.3.0:
- płot wejścia dla ekranu — jądro samo czeka na pracę karty nad buforem (niejawna synchronizacja amdgpu_dm i i915);
- pola `pad` próśb amdgpu — Mesa je zeruje; pola `pad` próśb mostu i915 — nieczytane (jak w virglrendererze);
- kolejność rozszerzeń bufora i915 i `PAD_TO_SIZE` (K1 go nie przepuszcza);
- płot wejścia od gościa i błąd `SUBMIT_3D` — zachowanie jak w virglrendererze;
- `POLLERR` płotu — sync_file go nie daje;
- priorytet kontekstu i915 — iris ignoruje wynik;
- `NO_CPU_ACCESS` buforów radeonsi — kompozytor przyjmuje tylko bufory liniowe, a te są mapowalne (ADR 0080, #3).

## Później (`docs/DO_ZROBIENIA.txt`, punkt 3 „Strefy i przeglądarka”)
- karta osobna dla stref przez PRIME (bufor kopiowany przez kartę do pamięci wspólnej, nie przez procesor);
- bufory kafelkowe (modyfikatory) i DCC;
- z propozycji uproszczenia mostu (ADR 0088, odłożone): pierścień poleceń w pamięci wspólnej zamiast `SUBMIT_3D`,
  powiadomienia kolejki mostu prosto do pośrednika, rezerwa GTT dla buforów bez miejsca w VRAM;
- filmy kartą na nowszych kartach Intela (i965 ich nie zna — iHD albo Vulkan Video w dekoderze filmów; ADR 0093 U2);
- „opakowanie” (R100): limit czasu pracy karty na strefę,
  czyszczenie przestrzeni adresów po kontekście gościa (amdgpu), długi fuzzing.

## Testy
| Gdzie | Co |
|---|---|
| host | `test_rodziny_kart`, `test_posrednik`, `test_posrednik_i915`, `test_posrednik_amdgpu`, `test_plot`, `test_karty`, `test_gpu_most`, `test_filmy`, `test_va_strefy`, `test_tlo`, `test_edid`; fuzzing `fuzz_posrednik_i915`, `fuzz_posrednik_amdgpu`, `fuzz_gpu_most`, `fuzz_filmy`, `fuzz_va_strefy` |
| w systemie (QEMU) | `t_posrednik` (silnik testowy: klatka, prośby, złośliwe prośby, pamięć, zawieszenie), `t_proby` (klatki `posrednik-N`) |
| QEMU z zewnątrz | `scripts/test-strefa.sh` — strefa próbna w trybach 16 i 17 (most z silnikiem testowym, bufor jako obraz okna, węzeł render dla użytkownika 1000); `scripts/test-m4.sh` — linia w Ustawieniach |
| sprzęt | właściciel: `docs/DO_ZROBIENIA.txt`, punkt 4 (IdeaPad, Zephyrus; X230 — bez szybkiej grafiki) |

QEMU nie udaje karty Intela ani Radeona, więc CI sprawdza całą drogę z **silnikiem testowym** pośrednika
(`src/posrednik/testowy.c`: „karta Skylake”, bufory w memfd) — wszystko poza samą kartą.
