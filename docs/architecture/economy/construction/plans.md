# Plans and the placement query

Part of the [economy architecture](../README.md). Spec: [economy-g2-construction.md](../../../design/economy-g2-construction.md)
(ids P1..X7), [ADR-0018](../../../decisions/0018-economy-g2.md). Code: `build_query.hpp`, `build_query.cpp`, `plan.hpp`, the
plan parts of `world.cpp`. Cursor and Build tab are in `game` and `ui`.

## State

| State | Where | Notes |
|---|---|---|
| House plan, field plan | `Pool<HousePlan>`, `Pool<FieldPlan>` (`plan.hpp`) | hand, type or kind, anchor or tile, `builder` link; saved, hashed; no lock, cost or ware request |
| Plan tile index | `m_planKeys`, `m_planOnTile`, sorted by (tile, field, slot) | a house plan is listed under each footprint tile; rebuilt on load (`rebuildPlanIndex`), not saved; read via `plansAt` |
| Hand locks | `m_houseLocks`, `m_houseUnlocked` | read by the placement query; rules in [commands-and-unlocks.md](../houses/commands-and-unlocks.md) |
| Field registry | `m_fields` (owned by [fields.md](../production/fields.md)) | read by the query for existing fields |

## Mechanisms

One query serves the plan commands, the build cursor and the re-checks: `checkHousePlan` (a marker per tile of the 4x4 area
plus ring, and `valid`), `canPlanField`, `planAt`, `houseAt`. It reads `World` and a `BuildQueryInputs` (plans, fog, live or
believed ground) and changes nothing; there is no cached "buildable" bit (P11).
- *House tile*: inside the map inset, no crop field, no house lock on the tile or its 3x3, object absent or removable, slope
  under the limit, roadable ground; a mine type uses the ore bit and mine slope. A failing tile marks its house-locked
  neighbours Block (first non-outline mark wins), then the hand pass (explored tile, own or allied plan on the tile, own or
  allied house plan in the 3x3) overwrites marks. Valid when every footprint tile is Outline or Entrance and
  `houseUnlocked(hand, type)` holds (K2).
- *Field tile*: no lock, object not all-blocking, no Road overlay, slope under the limit; road needs roadable ground, corn
  and wine need soil, no existing field and no finished dig; no own or allied plan on the tile. Non-allies' plans and units
  do not block.
- *Fog*: the hand pass uses `fog().isExplored`, and the believed ground ([ADR-0029](../../../decisions/0029-fog-of-war.md))
  is read unless the caller asks for live ground, so cursor and commands leak nothing.
- `placeHousePlan` and `addFieldPlan` create and index the plan and emit `PlanPlaced` (house: `++wip`), or emit
  `PlanRejected` and create nothing. `removeHousePlan` (by any footprint tile) and `removeFieldPlan` touch only the issuing
  hand's plan, free its builder (`releasePlanBuilder`), emit `PlanRemoved`.
- `recheckPlans` (phase 10b, after `updateFog`) re-checks only plans whose area (house: plus ring) lies on a tile whose view
  changed for that hand this tick; an invalid one is removed with `PlanRemoved`. `openSite` re-checks on live ground at
  arrival; a field builder re-checks `fieldPlanHolds` every tick of its walk ([site-build.md](site-build.md)).

## Inputs and outputs

In: `PlaceHousePlan{type,x,y}`, `RemoveHousePlan{tile}`, `AddFieldPlan{kind,tile}`, `RemoveFieldPlan{tile}` (phase 11; the
owner is the issuing hand and foreign targets are dropped). Out: `PlanPlaced`, `PlanRejected`, `PlanRemoved`; an Open plan is
a job for [assignment.md](assignment.md).

## Invariants

`plansMatchWorld` (debug check and load): a plan's `builder` is empty or a living builder of the hand whose task names the
plan, and the reverse; no two tasks share a plan. The plan index is derived, never saved, so a loaded run continues as the
uninterrupted one. A `PlaceHousePlan` for a locked type is rejected on the command (K2).

## Deviations from Remake

[#73](../../../design/deviations.md#d73) (explicit add and remove commands instead of Remake's toggles);
[#75](../../../design/deviations.md#d75) (the unlock check on the place command (K2) where Remake only disables the
button). Non-allies do not block a plan.

## Gaps

- Slope limits are constants in `build_query.cpp`, not data; per-id `canBeRemoved` and `allBlocked` are Remake values
  unverified against the original (ADR-0018 Open).
- Construction state sits in `World` members and `build_*.cpp`, not a `Construction` struct; `recheckPlans` is inline in
  `World::tick`.
- `TileSurroundings::cropField` is not fed from the field registry (wolves cross fields); registry and crop objects stay a
  double source until the G3 unification (ADR-0018 point 10).
- `kMaxLockableHouseTypes` (a u32 mask per hand) caps types; a type past it is never buildable.
- Slope and `canBeRemoved` on real object ids are untested (needs the `mapelem.dat` dump).

## Tests

`build_query_test` (also unlock chain and rules), `plan_test`, `command_codec_test`; scenarios `build_*`,
`unlock_rule_*`, `fog_dynamic_plan_recheck` (for `recheckPlans`).
