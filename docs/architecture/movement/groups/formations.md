# Formations

Part of the [movement architecture](../README.md). Code: `formation_assignment.hpp/.cpp` (a pure function),
`groupOffset` in `placement.hpp`, `slotOf` and `assignGroupSlots` in `group_order.cpp`. Spec:
[ADR-0009](../../../decisions/0009-movement.md) point 6, slot claim
[ADR-0040](../../../decisions/0040-group-movement-slot-claim-and-lanes.md) point 1, research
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
- **Slot claim** (`assignMembersToSlots`). The leader is left out and keeps slot 0. The approach vector `v` is the sum of
  `orderTile - p` over the other members; when it is zero, when the leader stands on the order tile (a reform on the spot)
  or when the claim runs after a member's death (`afterDeath`, passed from `leaveGroup` through `orderRepeat` and
  `issueGroupWalk`, not saved), `v` is the facing vector of the (new) `direction`. Slots are filled one depth `s.v` at a
  time, deepest first, by the members with the largest projection `p.v`. Members and slots of one depth are matched in
  lateral order (signed `x v`), so rows never cross. When more equally deep members compete than slots remain (a hole
  after a death), the deeper members keep their lateral order with the least sideways travel and each slot left over goes
  to the nearest competitor. Slots on one tile stay distinct slots. All arithmetic is int64, cost O(n^2).
- **Turn and row change.** `orderGroupFormation` rotates `direction` and clamps `unitsPerRow`, then re-issues the order, so
  assignment runs again.

## Inputs and outputs

In: member tiles, group direction, row width, order tile. Out: the reordered member list and the slot tiles. No event.

## Invariants

The claim is integer-only and deterministic: no float, no iteration over hashed containers, every tie broken by index.
The leader is never moved off slot 0. A result is a permutation of the members. A translated group keeps every member on
its own slot.

## Deviations from Remake

Remake minimises the sum of squared distances (Hungarian up to 25 agents, a greedy solver above). The claim by projection
replaces it for every group size, so arrival order decides the slots (deviation #80 in
[deviations.md](../../../design/deviations.md) overrides the slot-assignment part of #50).

## Gaps

Unit types are ignored in the assignment, as in Remake. `manualFormation` is set by a formation command and read only
when a barracks recruit joins (it re-squares an automatic formation, [barracks.md](../../economy/people/barracks.md)).

## Tests

`formation_assignment_test`: translation identity (partial rows too, widths 1, 5, 9, facings E and NE), leader keeps
slot 0, a reform on the spot claims along the new facing, slot tiles independent of member order, the claim after a death
(every front hole, widths 5 and 9: one back-row member fills it, nobody moves over 2 tiles). `group_order_test`: "A group marches into
formation and turns it around the leader", "A reorder assigns a stepping member from the tile it counts as standing on".
