# terrain-writers-b

Mapping pinned to main `4638fcc1eb75dca6df41e223bd3317a3182fe16f`. Scope follows the corrected [terrain-state design](../../design/terrain-state.md), [W1](../../design/core-split.md) and [ADR-0052](../../decisions/0052-terrain-state.md).

## Ordered specification and acceptance

Queue row 13, after A. This is the final migration and removal of the raw World mutation seam. Setup import, generator and scratch are bulk authoring paths with different cache lifetimes; keep their read/write order and height conventions.

| Order | Writer and exact disposition |
|---|---|
| 1 | House-site dig: original flatten locations P Height, finish dig R Lock and R Object; if a field exists journal before erase, clear crop input and P Field. Entrance road P Overlay only on change. Then I on half-open `{x-1,y-1,x+2,y+2}`, explicit logistics mark and push-off. Keep earlier deferred flattening and the new pending during I. |
| 2 | `digStone(TerrainState&, ...)` and `digOre(TerrainState&, ...)`: accepted hits always P Deposit, with the current exhausted-mountain behavior and coal/stone exhaustion rules. Only changed corner kinds P Kind. Stone flattens after the deposit/corner changes with `ignoreElevate=true`. `flattenTile(TerrainState&, ...)` retains the recursive traversal, intermediate reads and half-even rounding. P Height exactly where the original mark ran. Verify quantized/edge heights against legacy input and output and leave the explicit legacy mark where a bulk write can otherwise skip it. Both production callers stay in their same work phases. |
| 3 | Hand-less `SetVertexHeight`, `AdjustVertexHeight`, `SetVertexKind`: P Height/Kind respectively only on valid changed input, preserving delta clamp, bound and kind validation and application order at step 11. Keep command variants, codecs, save/hash, UI flag and game feature. Take the legacy dirty parameter out of private dispatch after all three terrain commands and the non-terrain hand-less handlers have moved. |
| 4 | Setup: route `original_map` object/overlay/height/kind/tile-base/deposit/mine-site setup writes, mission application’s instant road and object changes, and generated height/kind through TerrainState authoring mutators. Preserve `OriginalMap`/generator Terrain transfer boundary and raw-map fields, authored looks, input read/copy and frozen assets. Use report-only setup writes (`Height/Kind/Object/Overlay/Deposit`; Lock-category invalidation for base/mine-site/lock) and one full rebuild when introducing the storage into World, or an explicit immediate refresh for any early cache reader. Preserve existing population through World built-house/field insertions and `finishSetup()`. Do not create a pending flag from pre-World storage assembly that makes the live logistics schedule differ. |
| 5 | `MissionUnits::copyToScratch` is a separate importer passability surface: object/overlay/lock/tile base per tile and vertex heights including far corners. It must still lazily rebuild on first use and then immediately refresh exactly the mission-invalidated tile rect. Preserve `HeightScale::Remake` (World uses Terrain scale), placement and crop callback behavior, and use report-only writes with explicit immediate refresh/full rebuild. Mission terrain’s raw `m_heights` and authored `m_looks` are staging buffers, not setters on live World terrain. Do not widen this into a new map format or authoring feature. |
| 6 | Detached editor contract: only setup/editor gets non-const owner access. Batch edits and refresh the affected cache rect immediately (including cache-relevant report-only lock/base), or rebuild before a reader. Commit consumes the bounding report once and clears Terrain tile+vertex journals and the World field journal wherever authoring changes registry entries. Refresh adds neither deferred work nor an explicit logistics mark. Keep live tick journal lifecycle and passability boundary. Expose a full report operation usable on detached resume; actual renderer `setTerrain` rebind with editor terrain/look and consume-without-tick belongs to the later editor screen. |
| 7 | Remove World's temporary raw mutable Terrain/cache/dirty migration access. Keep scoped mutable storage only for same-layout load and setup transfer as needed. Now enforce `pending.empty()` at end of tick, which detects deferred writes after step 13. Inventory the final writes with a setter/dirty call search. A direct world storage write should fail to compile. No new gameplay, command API, asset migration or generator behavior. |

One authoring implementation option is a movable setup owner with an rvalue storage transfer at the existing Terrain boundary. Build no second live cache or rules pointer. Scratch can own its separate cache in a temporary TerrainState initialized with the existing rules and height scale, or use a narrowly scoped equivalent that preserves exact swap/copy and invalidation behavior. Do not require fresh full cache rebuilds on every bulk setter. Standalone fixtures may still construct Terrain intentionally; the compile-time boundary is mutable access to World-owned storage through World/gameplay paths.

Integration checks cover successful/depleted/invalid digging, flatten recursion and edge dirty, generated/imported terrain and settlement order, cache equality after immediate lock/base and a separate pending edit, end-of-tick assertion, detached commit clearing all three journals through 10,000 edits, and no-op edits. Re-run the pre-change long mission and in-game command-edit baselines including mid-run save/load, schema and both pre-tick byte windows. Keep existing focused fixture checks for setup transfers and mutate dug terrain via the production path. Run filtered checks and quick suite through the check script.

## Read and write size

Proposed status size **2969/521**. 280 verbatim excerpt lines below. 2551 additional unique pinned source lines, plus 418 estimated lines for predecessor code introduced after the pin. Each pinned line counts once per slice and excerpts are subtracted. At 24 tokens per source/read/write line plus the contract’s fixed 40k, the estimate is **130.5k tokens** versus 150k. Keep this cut intact.

| Additional file | Pinned lines or new section | Lines |
|---|---|---:|
| `src/sim/src/build_dig.cpp` | 1–76, 105–129 | 101 |
| `src/sim/src/stone_dig.cpp` | 10–65 | 56 |
| `src/sim/src/ore_dig.cpp` | 10–53 | 44 |
| `src/sim/src/terrain_flatten.cpp` | 1–84, 111–116 | 90 |
| `src/sim/src/terrain_generator.cpp` | 174–210 | 37 |
| `src/content/src/original_map.cpp` | 174–192, 209–287, 293–305, 318–336, 513–576 | 194 |
| `src/content/src/mission_units.cpp` | 70–97, 131–156 | 54 |
| `src/content/src/mission_terrain.cpp` | 74–158, 523–531, 543–552, 730–740, 750–757, 776–783, 796–810, 925–970, 994–1003 | 202 |
| `src/sim/src/house_work.cpp` | 408–451, 876–920 | 89 |
| `src/sim/include/kr/sim/stone_dig.hpp` | 10–30 | 21 |
| `src/sim/include/kr/sim/ore_dig.hpp` | 10–26 | 17 |
| `src/sim/include/kr/sim/terrain_flatten.hpp` | 8–20 | 13 |
| `src/sim/include/kr/sim/world.hpp` | 756–770, 899–905, 1551–1582 | 54 |
| `src/sim/src/world.cpp` | 975–1090 | 116 |
| `src/sim/src/world_save.cpp` | 157–168, 294–351, 542–577 | 106 |
| `src/sim/src/world_fields.cpp` | 86–132, 172–224 | 100 |
| `src/sim/src/terrain.cpp` | 16–117 | 102 |
| `src/sim/include/kr/sim/terrain.hpp` | 155–306 | 152 |
| `src/sim/include/kr/sim/terrain_generator.hpp` | 8–22 | 15 |
| `src/content/src/match_assembly.cpp` | 145–177 | 33 |
| `src/content/include/kr/content/original_map.hpp` | 166–202, 245–291 | 84 |
| `src/content/src/mission_terrain.hpp` | 12–49 | 38 |
| `src/content/src/mission_units.hpp` | 30–110 | 81 |
| `src/content/src/scenario_build.cpp` | 443–476 | 34 |
| `src/game/src/game_session.cpp` | 197–219, 387–407 | 44 |
| `tests/sim/terrain_flatten_test.cpp` | 12–117 | 106 |
| `tests/sim/stone_dig_test.cpp` | 12–130 | 119 |
| `tests/sim/ore_dig_test.cpp` | 12–77 | 66 |
| `tests/sim/terrain_generator_test.cpp` | 9–118 | 110 |
| `tests/sim/world_test.cpp` | 34–141 | 108 |
| `tests/sim/state_archive_test.cpp` | 114–165 | 52 |
| `tests/sim/world_save_test.cpp` | 475–552 | 78 |
| `src/sim/src/goal.cpp` | 181–192 | 12 |
| `src/sim/include/kr/sim/passability.hpp` | 35–57 | 23 |
| src/sim/include/kr/sim/terrain_state.hpp (owner and migration seam) | Predecessor implementation estimate | 100 |
| src/sim/src/terrain_state.cpp (owner and migration seam) | Predecessor implementation estimate | 145 |
| tests/sim/terrain_state_test.cpp (core and A cases) | Predecessor implementation estimate | 173 |
| **Total** | | **2969** |

| Implementation write target | Estimated lines |
|---|---:|
| `src/sim/src/build_dig.cpp` | 15 |
| `src/sim/src/stone_dig.cpp` | 18 |
| `src/sim/src/ore_dig.cpp` | 18 |
| `src/sim/src/terrain_flatten.cpp` | 23 |
| `src/sim/src/house_work.cpp` | 3 |
| `src/sim/include/kr/sim/stone_dig.hpp` | 4 |
| `src/sim/include/kr/sim/ore_dig.hpp` | 4 |
| `src/sim/include/kr/sim/terrain_flatten.hpp` | 4 |
| `src/sim/src/world_commands.cpp` | 24 |
| `src/sim/src/goal.cpp` | 2 |
| `src/sim/src/world.cpp` | 20 |
| `src/sim/include/kr/sim/world.hpp` | 11 |
| `src/sim/include/kr/sim/terrain_state.hpp` | 30 |
| `src/sim/src/terrain_state.cpp` | 35 |
| `src/sim/include/kr/sim/terrain_generator.hpp` | 3 |
| `src/sim/src/terrain_generator.cpp` | 10 |
| `src/content/src/original_map.cpp` | 36 |
| `src/content/src/mission_terrain.cpp` | 24 |
| `src/content/src/mission_terrain.hpp` | 5 |
| `src/content/src/mission_units.cpp` | 27 |
| `src/content/src/mission_units.hpp` | 6 |
| `tests/sim/terrain_flatten_test.cpp` | 33 |
| `tests/sim/stone_dig_test.cpp` | 38 |
| `tests/sim/ore_dig_test.cpp` | 28 |
| `tests/sim/terrain_state_test.cpp` | 65 |
| `tests/sim/world_test.cpp` | 35 |
| **Total** | **521** |

## Pinned excerpts

### `src/sim/src/build_dig.cpp:77–104`

```cpp
        if (std::ranges::find(kFlattenAt, task.ticksLeft) != std::end(kFlattenAt)) {
            flattenSiteTile(tile);
        }
        if (task.ticksLeft > 0) {
            return;
        }
        flattenSiteTile(tile);
        flattenSiteTile(tile);
        // S7: the tile is dug.
        m_terrain.setTileLock(tile.x, tile.y, TileLock::Digged);
        m_terrain.setTileObject(tile.x, tile.y, Terrain::kNoObject);
        const auto index = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y));
        if (const auto field = std::ranges::lower_bound(m_fields, index, {}, &FieldEntry::tile);
            field != m_fields.end() && field->tile == index) {
            m_fieldWrites.emplace_back(index, *field);
            m_fields.erase(field);
            m_passability.setCropField(index, false);
            m_tickDirty.include(tile.x, tile.y, TerrainDirtyMask::Field);
        }
        const TileRect changed{tile.x - 1, tile.y - 1, tile.x + 2, tile.y + 2};
        // S7: the road appears when the entrance tile's own dig ends, not with the site's first tile.
        if (tile == toTilePos(data::entranceTile(type, site->x, site->y))) {
            site->entranceHadRoad = m_terrain.overlayAt(tile.x, tile.y) == TileOverlay::Road;
            setTileOverlay(tile, TileOverlay::Road);
        }
        m_passability.update(m_terrain, m_passabilityRules, changed);
        markLogisticsDirty();
        pushOffDugTile(tile, id);
```

### `src/sim/src/stone_dig.cpp:66–94`

```cpp
    bool digStone(Terrain& terrain, const PassabilityRules& rules, TilePos stone, TerrainDirty& dirty) {
        const std::optional<data::Deposit> deposit = decodeDeposit(terrain.depositAt(stone.x, stone.y));
        if (!deposit || deposit->resource != data::DepositResource::Stone || deposit->exhausted) {
            return false;
        }
        if (deposit->stage > 1) {
            data::Deposit lowered = *deposit;
            --lowered.stage;
            terrain.setDeposit(stone.x, stone.y, encodeDeposit(lowered));
        } else {
            const TerrainKind ground = stoneGroundKind(terrain, stone);
            terrain.setDeposit(stone.x, stone.y, kDepositNone);
            for (const TilePos corner : kCorners) {
                const std::int32_t x = stone.x + corner.x;
                const std::int32_t y = stone.y + corner.y;
                // Written as Stone rather than kept: maps imported from KaM Remake can store another kind at
                // a stone deposit's corner (editor kinds drift from the tiles), which would show there.
                const TerrainKind kind = vertexUnderStone(terrain, x, y) ? TerrainKind::Stone : ground;
                if (terrain.kindAt(x, y) != kind) {
                    terrain.setVertexKind(x, y, kind);
                    dirty.include(x, y, TerrainDirtyMask::Kind);
                }
            }
        }
        // The tile's top-left vertex stands for the tile, as for a field.
        dirty.include(stone.x, stone.y, TerrainDirtyMask::Deposit);
        flattenTile(terrain, rules, stone, dirty, true);
        return true;
    }
```

### `src/sim/src/ore_dig.cpp:54–84`

```cpp
    bool digOre(Terrain& terrain, TilePos tile, data::DepositResource ore, TerrainDirty& dirty) {
        if (!terrain.containsTile(tile.x, tile.y)) {
            return false;
        }
        const std::optional<data::Deposit> deposit = oreAt(terrain, tile.x, tile.y, ore);
        if (!deposit) {
            return false;
        }
        if (deposit->stage > 1) {
            data::Deposit lowered = *deposit;
            --lowered.stage;
            terrain.setDeposit(tile.x, tile.y, encodeDeposit(lowered));
        } else if (ore != data::DepositResource::Coal) {
            // Iron and gold keep a spent mountain look; the tile stays a deposit.
            terrain.setDeposit(tile.x, tile.y,
                               encodeDeposit({.resource = ore, .stage = 0, .exhausted = true}));
        } else {
            terrain.setDeposit(tile.x, tile.y, kDepositNone);
            for (const TilePos corner : kCorners) {
                const std::int32_t x = tile.x + corner.x;
                const std::int32_t y = tile.y + corner.y;
                if (terrain.kindAt(x, y) != TerrainKind::Dirt) {
                    terrain.setVertexKind(x, y, TerrainKind::Dirt);
                    dirty.include(x, y, TerrainDirtyMask::Kind);
                }
            }
        }
        // The tile's top-left vertex stands for the tile, as for a field.
        dirty.include(tile.x, tile.y, TerrainDirtyMask::Deposit);
        return true;
    }
```

### `src/sim/src/terrain_flatten.cpp:85–110`

```cpp
            const std::int32_t average = roundHalfEven(sum, count);
            for (const TilePos corner : kCorners) {
                const std::int32_t x = tile.x + corner.x;
                const std::int32_t y = tile.y + corner.y;
                if (!ignoreElevate && depth < kIgnoreElevateDepth && !canElevate(terrain, x, y)) {
                    continue;
                }
                const std::int32_t height = remakeAt(terrain, x, y);
                const std::int32_t flattened = roundHalfEven(average + height, 2);
                if (flattened != height) {
                    terrain.setVertexHeight(x, y, scaleMapHeight(static_cast<std::uint8_t>(flattened)));
                    dirty.include(x, y, TerrainDirtyMask::Height);
                }
            }
            if (depth == kMaxDepth) {
                return;
            }
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const TilePos next{tile.x + dx, tile.y + dy};
                    if (wasWalkable[static_cast<std::size_t>((dy + 1) * 3 + dx + 1)] &&
                        !heightAllowsWalking(
                            tileSurroundings(terrain, next.x, next.y, HeightScale::Terrain).cornerHeights,
                            HeightScale::Terrain)) {
                        flatten(terrain, rules, next, depth + 1, ignoreElevate, dirty);
                    }
```

### `src/sim/src/terrain_flatten.cpp:117–124`

```cpp
    void flattenTile(Terrain& terrain, const PassabilityRules& rules, TilePos tile, TerrainDirty& dirty,
                     bool ignoreElevate) {
        flatten(terrain, rules, tile, 0, ignoreElevate, dirty);
    }

    void World::flattenSiteTile(TilePos tile) {
        flattenTile(m_terrain, m_passabilityRules, tile, m_tickDirty);
    }
```

### `src/sim/src/world_commands.cpp:269–308`

```cpp
    void World::apply(const SetVertexHeight& command, TerrainDirty& dirty) noexcept {
        // Any uint8 height is in range (Terrain::kMaxHeight = 255), so only the position is checked.
        if (!m_terrain.containsVertex(command.x, command.y)) {
            return;
        }
        writeHeight(command.x, command.y, command.height, dirty);
    }

    void World::apply(const AdjustVertexHeight& command, TerrainDirty& dirty) noexcept {
        if (!m_terrain.containsVertex(command.x, command.y)) {
            return;
        }
        // int64 so that extreme deltas cannot overflow before the clamp.
        const std::int64_t target = std::int64_t{m_terrain.heightAt(command.x, command.y)} + command.delta;
        const auto clamped =
            static_cast<std::uint8_t>(std::clamp<std::int64_t>(target, 0, Terrain::kMaxHeight));
        writeHeight(command.x, command.y, clamped, dirty);
    }

    void World::apply(const SetVertexKind& command, TerrainDirty& dirty) noexcept {
        if (!m_terrain.containsVertex(command.x, command.y) ||
            !isValidTerrainKind(static_cast<std::uint8_t>(command.kind))) {
            return;
        }
        if (m_terrain.kindAt(command.x, command.y) == command.kind) {
            return;
        }
        m_terrain.setVertexKind(command.x, command.y, command.kind);
        dirty.include(command.x, command.y, TerrainDirtyMask::Kind);
    }

    // A write that leaves the value unchanged is not reported, so consumers never rebuild for no-op edits.
    void World::writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height,
                            TerrainDirty& dirty) noexcept {
        if (m_terrain.heightAt(x, y) == height) {
            return;
        }
        m_terrain.setVertexHeight(x, y, height);
        dirty.include(x, y, TerrainDirtyMask::Height);
    }
```

### `src/sim/src/terrain_generator.cpp:211–230`

```cpp
    Terrain generateTerrain(const TerrainGenParams& params) {
        Terrain terrain(params.width, params.height);
        const std::int32_t vw = terrain.vertexWidth();
        const std::int32_t vh = terrain.vertexHeight();
        const LandscapeNoise landscape{
            .elevation = FractalNoise(kElevationOctaves, params.seed, kElevationChannel, vw, vh),
            .ridge = FractalNoise(kRidgeOctaves, params.seed, kRidgeChannel, vw, vh),
            .detail = FractalNoise(kDetailOctaves, params.seed, kDetailChannel, vw, vh),
        };
        const FractalNoise rockNoise(kRockOctaves, params.seed, kRockChannel, vw, vh);

        for (std::int32_t y = 0; y < vh; ++y) {
            for (std::int32_t x = 0; x < vw; ++x) {
                const std::uint8_t height = heightAt(landscape, x, y);
                terrain.setVertexHeight(x, y, height);
                terrain.setVertexKind(x, y, kindAt(height, rockNoise.sample(x, y)));
            }
        }
        return terrain;
    }
```

### `src/content/src/original_map.cpp:193–208`

```cpp
            sim::Terrain terrain(map.verticesX - 1, map.verticesY - 1);
            for (std::int32_t y = 0; y < map.verticesY; ++y) {
                for (std::int32_t x = 0; x < map.verticesX; ++x) {
                    const std::size_t index =
                        static_cast<std::size_t>(y) * static_cast<std::size_t>(map.verticesX) +
                        static_cast<std::size_t>(x);
                    terrain.setVertexHeight(x, y, scaleMapHeight(map.tiles[index].height));
                    // The reader already maps unknown kinds to Custom; this keeps sim safe if it ever does
                    // not.
                    const std::uint8_t raw = map.vertexKinds[index];
                    terrain.setVertexKind(x, y,
                                          sim::isValidTerrainKind(raw) ? static_cast<sim::TerrainKind>(raw)
                                                                       : sim::TerrainKind::Custom);
                }
            }
            copyObjects(map, terrain);
```

### `src/content/src/original_map.cpp:288–292`

```cpp
        detail::MissionTerrainResult applied =
            detail::applyMissionTerrain(mission, rules, terrain, result.map->look.looks, remakeHeights);
        result.mission = std::move(applied.stats);
        result.map->houses = std::move(applied.houses);
        result.map->playerColors = applied.playerColors;
```

### `src/content/src/original_map.cpp:306–317`

```cpp
            setDeposits(terrain, result.map->look.looks, *rules.deposits);
        }
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                terrain.setMineSite(x, y, applied.mineSites[terrain.tileIndex(x, y)]);
            }
        }
        for (std::int32_t y = 0; y < terrain.vertexHeight(); ++y) {
            for (std::int32_t x = 0; x < terrain.vertexWidth(); ++x) {
                terrain.setVertexHeight(x, y, scaleMapHeight(remakeHeights[terrain.vertexIndex(x, y)]));
            }
        }
```

### `src/content/src/mission_units.cpp:98–130`

```cpp
    void MissionUnits::copyToScratch(sim::TileRect rect) {
        sim::Terrain& scratch = *m_scratch;
        const sim::Terrain& terrain = m_state.terrain;
        for (std::int32_t y = std::max(rect.y0, 0); y < std::min(rect.y1, terrain.height()); ++y) {
            for (std::int32_t x = std::max(rect.x0, 0); x < std::min(rect.x1, terrain.width()); ++x) {
                const std::size_t index = terrain.tileIndex(x, y);
                scratch.setTileObject(x, y, terrain.objectAt(x, y));
                scratch.setTileOverlay(x, y, terrain.overlayAt(x, y));
                scratch.setTileLock(
                    x, y, m_state.houseTiles[index] != 0 ? sim::TileLock::House : sim::TileLock::None);
                scratch.setTileBase(x, y, tileBaseOf(m_state.looks[index], m_state.tiles));
            }
        }
        // The corners of the tiles above: vertex columns x0..x1, rows y0..y1.
        for (std::int32_t y = std::max(rect.y0, 0); y <= std::min(rect.y1, terrain.height()); ++y) {
            for (std::int32_t x = std::max(rect.x0, 0); x <= std::min(rect.x1, terrain.width()); ++x) {
                scratch.setVertexHeight(x, y, m_state.remakeHeights[terrain.vertexIndex(x, y)]);
            }
        }
    }

    void MissionUnits::refreshPassability() {
        if (!m_scratch) {
            m_scratch = m_state.terrain;
            copyToScratch({0, 0, m_scratch->width(), m_scratch->height()});
            m_passability.rebuild(*m_scratch, m_passabilityRules, sim::HeightScale::Remake);
            m_dirty.reset();
        } else if (m_dirty) {
            copyToScratch(*m_dirty);
            m_passability.update(*m_scratch, m_passabilityRules, *m_dirty, sim::HeightScale::Remake);
            m_dirty.reset();
        }
    }
```

### `src/content/src/mission_terrain.cpp:532–542`

```cpp
                    tiles, [this](const PlanTile& p) { return !m_terrain.containsTile(p.tile.x, p.tile.y); });
                // Every lock is in place before the first flattening, as in KaM Remake.
                for (const PlanTile& p : tiles) {
                    m_houseTiles[m_terrain.tileIndex(p.tile.x, p.tile.y)] = 1;
                }
                for (const PlanTile& p : tiles) {
                    if (p.kind == data::HousePlanTile::Entrance) {
                        m_terrain.setTileOverlay(p.tile.x, p.tile.y, sim::TileOverlay::Road);
                    }
                    removeObject(p.tile.x, p.tile.y); // every object, trees too
                }
```

### `src/content/src/mission_terrain.cpp:741–749`

```cpp
                tileLook.baseTile = rule.tile;
                tileLook.rotation = 0;
                tileLook.layers = {};
                if (!rule.keepObject) {
                    m_terrain.setTileObject(tile.x, tile.y, rule.object);
                } else if (!keepOldObject && stageOfObject(type, m_terrain.objectAt(tile.x, tile.y))) {
                    m_terrain.setTileObject(tile.x, tile.y, sim::Terrain::kNoObject);
                }
                m_units.terrainChanged({tile.x, tile.y, tile.x + 1, tile.y + 1});
```

### `src/content/src/mission_terrain.cpp:784–795`

```cpp
                return object < m_rules.elements.size() && m_rules.elements[object].wineOrCorn;
            }

            void removeObject(std::int32_t x, std::int32_t y) {
                m_terrain.setTileObject(x, y, sim::Terrain::kNoObject);
            }

            // TKMTerrain.SetRoads + RemoveObjectsKilledByRoad, tile by tile in list order.
            void layRoads(const std::vector<TilePos>& roads) {
                for (const TilePos t : roads) {
                    m_terrain.setTileOverlay(t.x, t.y, sim::TileOverlay::Road);
                    if (isWineOrCorn(m_terrain.objectAt(t.x, t.y))) {
```
