# Łatki jądra K1 (ADR 0119)

Małe poprawki, których nie ma w Linuksie, a które K1 dokłada do źródeł przed budową. Nakłada je `scripts/latki-jadra.sh`
(woła go `scripts/zbuduj-jadro.sh`) — do obu jąder: K1 i strefy.

| Łatka | Po co | Kiedy usunąć |
|---|---|---|
| `0001-x86-its-strony-tylko-do-odczytu.patch` | strony jądra z kodem łatki ITS nie są już naraz zapisywalne i wykonywalne (Intel 8.–11. generacji) | gdy Linux naprawi to sam (skrypt napisze „jest już w Linuksie”) |
| `0002-tcp-cisza-na-zamknietych-portach.patch` | K1 nie odpowiada na próby połączenia z sieci | zostaje |

**Łatka nigdy nie zatrzymuje aktualizacji** (decyzja właściciela 2026-12-26): poprawki bezpieczeństwa jądra są ważniejsze niż
nasze łatki. Gdy łatka nie pasuje do nowego jądra albo jądro z łatkami się nie buduje, budowa idzie dalej bez niej, a robot
zakłada Issue „Robot: a kernel patch of K1 was left out”. K1 bez łatki działa tak, jak przed jej dodaniem. Dlatego:
- łatka nie może być potrzebna do działania K1 — kod K1 nie zakłada, że ona jest;
- test tego, co łatka daje, czyta `build/wynik/latki-jadra.txt` (`latka_jadra NUMER` w `scripts/wspolne.sh`) i bez łatki
  sprawdza zachowanie zwykłego jądra;
- jedna łatka — jedna sprawa, kilka wierszy, bez nowych opcji konfiguracji i bez zmian w plikach nagłówkowych.

Nowa łatka: plik `NNNN-nazwa.patch` (`diff -u` ze ścieżkami `a/…`, `b/…`, nad nim po angielsku: temat, powód, test), wiersz
w tabeli wyżej, test i wpis w `docs/RYZYKA.md` albo ADR.
