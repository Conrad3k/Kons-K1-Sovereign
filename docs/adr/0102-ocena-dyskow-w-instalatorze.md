# 0102. Instalator mówi, co da się zrobić z każdym dyskiem

- Status: Przyjęty; wdrażany w 0.28.0
- Data: 2026-12-22
- Dotyczy: ADR 0018 (Instalator), ADR 0072 (mapa dysku), ADR 0076 (instalacja obok), ADR 0081 (własna partycja), ADR 0101

## Kontekst
Właściciel poprosił o przejrzenie całego Instalatora i usprawnienie tego, jak K1 szuka dla siebie miejsca. Przegląd pokazał, że samo
liczenie wolnych odcinków jest poprawne, ale użytkownik się o nim nie dowiadywał, a część dysków wypadała po cichu:
1. Lista pokazywała nazwę i rozmiar dysku. Czy K1 zmieści się obok Windowsa, było widać dopiero po wejściu w dysk i kliknięciu.
2. Przy więcej niż czterech dyskach dalsze były niewidoczne.
3. Resztka po przerwanej instalacji (sama partycja startowa K1 bez danych) nie była uznana ani za K1, ani za wolne miejsce.
4. Dysk za kontrolerem RAID albo Intel VMD nie istnieje dla jądra, więc Instalator mówił „nie ma dysku” bez podpowiedzi.
5. Lista nie zmieniała się po włożeniu dysku; przy dwóch pendrive'ach z K1 system mógł zostać skopiowany z nie tego.

## Decyzja
1. **Każdy dysk dostaje ocenę** (`src/aplikacje/instalacja/ocena.c`) i jedno zdanie na karcie: pusty; K1 obok obecnego systemu
   (ile wolnego); K1 na wybranej partycji; za mało miejsca (i ile brakuje); resztki K1; tylko cały dysk i dlaczego. Ocena liczy tym samym kodem, który potem układa
   partycje (`k1_okno_miejsce_k1`), więc karta nie obieca czegoś, czego zapis nie zrobi.
2. **Najlepszy dysk jest wybrany z góry:** jedyny, a z kilku ten, na którym K1 nic nikomu nie zabiera i ma najwięcej miejsca — pusty
   albo z wolnym miejscem obok innego systemu. Gdy takiego nie ma, wybiera użytkownik. To tylko zaznaczenie — kasowanie wymaga jak
   dotąd wpisania słowa.
3. **Resztka K1 liczy się jako miejsce dla K1.** Partycja z identyfikatorem K1 bez pary jest zajmowana ponownie, cudza nigdy.
4. **Lista się przewija i odświeża sama:** nadzorca mówi Instalatorowi o zmianie dysków (`K1_KOM_INST_ZMIANA`), poza czasem zapisu.
5. **Kontroler RAID bez dysków** daje podpowiedź: w ustawieniach firmware przełączyć dyski na AHCI — z ostrzeżeniem, że Windows
   trzeba na to przygotować.
6. **Źródłem jest nośnik, z którego K1 wystartował** — ten sam numer wersji i skrót rdzenia, nie pierwszy z brzegu.

## Konsekwencje
- Dysk, który urósł po sklonowaniu (kopia GPT nie na końcu), dalej nie pokazuje dodatkowego miejsca — to naprawa cudzej tablicy
  partycji, zostaje w `docs/RYZYKA.md`.
- Drzwi w jedną stronę: brak. Układ partycji i pliki startowe są takie same.
