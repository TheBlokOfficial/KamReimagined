# S0b2 handover

**Done** (branch `feat/ai-s0b2`). Save container version 2 with `content::SavedController{ControllerAssignment, ControllerState}`
per AI hand (`src/content/include/kr/content/save_file.hpp`, block after `world` in `save_file.cpp`); `ai::Controller`
save/restore methods plus `ai::ControllerFactory` and `ai::restoreController` (`src/ai/src/controller.cpp`); game
`ControllerSet`, `saveControllers`, `restoreControllers` (`src/game/src/ai_controllers.*`), `GameSession::setControllers`
taking assignments plus `savedControllers()`, Shell `currentSave` / `loadMatch` / `enterMatch` plumbing (empty factory:
no controller kind exists yet). Tests: `tests/content/save_file_test.cpp` "A save round-trips its AI controller parts",
`tests/content/controller_save_test.cpp` (counter-and-RNG test controller, save at tick 40, resumed log and hash equal
the uninterrupted run).

**Remaining.** `tests/content/scenario_files_test.cpp` `checkFile`: give `runRecorded` (`:57-67`, `ScenarioRun run(scenario, {}, &log)`)
a controller set, capture its parts in `settled` next to `saved` (`:113-118`), build the resumed run (`:173`) from
the restored parts without `start()`, and make the mid-tick check (`:184-211`) call `run.start()` on its new run and
use restored controllers for `rest`. Scenario files declare no AI yet (S1a), so the sets stay empty there; the test
controller's adapter and part helpers in `controller_save_test.cpp` could move to `tests/content/scenario_support.hpp`
for reuse.
