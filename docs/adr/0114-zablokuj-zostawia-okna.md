# 0114. „Zablokuj” zostawia okna, „Wyloguj” zamyka sesję

- Status: Przyjęty; wdrażany w 0.30.0
- Data: 2026-12-25
- Dotyczy: ADR 0017 (hasło) i ADR 0061 (ekran zabezpieczeń) — korekta, ADR 0109 (uśpienie), ADR 0110 (kurtyna)

## Kontekst
„Zablokuj” zamykało aplikacje i sesje, a skarbiec zapominał klucz. Kto chciał tylko odejść od komputera, tracił otwarte okna. Ekran
kończył się razem ze skarbcem i startował od nowa, więc przez chwilę było czarno. Od ADR 0109 uśpienie robi to, czego się po
blokadzie spodziewamy: ekran hasła opada nad działającą sesją.

## Decyzja
1. **„Zablokuj” to ta sama blokada, co po uśpieniu** (`blokada_zaloz`): kurtyna opada płynnie, okna i sesje czekają pod spodem, muzyka
   gra dalej, a po haśle wraca to samo. Nic nie startuje od nowa.
2. **„Wyloguj”** robi to, co dawne „Zablokuj”: aplikacje i sesje się zamykają, skarbiec zapomina klucz, jest ekran hasła jak przy
   starcie. Jest na ekranie zabezpieczeń (Ctrl+Alt+Del) pod „Zablokuj”; stopka menu Start zostaje krótka.
3. Oba tylko z hasłem i tylko na prośbę pulpitu (`WYLACZ` a = 2 i a = 4).

## Konsekwencje
- **Klucz magazynu zostaje w pamięci zablokowanego komputera**, tak samo jak uśpionego (RYZYKA R142). Kto chce go usunąć bez
  wyłączania, wybiera „Wyloguj”.
- Zablokowanej sesji pilnują te same zasady, co po śnie: klawisze i kliknięcia dostaje tylko ekran hasła, ekran nie rysuje pulpitu,
  a gdy ekran wystartuje od nowa, o blokadzie dowiaduje się przed pierwszym klientem.
- „Wyloguj” dalej uruchamia ekran od nowa.
- Drzwi w jedną stronę: brak.
