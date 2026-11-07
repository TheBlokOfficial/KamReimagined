Pinned to `main` e0e6fc1.

# G2-7 code map: site digging (roadmap.md:37, sim, ~280 lines)

Spec: `docs/design/economy-g2-construction.md` §4 (lines 75-96), ADR-0018 points 4, 5, 8, 9 (`0018-economy-g2.md:36-59`). Research `H 1.x` rows not read; every digging row is closed in the spec, nothing open.

## 1. Spec rows (short)

| Id | Rule |
|---|---|
| S1 | `House` has `buildState {Fenced,Wood,Stone,Done}`, `progress`, `entranceHadRoad`; mission/loaded houses Done. Build wares live in `wareIn[0]` wood, `[1]` stone while not Done |
| S2 | Plan: no lock. Builder at the entrance: plan closes, House created Fenced, footprint `Fenced` (walkable). Each dug tile `Digged` (impassable except to the digging builder). Switch to `House` lock at first Stone hit (G2-9) |
| S3 | Load invariant already in code (`housesMatchTerrain`, world.cpp:58-126); `houseAt` linear scan (world.cpp:714) |
| S4 | Phase 0 walk to the entrance tile. On arrival, if P5 (`checkHousePlan`) still holds: plan closes, site appears, builder stays 2 ticks. Else plan removed (`PlanRemoved`). Builder cancelled before arrival: plan stays Open. Death while walking: plan reopens |
| S5 | Order: bottom-right first, top-left last. Cell `(X+K-3, Y+I-4)`, I = row, K = column in 1..4 of the 4x4 plan; only non-empty plan tiles |
| S6 | Per tile: walk to it (A* with predicate adding own site's Digged tiles to Walk; tile unreachable: task ends, site stays Fenced and unfinished), 11 ticks swing with no terrain change, then 3 x 11 ticks each with 1 flatten, the third with 2. 44 work ticks, 4 flattens |
| S7 | End of tile: lock `Digged`, all objects on the tile removed, entrance tile gets overlay Road (record `entranceHadRoad` first), next tile. Also removes a field-registry entry (F7, ADR pt 10) if the registry exists |
| S8 | Flatten(X,Y): avg of up to 12 vertices (4 corners always; 8 outer only where all 4 surrounding tiles are on the map and not iron/gold/lava/abyss/custom). `avg = round_half_even(sum/n)`. Each corner where elevation is allowed (no adjacent tile with `House` lock; Fenced, Digged do not block; right and bottom edge vertices always allowed): `h' = round_half_even((avg+h)/2)`. Then 3x3 tiles around: a tile that was walkable but now fails the walking slope test (limit 25) is flattened recursively, depth 32, from depth 16 ignoring the elevate rule. Passability, walk-connect, light updated via the dirty rect |
| S9 | Walk-out after the last tile: free 8-neighbour of the builder's tile; candidates walkable, diagonal-legal, lock None or Fenced; one stream (salt = its tile), one draw per candidate in neighbour order; `score = 4000*free + 100*pushable + below(200)`, highest wins, fallback tile below the entrance. Site becomes `Wood` and both demands open (wood `woodCost`, stone `stoneCost`) when the walk-out ends (task end) |
| S10 | Death or cancel during the walk-out: site goes live (`Wood`) at once |
| S11 | Cancel/death while digging: Fenced site demolished, no rubble, tiles unlocked, entrance road removed unless `entranceHadRoad`, overlay Dig3 left on all footprint tiles. `DemolishHouse` on Fenced does the same |
| S21 | Fenced destroyed: as S11. (Wood/Stone/Done rubble is G2-9) |
| S22 | Dig never waits for bystanders. A non-builder on a freshly Digged tile steps off by the S9 filter and score (salt "push"), stays if no candidate; its walk planning treats its start tile as passable. Unit on the footprint at the House switch: G2-9 |
| S16 | Fenced site: any damage destroys it (MaxHealth 0). |
| A9 | `RngKey` domain Work, subject unit, nonce tick, salt purpose |
| Events | Spec names none for site creation: X2 (spec:152) lists only `PlanPlaced/Rejected/Removed`; S20 puts `HouseBuilt`/fog later; construction events (S20) set the logistics change flag. Not specified: a `WorldEvent` on site creation |

## 2. Code today (`main` e0e6fc1)

| Item | Place |
|---|---|
| `BuildPhase {Walk}`, `BuildTask {kind, housePlan, fieldPlan, phase, walking}` + `visit` | `src/sim/include/kr/sim/unit.hpp:531-557`; `UnitTask` variant :558 (append only, saved index) |
| `updateBuild` (walk to entrance tile `data::entranceTile`; "Arrived: work comes with G2-7" at the `unit.tile == *target` branch) | `src/sim/src/build_task.cpp:20-55`; hook `unit_walk.cpp:326`; local `isIdle` copy :13 |
| `dropBuild`, `releasePlanBuilder` (clears `plan.builder`, `unit->task = NoTask`) | `build_task.cpp:57-83`; called from `kill` `unit_death.cpp:44` (death, S4) and `removeUnit` :125; decl `world.hpp:544-552` |
| Assignment (link written together with the task) | `world.cpp:660-700` (`assignBuilder`), `build_assign.cpp:96`; tick call `world.cpp:1149` |
| Plan pools, keys, remove | `HousePlan` `plan.hpp:16` (hand, type, x, y, builder); `removeHousePlan` `plan.cpp:187-208` (release, `forEachHousePlanKey`/`unindexPlan`, `m_housePlans.kill`, `PlanRemoved`); `builderLinksHold` `plan.cpp:107-146` (every task's plan must live and name the builder, so closing a plan while the task survives needs a new target kind) |
| `House` fields already present, in `visit` | `house.hpp:70-74, 105-109` (`buildState`, `progress`, `entranceHadRoad`) |
| `insertBuiltHouse` (Done only; sets House lock, `m_passability.update(planRect)`, `updateInputDemand`, unlock, `m_logisticsDirty`) | `world.cpp:480-499`. No site creation function yet |
| Lock sets per state, `kFootprintLocks`, `housesMatchTerrain`, `houseAt` | `world.cpp:58-126`, `:714-731` |
| `TileLock {None,House,Fenced,Digged,RoadWork,FieldWork}`; Digged and House give mask 0, Fenced passes | `terrain.hpp:35-42`; `passability.cpp:53-65` |
| `destroyHouse` (clears every footprint lock to None, `passability.update(planRect)`, evicts units) | `world.cpp:953-1000`; no site branch yet |
| Overlay API `TileOverlay {None,Dig1..Dig4,Road}`, `setTileOverlay`, `setTileObject`, `objectAt`, `kNoObject=255` | `terrain.hpp:19-26, 150-176`. Road overlay gives WalkRoad (`passability.cpp:144`) |
| Passability update | direct `m_passability.update(m_terrain, rules, TileRect)` (`world.cpp:494, 999`, ctor `rebuild` :275); or via `TerrainDirty` (`terrain_dirty.hpp:8-60`: masks Height, Kind, Object; vertex rect) consumed `world.cpp:1139-1146` with a 1-tile grow, which also sets `m_logisticsDirty`. A lock/overlay change has no dirty mask: call `update(rect)` directly as `insertBuiltHouse` does |
| Height API | `Terrain::heightAt/setVertexHeight` (`terrain.hpp:144, 167`); command path `writeHeight` (`world.cpp:1209`, includes dirty). Heights are Terrain units 0..255 = round(h_R*17/10); `remakeHeightOf(h) = (h*10+8)/17` (`passability.hpp:46`); `scaleMapHeight` (round(h*17/10), cap 255) is in the game module `original_map.cpp:116`, not in sim |
| Slope test | `slopeBelow(corners, scale, limit)` and `heightAllowsWalking` (limit 25) `passability.hpp:131-138`, `passability.cpp:114-129` |
| Existing flatten | Only `game/src/mission_terrain.cpp:760-794` (`flatten`, `computeCanElevate` :733, `refreshCanElevate` :750) in Remake units, depth 1, no `EnsureWalkable` (:766), game-side with its own `m_houseTiles`/`m_canElevate`; `roundHalfEven(sum,n)` is a local helper there. Sim cannot call it (game depends on sim). Not reusable; G2-7 writes a sim-side `flattenTile` and G2-13 may later share it |
| Routes | `RouteQuery` `pathfinder.hpp:106-123`; `Pathfinder::findRoute` fails at once if `walkConnectAt` shows no route (`pathfinder.cpp:162-183`), and uses `map.passable(next, ...)` (:217). `walkUnitTo(id, RouteGoal)` `world.hpp:299`, `abandonWalk` :317. The step-level check also reads `passable` (`unit_interaction.cpp:519, 632, 665`). No predicate for extra walkable tiles exists |
| RNG | `RngDomain::Work=7`, `WorkSalt {SaplingSpecies 0, ChopOrPlant 1, PlanTarget 2, Replan 3, DoorSide 4}` `rng_domain.hpp:10-31` (append `ExitTile`, `Push`); stream pattern `house_work.cpp:218-224` (`.subject = id.slot, .nonce = m_tick`) |
| Timed work precedent | `WorkTask.ticksLeft` counted down in `updateWork` (`house_work.cpp:277`); builder uses the same on `BuildTask` (`ticksLeft` field to add), unit stays idle (Stay), animation is G4 |
| Save | `kWorldSaveVersion = 37` (`world_save.hpp:20`); fingerprint table `tests/sim/world_save_test.cpp:273-276`, last row `{37, 0xC615233E2B2A4F25}` (append `{38, ...}` from the printed value, never edit) |
| Events | `world_event.hpp:124-154`: `PlanPlaced/Rejected/Removed`, `HouseDestroyed` (for a Fenced site demolish, `tiles` rect) |

## 3. Checklist for G2-7

1. Site creation `World::openSite(plan, builder)`: re-run `checkHousePlan` (P5) with the plan's own tiles allowed; fail: `removeHousePlan` path (`PlanRemoved`). Else create `House{buildState=Fenced}`, set `Fenced` on footprint, unindex and kill the plan, `m_passability.update`, `m_logisticsDirty`; keep builder link on the site (new `BuildTask` kind/target `EntityId<House>`, append only).
2. `BuildPhase` appended: `Dig` (swing/flatten tick counter), `WalkOut`; `BuildTask` gains `site`, `tileIndex`, `ticksLeft`.
3. S5 order and S6 timing (11 + 3x11, flatten calls 1/1/2... per spec: one each in the 2nd and 3rd... third with two = 4 total).
4. S7: lock Digged, `setTileObject(kNoObject)`, entrance Road overlay, `entranceHadRoad` recorded once before the first tile.
5. S8 `flattenTile` in sim (integer, Remake units via `remakeHeightOf` and rescale), recursion, dirty rect.
6. S9/S10 walk-out with RNG; Wood switch (demand opening is G2-8).
7. S11/S21 Fenced demolish on cancel/death/`destroyHouse`; entrance road removal; Dig3 overlay.
8. S22 push-off of non-builders.
9. Save v38, `builderLinksHold` extended for site targets, `housesMatchTerrain` unchanged; fingerprint row.

## 4. Proposed split

| Sub-slice | Content | Files | Lines |
|---|---|---|---|
| G2-7a | Site creation, Dig phase machine without flatten (timers, tile order, Digged lock, object removal, entrance road, S10 stub), save v38, link checks, RNG salts | `unit.hpp` (BuildTask), `build_task.cpp`, new `build_dig.cpp`, `world.hpp/.cpp`, `plan.cpp`, `rng_domain.hpp`, `world_save.hpp` | ~150 |
| G2-7b | `flattenTile` + 3x3 recursion, walk-out with score and push-off, Fenced demolish (S11/S21), death/cancel cases, dig-walk predicate | new `terrain_flatten.cpp`, `build_dig.cpp`, `unit_walk.cpp`/`pathfinder.*`/`passability` (predicate), `world.cpp` (`destroyHouse`) | ~130 |

## 5. Tests

`tests/sim/plan_test.cpp:39-105` style (anonymous `makeWorld`, `issue(world, hand, command)`, `hashOfState`). Scenario vocabulary has no plan or builder commands until G2-14 (roadmap.md:44), so C++ tests; no change to this. Critical only: save/load round trip mid-dig, hash determinism, `flattenTile` numbers (round half even, 12 vs 4 vertices), death while digging leaves tiles unlocked with Dig3, tick count per tile 44.

## 6. Gaps

| Gap | Recommendation |
|---|---|
| S8 flatten in Terrain units (x1.7) vs Remake units (spec numbers: limit 25) | Convert with `remakeHeightOf`, flatten in Remake units, write back `round(h*17/10)`; move `scaleMapHeight` into sim (one helper) |
| No A* predicate for own Digged tiles; `findRoute` bails on `walkConnectAt` and the step checks read `passable` | Add `RouteQuery::extraWalk` (`TileMask*`), skip the WalkConnect shortcut when set; or avoid path search: dig tiles are in a 4x4 area, take single 8-neighbour steps with a local legality test. Decide in G2-7b |
| `BuildTask` ties to plans only; after the plan closes the link must move to the site (`builderLinksHold`, `dropBuild`) | Append `PlanKind`-independent target `EntityId<House> site`; `dropBuild` handles site (S11/S10 by phase) |
| `PlanClosed`/site event unspecified | Add no event (spec lists none); `PlanRemoved` only on P5 failure. If UI needs it, add later with G2-14 |
| `destroyHouse` has no build-state branch | Add a Fenced branch inside (no rubble) |
| `housesMatchTerrain`/sweep with a Fenced site + terrain `Digged` check ok already | No change |
| Field-registry entry removal (S7/F7) | Check whether `m_fields` exists (world.hpp:167 suggests yes); remove the entry on dig |
| Research `H 1.x` rows (ticks/anim) not opened | Spec numbers used as given |

## 7. Orchestrator decisions (session 68)

**Gaps.** Routes over the own site's Digged tiles use a `RouteQuery` predicate (that site's Digged tiles count as walkable, the WalkConnect shortcut is skipped when it is set), not local single steps. Flattening runs in Remake units via `remakeHeightOf` and writes changed corners back with `scaleMapHeight`, which moves from game into sim. Site creation emits no event; `PlanRemoved` only when P5 fails on arrival. `m_fields` exists (G2-4 map): S7 erases the tile's entry.

**Split replaces §4** (three sub-slices, in order):

| Sub-slice | Content |
|---|---|
| G2-7a | Site creation on arrival (P5 recheck, Fenced House, plan closed, `BuildTask` target appended as `EntityId<House>`, `builderLinksHold` extended), Dig phases with S5 order and S6 timing (flatten points as an empty hook), S7 effects, the route predicate, last tile → `Wood` and the task ends (walk-out stub), save v38. Death or cancel while digging leaves a consistent Fenced site until G2-7c |
| G2-7b | `flattenTile` (S8) in sim with recursion, `scaleMapHeight` moved, called at the hook points; tests on the S8 numbers |
| G2-7c | Walk-out S9/S10 with RNG salts, push-off S22, Fenced demolish S11/S21 (`destroyHouse` branch, Dig3, entrance road), death and cancel cases |
