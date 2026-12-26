# 0122. Nadzorca nie czyta sam obcych danych

- Status: Przyjęty; wdrożony w 0.31.0
- Data: 2026-12-26
- Dotyczy: ADR 0007 (klatki), 0041 (Wi-Fi), 0072 (mapa dysków, wpis startowy), 0112 (klatka nadzorcy); RYZYKA R23; prośba właściciela

## Kontekst
Nadzorca jest rootem i trzyma deskryptory dysków, kart i sieci. Do 0.30.3 sam czytał też dane, których K1 nie wytworzył: partycję K1-EFI
z podłączonego nośnika, tablicę partycji, wpisy startowe UEFI zapisane przez inne systemy i wyniki szukania sieci Wi-Fi, w których są ramki
z powietrza. Każdy z tych czytników jest krótki i sprawdzany fuzzingiem, ale błąd w którymkolwiek byłby od razu błędem roota.

## Decyzja
1. **Zwiadowca czyta, nadzorca sprawdza odpowiedź.** Nowa usługa w klatce (UID 114) dostaje jedno pytanie i jeden nośnik tylko do odczytu, odpowiada
   strukturą o stałym układzie i kończy się. Nadzorca przed użyciem sprawdza każde pole: zakresy, długości, teksty, zera w miejscach
   zarezerwowanych. Sama odpowiedź nie zawiera żadnych bajtów, których nadzorca musiałby szukać albo rozwijać.
2. **Jeden proces na jedno pytanie.** Nośnik, który przejmie zwiadowcę, zyskuje proces bez uprawnień, z jednym otwartym do odczytu nośnikiem, i to
   na najwyżej 10 sekund. Następne pytanie dostaje już nowy proces.
3. **Trzy pytania:** partycja K1-EFI (układ, `grubenv`, manifest), tablica partycji przy powiększaniu K1-DANE, wpisy startowe UEFI.
4. **Wyniki szukania Wi-Fi czyta usługa siec**, która i tak czyta opisy sieci. Nadzorca kopiuje surowe odpowiedzi jądra, nie zaglądając do nich.
5. **Podpis przed treścią.** Katalog Sklepu nadzorca czyta dopiero, gdy sam sprawdzi podpis całego pliku; wcześniej nie patrzy na żadne pole.
6. **Pilnuje tego budowa.** `scripts/sprawdz-wywolania.py` sprawdza w gotowym programie, że nic w nadzorcy nie woła czytników obcych danych.

## Odrzucone
- Stała usługa zamiast procesu na pytanie: przejęta przez jeden nośnik, kłamałaby o wszystkich następnych.
- Czytanie w istniejącym czytniku pendrive'ów: tamten zna pliki użytkownika i żyje, dopóki nośnik jest w komputerze.
- Zwiadowca dla sysfs i TPM: pierwsze pisze jądro, drugie są krótkie i o stałej długości; zostają w nadzorcy (R23, R112).

## Konsekwencje
- Start pyta zwiadowcę o nośnik startowy, a wpisy UEFI o drugi proces: kilkanaście milisekund.
- Gdy zwiadowca nie odpowie albo skłamie, nadzorca traktuje nośnik jak uszkodzony: nie startuje z niego, nie aktualizuje, nie zmienia tablicy.
- W nadzorcy zostają: sysfs, odpowiedzi TPM, powiadomienia jądra o stałym układzie i komunikaty 32 B od usług.
