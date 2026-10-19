# Eksperymenty procesu

Dziennik zmian procesu i ich zmierzonych efektów. Zasady prowadzenia: [process-optimizer.md](../../../.claude/agents/process-optimizer.md).
Bazą każdego wpisu jest wiersz sesji w [metrics.csv](metrics.csv).

## E1. Roadmapa po każdym merge zamiast progu 120k architekta
- **Commit:** `40e439d` (`docs/workflow.md` §4, „Kontekst architekta”).
- **Hipoteza:** zapis stanu po merge daje punkt wznowienia i skraca sesje architekta.
- **Metryka:** `mainPeakK`, `mainInputK / itemsDone`; ślad: commity `docs/roadmap.md` po każdym merge.
- **Baza:** sesja `b12843ee`: peak 262k, 15 494k wejścia, roadmapa zmieniona raz, po ostatnim merge.
- **Oczekiwany kierunek:** peak i wejście architekta w dół, ≥1 zmiana roadmapy na merge.
- **Status:** `open`.

## E2. Brief `cpp-implementer` najwyżej ~1200 nowych linii
- **Commit:** `40e439d` (`docs/workflow.md` §4, „Budżet agenta”).
- **Hipoteza:** mniejsze briefy trzymają implementerów poniżej 150k peaku.
- **Metryka:** `agentsPeakOver150k`; peak implementerów.
- **Baza:** sesja `b12843ee`: 1 implementer powyżej 150k (174k przy ~1600 liniach).
- **Oczekiwany kierunek:** 0 implementerów powyżej 150k.
- **Status:** `open`.

## E3. `cpp-implementer` od tury 50 z 60 niczego nowego nie zaczyna
- **Commit:** `40e439d` (`.claude/agents/cpp-implementer.md`, „Budget”).
- **Hipoteza:** agent oddaje raport `partial` zamiast ucięcia na limicie tur.
- **Metryka:** `agentsAtMaxTurns`.
- **Baza:** sesja `b12843ee`: 1 implementer na limicie (64/60, wznowiony).
- **Oczekiwany kierunek:** 0 agentów na limicie tur.
- **Status:** `open`.

## Kolejka (zgłoszone, niewdrożone)
- `session_metrics.ps1`: kolumny `Type` (z `subagent_type` wywołania `Agent`) i `MaxTurns` (z frontmattera definicji), flagi `Peak>150k` i `Calls>=MaxTurns`, suma InputK z udziałem agentów. Kryterium P: przeglądy sesji 3 i 6.
- `metrics.csv`: uzupełnić puste komórki sesji `bbf4ab31` i `b12843ee` oraz wiersze starszych sesji z [reviews/](reviews/).
