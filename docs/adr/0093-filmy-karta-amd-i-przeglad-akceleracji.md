# 0093. Filmy kartą AMD i przegląd całej akceleracji kartą (Intel i AMD)

- Status: Przyjęty; wdrażany w 0.24.0
- Data: 2026-12-18
- Dotyczy: ADR 0049 (most native context, dekoder filmów, pośrednik), ADR 0063 (filmy kartą w strefie — korekta: na
  kartach AMD filmy nie idą przez dekoder filmów K1), ADR 0079 (karty AMD — korekta: silniki wideo VCN w paczkach pracy),
  ADR 0080 (karta szybkiej grafiki), ADR 0088 (stałe okno, płoty)
- Zgłoszenie: #68 („brak sprzętowego dekodowania filmów na kartach AMD” + prośba właściciela o przegląd architektury
  całej akceleracji kartą Intela i AMD)

## Kontekst
Na Zephyrusie (Radeon 680M + RX 6700S) przeglądarka w strefie rysuje kartą od 0.14.8 (ADR 0079), ale każdy film
rozpakowuje procesor strefy: dekoder filmów K1 (`src/filmy/`, ADR 0063) to libva + i965, czyli tylko karty Intela
starszych generacji, a strefa z kartą AMD nie dostaje zbioru filmów (`k1.filmy=1` tylko przy `num_capsets` = 2). Film
4K na YouTube kosztuje wtedy kilka rdzeni procesora i baterię.

Sprawdzone w źródłach (Mesa 26.2.6 z `src/zewnetrzne/mesa/zrodla.txt`, Linux 7.3.9 `include/uapi/drm/amdgpu_drm.h`):
- **S1** — Mesa ma sterownik VA dla radeonsi (`src/gallium/frontends/va`, `-Dgallium-va=enabled`), instalowany jako
  `libgallium_drv_video.so` z nazwą `radeonsi_drv_video.so`; dekoduje przez silniki wideo karty (VCN) tymi samymi
  wywołaniami winsysu amdgpu co grafika (`cs_create` z `AMD_IP_VCN_DEC`/`AMD_IP_VCN_ENC`).
- **S2** — `pipe_loader_drm` rozpoznaje węzeł virtio_gpu z kontekstem native amdgpu i ładuje radeonsi — ten sam winsys
  `amdgpu_virtio`, którym strefa już rysuje. Numer osi mostu (`ring_idx`) Mesa liczy z `HW_IP_INFO` dla każdego typu
  silnika (`amdgpu_virtio_device.c`) — VCN dostaje swoje osie obok GFX, obliczeń i SDMA, razem ≤ 64.
- **S3** — Domyślne `video-codecs` Mesy to tylko kodeki „wolne od patentów” — H.264 i H.265 trzeba podać wprost.
- **S4** — VCN 1.0 i nowsze pracują w przestrzeni adresów kontekstu (VM) jak GFX; stare silniki UVD, VCE i UVD_ENC
  (`AMDGPU_HW_IP` 3–5) używają adresów fizycznych, które jądro poprawia w paczce. Od VCN 4 dekodowanie idzie wspólną
  kolejką `VCN_ENC` (7). Laptopy K1 z AMD: Rembrandt (680M) — VCN 3.1.2, Navi 22 (RX 6700S) — VCN 3.0; ich pliki
  od AMD są już w jądrze (`jadro/oprogramowanie-kart.txt`: `yellow_carp_vcn`, `vcn_3_1_2`, `navy_flounder_vcn`).
- **S5** — Pośrednik przepuszczał w kawałku IB tylko silniki 0–2 (`K1_POSR_AMD_IP_MAKS` = 2), a zapytania
  `HW_IP_INFO` i `VIDEO_CAPS` o silniki wideo — już tak (gość widział VCN, ale paczka do niego byłaby odrzucona).

## Decyzja
1. **Filmy kartą AMD bez dekodera filmów K1.** Na karcie AMD przeglądarka rozpakowuje filmy sterownikiem VA radeonsi
   z naszej Mesy (`scripts/zbuduj-mese.sh`: `-Dgallium-va=enabled -Dvideo-codecs=h264dec,h265dec,vp9dec,av1dec`), na
   silnikach VCN karty, **tym samym mostem native context** co rysowanie: pośrednik strefy (UID 410 + nr), te same
   prośby pole po polu, te same płoty, limit pamięci i reakcja na zawieszenie. Żadnego nowego procesu, kanału ani
   komunikatu w K1.
2. **Pośrednik:** kawałek IB przyjmuje silniki z tabeli bitów `K1_POSR_AMD_IP_DOZWOLONE` = GFX (0), COMPUTE (1), DMA
   (2), **VCN_DEC (6), VCN_ENC (7)** (VCN_ENC — bo od VCN 4 dekoduje się na nim). Nigdy UVD, VCE, UVD_ENC (adresy
   fizyczne, S4), VCN_JPEG, VPE. Instancja dalej 0 (jądro samo rozkłada pracę na instancje VCN). `_Static_assert`
   w `src/posrednik/amd.c` wiąże tabelę z numerami z UAPI; `test_posrednik_amd` sprawdza każdy typ 0…39.
3. **VMM:** gdy karta szybkiej grafiki jest AMD (`POSR_UMIE` b = `K1_POSR_RODZINA_AMDGPU`), linia jądra strefy dostaje
   `k1.filmy=2` (`gpu_lacze_amd`); Intel z dekoderem filmów — dalej `k1.filmy=1` (bez zmian).
4. **Gość (`gosc/przegladarka.c`):** przy `k1.filmy=2` Firefox dostaje `LIBVA_DRIVER_NAME=radeonsi` (bez tego libva
   zapytałaby węzeł o nazwę sterownika, dostała „virtio_gpu” i wzięła nasz `virtio_gpu_drv_video.so`, który mówi tylko
   z dekoderem filmów K1), dekodowanie VA-API wymuszone jak dla Intela; **VP9 i AV1 zostają włączone** (VCN 3 je
   dekoduje, S4) — strony nie muszą przechodzić na H.264.
5. **Przełącznik bez zmian:** filmy kartą idą za przełącznikiem „Szybka grafika i filmy” sesji (Ustawienia →
   Przeglądarka); bez szybkiej grafiki filmy rozpakowuje procesor jak dotąd.

## Przegląd całej drogi akceleracji (prośba właściciela)
Stan po 0.24.0, od programu w strefie do płaszczyzny ekranu. Każdy wiersz: co jest, ocena, co dalej.

| Część | Intel (i915) | AMD (amdgpu) | Ocena |
|---|---|---|---|
| Rysowanie (WebRender, Canvas, WebGL) | iris w strefie → most native context → pośrednik strefy → i915; warunek: pełne PPGTT, izolacja kontekstów, softpin, płoty (X230 — nie) | radeonsi → ten sam most → pośrednik (osobny plik węzła render na każdy kontekst gościa — osobna przestrzeń adresów karty) | dobra: jedna droga dla obu rodzin, różni się tylko tabela `struct rodzina` i format próśb (`k1_posrednik`, `k1_posr_amd`) |
| Filmy | sterownik VA strefy (`gosc/va`) → kontekst filmów (capset `K1_FILMY`) → VMM → dekoder filmów strefy (libva + i965, UID 400 + nr); tylko H.264, tylko generacje, które zna i965 (do ok. 9. generacji — Coffee Lake) | od 0.24.0: radeonsi VA → most native context → silniki VCN (pkt 1–4); H.264, H.265, VP9, AV1 | **dwie różne drogi** — patrz U1, U2 |
| Obraz okna | bufor karty strefy jako dma-buf → ekran K1 (warstwa karty albo składanie procesorem; ADR 0051) | to samo (warstwa na amdgpu, ADR 0080) | dobra; bufory tylko liniowe (bez kafelków i DCC) — kosztuje przepustowość pamięci przy 4K |
| Wybór karty | karta ekranu najpierw, potem mocniejsza z `K1_RODZINY_KART` (ADR 0080) | Zephyrus: 680M (karta ekranu), RX 6700S tylko gdy ekran na niej | dobra i prosta; druga karta przez PRIME — „Później” |
| Izolacja | proces pośrednika na strefę (klatka, seccomp tylko DRM), prośby z białymi listami, przestrzeń adresów karty na kontekst | jak Intel + osobny plik węzła render na kontekst gościa | dobra; seccomp na cały typ `'d'` zamiast listy numerów — R100, „Później” |
| Zawieszenie karty | i915 resetuje silnik, kontekst zablokowany, koniec szybkiej grafiki strefy (kod 3) | amdgpu potrafi zresetować całą kartę (R128); od 0.24.0 też przez VCN | akceptowalna; limit czasu pracy karty na strefę — „Później” |

**Uwagi z przeglądu:**
- **U1 — dwie drogi filmów.** Dekoder filmów K1 (Intel) daje strefie węższą powierzchnię (strefa nie dotyka silnika
  wideo, tylko prośby `k1_filmy` sprawdzane pole po polu), ale tylko H.264 i tylko starsze karty Intela. Droga AMD
  (pkt 1) daje strefie silnik wideo karty — tak jak już daje jej GFX — i wszystkie kodeki. Decyzja: zostają obie;
  Intel zostaje przy dekoderze K1, bo Mesa nie ma sterownika VA dla kart Intela (iris go nie ma; Intel ma tylko iHD,
  osobną dużą bibliotekę C++ — odrzucone w ADR 0063).
- **U2 — nowsze Intele bez filmów kartą.** Laptopy z Intelem od 10./11. generacji (Ice Lake, Tiger Lake, Alder Lake,
  Meteor Lake) rysują kartą, ale filmy rozpakowuje procesor (i965 ich nie zna). Droga do naprawy: dekoder filmów K1
  z iHD albo Vulkan Video (anv) — „Później” w `docs/DO_ZROBIENIA.txt`; nie w 0.24.0.
- **U3 — silniki wideo to oprogramowanie AMD w karcie.** Strumień filmu ze strony trafia do VCN (firmware AMD — R125).
  To ta sama granica co na każdym Linuksie z VA-API; w K1 dodatkowo za strefą i pośrednikiem. Nowe ryzyko — R135.
- **U4 — kodowanie.** `VCN_ENC` przepuszczamy, bo od VCN 4 tam też idzie dekodowanie; Firefox w strefie nie koduje kartą
  (WebRTC koduje procesorem), więc dziś to tylko dekodowanie.
- **U5 — porządek do zrobienia w obu rodzinach:** lista numerów ioctl w seccomp zamiast całego typu DRM, limit czasu pracy
  karty na strefę, czyszczenie przestrzeni adresów po kontekście gościa (amdgpu), bufory z kafelkami — bez zmian
  „Później” (R100, R128, `docs/komponenty/szybka-grafika.md`).

## Konsekwencje
- Na Radeonie filmy w przeglądarce rozpakowuje karta (mniej procesora i baterii), także VP9 i AV1.
- Obraz strefy jest większy o sterownik VA Mesy (`libgallium_drv_video.so`).
- Silniki wideo karty AMD w zasięgu strefy (R135); zawieszenie VCN kończy szybką grafikę strefy jak zawieszenie GFX.
- CI tego nie sprawdzi (QEMU nie udaje karty AMD) — sprawdza właściciel na Zephyrusie: film na YouTube przy włączonej
  szybkiej grafice, log strefy „przeglądarka: szybka grafika — rysuje karta, filmy kartą AMD”, obciążenie procesora
  w Zasobach.

## Odrzucone
- **Dekoder filmów K1 dla AMD** (libva + radeonsi w usłudze K1 jak i965): cała Mesa z kompilatorem shaderów w świecie
  natywnym — obca biblioteka wielokrotnie większa niż i965 (niezmiennik 4: obce biblioteki tylko z uzasadnieniem), a i tak
  dekodowałaby ta sama karta tym samym sterownikiem jądra.
- **Tylko `VCN_DEC` bez `VCN_ENC`:** karty z VCN 4 i nowszymi (Radeon 780M, RX 7000) nie dekodowałyby wcale.
- **Wyłączenie VP9 i AV1 jak przy Intelu:** VCN 3 je dekoduje; YouTube przy H.264 daje niższe rozdzielczości.
