# 2026-11-01: Oczekiwania w scenariuszach i lista scenariuszy (plan)

Kontynuacja [raportu budowy testów scenariuszowych](2026-11-01-scenario-tests-build.md), wycinek 6.

## Done

- Decyzje właściciela: oczekiwania w pliku scenariusza i wspólne kontrole ([ADR-0017](../../../decisions/0017-scenario-expectations.md),
  Accepted); lista scenariuszy wojska z kolejnością; progi bez liczb z researchu ustala orkiestrator lub implementer.
- Słownik `expect`, wspólne kontrole, lista 20 scenariuszy i wycinki 7a–7c, 8+:
  [scenario-tests.md](../../../design/scenario-tests.md) E7–E9, „Lista scenariuszy”, „Wycinki”.

## State

- Branch: `main`
- Uncommitted changes: none (commit dokumentów tej sesji na `main`)
- Last check: not run (tylko dokumenty)

## Left

- Wycinki 7a–7c (implementacja ADR-0017) i scenariusze z listy (8+).
- Odłożone: seria seedów ze statystyką (E9).
- Known problems: none

## Next steps

1. Wycinek 7a: `implementer` (sonnet), gałąź `feat/game-scenario-expect`. Read: ADR-0017, scenario-tests.md E7,
   `src/data/include/kr/data/scenario_file.hpp`, `tests/data/scenarios/README.md`. Done when: parser przyjmuje
   `expect`, `checks`, `slow`, `knownBug` ze ścisłością jak reszta formatu; testy parsera zielone.
2. Wycinek 7b: `implementer` (sonnet), po 7a. Read: E7–E8, `src/game/include/kr/game/scenario.hpp`,
   `tests/game/scenario_support.hpp`, `tests/game/scenario_march_test.cpp`. Done when: `ctest --preset debug -L
   scenario` przebiega wszystkie pliki z katalogu, błąd wskazuje plik, wpis, tick i wartość; `march_obstacle` ma
   oczekiwania w JSON; README formatu opisuje `expect`, `checks`, `slow`, `knownBug`.
3. Wycinek 7c (po 7b, może równolegle z 8+): wynik oczekiwań w grze `--scenario`.
4. Scenariusze z listy w kolejności, po 3–4 na wycinek (`implementer` sonnet, tylko pliki JSON i ewentualnie nowe
   nazwy w palecie). Scenariusz, który ujawni błąd: `knownBug` i wpis w roadmapie (Odłożone → Wojsko), bez poprawki
   w tym samym wycinku.
