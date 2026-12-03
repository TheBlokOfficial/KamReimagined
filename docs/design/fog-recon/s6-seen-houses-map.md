# S6 seenHouses: code map

Pinned to `main` at `3a98c59` (clean tree). Fog is per hand with directed `Ally` sharing. Remake's code was not read.

## Spec rows for S6

- ADR-0029:85: "S6 | `seenHouses`, enemy houses drawn as last seen | `sim` fog, `game` draw | ~250". fog-of-war.md:200: "S6 | `seenHouses`: last-seen enemy houses, drawn as ghosts | `sim` fog, `game` draw | ~250"; :208 "S6 precedes S7 because "known house" needs the memory".
- ADR:33-34 (Memories): "`seenHouses` holds the last-seen record of each enemy house."
- ADR:48-50 (Save): "`explored`, the source table, the memories and the initial revealers are saved and hashed. ... World save version 82."
- ADR:68-70: "`seenHouses` and `seenTiles` are not in `FogState` yet: they come with slices S6 and S9."
- ADR:72-73 (Render): "enemy units outside visible tiles are hidden, houses and objects come from the memories."
- fog-of-war.md:23-26: "enemy units are not drawn, nor are their projectiles, group flags, corpses and house fire (hidden like units); enemy houses are drawn as last seen (stage, damage, still standing even if destroyed meanwhile) until the tile is seen again;"
- fog-of-war.md:28: "Own and allied units and houses are always drawn live."
- fog-of-war.md:43-45: "Own houses are always drawn live, greyed on grey tiles like plans; last-seen memories are for other hands' houses only. Allies share both layers (Remake `ShareFOW`, default on); sharing is directed: hand Y receives hand X's reveals iff `alliance(X, Y)` is `Ally`".
- fog-of-war.md:81 (L1): "An attack targets only houses the hand knows (visible, or remembered as last seen); otherwise it is a walk order" (S7, not S6).
- fog-of-war.md:108-109: "Alliance changes during a match are not supported until a trigger needs them (then a merge: OR of `explored`, sum of `viewers`, memories by a seen tick added at that point)."
- fog-of-war.md:118-120 (State): "`seenHouses`: the last-seen record of each enemy house the hand has seen (id, type, position, stage, damage step, alive), ordered by house id, refreshed while any footprint tile is visible and otherwise left as last seen (entity ids carry a generation, so a record cannot name a newer house in a reused slot);"
- fog-of-war.md:129: "In classic mode `viewers`, the source table and the memories are not kept: visible is defined as explored."
- fog-of-war.md:131-135 (Update): slot 10a; commands at step 11 (`DemolishHouse`, `RemoveHousePlan`) "take effect on the plane at 10a of the next tick, identically in a live run and after a load."
- fog-of-war.md:146-148 (Save and hash): "`explored`, the source table, `seenHouses`, `seenTiles` and the initial revealers are saved and hashed ... A world save version bump (now 82)."
- fog-of-war.md:153: "`sim` exposes `isExplored`, `isVisible` and the memories, all read-only and read from the hand's own state."
- fog-of-war.md:171-174: "Houses are drawn under the fog like ground ... `WorldDrawFilter::visibleTiles` (`game_session.cpp:174`) hides units; houses and objects outside visible tiles are drawn from the memories."
- fog-of-war.md:183: test "a house destroyed in grey stays in the memory until seen".

## Code

**FogState and its per-hand data** (`src/sim/include/kr/sim/fog.hpp:40-119`; members :104-118):
```cpp
        std::int32_t m_width = 0;
        std::int32_t m_height = 0;
        FogMode m_mode = FogMode::Classic;
        std::array<std::vector<std::uint8_t>, kMaxPlayers> m_explored;  // per hand, a bit per tile; empty = none
        std::vector<FogSource> m_unitSources;  // by ascending slot
        std::vector<FogSource> m_houseSources; // by ascending slot
        // Derived, never saved or hashed.
        std::array<std::vector<std::uint16_t>, kMaxPlayers> m_viewers; // per hand, dynamic only; empty = none
        FogReceivers m_receivers{};
        std::array<std::uint32_t, kMaxPlayers> m_feeders{};   // itself and the hands it receives from
```
`FogSource` (:20-30) is slot, generation, x, y, hand, houseType, radius. `update(units, houses, definitions, houseTypes, receivers)` :50; `start(mode)` :46 (`fog.cpp:48-58` clears planes and both source tables).

**Slot 10a** (`src/sim/src/world.cpp:985-986`, in the tick after `updateProjectiles()`, before the sorted command apply; `World::updateFog` :854-856 calls `m_fog.update(m_units, m_houses, ...)`; `startFog` :849 also calls it once). Inside `FogState::update` (`fog.cpp:263-300`) the unit diff and then the house diff run; viewers are final after them, so a memory pass goes at the end of `update` (after `fog.cpp:299`, before :300):
```cpp
        diff(m_houseSources, houses, true, houseTypes, [&](EntityId<House> id, const House& house) -> std::optional<FogSource> {
                 if (house.owner >= kMaxPlayers || house.type >= houseTypes.types.size() || house.buildState != BuildState::Done) return std::nullopt;
                 ... (assigned worker inside) ...
                 return FogSource{id.slot, id.generation, house.x, house.y, house.owner, house.type, radius};
             });
    }
```
Visibility query `fog.cpp:91-107`: Classic returns `isExplored`; Dynamic walks `m_feeders[hand]` over `m_viewers`. Footprint cells: `houseCells(houseTypes.types[type].plan, {x,y})` -> `.tiles[0..count)` (`house_cells.hpp`, used `fog.cpp:129-131`).

**Save, load, hash** (`fog.cpp:344-398`). `visitSources` writes `ar.count(count, kMaxSources)` and per row fields with `ar.check` (slot ascending, generation != 0, hand < kMaxPlayers). `FogState::visit` (:376-393):
```cpp
        ar.marker("fog");
        ar.value(self.m_mode);
        ... for (auto& plane : self.m_explored) { ar.bytes(plane, kMaxTiles / 8); ... }
        visitSources(ar, self.m_unitSources);
        visitSources(ar, self.m_houseSources);
```
Instantiated for Save/Load/Hash/Schema (:395-398), so hash and the schema fingerprint follow a new member automatically; the SchemaArchive branch visits a default-constructed sample row. World side: `world_save.cpp:443-448` (after houses and units: `FogState::visit(ar, self.m_fog); ar.check(self.m_fog.houseTypesBelow(...))`); version `world_save.hpp:20: kWorldSaveVersion = 82`; also hashed into the rules fingerprint (`content/src/save_file.cpp:234`). `world.cpp:170` calls `rebuildViewers` after load; `world.cpp:1034` debug check `viewersMatchSources` every `kOccupancyCheckInterval`.

**House data a record needs** (`src/sim/include/kr/sim/house.hpp:98-135`): `type` u8, `owner` u8, `x`,`y` i32 (anchor, bottom-right plan tile), `damage` i32 (:104), `buildState` {Fenced, Wood, Stone, Done} (:66,:128), `progress` i32, 50 per ware (:129), `wareIn[0]`/`wareIn[1]` are a site's delivered timber/stone (draw uses them), `workState`, `workAnimStart`, `wareIn/wareOut`, `beastAge`, `stock`, `marketOut`. Id: `EntityId<House>{slot, generation}`. Destruction: `world.hpp:637-639` "a living house disappears at once ... HouseDestroyed is reported and the slot is freed at the end of the tick"; so at the next 10a the house is no longer in `world.houses()`.

**Game layer: today's hiding** (`src/game/src/unit_sprites.cpp:470-476`, in `buildWorldDrawList`, houses taken per owner by `OwnerRun` over the live pool incl. dying):
```cpp
        const auto addHouses = [&](std::uint32_t owner) {
            houses.take(owner, [&](std::uint32_t slot) {
                const sim::House& house = *world.houses().get(world.houses().idAt(slot));
                if (house.owner != filter.ownHand && !isVisible(filter, context.view, {house.x, house.y})) {
                    return;
                }
```
`isVisible(filter, view, tile)` :100-108 (empty `visibleTiles` = all visible). Only the anchor tile is tested, not the footprint. Filter: `unit_sprites.hpp:29-40` (`unitClip`, `visibleTiles`, `ownHand`), built in `game_session.cpp:189-191` from `m_fog` (`FogBuffers`, `fog_texture.hpp`, filled by `buildFogVertices` at `game_session.cpp:145`; `exploredTiles` and `visibleTiles` per tile, `fog_texture.cpp:14-26`). Allies are not special-cased there today (only `ownHand`).

**How the render gets house state** (`unit_sprites.cpp:477-518`). Site (`buildState != Done`): `render::houseBuildSteps(progress, cost.wood, cost.stone)` plus `economy[type].cost` -> `HouseDrawItem{type, owner, x, y, build, woodStep, stoneStep, woodSupply=wareIn[0], stoneSupply=wareIn[1]}`. Done house: `sim::houseAnimation(world, house)` (state, work, step from `workAnimStart`; `house_animation.hpp:29`), `wareIn`, `wareOut`, `beastAge`, `item.fire = render::houseFireLevel(house.damage, unitDefinitions().houseMaxHealth[type])`, market ware = max of `stock + marketOut`. `HouseDrawItem` is `src/render/include/kr/render/world_sprite_layer.hpp:28-51` (fire 0..8, :50; `houseFireLevel` :55-65). The render takes only `HouseDrawItem`; it never reads `World`.

## Design findings

- **Hook.** Add `updateSeenHouses(houses, houseTypes)` at the end of `FogState::update` (dynamic only; classic keeps nothing, matching fog-of-war.md:129 and the classic gates). `m_seenHouses`: `std::array<std::vector<SeenHouse>, kMaxPlayers>`, ordered by slot, cleared in `start`. One pass: for each alive house, for each hand with fog state (non-empty explored plane) whose `m_feeders` mask does not contain the owner: if any footprint tile (`houseCells`) is visible for the hand, upsert the record (replace a stale record of the same slot with an older generation). Then for each record whose footprint is visible and whose id is not alive in the pool (`houses.get(id) == nullptr`), erase it. Both rules are exact at 10a: a destroyed house vanishes from the pool before the next 10a, an unseen one keeps its record.
- **Minimal record.** slot, generation, owner, type, x, y, buildState, progress (i32), damage (i32), woodSupply and stoneSupply (u8 from `wareIn[0..1]`, sites only). Fire level and build steps are derived at draw time from the shared helpers. The ADR's "alive" field is not needed with erase-on-seen (drop it, or amend the ADR); "damage step" can be stored as raw `damage` since max health is in the definitions.
- **Reuse.** Do not add per-kind code: factor the site and done-house branches of `addHouses` (`unit_sprites.cpp:477-518`) into one builder over a small struct (type, owner, x, y, buildState, progress, damage, supplies) so the live `House` and a `SeenHouse` feed the same code; the ghost uses no animation (state `Empty`, no ware piles, no market ware). This keeps a single `HouseDrawItem` path.
- **Draw.** Add a `seenHouses` span (for the local hand) to `WorldDrawFilter`; in `addHouses` an enemy house is drawn live only when visible, never from the pool when not; ghosts are emitted from the records instead (including those whose house is gone from the pool). Own and allied houses stay live. Visibility of a live house should test the footprint like the memory pass (today only the anchor). Draw order inside an owner run is slot order; ghosts must merge by slot (the sprites are sorted after, ADR-0008 pt 5, so only ties matter; not verified).
- **Save.** New section in `FogState::visit` after the source tables, with a count cap, per-record checks (generation != 0, owner < kMaxPlayers, slot ascending, buildState <= Done, damage >= 0); hash and schema fingerprint follow. `kWorldSaveVersion` 82 -> 83 (the ADR's "82" already is the current value, so the ADR/doc text "now 82" should read 83 once S6 lands). A load check that a Done record's type is below `houseTypes.types.size()` extends `houseTypesBelow`.
- **ADR conflicts.** (1) "alive" field (above). (2) fog-of-war.md:23 hides "house fire" on grey while :24-25 shows last-seen "damage"; damage is only visible as fire, so the two lines clash. (3) ADR:44-46 lists "attack on a known house" among the S4 gates, but it needs S6's records (S7).
- **Classic.** No memories; enemy houses on explored tiles are drawn live as today (visible = explored), so S6 changes nothing in classic.

## Open questions

- Should a ghost show fire for its remembered damage (frozen, not animated) or none? Recommendation: frozen last-seen fire level, since damage is only expressed as fire; amend the line about hidden fire to mean "no live changes".
- Houses on tiles only explored, never visible (mission `!CLEAR_UP`, ally-shared explore): recorded? Recommendation: only on visibility, as the ADR's "has seen"; such houses are not drawn at all (as today).
- Houses of a hand that is not an ally but is `Enemy`-neutral (kNatureOwner or unrelated): memory rule by "owner not in feeders" (not by `Enemy`). Recommendation: not-in-feeders, so ally-of-ally rules follow the existing directed sharing.
- Selection, hit test and panels of a ghost (click on a remembered house) and the minimap: not examined; S7 decides (grep for house hit tests in `game` not done).
- Cost: hands x houses x footprint tiles every tick; fine for current sizes (not measured); skip hands with no visible-change if profiling asks.
