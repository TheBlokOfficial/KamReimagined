# Split and link: code map

Pinned to `659e935` (main HEAD at the start of the session; lane fields and `departTick` are being removed by another slice and are ignored here). Spec: `ui-gaps.md` sections 1 and 5. Line numbers are those of this commit.

## 1. One command end to end: OrderGroupHalt

**Declaration** (`src/sim/include/kr/sim/command.hpp:52-54`, variant at `252-259`; alternatives are only ever appended, the index is in the codec):

```cpp
struct OrderGroupHalt { EntityId<Group> group; };
using Command = std::variant<SetVertexHeight, ..., SetHouseTakeOut, SetWoodcutterMode>;
```

New `OrderGroupSplit{group, bool single}` and `OrderGroupLink{group, target}` are appended after `SetWoodcutterMode`.

**Hand gate list** (`src/sim/src/world.cpp:25-42`): `kNeedsHand<T>` is an `||` chain of `std::is_same_v<T, ...>`; both new types go in. Dispatch is `std::visit` in `tick()` at `world.cpp:938-951` (`apply(hand, c)` when kNeedsHand, else `apply(c, dirty)`); commands run last in the tick, sorted by hand (stable).

**apply + gate** (`src/sim/src/group_order.cpp:433-470`):

```cpp
GroupOrderContext World::groupOrderContext(EntityId<Group> id) const noexcept { ... .inFight = groupInFight(*this, *group), .blockPlayerOrders = false, .stormGroup = storm }
bool World::mayOrderGroup(std::uint8_t hand, EntityId<Group> id) const noexcept {
    const Group* group = m_groups.get(id);
    return hand < kMaxPlayers && group != nullptr && m_groups.isAlive(id) && group->owner == hand &&
           acceptsGroupOrder(groupOrderContext(id), orderSourceOf(m_handControllers[hand]));
}
void World::apply(std::uint8_t hand, const OrderGroupHalt& command) {
    if (mayOrderGroup(hand, command.group)) { static_cast<void>(orderGroupHalt(command.group)); }
}
```

`mayOrderGroup` = issuer owns + alive + order gate (`group_order_gate.hpp:28`, melee in a fight refuses). Declarations of `apply` overloads: `world.hpp:636-643`; public `orderGroupX` API with doc comments: `world.hpp:482-524`. For link, `mayOrderGroup` covers the source; the target needs its own checks (alive, `owner == hand`, `!= source`, same GroupType). Peacetime does not exist in `src` (grep empty): the "peacetime blocks split/link" rule is not implementable now; leave it out.

**Replay serialization** (`src/sim/src/command_codec.cpp:29-163`): one `visitCommand` branch per alternative, shared by save and load; a missing branch is a `static_assert` (line 160). Representative:

```cpp
} else if constexpr (std::is_same_v<T, OrderGroupAttackUnit>) {
    EntityId<Group>::visit(ar, command.group);
    EntityId<Unit>::visit(ar, command.target);
```

Split: `EntityId<Group>::visit(...)` + `ar.value(command.single)`; link: two `EntityId<Group>::visit`. Min size constant `kMinEncodedCommandBytes = 10` (line 26) still holds (Halt is the smallest, split is larger). Tests: `tests/sim/command_codec_test.cpp:41,84,149,179` list one entry per alternative (add two there).

**Scenario vocabulary** (`src/content/`):
- Enum: `scenario_file.hpp:135-164` `ScenarioOrderKind` ("The first seven are group orders", then hand orders): add `Split`, `Link` after `Feed` (kind = index into `kOrders`, so keep table and enum in the same order and bump `std::array<OrderDescriptor, 27>` at `scenario_order_table.cpp:559`). Field for the target id exists already: `ScenarioOrder::target` (`scenario_file.hpp:187`); add `bool single` (or reuse a new field).
- Table row (`scenario_order_table.cpp:559-566`): `{"halt", Kind::Halt, false, parseFlag, haltCommand}`; descriptor struct at `scenario_order_table.hpp:13-30` (`handOnly`, `parse`, `command(world, order, group, ids)`, optional `resolve`).
- Command builders (`scenario_order_table.cpp:278-325`): `Cmd haltCommand(const sim::World&, const ScenarioOrder&, GroupId group, const ScenarioIds&) { return sim::OrderGroupHalt{group}; }`
- Link needs a target group id: copy `parseAttackUnit` / `targetBody(p, body, path, order, {IdKind::Group})` (`scenario_order_table.cpp:83-100`) and `attackUnitCommand` (`287-310`, `ids.find(order.target)` then `std::get_if<GroupId>`).
- Split flag: `parseFlag` (`57-64`, body must be `true`) for split; single as `"splitSingle": true` row (second keyword, no body fields) or an object `{ "single": true }` with `p.keys` + `p.boolean`-style reader like `parseFormation` (`66-81`).
- Parser entry: `scenario_parse_orders.cpp:15-74` (a group order is given with `group`, exactly one keyword of the table; `facing` only on walk). Existing example scenario with a group order list: `tests/data/scenarios/barracks_group_join.json` (uses `groups` count expectations, see below).

**Gap in the vocabulary (affects tests).** `ScenarioIds` is built at load (`content/scenario.hpp:24-30`); a group created by a split has no id, so `group`-subject expectations (`ScenarioGroupExpect`, `scenario_file.hpp:246-265`: alive, onSlots, orderDone, inside, ...) cannot name it. Available without new vocabulary: `{"at": T, "groups": "<unitType>", "owner": n, "in": rect, "min": m, "max": m}` (`ScenarioCountExpect`, `scenario_file.hpp:394-404`: a group counts by its first living member's type and tile) and `units`-subject checks by unit id (`onTile`, `inside`). That is enough for the split scenario (count of groups in an area, old group `alive`). If tests need "group of unit X has alive = n", add one unit-expect key (e.g. `groupAlive`) first.

## 2. Groups: pool, creation, removal, members, unitsPerRow

**Pool** (`src/sim/include/kr/sim/pool.hpp`): `create(T)` returns empty id when full (`:39`), `capacityLeft()` (`:114`), `kill(id)` marks Dying (`:75`), `isAlive` (`:69`, false for Dying), `get` returns Dying too; slots are freed in `sweep`. `m_groups` is `Pool<Group>`.

**Creation** (the only two places):
- `World::insertGroup` (`src/sim/src/world.cpp:239-288`): validates, `m_groups.create(Group{...})` with every field spelled in designated-initializer order (lines 259-279, lane fields among them; a new creation site must follow the field list after the other slice's removal), then `createUnit(..., id)` per member (new units). Not usable for split (units exist).
- Barracks leaver (`src/sim/src/barracks.cpp:137-160`):

```cpp
if (m_groups.capacityLeft() == 0) { return; }
unit.group = m_groups.create(Group{.owner = unit.owner, .direction = Direction::S, .unitsPerRow = 1,
    .bornTick = m_tick, .members = {id}, .order = GroupOrder::None, .orderTile = unit.tile,
    .orderKind = GroupOrderKind::None, ... .orderFacing = true, .orderTileSet = true, .targetHouse = {}});
```

A split creates its group the same way (members = moved ids, `bornTick = m_tick`, then set `unit.group` for each). `bornTick` drives the order-check cadence (`updateGroups`, `group_order.cpp:731-747`: `age % every`), so a new group checks on its own phase; harmless and deterministic.

**Removal when empty** (`src/sim/src/unit_death.cpp:141-194`, `leaveGroup`): erase member, `if (members.empty()) { m_events.emplace_back(GroupDied{...}); m_groups.kill(groupId); return; }`; bearer (members[0]) replaced by the nearest member (swap into front); then `unitsPerRow` clamp and repeat:

```cpp
const std::size_t rows = std::min<std::size_t>(members.size(), std::numeric_limits<std::uint8_t>::max());
group->unitsPerRow = static_cast<std::uint8_t>(std::clamp<std::size_t>(group->unitsPerRow, 1, rows));
if (repeatAfterMemberDied(groupOrderContext(groupId))) { orderRepeat(*group, false); }
else { groupMembersChanged(*group); static_cast<void>(assignGroupSlots(*group, m_unitDefinitions.group)); }
```

`GroupDied{group, owner}` is declared at `world_event.hpp:40`; link's source removal should emit it too (same effect for listeners). Nothing in `src/game` reads `GroupDied` (grep).

**Members**: `Group::members` (`group.hpp:52`), "members[0] carries the flag; index = formation slot", saved as id list; `Unit::group` back-pointer must stay in sync ("unit.group <=> group.members", `world.hpp:529-531`). `unitsPerRow` (`group.hpp:49`, `uint8_t`, at least 1; archive check `group.hpp:101`); clamp idiom `std::clamp(..., 1, min(members.size(), 255))` at `unit_death.cpp:183-186` and `group_order.cpp:211-214` (`orderGroupFormation`). Slot geometry: `slotOf` = `groupOffset(direction, index, unitsPerRow)` from `orderTile` (`group_order.cpp:87-91`; `placement.hpp:24,41`). Leader pick for split (Remake `clamp(Count - newCnt + min(unitsPerRow, newCnt) / 2, 0, Count-1)`) is plain index arithmetic on `members`.

**Selected/shown member**: sim holds none. It is `game::GroupSelection{group, member}` (`src/game/include/kr/game/unit_pick.hpp:93-98`) in `GameInput::m_selection`.

## 3. Order state, repeat, member walk target, storm, hunger

**Order fields** (`group.hpp:20,28,47-87`): `order` (None, WalkTo, AttackUnit, AttackHouse, Storm), `orderKind` (None, Player, Ai, Script, Mission, Halt), `orderTile`, `direction`, `orderFacing`, `orderTileSet`, `targetUnit/targetGroup/targetHouse`, `pushbackCount`, `manualFormation`, `offenders`, `pruneGrace`, `followTicker`.

**Remake CopyOrderFrom has no direct equivalent**; the building blocks are:
- `World::issueGroupWalk(Group&, TilePos, optional<Direction>, GroupOrderKind, bool forced = true)` (`group_order.cpp:517-550`): sets kind, direction, orderTile, clears targets, returns early if every member idle on its slot, else `order = WalkTo`, `assignGroupSlots`, `orderMember` per slot. Pass `forced = false` for "not forced".
- `World::orderRepeat(Group&, bool forced)` (`group_order.cpp:764-792`, decl `world.hpp:900`): None -> halt on `orderTile` (kind Halt); WalkTo -> walk again with own kind; AttackUnit/AttackHouse -> re-attack if the target lives, else nothing; Storm -> nothing. This is Remake's `OrderRepeat(False)`.
- Halt of a group: `orderGroupHalt` (`group_order.cpp:188-199`): `here = group->order != None || !orderTileSet; tile = here ? leader->next : orderTile`.
- `groupMembersChanged(Group&)` (`:575-579`) clears lanes only (will go with the lane removal; keep calling it where members change so the hook survives).
- Copying the old order into the new group: set `new.order/orderKind/orderTile/orderFacing/orderTileSet/direction/targetUnit/targetGroup/targetHouse` from old, then `orderRepeat(new, false)`; for no order, `issueGroupWalk(new, newLeader.next-ish tile, old.direction, Halt, false)`. Attack/AttackHouse copies need `targetGroup`/`targetHouse` copied; Storm copies `order = Storm` only (a storm repeats nothing, and split is refused when the leader storms).

**Mid-walk target of a member** (for "new leader mid-walk -> order point = his walk target"): `WalkAction::target` (`unit.hpp:157`, goal tile; `newTarget`/`newDistance100` pending, `group_order.cpp:712-713`) while `std::holds_alternative<WalkAction>(unit.action)`. Before a member has taken its order the slot is `MemberOrderTask::orderTile` (`unit.hpp:324`, `pending != PendingOrder::None`). Order of preference: `walk->newTarget` if pending, else `walk->target`; else `MemberOrderTask::orderTile`; else `unit.next`. Note: this is the member's slot tile, which for a slot off the map or blocked is not the same as the closest tile it walks to.

**Storm check on a member**: `std::holds_alternative<StormAction>(unit.action)` (`group_order.cpp:659`; also `game/group_panel.cpp:29`). Remake rejects split when the leader (members[0]) is in a storm action.

**Hunger reminder timer**: none exists in sim (grep reminder/feedTick empty; `OrderGroupFeed` at `group_order.cpp:498-` works per member through `foodRequested`). Nothing to copy; drop that item from the spec.

## 4. Join, GroupType, add-member routine

**Mapping**: `m_unitDefinitions.types.types[static_cast<size_t>(unit.type)].groupType` is `std::optional<data::UnitGroupType>` (`data/unit_types.hpp:59,80`: Melee, AntiHorse, Ranged, Mounted; warriors only) (used at `barracks.cpp:171-173`, `group_order.cpp:441-445`). Group type = type of the leader/any member; same-type test between two groups: compare the members' `groupType` (units in a group may differ in type, not in GroupType).

**`nearestJoinableGroup`** (`barracks.cpp:170-213`, `world.hpp:698-700`): scan radius `kJoinRadius = 5` (`barracks.cpp:24`) for a unit of the same owner and groupType with a living group below `kMaxMembers`. NOT reusable for player link (picks by distance); its `groupType` comparison and the `kMaxMembers` bound are the parts to share.

**`World::addGroupMember`** (`barracks.cpp:215-236`, decl `world.hpp:702`):

```cpp
group.members.push_back(id); unit.group = groupId;
if (!group.manualFormation) { /* re-square: perRow = ceil(sqrt(count)), clamp to 1..min(count,255,kMaxGroupParameter) */ }
groupMembersChanged(group); orderRepeat(group, false);
if (!std::holds_alternative<MemberOrderTask>(unit.task)) { orderMember(group, slotIndex, false, false); }
```

Differences from the link rule in `ui-gaps.md` section 1: (a) it re-squares `unitsPerRow` for an unmanual formation, while player link keeps `unitsPerRow` (only the clamp); (b) it does not turn the member to the target's direction (members get `faceDir = group.direction` from `orderMember` anyway), and does one repeat per added unit. For a bulk link: append all, one `groupMembersChanged`, one `orderRepeat(target, false)`. Do not call `addGroupMember` in a loop (N repeats, re-squaring); extract a lower-level helper instead (see section 6).

## 5. Selection sync in the game layer (pointers only)

- `GameInput::validateSelection` (`src/game/src/game_input.cpp:96-99`): after the ticks of a frame, `if (m_selection && !selectionHolds(world, *m_selection)) m_selection.reset();`; `selectionHolds` at `unit_pick.hpp:109-110` (group alive with members). So a removed source group already clears the selection; link must instead call `select({target, shownMemberInTarget})` before validation (`GameInput::select`, `game_input.hpp:84-86`).
- `GameInput::onEvents` (`game_input.cpp:108-144`): handles `UnitDied` only, moving `m_selection->member` to the nearest living member; no `GroupDied` handling exists.
- Army button path: `game_input.cpp:454-462` (`armyCommand(m_selection->group, action)` then `session.enqueue(localHand, *command)`); `armyCommand` returns nullopt for Split/Join at `src/game/src/group_panel.cpp:158-162`. The new group's id is not known when enqueuing (commands run in the next tick), so for single split the UI must find the new group after the tick; two ways: a `GroupSplit{source, created}` world event emitted by the sim (preferred, mirrors `GroupDied`), or scan the old group's former member. Recommend the event.

## 6. Design proposal

**New files** (`src/sim/src/`): `group_split.cpp` (`World::orderGroupSplit`, `apply(OrderGroupSplit)`) and `group_link.cpp` (`World::orderGroupLink`, `apply(OrderGroupLink)`); plus the changes in `command.hpp`, `command_codec.cpp`, `world.cpp` (kNeedsHand), `world.hpp`, `world_event.hpp`, `src/content/.../scenario_order_table.cpp`, `scenario_file.hpp`, `src/sim/CMakeLists` source list, tests (`command_codec_test.cpp` cases, two scenarios).

**Shared helpers** (private `World` members, in `group_split.cpp` or a small `group_members.cpp`):
1. `void moveMemberTo(Unit& unit, EntityId<Unit> id, EntityId<Group> to)`: sets `unit.group = to`; the caller erases it from the old list (one erase pass of the contiguous range, not one `leaveGroup` per unit, since `leaveGroup` repeats the order and may kill the group).
2. `EntityId<Group> createGroupFrom(const Group& like, std::vector<EntityId<Unit>> members)`: `m_groups.create` with `owner`, `direction`, `bornTick = m_tick`, `orderFacing/orderTileSet` from `like`, `members`, sets `unit.group` for each; fails (empty id, no change) when `capacityLeft() == 0` (split checks that before touching anything).
3. `void copyOrderFrom(Group& to, const Group& from, const Unit& leader)`: the CopyOrderFrom rules (section 3), ending with `orderRepeat(to, false)` or the halt walk.
4. `void clampUnitsPerRow(Group&)`: the existing inline clamp (`unit_death.cpp:183-186`, `group_order.cpp:211-214`) made a function; the three current copies can switch to it in the same slice (small, behaviour-neutral).

**Reused as is**: `mayOrderGroup`, `groupOrderContext`/`acceptsGroupOrder`, `orderRepeat`, `issueGroupWalk(forced = false)`, `groupMembersChanged`, `m_groups.create/kill`, `GroupDied`, `unitDefinitions` groupType lookup, `Group::kMaxMembers`, the scenario `targetBody` / `parseFlag` helpers. `addGroupMember` is not reused for link (section 4); `leaveGroup` is not reused for split.

**Split algorithm**: reject when count < 2, leader's action is `StormAction`, `mayOrderGroup` fails, or `capacityLeft() == 0`; new members and leader index as in `ui-gaps.md` section 1 (single: last member, newCnt = 1; mixed types: all members of the first differing type, leader first such member); erase from old list preserving order, new group list = leader first, then the rest in old order; both `unitsPerRow` clamped; old: `orderRepeat(old, false)`; new: `copyOrderFrom` ; emit `GroupSplit{source, created, owner}`.

**Link algorithm**: `mayOrderGroup(source)`, target alive/`owner == hand`/not source/same `groupType` (leader types) and `members.size() + source.size() <= kMaxMembers`; append in order, `unit.group = target`, `target.members` size clamp for `unitsPerRow` (not re-squared), `groupMembersChanged`, `orderRepeat(target, false)` once, kill source with `GroupDied`.

**New saved field**: none. Orders, directions and members are existing group state; the stable-sorted command queue keeps determinism; no counter is needed (no hunger timer, no peacetime flag).

**Findings that change the plan**
- No peacetime state in `src`: drop that gate (or add later with a mission flag).
- No hunger reminder timer in sim: drop that item.
- Scenario ids cannot name a group born at runtime; use `groups` count expectations by type and area, or add a unit-expect key first (see section 1).
- A split group's `bornTick` is the split tick, so its order check cadence differs from the old group's; acceptable, but put it in the scenario expectations only through observable positions.
- `addGroupMember` is barracks-specific (re-squares, one repeat per unit); link needs its own bulk path.
- The UI needs the new group's id after the tick, so the sim should emit a `GroupSplit` event.

**Not read (budget)**: the lane-removal slice's current diffs, `unit_pick.cpp` (`selectionFor`, `shownMember`), `tests/sim/group_order_test.cpp` helpers, `docs/design/scenario-tests.md` and ADR-0017 (scenario conventions, listed only through code).
