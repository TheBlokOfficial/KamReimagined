# Builder assignment

Part of the [economy architecture](../README.md). Spec: [economy-g2-construction.md](../../../design/economy-g2-construction.md),
[ADR-0018](../../../decisions/0018-economy-g2.md). Code: `build_assign.cpp`. Phase 14 of [sim.md](../../sim.md).

## State

No state of its own. It reads the plan pools ([plans.md](plans.md)), sites (houses with a `BuildState`), damaged finished
houses with repair on, and builder units. Its one write is `assignBuilder`, which calls `linkBuilder`: the `BuildTask` on
the unit and the plan's `builder` link are written together.

## Mechanisms

`updateBuilderAssignment` runs every tick per hand (#35), skipped with no plan, site or repair job or no idle builder. An
idle builder is free (`isFreeBuilder`: no task, not dying, not in a group) and standing still; a hungry one with a
reachable inn eats first. One inside a house counts as standing below it.
- *Tiers* (#34, each matched in full before the next, idle builders only): repairs, house plans, house sites, road plans,
  corn plans, wine plans. A running job is never left for a higher tier.
- *Cost*: `100*max(dx,dy) + 41*min(dx,dy)` (integer, no path) plus 500 per builder already hitting the site; reachability
  is equality of the `WalkConnect` area. Plan jobs target the entrance tile (house) or the tile (field); site and repair jobs
  are costed to the house position and reached through the tile below the entrance; an ownerless Fenced site at its first
  undug tile.
- *Matching*: more jobs than builders, builders in unit slot order take their cheapest job; otherwise jobs in pool slot order
  take the nearest builder; ties to the lower slot. No randomness.
- *Caps*: one builder per plan; a site or repair job exists once per free place up to `maxBuilders`; a Fenced site takes one
  digger.
- *Eligible*: an Open plan; a Wood or Stone site holding a ware of its phase or with a started 50-band (`progress % 50 != 0`);
  a damaged `Done` house with repair on; a Fenced site with no digger and an undug tile.

## Inputs and outputs

In: plans, sites, repair flags, builder positions, walk connectivity. Out: a `BuildTask` in `Walk` on the chosen builder
and the plan's `builder` link; the task is run by [site-build.md](site-build.md). No event.

## Invariants

`builderLinksHold` and `plansMatchWorld`: no two tasks share a plan or digging site; at most `maxBuilders` hitting tasks.
The pass is a pure function of state: no randomness, ties by lower slot.

## Deviations from Remake

#34 (job order), #35 (assignment every tick), [#74](../../../design/deviations.md#d74) (ties go to the lower pool slot; Remake scans
sites backwards).

## Gaps

- The assignment call is inline in `World::tick`.
- Weights (500 per hitting builder, the 100/41 distance) are code constants; `maxBuilders` is a Remake value unverified
  against the original (ADR-0018 Open).
- A dig that gives up leaves a Fenced site that assignment resumes at its first undug tile; the design note does not
  specify the resume.

## Tests

`site_supply_test`, `site_dig_test`, `plan_test`; scenarios `build_*`. `builder_delivery_test` covers the ware side.
