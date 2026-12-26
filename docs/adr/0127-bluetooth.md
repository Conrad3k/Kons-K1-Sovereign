# 0127. Bluetooth: usługa w klatce, jądro tylko do radia

- Status: Przyjęty; wdrożony w 0.31.5
- Data: 2026-12-26
- Dotyczy: ADR 0007 (klatki), 0015 (skarbiec), 0039 (gniazda otwiera nadzorca), 0041 (Wi-Fi, pliki od producentów), 0054 (usługa dźwięku),
  0112 (klatka nadzorcy); RYZYKA R144–R146; prośba właściciela

## Kontekst
Właściciel poprosił o Bluetooth: sterowniki i pigułkę na górnym pasku. Bluetooth to radio, z którym rozmawia każdy w zasięgu, bez pytania o zgodę.
Zwykle czyta je w Linuksie jądro razem z demonem z pełnymi prawami. K1 ma ten sam wybór co przy Wi-Fi: kto czyta to, co przyszło z powietrza.

## Decyzja
1. **Jądro robi radio i klucze, usługa resztę.** Jądro zna kartę, połączenia (HCI, L2CAP) i parowanie (SSP, SMP). Protokoły urządzeń — lista usług,
   opis klawiatury, klawisze, rozmowa ze słuchawkami, kodowanie dźwięku — czyta usługa `bluetooth` w klatce. Sterowniki jądra dla nich (HIDP,
   RFCOMM, BNEP) są wyłączone.
2. **Usługa nie otwiera gniazd.** Robi to nadzorca: sterowanie kartą, trzy gniazda nasłuchu (klawiatura: 17 i 19, dźwięk: 25) i połączenie na
   prośbę, tylko z tymi kanałami i z listą usług (`k1_bt_psm_dobry`). Szyfrowanie ustawia nadzorca, zanim odda gniazdo: bez klucza z parowania
   nikt nie dojdzie do klawiatury ani dźwięku. Usługa nie ma `socket`, `bind`, `connect` ani `setsockopt`.
3. **Klawiatura i mysz przez `/dev/uhid`.** Węzeł daje nadzorca, a usługa prosi najwyżej o cztery naraz. Opis urządzenia (HID) sprawdza usługa, zanim odda go jądru:
   przechodzi tylko klawiatura, mysz i klawisze multimediów. Dalej to zwykłe urządzenie wejścia dla `wejscie`.
4. **Paruje tylko człowiek.** Klucz zostaje wyłącznie urządzeniu wskazanemu w Ustawieniach, w czasie parowania. Karta nie jest widoczna dla obcych
   i nie przyjmuje parowania z zewnątrz. Numer do porównania albo wpisania rysuje okno K1. Okienko na pasku może tylko włączyć radio, połączyć
   i rozłączyć.
5. **Klucze są w skarbcu**, w jednym obiekcie usługi (profil 33). Przed odblokowaniem skarbca Bluetooth nie działa.
6. **Dźwięk przez usługę dźwięku.** Słuchawki są kolejnym wyjściem K1 z własną głośnością, korektorem i sceną. Usługa dźwięku pisze gotowe próbki
   do pierścienia, `bluetooth` koduje je (SBC, własny koder) i wysyła. Karta dźwiękowa wtedy milczy; po rozłączeniu dźwięk wraca do niej.
7. **Pigułka tylko z kartą.** Bez karty Bluetooth pasek i Ustawienia wyglądają jak dotąd.

## Co to zmienia w klatce nadzorcy (ADR 0112)
Nadzorca dostaje `CAP_NET_BIND_SERVICE`: jądro wymaga jej do nasłuchu na kanałach poniżej 4097. K1 nie ma w sieci żadnego nasłuchu, a rodziny
i rodzaje gniazd dalej ogranicza filtr. Dochodzi `listen`; `accept4` ma tylko klatka usługi, a w filtrze nadzorcy jest dlatego, że dzieci po nim dziedziczą.
Cena: przejęty nadzorca mógłby słuchać na przypadkowym porcie TCP (wybranego portu dalej nie zajmie, pilnuje tego Landlock). Żadna usługa
nie ma `listen`, a `accept4` ma tylko `bluetooth` (`test_filtr`).

## Odrzucone
- **BlueZ** (demon Linuksa): D-Bus, biblioteki współdzielone i ponad sto tysięcy wierszy — nie pasuje do świata natywnego.
- **HIDP w jądrze**: opis klawiatury z powietrza czytałoby jądro.
- **Bluetooth w strefie**: karta USB w maszynie strefy wymagałaby IOMMU, a klawiatura musi działać dla K1, nie dla strefy.

## Ograniczenia
- Bez mikrofonu słuchawek (HFP), przycisków słuchawek (AVRCP), kodeków AAC i aptX, przesyłania plików i internetu z telefonu.
- Klawiatura Bluetooth nie działa na ekranie hasła przy starcie, bo jej klucz jest w zamkniętym skarbcu, ani w GRUB-ie i firmware.
- Stare karty Atheros AR3011 i AR3012 (sterownik `ath3k`) nie mają pliku producenta w K1.
- Głośność słuchawek po starcie zaczyna od wartości domyślnej.

## Skutki
- Nowy profil danych 33 i komunikaty 341–353. Starsze K1 nie zna obiektu profilu 33 i go nie rusza, więc powrót do Głównej jest możliwy.
- Jądro rośnie o podsystem Bluetooth i pliki kart; zajmuje przez to ok. 23 MiB pamięci więcej, na każdym komputerze. Kod czytający radio przed parowaniem (HCI, L2CAP, SMP) jest w jądrze: R144.
- Test udaje kartę przez `hci_vhci`; sterownik jest tylko w jądrze testów (`jadro/k1-zamkniete.config`). Prawdziwe karty sprawdza właściciel.
