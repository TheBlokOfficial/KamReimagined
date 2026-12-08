# The builder's task, the site and demolition

Part of the [economy architecture](../README.md). Spec: [economy-g2-construction.md](../../../design/economy-g2-construction.md),
[ADR-0018](../../../decisions/0018-economy-g2.md). Code: `build_task.cpp`, `build_dig.cpp`, `build_hit.cpp`,
`build_progress.hpp`, `terrain_flatten.cpp`. Road, corn and wine work: [roads-and-fields.md](roads-and-fields.md).

## State

| State | Where | Notes |
|---|---|---|
| Site | a `House` with `BuildState`, `progress`, `entranceHadRoad` | targets, damage, `destroyHouse` and the save work on it unchanged |
| Site wares | `wareIn[0]` wood, `wareIn[1]` stone and demand counters | all six counters are zero at Done (asserted in `completeSite`) |
| Builder job | `BuildTask` in `Unit::task`: kind, phase `BuildPhase {Walk, Dig, WalkOut, Approach, Hit, FieldWork}`, dig tile and ticks, hit spot mask and counters, field step, ware demand flags | saved; `visit` checks field combinations per phase |
| Tile locks | `Fenced`, `Digged`, `House`, `RoadWork`, `FieldWork` | a site's lock follows its state; field locks live only while a builder works the tile |

## Mechanisms

**Plan phase.** `Walk` goes to the entrance tile (house) or the tile (field); no route, or a walk that ends away from the
target, gives the job up and the plan stays Open. On arrival a house plan becomes a site (`openSite`), a field plan its work
(`startFieldWork`). `dropBuild` is the one exit of every phase and decides what a lost builder leaves: a field builder
releases its tile lock and ware deliveries (the half-dug tile stays); a digging builder's Fenced site is demolished (Dig3
left, a placed-over road kept); a builder leaving the walk-out puts the site live (Wood, or Stone for a type with no wood
cost, or Done for a type with no cost) with its whole cost as open demand in slots 0 and 1, uncapped, marking logistics
dirty; a builder on a plan clears its `builder`. Unit death calls `dropBuild`.

**Dig.** `openSite` kills the plan, creates the Fenced `House` (`wip` unchanged: the site replaces the plan), sets `Fenced`
on the footprint and updates passability. The builder digs footprint tiles bottom-right first, top-left last, `kDigTicks`
each with four flattens (`flattenTile`: average of the tile's corners and factorable outer vertices, rounded half-even as
Remake, corners beside a `House` lock fixed, steep neighbours flattened in turn). A finished tile gets `Digged`, loses its
object and field entry, and the entrance tile a Road overlay (`entranceHadRoad` recorded first); passability is updated,
logistics marked dirty, bystanders pushed off (`pushOffDugTile`). While digging or walking out the builder may walk `Digged`
tiles (`digWalkMask`); a hitting builder may not. After the last tile it walks to a free neighbour chosen by a score with a
draw (`WorkSalt::ExitTile`; fallback below the entrance); the site turns live when that walk ends. A dig that cannot reach its
next tile ends the task and leaves the site Fenced; assignment resumes it ([assignment.md](assignment.md)).

**Hits, progress, completion.** Phases `Approach`, `Hit`. A hit spot is one of the four cells outside each footprint tile
(`hitSpotsOf` masks the walkable ones); every fifth hit a random spot (`WorkSalt::HitSpot`) is picked and walked to. A hit is
a wind-up stay and a swing stay; the effect lands at the swing's start: progress up one step; at the first hit of each
50-band one ware leaves `wareIn` of the phase's slot (wood first, then stone); the first stone hit locks the footprint
`House`; Wood turns Stone when the wood cost is built in; the total calls `completeSite`. A builder whose site has no ware of
its phase and no started band ends its task (dry); the site is a job again when a delivery arrives. Builders share the
progress. A repair hit lowers damage, takes no ware, and ends when the house is undamaged, repair is off or the house is
gone. Costs come from `HouseEconomy::cost` (from `houses.dat` by the asset import; [data-files.md](../data-files.md)).

**Demolishing** (`DemolishHouse` then `destroyHouse`). A Fenced site: Dig3 on its tiles, no rubble. A Wood site: only the
entrance road turned to dug earth when the dig laid it. A Stone site or Done house: Dig3 on every tile and rubble where a
2x2 block of the footprint ends (variant from `WorkSalt::Rubble`). Delivered wares are lost, open deliveries to the site
close; a site leaves `wip`, a Done house leaves `quantity`.

## Inputs and outputs

In: `DemolishHouse{house}`, `SetRepair{house,on}` (phase 11, foreign targets dropped); builder deliveries
([delivery-task.md](../logistics/delivery-task.md)). Out: a finished house ([lifecycle.md](../houses/lifecycle.md)), terrain and lock
changes through `TerrainDirty`, logistics dirty on every lock, passability, object or demand change, `HouseDestroyed`.
Hit spot, walk-out tile, push-off and rubble draw from stateless `RngKey`s (domain `Work`, subject the unit or house slot,
nonce the tick, salt the purpose).

## Invariants

`housesMatchTerrain` (`Fenced`, `Digged`, `House` locks lie exactly on footprints whose state allows them; a Fenced or Done
house holds no wares in slots 0 and 1, a Wood or Stone one only those two); `plansMatchWorld` (digging site Fenced, hitting
site Wood or Stone, Done for a repair; at most `maxBuilders` hitting tasks); `builderLinksHold`.

## Deviations from Remake

#38 (next step in the same tick). [#74](../../../design/deviations.md#d74) (assignment ties to the lower pool slot). Not in `deviations.md`: the flatten is seeded by
this project's keys.

## Gaps

- Dig ticks and flatten schedule, hit stays, per-hit progress and repair amounts, band size, rubble ids are code
  constants, mostly Remake behaviour numbers.
- Design note S13 says about 12 ticks per hit; the code uses 11 (wind-up 5, swing 6).
- Mission import flattens finished houses (`mission_terrain.cpp`) without the recursive "too steep" flatten
  (`EnsureWalkable`) until measured, so X7 is answered in part.
- Hit-spot facing, builder frames and the fence end are render points.
- Rubble and entrance road restore on every site state, flag inheritance on completion and `evictWorker` with no free
  place are untested.

## Tests

`site_dig_test`, `site_supply_test`, `terrain_flatten_test`, `builder_delivery_test`, `world_save_test`; scenarios `build_*`.
