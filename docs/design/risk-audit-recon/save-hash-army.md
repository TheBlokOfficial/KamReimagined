Pinned to commit 93e2124

# Risk audit: save and hash coverage, part 1 (units, groups, army)

**Scope.** `sim` state of units, unit actions and tasks, groups, projectiles, animals and hand controllers, current
state at `main` (diff `c45fb84..main -- src/sim`: 85 files, +12955/-2111). Houses, economy, terrain, logistics, market
and people are part 2.

**How save and hash work.** `saveWorld`, `loadWorld` and `World::hashState` all run the one `World::visitFields`
(`src/sim/src/world.cpp:2251`), so (a) and (b) collapse into "the field is in a `visit`". The load builds a fresh
`World`, checks invariants, then `rebuildCaches()` and `rebuildPlanIndex()` (`world.cpp:2504-2521`).

**Verified clean.** Every `Unit` field (`unit.hpp:823-935`) and every field of all six action and ten task
alternatives is visited; every `Group` field (`group.hpp:96-171`) and every `Projectile` field (`projectile.hpp:37-52`)
too. Hand controllers are saved and range-checked (`world.cpp:2255-2258`). There is no function-local or global
mutable state in `src/sim`, and the RNG is keyed by (seed, domain, subject, tick), so it keeps no state between ticks.
The derived caches are rebuilt on load: passability, whose incremental relabel equals a rebuild by contract
(`walk_connect.hpp:63-68`), unit and vertex occupancy, snapshots, and the growth wheels. `m_laneCache` is keyed on
every input it reads (`group_lanes.cpp:117-120`), so a cold cache after a load builds the same masks. Stale or
out-of-range entity ids are safe, because `Pool::get` and `isAlive` go through `findSlot`. The army code dereferences
`get()` without a null check only after pruning (`group_combat.cpp:68-72` before `153`, `177`) or after
`memberInFight` checked the opponent (`group_combat.cpp:63`, `99-101`). The fight vertices are bounds-checked on
rebuild (`occupancy.cpp:43-53`). `hpRegenFrom` is guarded by `m_tick <= hpRegenFrom` (`unit_death.cpp:69`). Projectile
landing is overflow-safe, since `distanceSquared` works in int64 and `Fixed` arithmetic narrows.

## Findings

| # | Severity | Where | Field | What goes wrong | Fix |
|---|----------|-------|-------|-----------------|-----|
| 1 | medium (risks a rejected or misread valid save) | `src/sim/src/world_save.cpp:64-80`, `tests/sim/world_save_test.cpp:142-172` | `Projectile` layout | `schemaWorld()` fires no shot, so `Pool<Projectile>` is empty, and `Pool::visitFields` visits values only for non-Free slots (`pool.hpp:200`). `Projectile::visit` therefore never runs in the SchemaArchive. A change of a projectile field (added, reordered or retyped) leaves the fingerprint the same, so the version test stays green and `kWorldSaveVersion` is not bumped. A save made before the change with an arrow in flight is then misparsed: it is rejected as InvalidValue, or it loads shifted bytes if the record size stays the same. | In `worldSchemaFingerprint`, after the `Pool<Unit>` block, visit a `Pool<Projectile>` holding one `Projectile{}`, the same way as the units (or fire one shot in `schemaWorld()`). The fix changes the fingerprint, so bump to 71 and append a row to `kSaveVersions`. |
| 2 | minor (missing validation, no UB) | `src/sim/src/world.cpp:2425-2428`, used at `src/sim/src/unit_death.cpp:115` | `DieTask::startTick` | It is not checked against `m_tick`. A crafted save with `startTick > m_tick` makes `m_tick - die.startTick` wrap to a huge value, so the corpse is removed in the next tick instead of after its Die animation. It is deterministic, but it is the same class as the `lastShotTick` and `houseAttackTick` checks that already exist. A `PendingExchange` with a nonzero `startTick` is accepted too. | In the units `forEach` at `world.cpp:2379-2429`, add `const auto* die = std::get_if<DieTask>(&unit.task); ar.check(die == nullptr \|\| die->startTick <= self.m_tick);`. |
| 3 | minor (missing validation, no UB) | `src/sim/include/kr/sim/group.hpp:102`, used at `src/sim/src/group_order.cpp:731` and `group.hpp:92` | `Group::bornTick` | It is not checked against `m_tick`. With `bornTick > m_tick` the unsigned `age` wraps, which shifts the phase of `fightCheckEvery` and `orderDoneEvery` for that group (every check is still deterministic) and makes `flagFrame` huge for the renderer. | In `unitsMatchGroups` (`world.cpp:293-300`), or in a groups `forEach` next to the units checks, add `group.bornTick <= tick`. |
| 4 | minor, uncertain | `src/sim/src/occupancy.cpp:39`, `src/sim/src/world.cpp:2388` | `FightAction::vertex` and `vertexKind` on an inside unit | The load accepts a unit with `insideHouse` and a `FightAction` whose `vertexKind != 0`. `VertexOccupancy::rebuild` skips inside units, so the vertex is not held. A later `releaseFightVertex` (not verified whether an inside unit reaches it) would decrement a counter that was never incremented, which wraps it and blocks that diagonal for good. | Reject it on load: in `world.cpp:2388`, also require `!unit.insideHouse \|\| !std::holds_alternative<FightAction>(unit.action)`. |

## Not audited (budget)

Not audited: the exchange-pair invariant (`exchanging` set on one unit with no partner), `StormAction::tilesRun <=
stamina`, whether each member's `laneOffsets` keeps the lane near the map, the internals of `HandStats` and `JamMeter`
`visit`, how `SchemaArchive` treats empty vectors (offenders, lane vectors, `m_foodDemands`), and the update paths of
`animal_steer.cpp`.

## Continuation

**How SchemaArchive sees containers.** It fingerprints only what `visit()` reaches with the given state. An empty
vector adds one Count tag and nothing of its element (`archive.hpp:237`), a pool adds the record of live slots only
(`pool.hpp:200`), a variant adds its index as a width-only Unsigned tag plus the current alternative
(`unit.hpp:796-797`), and a byte array is one Bytes tag (`archive.hpp:233-235`). The one saved optional,
`House::rallyPoint`, is always written as flag and value (`house.hpp:261-269`), so it is covered. `worldSchemaFingerprint`
adds every `UnitAction` and `UnitTask` alternative and a freed pool slot (`world_save.cpp:70-78`); the free-list code is
the one `Pool` template, so the other pools' free slots are covered by it.

**Covered by `schemaWorld()`** (`tests/sim/world_save_test.cpp:142-172`): the world header, `HandStats` (two house and
two unit types), `Terrain`, `JamMeter`, a tree, a falling tree, a field, `House` (eaters array, rally point), `Unit` with
all six action and ten task alternatives (`WalkAction::route` is a byte array), `Group` with members and lane route,
`HousePlan`, `FieldPlan` and `Delivery`. Saved types and element layouts checked: 30; uncovered: 5.

**Uncovered (a layout change leaves the fingerprint unchanged):**

- `Projectile`, pool element: finding 1 above.
- `House::recruits` element, `house.hpp:253-260`: no barracks in the schema world, so the vector is empty.
- `Group::offenders` element, `group.hpp:141-149`: the group never fought, so the vector is empty.
- `World::m_foodDemands` element, `world.cpp:2469-2476`: no hungry warrior, so the vector is empty.
- The order of `NoTask` and `VanishTask` in `UnitTask` (`unit.hpp:293-303`, `743`): both have an empty `visit`, so
  swapping them yields the same tag sequence. An old save then reads index 0 as `VanishTask`: an idle unit vanishes.
  (`AbandonWalkAction` is the only empty action, so the action order is covered.)

**Fix shape.** (a) In `worldSchemaFingerprint`, visit a `Pool<Projectile>` holding one `Projectile{}`, as the units are
visited. (b) Move the per-element visit of the three id lists into one helper, for example `visitIds(ar, ids, max)`
next to `EntityId` in `entity_id.hpp`, and use it for `Group::members` too. The always non-empty member list then
fingerprints the shared layout, and the per-element checks run after the call. (c) In `visitAlternative`
(`world_save.cpp:49-54`), call `archive.marker(Alternative::kSchemaName)` before the visit, with a
`static constexpr std::string_view kSchemaName` in each of the 16 alternatives. All three change the fingerprint, so
they go together with finding 1 in one bump to 71 and one new `kSaveVersions` row.

| # | Severity | Where | Field | What goes wrong | Fix |
|---|----------|-------|-------|-----------------|-----|
| 5 | medium (same class as 1) | `src/sim/src/world_save.cpp:64-80`, `house.hpp:253-260`, `group.hpp:141-149`, `world.cpp:2469-2476`, `unit.hpp:293-303` | the four layouts listed above | A change to these layouts keeps the version test green. A save written before the change and holding a recruit, an offender, a food demand or one of the two swapped tasks is then rejected or misread. | Fix shape (a) to (c) above, with one version bump shared with finding 1. |
| 6 | minor (missing validation, no UB) | `src/sim/include/kr/sim/hand_stats.hpp:34-45`, `world.cpp:2300-2302` | `HandStats` counters | `visit` is complete (all five fields). On load it checks only `open <= quantity`, never against the world. Nothing in `sim` reads the counters (only `World::handStats()` for the UI), so there is no desync. A save whose counter is lower than the world, for example `units[soldier].quantity == 0` with three living soldiers, wraps the uint16 at the first decrement (`unit_death.cpp:38`, `animal_steer.cpp:157`, `world.cpp:1895-1901`, `school.cpp:173`), and the statistics panel shows 65535 from then on. | After `plansMatchWorld` (`world.cpp:2462`), add `ar.check(self.handStatsHold())`. It recounts per hand: done houses into `quantity`, done houses not `closedForWorker` into `open`, plans and sites into `wip`, living units that are not dying into `quantity`, and school queues into `training`, then compares with `m_handStats`. |
| 7 | none | `src/sim/src/jam_meter.cpp:51-56` | `JamMeter` | No defect. `visit` covers both members (values and marks), checks their sizes against each other, and `world.cpp:2308` checks them against the terrain. Marks wrap by design. Uncertain nit: a value above `JamRules::max` is not rejected, but the next `add` clamps it. | none |
| 8 | minor (missing validation, no UB) | `src/sim/include/kr/sim/unit.hpp:222-231`, used at `src/sim/src/animal_steer.cpp:86`, `125`, `148` | `SteerAction::stuckFor`, Steer on a non-animal | Both steering fields (`desire`, `stuckFor`) are visited. `desire` wraps by design. `stuckFor` is never checked against `animal.stuckTicks`: with `stuckFor > stuckTicks` the animal vanishes at its first blocked tick instead of after `stuckTicks`. A `SteerAction` on a unit whose owner is not `kNatureOwner` is also accepted. `updateSteer` checks only `canSteer(type)`, so a soldier wanders, and if it is a group member and gets stuck, `vanish` fires its `group.empty()` assert. All update paths write in the tick: `updateSteer` and `onAnimalActionDone` run only from `updateUnit` (`unit_walk.cpp:312`, `321`), `canSteer`, `canStepTo` and `isStuck` are const, and the RNG is keyed by tick. | In the units `forEach` (`world.cpp:2379-2429`), add `const auto* steer = std::get_if<SteerAction>(&unit.action); ar.check(steer == nullptr \|\| (unit.owner == kNatureOwner && steer->stuckFor <= self.m_unitDefinitions.animal.stuckTicks));`. |

Not audited here (out of scope by the brief): the exchange-pair invariant, `StormAction` and `laneOffsets`, which
are being reverted or removed. `Group::laneOffsets` may be a sixth uncovered element if it stays: the schema group's order past the map edge probably plans no lanes (`group_lanes.cpp:76-77`), which is not verified.
