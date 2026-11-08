# 2026-11-08: session 72, G2 implementation 7 (G2-10, G2-11a, G2-11b-1)

## Scope

- In scope: G2-10 (repair), G2-11 (road building with stone delivery to the builder), split into G2-11a, G2-11b-1 and
  G2-11b-2.
- Out of scope: G2-11b-2 onwards; the session stopped at the main-context notice point after G2-11b-1.

## Done

- **G2-10** (`6f5234d`): `House::repair` (saved), command `SetRepair {house, on}` appended to `Command` (another hand's
  or a dead house is dropped; the flag may be set on a site, only a Done house is a job). Repair tier first in
  `build_assign.cpp`, costed and capped like a site. `BuildTask::repair`; `updateHit` ends a repair at every entry
  when the house is not Done, undamaged or the flag is off; stage 1 lowers damage by 5, floored at 0, no wares, no
  completion. `builderLinksHold` accepts a repair task on a Done house. Save v40.
- **Research** (`b78e524`): section 5 of `economy-construction-road-field.md`. The road removes at phase 7 only
  `WineOrCorn` objects (rubble and others stay under the road), at phase 8 kill-by-road objects (West and NwCorner
  rules, exact candidate tiles). Corn removes `WineOrCorn` at hit 6; wine removes nothing, its final field writes
  object 54.
- **G2-11a** (`e8c4c66`): `BuildPhase::FieldWork` with `step` (next phase to run), `tile`, `wareDemand` in
  `src/sim/src/build_field.cpp`. Phase effects at phase start, then a locked stay (Work1 for 1-4, Work2 for 5-7). The
  plan is removed at arrival without a `PlanRemoved` event; during the walk a tile that fails the road plan rule ends
  the task and removes the plan (checked through a `WorldBuildInputs` wrapper that hides the own plan). Death or drop
  after arrival releases the lock and keeps the dig overlay. Public `World::handOverBuildWare(builder, ware)` accepts
  the stone iff the demand is open and `step == 4` (F9 quirk), cuts the stay and jumps to step 5. `TreeRules` now
  carries the map-object rules (`isWineOrCorn`, `killByRoad`); the mission import keeps its own copy of the rule.
  Measured: Dig1 11 and Dig2 22 ticks after arrival, Road 34 ticks after a between-ticks hand-over, end 5 later.
  Save v41.
- **G2-11b-1** (`7e845be`, branch `feat/sim-g2-builder-delivery`, pushed, NOT merged): `Delivery::targetUnit`,
  `BuildTask::wareInTransit`; logistics pairs open builder demands (High4) after the house loop, pair valid when the
  offer's door is on road and a walkable neighbour of the builder shares the door's Walk area, own noise salt
  `LogisticsSalt::PassBuilder`; `closeDelivery`/`retargetDelivery` clear the booking; builder drop or death closes an
  uncarried delivery and retargets a carried piece (G1 abandon path); `deliveriesMatchHouses` checks the unit side.
  The carrier walks (`RouteMode::Free`) to within 1.42 of the builder and then holds at `TODO(G2-11b-2)` in
  `deliver.cpp`. Save v42. Tests in `tests/sim/builder_delivery_test.cpp` (`BuilderRun` helper).
- Quick suite: 945/945 on `main`, 947/947 on the branch.

## Decisions

- A repair task is a `BuildTask` with a `repair` flag, not a new `PlanKind`; no event for a repair hit.
- Road phases are a generic `FieldWork` phase for corn and wine to reuse.
- The plan closes by removal at arrival; the `RoadWork` lock keeps the tile unplannable.
- Design F1 corrected: 82 ticks of work, but a serf already waiting cuts phase 3 short, about 61 to 66 ticks in all.
- The road's passability refresh uses `{x-1, y-1, x+3, y+3}` to cover kill-by-road removals up to R+(1,1).
- `takeOrderFrom` and `findBetterTarget` skip deliveries to builders for now.

## Open

- Whether Remake's carrier walk to a unit is road-bound or free (G2-11b-1 chose free, because the RoadWork tile is
  off the road network).
- `SET_HOUSE_REPAIR_MODE` is not parsed by the mission import (added to G2-13).
- Erasing a field entry at road phase 7 does not notify a farmer targeting that field (G3).
- Corn and wine plans still use the old arrival stub (G2-12).
- Session 71's open items still stand (rubble's diagonal blocking untested, `completeSite` matching by address,
  `pushOffDugTile`, `digWalkable` mask, the `World` ctor's empty ware table, `house_panel.cpp` slot display).

## Next sessions

1. **G2-11b-2** on branch `feat/sim-g2-builder-delivery`: at the builder, re-walk if it moved more than 1.5, a
   5-tick hand-over calling `handOverBuildWare` then `closeDelivery`, refused → wait 5 ticks and retry (L6, F9);
   replace the `TODO(G2-11b-2)` hold in `deliver.cpp`; test end to end (stone from a store to a built road, and a
   serf arriving during dig2 skips phase 4) in `builder_delivery_test.cpp`; then merge the branch. Mapping slice
   first, with verbatim excerpts of `deliver.cpp` ToTarget/InTarget.
2. G2-12 (corn and wine) on the FieldWork machine.
3. Owner check of G1 in game and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main` pushed at the session-end docs commit; `feat/sim-g2-builder-delivery` pushed at `7e845be`.
- Not reviewed: `c45fb84..main`, grown by this session's ~355 added lines in `src` on `main` (~200 more on the branch).
- Process note: three of five implementation slices hit the 100k budget before building; slices that touch logistics
  or several subsystems need a finishing slice planned from the start or a smaller cut.
