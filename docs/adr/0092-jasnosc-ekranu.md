# 0092. Jasność ekranu: podświetlenie dla ekranu przez nadzorcę

- Status: Przyjęty; wdrożony w 0.23.0 [korekta: ADR 0112 — kopia sysfs powstaje raz, przed klatką nadzorcy]
- Data: 2026-12-18
- Dotyczy: ADR 0004 (system plików po starcie — korekta: sysfs zapisywalny w superbloku, tylko do odczytu w montowaniu),
  ADR 0007 (klatki), SPEC §4 (jeden właściciel zasobu)

## Kontekst
Właściciel poprosił o jasność ekranu w Ustawieniach → Ekran i na górnym pasku (0.23.0). Jasność ekranu laptopa zmienia się
w Linuksie tylko zapisem poziomu do pliku `brightness` podświetlenia w sysfs (`class/backlight/<nazwa>/`). W K1 sysfs był
montowany tylko do odczytu (ADR 0004) — także w superbloku, więc nawet nadzorca (root) nie mógł do niego pisać, a ekran
w klatce nie ma żadnych ścieżek. Bez zmiany K1 nie mógłby więc sterować jasnością wcale, a klawisze jasności — tylko tam,
gdzie firmware zmienia ją sam.

## Decyzja
1. **Montowanie:** init montuje sysfs bez `MS_RDONLY` (superblok zapisywalny), a zaraz potem robi z montowania tylko do
   odczytu (`MS_REMOUNT | MS_BIND | MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC`). Każdy proces — także nadzorca — widzi
   `/rdzen/jadro/sys` tylko do odczytu (zapis kończy się `EROFS`); nieudany drugi krok zatrzymuje start (fail closed).
2. **Otwarcie przez nadzorcę:** przy starcie ekranu nadzorca wybiera podświetlenie (`class/backlight`: najpierw „firmware”,
   potem „platform”, potem „raw”; przy remisie mniejsza nazwa — czysta reguła `k1_podsw_lepszy`) i otwiera jego plik
   `brightness` przez **odłączoną kopię montowania** (`open_tree(OPEN_TREE_CLONE)`, `mount_setattr` bez `MOUNT_ATTR_RDONLY`
   tylko na kopii, `openat` tylko do zapisu, `O_NOFOLLOW`, kopia zamknięta od razu). Kopia nie jest nigdzie przyczepiona —
   nikt inny jej nie widzi, a `/rdzen/jadro/sys` zostaje tylko do odczytu.
3. **Jeden właściciel:** deskryptor dostaje tylko ekran (komunikat `PODSWIETLENIE` na kanale sterującym, z najwyższym
   poziomem i poziomem teraz) — jasność należy do ekranu, jak obraz. Ekran trzyma ją jako ustawienie `K1_UST_JASNOSC`
   (5–100 %; nigdy ciemny ekran) i rozsyła je jak inne. Zmieniają ją: Ustawienia → Ekran, okienko „Jasność” powłoki
   (słońce na górnym pasku) — `USTAW` — i klawisze jasności, które rozpoznaje ekran (nigdy do okna z fokusem). Nic nie
   dostaje ścieżki ani nowego wywołania jądra (ekran pisze `write` na danym deskryptorze).
4. **Klawisze:** jądro dostaje `video.brightness_switch_enabled=0` — sterownik ACPI video tylko zgłasza klawisze jasności
   (urządzenie „Video Bus” dla `wejscie`), nie zmienia jasności sam; inaczej każdy klawisz zmieniałby ją dwa razy.
5. **Bez zapisu w skarbcu** (Z1 ADR 0090 — bez drzwi w jedną stronę): jasność nie trafia do zapisu ustawień (`K1U5` zostaje
   bez zmian, Główna go przeczyta). Ekran startuje z jasnością, którą zostawił firmware. Pamiętanie jasności — „Później”.
6. **Ekran bez podświetlenia** (monitor, maszyna wirtualna): nadzorca nic nie wysyła, `K1_UST_JASNOSC` = 0 — słońca na
   pasku nie ma, Ustawienia → Ekran mówią, że jasność zmienia się przyciskami monitora; `USTAW` jasności ekran odrzuca.

## Konsekwencje
- Niezmiennik „sysfs tylko do odczytu” zostaje dla wszystkich procesów; zmienia się tylko to, że nadzorca (root, bez klatki)
  może na chwilę zrobić prywatną zapisywalną kopię montowania. Pilnuje tego test w systemie (`t_sys_dev`: zapis do sysfs
  przez `/rdzen/jadro/sys` — `EROFS` nawet dla roota).
- Ekran może pisać tylko do jednego pliku: jeden atrybut podświetlenia (nie inne pliki sysfs) — zły poziom odrzuca jądro.
- Testy: na hoście `test_jasnosc`, `test_komunikat`; w QEMU `scripts/test-jasnosc.sh` z udawanym podświetleniem (QEMU go
  nie ma); klawisze i prawdziwe podświetlenie — właściciel na laptopach (X230: `acpi_video0` albo `intel_backlight`,
  IdeaPad, G14: `amdgpu_bl1`).
