# 2026-11-01: Testy scenariuszowe i prędkość gry (projekt)

Zastępuje plan wycinków z [notatki 2026-10-31](../2026-10/2026-10-31-scenario-tests.md).

## Zrobione

- Research prędkości gry Remake'a. Key files: [game-speed.md](../../../research/kam-remake/game-speed.md)
- Notatka projektowa, design review, ADR. Key files: [scenario-tests.md](../../../design/scenario-tests.md),
  [reviews/scenario-tests.md](../../reviews/scenario-tests.md),
  [ADR-0016](../../../decisions/0016-scenario-tests-game-speed.md)
- Wycinek 1 (składanie świata bez okna) scalony do `main` (`958a562`). Brak danych symulacji przy starcie gry jest teraz
  błędem, nie cichą degradacją. Key files: `src/game/include/kr/game/world_assembly.hpp`,
  `tests/game/world_assembly_test.cpp`
- Propozycja odstępstwa [#32](../../../design/deviations.md) (brak nadrabiania ticków po przycięciu).

## Stan

- Branch: `main`; gałąź `feat/game-world-assembly` scalona (worktree `.claude/worktrees/agent-a11cb21bffb887d8f` do
  usunięcia).
- Uncommitted changes: none
- Last check: szybki zestaw na gałęzi wycinka 1, 790/790 (implementer); gry z `--map` nikt nie uruchomił po zmianie.
- Mapy kodu `docs/code-maps/game-loop-speed.md` i `scenario-setup.md` (stan `9ec5af7`) służą briefom wycinków; usunąć
  po wycinku 4b.

## Zostało

- Wycinki 2a, 2b, 3, 4a, 4b, 5, 6: nierozpoczęte ([lista, pliki, szacunki, zależności](../../../design/scenario-tests.md#wycinki)).
- Open questions: #32 — rekomendacja: przyjąć (przy płynnej grze bez różnicy, bez stanu zaległości); decyzja przed 4a.
  Widoczność samego czasu `mm:ss` przy x1 — pytanie do researchera w wycinku 5.
- Known problems: none

## Następne kroki

Implementerzy czytają ADR-0016, notatkę projektową (elementy swojego wycinka) i mapy kodu; `game` — sonnet.

1. Wycinki 2a i 4a równolegle, każdy w swoim worktree. Read: [scenario-tests.md](../../../design/scenario-tests.md) E2
   (2a) lub E5 (4a), `docs/code-maps/game-loop-speed.md` (4a). Done when: parser przyjmuje przykład z E2 i odrzuca
   błędne pliki ze ścieżką JSON (2a); F5–F8 zmieniają tempo w grze, `nextSpeed` ma test (4a); build i szybki zestaw
   zielone.
2. Wycinek 2b, potem 3 i 4b. Read: E1–E4, `docs/code-maps/scenario-setup.md`. Done when: `march_obstacle` przechodzi
   w `ctest` z hashem po zapisie i powtórce (3); `kr_game --scenario tests/data/scenarios/march_obstacle.json` pokazuje
   marsz (4b).
3. Wycinek 5 (wskaźnik prędkości), potem 6 (lista następnych scenariuszy z właścicielem projektu).
