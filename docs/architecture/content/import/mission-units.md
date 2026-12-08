# Mission units and groups

Part of the content architecture ([README](../README.md)). Code: `src/content/src/mission_units.cpp/.hpp` (class
`MissionUnits`, owned by the terrain pass, see [mission-terrain.md](mission-terrain.md)), result types in
`include/kr/content/original_map.hpp` (`MissionUnit`, `MissionGroup`, `MissionGroupOrder`), insertion in
`populateWorld` (`original_map.cpp`). Runtime placement rules (spiral, formation slots, `findPlace`) are in
[unit-placement.md](../../movement/grid/unit-placement.md); this file covers the import only.

## Commands

Units are placed inside the terrain pass, in file order, so they interleave with houses and fields as in Remake.

| Command | Result |
|---|---|
| `SET_UNIT type x y [fish]` | One unit facing south. Animals need no hand and belong to `sim::kNatureOwner`; people need the current hand. Fish: the fourth parameter 1..255 is the shoal size, else `defaultFishCount` (`units.json`). |
| `SET_UNIT_BY_STOCK type` | A person on the tile below the entrance of the hand's first storehouse; nothing without that storehouse. An animal type is a warning. |
| `SET_GROUP type x y dir perRow count` | A warrior group, or `count` single citizens facing south, each at the same origin. |
| `SET_UNIT_FOOD c` | Condition of the last unit placed: clamped to `0..maxCondition`; `-1` keeps the drawn one. |
| `SET_GROUP_FOOD [c]` | Condition of every member of the last group; none or `-1` is full. |
| `SEND_GROUP x y dir` | A march order for the last group; `dir -1` keeps the facing. |

Type numbers are script ids from `units.json` (`typeOfScriptUnitId`, `typeOfScriptGroupId`). Without unit definitions
in the rules (`MissionTerrainRules::units` null) all of these commands are ignored.

## Placement

- Every unit asks for a tile and gets the first free one of the spiral search around it (`findPlace`, default depth 51).
  A tile is free when it is not taken by an earlier unit (a working occupancy grid `m_occupied`), is passable for the
  type's passability (walk, wolf, fish, crab) and, when the group or unit was asked for a tile with a WalkConnect area,
  is in that area. Wolves and crabs also avoid crop fields (the field registry, not the tile look).
- Passability comes from a working copy of the terrain (`m_scratch`) in Remake heights, built at the first unit command
  and refreshed over the dirty rectangle of each house or field change (`terrainChanged`). Roads are not in it yet:
  roads are laid after the last command, as in Remake. Only crabs and slopes beside a flattened road could judge a tile
  differently once the roads are in.
- A unit claims its tile at once, so a later `SET_HOUSE` on it fails and a later unit steps aside from an earlier house
  ([mission-terrain.md](mission-terrain.md)).
- A group: members are placed in index order, each near its formation slot (`positionInGroup`) and in the area of the
  origin. A member off the map is skipped without a search; one with no free tile is left out. The warning says how many
  of the `count` were lost. A group with no member is not created. The first member placed carries the flag.
  `unitsPerRow` is clamped to `1..min(placed, 255)` (a byte in `sim::Group`).
- One condition for the whole group, one for a single unit, one per citizen of a citizen group: drawn by
  `sim::startCondition` from the fixed seed `kMissionSeed = 0`, the command's number and the index (`units.json` holds
  the distribution). The same script gives the same conditions in every match; no random generator state is used.

## Last unit and last group

`SET_CURR_PLAYER` forgets both. `SET_UNIT` and `SET_UNIT_BY_STOCK` set the last unit (none when it found no tile).
`SET_GROUP` clears the last group first; only a warrior group with at least one member becomes the last group. Food and
`SEND_GROUP` without a target warn `no unit before it` / `no group before it`.

## Failures and warnings

Silent (as Remake): a point off the vertex grid, a missing coordinate, an empty group (`count <= 0`), a person with no
current hand. A warning, the command skipped: unknown type, missing or bad direction (Remake asserts), no units per row
for warriors, animals in a group (nothing placed), `SEND_GROUP` direction outside `-1..7` (Remake does not check it).
Counters: `MissionTerrainStats::units`, `animals`, `groups`, `unitsRejected`.

## Entering the world

`populateWorld` inserts houses and fields first, then units and groups merged by command number (units and groups never
share a command), so unit slots follow Remake's creation order. `SEND_GROUP` orders come last, in file order, through
`World::orderGroupWalk` with `OrderSource::Mission`, before the first tick (the members march in tick 1). The order
refers to the group by its index in `OriginalMap::groups`; an order whose group was not inserted or is refused is counted
in `PopulateFailures::groupOrders`. Events refer to groups by a member's tile: [mission-extras.md](mission-extras.md).

## Invariants

- One unit per tile at import; a unit never stands on a house tile placed before it.
- The result is a pure function of the script and the map data: no clock, no hashed-container order.
- Unit and group lists are in command order.

## Deviations from Remake

None numbered. Differences: a missing direction or type in `SET_GROUP` is a warning, not an assertion; `SEND_GROUP`
checks its direction; start conditions come from a fixed-seed stream instead of Remake's random calls.

## Gaps

- Units see no roads at placement; only a measured difference would change this.
- A unit that found no tile is only counted and warned about; nothing places it later.
- Own-format missions would carry placed positions directly, with no search at load: proposed, not built.

## Tests

`tests/content/mission_units_test.cpp`: spiral, second group at the same origin, slots in file order, area of the asked
tile, fish need water, 51 taken tiles, unit before or after a house, `SET_UNIT_BY_STOCK`, flag bearer and clamped units
per row, shared direction and condition, broken commands, start-condition distribution and replay, food commands, wolf
and corn registry, still frame, `SEND_GROUP` (orders, broken commands, vertex row past the last tile, first move in tick
1). `[kam]` cases: "every KaM Remake campaign mission places its units in the World", animals wandering 400 ticks,
campaign `SEND_GROUP` marches (`[slow]`).
