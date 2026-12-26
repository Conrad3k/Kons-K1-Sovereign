# 0119. Własne łatki jądra, mikrokod procesorów Intela i wydanie bez portu szeregowego

- Status: Przyjęty; wdrożony w 0.31.0
- Data: 2026-12-26
- Dotyczy: ADR 0003 (jądro), 0047 (robot), 0059 (obraz wydania); RYZYKA R10, R67, R79, R126; prośba właściciela („niech ta paczka jądra będzie
  zaimplementowana tak, aby robot dalej mógł aktualizować system bez problemu”)

## Kontekst
K1 brał jądro z kernel.org bez żadnej zmiany. Dwóch rzeczy nie da się tak załatwić: strony z kodem łatki ITS zostają na części Inteli
zapisywalne i wykonywalne naraz (błąd Linuksa w jądrze bez modułów), a na próbę połączenia z zamkniętym portem jądro odpowiada RST, więc zdradza,
że komputer jest w sieci. Zapora w jądrze to za dużo kodu na jedną odpowiedź. Poprawki luk w samych procesorach (mikrokod) przychodzą zwykle
z BIOS-em, a starsze laptopy nowego BIOS-u już nie dostaną.

## Decyzja
1. **Łatki K1 leżą w `jadro/latki/`** i nakłada je budowa, na oba jądra. Każda załatwia jedną sprawę w kilku wierszach. Dziś są dwie: strony ITS
   tylko do odczytu i cisza na zamkniętych portach.
2. **Łatka nigdy nie zatrzymuje nowego jądra.** Gdy nie pasuje, budowa ją pomija; gdy jądro z łatkami się nie kompiluje, buduje się jeszcze raz bez
   nich. Budowa zostawia ostrzeżenie, a robot zakłada z niego Issue. Gdy Linux ma już tę samą zmianę, skrypt to pozna i powie.
3. **Kod K1 nie zakłada, że łatka jest.** Testy jej skutków czytają spis nałożonych łatek i bez niej sprawdzają zwykłe zachowanie jądra.
4. **Mikrokod Intela jest w jądrze K1** (`EXTRA_FIRMWARE`), z pakietu `intel-microcode` Debiana 13; nowszą wersję wpisuje robot. Tylko procesory
   laptopów i komputerów domowych, na których działają strefy. Mikrokod AMD był w K1 już wcześniej, z plików linux-firmware.
5. **Wydanie nie ma portu szeregowego** (`8250.nr_uarts=0` w linii poleceń wydania). Sterownik zostaje w jądrze dla kopii testowej, ale w wydaniu nie
   obsługuje żadnego portu.

## Odrzucone
- Osobne jądro wydania bez sterownika 8250: testowalibyśmy inne jądro, niż wydajemy.
- Łatka wymagana do budowy: poprawka bezpieczeństwa Linuksa czekałaby na człowieka.
- Zapora (nftables) dla samego RST: kilkadziesiąt tysięcy wierszy kodu osiągalnego z sieci.
- Mikrokod dla Xeonów: 15 MiB dla komputerów, na których K1 nie działa.

## Konsekwencje
- K1 nie odpowiada na żaden pakiet z sieci poza ARP o swój adres. Program w K1, który łączy się z zamkniętym portem na samym K1, czeka do limitu czasu,
  zamiast dostać odmowę; takich połączeń w K1 nie ma.
- Obraz jest większy o mikrokod (ok. 5 MiB przed kompresją jądra).
- Drzwi w jedną stronę: brak.
