# Load validation map (pinned to a5deb90)

Mapping note for the `sim` load-validation slice. Read-only recon; no code changed. Excerpts are trimmed; ranges are
exact in the pinned tree.

**Files.** `src/sim/src/world_save.cpp` (entry), `src/sim/src/world.cpp` (visitFields, housesMatchTerrain,
unitsMatchGroups, deliveriesMatchHouses), `src/sim/src/plan.cpp` (plansMatchWorld, builderLinksHold, plan wip),
`src/sim/src/{unit_death,animal_steer,school}.cpp` (HandStats sites), `src/sim/include/kr/sim/{hand_stats,unit,group,world}.hpp`,
`tests/sim/world_save_test.cpp` (patterns). Findings: `save-hash-army.md` rows 2, 3, 6, 8; `save-hash-economy.md` rows 1-4, 7, 8.

## Entry point and failure reporting

`loadWorld` (`src/sim/src/world_save.cpp:25-46`) loads into a scratch `World`, commits only when the reader is ok.
Failure is `core::ReadError` (`InvalidValue` for a failed `ar.check`); `world` is untouched on failure
(`world_save.hpp:27`). Checks run inside `World::visitFields` (`world.cpp:2299-2497`), each as `ar.check(...)` after the
section loads, under `if constexpr (Ar::kLoading)`; order: terrain, trees, fields, houses (`housesMatchTerrain`,
2363-2369), units+groups (`unitsMatchGroups` + the units `forEach` + houses `forEach`, 2373-2453), plans
(`plansMatchWorld`, 2459-2466), food demands, deliveries (`deliveriesMatchHouses`, 2480-2486), projectiles.

```
world_save.cpp:25-46  loadWorld(...): World loaded(Terrain(1,1), world.seed(), ...); World::visit(archive, loaded);
                      if (reader.ok() && reader.remaining() != 0) reader.fail(InvalidValue);
                      if (reader.ok()) world = std::move(loaded); return reader.error();
world.cpp:2499-2520   World::visit: loads into `loaded`, then rebuildCaches/rebuildPlanIndex, self = move(loaded)
```

## Test pattern to copy

`tests/sim/world_save_test.cpp:670-740` (site/lock test) builds a valid world, patches the saved bytes or the terrain,
and loads into a fresh `makeWorld()`:

```cpp
// 705-708
const auto load = [](const std::vector<std::byte>& bytes) { World target = makeWorld();
                                                            return kr::sim::loadWorld(bytes, target); };
// 700  replaceOnce(bytes, houseRecord(done), houseRecord(changed));   // patch one house record
// 725  CHECK(load(site(BuildState::Fenced, all(TileLock::House))) == ReadError::InvalidValue);
```

`tests/sim/world_save_test.cpp:1010-1028` has `rejects(bytes, expected)` which also checks the world hash is unchanged.
A struct-level patch (`House changed = done; ...; replaceOnce(...)`) is the easiest way to set `x`, `startTick`,
`bornTick`, stock and so on. **Existing test to change:** 732-739 asserts that a lone `RoadWork` and `FieldWork` lock
with no task load (`ReadError::None`, comment "RoadWork and FieldWork need no house"). Item 3 reverses that; the test
must now expect `InvalidValue` and a positive case needs a FieldWork-phase builder.

## 1. DieTask.startTick and Group::bornTick

(a) Loaded:

```
unit.hpp:395-408   struct DieTask { DiePhase phase; std::uint32_t startTick = 0; ... ar.value(self.startTick); }
group.hpp:51       std::uint32_t bornTick = 0;      group.hpp:102  ar.value(self.bornTick);
```

Uses: `unit_death.cpp:111 if (m_tick == die.startTick)`, `:115 if (m_tick - die.startTick >= dieTicks(unit))`;
`group_order.cpp:731 const std::uint32_t age = m_tick - group.bornTick;`; `group.hpp:92 flagFrame = tick - bornTick`.
Writers: `unit_death.cpp:57` (`PendingExchange`, `startTick = 0`), `:91` (`Animating`, `startTick = m_tick`);
`world.cpp:653` and `barracks.cpp:142` set `bornTick = m_tick`.

(b) Where the check fits. The units `forEach` already has the pattern (`world.cpp:2424-2428`):

```cpp
const auto* order = std::get_if<MemberOrderTask>(&unit.task);
ar.check(order == nullptr || order->houseAttackTick <= self.m_tick);
ar.check(unit.lastShotTick <= self.m_tick);
```

Add there: `const auto* die = std::get_if<DieTask>(&unit.task); ar.check(die == nullptr || die->startTick <= self.m_tick);`.
Rule detail: `PendingExchange` legitimately holds `startTick == 0`, which is `<= tick`, so one `<=` check suffices.
For `bornTick`: `unitsMatchGroups` (`world.cpp:279-300`) has no tick parameter. Simplest: a groups loop in the same
`self.m_units.forEach` neighbourhood, e.g. `self.m_groups.forEach([&](EntityId<Group>, const Group& g){ ar.check(g.bornTick <= self.m_tick); });`
placed after the `unitsMatchGroups` check (2377-2378); no signature change. (Alternative: add a `std::uint32_t tick`
parameter to `unitsMatchGroups`; touches one call site, 2377.) `m_tick` is loaded before the pools (world header).

## 2. House and plan x/y overflow, off-map houses

(a) Loaded: `house.hpp:209-210` `House::x`, `House::y` raw `int32`; `plan.hpp:29-30` `HousePlan::x`, `y`. No range check
in either `visit` (finding economy row 1, 2).

(b) The overflow sites:

```cpp
// world.cpp:48-64 forEachPlanTile: tileX = x + column - kHousePlanPositionColumn; tileY = y + row - kHousePlanPositionRow;
//   if (plan[row][column] != None && terrain.containsTile(tileX, tileY)) visit(tileX, tileY);   // off-map tiles skipped silently
// world.cpp:173-179 (inside housesMatchTerrain's houses.forEach, after the type/owner guard at 116-119)
const std::uint8_t allowed = footprintLocks(house.buildState);
forEachPlanTile(terrain, types.types[house.type].plan, house.x, house.y, [&](std::int32_t x, std::int32_t y) { ... });
// plan.cpp:91-99 plansMatchWorld
m_housePlans.forEach([&](EntityId<HousePlan>, const HousePlan& plan) {
    valid = valid && plan.hand < kMaxPlayers && plan.type < m_houseTypes.types.size();
    if (valid) { data::forEachFootprintTile(m_houseTypes.types[plan.type], plan.x, plan.y,
                     [&](data::FootprintTile at, data::HousePlanTile) { valid = valid && m_terrain.containsTile(at.x, at.y); }); }
});
```

Where it goes: in `housesMatchTerrain`, right after the type/owner guard (line 119), require
`terrain.containsTile(house.x, house.y)` (no arithmetic, so no overflow; `containsTile` takes int32, check it compares
without adding). That removes the overflow because a contained `x`/`y` is in `[0, 2^16)`-ish and adding at most the plan
size cannot overflow. Then, to reject partly off-map houses (economy row 3), make `forEachPlanTile` callers count: in
the same lambda compute the number of plan tiles `!= None` and compare with the number visited, `valid = false` when
different (mirror of `plansMatchWorld`'s every-footprint-tile rule). In `plansMatchWorld`, add
`m_terrain.containsTile(plan.x, plan.y) &&` before `forEachFootprintTile` (line 94). `x`/`y` of a plan/house is a
tile position (house position = entrance tile column offset, see `completeSite` `world.cpp:738`), not a vertex.
Decision needed: none; a placed house always has its whole footprint on the map (`plansMatchWorld` already demands it
for plans). `insertBuiltHouse` (public) may let a caller build a house partly off the map: not checked here; if tests
or scenarios do that, the new check would reject their saves (check `insertBuiltHouse`'s own validation before
adding).

## 3. Stray RoadWork and FieldWork locks

(a) Loaded: terrain locks `terrain.cpp:111-120` (range only, `<= kTileLockMax`, `terrain.hpp:49`).
(b) Existing one-direction check, `plan.cpp:141-146` (inside `builderLinksHold`, which `plansMatchWorld` calls first):

```cpp
// F6: a field's work holds no plan or site, only its tile's lock until the last phase.
if (task->phase == BuildPhase::FieldWork) {
    valid = valid && m_terrain.containsTile(task->tile.x, task->tile.y) &&
            (task->step >= fieldWorkSteps(task->kind) ||
             m_terrain.lockAt(task->tile.x, task->tile.y) == fieldWorkLock(task->kind));
    return;
}
```

`world.cpp:181-188` housesMatchTerrain: "RoadWork and FieldWork are not checked here". Lock semantics:
`unit.hpp:605-618` (`fieldWorkSteps(kind)` = `kRoadWorkSteps` 9 for Road else other; `fieldWorkLock(kind)` =
`RoadWork` for Road, `FieldWork` otherwise). Road lock set at step 1 (`build_field.cpp:214`), cleared at step 8
(`:261`); corn/wine set at `build_field.cpp:85`/`142`; `dropFieldWork` (`:274-282`) clears only when
`step < fieldWorkSteps` and the lock matches. So the invariant is: lock L at tile T exists iff a live builder has a
FieldWork-phase `BuildTask` with that tile, `step < fieldWorkSteps(kind)`, `fieldWorkLock(kind) == L`.

Fix shape (economy row 7): in `builderLinksHold`'s `forEachAlive` loop, collect the lock-holding tiles
(`std::vector<std::uint32_t>` of `tileIndex`, like the existing `sites` vector) when `step < fieldWorkSteps`; after
the loop, iterate `m_terrain.locks()` and `valid = false` for a RoadWork/FieldWork lock not in the sorted set, and for a
tile named twice (`std::ranges::sort` then adjacent-equal). Lock kind must equal the task's `fieldWorkLock(kind)`:
store `(index, lock)` pairs. Open question for the implementer: is the tile lock at step `1` already set when the task
is created (`startFieldWork` `build_field.cpp:52-64` runs `updateFieldWork` at once, step 1 sets RoadWork), so a task
with `step == 1` that never ran its first update cannot be saved? A save is taken between ticks, so yes the lock is
present; the existing check (`step >= steps || lock == expected`) already relies on it for Corn/Wine, whose lock is
set at `:85`/`:142` (verify that Corn/Wine lock is set by the time `startFieldWork` returns; not verified).

## 4. Non-arms wares in a barracks

(a) Loaded: `House::stock` (a per-ware count array) via `House::visit`; deliveries `Delivery::ware`.
(b) Existing: `housesMatchTerrain` has `world.cpp:137-138` (`accepts != None || market || none(house.stock)`) and
`:162-164`; `deliveriesMatchHouses` (`world.cpp:457-535`) is a `World` member with `m_wares`. Helpers:
`ware_slot.hpp:56` `isBarracks(types, house)`, `:84` `isArmsWare(wares, ware)`; existing runtime guard `world.cpp:1248`
(`if (barracks && !isArmsWare(m_wares, command.ware))`).

```cpp
// world.cpp:2435-2442  the houses forEach after the units (a World member context: self.m_wares, self.m_houseTypes reachable)
self.m_houses.forEach([&ar, &self](EntityId<House> id, const House& house) {
    ar.check(house.workAnimStart <= self.m_tick);
    ar.check(self.schoolMatchesType(house) && house.trainingStart <= self.m_tick);
    ar.check(self.recruitsHold(id, house));
    ar.check(self.innSlotsHold(id, house));
```

Where it goes: stock: here (2435 loop) because `housesMatchTerrain` takes no wares: add
`ar.check(!isBarracks(self.m_houseTypes, house) || nonArmsStockIsZero)` looping `ware < kWareCount` with
`house.stock[ware] == 0 || isArmsWare(self.m_wares, ware)`; also `house.reserved[ware]` (barracks reserved may
exceed stock by design, line 163, but a non-arms `reserved` is equally impossible). Alternative: add a `const
data::WareTable&` parameter to `housesMatchTerrain` (one call site, `world.cpp:2366`). Delivery: in
`deliveriesMatchHouses` after `target` is resolved (line 520), `if (target != nullptr && sim::isBarracks(m_houseTypes, *target) && !isArmsWare(m_wares, delivery.ware)) { valid = false; return; }`.
Question to confirm: a barracks may legitimately hold non-arms stock via a recruit-free path (e.g. a `Delivery` of a
non-arms ware picked up from a barracks source during evacuation, line 486-493 comment); only the target and stock
checks are proposed, not the source.

## 5. HandStats hold consistency

(a) Loaded: `hand_stats.hpp:34-45` (all five fields visited; only `open <= quantity` checked) and `world.cpp:2299-2304`:

```cpp
// hand_stats.hpp:8-24  HouseStats{quantity, wip, open}  UnitStats{quantity, training}  (uint16)
// world.cpp:2302-2304
for (auto& stats : self.m_handStats) { HandStats::visit(ar, stats); }
```

(c) The counting rules, per site (`+` = increment site, `-` = decrement site):

```
+ houses.wip       plan.cpp:198        placeHousePlan: ++wip when the plan is created
= houses.wip       plan.cpp:232        openSite: plan killed, site created: "no counter changes" (so wip = plans + non-Done houses)
- houses.wip       plan.cpp:281        removeHousePlan:  m_housePlans.kill(id); --m_handStats[hand].houses[plan.type].wip;
+ houses.quantity/open   world.cpp:698-700   insertBuiltHouse: ++quantity; ++open
- wip, + quantity, + open world.cpp:730-733   completeSite: --wip; ++quantity; ++open
+/- open           world.cpp:1301-1307 SetClosedForWorker: closedForWorker toggles; --open when closing, ++open when reopening
                                       (barracks and house types without a worker are skipped, 1296-1298)
- quantity/open/wip world.cpp:1893-1902 destroyHouse: Done -> --quantity, and --open when !closedForWorker; else --wip
- units.quantity   unit_death.cpp:37-38 kill(): at the death tick, owner < kMaxPlayers
- units.quantity   animal_steer.cpp:156-157 vanish(): only when !isDeadOrDying(unit) (a unit leaving without a death)
+ units.quantity   world.cpp:608-609   createUnit: owner < kMaxPlayers
+ units.training   school.cpp:50-51    SchoolEnqueue: by the number actually added
- units.training   school.cpp:173      updateSchools: when the trainee in slot 0 graduates (the unit then counts in quantity)
+/- units.training school.cpp:136-146  countTraining(house, sign): every non-kNoTrainee slot with trainee < units.size();
                                       destroyHouse calls it with -1 (world.cpp:1904)
```

Recount rule to implement (`handStatsHold()`, a `World` member run after `plansMatchWorld`, i.e. after
`world.cpp:2464`; the brief's "five decrement sites" are `unit_death.cpp:38`, `animal_steer.cpp:157`, `world.cpp:1895-1901`,
`school.cpp:173`, `plan.cpp:281`):

- `houses[type].quantity` = living (`m_houses.forEachAlive`) houses of `owner`/`type` with `buildState == Done`.
- `houses[type].open` = those Done houses with `!closedForWorker`.
- `houses[type].wip` = living houses of the hand with `buildState != Done` plus living `HousePlan`s of `hand`/`type`
  (field plans are not counted: `placeHousePlan` is the only `++wip`).
- `units[type].quantity` = living units with `owner < kMaxPlayers` that are not `isDeadOrDying` (`unit.hpp:944`):
  `kill()` decrements at the death tick while the corpse stays in the pool; a `PendingExchange` die task also counts as dying.
- `units[type].training` = per living school (`schoolQueue`), each slot `!= kNoTrainee` of `house.owner`, type =
  trainee (`school.cpp:141-145`), slot 0 included.

Points to verify when implementing: (1) `m_houses.forEachAlive` vs `forEach` (a house destroyed this tick is not alive
but its slot exists until the sweep, `destroyHouse` decrements at once, so use alive); a dying house left in the pool
must not be counted. (2) A house with `owner >= kMaxPlayers` is rejected by `housesMatchTerrain` already. (3) Because
no sim decision reads `HandStats`, the alternative is to stop saving it and rebuild it from the pools on load; that
changes the save layout (version bump to 71, `kSaveVersions` row) and is a decision, whereas an added check does not.

## 6. SteerAction owner and stuckFor

(a) Loaded: `unit.hpp:223-233`:

```cpp
struct SteerAction {
    std::uint8_t desire = 0;       // wraps like the Remake's Byte
    std::uint16_t stuckFor = 0;    // consecutive ticks without any neighbour to step to
    ... ar.value(self.desire); ar.value(self.stuckFor);
};
```

Use: `animal_steer.cpp:123-127`: `if (++steer.stuckFor > rules.stuckTicks) { onAnimalActionDone(unit); }` with
`stuckTicks` 1..60000 (`data/movement_rules.hpp:104`, `movement_rules.cpp:156`), `m_unitDefinitions.animal.stuckTicks`.
Valid range therefore `stuckFor <= stuckTicks` (the action is replaced when it exceeds). The only writer of a
`SteerAction` is `animal_steer.cpp:45` via `onAnimalActionDone`, called from `unit_walk.cpp:311-313` only for
`owner == kNatureOwner` with `NoTask` and from `updateSteer` itself (a Steer already exists), so a `SteerAction` on a
non-nature unit is unreachable. `canSteer(type)` (`animal_steer.cpp:31-36`) depends on the global animal rules, not on
the type: it is true for soldiers too, so the runtime gate does not protect.
(b) Add to the units `forEach` (`world.cpp:2421-2428` neighbourhood):
`const auto* steer = std::get_if<SteerAction>(&unit.action); ar.check(steer == nullptr || (unit.owner == kNatureOwner && steer->stuckFor <= self.m_unitDefinitions.animal.stuckTicks));`

## Spec/finding rows extracted

```
army row 2 (minor): DieTask::startTick not checked against m_tick; m_tick - startTick wraps, corpse removed next tick. Fix at world.cpp:2379-2429.
army row 3 (minor): Group::bornTick not checked; unsigned age wraps (phase of fightCheckEvery/orderDoneEvery, huge flagFrame). Fix in unitsMatchGroups world.cpp:293-300 or a groups forEach.
army row 6 (minor): HandStats checked only open<=quantity; low counter wraps uint16 at first decrement (unit_death.cpp:38, animal_steer.cpp:157, world.cpp:1895-1901, school.cpp:173). Fix: ar.check(self.handStatsHold()) after plansMatchWorld (world.cpp:2462).
army row 8 (minor): SteerAction::stuckFor never checked vs animal.stuckTicks; non-nature Steer accepted; a grouped soldier stuck hits vanish()'s group.empty() assert.
economy row 1 (UB): House x,y unchecked; housesMatchTerrain computes x + column - kHousePlanPositionColumn before containsTile (signed overflow).
economy row 2 (UB): HousePlan x,y; same overflow in forEachFootprintTile inside plansMatchWorld before its containsTile.
economy row 3: house partly or wholly off the map passes (forEachPlanTile skips off-map tiles); plansMatchWorld requires every footprint tile on the map.
economy row 4: HandStats vs records: only open<=quantity; later --wip (plan.cpp:281) or --training (school.cpp:173) wraps to 65535. No sim decision reads them.
economy row 7 (minor): only the FieldWork-task -> lock direction is checked; a RoadWork/FieldWork lock no task names loads and nothing clears it. Fix in plansMatchWorld.
economy row 8 (minor): non-arms Delivery to a barracks and non-arms barracks stock load (only accepts != None checked); on arrival the piece enters stock and logistics carries it away.
```

## lastEvents() comment: which public calls emit events

Current comment (`world.hpp:604-606`): "Events of the last tick() in the order they happened (ADR-0011 pkt 15), for
the presentation only; a reader takes them after every tick, catch-up ticks included. Not state: neither saved nor
hashed." The phrase "hit/kill between ticks are lost" is **not present** at a5deb90 (grep for `are lost`, `between
ticks`, `hit.*kill` in `src/` finds nothing relevant); the comment to be corrected is this one, which says "of the last
tick()" only.

Mechanism: `World::tick()` starts with `++m_tick; m_events.clear();` (`world.cpp:2136-2138`), and the only other
clear is none. So any event emitted by a public non-tick call is readable via `lastEvents()` from that call until the
next `tick()` begins, then discarded.

Public (non-tick) calls that emit (`world.hpp` declarations, emission sites):

```
placeHousePlan  world.hpp:258  PlanPlaced / PlanRejected   plan.cpp:192, 199
addFieldPlan    world.hpp:260  PlanPlaced / PlanRejected   plan.cpp:256, 261
removeHousePlan world.hpp:261  PlanRemoved                 plan.cpp:282
removeFieldPlan world.hpp:262  PlanRemoved                 plan.cpp:304
kill            world.hpp:557  UnitDied (+ GroupDied when the group empties)   unit_death.cpp:34, 156
hit             world.hpp:552  UnitDied through kill() when hit points reach 0 (no event for a plain hit)
damageHouse     world.hpp:562  HouseDamaged, then HouseDestroyed through destroyHouse   world.cpp:1789
destroyHouse    world.hpp:578  HouseDestroyed (+ UnitDied with killerHand kNoHand / UnitRemoved for units inside that find no room)   world.cpp:1765, 2005; unit_death.cpp:136
```

Not emitting from a public call (events only in `tick()` via commands/updates): market trades (`market.cpp:86`),
`UnitTrained` (`school.cpp:178`, `barracks.cpp:69` inside `apply`), `MeleeStrike`, `RangedAim`, `HouseStruck`,
`TreeFelled`, `RangedAttackNoRoute`. `insertBuiltHouse`, `insertUnit`, `insertGroup`, `spawnInHouse` emit nothing
(not seen in the grep of `m_events`). Commands (`enqueue` + `apply`) run inside `tick()`, so their events are in the
tick's batch.

Suggested true wording: "Events of the last tick(), and of the public calls (plan placing and removing, kill, hit,
damageHouse, destroyHouse) made after it; the next tick() clears them, so a caller that wants the between-tick events
reads before ticking. For the presentation only; not state."
