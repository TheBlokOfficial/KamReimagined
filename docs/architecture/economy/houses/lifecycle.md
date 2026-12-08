# Life of a house

Part of the [economy architecture](../README.md). Today's code: `world_houses.cpp`, `door_walk.hpp`,
`house_footprint.hpp`, `house_cells.hpp`. Record and slots: [record-and-slots.md](record-and-slots.md).

## Steps

- **`insertBuiltHouse`** creates the house `Done` (missions and scenarios only, never a builder), locks its plan tiles as
  `House`, updates passability for the plan rect, sizes demand, applies unlock rules
  ([commands-and-unlocks.md](commands-and-unlocks.md)), counts it in `HandStats`, marks logistics due; refuses a type or
  owner out of range.
- **`completeSite`** sets `Done`, locks the footprint (`lockSiteFootprint` puts units on it outside), asserts that no
  build ware or demand is left, sizes demand, applies unlock rules, moves stats from `wip` to `quantity`, clears a
  blocking object diagonal to the entrance (not a tree, corn or wine), releases the builders on it, marks logistics due. A
  new store or barracks copies `notAccept`, `notTakeOut` and `notAcceptRecruit` once from the hand's first complete house
  of its kind, as Remake does.
- **`assignWorker`** links unit and house if both live, the house is `Done`, has no worker, is not closed for its worker,
  belongs to the unit's hand, and the unit's type is the house's `worker`. `releaseWorker` clears both sides (a recruit
  is dropped from the list instead).
- **Enter and leave** (`enterHouse`, `finishEntry`, `leaveHouse`, `standOutside`): entering is a straight step from the
  door tile, and the unit is inside in the tick the step ends. Leaving picks the tile below the entrance, else a free
  side tile (seeded coin, `RngDomain::Work`, salt `DoorSide`), else waits inside. `door_walk.hpp` (`doorOf`,
  `stepToDoor`, `leaveIfInside`) is the caller side; the footprint helpers give plan tiles, entrance, the tile below it
  and walk distance.
- **`damageHouse`** caps damage at the maximum health (a site's is its progress, a Fenced site's is 0), reports
  `HouseDamaged` and for an attacker `HandAttacked`, destroys at full damage.
- **`destroyHouse`** is one call, so no saved state names a freed house. In order: ends the worker link; clears recruits
  and eaters; ends or retargets every delivery naming the house (a carrier outside with a piece keeps it, one inside
  loses it); marks logistics due; frees the slot; fixes `HandStats` (a destroyed site is neither lost nor destroyed,
  another hand's kill counts as destroyed and lost); drops the school queue; clears tile locks and, for a `Fenced` site
  or a ruin (`Stone` site or `Done` house), lays the dig overlay and a seeded rubble object (salt `Rubble`); restores the
  entrance road per `entranceHadRoad`; updates passability for the plan rect at once; clears every unit link (home,
  inside, walk, member attack, build task, inn visit); reports `HouseDestroyed`; then puts units that were inside outside
  by slot, entrance first (`evictWorker`, which kills a unit that finds no place). Player demolition is the same after
  `SetRepair` off; site-specific results are in [site-build.md](../construction/site-build.md).

## Inputs and outputs

In: `DemolishHouse`, mission setup, builders (`completeSite`), combat (`damageHouse`). Out: `HouseDamaged`,
`HandAttacked`, `HouseDestroyed`, passability and `TerrainDirty` through the plan rect, logistics due.

## Invariants

A freed house is named by no unit, delivery or walk: assured by `destroyHouse`, checked by `workerLinksHold`,
`deliveriesMatchHouses` and the unit link checks.

## Deviations from Remake

#72: units in a destroyed house are placed outside in the call (Remake: in their next update), so that no saved state
names a freed house; a replay of a Remake recording would not match, which is not a goal.
[deviations.md](../../../design/deviations.md#d72) The side step out of a blocked door is
a seeded coin; Remake's push of an idle ally is not modelled. Flag inheritance on completion follows Remake.

## Gaps

The "walk to door, enter, retry" cycle is restated in several task files; `door_walk.hpp` holds the caller side only.

## Tests

`house_test` (insertion, plan locks, refusal of a bad type or owner, save and load with locks and hash, rejection of a
wrong lock or owner), `citizen_home_test` (destroyed house with a worker inside); scenarios `build_demolish`,
`market_demolish`, `stats_house_destroyed`. Not covered: rubble placement and entrance road restore on every site state,
flag inheritance on completion, `evictWorker` with no free place.
