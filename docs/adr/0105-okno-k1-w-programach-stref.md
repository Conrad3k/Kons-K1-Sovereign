# 0105. Okno plików K1 w programach stref: moduł GTK zamiast portalu

- Status: Przyjęty; wdrażany w 0.28.5
- Data: 2026-12-22
- Dotyczy: ADR 0052 pkt 14 (okno wyboru pliku w Firefoksie), ADR 0104, ADR 0103 pkt 8 (bez portalu D-Bus), ADR 0043 (strefa)

## Kontekst
„Otwórz” i „Zapisz jako” programu w strefie pokazują jego własne okno z folderami strefy. Użytkownik zna Pliki, nie `/home/k1`.
Sprawdzone na pakietach Debiana 13: LibreOffice w wersji GTK (167 MB) otwiera zwykłe okno GTK i nie zna portalu systemowego; wersja
Qt (266 MB) zna, ale wymaga demona D-Bus, przychodzi z własną Mesą i LLVM i wygląda obco obok GTK. Firefox i Chromium też rysują
to okno przez GTK 3, które leży w obrazie bazowym w jednej, znanej wersji.

## Decyzja
1. **Moduł GTK K1** (`src/strefa/modul/`, `libk1-pliki.so` w obrazie bazowym, `GTK_MODULES`): gdy program pokazuje okno wyboru pliku
   GTK, moduł nie dopuszcza do jego pojawienia się, prosi agenta w strefie o okno K1, a wynik oddaje programowi tak, jakby użytkownik
   wybrał plik w oknie GTK. Jeden moduł dla LibreOffice, Firefoksa i Discorda. Gdy agent nie odpowiada — zostaje okno GTK.
2. **Droga:** moduł → gniazdo agenta w strefie → port plików (nowe ramki: prośba o plik, prośba o miejsce, odpowiedź) → VMM → nadzorca
   → skarbiec → okno „Wybór pliku” K1. Prośba przechodzi tylko po geście użytkownika w tym oknie strefy (klik
   albo klawisz najwyżej 30 s wcześniej, późniejszy niż zamknięcie poprzedniego okna wyboru); jedna naraz. Fokusu nie sprawdzamy:
   gest mówi to samo, a program często prosi chwilę po nim, gdy użytkownik patrzy już gdzie indziej.
3. **„Otwórz”** daje strefie kopię wybranego pliku w folderze „Z K1”, z powiązaniem — zapis wraca do oryginału (ADR 0104 pkt 2).
4. **„Zapisz jako”** pokazuje foldery Plików i nazwę. Strefa dostaje pusty folder na jedną prośbę; pierwszy zapisany w nim plik K1
   tworzy w wybranym miejscu, a następne zapisy trafiają do niego. Nazwy folderów i plików z Plików strefa nie poznaje.
5. **LibreOffice w wersji GTK** jest pierwszą aplikacją Sklepu z pakietów Debiana.

Odrzucone: portal `org.freedesktop.portal.FileChooser` (własny serwer D-Bus w strefie, a LibreOffice GTK i tak go nie pyta);
podmiana funkcji przez `LD_PRELOAD` (nie działa w Chromium, które ładuje GTK przez `dlopen`).

## Konsekwencje
- Moduł zna układ prywatnej tabeli funkcji okna GTK 3.24. GTK 3 już się nie zmienia, wersja jest w `strefy/baza.txt`, a test hosta
  sprawdza moduł na bibliotece z obrazu. Gdy układ się nie zgadza, moduł nic nie robi — zostaje okno GTK.
- Moduł działa w strefie, więc K1 mu nie ufa: może najwyżej poprosić o okno, w którym wybiera użytkownik.
- Drzwi w jedną stronę: brak.
