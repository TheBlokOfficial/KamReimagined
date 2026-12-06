# S3 mapping: AI attacks (`SET_AI_ATTACK`, pool, firing, groups and targets)

Size: the whole slice is **~1200 / ~560** (read/write lines), over the rule of thumb (700 / 350). Split in two:
**S3a ~450 / ~230** (data, import, setup save, scenario key), **S3b ~650 / ~330** (controller, `PlayerView`, state,
scenarios). Agent: `opus` for both (S3a touches a save record). Written under a context notice, so excerpts are short:
the implementer reads the ranges named. Not measured: size of the expectation-table edit beyond `:259-264,596-620`.

## 1. Origin and spec

- `docs/status.md:55`: S3, "Ataki: `SET_AI_ATTACK`, pula, odpalanie, wybór grup i celów", ~300 (unmeasured).
- ADR-0030 `docs/decisions/0030-enemy-ai.md:67-69` (verbatim): "`content` parses the `SET_AI_*` lines into a per-hand
  `AiSetup`, a plain struct in `data` ... Scenarios declare the controller and its `AiSetup` in `players[].ai`
  (defence, attacks)."
- `:71-77`: state = assignment record `{hand, kind, AiSetup}` plus opaque state "attacks with `fired` flags ...";
  "A state of an unknown kind or version is skipped and the controller starts fresh ...; a fresh start after tick 0
  marks once-attacks (`TYPE 1`) whose delay has passed as fired, so they do not fire again at once."
- `:109-114`: scenario `commands` expectation (`atLeast` N of a kind by a tick, or `none`), always paired with a group
  expectation on the effect "(the group holds the `AttackHouse` order ...)".
- `:130-131`: the attack schedule is campaign-only, stays in the classic controller.
- Design `docs/design/enemy-ai.md:36-40` (attacks, targets, whole groups, `TAKEALL`, 10 passes), `:78-79` (no known
  target: wait, deviation of Remake), `:136` (attack records with `fired`), `:164` (parse: pending record, `COPY`
  stores without reset, `TOWN_DEFENSE`/`ATTACK_FACTOR`/`RANGE` not stored), `:250-255` (scenario `attacks` key: `type`
  `once|repeat`, `counter`, `total`, `troops`, `takeAll`, `target` `unit|houseFromGroup|houseFromStart|position`,
  `position`; expectation `aiAttacksFired`), `:262` (tests: fires at `COUNTER` not before, front line kept, `TAKEALL`
  overshoot, target kinds 0 to 3), `:289` (open: wait vs count as fired; recommendation wait).
- Review `docs/design/reviews/0030-ai-as-player-review.md:32-35,72-75` (F2 done by S3f; pair command expectations
  with a group expectation).

## 2. Remake r16397 rules (Observable unless marked)

From `docs/research/kam-remake/ai-mission-settings.md:31-44,60-64,70-72` and `ai-army-behaviour.md:65-90`;
re-read in `D:\Projekty\kam_remake_ref\src\ai\KM_AIGeneral.pas:365-477,681-717` and `KM_AIAttacks.pas:62-84`.

| Rule | Tag |
|---|---|
| Runs on the hand's 27-tick cycle (`isClassicCycleTick`), after defence fill | Obs |
| Pool: idle groups with no defence position (`IsIdleToAI([FlagPoint, Halt])`: no order, or a walk of kind flag/halt or ending within 2 tiles, not in fight, no offenders), then back-line holders lowest priority first (list index descending; also idle-while-walking-to-position). Front line never | Obs |
| `CanOccur`: (repeating or not done) and `tick >= COUNTER` and men of needed types >= `TOTAL` and `> 0`; for non-`TAKEALL` also groups per type >= `TROUP_AMOUNT` | Obs |
| Non-`TAKEALL`: per type the first `n` groups, then, if men < `TOTAL`, rounds over `K` and types, only types with `n > 0`, taking group `K + n`. `TAKEALL`: rounds over `K`, types in order, one group each until men >= `TOTAL` | Obs |
| Whole groups, so men sent may exceed `TOTAL` | Obs |
| One attack per pass, pool rebuilt, at most 11 loop iterations (`Looped > 10`) | Obs |
| Every launched attack counts as occurred, even with no target | Obs (deviation here: wait) |
| Target per group at launch: 0 closest enemy unit from group position; 1 closest enemy house from group; 2 closest enemy house from `SET_AI_START_POSITION`; 3 house at `POSITION`, else enemy unit there (alive), else walk there. House beats unit; allies dropped. Houses of any type incl. unfinished | Obs |
| TYPE 0 and 2 repeating, 1 once; `RANGE` unused | Obs |
| Remake applies the order at once, so the pool shrinks between passes. Here orders apply next tick, so the controller must exclude groups it ordered in this cycle from later passes | Internal (design) |
| Closest-house distance counts cells of the footprint; exact metric of `GetClosestHouse` not re-read (`KM_HandsCollection.pas:523-567`) | gap |

## 3. Code to change or call

**Data** `src/data/include/kr/data/ai_setup.hpp:36-46`: `AiSetup {startX, startY, troops, defence}`,
`kAiSetupVersion = 1`. Add `struct AiAttack {type once/repeat, counter u32, total u16, groupAmounts[4] u16, takeAll,
target kind, x, y}` and `std::vector<AiAttack> attacks`. `src/data/src/ai_setup.cpp:13-66` `saveAiSetup/loadAiSetup`
(refuses any version but the current: `:34`). Bump to 2; load must still accept 1 (attacks empty), or a v1 save loses its
AI hand (`controller.cpp:13` makes none). Test `tests/data/ai_setup_test.cpp:11-61` (sample, round trip, cut bytes).

**Import** `src/content/src/mission_ai.cpp:29-103` `readAiSetups`: loop over `MissionCommand`, `current` hand,
`command.name`, `command.param(i)`, `command.text` (sub-field word, as `SET_AI_CHARACTER` uses at `:70`). Add
`SET_AI_ATTACK <field>`, `COPY_AI_ATTACK`, `CLEAR_AI_ATTACK` with a pending record per hand (carries over after `COPY`).
Check how the parser gives the field word and `TROUP_AMOUNT g n`, `POSITION x y` (`MissionCommand`, not read here).
Tests `tests/content/mission_ai_test.cpp`. Campaign data: `ai-mission-settings.md:46-64` (counts).

**Scenario parse** `src/content/src/scenario_parse_world.cpp:125-197` `readAi`: key list at `:135`
(`{"startPosition", "character", "defence"}`), `each(ai, "defence", ...)` pattern at `:171`; add `"attacks"` with the
vocabulary of design `:250-255`. `src/content/src/scenario_build.cpp:356-381` `applyAiSetups` copies `player.ai`: no
change except a bounds check of `position`.

**Controller** `src/ai/include/kr/ai/classic_controller.hpp:34-79`, `src/ai/src/classic_controller.cpp:71-81` `update`
(`respondToAttacks`, `leashResponders`, `fillDefencePositions` on the cycle): attacks run after `fillDefencePositions`
on the cycle. Members `m_positionGroups`, `m_responding` (`:76-78`). State v3 at `classic_controller.cpp:17`
(`kStateVersion`), `saveState/restoreState` `:360-404`. Helpers to reuse: `isAttackOrder :29`, `positionTile :38`, the
idle test of `respondToAttacks :170-174`, `view.groupType/leaderTile/canGroupWalkTo/groupInFight`.
`fillDefencePositions :234-342` releases a holder "attacking with its leader outside the radius" (`:263-267`): that is how
a launched back-line holder leaves its position (Remake `KM_AIDefensePos.pas:196-200`); pool taking must not free the
position itself.

**PlayerView** `src/sim/include/kr/sim/player_view.hpp:23-76` / `src/sim/src/player_view.cpp:67-74,123-130`:
`forEachKnownEnemyUnit/House`, `groupType`, `leaderTile`, `isEnemy`. Missing: distance from a tile to a house's nearest
cell. `sim::houseCells(plan, TilePos)` and `nearestCellDistance2` exist (`src/sim/include/kr/sim/house_cells.hpp:23-49`,
Euclidean squared), but the view has no house type table (`world.houseTypes()` is not exposed). Add
`PlayerView::houseDistance100(EntityId<House>, TilePos)` (diag metric to the nearest cell, `diagLength100` at
`direction.hpp:54`), ~15 lines in `player_view.cpp`. A unit at a tile (target 3): `forEachKnownEnemyUnit` and test
`unit.tile`; a house at a tile: same via the new query (distance 0).

**Orders** `src/sim/include/kr/sim/command.hpp:65-74` `OrderGroupAttackUnit{group, target}`, `OrderGroupAttackHouse{group,
house}`, `OrderGroupWalk{group, tile, direction}`; applied with `OrderSource::Ai` (`group_order.cpp:496-508`), gates
`group_order.cpp:254-259` (unit: `knowsUnit` unless Mission) and `:327-350` (house: `knowsHouse`). `sink.issue`
(`src/ai/include/kr/ai/command_sink.hpp:24`) returns whether queued only. No sim change.

**Save** `src/content/src/controller_set.cpp:41-55`: assignment `{hand, kind, setupVersion, setup}` plus state
`{kind, version, bytes}`; `restoreController` (`controller.hpp:45-48`) falls back to a fresh controller when the state
is refused. `kSaveContainerVersion = 6` (`src/content/include/kr/content/save_file.hpp:25`).

**Scenario expectations** `src/content/src/scenario_expect_table.cpp:259-264` `parseAttacking`
(`checkId(... {IdKind::Unit, IdKind::Group})`) and `:596-620` `groupAttacking` (true only for `GroupOrder::AttackUnit`).
House attacks need `attacking` to accept `IdKind::House` and match `GroupOrder::AttackHouse` + `targetHouse`.
Existing scenario shape: `tests/data/scenarios/ai_attack_holder_within_radius_answers.json` (`players[].ai`, `groups`,
`orders`, `expect` with `at`/`during`/`attacking`/`orderDone`). `orders` can already issue `attackHouse` from a script
(`scenario_order_table.cpp:329-335`). Not available: the `commands` expectation (ADR `:109`) and `aiAttacksFired`; do
not add them, use group expectations only (recommendation below).

## 4. Save-version consequence

- `kWorldSaveVersion`: unchanged by S3 (S3f takes 89 per `docs/recon/s3f-fog-recon/mapping.md:70-74`). Check
  `kSaveVersions` in `tests/sim/world_save_test.cpp` is not touched.
- `kAiSetupVersion` 1 -> 2 (S3a), loader accepts 1.
- Controller `kStateVersion` 3 -> 4 (S3b): adds one `fired` byte per attack after the position records; `restoreState`
  refuses v3 (the controller then starts fresh) or accepts it with `fired` derived by the fresh-start rule (below).
  Recommendation: accept v3 and derive, so an old save keeps its holders.
- `kSaveContainerVersion` stays 6: the container bytes of both parts are opaque and versioned inside. Discrepancy:
  ADR-0030 `:75` says "the container version goes up"; it is not needed for a change inside the parts.
- Fresh start rule (ADR `:76-77`): a controller that took no state and sees `view.tickCount() > 0` on its first
  `update` marks once-attacks with `counter <= tick` as fired. Needs a `m_started` flag (not saved).
- Depends on S3f: `PlayerView::knowsHouse/knowsUnit` true for every AI hand (flag in `FogState`, save v89), so house
  and unit targets pass the gates in dynamic fog; without it S3b's scenarios would need `explored: all` and still fail
  house attacks in dynamic fog. S3b should start only after S3f is on `main`.

## 5. Slices

**S3a: data, import, setup save, scenario key (~450 / ~230).** Read: `ai_setup.hpp` 54, `ai_setup.cpp` 69,
`mission_ai.cpp` 106 plus `MissionCommand` (~40), `scenario_parse_world.cpp:110-200` 90, `ai_setup_test.cpp` 62,
`mission_ai_test.cpp` ~60. Write: struct ~25, save/load v1+v2 ~40, import ~60, scenario key ~50, tests ~55 (round
trip with attacks and v1 bytes; import: carry-over after `COPY`, `CLEAR`, out-of-range `TYPE`, TOWN_DEFENSE ignored).
Test-verifiable: parse a real campaign mission's attack count from `ai-mission-settings.md`.

**S3b: pool, firing, targets, state, expectations (~650 / ~330).** Read: `classic_controller.hpp` 91 and `.cpp`
426 (can skip `:184-232` leash), `player_view.hpp` 79 + `.cpp` 133, scenario expectation `:259-264,596-620` ~50,
one scenario ~40. Write: controller ~190 (pool, `CanOccur`, selection, target, `fired`, state v4, fresh-start rule),
`PlayerView::houseDistance100` ~20, expectation `attacking` house ~20, tests ~100 (scenarios, below).
In-game verifiable: a campaign AI army marches on the enemy.

## 6. Critical tests (ADR-0017 scenarios in `tests/data/scenarios/`)

1. `ai_attack_fires_at_counter`: back-line group, `counter` N, `target houseFromGroup`; group holds `AttackHouse` at N
   (cycle tick) and not at N-27; a front-line group stays at its position.
2. `ai_attack_takeall_whole_groups`: `TAKEALL`, `total` less than the sum, sends whole groups (overshoot).
3. `ai_attack_target_kinds`: unit / house from group / house from start / position (house, unit, empty tile = walk).
4. `ai_attack_once_does_not_repeat` vs repeating refires when men return to the pool.
5. `ai_attack_waits_for_target`: no enemy known, not fired; fires when an enemy appears (deviation, `enemy-ai.md:78`).
6. Save/load: `tests/ai/classic_controller_test.cpp` state v4 round trip with `fired`, v3 accepted; one test that a
   once-attack with passed delay is not re-fired after a fresh start at tick > 0. Common scenario checks already cover
   determinism and the world save round trip.

## 7. Open questions (recommendation = Remake unless stated)

1. Attack with no known target: count as fired (Remake) or wait. Recommend wait (design `:289`); with S3f it only
   matters when no enemy house exists.
2. Closest house metric: diag metric to the nearest footprint cell (recommend; `KM_HandsCollection.pas:523-567` not
   re-read, a gap for S3b to settle read-only).
3. `commands` / `aiAttacksFired` expectations: skip, use the group expectation (`attacking` on a house) only. Recommend.
4. Does the pool exclude a back-line holder whose position is `Responding` (S2c)? Recommend yes (reserved, in a fight).
5. Peacetime: Remake skips attacks in peacetime (`IsPeaceTime`); sim has no peacetime concept (grep: none), so no gate.
6. Container version note in ADR-0030 `:75` should read "setup and state versions" (doc-writer).

## Addendum: target metric and no-target case

Closes open questions 1 and 2. Source: Remake r16397 (`D:\Projekty\kam_remake_ref`). `Changelog.txt` lists nothing
after r16397 (its top entry, `:24`, is r16397); the only related entry, `:1217` (classic AI closest-unit fix), is older.

**Target choice (`OrderAttack`, `KM_AIGeneral.pas:681-717`; one target per group, not per attack)**
- Reference point (Observable): the ordered group's own `Position` (`:693-694`), i.e. the leader/group position at
  order time. `attClosestBuildingFromStartPos` uses `fSetup.StartPosition` (`:695`). Not the attack position.
- Enemies only: `atEnemy` alliance, own hand skipped (`KM_HandsCollection.pas:531,561`). Observable.
- Houses (`TARGET_HOUSES = HOUSES_VALID`, `:683`; any type; `aOnlyCompleted=False`, `:694`): unfinished
  (site) houses qualify, destroyed ones do not (`KM_HouseCollection.pas:307-309`). Observable.
- Houses, metric: two stages (Internal). Per hand, `FindHouse` picks by squared distance from the house `Position`
  (the entrance tile) to the point (`KM_HouseCollection.pas:314-319`). Across hands, the winners are compared by
  `GetDistance`: Euclidean distance to the nearest footprint cell (`KM_Houses.pas:1046-1060`; comment
  `KM_HandsCollection.pas:550` "by house cells, not by entrance"). So the result is the nearest-footprint house only
  when the per-hand pick agrees; with one enemy hand it is the nearest by entrance tile. Observable effect small.
- Units: per hand, nearest by squared distance of integer `Position`, skipping dead/dying and not `Visible` (units
  inside a house/tower are excluded; `KM_UnitsCollection.pas:259-261`; fix `Changelog.txt:1217`). Across hands,
  compared by squared `PositionF` (`KM_HandsCollection.pas:535`). Any unit type qualifies (citizens, animals are not
  in hand lists). Observable.
- Fog of war: no check anywhere in these paths; the AI sees everything. Observable.
- Ties (Internal): strict `<` everywhere, so the first in list order wins: the lower hand index across hands
  (`:535`, `:564`), the earlier-created house or unit within a hand (`:262`, `:316`). Metric is Euclidean (square
  or root, same order), not our diag metric. Observable only through which of two equidistant targets is hit.
- `attCustomPosition` (`:696-707`): house or unit on that exact tile, non-allied, unit not dying; otherwise the group
  walks there (`:715-716`). Observable.
- Fallback (`:711-716`): house wins over unit. No target and not custom: the group is given no order.

**No target (`CheckAttacks`, `KM_AIGeneral.pas:365-477`; `KM_AIAttacks.pas:62-90`)**
- Answer (Observable): the attack counts as fired. `CanOccur` (`:62-76`) looks only at once/repeating, delay tick,
  men and group counts; it never looks at targets. When true, `CheckAttacks` calls `OrderAttack` per group (no-op
  without target), then unconditionally `Attacks.HasOccured(I)` (`KM_AIGeneral.pas:471`, sets the flag,
  `KM_AIAttacks.pas:89`). A once-attack (`not HasOccured`, `:73`) is used up and never retried; the groups stay idle.
- A repeating attack stays eligible: it re-fires on every following check while conditions hold, ordering nothing
  while no target exists. The `until` loop is capped at 11 passes "if there's no target available we could loop
  forever" (`:475-476`), which confirms the author expected no-target firing. Internal.
- Peacetime exits first (`:395`), so nothing is consumed then. Observable.

**Match with `enemy-ai.md:289` (wait when no target)**
- Q1 target metric: design is silent on the reference point; adopt group `Position`, enemy houses incl. unfinished,
  visible living units, strict-`<` ties by hand then creation order. Our diag metric to the nearest footprint cell
  differs from Remake's two-stage Euclidean (Internal choice, rarely visible).
- Q2: does NOT match. Remake fires and consumes a once-attack; the design waits. Deliberate deviation, to be logged
  in `deviations.md` if kept.
