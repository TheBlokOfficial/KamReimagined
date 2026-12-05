# E4 mapping (ADR-0031 slice E4)

Pinned to `09020e2`. Excerpts verbatim, paths relative to the repo root. Status: written within a tight budget; the importer
side (tools/asset_import) is mapped only at the classification level, see "Not mapped".

## 1. Spec rows

- docs/decisions/0031-mission-events.md:34-37 "**Actions.** Group actions are command templates applied at 15b through the step-11 apply function with `OrderSource::Mission`, exempt from the fog S7 gates, so units act from the next tick. Groups are resolved by tile at start; houses by tile when the event fires (skipped if none). Event actions are limited to kinds that need none of steps 12-15 of the tick (group orders, message, unit block)."
- ADR :67 "| E4 | Group actions with `OrderSource::Mission`, group and house references, importer P7, P8; visible: TPR06 waves, TSK02 attack | `sim`, `content`, `tools/asset_import` | ~260 |"
- ADR :74-76 the TSK02 dynamic-fog scenario lands with whichever of E4 and S7 merges later.
- docs/design/mission-events.md:57-67 actions stored as command template plus issuing hand (the referenced group's owner); fog gates apply only to player and AI sources; "A target that no longer exists skips the action, as a scenario order is skipped."
- mission-events.md:95-98 action table: `walk {group, to, facing?}` (P7); `halt {group}` (P9, E5b); `attackHouse {group, house}` "on the house whose footprint covers the `house` tile when the event fires; skipped if none" (P8); `attackUnit {group, target:"attacker"}` (P9, E5b).
- mission-events.md:120-127 references: "Groups are taken at start (P7): `content` resolves the tile once after `populateWorld` to the group with a member on it, and `World` stores the entity id (with generation ...); a group tile that resolves to nothing is a load error, since the importer read the same `.dat`. Houses are looked up when the event fires ... the event keeps the tile and resolves it to the house whose footprint covers it at that moment ... a missing one skips the action."
- mission-events.md:144-145 P7 `time` + `walk`, P8 `time` + `attackHouse`; :178-183 JSON example `{"attackHouse": {"group": [30, 70], "house": [32, 86]}}`; :191 "Action names match the scenario order kinds (`walk`, `halt`, `attackHouse`, ...) so their parse rows are shared."
- mission-events.md:268 tests: "a timed walk moves the group from tick N+1 (TPR06 at 600 moves from 601); `attackHouse` on a house the AI group's fog group has never seen fires and the group walks, under `fog dynamic` (TSK02 at 4500)".
- What the missions show (game install scripts, `D:\Gry\KaM Remake Beta r16397\Campaigns\...`): TPR06.script:130-144 groups by `States.GroupAt(x,y)` into arrays `aArmyFirst/Second/Third`; :161-184 `GameTime = 600/850/1200` then `Actions.GroupOrderWalk(aArmyFirst[1], 58, 89, 0);` (13 walks, directions 0 and 6). TSK02.script:199-203 `GameTime() = 4500` then `Actions.GroupOrderAttackHouse(States.GroupAt(41, 39), States.HouseAt(32, 86));` and `(53, 38)`.

## 2. Code excerpts

### sim: event types and slot 15b (src/sim/src/event_state.cpp:150-175; header src/sim/include/kr/sim/event_state.hpp:36-54)
```
    void World::updateEvents() {
        for (MissionEvent& event : m_missionEvents.events) {
            if (event.fired || !conditionHolds(event.when, 0)) { continue; }
            event.fired = true;
            for (const EventAction& action : event.actions) {
                std::visit([this](const MessageAction& message) {
                        m_missionEvents.logs[message.hand].push_back({m_tick, message.text});
                        m_events.emplace_back(MissionMessage{message.hand, message.text});
                    }, action);
            }
        }
    }
```
`using EventAction = std::variant<MessageAction>;` (event_state.hpp:45, "Alternatives are only ever appended: the save stores the index"). `isValidEvent` lambda at event_state.cpp:77-79 is `std::visit([](const MessageAction& message) {...})` and must become an overload set. Save: `visitAction` event_state.cpp:25-47 calls `visitActionFields(ar, alternative)` which is written for MessageAction only (needs overloads); schema names via `kSchemaName` (event_state.hpp:37).

### sim: group order API (src/sim/include/kr/sim/world.hpp:575,602,609; group.hpp:18)
```
        bool orderGroupWalk(EntityId<Group> id, TilePos tile, std::optional<Direction> direction, OrderSource source);
        bool orderGroupAttackUnit(EntityId<Group> id, EntityId<Unit> target, OrderSource source);
        bool orderGroupAttackHouse(EntityId<Group> id, EntityId<House> house, OrderSource source);
    enum class OrderSource : std::uint8_t { Player, Ai, Script, Mission };
```
Mission already skips the fog gates: group_order.cpp:259 `(source != OrderSource::Mission && !m_fog.knowsUnit(...))`, :332 and :347-348 same for houses; src/sim/src/group_order_gate.cpp:13-14 `case OrderSource::Mission: return true;`. Returns false with no change for a dead group (group_order.cpp:129, 257, 345). Orders take effect in the next tick's group phase (world.hpp:566-567).

The "step-11 apply" does NOT take a source: src/sim/src/group_order.cpp:477-482, 503-508:
```
    void World::apply(std::uint8_t hand, const OrderGroupWalk& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(orderGroupWalk(command.group, command.tile, command.direction,
                                             orderSourceOf(m_handControllers[hand])));
```
`mayOrderGroup` (:471-475) requires `group->owner == hand` and `acceptsGroupOrder(..., orderSourceOf(controller))` (Player or Ai, never Mission). Command structs (src/sim/include/kr/sim/command.hpp:46-50, 69-72): `OrderGroupWalk{EntityId<Group> group; TilePos tile; std::optional<Direction> direction;}`, `OrderGroupAttackHouse{EntityId<Group> group; EntityId<House> house;}`; saved by src/sim/src/command_visit.hpp:38-61 (`EntityId<Group>::visit(ar, command.group)`, tile, optional direction, `EntityId<House>::visit`).

### sim: house by tile (src/sim/include/kr/sim/world.hpp:315; world.cpp:761-775)
`[[nodiscard]] EntityId<House> houseAt(TilePos tile) const noexcept;` finds the alive house whose plan covers the tile (empty id if none). No group-by-tile lookup exists; `unitAt(TilePos)` (world.hpp:498) plus `Unit::group` (used at group_order.cpp:306 `victim->group`) gives it.

### content: events conversion and populate (src/content/src/original_map.cpp:325-342, 403-411)
```
            for (const data::EventAction& action : source.actions) {
                const auto& message = std::get<data::MessageAction>(action);
                event.actions.push_back(sim::MessageAction{.hand = message.hand, .text = message.text});
            }
```
`toSimEvents(const data::MissionEvents&)` has no World, so group tile -> id cannot happen there. `populateWorld` (original_map.cpp:344-416) yields `PopulatedIds{houses, units, groups}` (original_map.hpp:280-284, groups empty id where insertion failed) and already issues SEND_GROUP with `world.orderGroupWalk(groupIds[order.group], order.tile, order.direction, sim::OrderSource::Mission)` (:405-411, struct `MissionGroupOrder` original_map.hpp:75-81). `MissionGroup.members` carry `MemberPlacement{type, tile, condition}` (world.hpp:91-95), so a script group tile matches a member tile of `map.groups[i]` with `ids.groups[i]`. buildWorld: src/content/src/world_assembly.cpp:466-497; `world.setMissionEvents(map.events)` at :474 runs after populate and goals, and the comment at :488 reserves the start-actions slot. `OriginalMap::events` is `std::vector<sim::MissionEvent>` (original_map.hpp:179).

### data: JSON reader (src/data/src/mission_events.cpp:30-46, 133-160; header mission_events.hpp:36-50)
`readAction` accepts `checkKeys(value, {"message"})` only, `EventAction = std::variant<MessageAction>`, `writeMissionEvents` does `std::get<MessageAction>(action)` (:148) so it must become a visit. Helpers: `jf::readIntegerMember(body, "hand", message.hand, error, 0, 15)`, `jf::readArray`, `jf::checkKeys`, `jf::readNameMember`. Scenario events use the same reader (`readMissionEventList`, mission_events.cpp:120).

### asset_import: where P7/P8 go (tools/asset_import/src/campaign_script.cpp:66-94; event_script.cpp:75-129)
`classify` marks `actions.grouporder`, `:=states.groupat(` as `LineRole::Deferred` (:86-91; no importer reads them yet). `importMissionEvents` (event_script.cpp:75-129) walks `ontick`, finds `LineRole::Time` lines (`parseTime`, :35), takes the body (next statement or `begin..end;`) and builds events from `LineRole::Message` lines only (:114-123). P7/P8 add a role (e.g. `GroupOrder`) or parse the Deferred lines inside the body, plus a pre-pass over the init procedure for `X[k] := States.GroupAt(x, y);` that builds a map `array[k] -> tile`.

## 3. Design findings

1. Shared mechanism: one `GroupOrderAction` alternative holding the existing `sim::Command` order structs is not enough, because attackHouse keeps a tile, not an id. Proposal: `WalkAction{group id, tile, optional dir}` and `AttackHouseAction{group id, house tile}` (E5b adds halt and attackUnit). Run them through ONE new World function `applyMissionOrder(Command-like)` that calls `orderGroupWalk/orderGroupAttackHouse(..., OrderSource::Mission)` directly; do not route via `apply(hand, ...)`, which derives the source from the hand's controller and checks owner. The ADR's "step-11 apply function" wording therefore does not match the code: Open (below).
2. Group reference: `EntityId<Group>` saved with `EntityId<Group>::visit` (command_visit.hpp:39), validated on load as in-range (ADR: stale ids skip, so no entity checks). A group that died, merged or has no leader returns false from `orderGroupWalk`; the action is skipped silently. A group id from a reused slot never matches because of the generation.
3. Resolution of group tiles in `content`: new `data` action fields carry `group: [x, y]` tile (JSON example in mission-events.md:181). `toSimEvents` must take `PopulatedIds` and `map.groups` (move the call after `populateWorld`, or let `buildWorld` fill the ids into the events before `setMissionEvents`, world_assembly.cpp:474). An unresolved group tile is a load error per the design note; the scenario path (scenario_build.cpp, `buildWorld(..., &placed, ...)`) goes the same way.
4. Determinism and hash: no floats, no hashed containers. New state is only ids and tiles inside the `EventState` block. Hash is automatic through `EventState::visit`, but `visitActionFields` and the `visitAction` schema must name the new alternatives (`kSchemaName`) so the fingerprint covers them, and `kWorldSaveVersion` is bumped (world_save.hpp:20; E2 left 86 or later: check the current value). Action order within an event is file order; two walks in one tick take effect in that order.
5. Slot 15b timing: orders issued in 15b of tick N take effect in the group phase of tick N+1 (matches "TPR06 at 600 moves from 601"). `orderGroupWalk` requires terrain to be settled, which it is at 15b. No step 12-15 needed (groups only set order fields).
6. Importer risks: TPR06/07/08 and TSK08/19 use array indirection (`aArmyFirst[1] := States.GroupAt(...)`, `iGroup[1]`), TSK02 inlines `States.GroupAt(41, 39)` and `States.HouseAt(32, 86)`; the importer needs an array-to-tile table and must reject anything else. TSK03.script:13 `Actions.GroupOrderWalk(Actions.GiveGroup(0, 15, 20, 22, 3, 12, 4), 63, 47, 4);` spawns a group at run time and TSK01 has a hunger loop with `States.GroupMember`; neither is P7/P8. Today these lines are `Deferred` and silently unimported; in E4 `GroupOrder*` lines that do not match walk/attackHouse must either fail the import or stay Deferred with a stated reason. `GroupOrderLink` lives in difficulty.script (dropped whole). In TPR the `=` time comparison maps to `AtLeast` with `fired` (importer already does, event_script.cpp:113).
7. Size: sim (new alternatives, visit, validity, `updateEvents` visit overload, apply function, scenario house/group lookup) ~110; data reader/writer ~70; content resolution ~50; importer P7/P8 (array table, walk and attackHouse parse) ~120. Total ~350, over one slice, and it touches save (cap ~150) and the importer.

### Proposed split
- E4a `sim`+`data` (~150): `WalkAction`, `AttackHouseAction`, `World::applyMissionOrder` with `OrderSource::Mission`, save/hash/schema, bump, `data` reader/writer for `walk`, `attackHouse`.
- E4b `content` (~100): resolve group tiles to ids after `populateWorld`, `toSimEvents` conversion, scenario `events` with group refs, scenario test with a timed walk (tick N+1) and `attackHouse` under `fog dynamic`.
- E4c `tools/asset_import` (~120): array table, P7/P8 parse, fail on unmatched `GroupOrder*`; regenerates TPR06, TPR07, TPR08, TSK02, TSK08, TSK19 events.

## Open
- ADR says orders go "through the step-11 apply function"; that function derives the source from the hand's controller. Decide: a mission-source branch in `World` calling `orderGroup*` directly (recommended, simple) versus extending `apply`.
- Remake behaviour not pinned in the notes: what `GroupOrderWalk` does when the group id is -1 or dead, and `GroupOrderAttackHouse` with `HouseAt` = -1 (assumed: no-op, as the design note says skipped); a walk onto an unreachable tile (our `reachableWalkTarget` applies to every source, group_order.cpp:133).
- TSK03 `GiveGroup`+walk and TSK19/TSK08 coverage: out of E4 unless the owner wants a `spawnGroup` action.
- Whether TSK02 (32,86) and TSK08 (104,102) are `.dat` start houses is still the R0b "to verify" item (mission-events.md:157).

## Not mapped (budget)
`scenario_order_table.cpp` parse rows reuse (walk/attackHouse parse at :98 and :329-335) for the scenario `events` group refs; `scenario_build.cpp` id map; `tests/` fixtures for E2 events scenarios; the current `kWorldSaveVersion`.
