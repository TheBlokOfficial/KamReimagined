# Trees

Part of the [economy architecture](../README.md). Code: `tree_growth.cpp`, `tree_growth.hpp`. Rules come from
`map_objects.json` through `TreeRules` ([data-files.md](../data-files.md)).

## State

`World::m_trees` is a sorted list of `TreeAge` (tile index, age in growth steps) for every growing or full tree; the
terrain object is derived (`TreeRules::grownObject`). `m_fallingTrees` holds felled trees until their fall ends.
`m_growthWheel` buckets growing trees by `tile % kTreeGrowthPeriod`; it is derived (`rebuildGrowthWheel` on load) and not
saved. `deriveTrees` rebuilds `m_trees` from terrain objects at map setup.

## Mechanisms

- `growTrees` (phase 4) visits the bucket of `m_tick % kTreeGrowthPeriod` in ascending tile order, adds 1 to age, swaps
  the object at a stage boundary and drops a full tree from the wheel.
- `fellTree` removes the tree, writes the stump object, queues a `FallingTree`, emits `TreeFelled`. `updateFallingTrees`
  (phase 3) ends the fall and removes a stump that would stand on or south-east of a house entrance.
- `plantTree` inserts an age-1 tree and its wheel entry. The sapling's type is always from the four-corner pair rule
  (`treeTypeAt`).
- `setTreeObject` reports to the tick dirty rect only a passability change.

## Inputs and outputs

In: woodcutter work ([work-cycle.md](work-cycle.md)). Out: `TreeFelled`, `TerrainDirty` (objects), logistics dirty
through passability.

## Invariants

Ascending tile order of `m_trees` on load; a loaded run continues as the uninterrupted one because the wheel is derived.
Every object write reports through `TerrainDirty`.

## Deviations from Remake

#33 (sapling type always from the corner-pair rule).

## Gaps

`treeTypeAt` reads the four vertex kinds "for now" in its comment, not the tile-id corners. `kTreeGrowthPeriod` is a code
constant. No `world_check` function covers trees; only the load check does.

## Tests

`tree_planting_test`, `woodcutter_plan_test`; scenarios `tree_growth_stages`, `woodcutter_*`.
