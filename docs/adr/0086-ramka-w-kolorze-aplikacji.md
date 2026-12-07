# 0086. Ramka okna strefy w kolorze aplikacji

- Status: Przyjęty; wdrożony w 0.20.0
- Data: 2026-12-06
- Dotyczy: ADR 0048 i ADR 0082 (ramka okna strefy w kolorach okna K1 — tu korekta: tło paska z obrazu strefy), ADR 0020
  p. 3 i ADR 0042 („Zaufana ramka”); RYZYKA R80; prośba właściciela z 2026-12-06 („okna aplikacji trzecich dostosowują
  kolor swej ramki do góry tego, co wyświetla aplikacja — pełna zgodność estetyczna; zmienia się w locie, nie w sposób
  zasobożerny; może być opóźnienie, ale z przejściem”)

## Kontekst
Od 0.17.0 (ADR 0082) pasek tytułu okna strefy ma tło okna motywu K1 — jasne albo ciemne. Pod nim zaczyna się obraz
aplikacji, który ma własny kolor: pasek kart Firefoksa, ciemna lista serwerów Discorda, nagłówek strony. Na granicy
widać dwa paski jeden pod drugim. Właściciel chce, żeby ramka przechodziła w aplikację: pasek tytułu w kolorze górnej
krawędzi tego, co aplikacja pokazuje.

## Decyzja
1. **Kolor z obrazu.** Ekran (`src/ekran/strefy_kolor.c`) bierze próbkę górnej krawędzi obrazu strefy — 64 piksele
   w wierszach 0 i 2 (równo rozłożone na szerokości), z tego, co ekran i tak trzyma: własnych pikseli okna albo bufora
   karty (`strefa_bufor.c`, ten sam odczyt co przy składaniu). Kolor paska to kolor większości: piksele dzielone na
   kubełki (po 4 bity na składową), wygrywa najliczniejszy, kolor = średnia jego pikseli (czysta reguła
   `k1_ramka_kolor` w `src/wspolne/k1_ramka.c`, test `test_ramka`). Logo albo przycisk przy krawędzi nie zabarwia paska.
2. **Oszczędnie.** Próbka najwyżej co 250 ms i tylko, gdy okno dostało nową klatkę od poprzedniej próbki; okno
   zminimalizowane, zasłonięte pełnym ekranem albo bez obrazu — bez próbek. 128 odczytów pikseli na próbkę (z karty AMD
   przez BAR — mikrosekundy). Nic nie jest liczone w strefie ani w VMM-ie, nie ma nowego komunikatu.
3. **Z przejściem.** Nowy kolor nie przeskakuje: pasek przechodzi do niego w 200 ms (krzywa łagodna), ekran rysuje
   wtedy sam pasek (jego prostokąt) co klatkę. Zmiana mniejsza niż próg (odległość kolorów 6 na 255) nie rusza przejścia —
   szum i drobne zmiany nie migają.
4. **Czytelność.** Napis, ikona strefy, przyciski i obrys biorą kolory motywu jasnego albo ciemnego — według jasności
   paska (luminancja względna, próg 0,18 — tam czarny i biały napis mają ten sam kontrast, WCAG 2), nie według
   motywu K1. Kropka sesji ma cienką obwódkę w kolorze napisu, żeby
   była widoczna także na pasku w kolorze sesji. Bez fokusu pasek jest lekko przygaszony w stronę tła motywu (jak dotąd
   kolor sesji), napis przygaszony.
5. **Dopóki nie ma próbki** (okno dopiero się otwiera, ekran startu „Uruchamiam…”) — pasek w kolorze okna motywu, jak
   w ADR 0082. Pełny ekran strefy (pasek K1 „Zakończ pełny ekran”) bez zmian.

## Dlaczego to nie osłabia zaufanej ramki
Ramkę dalej rysuje ekran poza prostokątem strefy i przed nim (ADR 0020 p. 3, test negatywny w `test-strefa.sh`). Strefa
wpływa tylko na jeden kolor tła paska — to, co oznacza okno strefy (ikona strefy, „<tytuł> · ● <sesja>”, znak karty,
głośnik, mikrofon, przyciski), rysuje K1, w kolorach dobranych do kontrastu. Strefa mogła już dotąd pokazać pasek
w kolorze okna K1 — tak wyglądał każdy pasek; kolor tła nie był i nie jest oznaczeniem bezpieczeństwa (RYZYKA R80).

## Skutki
- ADR 0048, ADR 0082: dopisek `[korekta: ADR 0086]`.
- Wzorce `ramka-strefy-jasny`, `ramka-strefy-ciemny` — nowe obrazy (zmiana na prośbę właściciela; „przed / po” w raporcie
  wydania, jak w 0.17.0).
- RYZYKA R80, słownik („kolor ramki”), `docs/komponenty/ekran.md`, `docs/komponenty/strefa.md`, `docs/WYGLAD.md`.
- Przełącznik w Ustawieniach → Wygląd — „Później”, jeśli właściciel zechce wybór.
