# Fog S10 and S11 mapping: player view, placement queries, plan recheck, grey walk and rally

Pinned to main `647c1fa` (read in the main checkout; the commit hash itself could not be confirmed with git in this slice, no shell was available). S9b (vertex memory) is not on main: its read API is assumed as `World::seenVertex(hand, vertex)` or similar, giving terrain kind and height as the hand believes.

## 1. Spec rows

- ADR-0029 slice table (`docs/decisions/0029-fog-of-war.md:91-92`):
  - S10 "Player view of terrain, placement queries and marks read it | `sim` build queries, `game` input | ~250".
  - S11 "Plan recheck at 10a, worker walk check through the view, grey arrow and rally | `sim` plan and group order, `game` input | ~200".
- Design note slice table (`docs/design/fog-of-war.md:207-208`):
  - S10 "Player view of terrain (S9a): the view function incl. unexplored ring, placement queries and marks read it".
  - S11 "Plan recheck and grey orders (S9b): slot 10a recheck, worker walk check through the view, arrow and rally on grey targets by believed passability".
  - `:211` "S10 and S11 follow S9 because the view reads `seenTiles`".
- The view (`fog-of-war.md:65-75`): "One `sim` function answers 'what does this hand believe is on this tile' for plan marks, command validation of plans and the walk arrow: on a visible tile the live terrain; on an explored-grey tile the `seenTiles` entry if there is one (map object, overlay, field stage and tile lock), else live terrain, which is unchanged by construction because every change under grey is recorded; on an unexplored tile empty ground (no lock, no object, no field) with live heights, so the ring that placement reads around a footprint at the edge of the explored area leaks nothing. UI preview and command apply both call it, so accept and reject match and nothing leaks. Plans are rechecked when they become visible: at slot 10a, after `viewers` is updated, every plan with at least one tile that turned visible for the owner this tick is checked again by the placement query through the view, without the plan itself, and failing plans are removed in plan slot order with `PlanRemoved`. The worker's walk check reads through the view too, so a plan never vanishes while its tile is grey; opening a site stays on live state, because the worker's own sight covers the site."
- L-items (`fog-of-war.md:77-83`):
  - Plans (:79): placeable on any explored tile, visible or grey; never-explored refused, looking like a terrain refusal; on grey the marks and command validation read the view.
  - L2, L3 (:81): "On an unexplored tile the walk order is always accepted with arrow and voice; on a grey tile the arrow tests only the believed passability of the target through the player view (a per-tile view cannot give connectivity); the WalkConnect comparison runs only for a visible target".
  - L4 (:82): rally and cut points "Accepted on unexplored tiles without the route check; on grey tiles only the believed passability of the target is checked through the player view; the route check runs for a visible target".
- Tests named (`fog-of-war.md:190-192`): "an enemy site placed in grey and the own house plan on it accepted; a plan in grey on an enemy road removed on the tick a scout sees it, not before".
- S7 left open for these slices (`docs/design/fog-recon/s7-orders-map.md:128`): "the believed-passability check on grey targets, the plan recheck at 10a, the unexplored ring in the view".

## 2. Verbatim excerpts

### 2.1 Build query inputs (`src/sim/include/kr/sim/build_query.hpp:23-46`)

```cpp
class BuildQueryInputs {
public:
    ...
    [[nodiscard]] virtual std::span<const PlanOnTile> plansAt(TilePos tile) const noexcept;
    [[nodiscard]] virtual bool revealed(std::uint8_t hand, TilePos tile) const noexcept;
};
class WorldBuildInputs : public BuildQueryInputs {   // plansAt -> World::plansAt; revealed -> fog().isExplored
    explicit WorldBuildInputs(const World& world) noexcept : m_world(&world) {}
    ...
};
```
`src/sim/src/build_query.cpp:133-139`: `BuildQueryInputs::revealed` returns true; `WorldBuildInputs::revealed` returns `m_world->fog().isExplored(hand, tile)`.

### 2.2 Live terrain reads inside the query (`src/sim/src/build_query.cpp`)

The whole file reads live `Terrain`/`World`; these are the places a view must replace:

```cpp
:49-61   unlockedAround(terrain, tile): terrain.lockAt(tile) != None -> false; for dy,dx in -1..1:
         footprintLock(terrain.lockAt(tile.x+dx, tile.y+dy)) -> false          // THE RING READ (3x3 around each footprint tile)
:64-74   houseGroundAt: world.fieldAt(tile) || !unlockedAround(...) -> false;
         ground = tileSurroundings(terrain, x, y, HeightScale::Terrain);        // corner kinds, heights, object, overlay, lock, deposit
         object == kNoObject || rules.canBeRemoved(object); slopeBelow(heights, scale, 18); tileRoadable(ground, rules)
:77-86   mineGroundAt: (terrain.mineSiteAt(x,y) & ore) != 0, unlockedAround, tileSurroundings, object removable, slopeBelow(.., 25)
:176-182 terrain pass failure: for each neighbour with footprintLock(terrain.lockAt(next)) -> grid.markFirst(next, Block)   // 2nd ring read: Block marks on neighbours
:195-196 hand pass: allowed = inputs.revealed(hand, tile) && !ownOrAlliedPlanAt(...)
:223-237 canPlanField: tileSurroundings(...); ground.lock != None || rules.allBlocked(object) || overlay == Road || !slopeBelow(25) -> false;
         groundFits = Road ? tileRoadable : (overlay != Dig4 && !world.fieldAt(tile) && tileIsSoil);
         return groundFits && inputs.revealed(hand, tile) && !ownOrAlliedPlanAt(...)
```
`TileSurroundings` (`src/sim/include/kr/sim/passability.hpp:135-146`): `cornerKinds[4]`, `cornerHeights[4]`, `heightScale`, `object`, `overlay`, `lock`, `cropField`, `base`, `deposit`. Built by `tileSurroundings(terrain, x, y, scale)` (`src/sim/src/passability.cpp:202-220`) straight from `Terrain` (kindAt/heightAt at the 4 corners, objectAt, overlayAt, lockAt, tileBaseAt, depositAt). `computePassability(TileSurroundings, rules)` (`passability.hpp:159`) is a pure function of it.

Public entry points (`build_query.hpp:77, 84`): `checkHousePlan(world, inputs, hand, type, x, y)` returns `HousePlanCheck{valid, markers}` (marks over the 4x4 area plus 1-tile ring, grid `kGridEdge = 6`); `canPlanField(world, inputs, hand, tile, kind)`. Both already take `hand`.

### 2.3 The view source on main (S9a)

- `src/sim/include/kr/sim/fog.hpp:56-71` `SeenTile{tile, object, overlay, lock, deposit, fieldKind (kNoField = 255), fieldAge, fieldStubble}`; comment "Heights and corner kinds stay live" (:57).
- `src/sim/include/kr/sim/world.hpp:271-273` `SeenTile seenTile(hand, TilePos) const noexcept` "its remembered look while it has an entry there, else the live one; live for a hand >= kMaxPlayers. Precondition: tile on the map".
- `src/sim/src/world_fields.cpp:147-151`: `remembered != nullptr ? *remembered : liveTile(index)`.
- `fog.hpp:131-136` `seenTiles(hand)`, `seenTileAt(hand, tileIndex)`; `:106-107` `isExplored`, `isVisible` (classic: visible == explored; no memory kept).
- Entries are erased in `FogState::update` (`src/sim/src/fog.cpp:365-373`): `std::erase_if(m_seenTiles[hand], ... isVisible(hand, tile))`. So at 10a the erased entries are exactly the grey tiles that turned visible AND differed from live.

### 2.4 Who calls the query (game and sim)

- `src/game/src/build_cursor.cpp:64-87` `cursorOverlay(world, inputs, hand, mode, houseType, tile, eraseDrag)`: House mode -> `sim::checkHousePlan(world, inputs, hand, houseType, anchor->x, anchor->y)`, one mark per `check.markers()`; field modes -> `sim::canPlanField(...)` -> OkQuad/Block. `:89-100` `placeHouseCommand` and `:102-113` `fieldDragCommand` use the same functions for the commands. This is where cursor validity, marks and the commands agree today (all through `inputs`).
- `inputs` is always `PendingPlans` (`src/game/include/kr/game/pending_view.hpp:49` `class PendingPlans final : public sim::BuildQueryInputs`): ctor `pending_view.cpp:28-45` replays queued commands with `checkHousePlan`/`canPlanField` on itself; `:52-54` `revealed` forwards to `sim::WorldBuildInputs(*m_world).revealed`. Constructed at `game_input.cpp:280, 774, 833, 853`, `match_screen.cpp:448`.
- `game_input.cpp:776-786` drag: `m_dragErase = !sim::canPlanField(world, plans, hand, tile, *kind) && hasOwnPlan(...)`.
- Sim apply, all `WorldBuildInputs(*this)` (live, hand-aware): `plan.cpp:212` (`placeHousePlan`), `:276` (`addFieldPlan`), `:234` (`openSite`), `build_task.cpp:53-54` (field walk check).
- Draw side reading plans on unexplored: `game_session.cpp:293-299` (tablet not drawn on unexplored), `ground_decals.cpp:141-166`.

### 2.5 Plan validation in sim, per tick

Nothing rechecks house plans each tick today. The only recurring check is the field walker, `src/sim/src/build_task.cpp:46-58`:

```cpp
void World::updateBuild(EntityId<Unit> id, Unit& unit) {
    auto* task = std::get_if<BuildTask>(&unit.task);
    // F6 (WalkShouldAbandon): every tick of the walk to a field plan, the plan must still be one P9
    // accepts, ignoring the plan itself; else the plan goes and the builder with it.
    if (task != nullptr && task->phase == BuildPhase::Walk && task->kind != PlanKind::House &&
        m_fieldPlans.isAlive(task->fieldPlan)) {
        const FieldPlan plan = *m_fieldPlans.get(task->fieldPlan);
        const PlansWithout inputs(*this, plan.tile, {.kind = plan.kind, .hand = plan.hand});
        if (!canPlanField(*this, inputs, plan.hand, plan.tile, plan.kind)) {
            static_cast<void>(removeFieldPlan(plan.hand, plan.tile));
            return;
        }
    }
```
`PlansWithout` (`build_task.cpp:21-42`) derives `WorldBuildInputs` and hides one plan entry on a tile. This is the live-state leak S11 names: a field plan on a grey tile that changed live vanishes while the walker approaches. If `canPlanField` reads the view of `hand`, this check goes through the view without any change in `build_task.cpp`.

House plan, at arrival (`plan.cpp:228-254`, `openSite`):

```cpp
// P5 again, without the plan's own keys blocking its tiles.
forEachHousePlanKey(planId.slot, plan, [&](PlanKey key) { unindexPlan(key); });
const bool holds = checkHousePlan(*this, WorldBuildInputs(*this), plan.hand, plan.type, plan.x, plan.y).valid;
... if (!holds) { re-index the keys; removeHousePlan(plan.hand, entrance) }  // PlanRemoved
```
Removal functions: `removeHousePlan(hand, tile)` `plan.cpp:289-311` (releases builder via `releasePlanBuilder`, unindexes, `kill`, `--wip`, emits `PlanRemoved{hand, kind House, x, y, type}`); `removeFieldPlan` `:313-332`. Plans live in `m_housePlans`, `m_fieldPlans` (pools, slot order); index keys `m_planKeys` (`forEachHousePlanKey`, `indexPlan`, `unindexPlan`).

Tick order (`src/sim/src/world.cpp:964-1019`): units/houses/schools/projectiles, then `updateFog()` (10a, :990), then commands apply (`apply(hand, PlaceHousePlan)` etc., :993-1004), then `m_lastTerrainDirty`, `sweepUnits`, passability update. `World::updateFog()` (`world.cpp:854-856`) just calls `m_fog.update(...)`. A recheck goes right after `updateFog()` at :990, before the commands.

### 2.6 Walk arrow, walk order, rally

Right-button march (`src/game/src/group_march.cpp`):

```cpp
:81-87  release: if (world.canGroupWalkTo(m_group, m_target)) order = sim::OrderGroupWalk{m_group, m_target, m_direction};
:104-115 start(): enemy unit -> return; 
        // A target off the map has no lock; canGroupWalkTo rejects it below.
        if (terrain.containsTile(press.target) && terrain.lockAt(press.target) == sim::TileLock::House) return;   // live lock read
        if (!world.canGroupWalkTo(selection->group, press.target)) return;                                     // no arrow
```
Both reads are live and not fog-aware on main (grep: `canGroupWalkTo` in `src/game` appears only here), so the arrow on an unexplored or grey tile still tells the player the live passability and reachability.

Sim (`src/sim/src/group_order.cpp:121-194`):
- `orderGroupWalk` (:121-141): rejects non-vertex targets, calls `reachableWalkTarget(group, tile)` (live ring search radius 16 via `leaderReaches`), issues the walk. No fog gate on the target.
- `canGroupWalkTo` (:187-194): alive, on map, `leaderReaches(*leader, tile)`; `leaderReaches` (:176-185): leader's next tile and target passable for `passabilityOf(leader.type)` and `walkConnectAt` equal. Header `world.hpp:561-566`.

Rally (`src/sim/src/barracks.cpp`):

```cpp
:82-105 canSetRallyPoint(house, tile): Done barracks, tile on map;
        // No route check on an unexplored tile ...
        if (!m_fog.isExplored(house.owner, tile)) return true;
        if (!m_passability.passable(tile, Walk)) return false;                 // live, also for a grey tile
        door-neighbour walkConnectAt == target area (X2: below the door, beside it)
:174-179 recruit leaves: if (barracks rallyPoint && canGroupWalkTo(unit.group, *rallyPoint)) orderGroupWalk(...)   // unreachable: skipped
```
Game: `game_input.cpp:1002-1008` a selected own barracks takes the right-press: `canSetRallyPoint(m_house, tile)` ? `enqueue(SetRallyPoint)` : `raiseSound(kSoundCantPlace)`. No cut points exist in `src` (S7 map, :70).

Believed passability building blocks: `computePassability(TileSurroundings, rules)` and `m_passability.passable(...)` (live cache).

## 3. Design findings

**One shared mechanism, inside the query.** `checkHousePlan` and `canPlanField` already take `hand`, and every caller (cursor, `PendingPlans`, `apply`, `openSite`, F6 walker) goes through them. So the view is read inside `build_query.cpp` through hand-aware helpers, not threaded through callers:

- `World::playerTile(hand, tile)` (sim; ~25 lines): unexplored -> a `SeenTile` with object none, overlay none, lock none, no field, deposit none; explored (visible or grey) -> `seenTile(hand, tile)`. Classic mode: `seenTile` is live, unexplored empty, so the same code serves both modes. A hand >= kMaxPlayers stays live (the existing `seenTile` contract).
- `playerSurroundings(world, hand, tile)` next to `tileSurroundings`: corner kinds and heights from the live terrain until S9b (then from S9b's vertex view, which per the spec is "live heights" on unexplored and remembered on grey), the rest from `playerTile`. Result is a plain `TileSurroundings`, so `slopeBelow`, `tileRoadable`, `tileIsSoil`, `computePassability` work unchanged.
- In `build_query.cpp` the replacements are mechanical: `unlockedAround` reads `playerTile(...).lock` (this is the ring read, :49-61, and the neighbour Block marks at :176-182); `world.fieldAt(tile)` becomes `playerTile.fieldKind != SeenTile::kNoField`; `tileSurroundings(terrain,...)` at :69, :82, :223 becomes `playerSurroundings(world, hand, ...)`. `houseGroundAt` and `mineGroundAt` get a `hand` parameter. `mineSiteAt` (:79) is a terrain bit not in `SeenTile`; it stays live, which is only exact until stone mining or terrain edits change it (S9b territory: confirm it is derived from the vertex kinds S9b remembers; otherwise open question 3).
- Cost: the ring read is up to 9 tiles x 16 footprint tiles of `seenTileAt` binary searches per cursor move; `seenTiles` is sparse and usually empty, so skip when `fog().seenTiles(hand)` is empty and the tile is explored (fast path = live).

**Opening a site stays live.** The note says `openSite` uses live state. With the view inside the query, `openSite` must not use it: its builder (sight 4) stands on the entrance tile but the 1-tile ring on the far rows can be at distance 5 and grey. Smallest change: `WorldBuildInputs` gets a constructor flag (or a sibling `LiveBuildInputs`) that selects live reads; `BuildQueryInputs` gains one virtual `bool live() const` (default false) consulted by the helpers. `openSite` (`plan.cpp:234`) passes the live inputs; the F6 walker and all else use the view. `PendingPlans` stays on the view. This also needs `revealed` to stay as is.

**S11 worker walk check is free after S10.** F6 (`build_task.cpp:50-58`) calls `canPlanField(hand = plan.hand)`: once `canPlanField` reads the view, a grey tile that changed live no longer removes the plan, and a visible one is live. No edit in `build_task.cpp`, only the test. The S11 row's "worker walk check" is then verification, not code; say so when briefing.

**Plan recheck at 10a.** The set to recheck is small and cheap:
- A plan can only disagree with the view-based check when a view entry of one of its tiles changed. An entry exists only where live differs from the hand's memory, and `FogState::update` erases it exactly when the tile turns visible (`fog.cpp:365-373`). So `update` can collect the erased entries' tiles per hand into a sorted, per-tick scratch vector (not saved, not hashed; cleared at each `update`), e.g. `FogState::turnedVisible(hand)`. A tile that turns visible without an entry already matched live, so skipping it equals the spec's "at least one tile that turned visible" check.
- A tile going unexplored -> visible changes the ring read (a lock hidden by the "empty" view appears). The spec talks of plan tiles; the ring belongs to the plan's check (`checkHousePlan` marks it). Recommendation: for house plans also test the ring (3x3 around footprint tiles, i.e. the 6x6 grid); for that the unexplored -> explored transition must be in the changed set too (the sticky `explored` plane compare). Open question 1.
- After `updateFog()` (`world.cpp:990`) a new `recheckPlans()` loops `m_housePlans.forEachAlive` then `m_fieldPlans` in slot order (spec: "plan slot order"), skips plans whose hand has no turned-visible tile in the footprint, unindexes the plan's own keys (as `openSite` does, `plan.cpp:232`) or uses a `PlansWithout` for fields, runs `checkHousePlan(...).valid` / `canPlanField` through the view, re-indexes, and on failure calls `removeHousePlan` / `removeFieldPlan` (events `PlanRemoved`, builder released by `releasePlanBuilder`). The unindex/check/reindex sequence duplicates `openSite`; extract one `World::houseHolds(planId)` used by both (the duplicate-sequence rule in the contract).
- Remembered tile differs from live, what 10a does: for a tile that turned visible the entry was just erased, so the view is now live. The plan, validated earlier against the remembered look (for instance an enemy road or site on a grey tile read as empty, or a tree felled in grey read as standing), is checked again against live. If the live look refuses it (enemy road appeared, a house lock, a crop), the plan is removed with `PlanRemoved` the tick the scout sees it, not before; if live accepts (tree gone, road gone), the plan stays and nothing is said. Plans of other hands are not rechecked for this hand (a hand's view only matters for its own plans). The builder walking to a removed plan is released (`removeHousePlan` -> `releasePlanBuilder`).
- Ordering hazard: rechecked plans are removed before this tick's commands apply, so a queued `PlaceHousePlan` for the same spot sees the removal. Events: `PlanRemoved` is the only visible change; the UI already handles it (the order voice or message for a removed plan: not checked).
- Determinism: `turnedVisible` derived from erased entries in ascending hand then tile order; plan loop in slot order; no hashed-container iteration.
- Save/load: a plan placed on grey, saved, loaded, then seen: the entry survives (`seenTiles` is saved, ADR) so the recheck acts the same; the per-tick turned-visible scratch need not be saved, since a load restarts at tick boundaries after `update`.

**Grey and unexplored walk, S11 game input.**
- New sim query next to `canGroupWalkTo`, name for the implementer (e.g. `World::canOrderWalk(group, tile)`): owner hand = `group->owner`. Unexplored -> true for any on-map tile; visible -> `canGroupWalkTo`; grey -> believed passability only: `computePassability(playerSurroundings(...), rules)` has the leader's passability bit (walk, or the group's type), plus `containsTile`. The `GroupMarch` calls (`group_march.cpp:83, 113`) switch to it.
- The house-lock refusal at `group_march.cpp:109-110` reads live `lockAt`: it must read `playerTile(hand, tile).lock` (a house hidden in the dark blocks the arrow today).
- `orderGroupWalk` is untouched: `reachableWalkTarget` already replaces an unreachable target by the nearest reachable tile (live, silent, radius 16); a grey believed-passable but live-unreachable target ends on the shore.
- Rally: `canSetRallyPoint` adds a grey branch: when explored but not visible, return `believedPassable(tile)` and skip the door-neighbour area test. Visible keeps the route check. `joinGroupOnExit` (`barracks.cpp:175`) keeps the strict live `canGroupWalkTo` (skips an unreachable point).
- Sounds: `sound_director.cpp:287-290` (order voice on issued command) is not changed.
- Classic mode: visible == explored, so the grey branches never run, and unexplored behaves as S7.

**Other leaks seen on the way (inside the brief's scope, no extra slice).** `game_input.cpp:954-955` attack cursor and `attackTargetAt` are S7; `ground_decals.cpp` and `game_session.cpp:293` read `explored` only; marks for field/road plans of the own hand are drawn from live plans, fine.

### Open questions

1. Ring in the 10a recheck: footprint tiles only (as the spec text) or the whole 6x6 grid, including unexplored -> explored transitions? Recommendation: whole grid for house plans, because the placement query reads it and the view of an unexplored ring is "empty"; field and road plans have no ring.
2. `openSite` on live: via a `live` flag on the inputs (recommended, 3 lines) or by a separate overload.
3. `mineSiteAt` and terrain-kind reads depend on what S9b exposes (corner kinds plus heights, per spec). If S9b gives only height and kind per vertex, `mineSiteAt` and `tileBaseAt` (via `tileSurroundings.base`) remain live; acceptable only if mining changes cannot flip them. Decide when S9b merges; S10 could take the S9b vertex API behind a single `playerSurroundings` function so only that function changes.
4. Believed passability for the grey arrow: the whole `computePassability` on `playerSurroundings` (needs vertex memory, hence S9b) or only object/lock/overlay (S9a)? Recommendation: `computePassability` on `playerSurroundings`, which uses S9b's corners once they land and live corners before.
5. Mission-source orders (`OrderSource::Mission`) bypass fog gates (design :85); the arrow is UI only, so no source issue. Plans carry no source: the view applies to all hands' plans, including AI and scripts (S7 map :127). Confirm no mission command places plans through the fogged path.

## 4. Proposed slices (production lines estimated, not measured)

| Slice | Content | Visible in game | Lines |
|---|---|---|---|
| S10a | `World::playerTile` and `playerSurroundings` (live corners until S9b); `build_query.cpp` reads them (lock ring, field, surroundings), hand param on `houseGroundAt`/`mineGroundAt`; `live` flag and `openSite` live; marks and commands share it through the existing callers; F6 walker through the view comes with it. Scenarios: own plan accepted on a grey enemy site, refused on a visible one; plan on grey where live changed survives while the worker walks | house cursor marks and plan placement on grey tiles show the remembered ground, not live | ~120 |
| S10b | S9b vertex view into `playerSurroundings` (slope, kind) when S9b is on main; scenario: flattened site in grey | the cursor's slope marks on grey tiles follow the remembered heights | ~40 (can be merged into S10a if S9b lands first) |
| S11a | `FogState::turnedVisible`, `World::recheckPlans()` after `updateFog()`, `houseHolds` extracted from `openSite`; scenarios: plan on a grey enemy road removed on the scout's tick, not before; plan survives when live accepts; save/load before the sighting | a plan disappears when its remembered ground is seen to be blocked | ~110 |
| S11b | `canOrderWalk`, the `group_march.cpp` lock read through the view, grey branch of `canSetRallyPoint`; scenarios: walk and rally onto unexplored and grey targets | arrow and rally on dark and grey ground behave by what the player knows | ~80 |

S10a and S11b are independent; S11a needs S10a (the recheck uses the view). Suggested order S10a, S11a, S11b, S10b with S9b.
