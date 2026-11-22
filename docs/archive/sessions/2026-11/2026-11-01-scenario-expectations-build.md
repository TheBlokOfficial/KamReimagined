# 2026-11-01: Oczekiwania w scenariuszach i pierwsze scenariusze z listy

Kontynuacja [planu](2026-11-01-scenario-expectations-plan.md).

## Done

- 7a: parser `expect`, `checks`, `slow`, `knownBug` (`kr/data/scenario_file.hpp`).
- 7b: `kr/game/scenario_expect.hpp` (`ScenarioEvaluator`), ogólny test `tests/game/scenario_files_test.cpp` po każdym pliku z `tests/data/scenarios/`, wspólne kontrole w `tests/game/scenario_checks.hpp` (powtórka, zapis i wczytanie, teren, postój; domyślny próg 100 ticków), README formatu.
- 7c: werdykt `--scenario` w logu i na początku tytułu okna (przed opisem, bo długi opis był ucinany).
- Słownik rozszerzony o `movedSince`, `damageAtMost`, `projectilesMin`.
- Scenariusze z listy #1–#10 i #12, plus `archers_house_crowd`; błędy jako `knownBug` w roadmapie (Odłożone → Wojsko).

## State

- Branch: `main`
- Uncommitted changes: none
- Last check: build i szybki zestaw 817/817 (z `KR_KAM_REMAKE_DIR`)

## Left

- Scenariusze #11 (`attack_group_target_leaves`, `attack_group_reorder`), #13–#20.
- Braki słownika: obecny przeciwnik jednostki (`fighting`), HP jednostki, odległość do jednostki, aktywne zadanie ataku członka.
- Known problems: none

## Next steps

1. Scenariusze po 2–3 na wycinek (`implementer` sonnet, tylko JSON): E = #11, #13, #14; F = #15–#17; G = #18–#20. Budżet wystarcza na ok. 2–3 scenariusze; każdy plik doprowadzić do zaliczenia lub `knownBug` przed czytaniem źródeł następnego. Wskazówki dla agentów: szybkie uruchomienie `build\debug\tests\kr_game_tests.exe "every scenario file meets its expect entries and the shared checks"`, sztuczka z celowo błędnym wpisem `at` do odczytu wartości, pliki bez BOM.
2. Wariant `archer_retreat` z mostem i wrogimi strzelcami według obserwacji z gry w roadmapie (Odłożone → Wojsko, strzelcy przy odwrocie); oczekiwany `knownBug`.
3. Wynik w grze do oceny przez użytkownika: `kam_reimagined --scenario tests/data/scenarios/<plik>.json`.
