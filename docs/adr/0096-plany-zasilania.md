# 0096. Plany zasilania, usypianie kart i klatki, których nikt nie zobaczy

- Status: Przyjęty; wdrożony w 0.25.12
- Data: 2026-12-21
- Dotyczy: ADR 0092 (prywatna zapisywalna kopia sysfs w nadzorcy), ADR 0088 (odświeżanie ekranu w EDID strefy),
  ADR 0077 i 0079 (karty AMD), ADR 0090 pkt 3 (bez drzwi w jedną stronę); zgłoszenia #45, #123, #127

## Kontekst
Pobór mocy i płynność grafiki poprawialiśmy od 0.20 po kawałku, a laptop z dwiema kartami (Zephyrus G14 2022) dalej brał
za dużo. Przegląd całej drogi — aplikacja w strefie, Mesa, VMM, pośrednik, karta, ekran — i tego, co w tym czasie robi
reszta komputera, pokazał cztery rzeczy:
1. **Limity mocy laptopa trzyma jego firmware, a K1 go nie słuchał.** Bez sterownika platformy ASUS nie ma w jądrze
   profilu pracy (`platform_profile`): laptop zostawał w tym, co ustawił Windows, z wentylatorami i limitami włącznie.
2. **Procesor na baterii dalej przyspieszał do turbo**, a na laptopach bez EPP (X230) nic nie zależało od zasilania.
3. **Strefy rysowały klatki, których nikt nie widzi:** okno zakryte w całości innym oknem rysowało dalej w pełnym tempie,
   a na ekranie 120 Hz przeglądarka na baterii rysowała 120 klatek na sekundę. Najdroższa w klatce jest praca strefy
   i karty, nie składanie obrazu — pominięcie klatki w ekranie nic nie daje, jeśli strefa i tak ją narysowała.
4. **Urządzenia USB w środku laptopa** (kamera, Bluetooth, czytnik palców), do których K1 nie ma sterownika, nie
   zasypiały nigdy i trzymały obudzony cały kontroler USB.

Właściciel poprosił o plany zasilania w Ustawieniach → Bateria, wybierane jak skala w Ekranie, i o to, żeby K1 mówił,
która karta śpi i dlaczego, także na komputerze bez baterii (#123).

## Decyzja
1. **Cztery pozycje na liście:** Automatyczny (domyślny: na baterii Oszczędzanie energii, z zasilaczem i bez baterii
   Zrównoważony), Oszczędzanie energii, Zrównoważony, Wysoka wydajność. Plan to **jeden wiersz tabeli** `nastawy`
   (`src/wspolne/k1_energia.c`), czysty i sprawdzany na hoście:

   | Plan w mocy | EPP | governor (bez EPP) | profil laptopa | turbo | klatki stref |
   |---|---|---|---|---|---|
   | Oszczędzanie energii | `power` | `schedutil` | `low-power` / `quiet` | nie | do 60/s |
   | Zrównoważony (zasilacz) | `balance_performance` | `schedutil` | `balanced` | tak | jak ekran |
   | Zrównoważony (bateria, wybrany ręcznie) | `balance_power` | `schedutil` | `balanced` | tak | jak ekran |
   | Wysoka wydajność | `performance` | `performance` | `performance` / `balanced-performance` | tak | jak ekran |

   Governora `powersave` bez EPP nie ma: trzyma procesor na najniższej częstotliwości, więc ta sama praca trwa dłużej
   przy świecącym ekranie. Taktowaniem karty graficznej plan nie steruje — sterowniki (DPM, RPS) same schodzą do
   najniższego, gdy karta nic nie robi, a wymuszenie `low` albo `high` psuje jedno i drugie.
2. **Ustawia tylko nadzorca** (`energia.c`), przez prywatną zapisywalną kopię montowania sysfs jak w ADR 0092: przy
   starcie, po zmianie planu i po podłączeniu albo odłączeniu zasilacza. Ustawienia tylko proszą (`ENERGIA_USTAW`:
   numer planu z listy); żadna usługa ani strefa nie dostaje ścieżki.
3. **Jądro:** `ASUS_WMI`, `ASUS_NB_WMI`, `ASUS_ARMOURY`. Z ustawień firmware (`asus-armoury`) K1 **tylko czyta** —
   `dgpu_disable` (druga karta odłączona: tryb „Eco” z Windowsa). Nie zapisuje ich: zmiana trybu kart wymaga ponownego
   uruchomienia i potrafi zostawić laptop bez obrazu.
4. **Druga karta graficzna:** „Śpi, gdy nie jest potrzebna” (domyślnie) albo „Zawsze gotowa” (`power/control` = `on`;
   nigdy dla karty ekranu, ta i tak pracuje). K1 mówi o każdej karcie, co robi i dlaczego — z plików, które jądro trzyma
   samo (`power_state`, `power/runtime_status`), więc pytanie nie budzi śpiącej karty. Karty odłączonej przez „Eco” nie
   ma na magistrali; o niej K1 mówi osobno.
5. **Wybór w skarbcu** osobnym obiektem (`K1_OB_ENERGIA`, „K1E1”), nie polem ustawień ekranu: K1 bez planów go nie rusza
   i nie przeszkadza mu, więc powrót do starszej wersji jest bezpieczny.
6. **Klatki stref** (`src/ekran/klatki_stref.c`):
   - okno strefy zakryte w całości jednym nieprzezroczystym oknem przez sekundę dostaje `WIDOCZNOSC` 2 i wstrzymuje
     klatki tak samo jak zminimalizowane; pokazane choć w części — rysuje od razu;
   - limit planu idzie do stref jako **niższe odświeżanie ich ekranu** (`KLATKI_STREF` od nadzorcy, `WITAJ` e → EDID
     gościa): kompozytor strefy i aplikacja same liczą mniej klatek, zamiast rysować je na darmo. Ekran K1, wskaźnik
     i okna K1 zostają przy pełnym odświeżaniu.
7. **Składanie:** pod nieprzezroczystym oknem ekran nie składa tapety ani niższych okien (`scena.c`).
8. **USB:** urządzenie bez sterownika na żadnym interfejsie, które nie jest klawiaturą, myszą ani koncentratorem, dostaje
   `power/control` = `auto` pół minuty po starcie albo 10 s po podłączeniu.

## Konsekwencje
- Automatyczny plan na baterii wyłącza turbo i ogranicza sesje do 60 klatek na sekundę. Kto chce na baterii pełnej
  płynności, wybiera Zrównoważony.
- Na komputerze bez baterii sekcja Ustawień nazywa się „Zasilanie” i ma tylko plan i karty; z baterią — zakładki
  „Stan | Zasilanie”.
- Sterownik ASUS przy starcie ustawia profil zrównoważony (potem plan) i przejmuje klawisz trybu wentylatorów (Fn+F5) —
  naciśnięcie zmienia profil do najbliższej zmiany planu albo zasilania.
- Poboru mocy nie widać w QEMU. Testy sprawdzają, że plan dochodzi tam, gdzie trzeba (host: `test_energia`,
  `test_komunikat`; QEMU: `test-m4`, `test-strefa`); waty mierzy właściciel — raport z Ustawień → Informacje mówi, co jest
  ustawione i ile bierze procesor, karty i cały laptop.
- „Później”: niższe odświeżanie samego ekranu na baterii bez udziału użytkownika (120 → 60 Hz; ręcznie — Ustawienia → Ekran) i oszczędzanie panelu AMD (ABM).
