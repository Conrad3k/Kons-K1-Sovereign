# Nazwy kart graficznych (Zasoby, 0.24.2)

Tabele, z których Zasoby biorą nazwy kart graficznych (`src/aplikacje/zasoby/modele.c`). Karta mówi jądru tylko liczby —
producenta, urządzenie i rewizję (PCI); nazwę, pod którą jest sprzedawana, mają te tabele — te same, których używają
sterowniki Mesy i biblioteka libdrm w każdym Linuksie.

| Plik | Skąd | Licencja |
|---|---|---|
| `amdgpu.ids` | libdrm 2.4.134, `data/amdgpu.ids` — bez zmian (źródło i suma: `src/zewnetrzne/mesa/zrodla.txt`) | MIT |
| `iris_pci_ids.h`, `crocus_pci_ids.h` | Mesa 26.2.6, `include/pci_ids/` — bez zmian (źródło i suma: `src/zewnetrzne/mesa/zrodla.txt`) | MIT |
| `amdgpu_ids.h` | wygenerowany z `amdgpu.ids` przez `scripts/nazwy-kart.py` | jak `amdgpu.ids` |

Karty AMD: urządzenie **i rewizja** (ten sam numer PCI bywa dwiema kartami — 1002:1681 rew. c8 to Radeon 680M, c9 —
660M). Karty Intela: urządzenie (Mesa: iris od Gen8, crocus Gen4–Gen7.5). Karty spoza tabel: ogólna nazwa producenta
(„AMD Radeon”, „Intel Graphics”, „NVIDIA”).

Aktualizacja: przy nowej wersji libdrm albo Mesy w `src/zewnetrzne/mesa/zrodla.txt` skopiuj pliki z rozpakowanych
źródeł (`build/mesa/zr/`), `sha256sum amdgpu.ids iris_pci_ids.h crocus_pci_ids.h > SHA256SUMS`,
`python3 -I scripts/nazwy-kart.py`, `make build/obj/test_modele` (test porównuje nagłówek z plikiem co do wiersza).
