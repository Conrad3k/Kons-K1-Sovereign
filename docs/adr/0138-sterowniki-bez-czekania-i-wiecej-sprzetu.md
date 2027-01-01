# 0138. Sterowniki: ładowanie, które nikogo nie zatrzymuje, i więcej sprzętu

- Status: Przyjęty; wdrożony w 0.33.6 (Beta)
- Data: 2027-01-01
- Dotyczy: ADR 0134 (ładowacz i obraz sterowników — uzupełnia), ADR 0060 i 0120 (zgoda na USB — rozszerza o dźwięk), ADR 0126
  (rodziny kart graficznych); RYZYKA R71, R125, R151, R152; zgłoszenie #218

## Kontekst
Modularne jądro z 0.33.0 zna ok. 300 sterowników, ale droga, którą przychodzą, była krucha:
- jeden błąd albo jeden sterownik, który startuje dłużej niż limit, **wyłączał ładowanie do końca pracy komputera** — podłączona
  potem mysz czy karta sieciowa nie działała, a jedynym śladem był wiersz w logu;
- nadzorca czekał na odpowiedź ładowacza w swojej pętli: powolny sterownik po podłączeniu do USB zatrzymywał na chwilę cały pulpit;
- paczka nazw urządzeń miała stały rozmiar — na komputerze z większą liczbą urządzeń reszta przepadała bez słowa;
- w trybie ratunkowym nie ma obrazu sterowników, więc laptop z gładzikiem na I2C (większość od ok. 2016 r.) nie miał tam myszy;
- o urządzeniu, którego K1 nie obsługuje, użytkownik nie dowiadywał się niczego (wyjątek: karty sieciowe).

Lista sprzętu też miała dziury, których brak modułów w pamięci już nie tłumaczy: sterownik, którego komputer nie potrzebuje, nie jest
ładowany i nie zajmuje pamięci — kosztuje tylko miejsce w `sterowniki.img`.

## Decyzja
**Droga sterowników**
1. **Ładowacz pilnuje sam siebie.** Proces z ADR 0134 zostaje opiekunem i ma jednego pracownika (`fork` po zamknięciu klatki, te same
   uprawnienia i filtr). Pracownik, który się skończył albo czeka w jądrze na jeden moduł dłużej niż 60 s, dostaje następcę, a ten
   moduł jest pomijany. Najwyżej sześciu pracowników. Co jest załadowane, trzymają we wspólnej pamięci. `pids.max` = 7: sześciu
   pracowników (zabity znika dopiero, gdy jądro skończy z modułem) i opiekun.
2. **Nadzorca nigdy nie czeka po starcie.** Nazwy urządzeń idą do jednej rosnącej kolejki (do 4 MiB, bez powtórzeń), paczki po
   kolei, odpowiedzi odbiera pętla główna. Na sterowniki czeka tylko start K1 i nie dłużej niż 30 s — potem usługi ruszają, a reszta
   ładuje się obok nich.
3. **Nic nie ginie po cichu:** pominięte urządzenie i niedokończona paczka są w logu; po błędzie nadzorca szuka urządzeń jeszcze raz.
4. **Gładziki I2C są wbudowane w jądro** (kontrolery Intel LPSS i DesignWare, sterowniki nóżek, `i2c-hid`, `hid-multitouch`;
   ok. 0,5 MiB) — działają też w trybie ratunkowym.
5. **Urządzenia bez sterownika widać:** Ustawienia → Informacje mają wiersz „Bez sterownika” (kamera, dźwięk, karta sieciowa…), gdy
   takie są (`SPRZET_BRAK`, `k1_bez_ster.c`). Numery zostają w raporcie.

**Więcej sprzętu** (wszystko jako moduły, chyba że napisano inaczej)
6. **Karty dźwiękowe na USB** — słuchawki, mikrofony, głośniki; każda za zgodą, jak klawiatura (ADR 0060): karta jest głosem
   i mikrofonem komputera. Przyciski słuchawek należą do tego samego pytania.
7. **Gładziki:** Elan na I2C i SMBus, Synaptics RMI4 (SMBus, HID), Alps, klawiatury ThinkPad na USB.
8. **Sieć:** Wi-Fi Qualcomm 6/6E/7 (ath11k, ath12k), Broadcom z własnym programem (brcmfmac), Marvell (mwifiex); starsze przejściówki
   USB–Ethernet (Pegasus, RTL8150, KLSI, CDC EEM).
9. **Wzmacniacze głośników laptopów:** Cirrus CS35L41 i CS35L56, Texas Instruments TAS2781 — bez nich głośniki wielu laptopów od
   2021 r. milczą. Ich pliki są osobne dla każdego modelu (ok. 1600 nazw, 12 MiB): tabelę `jadro/pliki-wzmacniaczy.txt` pisze
   `scripts/pliki-wzmacniaczy.py` z wydania linux-firmware.
10. **Karty graficzne do samego obrazu** (bez szybkiej grafiki w strefach): Intel od Lunar Lake i Arc Battlemage (xe), Radeony sprzed
    GCN (radeon), NVIDIA (nouveau, bez plików producenta: do RTX 30; nowsze zostają na obrazie z UEFI). Sterownik rodziny bez mostu
    (`K1_RODZINY_KART`: `BEZ`) dostaje **tylko karta, na której jest ekran startowy** — na drugiej karcie laptopa K1 nic by nie
    narysował, a jej budzenie to miejsce, w którym te sterowniki się zawieszają.
11. **Maszyny wirtualne:** Hyper-V, dyski PVSCSI i LSI Logic — dyski, klawiatura i mysz wbudowane, sieć i ekran jako moduły.

**Nie teraz, z powodem**
- **Internet z iPhone'a:** sam sterownik nic nie daje — telefon udostępnia sieć dopiero po sparowaniu protokołem Apple (usbmux, lockdown).
  To osobna usługa i osobny ADR.
- **Modemy LTE (MBIM, QMI):** potrzebują programu, który poda APN i PIN. Modemy, które udają kartę sieciową (HiLink), już działają.
- **Nowszy dźwięk Intela (SOF, SoundWire):** włączony przejąłby laptopy, na których dźwięk dziś działa, a wymaga plików
  i ustawień sprawdzonych na tym sprzęcie. Takiego laptopa nie mamy.
- **Kamery:** potrzebują własnej drogi do stref i własnej zgody (jak mikrofon, ADR 0065).

## Konsekwencje
- `sterowniki.img` rośnie z 62 do ok. 150 MiB — na dysku i w pobieranej aktualizacji, nie w pamięci.
- Więcej zamkniętych plików producentów (R71): każdy działa w swojej karcie i tylko wtedy, gdy ta karta jest w komputerze.
- Większość nowych sterowników sprawdzono tylko tak, jak się da bez sprzętu: budują się, wchodzą do indeksu i pasują do nazw urządzeń.
  Na laptopach testowych działają te, których te laptopy używają; reszta czeka na zgłoszenia.
- Drzwi w jedną stronę: brak.
