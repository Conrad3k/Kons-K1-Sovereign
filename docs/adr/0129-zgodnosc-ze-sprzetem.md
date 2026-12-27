# 0129. Zgodność z większą liczbą komputerów

- Status: Przyjęty; wdrożony w 0.32.2
- Data: 2026-12-27
- Dotyczy: ADR 0014 (bateria), 0018 (dyski), 0031 i 0116 (pendrive'y), 0041 (Wi-Fi), 0054 (dźwięk), 0078 (gładziki), 0092 (jasność), 0096 (plany
  zasilania), 0109 (uśpienie); RYZYKA R149; prośba właściciela

## Kontekst
K1 jest sprawdzany na trzech laptopach. Właściciel poprosił o przegląd: czy plany zasilania i reszta działają także na innym sprzęcie i czego brakuje
w jądrze. Przegląd kodu i konfiguracji jądra pokazał trzy rodzaje braków:
- K1 zakładał coś, co jest prawdą na tych trzech laptopach. Plan oszczędny wyłączał turbo — a cienki laptop bez turbo ma 0,8–1,8 GHz i ledwo się rusza.
  Plan zrównoważony nie umiał wrócić z trybu „performance” u procesora, którego sterownik nie zna governora schedutil. Laptop, który nie pokazuje
  zasilacza, oszczędzał także przy ładowaniu.
- Klawisze uśpienia ze sterownika laptopa były pomijane, a karta SD i pamięć eMMC niewidoczne.
- W jądrze nie było sterowników laptopów innych niż ASUS, więc nie było też ich profili pracy i części klawiszy, a dysk za Intel VMD był ukryty.

## Decyzja
1. **Plan ustawia tylko to, co komputer sam wymienia** (`energia_plan.c`). Governor pochodzi z listy sterownika: tam, gdzie zegar dobiera sam procesor,
   jest nim „powersave” (dynamiczny mimo nazwy), a tam, gdzie dobiera go jądro — „schedutil”, nigdy „powersave”, bo ten trzyma najniższy zegar.
2. **Bez turbo tylko tam, gdzie procesor jest wtedy dalej szybki.** Po wyłączeniu turbo jądro podaje zegar bazowy. Poniżej 2 GHz K1 włącza turbo
   z powrotem i zatrzymuje zegar na 2,4 GHz (`scaling_max_freq`); następny plan zdejmuje to ograniczenie. Na trzech laptopach właściciela nic się nie zmienia.
3. **Profil laptopa**: do oszczędzania dochodzi „cool” (HP, część Delli), gdy nie ma „low-power” ani „quiet”.
4. **Zasilacz**: liczy się też ładowarka USB-C (`type` = USB). Gdy komputer nie pokazuje żadnego zasilacza, mówi o nim bateria: ładuje się, jest pełna
   albo wstrzymana na swoim progu — czyli jest prąd.
5. **Klawisze uśpienia i zasilania ze sterownika laptopa** (Fn+F4 w ThinkPadzie, „Intel HID events”) usypiają K1. Przycisk zasilania z ACPI dalej czyta
   tylko nadzorca.
6. **Dyski**: eMMC to dysk komputera (Instalator go pokazuje), a karta SD to nośnik jak pendrive: Pliki ją czytają i zapisują, a K1 może z niej działać.
   Rozróżnia je jądro (`device/type`). Gdy nie widać żadnego dysku, a jądro liczy dyski NVMe ukryte za kontrolerem SATA (Intel RST), Instalator mówi,
   co przełączyć w BIOS-ie.
7. **Sterowniki w jądrze** — tylko z jądra, bez własnych, i tylko takie, które rejestrują się wyłącznie na swoim sprzęcie: laptopy Lenovo, HP, Dell, Acer, MSI,
   Samsung, Huawei, LG, Fujitsu, klawisze Intela, jasność przez EC (NVIDIA) i w MacBookach, Intel VMD, MMC/SD/eMMC, gładziki I2C starszych Inteli
   i Atomów, gładziki PS/2 mniejszych producentów, procesory bez P-state sterownika producenta (`acpi-cpufreq`), karty Wi-Fi Ralink, Broadcom (`brcmsmac`) i starsze Realteki, kodeki
   dźwięku innych producentów i mikrofony laptopów z Ryzenami. Pełna lista i powody: komentarze w `jadro/k1.config`, opis: `docs/komponenty/jadro.md`.
   Zmienia to T2 z ADR 0041 („bez Broadcoma”) dla kart, które obsługuje `brcmsmac`; `brcmfmac` i zamknięty `wl` dalej nie.

## Odrzucone
- **Pytanie BIOS-u przez SMM** (`DCDBAS`, `DELL_SMBIOS_SMM`): program jądra wysyłałby polecenia do kodu firmware'u z pełnymi uprawnieniami. Dell mówi też
  przez WMI, a na starszych brak profilu to mniejsza strata.
- **Wentylatory i progi baterii** w Ustawieniach: osobna funkcja, nie zgodność.
- **Dźwięk przez SOF** (nowsze laptopy Intela z mikrofonem na DSP), wzmacniacze Cirrus i TI, ath11k/ath12k, `brcmfmac`, `xe`, NVIDIA: każde to osobny duży
  krok z plikami producenta i testem na sprzęcie. Lista: `docs/DO_ZROBIENIA.txt`, „Zgodność ze sprzętem”.

## Skutki
- Jądro ma więcej kodu, który uruchamia się tylko przy swoim sprzęcie (RYZYKA R149), i 11 małych plików producentów kart Wi-Fi.
- Sprawdzone na hoście (udawany sysfs, `test_energia_plan`, `test_bateria`, `test_instalator`) i w QEMU (karta SD, dyski, klawisze). Samych sterowników
  laptopów nie da się sprawdzić bez tych laptopów — trzy laptopy właściciela pokażą, że nic się na nich nie popsuło.
