# Road, corn and wine work

Part of the [economy architecture](../README.md). Spec: [economy-g2-construction.md](../../../design/economy-g2-construction.md)
(ids F8, F9, P15), [ADR-0018](../../../decisions/0018-economy-g2.md). Code: `build_field.cpp`. The farmer's later work on
the registered field is in [fields.md](../production/fields.md).

## State

The `BuildTask` in phase `FieldWork` with a step index and ware flags ([site-build.md](site-build.md)); tile locks
`RoadWork` and `FieldWork`, which live only while a builder works the tile; the field registry `m_fields` (Production owns it;
this mechanism writes it on corn and wine completion and removes entries under a road).

## Mechanisms

The builder stands on the plan's tile; the plan closes at arrival (no `PlanRemoved`) and the kind's lock takes over. One task
phase, `FieldWork`, runs a per-kind step table (`fieldWorkSteps`); each step sets overlay, lock, object or registry entry at
its start, then stays for its ticks.
- *Road*: eight phases; one stone demanded from phase 1; the wait step repeats until it arrives. Completion sets the Road
  overlay, removes `killByRoad` objects on the sides and 2x2 corners, releases the lock. A road over corn removes the crop
  object and registry entry (P15).
- *Corn*: no ware, ten hits, registers a Corn field at age 0. *Wine*: seven phases, one wood from phase 1 with a wait step,
  registers a Wine field at age 1.
- *Hand-over* (F9): `handOverBuildWare` accepts the ware only at the kind's wait step, consumes it and cuts the stay so the
  next phase runs at once; earlier hand-overs are refused and the carrier retries. Remake's quirk, kept on purpose. The
  builder side is `builderDemandOpen`, `buildDemandWare`; the carrier side is in [delivery-task.md](../logistics/delivery-task.md).
- Each phase that changes lock, object or overlay calls `refreshFieldWork` (passability for the 3x3 and its object ring,
  logistics dirty), so no dirty rect is left for the next tick.
- A builder dying after arrival leaves the tile half-dug and plannable again (F8, as Remake); `dropBuild` releases the lock
  and ware deliveries.

## Inputs and outputs

In: a field plan ([plans.md](plans.md)), the stone or wood delivery. Out: Road overlay, a registry entry, objects changed,
logistics dirty through `refreshFieldWork`, `TerrainDirty`. No event.

## Invariants

Every `RoadWork` or `FieldWork` lock belongs to one field task before its last step (`plansMatchWorld`); `WorkTask::visit` and
`BuildTask` field-combination checks bound the step per phase; `fieldAllowed` per registry entry on load. Every terrain write
reports through `TerrainDirty` and none follows the passability update.

## Deviations from Remake

Kept on purpose, not in `deviations.md`: hand-over quirk F9, half-dug tile F8, road over corn P15.

## Gaps

- Road, corn and wine phase tables and their tick counts are code constants (Remake behaviour numbers).
- `planFieldWork`, `canWorkAt` and `fieldEffect` are per-kind switches; ADR-0019 section 6 wants per-kind data.
- Ripening of imported mission fields is untested.

## Tests

`field_task_test`, `road_task_test`, `site_supply_test`; scenarios `build_*`, `field_*_growth`.
