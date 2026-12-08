# 0088. Most szybkiej grafiki: stałe okno buforów w pamięci maszyny, trwałe płoty amdgpu, wyświetlacz strefy bez czekania

- Status: Przyjęty; wdrożony w 0.20.11
- Data: 2026-12-08
- Dotyczy: ADR 0049 pkt 7 (szybka grafika), ADR 0051 (bufor karty jako wyświetlacz strefy), ADR 0079 (native context
  amdgpu), ADR 0080 (pkt „Później”: ponad 60 Hz); propozycja uproszczenia mostu dla 0.20.10 (dokument właściciela
  z 2026-12-07) — każda teza sprawdzona w kodzie K1 i w źródłach jądra 7.3.7, nie przyjęta na wiarę

## Kontekst
Propozycja zebrała sześć uproszczeń drogi Mesa → VMM → pośrednik → karta → wyświetlacz strefy. Sprawdzone po kolei:

- **O1 — miejsce pamięci KVM na każdy bufor (potwierdzone).** Każde `MAP_BLOB` dodawało miejsce pamięci maszyny
  (`KVM_SET_USER_MEMORY_REGION`), każde `UNMAP_BLOB` je usuwało. Usunięcie miejsca czeka na wszystkie procesory gościa
  (SRCU) i — przy domyślnym `KVM_X86_QUIRK_SLOT_ZAP_ALL` — zrzuca **wszystkie** tablice stron gościa
  (`kvm_arch_flush_shadow_memslot` → `kvm_mmu_zap_all_fast`, `arch/x86/kvm/mmu/mmu.c`): po każdym zwolnionym buforze
  przeglądarki cała pamięć gościa odbudowywała się błędami stron. Okno buforów miało też tylko 1 GiB, choć pośrednik
  strefy może mieć do `K1_POSR_PAMIEC_MAKS` = 4 GiB buforów.
- **O4 — syncobj na każdą paczkę amdgpu (potwierdzone, małe).** `CS_SUBMIT` robił i niszczył syncobj płotu wyjścia przy
  każdej paczce. `AMDGPU_CHUNK_ID_SYNCOBJ_OUT` podmienia płot syncobja (`drm_syncobj_replace_fence`), a sync_file bierze
  płot z chwili wydania — jeden syncobj na oś kontekstu gościa wystarcza.
- **Krok 1 — kompozytor strefy (potwierdzone).** (a) Kompozytor czekał na kartę (`VIRTGPU_WAIT`) przy każdym
  `wl_surface.commit` bufora karty, w jedynym wątku — także gdy bufor szedł prosto na wyświetlacz, a jądro strefy i tak
  czeka na jego płoty samo (`virtio_gpu_plane_prepare_fb` → `drm_gem_plane_helper_prepare_fb`). (b) Bufor karty szedł na
  wyświetlacz przez `SETCRTC` — zatwierdzenie blokujące: czeka na płoty i na (udawane) wygaszanie pionowe
  (`DRM_CRTC_VBLANK_TIMER_FUNCS`). virtio-gpu ma `page_flip = drm_atomic_helper_page_flip` i wysyła zdarzenie po
  wygaszaniu (`virtio_gpu_crtc_atomic_flush`). (c) EDID strefy mówił zawsze 60 Hz (`edid.c`), kompozytor rysował co
  16 ms, a `wl_output` ogłaszał 60 Hz — na ekranie 120/144 Hz (Zephyrus) przeglądarka nie mogła rysować szybciej.
  (d) Scena czytała bufor karty zwykłymi odczytami; na amdgpu jego pamięć jest write-combining — ekran K1 czyta taką
  pamięć ładowaniem strumieniowym od 0.18.1 (`odczyt.c`).
- **Odrzucone:**
  - `AMDGPU_GEM_CREATE_VM_ALWAYS_VALID` dla buforów gościa — takiego bufora nie da się wydać jako dma-buf
    (`amdgpu_gem_prime_export`: `-EPERM`), a VMM mapuje bufory i pokazuje je ekranowi właśnie przez dma-buf (ADR 0051).
  - `QUERY_STATE2` tylko po błędzie paczki — to pytanie rozpoznaje kontekst winny zawieszenia karty (T15, S39); bez
    niego zawieszenie przez strefę nie kończyłoby jej szybkiej grafiki.
  - Wyłączenie `INIT_ON_ALLOC` / `INIT_ON_FREE` w jądrze strefy — to ochrona przed wyciekiem pamięci między procesami
    gościa; koszt (zerowanie stron) jest mały wobec pracy przeglądarki.
- **Odłożone (`docs/DO_ZROBIENIA.txt`, „Później”):** pierścień poleceń w pamięci wspólnej zamiast `SUBMIT_3D` (O5),
  powiadomienia kolejki mostu prosto do pośrednika, większa kolejka i 16 kontekstów gościa, leniwe wydawanie dma-bufów,
  modyfikatory i DCC, rezerwa GTT dla buforów bez miejsca w VRAM, pomijanie kopii tapety — każde zmienia format albo
  granicę zaufania i wymaga pomiaru na sprzęcie.

## Decyzja
1. **Okno buforów karty to jedno miejsce pamięci KVM na całe życie maszyny** (`src/strefa/gpu_mapy.c`). Przy starcie
   szybkiej grafiki VMM rezerwuje całe okno (`MOST_OKNO_DL` = `K1_POSR_PAMIEC_MAKS` + 1 GiB pamięci wspólnych) jako
   pamięć niedostępną (`PROT_NONE`, `MAP_NORESERVE` — bez kosztu w RAM) i daje je KVM jako miejsce `MOST_SLOT_OKNA`.
   Mapowanie bufora to `mmap(MAP_FIXED)` jego dma-bufa w miejscu okna (do odczytu i zapisu, **nigdy wykonywalnie** —
   niezmiennik 1), odmapowanie — rezerwa z powrotem; KVM widzi zmianę przez notyfikatory pamięci i zrzuca tylko strony
   tego bufora. Najpierw próbne `mmap` w miejscu wybranym przez jądro: nieudane `MAP_FIXED` może zostawić dziurę
   w rezerwie (`mm/vma.c`, `vms_abort_munmap_vmas`) — wtedy rezerwa wraca od razu, a gdy nie wróci, strefa kończy się.
   Gość, który sięgnie do miejsca okna bez bufora, dostaje koniec strefy (`KVM_RUN` → `EFAULT`, log „gość sięgnął do
   pamięci bez bufora”) — dotąd taki dostęp był wyjściem MMIO. Rezerwy nie da się założyć → strefa rysuje procesorem.
2. **amdgpu: jeden syncobj płotu wyjścia na oś kontekstu gościa** (`src/posrednik/amd_cs.c`), zrobiony przy pierwszej
   paczce, zniszczony z kontekstem gościa (`amd_cs_gosc_koniec`). Sync_file dalej z każdej paczki osobno.
3. **Wyświetlacz strefy bez czekania** (`src/strefa/gosc/kms.c`, `src/strefa/kompozytor/`):
   - bufor karty idzie na wyświetlacz przez `PAGE_FLIP` ze zdarzeniem; następny czeka na zdarzenie (scena nie rysuje,
     uszkodzenia i `wl_callback.done` czekają); bez zdarzenia przez 200 ms — znów jak dawniej; odmowa (`EBUSY`,
     `EINVAL`) — `SETCRTC`;
   - kompozytor nie czeka na kartę przy `commit`; czeka dopiero, gdy procesor ma czytać bufor (scena, kopia bufora
     o nietypowym układzie);
   - scena czyta bufor karty ładowaniem strumieniowym (SSE4.1 `MOVNTDQA`, wspólne `src/ekran/odczyt.c`).
4. **Odświeżanie ekranu K1 do strefy:** `WITAJ` niesie w polu `e` odświeżanie trybu ekranu w Hz (0…`K1_HZ_MAKS`, 0 —
   nieznane; dotąd pole zarezerwowane = 0). VMM buduje EDID z tym odświeżaniem (30…240 Hz, nieznane — 60 Hz; zegar
   pikseli dalej w 16 bitach — przy dużych oknach najwyżej tyle, ile się zmieści), jądro strefy robi z niego tryb,
   a kompozytor rysuje w jego rytmie i ogłasza go w `wl_output`. Zmiana odświeżania dochodzi do strefy przy następnej
   zmianie rozmiaru okna.

## Skutki
- Niezmienniki bez zmian: VMM dalej nie dostaje węzła karty, bufory nigdy wykonywalne, każdy komunikat sprawdzany pole
  po polu (`WITAJ` e — `k1_kom_ekran.c`, `test_komunikat`). Okno ma 5 GiB adresów gościa (było 1 GiB) — pamięci nie
  zajmuje; `most_okno_baza` stawia je jak dotąd.
- Testy: `test_gpu_most` (numery mapowań zamiast miejsc KVM), `test_edid` (odświeżanie), `test_komunikat`; QEMU
  `test-strefa`, `test-most`. Zysku nie widać w emulacji — mierzy właściciel na sprzęcie (Zasoby, linie „pomiar strefy”
  i „pomiar VMM” w logu strefy).
- Dokumenty: `docs/komponenty/szybka-grafika.md`, `strefa.md`, `posrednik.md`, `ekran.md`.
