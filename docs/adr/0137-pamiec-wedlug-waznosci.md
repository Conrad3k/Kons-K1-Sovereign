# 0137. Pamięć komputera według ważności okien

- Status: Przyjęty; wdrożony w 0.33.6 (Beta); pkt 2 i 4 i progi zmienia ADR 0139 (podział z planem), a wyzwalacz z pkt 5 działa naprawdę
  dopiero od 0.33.7 — jądro go odrzucało, bo był zakładany po zamknięciu klatki nadzorcy
- Data: 2027-01-01
- Dotyczy: ADR 0044 (zmienia T3 i T6; T1, T2, T4, T5 zostają), ADR 0051 (pełny ekran), ADR 0070 (pamięć na start);
  RYZYKA R89, R90; zgłoszenie #218

## Kontekst
Rozdzielacz z 0.10.1 raz na sekundę dzielił pamięć między K1 i strefy według jednej zasady: „sesja z fokusem na końcu”. Przy kilku
aplikacjach ze Sklepu naraz okazało się to za proste. Pomiar zasady na hoście (symulacja: 8 GB, Firefox, Discord, Spotify
i LibreOffice): okno, do którego użytkownik wraca i które potrzebuje 1500 MiB, po minucie miało 258 MiB wolnego, bo:
- okno widoczne, grające i schowane były dla K1 tym samym („w tle”);
- balon rósł wszędzie o 256 MiB na sekundę, a malał dopiero, gdy K1 miał nadmiar — po zmianie okna pamięć nie wracała;
- balon, którego gość nie oddaje, liczył się w nieskończoność jako „już poproszone”, więc K1 nie prosił nikogo innego;
- każda strefa mogła urosnąć do całej pamięci komputera — także Spotify;
- balon pracował w tym samym wątku, co obraz i dźwięk strefy: oddanie gigabajta zatrzymywało okno;
- K1 dowiadywał się o braku pamięci po sekundzie, a zamykał sesję od razu (SIGKILL), bez szansy na zapisanie czegokolwiek.

## Decyzja
1. **Cztery klasy ważności** (`enum pamiec_klasa`, jedna tabela `KLASY`): okno z fokusem, widoczne, grające (słychać je albo pobiera
   dla K1, choć nikt go nie widzi), schowane. Klasa mówi, ile wolnej pamięci gość zachowuje, kiedy dostaje ją z powrotem i jak szybko
   K1 może brać. Fokus mówi gui (jak dotąd), resztę VMM nowym komunikatem `STREFA_WAZNOSC` (podpowiedź: gość, który kłamie, szkodzi
   najwyżej podziałowi, nigdy granicy — ta jest w klatce).
2. **Od razu, nie co sekundę:** zmiana okna, zmiana ważności i nacisk na pamięć uruchamiają podział natychmiast (nie częściej niż co
   0,2 s). Okno, do którego użytkownik wraca, dostaje pamięć w tym samym kroku, w którym zabiera się ją schowanym.
3. **Obietnica balonu ma termin:** balon, który przez 5 s się nie ruszył, przestaje się liczyć; K1 bierze od następnego, a tego pyta
   znów po 10 s.
4. **Ścisk schowanych:** gdy wolna pamięć gości się skończyła, K1 zabiera schowanym po trochu (192 MiB/s) także pamięć używaną — ich
   jądro pakuje ją wtedy w zram. Kończy się, gdy programy w środku zaczynają na pamięć czekać dłużej niż 150 ms na sekundę.
5. **Nacisk zamiast odpytywania (PSI):** `CONFIG_PSI=y` w jądrze K1 i strefy. Jądro K1 budzi nadzorcę, gdy programy czekają na pamięć
   (wyzwalacz w `memory.pressure` korzenia cgroup); strefa mówi to samo o swoich programach (`/proc/pressure/memory` → port
   sterowania → `STREFA_WAZNOSC`).
6. **Własna górna granica aplikacji:** ostatnia kolumna `K1_STREFY` (MiB; 0 — cała pamięć komputera bez rezerwy). Przeglądarka
   16 GiB, Discord i LibreOffice 4 GiB, Spotify 3 GiB, pobieranie 1 GiB.
7. **Balon ma własny wątek** w VMM: kolejki pod zamkiem maszyny, oddawanie stron bez niego. Zram w strefie — najwyżej 4 GiB.
8. **Najpierw prośba, potem koniec:** przy krytycznym braku K1 prosi schowaną strefę o zamknięcie jak przycisk „X” i daje jej 15 s;
   SIGKILL dostaje dopiero, gdy nie zdąży albo K1 zostało mniej niż ósma część rezerwy.

Odrzucone teraz: **virtio-mem** (dokładanie i odbieranie pamięci blokami, bez balonu) — to inna droga pamięci w VMM i w gościu,
osobny etap i osobny ADR; **`memory.max` zmieniane w locie** — dalej wyścig z ADR 0044 T4.

## Konsekwencje
- Ta sama symulacja po zmianie (`test_pamiec_przebieg`): okno, do którego użytkownik wraca, ma swoje 1500 MiB po 2 s.
- Schowana aplikacja pod ściskiem wraca do pełnej szybkości chwilę po pokazaniu okna (rozpakowanie zram) — koszt po stronie tego, czego
  nikt nie widzi.
- Drzwi w jedną stronę: brak — żaden zapis na dysku się nie zmienia; VMM i gość przychodzą w jednym wydaniu z nadzorcą.
- Progi są z symulacji i emulacji; na laptopach dostraja je tabela `KLASY` (zgłoszenia właściciela).
