# 0095. Dokumentacja dla asystentów: AGENTS.md jako zasady i nawigacja, szczegóły w docs/

- Status: Przyjęty; wdrożony 2026-12-20 (sama dokumentacja, po 0.25.5)
- Data: 2026-12-20
- Dotyczy: ADR 0083 pkt 4 (jeden przewodnik w dwóch identycznych kopiach — tu korekta), ADR 0035 (plan w jednym miejscu)
- Prośba właściciela (2026-12-20): „zoptymalizuj dokumentację… zrób tak, by system był przyjazny do dalszej pracy dla
  agentów”

## Kontekst
`AGENTS.md` miał 94 KB i każdy asystent dostawał go w całości na początku każdej sesji (`CLAUDE.md` go dołącza, Codex
czyta go wprost) — ok. 25–30 tys. tokenów, zanim padło pierwsze polecenie. Najwięcej zajmowały: mapa kodu (23 KB, wiersze
tabeli po 2–3 KB z historią wersji), pułapki testów (17 KB) i opisy mechanizmów w „Czym jest K1” (12 KB) — wiedza
potrzebna przy pracy nad jedną częścią, nie w każdej sesji. Zasady testów, robota, czytelności i bezpieczeństwa stały
w dwóch–trzech miejscach. Skill `kons-dev` był drugą, identyczną kopią rozdziałów 1–10 (83 KB): każda zmiana szła do
dwóch plików, a sesja, która ładowała skill, miała przewodnik dwa razy. Opisy części rosły dopiskami „od 0.x.y …”,
przez co trudno było znaleźć, jak jest teraz.

## Decyzja
1. **`AGENTS.md` to zasady i nawigacja:** zasady właściciela, czytelność, bezpieczeństwo, robot, praca wielu asystentów,
   testy przed scaleniem; rozdziały 1–10 z niezmiennikami, przepisami i procesem w całości; mapa kodu jako jeden wiersz
   na katalog z odnośnikiem do opisu; mechanizmy jako krótkie punkty z odnośnikami; tabela „Gdzie czego szukać”.
2. **Szczegóły w `docs/`, bez utraty treści:** pełna mapa kodu — `docs/MAPA-KODU.md`; pułapki, które już wystąpiły —
   `docs/PULAPKI.md` (w `AGENTS.md` zostaje pięć najczęstszych i odnośnik); opisy mechanizmów (Sklep, aktualizacje, tryb
   ratunkowy, TPM, obraz wydania, mapa dysku) — `docs/ARCHITEKTURA.md`, „Najważniejsze mechanizmy”.
3. **Jeden przewodnik, jedna kopia:** skill `kons-dev` tylko wskazuje `AGENTS.md` i dokumenty `docs/` (≤ 4 KB).
   `scripts/sprawdz-czytelnosc.py` (punkt 13) sprawdza, że skill jest krótki, nie ma rozdziałów przewodnika i wskazuje
   `AGENTS.md`.
4. **Zasada czytelności 8 — dokumenty opisują stan, nie historię:** przy zmianie przepisuje się zdanie; historia jest
   w `CHANGELOG.md`, powody — w ADR. Szczegóły części trafiają do jej dokumentu, nie do `AGENTS.md`.
5. **Każda zasada w jednym miejscu:** testy przed scaleniem — „Środowisko i testy”; czytelność — „Czytelność” (§5 tylko
   odsyła); sekrety — „Bezpieczeństwo” (§4 odsyła).

## Skutki
- `AGENTS.md` z ok. 94 KB do ok. 50 KB; skill `kons-dev` z 83 KB do ok. 1,5 KB.
- Asystent pracujący nad jedną częścią czyta jej opis, `docs/MAPA-KODU.md` i `docs/PULAPKI.md` na żądanie — więcej
  miejsca w kontekście na kod.
- Opisy części napisane jako kronika przepisuje się na stan przy najbliższej zmianie albo przy porządkach MINOR-a
  (nie jedną dużą akcją).

## Drzwi w jedną stronę
Brak — sama dokumentacja.

## Odrzucone
- **Skill bez zmian, `AGENTS.md` krótki:** dwie różne treści pod jedną nazwą — asystenci Claude i inni dostawaliby inny
  przewodnik (ADR 0083 tego właśnie unikał).
- **Usunięcie pułapek:** to wiedza okupiona dniami szukania błędów; przeniesiona, nie skasowana.
