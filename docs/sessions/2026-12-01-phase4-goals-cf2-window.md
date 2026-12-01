# Session 134: mission goals G1a–G1c, CF2, IG1c, A3, H3, H5, window state

**Done.** Everything below is merged to `main` and pushed. The full check passes on the merged `main` at 8bb7e02: a warning-free build and 1169 of 1169 tests.

| Branch | What |
|---|---|
| `feat/mission-goals-data` | G1a: `goal_sets.json`, parser in `data`, `ADD_GOAL`/`ADD_LOST_GOAL` in `content`, goal sets in the save fingerprint |
| `feat/sim-mission-goals` | G1b: `sim/goal.hpp` goal trees per hand, checked each tick after logistics, defeat before victory, `HandWon`/`HandLost`, save version 78; hooked in `buildWorld` |
| `feat/scenario-goals` | G1t: scenario `players[].goals` (via `ADD_GOAL`, conditions 3, 4, 6, 7, 8) and `expect.outcome`, four goal scenarios |
| `feat/game-mission-end` | G1c: the match stops on the local hand's outcome and returns to the Single Player page (no popup yet) |
| `refactor/pending-view-shared-apply` | CF2: one `World::applyToHouse` used by sim and the pending view; rally point, unit choice and ware distribution shown at once |
| `feat/game-pending-ghosts` | IG1c (partial): `PendingPlans` folds queued house/field plan commands through the sim's build checks; ghost plans and queue validation |
| `feat/audio-sfx-ui` | A3: sound bank from `sounds.dat`, click sounds for stone and flat buttons through the sfx group |
| `feat/scenario-house-lock-vocab` | H3: scenario `players[].houseLock`, `players[].unlockRule`, `expect.houseUnlocked` |
| `feat/content-house-lock-sets` | H5: the unlock importer handles all 22 scripted TSK/TPR missions; the other 12 have no `LockBuildings` and keep their `.dat` locks |
| `fix/platform-window-state` | Window: leaving borderless restores the placement and maximized state (`Get/SetWindowPlacement`); settings save the position and maximized flag; the window is created hidden and shown once in place; `tools/window_spike` (off by default, `-DKR_BUILD_WINDOW_SPIKE=ON`) |

**Window maximize animation.** A game window launched from CLion snaps on maximize. The bare `window_spike` animates, and so did the game launched from PowerShell with each of four bisect toggles (branch `spike/maximize-animation` c21da08, not merged). Since every toggle animates, the CLion launch (probably the debugger) is the likely cause, not our code. One check remains: the plain `main` build launched from PowerShell with no toggle. If it animates, delete the spike branch. Borderless fullscreen stays instant by design, as in browsers on F11 and in games.

**Decisions (orchestrator).**
- Goals are hooked in `buildWorld`, not `populateWorld`.
- A goal on a hand with nothing at start is dropped silently.
- Goal type masks are 64-bit, so a goal can name only type ids below 64.
- The match ends only from the event stream of the session's ticks, so loading a save of a decided hand does not exit.
- Window placement persistence is a fix, not a deviation.

**Open.**
- IG1c is still missing ghosts for queued `OrderGroupWalk`, `AttackUnit` and `AttackHouse`. This needs the choice of an existing sprite and of where the march flag draws.
- Scenarios cannot express time goals or goals on hand outcome, since there is no direct goal-tree form.
- Running `kr_content_tests "*scenario*"` directly fails `state_hash_dump_test.cpp:165`; `ctest` passes.

**Next.** IG1d (march and attack ghosts), G2 (end-of-mission popup), IG2, A4. H6 can run in parallel.
