# Group record

Part of the [movement architecture](../README.md). Code: `group.hpp`, `group_link.cpp`, `group_split.cpp`,
`unit_death.cpp` (`leaveGroup`), `World::insertGroup` in `world.cpp`. Spec: [ADR-0008](../../../decisions/0008-units.md)
point 2, [ADR-0009](../../../decisions/0009-movement.md) point 6. Orders on the record are in
[orders-and-member-task.md](orders-and-member-task.md).

## State

`Group` (saved, in a pool of its own): `owner`, `direction` (the formation's facing), `unitsPerRow`, `bornTick`,
`members`, then the order state (`order`, `orderTile`, `orderKind`, `pushbackCount`, `manualFormation`, `orderFacing`,
`orderTileSet`), the fight state (`offenders`, `targetUnit`, `targetGroup`, `followTicker`, `targetHouse`) and
`hungerTimer`. Each member's `Unit::group` points back. The fight fields are described in
[combat](../../combat/README.md); the hunger timer in [warrior-feeding.md](../../economy/people/warrior-feeding.md).

## Rules

- **Members.** `members[0]` carries the flag; the index is the formation slot, so reordering the vector re-slots the
  group. At most `kMaxMembers` (65535). `unitsPerRow` is at least 1 and `clampUnitsPerRow` keeps it at most the member
  count (and 255) after every change of membership.
- **Entering the world.** Only `World::insertGroup` (missions, scenarios) creates a group with units: it refuses a bad
  owner or direction, `unitsPerRow` 0, no members, a full pool, or any member tile `canPlaceUnit` rejects or two
  members on one tile ([unit-placement.md](../grid/unit-placement.md)). `orderTile` starts at the leader's tile.
- **Flag bearer.** When the bearer dies or leaves (`leaveGroup`), the living member nearest to where he stood, by squared
  tile distance, swaps to index 0; the lowest index wins a tie. An emptied group is killed with a `GroupDied` event. After
  a loss `clampUnitsPerRow` runs; outside a fight the group repeats its order (`orderRepeat`) to close the gap, in a
  fight it only re-assigns slots (`assignGroupSlots`) and stays where the fight put it
  (`repeatAfterMemberDied`, [combat](../../combat/README.md)).
- **Link** (`OrderGroupLink`). The command is refused for the same group, a group of another hand, a target that is not
  alive, a different `groupType` or more than `kMaxMembers` together. The source's members are appended to the target
  (`moveMemberTo`), each already holding a member order is faced as the target, `GroupDied` is emitted for the source,
  and the target repeats its order, so newcomers walk to their slots.
- **Split** (`OrderGroupSplit`, `single` or half). Refused for one member, a full pool, or a storming leader. `single`
  moves the last member. Else, with one unit type, the last half moves, led from the middle of its first row; with mixed
  types every member of the first unlike type moves and the last match leads (Remake's search). A group still on a walk
  order gives the new group the tile its new leader was walking to. `createGroupFrom` copies owner, direction, row width and
  hunger timer; `copyOrderFrom` copies the order, its kind and targets, then repeats it. The old group clears its offenders.
  `GroupSplit` is emitted.
- **Save.** `Group::visit` rejects direction out of range, `unitsPerRow` 0, an order or kind past the last, a duplicate
  offender, a target set without its order (`targetUnit`, `targetGroup` only with `AttackUnit`, `targetHouse` only with
  `AttackHouse`). `World` also checks the owner, members and targets. Enum values are only appended.

## Inputs and outputs

In: `insertGroup`, `OrderGroupSplit`, `OrderGroupLink`, member death and removal, barracks joining
([barracks.md](../../economy/people/barracks.md)). Out: `GroupSplit`, `GroupDied`.

## Invariants

Every member's `Unit::group` is this group and it appears in `members` once; a group has at least one member while alive;
`unitsPerRow` is within 1..member count after a change. The load checks above reject a record that breaks the order-state rules.

## Deviations from Remake

None numbered. The nearest-member rule for the new flag bearer, with the lowest index winning a tie, is this project's
tie rule (research `combat-tiebreaks.md` Q1).

## Gaps

- The `Group` literal is built in three places (`insertGroup`, `createGroupFrom`, barracks joining); a new field must be
  added to each.

## Tests

Scenarios `group_split`, `group_link` (counts after the command, no unit lost). `group_order_test`: "A load rejects group
order state the orders cannot produce". Not covered: refusals of link and split (mixed types, storming leader, full
pool) and the leader hand-over after a bearer's death.
