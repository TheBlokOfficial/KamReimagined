# Phase 4 risk audit: determinism hazards

**Scope.** `git diff c667e43..main` (390 commits, 143 files, +15384/-6235) limited to `src/sim`, `src/content` and the
`src/game` paths that feed the sim: `GameSession::enqueue`/`advance`/`simulateTick`, the pause and outcome-hold gates
in `MatchScreen`, the pending-command view (`pending_view.cpp`), autosave and manual save (`Shell::currentSave`),
in-match load and restart (`Shell::closeMatch`, `loadMatch`, `startMatch`, `assembleMatch`/`buildWorld`). The
budget allowed a targeted read, not a line-by-line pass over every sim file; files not read in full are listed under
"Not covered".

**Verdict.** Approve with fixes. No blocker or major hazard was found. Two minor view-only divergences and one test
gap.

## Checked and clean

**Floating point and clocks.** No `float`, `double`, `<chrono>` or `<random>` in `src/sim`. In `src/content` the only
floats are the save's camera (`save_file.hpp:27-29`), session data outside the hashed world. `Shell::currentSave`
reads `system_clock` only for the header's save time (`shell.cpp:480`).

**Hashed containers and addresses.** No `unordered_map/set`, pointer-keyed maps or address comparisons in `src/sim`.
Every sort found has a total, value-based key: `logistics_cost.hpp:193-206` (full tuple), `house_work.cpp:635`,
`plan.cpp:80,182-192`, `world.cpp:255`, `world_check.cpp:426`, `group.hpp:111`.

**Command order.** `World::tick` applies the queue after the units, stable-sorted by hand so issue order within a hand
is kept and the result does not depend on which source enqueued first (`world.cpp:966-980`). The queue is saved and
hashed in raw order (`world_save.cpp:487-503`), so a save taken while paused with queued commands round-trips. The
command log records the queue right before the tick that applies it (`game_session.cpp:72`,
`save_file.cpp:246-251`); a loaded save logs its restored queue at the next tick, so nothing is logged twice.

**Pause and outcome hold.** A paused frame runs no tick (`match_screen.cpp:289-291`); commands the input issues then
wait in `m_pending` and apply in the first tick after resume, so they carry the tick they really run in. Ticks dropped
by the outcome hold (`game_session.cpp:48`) are wall-clock frames, not commands, so no command changes ticks.
Autosave runs in `AfterTick`, when the queue is empty (`match_screen.cpp:300-304`).

**Goals and charts.** `World::updateGoals` judges all hands against the outcomes before the step and applies after
(`goal.cpp:130-165`), so hand order does not matter. Goals, outcomes, hand stats, the chart period, sample count and
series, and the unlock rows are all in `visitFields`, which is also the hash (`world_save.cpp:159-260, 534-537`).
`HandStats` counters are value-initialised (`hand_stats.hpp:44-55`).

**Split and link.** `orderGroupSplit` reads the source group only through references taken before `m_groups.create`
and re-fetches both groups after it (`group_split.cpp:69-74`); member order is index-based. `OrderGroupLink` appends
members in source order (`group_link.cpp:30-41`). No address-dependent decision.

**Presentation does not mutate the sim.** `pendingHouse` and `PendingPlans` take `const sim::World&` and apply
`World::applyToHouse` (a `const` function) to a copy (`pending_view.cpp:134-145`, `world_commands.cpp:12-23`). The
sound director, alerts and UI read `const` world references and the presentation-only event buffer
(`game_session.hpp:135-142`). Outcome detection in `GameSession::advance` reads events and only gates ticks.

**Across matches.** No mutable `static` in `src/sim` or `src/content`. `closeMatch` drops the session and save
template; `startMatch` builds a fresh world through `assembleMatch`/`buildWorld` each time; a loaded world is built
from `makeRulesWorld` and replaces the target wholesale (`world_save.cpp:506-523`).

## Findings

**1. [minor] The pending-plans view replays the queue in raw order, the tick in hand order.**
`src/game/src/pending_view.cpp:29-44` walks `world.pendingCommands()` as inserted, while `World::tick` stable-sorts
by hand first (`src/sim/src/world.cpp:968`). Failure scenario: a scripted or AI hand 1 places a plan and the local
hand 0 places an overlapping plan in the same frame, hand 1's enqueued first; the view accepts hand 1's and shows hand
0's as refused, the tick accepts hand 0's. Display only; the sim is unaffected. Fix: in the `PendingPlans` constructor,
copy the pending span into a local vector, `std::ranges::stable_sort(copy, {}, &sim::IssuedCommand::hand)` and iterate
that; same in `lastAccepted` (`pending_view.cpp:16`) and `pendingHouse` (`pending_view.cpp:141`). Better: expose the
canonical order from sim (e.g. `World::pendingCommandsInApplyOrder()`) so both share one rule. Test needed: no (view
only), unless multi-hand commands become reachable from the game.

**2. [minor] The view's delivery-mode change is timed one tick early.** `World::changeHouse(SetDeliveryMode)` sets
`modeAt = m_tick + kDeliveryModeDelay` (`src/sim/src/world_commands.cpp:47`); the view calls it before the tick, the
real apply runs after `++m_tick` (`world.cpp:946`). Failure scenario: a panel reading `pendingHouse(...)->modeAt`
shows the switch one tick before it happens. Display only. Fix: none needed unless a UI reads `modeAt`; if one does,
pass the apply tick explicitly (`m_tick + 1` in the view). Test needed: no.

**3. [minor, test gap] The long determinism test does not exercise the phase-4 commands or the game's save path.**
The test is `tests/content/mission_determinism_test.cpp:157`, "a real mission runs alike twice and across a mid-run
save and load" (TSK04, 9000 ticks, save at 4500, hash every 50 ticks). It builds through `content::buildWorld`, which
sets goals and the chart period (`src/content/src/world_assembly.cpp:450-457`), and the hash covers goals, outcomes,
hand stats, charts and unlock rows, so those are covered. Its script (`mission_determinism_test.cpp:69-121`) issues
only `PlaceHousePlan`, `AddFieldPlan` and `OrderGroupWalk`: `OrderGroupSplit`, `OrderGroupLink` and the phase-4
house and distribution commands are never applied, and no command sits in the queue at the save tick, so the saved
`commands` block is always empty there. Failure scenario: a codec or save bug in a split/link command or in a
non-empty saved queue passes the test. Fix: in `makeScript`, add for the first group of hand 0 an
`OrderGroupSplit{id, false}` at a tick before `kSaveAt` and an `OrderGroupLink` of the created group back into it
after `kSaveAt` (the created id is predictable from a dry run, or link two existing groups of the same type), and
schedule one command at tick `kSaveAt` itself so it is queued when run C saves (check `runTo` enqueues before the save
point). Test needed: yes (test-writer).

## Not covered

Read only by grep for the hazard patterns, not line by line: `world.cpp` beyond `tick()`, `world_houses.cpp`,
`world_fields.cpp`, `world_check.cpp`, `unit_interaction.cpp`, `unit_walk.cpp`, `inn.cpp`, `market.cpp`,
`citizen_home.cpp`, `command_codec.cpp`, `src/content/src/world_assembly.cpp` (goal building), and the unlock rule
import. Uninitialised fields were checked only in the new headers (`goal.hpp`, `hand_stats.hpp`, `command.hpp`
additions), all default-initialised.

## Outside scope

A save written at the outcome decision (the autosave in `MatchScreen::openResults`, `match_screen.cpp:124-127`) loads
with the local outcome already decided in the world, but `GameSession::m_outcome` starts empty and `HandWon/HandLost`
never fires again (`game_session.hpp:107-109`), so a loaded decided match never reopens its results. Behaviour, not
determinism. Restart of a menu match draws a new seed (`shell.cpp:528-531`); by design per the comment, noted only.
