# 0126. Rodziny kart graficznych w jednej tabeli

- Status: Przyjęty; wdrożony w 0.31.5
- Data: 2026-12-26
- Dotyczy: ADR 0049 pkt 7 (most native context), 0079 (karty AMD), 0080 (która karta), 0097 (lista wywołań karty); RYZYKA R100, R128; prośba
  właściciela

## Kontekst
Szybka grafika zna dziś dwa sterowniki karty: i915 (Intel) i amdgpu (AMD). Następne w kolejce to nowe karty Intela (sterownik `xe`) i NVIDIA
(`nouveau`). Właściciel poprosił o przegląd całej drogi i o taką budowę, żeby nowy sterownik albo karta kosztowały jak najmniej pracy i żeby przy tym
jak najmniej mogło się zepsuć.

### Wynik przeglądu
| Co znaleziono | Skutek | Co z tym |
|---|---|---|
| Wiedza o karcie była w dziewięciu miejscach: porównania z „amdgpu” i „i915” w nadzorcy, pośredniku, VMM-ie, ekranie i dekoderze filmów | nowy sterownik wymagał znalezienia ich wszystkich; pominięte psuło coś dopiero na prawdziwej karcie | jedna tabela, pilnuje jej skrypt (pkt 1, 6) |
| Prośby i915 leżały w części wspólnej pośrednika, amdgpu obok jako wyjątek z własną drogą do karty | testy z silnikiem testowym znały tylko i915 | rodzina = własny plik i jedna droga do karty (pkt 2) |
| Klatka pośrednika miała jedną listę 33 wywołań dla obu sterowników | pośrednik karty Intela mógł wołać amdgpu i odwrotnie | lista na rodzinę (pkt 3) |
| Nadzorca pytał przy starcie tylko jedną kartę | laptop, którego karta ekranu nie oddziela stref, rysował procesorem, choć druga karta umie | pyta następną (pkt 4) |
| Karta bez mostu wyglądała w Ustawieniach jak brak karty | nie było wiadomo, czego brakuje | osobny powód „jeszcze nie działa” (pkt 4) |
| Sprawdzanie nagłówka prośby było napisane dwa razy | poprawka w jednym miejscu omijała drugie | jedno, wspólne (pkt 2) |

Wąskie gardła, które zostają (mierzone na sprzęcie, nie w emulacji): pośrednik strefy pracuje w jednym wątku, a strumień próśb przechodzi przez
gniazdo zamiast pierścienia w pamięci wspólnej (ADR 0099 pozwala już wysyłać następny bez czekania); filmy na kartach Intela od ok. 10. generacji
rozpakowuje procesor (i965 ich nie zna); warstwę karty dostaje jedno okno naraz.

## Decyzja
1. **Jedna tabela** `K1_RODZINY_KART` (`src/wspolne/k1_rodziny_kart.h`): wiersz na sterownik jądra ze wszystkim, co K1 o nim wie — czy ma most, siła,
   ile plików karty potrzebuje pośrednik, typ kontekstu Mesy, droga filmów, warstwa ekranu, sposób czytania bufora i pomiaru. Nadzorca, pośrednik,
   VMM, ekran i dekoder filmów pytają tabelę; nikt nie porównuje nazw sterowników.
2. **Rodzina to osobny plik** nazwany jak sterownik: `src/posrednik/<sterownik>.c` (`struct rodzina`) i `src/wspolne/k1_posr_<sterownik>.{h,c}` (format
   i sprawdzanie próśb). Część wspólna (kanał, strumień, bufory, płoty) nie zna żadnego sterownika. Nagłówek prośby i miejsce odpowiedzi sprawdza
   wspólne `k1_posr_sprawdz`.
3. **Klatka według karty**: pośrednik dostaje tylko wywołania swojej rodziny i trzy wspólne (`klatka_posrednika`, `src/nadzorca/ioctle_karty.h`).
4. **Pytanie do każdej karty po kolei**: gdy karta mówi „nie oddzielam stref”, nadzorca pyta następną. Wiersz `BEZ` to karta znana, ale bez mostu:
   Ustawienia mówią wtedy, że szybka grafika na tej karcie jeszcze nie działa.
5. **Kontrakt rodziny to test** (`test_rodziny_kart`): prawdziwy kod pośrednika z udawaną kartą, ta sama droga dla każdej rodziny — kontekst, bufory,
   paczka pracy z płotem, bufor wspólny dwóch programów, odmowy, zawieszenie, koniec. Na karcie nie może nic zostać, a każde wywołanie musi być na liście klatki.
6. **Komplet pilnuje skrypt** (`scripts/sprawdz-karty.py`, część `sprawdz-czytelnosc.py`): mówi, czego brakuje rodzinie i gdzie to dopisać, oraz znajduje
   kod, który wie o karcie poza tabelą. `--plan <sterownik>` wypisuje całą pracę dla rodziny bez mostu.

## Dlaczego xe i NVIDIA mają dziś tylko wiersz
Most native context istnieje po stronie Mesy (26.2.6, ta z obrazu stref) tylko dla i915 i amdgpu (oraz dwóch kart ARM). Dla `xe` i `nouveau` nie ma
ani typu kontekstu, ani sterownika „virtio”. Pisanie własnego protokołu oznaczałoby własną gałąź Mesy do utrzymania. Dlatego K1 ma gotowe miejsce,
a sterowników jądra nie włącza na zapas: bez mostu dodałyby tylko kod w zasięgu ataku. Obraz na takich laptopach daje `simpledrm`.

## Skutki
- Nowa karta rodziny, którą K1 zna, nie wymaga zmian. Nowy sterownik: wiersz, plik rodziny, format próśb, lista wywołań, część capsetu i testy.
- Komunikat `POSR_AMD` to teraz `POSR_CECHY` (ten sam numer, liczby rodziny). Rozmawiają nim tylko części jednego wydania.
- Prawdziwe karty sprawdza właściciel na sprzęcie (IdeaPad — Intel, Zephyrus — AMD); żadnej z nich nie ma w emulacji.
