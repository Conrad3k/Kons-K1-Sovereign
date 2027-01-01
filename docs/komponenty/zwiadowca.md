# Komponent: zwiadowca (czyta nośniki dla nadzorcy)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE; PRZETESTOWANE na hoście (`test_zwiad`, `fuzz_zwiad`) i w QEMU (klatka i próba w `test-m1.sh`, każdy start z nośnika, `test-m6.sh`, `test-obok.sh`, `test-ratunek.sh`) |
| **Pliki** | `src/zwiadowca/main.c` (program), `src/nadzorca/zwiad.c` (pytania i odbiór), `src/wspolne/k1_zwiad.{c,h}` (format, sprawdzanie odpowiedzi) |
| **Decyzje** | ADR 0122 |

## Cel
Przeczytać za nadzorcę to, czego K1 nie wytworzył. Nadzorca jest rootem, więc sam takich danych nie dotyka.

| Pytanie | Co czyta | Kto pyta |
|---|---|---|
| `K1_ZWIAD_EFI` | partycja K1-EFI: układ, `grubenv`, manifesty miejsc A i B | start, wybór nośnika, aktualizacja, obraz bazowy stref |
| `K1_ZWIAD_TABLICA` | tablica partycji dysku; oddaje gotową nową, w której K1-DANE sięga końca dysku | powiększanie K1-DANE |
| `K1_ZWIAD_PLYTA` | blok „K1P1” płyty albo pendrive'a z nagranym ISO: gdzie leżą części partycji K1-EFI (ADR 0136) | start, źródło dla Instalatora, obrazy stref i sterowników |
| `K1_ZWIAD_WPISY` | wpisy startowe UEFI (`Boot####`), do 64 naraz | wpis „Kons K1”, dwa systemy na jednym komputerze, raport |

## Granica zaufania
Nośnik i wpisy są wrogie. Zwiadowca może zostać przejęty i wtedy odpowie, co zechce. Dlatego:
- **jeden proces na jedno pytanie**, z jednym nośnikiem otwartym tylko do odczytu; po odpowiedzi albo po 10 s już go nie ma;
- **nadzorca sprawdza odpowiedź pole po polu** (`k1_zwiad_*_dobra`): powtórzone pytanie, zakresy, długości, teksty zakończone zerem i bez znaków
  sterujących, zera w miejscach zarezerwowanych, sumy kontrolne tablicy, granice partycji. Jedno złe pole odrzuca całość;
- odpowiedź ma stały układ. Nie ma w niej niczego, co trzeba by dopiero odczytać.

Podpisów zwiadowca nie rozstrzyga: jądro i rdzeń sprawdza firmware z GRUB-em i dm-verity, aktualizację — instalator.

## Uprawnienia
| UID | seccomp (poza bazą) | Landlock | cgroup | deskryptory |
|---|---|---|---|---|
| 114 | `pread64` | brak ścieżek | 4 MiB, 1 proces, 5 s procesora; `RLIMIT_FSIZE` 64 KiB | fd 3: memfd pytania i odpowiedzi, fd 4: nośnik tylko do odczytu (przy wpisach: nic); 8 deskryptorów |

## Przebieg
1. Nadzorca wpisuje pytanie do memfd o rozmiarze odpowiedzi i uruchamia zwiadowcę (`zwiad.c`). Pytania są tylko jedno po drugim.
2. Zwiadowca czyta pytanie, potem nośnik, i wpisuje odpowiedź w to samo miejsce. Nagłówek z wynikiem pisze na końcu.
3. Nadzorca czeka na koniec procesu (jego dziennik się zamyka), najwyżej 10 s, potem kończy go `SIGKILL`.
4. Kopiuje odpowiedź do swojej pamięci i dopiero tę kopię sprawdza. Zła odpowiedź znaczy to samo co uszkodzony nośnik.

Budowa pilnuje, że nadzorca nie woła czytników sam (`scripts/sprawdz-wywolania.py`, tabela `OBCE_DANE`).

## Testy
- `test_zwiad`: dobre odpowiedzi; NEGATYWNE: inne pytanie, zły wynik, liczby poza zakresem, tekst bez zera i ze znakiem sterującym, śmieci w polach
  zarezerwowanych, tablica ze złą sumą, wpis z partycją zero.
- `fuzz_zwiad`: dowolne bajty jako odpowiedź; każda przyjęta mieści się w granicach.
- `test-m1.sh`: klatka (UID, seccomp, bez ścieżek) i próba w klatce; każdy start z nośnika przechodzi przez zwiadowcę.
