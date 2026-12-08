# Barracks

Part of the [economy architecture](../README.md). Code: `barracks.cpp`, `group_order.cpp`. Spec:
[economy-g4-people.md](../../../design/economy-g4-people.md), [ADR-0020](../../../decisions/0020-economy-g4.md); ids
(`B6`, `B9`) in code comments. A barracks has no per-tick update: it acts on a command or a unit's arrival.

## State

`House::recruits` (unit ids, FIFO), `rallyPoint` (the door tile means unset), arms in `stock`, `notAcceptRecruit`.
`Unit::joinsGroupOnExit` and `equippedIn` carry an equipped warrior's link to its barracks until he reaches the street.
Equip costs per warrior type are `units.json` `equip`, loaded into `m_equipCosts` ([data-files.md](../data-files.md)).

## Mechanisms

- **Recruits.** A recruit is a citizen whose home is the barracks ([citizen-home.md](../houses/citizen-home.md)). It
  joins `recruits` in the tick it is inside (`finishEntry`) and leaves the list when it steps out or dies
  (`dropRecruit`). `World::placeRecruit` puts one inside for scenarios; its only caller is `scenario_setup.cpp`, the
  mission importer does not use it.
- **Equip.** `EquipWarriors` needs an own complete barracks that equips the type, then repeats up to the count (capped by
  `kMaxEquipCount`) while `canEquip` holds (a recruit and one of every cost ware). The warrior is created first (a full
  pool stops before anything is spent), then wares and the first recruit are spent with no death and no event, and
  `UnitTrained` is emitted. It starts at `rules.trainedCondition`, no RNG draw.
- **Joining a group.** When the warrior reaches the street `joinGroupOnExit` joins `nearestJoinableGroup` (same
  `groupType` and hand, within `kJoinRadius`, ties by distance then group id) through `addGroupMember`, which re-squares
  an automatic formation and repeats the group's order. Otherwise it creates a one-man group that walks to the rally
  point when `canGroupWalkTo` allows.
- **Rally point.** `SetRallyPoint` is refused without a walk route from the door; on a tile the owner has not explored it
  is accepted without a route test (no leak), and a recruit then skips an unreachable point.

## Inputs and outputs

In: arms from logistics, recruits arriving, `EquipWarriors`, `SetRallyPoint`, `SetBarracksRecruitAccept`. Out: a
warrior unit and group membership, `UnitTrained`, `equipped` counter ([statistics.md](../statistics.md)).

## Invariants

`recruitsHold` and `homeLinkHolds`: a recruit's `home` is a barracks of its hand and it is on the list exactly while
inside. Only a barracks holds recruit and rally state.

## Deviations from Remake

None numbered. Departure not in `deviations.md`: the group join uses this project's tie rule (distance, then group id).

## Gaps

- Mission import brings no barracks stock or recruits (B9).
- Two `isBarracks` functions with different meaning; ADR-0020 names the rename to `hostsRecruits(type)`, not done.
- Group joining (`nearestJoinableGroup`, `addGroupMember`, `joinGroupOnExit`) lives in `barracks.cpp` and the group
  literal is built there, in `world.cpp` and in `group_split.cpp`.
- `kMaxEquipCount`, `kJoinRadius` and `kBarracksDistanceFactor` are code constants.

## Tests

Scenarios `recruits_barracks`, `barracks_equip_vocabulary`, `barracks_equip_all_types`, `barracks_equip_condition`,
`barracks_equip_stops_at_failure`, `barracks_group_join`, `barracks_group_join_boundary`, `barracks_group_far`,
`barracks_group_outside_boundary`, `barracks_lone_warrior_exit`, `barracks_rally`, `barracks_refuse_recruit`,
`barracks_refuse_recruit_walking`, `barracks_refuse_ware`, `barracks_takeout_evacuation`. Not covered: the AI source of
equip commands.
