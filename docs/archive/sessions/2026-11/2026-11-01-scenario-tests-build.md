# 2026-11-01: Testy scenariuszowe i prędkość gry (implementacja)

Kontynuacja [notatki projektowej](2026-11-01-scenario-tests-design.md); specyfikacja:
[ADR-0016](../../../decisions/0016-scenario-tests-game-speed.md), [scenario-tests.md](../../../design/scenario-tests.md).

## Zrobione

- Odstępstwo [#32](../../../design/deviations.md) przyjęte przez użytkownika (brak nadrabiania ticków po przycięciu).
- 2a: ścisły parser scenariusza. Key files: `src/data/include/kr/data/scenario_file.hpp`
- 4a: prędkość gry F5–F8 (x1, x3, x6, x10), limit 5 ticków × mnożnik na klatkę. Key files:
  `src/game/include/kr/game/game_speed.hpp`, `fixed_step_loop.*`
- 5: wskaźnik prędkości (zegar GUI.rxx 556–571, `xN`, czas `HH:mm:ss`), widoczny przy prędkości ≠ x1. Research
  widoczności: [game-speed.md](../../../research/kam-remake/game-speed.md) §4. Key files: `panel_ui.*`, `panel_layout.hpp`
- 2b (w trzech wycinkach): dane importu mapy bez okna (`loadImportData`, `makeMissionRules`; `map_objects.json`
  i `player_colors.json` są teraz obowiązkowe), paleta `assets_src/scenarios/palette.json`, przekład scenariusza przez
  importer misji z mapą `id` → `EntityId` (`PopulatedIds` w `populateWorld`), wykonawca rozkazów (`issueDueOrders`,
  `firstDueOrder`, `ScenarioRun`). Key files: `src/game/include/kr/game/scenario.hpp`, `world_assembly.hpp`
- 3: `march_obstacle` (9 mieczników przez jednokaflowe przejście) z testem zachowania i determinizmu (zapis w połowie,
  powtórka). Key files: `tests/data/scenarios/march_obstacle.json`, `tests/game/scenario_support.hpp`,
  `tests/game/scenario_march_test.cpp`
- 4b: `kam_reimagined --scenario <plik>`; `GameSession` kolejkuje rozkazy scenariusza przed każdym tickiem obok komend
  gracza (`BeforeTick` zastąpił `TickCommandSource`); `--seed`/`--hand` nadpisują scenariusz.
- Specyfikacja formatu dla agentów: [tests/data/scenarios/README.md](../../../../tests/data/scenarios/README.md).
- Poprawki dokumentów: współrzędne scenariusza idą do misji bez przeliczania (importer liczy od 0); czas gry
  `HH:mm:ss`, nie `mm:ss`.

## Stan

- Branch: `main`; wszystkie gałęzie wycinków scalone. Push na `origin` nie wykonany.
- Last check: pełny check na `main` po scaleniach, 823/823.
- Gry nikt nie oglądał: `--scenario` wystartowało tylko w próbie implementera (120 klatek, kod 0).
- Mapy kodu `docs/code-maps/game-loop-speed.md` i `scenario-setup.md` usunięte.

## Zostało

- Wycinek 6: lista następnych scenariuszy z Odłożone → Wojsko, rozmowa z właścicielem projektu.
- Odłożone (ADR-0016, Konsekwencje): prędkość w zapisie, zmiana klawiszy, `ShowGameSpeed`/`ShowGameTime`, pauza,
  zapis gry przy `--scenario`, kolory graczy ze scenariusza (dziś `player_colors.json`), `stock`/`construction`/`controller`.
- Known problems: none.

## Następne kroki

1. Użytkownik: `kam_reimagined --scenario tests/data/scenarios/march_obstacle.json` z katalogu z danymi gry, F5–F8.
2. Wycinek 6 w rozmowie; nowe scenariusze piszą agenci według README formatu.
