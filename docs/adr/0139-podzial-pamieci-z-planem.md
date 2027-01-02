# 0139. Podział pamięci z planem

- Status: Przyjęty; wdrożony w 0.33.7 (Beta)
- Data: 2027-01-01
- Dotyczy: ADR 0137 (zmienia pkt 2 i 4, progi okienka; klasy, obietnica, PSI i prośba zostają), ADR 0044 (T3, T6), ADR 0099
  (pierwszeństwo procesora); RYZYKA R89, R90; zgłoszenie #218

## Kontekst
Właściciel na IdeaPadzie (4 GB), 0.33.6: Przeglądarka i Discord otwarte naraz prawie zatrzymały komputer; w trakcie zajęta była
prawie cała pamięć, a po starcie zużycie spadło do ok. 2 GB; Zasoby nie pokazywały, kto ją wziął. Przyczyny (z kodu i modelu na
hoście, `test_pamiec_starty`):
- każdy gość widział całą górną granicę (ok. 3 GB), więc trzymał w pamięci każdy przeczytany plik. Rozdzielacz zabierał nadmiar
  dopiero, gdy K1 schodził poniżej rezerwy — dwa startujące goście zajmowały cały komputer, zanim cokolwiek się stało;
- schowany, ale wciąż otwierający się Discord był do ściśnięcia jak każdy schowany: w modelu dostał 419 MiB, gdy potrzebował ok. 840;
  czytał w kółko te same pliki i zabierał procesor;
- alarm jądra o braku pamięci (PSI, ADR 0137 pkt 5) nie działał wcale: okno 1 s wymaga `CAP_SYS_RESOURCE`, a wyzwalacz był zakładany
  po zamknięciu klatki nadzorcy. Jądro odmawiało, a w logu został tylko jeden wiersz;
- wszystkie strefy miały to samo pierwszeństwo procesora.

## Decyzja
1. **Przydziały razem nie są większe niż to, co komputer ma dla stref.** Balon działa od startu, nie dopiero przy braku: gość widzi swój
   przydział, nie całą granicę. Gdy pamięci jest dużo (ponad 2 GiB ponad wygodę), balonu nie ma.
2. **Podział to plan** liczony od nowa: potrzeba każdego → wygoda według ważności → reszta według wag. Zamiast reguł „kto oddaje, gdy
   K1 spadnie poniżej rezerwy”. Plan nie zależy od tego, jak balony stoją teraz, więc bez zmian w potrzebach stoją w miejscu.
3. **Patrzy do przodu:** tempo wzrostu × 3 s, pamięć potrzebna przy poprzednim otwarciu, przydział gotowy przed startem jądra strefy,
   45 s ochrony otwierającej się sesji.
4. **Nikogo nie obcina się nagle:** z pamięci, którą gość trzyma, najwyżej jedna czwarta na sekundę; ścisk staje, gdy programy czekają,
   i nie wraca przez 30 s. Fokus i otwierająca się sesja nigdy nie są ściskane.
5. **„Mało pamięci” mówi prawdę:** dopiero gdy K1 ma mniej niż połowę rezerwy albo sesja, którą widać lub słychać, ma mniej, niż
   potrzebuje. Rezerwa jest po to, by z niej korzystać.
6. **PSI zakładany przed klatką nadzorcy**; test w systemie sprawdza, że jądro naprawdę budzi nadzorcę.
7. **Procesor:** VMM strefy schowanej i cichej ma na wątkach procesorów nice 5; wraca do 0, gdy znowu ją widać albo słychać. Klatka VMM-a dostaje
   `RLIMIT_NICE` = 20 (może wrócić do 0, nie wyżej) i w seccomp jedną nową wartość `setpriority`.
8. **Pulpit ma chronione 32 MiB na usługę** (`memory.min`: ekran, gui, wejście).
9. **Zasoby pokazują, kto zajmuje pamięć** — sesja z VMM-em, grafiką i filmami, a pliki do odzyskania osobno; przydział znika z okna.

Odrzucone: **`memory.high`/`memory.max` zmieniane w locie** (dalej wyścig z ADR 0044 T4, a gość zatrzymany w środku operacji); **kolejka
otwierania** („Discord poczeka, aż Przeglądarka skończy”) — użytkownik czekałby dłużej niż przy podziale; **zamrażanie schowanych
aplikacji** — Discord przestałby odbierać wiadomości; **virtio-mem** — dalej osobny etap.

## Konsekwencje
- Model 4 GB, obie aplikacje naraz: czekanie programów Discorda 37,3 GiB·s → 0; K1 nie schodzi poniżej 440 MiB wolnego.
- Gość ma mniej plików pod ręką, gdy komputer jest pełny: drugie otwarcie tej samej rzeczy częściej czyta z dysku.
- Drzwi w jedną stronę: brak. Układ `STREFA_PRZYDZIAL` zmienia się tylko między programami jednego wydania.
- Progi są z modelu i emulacji; płynność na IdeaPadzie ocenia właściciel.
