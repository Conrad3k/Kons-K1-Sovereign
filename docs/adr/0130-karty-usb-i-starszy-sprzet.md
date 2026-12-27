# 0130. Karty sieciowe USB, internet z telefonu i starszy sprzęt

- Status: Przyjęty; wdrożony w 0.32.3
- Data: 2026-12-27
- Dotyczy: ADR 0041 T2 (Wi-Fi: „bez USB”), 0077 (karty AMD), 0120 (zgoda na nową kartę), 0129 (zgodność); RYZYKA R66, R70, R125, R149; prośba właściciela
  po głosach osób, które K1 wypróbowały

## Kontekst
Na komputerze z procesorem Celeron J1800 (2013) nie działało ani Wi-Fi, ani internet z telefonu po USB. Przegląd pokazał, dlaczego takich
komputerów jest więcej:
- Karty Intel 7260, 3160, 3168, pierwsze 7265 (wiele laptopów z lat 2013–2016) i karty sprzed 2011 mają w jądrze sterownik, ale K1 nie miał ich plików od
  producenta — bez pliku karta nie działa wcale.
- Karty Wi-Fi na USB były świadomie poza zakresem (ADR 0041 T2), a to one ratują komputer, którego wbudowana karta nie działa.
- Telefon z Androidem udostępnia internet przez RNDIS, którego jądro K1 nie miało.
- Ustawienia nie pokazywały karty USB bez sterownika. Użytkownik widział „brak karty”, choć ją włożył.

## Decyzja
1. **Karty Wi-Fi na USB** z rodzin, które obsługuje jądro (Atheros, Ralink, MediaTek, Realtek), z plikami producentów. To zmienia T2 z ADR 0041.
2. **Zgoda jak dla przewodowej z USB** (ADR 0120): karta Wi-Fi z USB włożona w czasie pracy czeka wyłączona na „Pozwól”. Karta bez zgody nie włącza
   radia i nie szuka sieci.
3. **Jedna karta Wi-Fi naraz** (`k1_wifi_wybor`): karta z USB ze zgodą przed wbudowaną — kto ją wkłada, zwykle ma powód. Po wyjęciu wraca wbudowana.
4. **„Płyta ze sterownikami”:** wiele kart USB zgłasza się najpierw jako napęd CD ze sterownikami dla Windowsa. Nadzorca zna cztery takie
   identyfikatory (`k1_usb_plyta`) i wysyła im dwie stałe komendy SCSI: „zezwól na wyjęcie” i „wysuń płytę”. Nie czyta nic z tej płyty. Każde
   włożenie to najwyżej jedna próba. Klatka nadzorcy (ADR 0112) dostaje na to dwa numery `ioctl`: przejęcie urządzenia i jeden transfer.
5. **Internet z telefonu:** `USB_NET_RNDIS_HOST`. Telefon to dla K1 nowa karta przewodowa: pyta o zgodę, a w Ustawieniach nazywa się „Telefon:
   internet przez USB”. iPhone używa własnego protokołu i czeka na osobny krok.
6. **Karta USB bez sterownika** jest na liście w Ustawienia → Sieć z identyfikatorem i napisem „Brak sterownika”.
7. **Radeony GCN 1 i 2** (HD 7000, R7 i R9 200, Kaveri, Kabini) dostaje amdgpu, jak domyślnie w jądrze 7.x: rozdzielczość, jasność, sen, a w laptopie
   z dwiema kartami druga może spać. Szybkiej grafiki tam nie ma — pośrednik odmawia kartom sprzed GCN 3, a Ustawienia mówią to wprost.
8. **Starszy sprzęt:** dyski za kontrolerami IDE (`ATA_PIIX`, `PATA_ATIIXP`), USB 1.1 Intela i VIA (`USB_UHCI_HCD`), laptopy Sony, Eee PC, Xiaomi i Redmi,
   klawiatury Apple, więcej przejściówek USB–Ethernet i poprawki producenta dla kart przewodowych Realteka.

## Odrzucone
- **Łatka jądra przełączająca „płytę ze sterownikami”** — `unusual_devs.h` zna te same identyfikatory, ale łatki K1 nie zmieniają nagłówków (ADR 0119).
- **Program `usb_modeswitch`** — obcy kod z setkami przepisów; K1 potrzebuje jednego.
- **Wszystkie sterowniki, które ma jądro.** Każdy to kod z pełnymi prawami. Weszły tylko rodziny, które naprawdę stoją w komputerach zdolnych uruchomić K1
  (64 bity, UEFI albo BIOS). Bez kart sprzed 802.11n na USB, sterownika radeon (karty sprzed 2012), ath11k, ath12k, `brcmfmac`, modemów komórkowych.

## Skutki
- `bzImage` rośnie z 42,6 do 45,7 MB, a jądro zajmuje ok. 14 MiB pamięci więcej na każdym komputerze: pliki producentów leżą w niej cały czas (R125).
- Karta Wi-Fi z USB to nowe wejście dla ramek z powietrza i dla udawanych urządzeń (R66, R70): zgoda, jedna karta naraz i radio wyłączone przy kablu.
- W QEMU sprawdzone: telefon (RNDIS), „płyta ze sterownikami”, karta bez sterownika, dysk IDE i USB 1.1 (`test-zgodnosc.sh`), a wybór i zgoda także na
  hoście (`test_usb_siec`, `test_siec`). Prawdziwych kart Wi-Fi na USB i starych Radeonów QEMU nie udaje — czekają na kogoś, kto je ma.
