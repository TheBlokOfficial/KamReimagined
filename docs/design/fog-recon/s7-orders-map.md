# S7 orders under fog: code map

Pinned to `main` at `4a60493` (clean tree; S6 is merged: `SeenHouse`, `FogState::seenHouses`, ghost drawing exist). Remake's code was read only for the first-storehouse question (section 4).

## 1. Spec rows

- ADR-0029:88 / fog-of-war.md:203 (slice row): "S7 | Orders without probing: attack only known houses, walk and rally on unexplored tiles accepted, unreachable-target search, plans refused on never-explored tiles, first-storehouse exception with the campaign mission check; gates for player and AI sources only, `OrderSource::Mission` exempt | `sim` queries, `game` input | ~200".
- ADR-0029:44-47: "`isExplored(hand, tile)` and `isVisible(hand, tile)` read the hand's own state ...; enemy search, the ranged check, attack on a known house and world sounds use them (attack on a known house also reads the `seenHouses` records and comes with slice S7). The computer player is bound by the same queries, with a mission flag to ignore fog".
- ADR-0029:61-62: "Orders issued with `OrderSource::Mission` bypass the S7 knowledge gates, which bind player and AI sources only; Remake's script orders are not fog-gated."
- fog-of-war.md:61-64: "The same rules in both modes, so no order gives feedback about what the hand has not seen ... 'Hidden' below means not explored in classic and not visible in dynamic; the grey layer is handled by the player view of terrain" (S10/S11, not S7).
- fog-of-war.md:80 (plans): "House, road and field plans can be placed on any explored tile, visible or grey, in both modes ...; only never-explored tiles are refused, looking the same as a terrain refusal. ... Exception: the first storehouse inside the initial revealers (kept unless the mission check drops it)".
- fog-of-war.md:81 (L1): "An attack targets only houses the hand knows (visible, or remembered as last seen); otherwise it is a walk order".
- fog-of-war.md:82 (L2, L3): "On an unexplored tile the walk order is always accepted with arrow and voice; on a grey tile the arrow tests only the believed passability ... (S11); the WalkConnect comparison runs only for a visible target".
- fog-of-war.md:83 (L4): "Accepted on unexplored tiles without the route check; on grey tiles only the believed passability of the target is checked (S11); the route check runs for a visible target".
- fog-of-war.md:84: "Hidden units selectable or attackable | Not selectable, no attack cursor (as Remake)".
- fog-of-war.md:86-87: "These gates apply to player and AI orders only. Orders of mission events are issued with `OrderSource::Mission` and bypass them ... (a scripted attack on a house the AI has not seen still comes)."
- fog-of-war.md:89-94: "At apply, when the target vertex is impassable or lies in another WalkConnect area than the group leader, it is replaced by the nearest passable tile of the leader's area, found by a bounded ring search (a fixed maximum radius) with the tie-break distance, then y, then x. If the search finds nothing the order is dropped. Today's UI never sends such a target (it calls `canGroupWalkTo` first); this rule is new and pinned by a scenario (walk into an unexplored lake). A rally or cut point whose target is unreachable when the recruit leaves skips the walk, as `barracks.cpp:169` does now."
- fog-of-war.md:47-51 (initial revealers): "The discs are also kept per hand as initial revealers: the first storehouse plan may be placed inside them even on a tile that is not visible ... The slice that implements this exception checks the campaign missions whether any needs it, and drops the exception if none does."
- fog-of-war.md:115-148: initial revealers are saved and hashed (only if kept).
- S6 map open question (s6-seen-houses-map.md:93): "Selection, hit test and panels of a ghost ... S7 decides".

## 2. Code (verbatim)

**OrderSource** (`src/sim/include/kr/sim/group.hpp:17-18`) and its gate (`src/sim/src/group_order_gate.cpp:5-17`):
```cpp
    // Who gives a group order (ADR-0009 pkt 7). Player and Ai come from the hand's controller.
    enum class OrderSource : std::uint8_t { Player, Ai, Script, Mission };
...
        switch (source) {
        case OrderSource::Player: return mayLeaveFight && !context.blockPlayerOrders;
        case OrderSource::Ai:
        case OrderSource::Script: return mayLeaveFight;
        case OrderSource::Mission: return true;
```
`orderSourceOf(HandController)` (`group_order_gate.hpp:13`) gives only Player or Ai. `Script` is never constructed in `src` today; `Mission` only at `content/src/original_map.cpp:363` (SEND_GROUP, direct `World::orderGroupWalk` call).

**Command apply** (`src/sim/src/group_order.cpp:390-427`): the gated path is `apply(hand, cmd)` -> `mayOrderGroup` -> the public `orderGroup*` method with `orderSourceOf(m_handControllers[hand])`. Mission code calls the `orderGroup*` methods directly with `OrderSource::Mission`, so the gate belongs inside those methods keyed on `source`, or in `apply`.
```cpp
    void World::apply(std::uint8_t hand, const OrderGroupWalk& command) {
        if (mayOrderGroup(hand, command.group)) {
            static_cast<void>(orderGroupWalk(command.group, command.tile, command.direction,
                                             orderSourceOf(m_handControllers[hand])));
        }
    }
    ...AttackUnit / AttackHouse / Storm identical shape (:415-433)
```
**Walk** (`group_order.cpp:119-135`, `canGroupWalkTo` :137-154):
```cpp
    bool World::orderGroupWalk(EntityId<Group> id, TilePos tile, std::optional<Direction> direction,
                               OrderSource source) {
        Group* group = m_groups.get(id);
        if (group == nullptr || !m_groups.isAlive(id) || !m_terrain.containsVertex(tile.x, tile.y) ||
            (direction && static_cast<std::int32_t>(*direction) >= kDirectionCount)) { return false; }
        ... issueGroupWalk(*group, tile, direction, static_cast<GroupOrderKind>(static_cast<std::uint8_t>(source) + 1));
    bool World::canGroupWalkTo(EntityId<Group> id, TilePos tile) const noexcept {
        ... leader = m_units.get(group->members.front()); passability = passabilityOf(leader->type); from = leader->next;
        if (!m_passability.passable(from.x, from.y, passability) || !m_passability.passable(tile.x, tile.y, passability)) return false;
        return m_passability.walkConnectAt(tile.x, tile.y, passability) == m_passability.walkConnectAt(from.x, from.y, passability);
```
The walk takes a vertex (`containsVertex`, one past the tiles); `canGroupWalkTo` a tile. There is no unreachable-target search yet.

**Attack unit / house** (`group_order.cpp:191-203`, `263-276`): the only checks are alive and `isEnemy`; nothing about fog.
```cpp
        if (group == nullptr || !m_groups.isAlive(id) || victim == nullptr || !m_units.isAlive(target) ||
            isDeadOrDying(*victim) || !isEnemy(*this, group->owner, victim->owner)) { return false; }
...
        if (group == nullptr || !m_groups.isAlive(id) || target == nullptr || !m_houses.isAlive(house) ||
            !isEnemy(*this, group->owner, target->owner)) { return false; }
```
**Rally point** (`src/sim/src/barracks.cpp:82-98`, `:110` apply; recruit walk `:167-172`): `canSetRallyPoint(house, tile)` tests `passable(tile)` and walkConnect of the door neighbours; `:168-171` does `canGroupWalkTo(unit.group, *rallyPoint)` then `orderGroupWalk(..., orderSourceOf(...))`. Cut points: not found in `src` (grep "cut" not done; L4's "cut" may be absent).

**Plans** (`src/sim/src/plan.cpp:206-226` `placeHousePlan`, `:271-284` `addFieldPlan`; apply wrappers `:334-348` take `hand` only, no source). Both call the shared query and fire `PlanRejected` on failure:
```cpp
        if (checkHousePlan(*this, WorldBuildInputs(*this), hand, type, x, y).valid) { id = m_housePlans.create(...); }
        if (id.empty()) { m_events.emplace_back(PlanRejected{...}); return {}; }
...
        if (isFieldKind(kind) && canPlanField(*this, WorldBuildInputs(*this), hand, tile, kind)) {
```
The one existing hook is `BuildQueryInputs::revealed(hand, tile)` (`src/sim/include/kr/sim/build_query.hpp:32`, default `true` at `build_query.cpp:133-135`; `WorldBuildInputs` does not override it). `checkHousePlan` hand pass (`build_query.cpp:185-206`) uses it for house footprint tiles:
```cpp
                bool allowed =
                    inputs.revealed(hand, tile) && !ownOrAlliedPlanAt(world, inputs, hand, tile, false);
```
`canPlanField` (`:213-233`) does NOT call `revealed`; it ends `return groundFits && !ownOrAlliedPlanAt(world, inputs, hand, tile, false);` (the road/field path lacks the hook). `openSite` (`plan.cpp:233-234`) and `build_task.cpp:54` re-run these queries with `WorldBuildInputs`, so overriding `revealed` in `WorldBuildInputs` would also gate the worker's re-check (a plan would vanish if its tile is still unexplored: impossible, plans only exist on explored tiles; explored is sticky). Game uses the same queries for marks and commands: `build_cursor.cpp:73-74` (`checkHousePlan` with `inputs`), `:83` (`canPlanField`), `:89-100` (`placeHouseCommand`), `:109` (`fieldDragCommand`), where `inputs` is `PendingPlans(world)` (`game/pending_view.hpp:42`, a `BuildQueryInputs` over queued commands; check it forwards `revealed`, not read).

**Fog queries** (`src/sim/include/kr/sim/fog.hpp:86-100`, `fog.cpp:101-129`): `isExplored(hand, tile)` (true for hand >= kMaxPlayers, false off map), `isVisible(hand, tile)` (Classic: explored; Dynamic: walks feeders over `m_viewers`), `receivesFrom(hand, other)`, `seenHouses(hand)` span of `SeenHouse{slot, generation, x, y, owner, type, buildState, progress, damage, woodSupply, stoneSupply}` sorted by (slot, generation); `seenHouseOf(id, house)`; private `footprintViewers(houseTypes, type, position)` (any-footprint-tile visible test, used by the memory pass). `world.fog()` gives `const FogState&` to game. Footprint tiles: `sim::houseCells(types.types[type].plan, {x,y})` -> `.tiles[0..count)` (`house_cells.hpp`). Classic keeps no `seenHouses`; there visible = explored, so an explored house is live-known.
`!CLEAR_UP` is applied at `content/src/world_assembly.cpp:474-481` via `world.exploreFog` / `exploreFogAll` (`world.hpp:147-151`) with the comment "The discs are not kept as initial revealers until the first-storehouse rule (S7) needs them."

**Game attack hit test** (`src/game/src/group_attack.cpp:6-21`, whole function):
```cpp
        if (!selection || !selectionHolds(world, *selection) ||
            world.groups().get(selection->group)->owner != hand || !world.fog().isVisible(hand, tile)) {
            return std::nullopt;
        }
        if (isPickableUnit(world, unit) && sim::isEnemy(world, hand, world.units().get(unit)->owner)) {
            return sim::OrderGroupAttackUnit{selection->group, unit};
        }
        const sim::EntityId<sim::House> house = world.houseAt(tile);
        if (!house.empty() && sim::isEnemy(world, hand, world.houses().get(house)->owner)) {
            return sim::OrderGroupAttackHouse{selection->group, house};
        }
```
Callers: `game_input.cpp:955` (cursor `m_overEnemy`) and `:1026-1030` (right-button release issues the command). The unit comes from `session.unitAt(at)` (hit test over the last drawn list, so a hidden unit, never drawn, is never picked; `game_session.cpp:110`, `isPickableUnit` at `unit_pick.cpp:42-47`). The tile gate `isVisible(hand, tile)` is what blocks a ghost today in dynamic mode (grey tile) and, in classic, is a no-op for explored tiles.

**Game house selection** (`game_input.cpp:957-980`): only own houses are selectable; enemy houses are never selected, no panel:
```cpp
        const sim::EntityId<sim::House> house = unit.empty() ? world.houseAt(tile) : sim::EntityId<sim::House>{};
        const sim::House* placed = world.houses().get(house);
        const bool ownHouse = placed != nullptr && placed->owner == m_options.localHand;
        m_overOwnHouse = ownHouse;
        ...   } else if (ownHouse) { selectHouse(house); }
```
So own houses (always live) need no ghost change. Right-click walk press (`game_input.cpp:999-1013`, `group_march.cpp:95-115`) refuses a house-locked tile and uses `canGroupWalkTo`; `GroupMarch::update` :81-88 re-checks `canGroupWalkTo` at release.

**Ghost drawing** (`src/game/src/unit_sprites.cpp:513-562`, S6): ghosts from `filter.seenHouses` where `!footprintVisible(...)`; live enemy houses drawn only where the footprint is visible; `footprintVisible` at :112-122; filter `unit_sprites.hpp:29-42`; built in `game_session.cpp:198-201` (`.seenHouses = m_world.fog().seenHouses(hand)`).

## 3. Design findings

- **One knowledge gate.** Add to `FogState` (it owns `m_seenHouses`, `m_feeders`, `footprintViewers`) a query `bool knowsHouse(std::uint8_t hand, EntityId<House> id, const House* live, const data::HouseTypeTable&) const`: true when `receivesFrom(hand, owner)` (own and allied, live), or any footprint tile of the live house is `isVisible(hand, tile)` (covers classic: explored = visible), or `seenHouses(hand)` holds a record with this slot and generation. Plus `bool knowsUnit` is just `isVisible(hand, unit.next)` (no new code). Everything below calls these two, in `sim`, once each:
  1. `World::orderGroupAttackUnit` and `orderGroupAttackHouse`: when `source` is Player, Ai or Script (all but Mission) and the target is not known, fail. A refused attack in `apply` is silently dropped; the UI shows a walk instead (rule L1) because the game-side hit test never emits the attack for an unknown target. Do not give feedback (no event) from the refusal.
  2. `World::orderGroupWalk`: Mission unchanged; otherwise, for a visible target (`isVisible(group->owner, tile)`) keep today's rule (the UI calls `canGroupWalkTo`); for an unexplored target accept; for a grey target (dynamic) accept too until S11 (do not add the believed-passability check in S7). Then at apply the unreachable-target search (below), which runs for every source incl. Mission? The note says "At apply ... replaced"; it is source-independent (it is a correctness rule, not a gate): apply it for all sources, as Mission SEND_GROUP targets are passable today.
  3. Plans: make `revealed` real. Override `WorldBuildInputs::revealed(hand, tile)` to `world.fog().isExplored(hand, tile)` (explored, not visible: grey is allowed in both modes), and add the missing `inputs.revealed(hand, tile)` check to `canPlanField` (road/field) so all three plan kinds share the hook. `PendingPlans` must forward or inherit it (check `pending_view.hpp/.cpp`). Because `PlaceHousePlan` carries no source, the gate applies to the `apply` path and to every direct `placeHousePlan` caller alike: mission/script placement of plans (if any) would be gated. Check callers of `World::placeHousePlan` / `addFieldPlan` outside `apply` (scenario tests, AI) before wiring: `OrderSource::Mission` exemption needs a flag there, or `revealed` returns true for hands with a mission/ignore-fog flag (the ADR says "a mission flag to ignore fog" for the computer player; no such flag exists in `World` yet: grep found none).
- **Unreachable-target search** (new, sim): `orderGroupWalk` replaces `tile` by `nearestReachable(leader, tile)`: ring search over distance rings 1..R (R a named constant, suggest 8; open), candidates passable for the leader's passability and `walkConnectAt` equal to the leader's area, tie-break by squared distance, then y, then x; none found -> return false. The check "target passable and same area" is exactly `canGroupWalkTo`'s test, so factor one private helper used by both. The vertex-vs-tile mismatch (walk takes a vertex, passability is per tile) must be handled by testing the tile `{x, y}` as `canGroupWalkTo` does and clamping to the map. Pin: scenario "walk into an unexplored lake" (scenario vocabulary for explored/fog header exists from S3).
- **Rally and recruit walk**: `barracks.cpp:168-171` already skips an unreachable rally; the search must not replace it there (the note says the walk is skipped), so the recruit path keeps calling `canGroupWalkTo` before `orderGroupWalk`; the search would otherwise move the rally target. Either call a `bool strict` variant or leave `canGroupWalkTo` first (current code already does; the search only changes the `apply(OrderGroupWalk)` path). `SetRallyPoint`: on an unexplored tile accept without the route check (`canSetRallyPoint(house, tile)` takes no hand; add `fog().isExplored(house.owner, tile)` so unexplored skips the `passable` and `walkConnect` checks; for a visible target keep them; grey = keep them in S7, S11 changes it). Game: `game_input.cpp:1004` already calls `canSetRallyPoint`, so the UI follows.
- **Game ghost hit test** (`attackTargetAt`): drop the unconditional `isVisible(hand, tile)` for houses; unit branch keeps the visible gate (a unit is in the drawn list only when visible). House branch: if `isVisible(hand, tile)` use `world.houseAt(tile)`; else search `world.fog().seenHouses(hand)` for a record whose footprint (`houseCells`) contains `tile` and whose owner is an enemy and return `OrderGroupAttackHouse{group, EntityId<House>{slot, generation}}`. Put the record lookup in `sim` next to the gate (`FogState::seenHouseAt(hand, tile, houseTypes)`), so game and the gate share it, no copy in `game`. Classic: no records; an explored house tile is visible, so the live branch handles it, unexplored gives nothing. Selection (`updateSelection`): enemy houses are not selectable today and the design note lists no enemy-house panel, so no selection change is needed for ghosts; `m_overEnemy` (the attack cursor) comes from `attackTargetAt`, which is the "ghost hit test". State this to the owner: "selection of ghost houses" in the brief reduces to the attack target and cursor.
- **Ghost whose house is gone**: the record outlives the house until its footprint is seen. An attack command with the record's id then fails in `orderGroupAttackHouse` (`target == nullptr`), silently (no feedback leak, but the player hears the order voice from `sound_director.cpp:287-290`, which plays on the issued command, not on success). Accept as is; open question below.
- **New fields.** None in `World`, `House`, `Unit` or saved state for the gates. Only if the exception is kept (it is not, section 4): initial revealers. Open: a per-hand "ignore fog" mission flag does not exist; `OrderSource::Mission` covers orders, but plan commands carry no source, so plans from mission events (if any exist; `mission-events.md` not read) would need it.
- **Not in S7** (S10/S11): the believed-passability check on grey targets, the plan recheck at 10a, the unexplored ring in the view.

## 4. First-storehouse exception: verdict NO (drop it)

- Remake's exception applies only when `NeedToChooseFirstStorehouse` = `fChooseLocation.Allowed and not fChooseLocation.Placed` (`D:\Projekty\kam_remake_ref\src\hands\KM_Hand.pas:2138-2140`), used for plan placement at `KM_Hand.pas:1099` and `:1916`: `(NeedToChooseFirstStorehouseInGame and fFogOfWar.CheckTileInitialRevelation(...)) or (not ... and CheckTileRevelation(...) > 0)`.
- `Allowed` is set only by the mission command `!CHOOSE_LOC` (`KM_MissionScript_Standard.pas:312-317`, command name `KM_MissionScript.pas:99`), written for the random map generator ("RMG", `KM_Hand.pas:1485`, `KM_AI.pas:69`).
- Search of the whole install `D:\Gry\KaM Remake Beta r16397` for `CHOOSE_LOC` in `*.dat`: exactly one file, `MapsMP\Randomly generated map\Randomly generated map.dat`. No campaign mission (all `Campaigns\**\*.dat`, 148 files) contains it. (A scan of other text extensions timed out; `.dat` is the mission script format, confirmed by `!CLEAR_UP` present in `TSK02.dat`.)
- Conclusion: no campaign mission needs it; the first storehouse is chosen only in Remake's random-map mode, outside this project. S7 drops the exception and the initial-revealer storage; the comment at `world_assembly.cpp:475` and the sentences at fog-of-war.md:49-51, :80 and ADR S7 row should be amended when S7 lands.

## 5. Proposed split (production lines estimated, not measured)

- **S7a sim gates (~150 lines):** `FogState::knowsHouse` and `seenHouseAt`; attack unit/house gates; `WorldBuildInputs::revealed` plus the `canPlanField` hook; rally unexplored accept; unreachable-target search with its helper. Visible in game: plans on never-explored tiles refused (cursor marks and commands share the query), walk into an unexplored lake lands on the shore, a hidden enemy house is walked to, not attacked. Scenario tests: plan on unexplored tile refused, lake walk, attack on unseen house refused, Mission attack allowed.
- **S7b game ghost attack (~60 lines):** `attackTargetAt` ghost branch and cursor (`m_overEnemy`). Visible: attack cursor over a ghost and right-click attacks it.
- S7a may exceed the budget only if `PendingPlans` needs changes; then move the plan hook to S7c.

## Open questions

- Ring radius R of the unreachable-target search (suggest 8) and whether it applies to Mission orders (suggest yes, source-independent).
- Plan commands have no `OrderSource` and `World` has no mission ignore-fog flag; are there mission-event plan placements to exempt (`mission-events.md`, not read)?
- Silent failure of an attack on a record of a destroyed house (voice plays, no order): acceptable? Recommendation yes.
- `Script` source: treat as gated like Ai (recommended); it is unused today.
- "Cut points" of L4: no code found; ask whether the design note means the barracks rally only.
