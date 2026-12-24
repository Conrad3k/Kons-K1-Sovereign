# 0111. „Twój komputer” przed instalacją

- Status: Przyjęty; wdrażany w 0.29.0
- Data: 2026-12-23
- Dotyczy: ADR 0101 i 0106 (ekran powitalny), ADR 0049 i 0079 (szybka grafika), ADR 0102 (ocena dysków)

## Kontekst
Czy K1 rysuje na danym komputerze kartą graficzną, było widać dopiero w Ustawieniach, po instalacji. Właściciel poprosił, żeby przy
starcie z pendrive'a K1 pokazał, czy komputer ma szybką grafikę i co w nim widzi — zanim ktokolwiek zdecyduje o instalacji.

## Decyzja
1. **Osobny krok ekranu powitalnego**, między motywem a pytaniem „Jak chcesz używać K1?”. Nie da się go przeoczyć i nie trzeba go
   szukać; „Dalej” przechodzi od razu do wyboru.
2. **Na górze jedno zdanie, to najważniejsze:** wyłączona wirtualizacja (bez niej nie ruszy przeglądarka ani aplikacje ze Sklepu), a gdy
   jest włączona — szybka grafika: tak, nie albo „sprawdzam”. Odpowiedź daje ten sam pośrednik grafiki, który potem ją obsługuje,
   więc krok nie obiecuje niczego na podstawie samej nazwy karty.
3. **Pod spodem spis:** procesor, pamięć, karty graficzne, dyski, sieć, Secure Boot i TPM — tak, jak widzi je K1. Karta sieciowa, której K1 nie
   zna, jest nazwana wprost.
4. **Liczby daje nadzorca, nazwy zna powłoka** (`KOMPUTER`, `ZASOBY_KARTY`, `ZASOBY_SPRZET`): jak w Zasobach, z tej samej tabeli
   nazw. Nadzorca odpowiada tylko, gdy ekran powitalny o to prosi.

## Konsekwencje
- Ekran powitalny ma pięć kroków zamiast czterech.
- Drzwi w jedną stronę: brak.
