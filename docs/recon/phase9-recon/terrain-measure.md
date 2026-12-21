# terrain-measure

Mapping pinned to main `4638fcc1eb75dca6df41e223bd3317a3182fe16f`. Scope follows the corrected [terrain-state design](../../design/terrain-state.md), [W1](../../design/core-split.md) and [ADR-0052](../../decisions/0052-terrain-state.md).

## Ordered specification and acceptance

Queue row 10. Run as the baseline performance slice before the terrain owner or writer migrations. It can run independently of unrelated UI and app seams.

| Order | Requirement and acceptance |
|---|---|
| 1 | Extend the existing relabel benchmark with square 256 and 1024 tile maps. Build initial caches outside timed intervals. Sample an unchanged 3×3 tile rect and require `update` to return false. Sample the identical rect while toggling the centre of a one-tile-wide road linking two WalkRoad regions between `Road` and `None`. Require true and check the WalkRoad bit changes and the two regions split/join on each sample. Keep the edit, debug assertions and sampling setup outside the measured interval. |
| 2 | Measure `TerrainRenderer::update` on an initialized GL test fixture over full vertex bounds `{0,0,n+1,n+1}` at both sizes. Drive `Height | Kind | Overlay` with changed data so it uploads heights and refreshes appearance and overlay, while keeping dimensions unchanged to avoid the `setTerrain` fallback. Create GL context, terrain, synthetic style, textures and baseline outside timing. Reuse the GPU test fixture and record call time; if measuring GPU completion separately, synchronize before and after each sample and label it separately from call time. No pixel test is required. |
| 3 | Report two sizes × changed/unchanged cache and two sizes × full renderer. Record release configuration, map pattern, rect and masks, sample count and statistic, machine/GPU and units. A skipped GL context leaves the renderer column unmeasured. Use the approximate 4 ms decision threshold from the design, with separate timings for cache and renderer. Editor stroke policy is a downstream decision. |

Use `tools/check.ps1 -Config release -Full -Filter '<the two benchmark names>'`. The current `[.benchmark]` case is hidden from normal Catch2 discovery; use a discoverable opt-in `[slow][benchmark]` sim case and the existing GPU label for the renderer case. CTest output/log files supply measurements after the check completes. The quick suite still excludes slow/GPU timing. Do not add a timing-based pass/fail threshold. Source of requirements is [terrain-state.md](../../design/terrain-state.md) “Unverified” and row 10 in [status.md](../../status.md).

## Read and write size

Proposed status size **572/126**. 118 verbatim excerpt lines below. 572 additional unique pinned source lines. Each pinned line counts once per slice and excerpts are subtracted. At 24 tokens per source/read/write line plus the contract’s fixed 40k, the estimate is **59.6k tokens** versus 150k. Keep this cut intact.

| Additional file | Pinned lines or new section | Lines |
|---|---|---:|
| `src/sim/src/walk_connect.cpp` | 18–107 | 90 |
| `tests/sim/road_route_test.cpp` | 1–47, 230–248 | 66 |
| `src/render/src/terrain_renderer.cpp` | 422–450 | 29 |
| `tests/render/terrain_gpu_test.cpp` | 1–53, 330–366 | 90 |
| `src/sim/include/kr/sim/walk_connect.hpp` | 56–110 | 55 |
| `src/sim/src/passability.cpp` | 167–224 | 58 |
| `tests/render/gpu_test_support.hpp` | 1–76 | 76 |
| `tests/CMakeLists.txt` | 104–152, 181–193 | 62 |
| `cmake/KrTests.cmake` | 9–24 | 16 |
| `tools/check.ps1` | 11–29, 99–109 | 30 |

| **Total** | | **572** |

| Implementation write target | Estimated lines |
|---|---:|
| `tests/sim/road_route_test.cpp` | 46 |
| `tests/render/terrain_gpu_test.cpp` | 50 |
| `docs/recon/phase9-recon/terrain-measure-results.md (implementation result)` | 30 |
| **Total** | **126** |

## Pinned excerpts

### `src/sim/src/walk_connect.cpp:108–145`

```cpp
    bool PassabilityCache::update(const Terrain& terrain, const PassabilityRules& rules, TileRect rect,
                                  HeightScale scale) {
        assert(terrain.width() == m_width && terrain.height() == m_height);
        bool changed = false;
        for (std::int32_t y = std::max(rect.y0, 0); y < std::min(rect.y1, m_height); ++y) {
            for (std::int32_t x = std::max(rect.x0, 0); x < std::min(rect.x1, m_width); ++x) {
                changed = recomputeTile(terrain, rules, x, y, scale) || changed;
            }
        }
        // A local relabel (as the Remake tries) would save little on our map sizes and risk ids that differ
        // from a rebuild.
        if (changed) {
            relabel();
        }
        return changed;
    }

    bool PassabilityCache::recomputeTile(const Terrain& terrain, const PassabilityRules& rules,
                                         std::int32_t x, std::int32_t y, HeightScale scale) {
        const std::size_t tile = index(x, y);
        TileSurroundings surroundings = tileSurroundings(terrain, x, y, scale);
        surroundings.cropField = m_cropField[tile] != 0;
        const PassabilityMask flags = computePassability(surroundings, rules);
        const std::uint8_t diagonal = rules.diagonalBlocked(terrain.objectAt(x, y)) ? 1 : 0;
        const bool changed = flags != m_flags[tile] || diagonal != m_diagonalBlocked[tile];
        m_flags[tile] = flags;
        m_diagonalBlocked[tile] = diagonal;
        return changed;
    }

    void PassabilityCache::relabel() {
        for (std::size_t passability = 0; passability < kPassabilityCount; ++passability) {
            m_areas[passability].resize(m_flags.size());
            m_areaCounts[passability] =
                labelWalkConnect(m_width, m_height, m_flags, static_cast<Passability>(passability),
                                 m_diagonalBlocked, m_areas[passability]);
        }
    }
```

### `tests/sim/road_route_test.cpp:203–229`

```cpp
// Run as `kr_sim_tests "[.benchmark]"`; prints the time of a whole-map relabel (PassabilityCache::update
// with a changed tile) on 1024 x 1024 and of the WalkRoad pass alone.
TEST_CASE("Whole-map relabel time with the WalkRoad passability", "[.benchmark]") {
    using Clock = std::chrono::steady_clock;
    constexpr std::int32_t kSize = 1024;
    for (const bool roads : {false, true}) {
        Terrain terrain(kSize, kSize);
        if (roads) {
            for (std::int32_t line = 32; line < kSize; line += 64) {
                for (std::int32_t i = 0; i < kSize; ++i) {
                    terrain.setTileOverlay(i, line, TileOverlay::Road);
                    terrain.setTileOverlay(line, i, TileOverlay::Road);
                }
            }
        }
        kr::sim::PassabilityCache cache;
        cache.rebuild(terrain, passabilityRules());

        constexpr int kRepeats = 20;
        const auto start = Clock::now();
        for (int i = 0; i < kRepeats; ++i) {
            terrain.setTileOverlay(1, 1, (i % 2 == 0) ? TileOverlay::Road : TileOverlay::None);
            REQUIRE(cache.update(terrain, passabilityRules(), {0, 0, 3, 3}));
        }
        const double updateMs =
            std::chrono::duration<double, std::milli>(Clock::now() - start).count() / kRepeats;

```

### `src/render/src/terrain_renderer.cpp:461–489`

```cpp
    void TerrainRenderer::update(const sim::TerrainView& view, const sim::TerrainDirty& dirty) {
        Impl& impl = *m_impl;
        if (view.width != impl.width || view.height != impl.height) {
            setTerrain(view, impl.mapSeed); // a saved look of the old size no longer fits
            return;
        }
        if (dirty.empty()) {
            return;
        }
        // Light is derived in the shader from the height texture, so only the changed heights are uploaded;
        // the neighbours' light follows automatically.
        if (hasAny(dirty.mask, sim::TerrainDirtyMask::Height)) {
            impl.uploadHeights(view, dirty.rect);
        }
        // A vertex is a corner of the 4 tiles around it: tiles [x0 - 1, x1) x [y0 - 1, y1).
        // A field's ground replaces its tile's whole look, so a field change needs the tile's look again;
        // so does an overlay change, which may lay or lift the wine soil.
        if (hasAny(dirty.mask, sim::TerrainDirtyMask::Kind | sim::TerrainDirtyMask::Field |
                                   sim::TerrainDirtyMask::Deposit) ||
            (impl.wineSoilTile && hasAny(dirty.mask, sim::TerrainDirtyMask::Overlay))) {
            impl.refreshAppearance(view,
                                   {dirty.rect.x0 - 1, dirty.rect.y0 - 1, dirty.rect.x1, dirty.rect.y1});
        } else if (hasAny(dirty.mask, sim::TerrainDirtyMask::Overlay)) {
            // The appearance refresh above covers the overlays too; a road's picture depends on its 4
            // neighbours, so the ring around the tiles changes with them.
            impl.refreshOverlays(
                view, {dirty.rect.x0 - 2, dirty.rect.y0 - 2, dirty.rect.x1 + 1, dirty.rect.y1 + 1});
        }
    }
```

### `tests/render/terrain_gpu_test.cpp:304–327`

```cpp

    constexpr std::uint64_t kSeed = 1; // a fixed match seed
    kr::sim::World world(Terrain(12, 10), kSeed);
    TerrainRenderer incremental = createRenderer(tileset, syntheticStyle());
    incremental.setTerrain(world.terrainView(), 9);

    for (std::int32_t y = 3; y <= 6; ++y) {
        for (std::int32_t x = 4; x <= 7; ++x) {
            world.enqueue(kr::sim::SetVertexHeight{x, y, spikyHeight(x, y)});
        }
    }
    world.tick();
    incremental.update(world.terrainView(), world.lastTerrainDirty());
    world.enqueue(kr::sim::SetVertexKind{2, 7, TerrainKind::Moss});
    world.enqueue(kr::sim::SetVertexKind{9, 2, TerrainKind::PaleGrass});
    world.enqueue(kr::sim::SetVertexKind{10, 2, TerrainKind::PaleGrass});
    world.tick();
    incremental.update(world.terrainView(), world.lastTerrainDirty());

    TerrainRenderer full = createRenderer(tileset, syntheticStyle());
    full.setTerrain(world.terrainView(), 9);

    for (const float texelScale : {1.0F, 1.25F, 2.0F}) {
        const TerrainCamera camera = cameraAt(6.0F, 5.0F, texelScale);
```
