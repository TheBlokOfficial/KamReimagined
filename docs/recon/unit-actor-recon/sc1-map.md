# SC1 map: scenario command `kill`, F4 case moved to a scenario

Mapping note, read-only, commit `b358e737` (main, 2026-12-09). Paths relative to `D:\Projekty\KamReimagined`. Spec:
status.md row SC1 (line 52), ADR-0017, `docs/architecture/content/scenario/vocabulary-tables.md` ("add a keyword" recipe,
its lines 11-23 and 70-73). Related notes: `f4-map.md` (the bug), `m1-map.md`.

## 1. How scheduled orders run today

A scenario order is `{tick, group|hand, <kind key>: body}`. Parser, resolver and issuer read one table row per keyword.

`src/content/src/scenario_order_table.hpp:13-30` (the row):

```
struct OrderDescriptor {
    std::string_view key;
    ScenarioOrderKind kind;
    bool handOnly; // a hand order (plan, house, market...), given with `hand`; otherwise with `group`
    bool (*parse)(scenario_parse::Parser& parser, const data::JsonValue& body, const std::string& path, ScenarioOrder& order);
    std::optional<sim::Command> (*command)(const sim::World& world, const ScenarioOrder& order, sim::EntityId<sim::Group> group, const ScenarioIds& ids);
    std::optional<Failure> (*resolve)(...) = nullptr;
    std::optional<sim::Command> (*second)(...) = nullptr;
};
```

`src/content/src/scenario_order_table.cpp:601-635` (`kOrders`, 29 rows, last `{"link", Kind::Link, false, parseLink, linkCommand}`;
`:637-646` `kindsAreIndices()` + `static_assert(... == Kind::Link + 1)`). Enum: `src/content/include/kr/content/scenario_file.hpp:174-204`
(ends `Split, Link`). Order struct `:210-261` (`std::string target` at `:229` carries a unit/group/house id; `at`, `tick`, `group`,
`hand`).

`src/content/src/scenario_run.cpp:9-35` (the runner; `issueDueOrders`, called by `ScenarioRun::issueDue` at `:64-66`, by
`ScenarioRun::advance` as the `preTick` at `:54-62`, and by the game's `content_scenario_driver.hpp:23` `beforeTick`):

```
for (; cursor < orders.size() && orders[cursor].tick <= world.tickCount(); ++cursor) {
    const ScenarioOrder& order = orders[cursor];
    if (order.tick < world.tickCount()) { continue; }
    if (order.hand) { for (const auto& command : commandsFor(world, order, {}, ids)) { if (command) { world.enqueue(*order.hand, *command); } } continue; }
    const auto group = idOf<sim::EntityId<sim::Group>>(ids, order.group);
    const sim::Group* state = group ? world.groups().get(*group) : nullptr;
    if (state == nullptr) { continue; }   // the group is gone
    for (const auto& command : commandsFor(world, order, *group, ids)) { if (command) { world.enqueue(state->owner, *command); } }
}
```

Tick order inside one tick: `src/content/src/command_loop.cpp:12-26` `runCommandTick`: `preTick` (orders) -> command log
`appendCommandLog` (from `world.pendingCommands()`) -> `world.tick()` -> observe -> controllers. Inside `World::tick`,
queued commands apply late, after units, houses and projectiles (`src/sim/src/world.cpp:995-1014`, stable-sorted by hand,
`kNoHand` last).

Parse: `src/content/src/scenario_parse_orders.cpp:19-25` demands exactly one of `group` / `hand`:

```
if (groupValue.valid() == handValue.valid()) { return fail(value, path, "needs exactly one of group, hand (found ...)"); }
```
and `:57-61` rejects a mismatch between `descriptor.handOnly` and the key used. `:9` the allowed top-level keys are
`tick, group, hand, facing` plus every table key. Resolve: `scenario_orders.cpp:12-36` (hand must be a player; calls
`resolve`). Command build: `scenario_orders.cpp:39-46` `commandsFor` calls `row.command(...)` unconditionally (a null
`command` would crash).

## 2. How units are addressed

`src/content/include/kr/content/scenario.hpp:28-31`:
```
using ScenarioEntity = std::variant<sim::EntityId<sim::House>, sim::EntityId<sim::Unit>, sim::EntityId<sim::Group>>;
using ScenarioIds = std::map<std::string, ScenarioEntity, std::less<>>;
```
`units[].id` in the file ("units": `{ "id": "cutter", "type": ..., "at": [x,y], "condition": N }`, e.g.
`tests/data/scenarios/starvation_diagonal_exit.json:33`) fills `ids` with `EntityId<Unit>`. A unit body is parsed with
`Parser::checkId(value, path, name, {IdKind::Unit})` (as `parseAttackUnit`, `scenario_order_table.cpp:106-109`, uses
`targetBody(..., {IdKind::Unit, IdKind::Group})`); `attackUnitCommand` `:317-340` shows resolving a unit id and dropping the
order when `world.units().get(target) == nullptr`. Lookup helper `idOf<Id>(ids, name)` `scenario_internal.hpp:42-48`.
`ScenarioEntity` holds `EntityId`, so a unit killed earlier still resolves its slot; `World::kill` returns silently for a dead
or dying unit (below).

## 3. The death entry point and reachability

`src/sim/include/kr/sim/world.hpp:663-670` (public):
```
// ADR-0011 pkt 10: starts the death of a unit that is alive and not dying yet; nothing otherwise. ...  `hand` is the killer's.
void kill(EntityId<Unit> id, std::uint8_t hand);
```
`src/sim/src/unit_death.cpp:14-27` `hit()` ends in `kill(id, hand)` when hitPoints reach 0 (the combat path: the projectile
and melee code call `hit`; so `kill` is the common death function), `:29-31`:
```
void World::kill(EntityId<Unit> id, std::uint8_t hand) {
    Unit* unit = m_units.get(id);
    if (unit == nullptr || !m_units.isAlive(id) || isDeadOrDying(*unit)) { return; }
```
then `UnitDied` event with `killerHand`, hand stats (`:38-43`), `startDying` (`:92-103`, see f4-map.md section 1).
Other callers: `unit_walk.cpp:432` starve (`kill(id, kNoHand)`), `house_work.cpp:467` fish shoal.

Reachability: `kr_content` depends on `sim` (`docs/architecture/overview.md:52`: content DEPS core, data, sim, ai), and
`issueDueOrders` already holds `sim::World&`, so the runner can call `world.kill(unit, kNoHand)` directly. `kNoHand = 255`
(`src/sim/include/kr/sim/command.hpp:278`). No new sim API and no module edge needed. A player cannot reach it: it is not a
`sim::Command` (`command.hpp:268` variant, applied by `kNeedsHand`/`apply` at `world.cpp:1004-1013`), so the net and the command
codec never carry it. Keep it that way: do NOT add a `Command` alternative (any `Command` is decodable from the wire and
enqueueable by any hand).

Doc comment note: `world.hpp:717-720` says public calls (kill among them) append to `m_events` before the next tick, which
clears them at its start: a scenario kill's `UnitDied` event is cleared by `tick()` before any reader of `lastEvents()` sees
it in `ScenarioRun::advance`, but the game session reads events after `tick()` (`game_session.cpp:103`), so in the game the
event is lost (no death sound or message for a scripted kill). Harmless for tests; mention in the doc comment. Hash and
statistics change at once (kill counts the unit out, `unit_death.cpp:38-43`).

## 4. The trap: command-log replay

`tests/content/scenario_files_test.cpp:166-188` runs for every scenario file: a replay from the start snapshot plus the first
run's command log, "with no scripted orders and no controllers", must give the same hash at every sample.
`tests/content/scenario_support.hpp:91-111` `replayLog` ticks with `enqueueLoggedCommands` only. A direct `world.kill` is
not a queued command, so it is not in the log, and the replay diverges: the `kill` scenario would fail its own replay check.
Same for `src/game/src/game_session.cpp:85-102` (comment: "Every route a command takes ... ends in the world's queue, and the
shared loop logs it") and `tests/content/mission_determinism_test.cpp:557-566` (missions have no kill orders, unaffected).

Options:
- A (recommended): keep the direct call; teach `replayLog` to apply the scripted kills. It is a test harness (it already loads
  a fresh `Scenario` of the same file, so `again.orders` and `again.ids` exist): in its `preTick`, besides
  `enqueueLoggedCommands`, run a new content function that applies only the world-action orders due now. Cheap (about 10
  lines). The kill is then "scenario data like the initial setup", not log content. Document in the `replayLog` comment and in
  scenarios README that a scripted kill is not logged. A saved game of a scenario keeps no schedule (orders are "scenario
  data, not world state", `scenario.hpp:83-86`), already true of every order.
- B: a sim-side one-shot queue that is not a `Command` (e.g. `World::scheduleKill`, state saved and hashed, logged by a new
  entry kind). Bigger: save-format version, codec change. Not recommended for a test tool.
- C: a `Command` alternative restricted to a "scenario source". Rejected: violates "players never issue it" in multiplayer
  (the owner's requirement).

## 5. Design of the keyword (recommendation)

- Syntax: `{ "tick": 12, "kill": "leaver" }` (body = unit id). No `group`/`hand` (the killer is `kNoHand`, like starvation).
- Table: `OrderDescriptor` gains a second action form for a world action: `void (*apply)(sim::World&, const ScenarioOrder&,
  const ScenarioIds&) = nullptr;`, with `command` null for it (or a third `Kind` category). `commandsFor`
  (`scenario_orders.cpp:43-45`) must tolerate null `command` (return `{nullopt, nullopt}`), or `issueDueOrders` branch
  on `row.apply` first. `handOnly` stays false; a new bool `scripted`/`worldAction` marks "neither group nor hand".
- Parser (`scenario_parse_orders.cpp:21-25,57-61`): when the keyword's row is the world-action kind, neither `group` nor `hand`
  is allowed (and both are an error); otherwise unchanged. This needs the key scan (`:42-53`) done before the group/hand check
  (today the group/hand check is first), so reorder or tolerate "neither" and validate after the kind is known.
- Body: `targetBody(p, body, path, order, {IdKind::Unit})` (existing helper `scenario_order_table.cpp:96-104`), so an unknown or
  wrong-kind id is a load error with the usual message.
- Enum: add `Kill` after `Link` (`scenario_file.hpp:203`), row after `link` (`kOrders` size 29 -> 30,
  `static_assert` `:646` to `Kind::Kill`). `tests/content/scenario_file_test.cpp` has 39 mentions of the kinds (an
  exhaustive/size test may count 29): check when editing. `kindKeys` message in error strings lists keys in table order: any
  test that matches the "needs exactly one of walk, halt, ..." text must be updated.
- Runner action: `idOf<EntityId<Unit>>(ids, order.target)`, `world.units().get(id) != nullptr` else skip silently (like a click
  on nothing), then `world.kill(id, sim::kNoHand)`.
- Timing: preTick, so the kill happens at the start of tick N, before `world.tick()` (before the unit's update). That is the
  same position as the C++ test's `world.kill` after `leaveHouse` and before the first `tick()`.

## 6. The test to move

`tests/sim/world_save_test.cpp:1334-1378` (comment `:1334-1335`; whole case verbatim in short):

```
TEST_CASE("A unit killed at step 0 of a diagonal step out lies still and leaks no vertex", "[sim]") {
    ... definitions.combatTraits.resize(2); definitions.combatTraits[0].dieCount.fill(4);
    World world(Terrain(16, 16), kSeed, houseTypes(), definitions, passabilityRules(), treeRules());
    house = world.insertBuiltHouse(0, 0, 14, 14);  entrance{14 + entranceOffsetX, 14};  below{entrance.x, 15};
    leaver = world.insertUnit(kSoldier, 0, below, Direction::S, kFedCondition);  world.enterHouse(leaver, house);
    tick until insideHouse (<= 50);
    // The tile below the door is taken, so the step out goes to a side, diagonally.
    world.insertUnit(kSoldier, 0, below, Direction::N, kFedCondition);
    world.leaveHouse(leaver);                     // step out started OUTSIDE the unit's update
    before = *world.units().get(leaver);  REQUIRE(before.step == 0);  REQUIRE(next.x != tile.x && next.y != tile.y);
    world.kill(leaver, kr::sim::kNoHand);
    for (i < 10 && unit alive in pool) { world.tick();  if present: CHECK(tile == before.tile, next == before.next, step == 0);
                                          CHECK(verticesMatch()); }          // rebuilt VertexOccupancy == world's
    CHECK(world.units().get(leaver) == nullptr);   // removed (dieCount 4 + ...)
    CHECK(world.vertexOccupancy().canCross(before.tile, before.next));  CHECK(verticesMatch());
}
```
After removal of the case, check that `kr::sim::VertexOccupancy`, `kSoldier`, `kFedCondition`, `kr::sim::kNoHand` and
`houseTypes()`/`unitDefinitions()` helpers are still used by other cases in that file (they are: the neighbouring case
`:1300-1331`). It is the case immediately before `loadWorld rejects a corrupt save` (`:1380`).

Scenario expressibility. Per-tick checks already present: `tests/content/scenario_checks.hpp:156-174` `checkOccupancy` rebuilds
tile and vertex grids from the units after every tick and fails the run (the "verticesMatch" per tick; default on, scenario
files cannot weaken beyond `checks`). Per-tick "lies still" = expectation `{"during":[a,b],"unit":"x","alive":...,"position":[px,py]}`
as in `unit_killed_mid_step_stays.json:44-49` (position in 1/100 tile). Unit leaving the house diagonally with a blocker on the
tile below the door: pattern of `starvation_diagonal_exit.json:32-43` (house `at [9,10]`, woodcutter inside via
`condition: 4`, blocker group walks to the tile below the door at tick 22, exit on tick 40). The unit's exit has to be started
outside its own update (leaveHouse called from a house or task phase, e.g. `house_work.cpp:977` field step Leave, `deliver.cpp:299`,
`inn.cpp`; in the C++ test it is the test's direct call), so that at the start of the next tick the unit is at step 0 with
`next` set and no vertex held. In the starvation scenario the exit is `unit_walk.cpp:420` (inside the unit update, the F-164
variant), which is a different path; for F4 pick a worker whose exit is made by `updateHouses` (a worker leaving for work).
Which house/task gives "step 0 at the start of tick N" is a measurement the implementer must do by running (add `kill` at a
guessed tick, read the `position`/`insideHouse` values the failure message prints). Kill tick = the tick after the exit starts.
The assertions to keep: after the kill the corpse position is constant until removal, `alive` false, and the unit is gone and
the per-tick occupancy check stays green (the leak was only visible through that check, so make sure
`checks.occupancy` is not disabled; a leak would also leave the opposite diagonal blocked: a second unit trying to cross
afterwards, optional, see Open Questions 3).
The F4 fix (in `main`, f4-map.md): confirm before writing that the scenario FAILS when the fix is reverted (impl cannot revert
sim code; instead check the failing mechanism by reading `unit_walk.cpp:297-304,364-375` guards). The C++ test is the only
current guard, so do not delete it until the scenario passes.

## 7. Ordinary combat death scenario (must remain)

Existing scenarios whose pass condition is a unit death from combat (no scripted kill): `archers_stationary_target.json`
(serf shot by bowmen, `alive: false` by tick 100), `warrior_civilian_switch.json:35` (`{"by": 58, "unit": "serf", "alive": false}`),
`result_counters_melee.json` (nine deaths by melee, counters), `melee_9v9_*`, `archer_range_edge.json`. Death by starvation
(`starvation_*`) and `unit_killed_mid_step_stays.json` (decay death) are not combat. So "keep one scenario of death in ordinary
combat" is already satisfied; the implementer writes nothing new for it, only names it in the return (recommend
`warrior_civilian_switch.json` or `archers_stationary_target.json`) and does not touch them. A `kill` order is NOT a combat
death (its path skips `hit` and the projectile/fight code), which is why this is called out.

## 8. Files likely touched

| File | Change | Lines (w) |
|---|---|---|
| `src/content/include/kr/content/scenario_file.hpp` | enum `Kill`, comment of the group/hand split (`:173`) | 4 |
| `src/content/src/scenario_order_table.hpp/.cpp` | descriptor field `apply` (or flag), parse fn (reuse `targetBody`), row, size 30, apply fn | 30 |
| `src/content/src/scenario_parse_orders.cpp` | neither-group-nor-hand rule for a world action | 15 |
| `src/content/src/scenario_orders.cpp`, `scenario_internal.hpp` | tolerate null `command`; expose an `applyWorldOrder`-style function for the replay helper | 20 |
| `src/content/src/scenario_run.cpp`, `scenario.hpp` | `issueDueOrders` branch + header comment (`:74-79`) | 15 |
| `tests/content/scenario_support.hpp` | `replayLog` applies the scripted world actions (option A) | 10 |
| `tests/content/scenario_file_test.cpp` | parse cases for `kill` (ok, unknown unit, group/hand given, wrong body); fix any table-size or key-list assertion | 40 |
| `tests/data/scenarios/<name>.json` | new F4 scenario | 60 |
| `tests/sim/world_save_test.cpp` | delete `:1334-1378` | -45 |
| `docs/architecture/content/scenario/vocabulary-tables.md` (`:19`, `:70-73`), `tests/data/scenarios/README.md` (Polish, order table), `docs/status.md` SC1 row | doc | 25 |
Tests registered by glob: new scenario files are picked up by `tests/CMakeLists.txt:274-275` (CONFIGURE_DEPENDS), no edit.

## 9. Size and fit

Read beyond the excerpts (lines): `scenario_file_test.cpp` order-related parts (~250), `scenario_parse_internal.hpp`
(`checkId`, `IdKind`, ~80), `README.md` scenarios order-table section (~60), `vocabulary-tables.md` (~100), ADR-0017 skim (~60),
`unit_walk.cpp:280-440` and one house task (to pick the exit) (~200), scenario for shape (~60) = about 810. Write: ~235 (table
8) net -45 = ~190 lines code, tests and docs. Size `810/240`.

Tokens: ~810 read lines ~14k, ~240 write ~5k, scenario measurement cycles (3-4 builds/runs of the content tests, each a queue
wait): 10-20k extra. Fixed ~88k + build ~40k + 14k + 5k + 15k = ~162k worst, ~145k typical. Tight against 150k; the risk is the
measurement of the F4 scenario's kill tick and the parser reorder, not the line count. Recommendation: one slice but cut at the
seam if the brief is long: SC1a = keyword + runner + parser tests + replay helper + docs (no scenario); SC1b = F4 scenario
and the C++ case removal. Together they fit only just; split when the owner prefers margin. If kept as one, the brief must
name the exact parse structure (section 5) and the exit mechanism to use for the scenario so the agent does not search.

Model: sonnet (content module and tests, no sim code, no save change); opus is not needed unless the replay question (section
4) turns out harder. The decisions that need care are in this note.

## 10. Overlap with M1a (concurrent, branch, `src/sim` waitDoorway)

- Source files: none shared. M1a edits sim door-wait code (`m1-map.md` section 5: `unit_interaction.cpp`, `world_houses.cpp`
  area, scenarios under `tests/data/scenarios` such as `woodcutter_door_blocked.json`, `march_column_pass.json`, and new door
  scenarios). SC1 touches `src/content`, `tests/content`, `tests/sim/world_save_test.cpp`, one new scenario file.
- Behavioural overlap: M1a changes timing where a unit waits next to a door while another steps out (`m1-map.md:104-107`). The
  F4 scenario is exactly that geometry (blocker below the door, diagonal exit); its tick values (exit tick, kill tick) can shift
  when M1a merges. Both agents add new files in `tests/data/scenarios/`, so no merge conflict on names, but SC1's measured
  ticks must be re-run after M1a lands. Recommend: SC1 starts after M1a merges, or the scenario avoids the waiting door row
  (blocker permanently on the tile below, the side tiles free, so it is not a waitDoorway case: a diagonal exit is taken at once).
- `docs/status.md` rows (M1a/SC1) and `tests/CMakeLists.txt` are the only likely conflict sites; scenarios need no CMake edit.

## 11. Open questions

1. Replay of a scripted kill (section 4). Recommendation: option A, `replayLog` re-applies scripted world actions; no
   command-log or save-format change. The owner confirms or picks B.
2. Where the `kill` event goes in the game: `UnitDied` appended before `tick()` is cleared by `tick()` (section 3), so no sound or
   message in the game. Recommendation: accept (a scripted kill is a test tool); do not add events code.
3. Does the new scenario need a "leak is visible" check beyond the per-tick occupancy check? Recommendation: no; the per-tick
   rebuild check is the one that caught F-164; add a final `{ "at": N, "unit": ... }` position/`alive` and rely on
   `checkOccupancy`. If the owner wants the C++ line `canCross(before.tile, before.next)` kept, add a second unit crossing the
   same diagonal after the corpse is removed (only if it stays under ~20 lines of JSON).
4. Keyword name and shape: `"kill": "<unit id>"` with no `group`/`hand`. Alternatives (`"hand": 255`) rejected: a hand is the
   killer's in `World::kill`, and `hand`-orders are gated as the player's. Recommendation as in section 5.
5. Kill of a group member by its group id? Not now; unit ids only (a group member without a `units[]` id cannot be named,
   as `attackUnit` already works around by using the group's leader). Recommendation: unit only.
