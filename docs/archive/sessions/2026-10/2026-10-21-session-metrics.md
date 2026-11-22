# 2026-10-21: pomiar sesji poza projektem

## Zakres

Punkt 1 „Następnych sesji” z [2026-10-21-stack-migration.md](2026-10-21-stack-migration.md): los
`tools/session-metrics/` i `docs/archive/process/optimizer/` po usunięciu agenta `process-optimizer`. Poza zakresem: kod gry,
roadmapa.

## Zrobione

- Pomiar sesji przeniesiony do repozytorium silnika (`D:\Projekty\agent-stack`, commit `1acfd20`): skrypt metryk dla
  dowolnego projektu, agent `doctor` działający tylko w tamtym repozytorium i dane w `diagnostics/`. Doktor mierzy
  sesje i pisze diagnozy; zmiany w silniku zapadają osobno, na podstawie jego raportów.
- Punkt odniesienia: 22 sesje KamReimagined (2026-10-18 – 2026-10-21) zmierzone nowym skryptem i zapisane w
  `diagnostics/sessions.csv` silnika; `kind` i `itemsDone` przeniesione z `docs/archive/process/optimizer/metrics.csv`.
- Z projektu usunięte `tools/session-metrics/`; [tools/README.md](../../../../tools/README.md) wskazuje repozytorium silnika.

## Decyzje

- `docs/archive/process/optimizer/` zostaje jako archiwum, bez dalszych wpisów — tak jak inne dokumenty historyczne po
  migracji; link z roadmapy do przeglądu sesji 12–13 pozostaje ważny.
- Sesje sprzed migracji zmierzone od nowa zamiast przepisania starego `metrics.csv` — jedna metoda pomiaru dla całej
  historii; stare wiersze miały inne kolumny i część pustych.

## Decyzje użytkownika

- Pomiar i diagnoza sesji należą do repozytorium silnika, nie do projektu; doktor tylko diagnozuje i niczego nie
  zmienia w dokumentach.
- Doktor ogląda ograniczoną liczbę najdroższych przypadków na przebieg, niezależnie od liczby badanych sesji.

## Otwarte

- none

## Następne sesje

1. **Sesja 15 gry** (kontynuacja): według [2026-10-21-movement-w4-w6.md](2026-10-21-movement-w4-w6.md).

## Stan

- KamReimagined: `main`, usunięcie narzędzia i ten raport w dwóch commitach, wypchnięte na `origin/main`; build nie
  był uruchamiany (zmiany tylko w dokumentach i narzędziu spoza builda).
- agent-stack: `main`, commity `9a02cf0` (silnik 0.3.0) i `1acfd20` (doktor), niewypchnięte.
