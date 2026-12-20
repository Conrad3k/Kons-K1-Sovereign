# Kons K1 Sovereign — notatki dla Claude

Wspólne zasady dla Claude i innych Agentów są w `AGENTS.md` (dołączone niżej) — tam je zmieniaj, nie tutaj.

@AGENTS.md

## Tylko dla Claude
- Przewodnik (rozdziały 1–10) jest w `@AGENTS.md` wyżej; skill `kons-dev` tylko na niego wskazuje (ADR 0095) — nie trzeba go ładować. Szczegóły części czytaj z `docs/` (tabela „Gdzie czego szukać” w `AGENTS.md`), gdy praca ich dotyczy.
- Kontener Claude Code: brak KVM (QEMU w TCG), sieć tylko HTTPS przez proxy (apt Ubuntu, deb.debian.org,
  GitHub, cdn/www/git.kernel.org). GitHub przez narzędzia MCP; gałąź `claude/…` synchronizuje
  `scripts/synchronizuj-bete.sh <gałąź>` od `origin/beta` (ADR 0090; jeśli wypychanie z nadpisaniem jest zablokowane,
  `git merge -s ours origin/<gałąź>` i zwykły push).
- Kontener stoi między wywołaniami narzędzi: budowa i testy w tle posuwają się tylko wtedy, gdy czekasz poleceniem
  (`timeout 570 sh -c "until grep -q 'KONIEC' log; do sleep 5; done"`, kilka razy pod rząd). W trakcie pełnych
  testów nie rób innych wywołań — raz dało to niepowtarzalny błąd w `test-m4` (audyt 0.8.6).
