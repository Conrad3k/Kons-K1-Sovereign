---
name: kons-dev
description: Praca nad Kons K1 Sovereign - własnym systemem operacyjnym na jądrze Linux (nie dystrybucją), z całą przestrzenią użytkownika w C (statycznie, musl). Wskazuje przewodnik w AGENTS.md (architektura, niezmienniki bezpieczeństwa, zasady czytelności, przepisy, testy, plan, wersje, scalanie, CI, raport dla właściciela) i dokumenty w docs/. Używaj przy każdej pracy w repo Kons-K1-Sovereign (kod C, jądro, skrypty, testy, CI, dokumentacja, plan) i gdy właściciel zgłasza uwagi albo pyta o kierunek.
---

# Praca nad K1

Przewodnik jest jeden: **`AGENTS.md` w korzeniu repozytorium** (ADR 0095). Przeczytaj go całego przed pracą — zasady
(właściciel, czytelność, bezpieczeństwo, robot, praca wielu asystentów, testy) i rozdziały 1–10 (start sesji, czym jest
K1, mapa kodu, niezmienniki, przepisy, testy, plan, wersja i scalanie, raport). W sesji Claude Code `CLAUDE.md` dołącza
go sam — wtedy ten skill nic nie dodaje.

Dalej, gdy praca dotyczy danej części:
- `docs/MAPA-KODU.md` — każdy katalog kodu z modułami;
- `docs/komponenty/<nazwa>.md` — usługa albo aplikacja: cel, granica zaufania, uprawnienia, kanały, komunikaty, testy;
- `docs/PULAPKI.md` — pułapki, które już wystąpiły (przed szukaniem błędu);
- `docs/TESTY.md` — który skrypt testuje którą część; `docs/ARCHITEKTURA.md` — mapa repo, start, mechanizmy;
- `docs/DO_ZROBIENIA.txt` — co teraz i co dalej; `docs/SPEC.md` i `docs/adr/` — decyzje.

Zmieniasz przewodnik — zmieniaj `AGENTS.md`, nie ten plik.
