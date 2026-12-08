# Formations

Part of the [movement architecture](../README.md). Code: `formation_assignment.hpp/.cpp` (pure functions),
`groupOffset` in `placement.hpp`, `slotOf` and `assignGroupSlots` in `group_order.cpp`. Spec:
[ADR-0009](../../../decisions/0009-movement.md) point 6, research
[unit-group-orders.md](../../../research/kam-remake/unit-group-orders.md) Q1.

## State

None of its own. The formation is `Group::direction`, `unitsPerRow`, `orderTile` and the order of `members`
([group-record.md](group-record.md)); the player-changed flag is `manualFormation`.

## Mechanisms

- **Slots.** `groupOffset(direction, index, unitsPerRow)` gives the offset of member `index` from the order tile: the leader
  (index 0) stands on it, the rest fill rows of `unitsPerRow` from the left with the front row around the leader, further
  rows behind. The rotation is an integer matrix. `slotOf` adds the offset to `orderTile`; the tile may lie off the map, and
  its member then walks to the closest free tile ([orders-and-member-task.md](orders-and-member-task.md)).
- **Assignment** (`assignGroupSlots`, called when a walk is issued and after a member died in a fight). Members are matched
  to slots from the tile each counts as standing on (`logicalTile`, not the route's start), so a stepping member is judged
  from where it is. The result reorders `members`: the index is the slot.
- **Cost.** `assignmentCost` is Round(Sqr(10 x octile)) with octile = max + 0.41 x min, computed exactly in integers.
- **Solvers.** The leader is left out and keeps slot 0. Up to `exactAssignmentMax` other members (`movement.json` `group`)
  are solved exactly (`solveAssignmentExact`, Hungarian with potentials, O(n^3); among equal sums it prefers the most members
  on their own index). Larger groups use `solveAssignmentGreedy`, Remake's simple solver bit for bit: rows claim the cheapest
  free column from the last row down, up to `greedySwapPasses` swap passes follow, and the identity wins when it costs no
  more.
- **Turn and row change.** `orderGroupFormation` rotates `direction` and clamps `unitsPerRow`, then re-issues the order, so
  assignment runs again.

## Inputs and outputs

In: member tiles, group direction, row width, order tile. Out: the reordered member list and the slot tiles. No event.

## Invariants

The solvers are integer-only and deterministic: no float, no iteration over hashed containers. The leader is never moved
off slot 0. A result is a permutation of the members.

## Deviations from Remake

Remake too solves up to 25 agents exactly and larger groups with the greedy solver, so the results agree except where
costs tie: Remake's tie choice in its exact solver was not established, here the own-index member wins ("slot assignment"
among the differences #50 in [deviations.md](../../../design/deviations.md) keeps). The cost uses integer rounding where
Remake uses float; it can differ by 1 from about 73 tiles apart and only reorders near-ties.

## Gaps

Unit types are ignored in the assignment, as in Remake. `manualFormation` is set by a formation command and read only
when a barracks recruit joins (it re-squares an automatic formation, [barracks.md](../../economy/people/barracks.md)).

## Tests

`formation_assignment_test`: T12 cost, a group moved one tile keeps its indices, leader keeps slot 0, exact solver minimum and
tie preference, greedy solver step by step, greedy 30 members on a fixed input. `group_order_test`: "A group marches into
formation and turns it around the leader", "A reorder assigns a stepping member from the tile it counts as standing on".
