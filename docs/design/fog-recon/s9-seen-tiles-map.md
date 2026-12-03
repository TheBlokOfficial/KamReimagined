# S9 seenTiles: code map

Pinned to `08eaef6` (branch feat/sim-fog-s7-orders, contains S7, unmerged), read in the worktree `.claude/worktrees/agent-a99a475709a0da489`. Paths below are relative to it. Remake's code was not read. Analogous slice: [s6-seen-houses-map.md](s6-seen-houses-map.md).

## 1. Spec rows

- ADR-0029:33-36: "`seenTiles` is a sparse diff of the last-seen map object, overlay, field stage and tile lock, written by one `World` hook from the terrain setters (`setTileObject`, `setTileOverlay`, `setTileLock`) and the field registry, when the tile is explored, not visible and has no entry yet; no entry means "as live"."
- ADR-0029:49-51 (Save): "`explored`, the source table, the memories and the initial revealers are saved and hashed. ... World save version 83." ADR:70-72: "`seenTiles` comes with slice S9."
- ADR-0029:74-76 (Render): "houses and objects come from the memories. Animation is per vertex in the view, never in `sim`."
- ADR-0029:90: "S9 | `seenTiles` and its setter hook, drawn from the memory | `sim` fog, `game` draw | ~250".
- fog-of-war.md:123-128 (State): "`seenTiles`: a sparse diff memory, an ordered map tile to the last-seen map object, overlay (road/field byte), field stage and tile lock. Written by one `World` hook called from the terrain setters (`setTileObject`, `setTileOverlay`, `setTileLock`) and from the field registry set and remove, not at dirty-rect growth (locks and tree stages that keep passability do not touch the dirty rect). It writes only when the tile is explored, not visible for the hand and has no entry yet; the entry is erased when the tile turns visible. No entry means "as live", which is exact because every change under grey is recorded. Size follows the changes made in grey areas, not the map."
- fog-of-war.md:148-153 (Save and hash): "`explored`, the source table, `seenHouses`, `seenTiles` and the initial revealers are saved and hashed ... A world save version bump (now 83)."
- fog-of-war.md:26: "map objects, roads and fields are drawn as last seen (a felled forest stays standing until seen again)."
- fog-of-war.md:28-29: "Terrain heights are drawn live (a site flattened in grey shows; a small leak, accepted)." This contradicts the S9 row (below, open question 1).
- fog-of-war.md:31-33: "The grey tile shows its last-seen state once the terrain memory (S9, `seenTiles`) lands; until then grey tiles show live state."
- fog-of-war.md:66-71 (S10, not S9): the player view of terrain reads `seenTiles` (object, overlay, field stage, tile lock) on grey tiles. S9 only adds the memory and the draw.
- fog-of-war.md:175-176: "`WorldDrawFilter::visibleTiles` hides units; houses and objects outside visible tiles are drawn from the memories."
- fog-of-war.md:205 (S9 row): "`seenTiles`: sparse last-seen object, overlay, field stage, lock, terrain type and vertex heights (stone mining changes the terrain itself), the setter and field registry hook, drawn from the memory; terrain transitions are computed from the player's view (visible live, grey remembered), so a remembered tile next to a newly seen one blends instead of a hard edge (owner, session 145) | `sim` fog, `game` draw | ~250".
- fog-of-war.md:206-210: S10 (view function, placement queries) and S11 (plan recheck, grey orders) follow S9 "because the view reads `seenTiles`".
- fog-of-war.md:183-191 (tests): scenario files; no S9-specific case listed (inference: add "a tree felled in grey stays in the memory until seen", "a road laid in grey").
- Rows of other slices that S9 must not take: ADR/fog-of-war "Orders under fog", "Plans rechecked at 10a", placement queries through the view (S10, S11).

## 2. Code excerpts

**Tick order** (`src/sim/src/world.cpp:964-1012`, trimmed). Terrain changes by trees, fields, units, houses (lines 974-984) come before 10a; commands (steps after 989) come after 10a; so the setter hook reads the planes of the previous 10a for the first group and of this tick for the second.
```cpp
        updateFallingTrees(dirty);
        growTrees(dirty);
        growFields(dirty);
        updateGroups();
        updateUnits();
        updateHouses();
        updateSchools();
        updateProjectiles();
        // Step 10a (ADR-0029): after every move and death of the tick, before the commands.
        updateFog();
        ... std::visit(... apply(hand, c) / apply(c, dirty) ...)   // commands
        m_lastTerrainDirty = dirty;
        sweepUnits();
        if (!dirty.empty()) { m_passability.update(...); markLogisticsDirty(); }
        m_tickDirty = {};
```

**FogState** (`src/sim/include/kr/sim/fog.hpp:63-171`, members and the seenHouses accessors that S9 mirrors):
```cpp
        [[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
        [[nodiscard]] bool isVisible(std::uint8_t hand, TilePos tile) const noexcept;
        [[nodiscard]] bool receivesFrom(std::uint8_t hand, std::uint8_t other) const noexcept { ... }
        [[nodiscard]] std::span<const SeenHouse> seenHouses(std::uint8_t hand) const noexcept {
            return hand < kMaxPlayers ? std::span<const SeenHouse>(m_seenHouses[hand])
                                      : std::span<const SeenHouse>();
        }
    ...
        void updateSeenHouses(const Pool<House>& houses, const data::HouseTypeTable& houseTypes);
        std::int32_t m_width = 0;
        std::int32_t m_height = 0;
        FogMode m_mode = FogMode::Classic;
        std::array<std::vector<std::uint8_t>, kMaxPlayers> m_explored;  // per hand, a bit per tile; empty = none
        std::vector<FogSource> m_unitSources;  // by ascending slot
        std::vector<FogSource> m_houseSources; // by ascending slot
        std::array<std::vector<SeenHouse>, kMaxPlayers> m_seenHouses; // per hand, dynamic only
        // Derived, never saved or hashed.
        std::array<std::vector<std::uint16_t>, kMaxPlayers> m_viewers; // per hand, dynamic only; empty = none
        // Per tile, bit H set iff m_viewers[H] > 0 there: a footprint test reads one plane, not one per hand.
        std::vector<std::uint32_t> m_viewerHands;
        FogReceivers m_receivers{};
        // Per hand, itself and the hands it receives from, so a read walks a mask, not the alliance rows.
        std::array<std::uint32_t, kMaxPlayers> m_feeders{};
```
`kMaxPlayers = 27` (`house.hpp:18`), `kMaxSources = 1U << 20` (`fog.cpp:17`), `kMaxTiles = kMaxEdge^2` with `kMaxEdge = 1024` (`terrain.hpp:164`, `fog.cpp:16`).

**Per-hand clearing and reads** (`fog.cpp:66-80` start; `fog.cpp:101-129` isExplored/isVisible). `start` clears `m_explored`, `m_viewers`, `m_seenHouses`, `m_viewerHands`, both source tables; a new `m_seenTiles` is cleared here too. `isVisible` is Classic: `isExplored`; Dynamic: walks `m_feeders[hand]` over `m_viewers` planes.

**seenHouses record refresh and erase** (`fog.cpp:380-421`, the pattern to reuse: sorted vector, `lower_bound` upsert, erase pass at the end of 10a):
```cpp
    void FogState::updateSeenHouses(const Pool<House>& houses, const data::HouseTypeTable& houseTypes) {
        if (m_mode != FogMode::Dynamic) { return; }
        const auto byId = [](const SeenHouse& record) { return std::pair{record.slot, record.generation}; };
        houses.forEachAlive([&](EntityId<House> id, const House& house) {
            ...
            const std::uint32_t viewers = footprintViewers(houseTypes, house.type, {house.x, house.y});
            std::uint32_t seeing = 0;
            for (std::uint32_t rest = viewers; rest != 0; rest &= rest - 1U) {
                const auto viewer = static_cast<std::size_t>(std::countr_zero(rest));
                seeing |= (1U << viewer) | m_receivers[viewer];
            }
            for (; seeing != 0; seeing &= seeing - 1U) {
                const auto hand = static_cast<std::uint8_t>(std::countr_zero(seeing));
                if (receivesFrom(hand, house.owner)) { continue; }
                std::vector<SeenHouse>& records = m_seenHouses[hand];
                const auto at = std::ranges::lower_bound(records, std::pair{id.slot, id.generation}, {}, byId);
                const SeenHouse look = seenHouseOf(id, house);
                if (at != records.end() && at->slot == id.slot && at->generation == id.generation) { *at = look; }
                else { records.insert(at, look); }
            }
        });
        for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
            std::erase_if(m_seenHouses[hand], [&](const SeenHouse& record) {
                return !houses.isAlive({record.slot, record.generation}) &&
                       (footprintViewers(houseTypes, record.type, {record.x, record.y}) & m_feeders[hand]) != 0;
            });
        }
    }
```
Called as the last line of `FogState::update` (`fog.cpp:361`). The `seeing` mask (hands that see via own or receiver viewers) is the pattern for "which hands see this tile now".

**Rebuild, checks** (`fog.cpp:423-471`): `rebuildViewers` refills `m_viewers`/`m_viewerHands` from the source tables only (no reveal); `viewersMatchSources`; `houseTypesBelow` also scans `m_seenHouses`. `seenTiles` needs no rebuild (saved state), but a load check (entries sorted, tile < tiles, tile explored by that hand) belongs here.

**Save, hash** (`fog.cpp:503-565`, the seenHouses section and `visit`):
```cpp
        template <class Ar, class Records> void visitSeenHouses(Ar& ar, Records& records, bool dynamic) {
            auto count = static_cast<std::uint32_t>(records.size());
            ar.count(count, kMaxSources);
            ar.check(dynamic || count == 0);
            if constexpr (Ar::kLoading) { records.assign(count, {}); }
            const auto visitRow = [&ar](auto& row) { ar.value(row.slot); ... ar.value(row.stoneSupply); };
            if constexpr (std::is_same_v<Ar, core::SchemaArchive>) {
                const SeenHouse sample{};
                visitRow(sample);
            }
            for (std::size_t i = 0; i < records.size() && ar.ok(); ++i) {
                auto& row = records[i];
                visitRow(row);
                ar.check(row.generation != 0 && row.owner < kMaxPlayers && ... && (i == 0 || prev < cur));
            }
        }
    template <class Ar, class Self> void FogState::visit(Ar& ar, Self& self) {
        ar.marker("fog");
        ar.value(self.m_mode);
        ...
        for (auto& plane : self.m_explored) { ar.bytes(plane, kMaxTiles / 8); ar.check(...); }
        visitSources(ar, self.m_unitSources);
        visitSources(ar, self.m_houseSources);
        for (auto& records : self.m_seenHouses) {
            visitSeenHouses(ar, records, self.m_mode == FogMode::Dynamic);
        }
    }
```
Instantiated for Save/Load/Hash/Schema (`fog.cpp:562-565`). World side: `world_save.cpp:443-448` (`FogState::visit(ar, self.m_fog)` after houses and units; from the S6 map). `kWorldSaveVersion = 83` (`world_save.hpp:20`), so S9 makes it 84. Hashed also into the rules fingerprint (`content/src/save_file.cpp:234`, from the S6 map, not re-read).

**Terrain setters** (`src/sim/include/kr/sim/terrain.hpp:224-240`, impl `src/sim/src/terrain.cpp:29-81`). `Terrain` is a plain class with no hooks; plain writes:
```cpp
        void setVertexHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept;
        void setVertexKind(std::int32_t x, std::int32_t y, TerrainKind kind) noexcept;  // clears tileBase+mineSite of 4 tiles; deposits stay
        void setTileObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept; // kNoObject clears
        void setTileOverlay(std::int32_t x, std::int32_t y, TileOverlay overlay) noexcept;
        void setTileLock(std::int32_t x, std::int32_t y, TileLock lock) noexcept;
        void setTileBase(...); void setMineSite(...); void setDeposit(std::int32_t x, std::int32_t y, std::uint8_t deposit) noexcept;
```
Arrays: `m_heights`, `m_kinds` per vertex (`(W+1)*(H+1)` u8 each), `m_objects`, `m_overlays`, `m_locks`, `m_tileBases`, `m_mineSites`, `m_deposits` per tile (`terrain.hpp:268-277`). `TerrainView` (`terrain.hpp:123-132`) exposes the same as spans.

**Who calls the setters** (grep over `src/sim/src`, 60 occurrences in 16 files incl. `content` importers). Runtime callers, all in `sim`:
- `World` methods writing `m_terrain.set*` directly: `build_dig.cpp:86-87` (Digged lock, object cleared), `build_field.cpp:85-261` (13 calls: locks FieldWork/RoadWork/None, objects, and `World::setTileOverlay` :72-79 wrapper that already includes `m_tickDirty`), `build_field.cpp:280,303` (lock None, object cleared), `plan.cpp:259` (Fenced lock), `world_houses.cpp:60,114-117,392,508-527` (House lock, objects cleared at placement, lock None and overlay Dig3/Road on demolish), `world_fields.cpp:103-105` (temporary object write inside `placeField`, restored at once, not a real change), `tree_growth.cpp:158` via `World::setTreeObject` (the one funnel for objects of trees and field stages: callers `field_growth.cpp:58`, `tree_growth.cpp:170,188,209,230`, `world_fields.cpp:109`).
- Free functions taking `Terrain&` that do not know `World`: `stone_dig.cpp:42-65` `digStone` (`setDeposit`, `setVertexKind` on up to 4 corners, then `flattenTile`), `ore_dig.cpp:54-76` `digOre` (`setDeposit`, `setVertexKind(Dirt)`), `terrain_flatten.cpp:62-123` (`setVertexHeight` on several vertices recursively). Called from `house_work.cpp:438` (digStone), `house_work.cpp:896` (digOre), and `World::flattenSiteTile` (`terrain_flatten.cpp:122`, from `build_dig.cpp:78-84`, `build_field.cpp:243`).
- Commands: `world_commands.cpp:269-308`, `SetVertexHeight`, `AdjustVertexHeight`, `SetVertexKind` (editor commands, `writeHeight` :301-308).
- Field registry: `World::setField` (`world_fields.cpp:114-126`) and the erase sites `build_dig.cpp:89-91`, `build_field.cpp:249-251`:
```cpp
    void World::setField(const FieldEntry& entry) {
        const auto found = std::ranges::lower_bound(m_fields, entry.tile, {}, &FieldEntry::tile);
        if (found != m_fields.end() && found->tile == entry.tile) { *found = entry; } else { m_fields.insert(found, entry); }
        queueFieldGrowth(entry);
        m_tickDirty.include(..., TerrainDirtyMask::Field);
    }
```
`FieldEntry` (`world.hpp:56-63`): `tile` u32 index, `kind` Corn/Wine, `age` u8, `stubble` bool. `m_fields` is a sorted vector by tile (`world.hpp:1462`); `fields()` span at `world.hpp:268`.
- `World::setTreeObject` (`tree_growth.cpp:151-164`) writes the object, and reports to dirty only if passability changed, which is why the dirty rect cannot drive the hook.

**Dirty reporting** (`terrain_dirty.hpp:8-66`): mask bits Height, Kind, Object (passability-changing only), Overlay, Field, Deposit; one bounding rectangle per tick.

**Game draw today.** The game layer feeds `m_world.terrainView()` (live) to the renderer and sprites everywhere:
- `game_session.cpp:24-26`: `setFieldGrounds(render::fieldGrounds(m_world.fields(), m_world.fieldStages()))`, `setTerrain(m_world.terrainView(), ...)`.
- `game_session.cpp:88-92` (per tick): `if (Field dirty) setFieldGrounds(...)`; `m_terrainRenderer.update(m_world.terrainView(), dirty)`.
- `game_session.cpp:140-159` `updateFog(hand)` builds `m_fog` (`FogBuffers`: `exploredTiles`, `visibleTiles`, vertices) once per tick and per local hand, uploads the RG8 fog texture.
- `game_session.cpp:197-221` `drawWorldSprites`: `WorldDrawFilter{.unitClip, .visibleTiles = m_fog.visibleTiles, .ownHand = hand, .seenHouses = m_world.fog().seenHouses(hand)}`; then `m_sprites->beginFrame(terrain, camera, view, tick)` with the live view (map objects), `addPlanTablets`, etc.
- `render::collectMapObjects` (`render/src/map_object_layer.cpp:151-169`) reads only `view.objects[view.tileIndex(x, y)]`, so a view whose `objects` span is the remembered one draws remembered trees. Terrain looks (`render/src/terrain_appearance.cpp:28-29, 464-474`) read `view.kinds` (corners) and `view.deposits`; overlays via `view.overlays` and `tile_overlays.hpp:23-32` (`roadNeighbours` reads neighbours' overlays); fields come from the separate `fieldGrounds(fields, stages)` registry list (`terrain_appearance.hpp:150-167`), applied over the looks.
- `ground_decals.cpp:39-50` `fenceAt`: fence decals read `world.fieldAt(...)` (live registry) and `terrain.locks` (live), so they leak live state on grey tiles; `ground_decals.cpp:53-61` already takes the `exploredTiles` plane.

**How S6 draws ghosts** (`game/src/unit_sprites.cpp:513-545` `addHouses`, `:100-122` `isVisible`/`footprintVisible`, `:126-` `houseItem`; filter `unit_sprites.hpp:29-43`):
```cpp
            // Another hand's house is drawn live where its footprint is visible, else as last seen (frozen,
            // no live state); own and allied houses are always live (fog-of-war.md). Ghosts merge by slot.
            std::size_t ghost = 0;
            const auto addGhosts = [&](std::uint32_t untilSlot) {
                for (; ghost < filter.seenHouses.size() && filter.seenHouses[ghost].slot < untilSlot; ++ghost) {
                    const sim::SeenHouse& look = filter.seenHouses[ghost];
                    if (look.owner == owner && !footprintVisible(filter, world, look.type, {look.x, look.y})) {
                        out.houses.push_back(houseItem(world, look));
                    }
                }
            };
            houses.take(owner, [&](std::uint32_t slot) {
                addGhosts(slot);
                ...
                const bool live = filter.ownHand && world.fog().receivesFrom(*filter.ownHand, house.owner);
                if (!live && !footprintVisible(filter, world, house.type, {house.x, house.y})) { return; }
                render::HouseDrawItem item = houseItem(world, sim::seenHouseOf(id, house));
```
The record is passed to the render as plain data; the render reads no `World`.

## 3. Design findings

**What a hand remembers.** Two key spaces, because the data differ in shape.
- Tile-keyed entry: `tile` u32, `object` u8, `overlay` u8, `lock` u8, `deposit` u8 (stone and ore deposits draw on the ground; this is what stone mining changes, see below), `field` = {present, kind, age, stubble} (about 3 bytes), about 12 bytes with padding. Also covers `tileBase` and `mineSite`? No: both are derived from the kind of corners and only cleared on a kind change; they do not draw in themselves (inference: `tileBase` affects passability and the look of an imported tile, so a kind change under grey is covered by the vertex entry plus recomputing the look; unchecked in render).
- Vertex-keyed entry: `vertex` u32, `kind` u8, `height` u8, 8 bytes. A vertex is shared by 4 tiles, so keying by tile would duplicate and desync it. Needed only for stone/ore (kind) and flatten/editor (height).
- Per hand, sorted `std::vector` by key, `lower_bound` upsert, as `seenHouses`; no `std::map` (iteration order is fine, but a vector is smaller and the pattern exists).

**Cost on 1024x1024, per hand.** `explored` plane is 128 KiB per hand; `m_viewers` 2 MiB per hand (dynamic), `m_viewerHands` 4 MiB total. The sparse memory costs about 12 B per grey tile ever changed: a forest of 20 000 felled tiles seen from far away is about 240 KB; worst realistic cases (a whole map changed in grey) 12 MB per hand, and only for hands that actually had grey-tile changes. A dense per-hand copy of object+overlay+lock+deposit would be 4 MiB per hand, 108 MiB for 27 hands: rejected, the diff is right. Insert into a sorted vector is O(n) memmove; at 10^5 entries about 1.2 MB moved per insert, too slow if a mass event hits (a field harvest over many tiles inserts one entry per changed tile once). Alternative if profiling shows it: a per-hand open hash keyed by tile with sorted dump at save/hash (the CLAUDE.md rule forbids order dependence, so iterate only through a sorted copy). Not needed first; decide by measurement (open question 4).

**How the hook marks only when visible.**
- `World` has no single funnel: object writes mostly go through `World::setTreeObject` and direct `m_terrain.setTileObject` (list above), overlay through `World::setTileOverlay` plus direct, lock through direct `m_terrain.setTileLock` in ~15 places, and the free functions `digStone`, `digOre`, `flattenTile` take `Terrain&`. A hook "called from the setters" therefore means either (a) a callback/observer inside `Terrain` itself, set by `World`, or (b) editing ~30 `World` call sites. (a) is smaller and cannot miss a site: `Terrain` holds a pointer `TileWriteSink*` (or a `std::function`-free interface with `onBeforeTileWrite(tile)` / `onBeforeVertexWrite(vertex)`); each setter calls it first when set. `Terrain` stays pure `sim` data; the sink is `World`, which forwards to `FogState::noteTileChange(tile, TileSnapshot)` with the old values. Hash/save of `Terrain` unaffected. Cost: one branch per set, sets are rare.
- It must record the OLD value before the write (a diff memory), so a post-write journal, dirty rect or `Terrain` comparison cannot work. For a hand: record iff `explored(hand, tile)`, not `isVisible(hand, tile)` (viewers of its feeders), and no entry for that tile yet. Reading the live planes at the call time is exact for writes after 10a in the tick (commands) and uses the previous tick's planes for writes before 10a (trees, fields, units, houses, lines 974-984); a tile that turns visible at 10a of the same tick but was written before it gets an entry that 10a erases at once. A tile that turns grey at 10a but was changed earlier in that tick is remembered as live (the tick's change), at most a one-tick difference; same exactness class as `seenHouses`. Stated as inference, not tested.
- Dynamic only, as `seenHouses` (`fog-of-war.md:131`): classic has no `viewers`, visible equals explored, so the hook never fires and no memory is kept. The sink is a no-op in classic.
- Which hands: hands with a non-empty explored plane; for each, only the owner of the memory, with receiving hands covered because their `explored` is ORed at reveal and `isVisible` already walks `m_feeders`. Unlike houses, there is no "owner" of a tile, so every hand with fog state keeps its own memory including the actor's own hand: the actor's own writes happen under its own vision almost always, but a woodcutter inside grey (workers act on the real world) writes under the actor's own grey tile too, and that hand must remember the old look. Cost per write: a loop over up to 27 hands with two bit reads; reduce with `m_viewerHands[tile]` and the explored planes only when needed.
- Erase: at the end of 10a, in the same pass style as `updateSeenHouses`: for every hand, drop entries whose tile is visible for it now. Efficient approach: iterate the hand's entry vector once per tick (entries are few) and test `isVisible`. No need for viewer transitions.
- Field registry: the entry stores the field's presence and stage; `setField` and the two erase sites are the "field registry set and remove" hook points (`world_fields.cpp:114`, `build_dig.cpp:89`, `build_field.cpp:249`); with the world-level sink, a `World::noteFieldChange(tile)` is called before them. Field stage changes (`field_growth.cpp:58` via `setTreeObject`) are caught by the object hook, but `FieldEntry.age`/`stubble` change in `m_fields` without any `Terrain` write; the first such change in grey records the old entry via `setField`, so the field hook is needed independent of the terrain sink.

**What is drawn from memory vs live.**
- From memory on grey tiles: object, overlay (roads, dig stages), field (via `fieldGrounds` input), lock (fences), deposit and vertex kind (stone), and, if the owner wants it, height. Live: heights per the owner's accepted leak (`fog-of-war.md:28`, see open question 1), everything on visible tiles, units (already hidden), houses (S6).
- Mechanism proposal for the game layer, one place: a `game`-side `PlayerTerrain` (name tentative) that yields a `sim::TerrainView` for the local hand and the registry list for `fieldGrounds`. Option A: persistent shadow arrays (`objects`, `overlays`, `locks`, `deposits`, `kinds`, `heights`; 6 MB at 1024x1024) owned by `game`, initialised from the live view and updated every tick only on tiles that either changed live while visible, or whose state changed (an entry appeared/was erased). Needs the set of such tiles per tick from `sim` (a cheap `FogState::lastMemoryTouched()` list, derived, not saved) because the dirty rect misses lock and object stage changes. Option B: per frame a copy of the live arrays patched by the entries, 6 MB memcpy per frame: simpler, no sync bugs, about 1 ms; pays for the whole map each frame even with fog off. Recommendation: B first for correctness (patch only when dynamic and the hand has entries; the live view is used unchanged otherwise), A if profiling asks. The renderer's `update(view, dirty)` uploads only the dirty rect: a tile whose look changes only because it turned visible or got an entry has no `TerrainDirty`, so `game` must pass an extra rectangle (bounding box of the tiles whose entry state changed) to `TerrainRenderer::update`, and re-set the field grounds when the field set changed. This is where most of the draw lines go.
- Terrain transitions "computed from the player's view" (S9 row, owner session 145) fall out of feeding the patched view to `computeTileLooks`/`tileLook` (`terrain_appearance.hpp:100-137`), as the renderer takes its kinds from the view; the update rectangle must be widened by one tile on each side (tiles read their neighbours' corner kinds; roads read neighbour overlays).
- `fenceAt` and other `game` readers of live `locks`/`fieldAt` (ground_decals.cpp:39-50) must read the same patched view, or the decal draws a fence that is gone; they take `world.fieldAt`, so the patched field list is needed there too.
- Sound or UI on grey tiles: out of scope for S9.

**Save and bump.** New section after the `seenHouses` loop in `FogState::visit`: per hand a count (cap `kMaxTiles`, not `kMaxSources`), tile entries and vertex entries each with a row visitor shared with `SchemaArchive` (sample row), checks: sorted strictly ascending by key, key below tiles/vertices, `object`/`overlay`/`lock`/`deposit` valid per `isValidTileBase`-like validators of `terrain.hpp` (`kTileOverlayMax`, `kTileLockMax`, `isValidDeposit`), `kind` valid (`isValidTerrainKind`), the field's kind <= Wine and age within the stage table, `dynamic || count == 0`, and (extra) the tile is explored by that hand. `kWorldSaveVersion` 83 -> 84 (`world_save.hpp:20`); hash and schema fingerprint follow from `visit`; no sample file in `tests/data` to change was checked (not looked for).
 
**Interactions found.**
- `World::placeField` (`world_fields.cpp:101-105`) writes an object and restores it at once to test `fieldAllowed`: with a sink in `Terrain` it would record a spurious entry in grey. Use a raw write path for that test, or suppress the sink around it. Order matters: mark the tile only in the real writes.
- `World::setTileOverlay` skips unchanged values (`build_field.cpp:73`); the sink in `Terrain::set*` must skip them too (no entry for a no-op write; `setVertexKind` already returns early).
- `digStone`/`digOre`/`flatten` write many vertices and tiles around the stone; the vertex sink covers them; `flatten` recurses to neighbours.
- On load, `FogState` is built from the terrain size before `visit` (`fog.hpp:116-117`); `Terrain` sink pointer must be rewired in `World`'s load path and in `World` move/copy (`World` is copied for `viewersMatchSources`-style code? `FogState` is copied at `fog.cpp:442`, so `FogState` must stay copyable: no back pointers in it). A raw sink pointer in `Terrain` points into its `World` owner: check whether `World` is movable (`GameSession` takes `sim::World world` by value, `game_session.cpp:20`) and rebind after any move, or give `Terrain` no pointer and let `World` expose `terrainWriter()` used by all writers. The second is bigger but safer; open question 2.

## 4. Proposed sub-split

The row is estimated ~250 lines; this map expects sim hook with sink and call-site care about 120, save/hash/checks about 70, game patched view, renderer rectangle and fence readers about 150-180: over 300. Two slices, each visible:
- **S9a** `seenTiles` for tile data (object, overlay, lock, field), hook, 10a erase, save and bump to 84, game patched view, extra renderer update rectangle. In game: a forest felled by a woodcutter in a grey area stays standing, a road or field laid there stays as last seen, until a unit walks there. Lines about 280. Includes a scenario: "a tree felled in grey stays in the memory until seen", save/load and replay checks (scenario vocabulary needed: `expect seenTile` or a render-independent probe through `FogState` accessors; vocabulary comes first).
- **S9b** vertex memory (terrain kind, height) and deposit memory, `digStone`/`digOre`/`flatten` coverage, terrain transitions from the player's view. In game: a quarry's stone vanishing under grey does not show until seen, and a remembered tile next to a newly seen one blends. Lines about 150-200. Skippable in part if the owner confirms heights stay live (open question 1), leaving kind and deposit only.

## Open questions

1. Heights. `fog-of-war.md:28-29` says heights are drawn live ("a small leak, accepted") while the S9 row (:205) lists "vertex heights". Which stands? Recommendation: keep heights live (simple, accepted leak); remember only kind and deposit, so S9b shrinks and the vertex entry needs `kind` only. A remembered kind with live heights does not look wrong.
2. Hook placement: observer inside `Terrain` (smallest, cannot miss a site) versus all writers through a `World` method. The ADR says "one `World` hook called from the terrain setters"; `Terrain` has no knowledge of `World`, so the observer must be a pointer or a sink interface. Check that `World` and its `Terrain` stay together on move before choosing.
3. Is the field memory part of the tile entry, or kept apart as a small list keyed by tile (since `m_fields` is a registry, not a `Terrain` array)? Recommendation: part of the tile entry for one lookup; `fieldGrounds` then gets a patched field list built from the live list plus entries.
4. Data structure scaling: sorted vector per hand (recommended first) versus something faster; decide after measuring with a 1024x1024 scenario with many grey changes.
5. Pin the remembered `deposit` for stone: `fog-of-war.md:205` says "terrain type" for stone mining; the stone itself is a deposit byte (`stone_dig.cpp:50-53`), drawn by the terrain look (`terrain_appearance.cpp:464-474`); the spec does not list deposits. Recommendation: include `deposit` in the tile entry.
6. Test vocabulary: a scenario `expect` for the memory (tile remembered / absent) is not present (`scenario_file.hpp:423` has only the seen-house probe); add it first, as the CLAUDE.md test rule says.
