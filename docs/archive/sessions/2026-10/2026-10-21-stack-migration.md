# 2026-10-21: migracja na silnik stack

## Zakres

Punkt 1 „Następnych sesji” z [2026-10-21-agent-stack.md](2026-10-21-agent-stack.md): akceptacja propozycji migracji,
usunięcie i skrócenie starej konfiguracji agentowej, sprawdzenie hooka SessionStart i agentów `stack:*`, próbne
zadanie przez `stack:doc-writer`. Poza zakresem: pomiar sesji (`tools/session-metrics/`, `docs/archive/process/optimizer/`),
kod gry, gałęzie `chore/static-runtime` i `feat/movement-w4` z ich worktree w `.claude/worktrees/`.

## Zrobione

- Migracja według propozycji z poprzedniego raportu: usunięte `.claude/agents/` (9 definicji) i `docs/workflow.md`,
  [CLAUDE.md](../../../../CLAUDE.md) skrócony do dwóch zdań i odsyłacza do kontraktu; commit `6e92986`.
- Żywe dokumenty wskazują na [kontrakt](../../.claude/project.md) i agentów `stack:*`: `README.md`, `docs/roadmap.md`,
  `docs/design/deviations.md`, `docs/design/terrain-grid-notes.md`, `docs/research/kam-remake/README.md`,
  `docs/decisions/0000-template.md`, `tools/README.md`; commit `59d8b26`.
- Silnik sprawdzony w prawdziwych sesjach:

| Element | Wynik |
|---|---|
| hook SessionStart bez kontraktu | jedna linia „no contract” |
| hook SessionStart z kontraktem (osobna sesja startująca w KamReimagined) | wstrzyknięte `# stack: orchestrator rules` |
| narzędzie Agent w KamReimagined | agenci wbudowani i `stack:*`; starych agentów projektu brak |
| `stack:verifier` z `Bash` w `tools`, maszyna bez Git Bash | startuje, dostaje Read, Grep, Glob, PowerShell |
| preload skilla `protocol` (`user-invocable: false`) | jest w kontekście agenta; skill widoczny też na liście skilli modelu |
| `stack:doc-writer` (model haiku z kontraktu) | zadanie wykonane w zakresie briefu, poza zakresem tylko zgłoszenia |
| jednorazowe pytanie w sesji z zasadami silnika | odpowiedź bez raportu i pliku sesji |

## Decyzje

- Do kontraktu dopisane „`Proposed` nie wiąże” przy ADR-ach — jedyna reguła ze starego CLAUDE.md, której kontrakt
  nie miał.
- `Bash` zostaje w `tools` agentów silnika — na maszynie bez Git Bash agent startuje z samym PowerShell.
- W szablonie ADR pole „Poziom decyzji: D1 | D2 | D3” zastąpione polem „Decyduje: orkiestrator | użytkownik” —
  kontrakt nie definiuje poziomów D1 i D2.
- Wiersz `.claude/agents/` w tabeli README usunięty bez zastępstwa — kontrakt: `project agents: none`.
- Historyczne dokumenty (raporty sesji, design review, ADR-y 0001–0005, notatki researchu, `docs/archive/process/`) zachowują
  stare nazwy agentów i odwołania do sekcji dawnego CLAUDE.md — opisują przeszłość.
- Push na `origin/main` po commicie raportu — kontrakt oddaje push orkiestratorowi.

## Decyzje użytkownika

- Propozycja migracji z [2026-10-21-agent-stack.md](2026-10-21-agent-stack.md) zaakceptowana bez zmian.
- Hook SessionStart sprawdzony w osobnej krótkiej sesji startującej w KamReimagined.

## Otwarte

- `tools/session-metrics/session_metrics.ps1:50` czyta `maxTurns` z definicji w `.claude/agents/`, których już nie
  ma; narzędzie nie było uruchamiane po migracji.
- Worktree `.claude/worktrees/agent-*` (gałęzie `chore/static-runtime`, `feat/movement-w4`) mają stare definicje
  agentów na swoich gałęziach. Żadna z gałęzi nie zmienia plików usuniętych w migracji, więc merge nie da konfliktu.

## Następne sesje

1. **Pomiar sesji w silniku**: zdecydować o `tools/session-metrics/` i `docs/archive/process/optimizer/`: przenieść ogólny
   pomiar sesji do silnika albo usunąć; definicja `process-optimizer` jest w historii (`c868210`). Start:
   [tools/README.md](../../../../tools/README.md), `D:\Projekty\agent-stack\README.md`.
2. **Sesja 15 gry**: W4, poprawki ruchu zwierząt, W6; W4 kontynuuje gałąź `feat/movement-w4`. Start:
   [roadmap.md](../../../roadmap.md), sekcja „Następna sesja (15)”.

## Stan

- KamReimagined: `main`, commity `6e92986`, `59d8b26` i ten raport, wypchnięte na `origin/main`; bez
  niezacommitowanych zmian; build nie był uruchamiany (zmiany tylko w dokumentach i konfiguracji).
- agent-stack: `main`, `0222fe7`, bez zmian w tej sesji.
