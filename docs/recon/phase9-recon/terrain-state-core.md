# terrain-state-core

Mapping pinned to main `4638fcc1eb75dca6df41e223bd3317a3182fe16f`. Scope follows the corrected [terrain-state design](../../design/terrain-state.md), [W1](../../design/core-split.md) and [ADR-0052](../../decisions/0052-terrain-state.md).

## Ordered specification and acceptance

Queue row 11, after row 2 and the pre-change baseline capture. The implementation uses the phase-9 design, ADR-0052 and the pinned signatures below; rebase line references when row 2 moves a caller. The owning core lands before both writer migrations and keeps the existing World facade and tick behavior available on main.

| Order | Specification and integration check |
|---|---|
| 1 | Introduce TerrainState in sim. Hold Terrain, owned PassabilityRules, PassabilityCache, pending/report/published dirty rects. Move these owners from World. Keep TreeAge/FallingTree, field registry, growth wheels and World field journal, JamMeter, fog and logistics flag in World. World read accessors forward const views/references. Rewrite old member reads mechanically. Do not use reference data members as aliases because load builds and move-assigns a different World. Keep a private, World-only migration seam for unconverted raw writes/cache access and legacy dirty accumulation. No general public mutable Terrain access from the World facade. |
| 2 | Implement data setters that skip unchanged writes, tile-top-left marks vs vertex marks, explicit `markField` for legacy unconditional marks and separate pending vs report-only writes. Crop occupancy remains a cache input keyed by tile; the World registry remains authoritative. Object policies must cover the passability-gated tree path separately from a committed report-only Object write. Lock/base/mine-site use report-only invalidation for setup/editor passability display. Keep the two Terrain journals and their contract. |
| 3 | Integrate begin tick (clear Terrain tile/vertex and World field before-journals), settle setup before readers, falling trees → growth → units → commands, step 13 before builder/logistics, drain fog at the end. `settle()` clips `{x0-1,y0-1,x1,y1}` via the cache; signal World to mark logistics for any non-empty pending even when the update returns false, then clear pending. `settleNow(tileRect)` runs immediately even for empty pending and preserves pending and logistics. Merge legacy dirty into the report before clearing it while bridges remain. `finishSetup()` must retain the report for the first tick, with or without a separate setup call. Publish once, then two write-free ticks should report empty. Keep the existing guard effective over both legacy and new pending through the migration. |
| 4 | Preserve schema/save/hash boundaries described below. Keep the successful-load full report immediately accessible through `lastTerrainDirty()`. Expose setup/editor-oriented report consumption and journal clearing in the owner without wiring detached editor screens, removing commands or adding undo. Keep editor resume as a downstream screen integration check. |
| 5 | Focus checks on incremental equals rebuild (including edge, crop occupancy and actual lock/base passability effects), on two pre-first-tick byte windows against the baseline, and on same subsequent hashes after load. Test no-op marks, immediate with and without unrelated pending, setup report once and the load report. Use the existing save-layout sentinel and compare the prior long mission and in-game edit baselines after this cut. |

**Exact archive boundary.** `World::visitFields` is shared by SaveArchive, LoadArchive, HashArchive and SchemaArchive. Keep the `world` marker, tick, seed, then the same single bool in the same slot. Supply `m_logisticsDirty || !pending.empty()` at final cut (also account for the migration buffer when separate); on load restore the flag from the stream into World and start with no pending. Before setup settle the bool sees pending, afterwards it sees the marked logistics flag. Preserve the existing stream of intervening fields and the error checks around `Terrain::visit` at line 297. Terrain’s marker, width, height, heights, kinds, objects, overlays, locks, tile bases, mine sites and deposits are visited in exactly that order, with the same validation. JamMeter follows immediately with its size check, then trees, falling trees, fields and the remaining World fields through the queued commands. Delegate storage visiting without a TerrainState marker, extra bool or new validation affecting the schema. Journals, cache, rules, pending, report and published report are excluded. State hash calls the same visitor. The schema entry point also fingerprints fixed variant alternatives and command/pool samples; neither those nor the checked layout constant change.

`World::visit` loads a temporary World using the destination’s rules, validates, rebuilds caches including crop tiles from loaded fields, reindexes plans, publishes full bounds with the existing `Height | Kind | Overlay` load mask (`state_archive_test.cpp:145-164`), preserves diagnostic logistics policy and move-assigns on success. Scope the privileged mutable Terrain used by deserialization to that path.

The facade cut has the broad mechanical footprint but no writer timing migration. The old direct write paths must compile until the matching writer slice; remove the compatibility seam and switch to the sole `pending.empty()` tick-end assertion after writers B. Integration checks use `tools/check.ps1 -Filter '<terrain/save/world regex>'` and the quick suite per contract. Committed measurements and golden fixtures are prerequisite inputs from their own rows.

## Read and write size

Proposed status size **1656/819**. 279 verbatim excerpt lines below. 1656 additional unique pinned source lines. Each pinned line counts once per slice and excerpts are subtracted. The sparse World read sites include the mechanical accessor migration. At 24 tokens per source/read/write line plus the contract’s fixed 40k, the estimate is **106.1k tokens** versus 150k. Keep this cut intact.

| Additional file | Pinned lines or new section | Lines |
|---|---|---:|
| `src/sim/include/kr/sim/world.hpp` | 92–121, 510–514, 650–653, 726–730, 1485–1500, 1572–1587 | 76 |
| `src/sim/src/world.cpp` | 83–167, 260, 771–772, 776, 968–974, 995–1032, 1053–1064 | 146 |
| `src/sim/src/world_save.cpp` | 16–96, 110–156, 355–374, 410–422, 468–477 | 171 |
| `src/sim/src/terrain.cpp` | 16–117 | 102 |
| `src/sim/src/world_fields.cpp` | 38, 41–42, 46, 50, 59, 62, 73, 77, 87, 96, 101, 103, 105, 127, 129, 136–139, 150, 156, 159–160, 165, 172–224 | 78 |
| `src/sim/include/kr/sim/terrain.hpp` | 155–306 | 152 |
| `src/sim/src/passability.cpp` | 25–80, 167–226 | 116 |
| `src/sim/src/walk_connect.cpp` | 88–145 | 58 |
| `src/sim/include/kr/sim/walk_connect.hpp` | 56–110 | 55 |
| `src/sim/CMakeLists.txt` | 1–28 | 28 |
| `tests/CMakeLists.txt` | 104–152 | 49 |
| `tests/sim/state_archive_test.cpp` | 114–165 | 52 |
| `tests/sim/world_save_test.cpp` | 475–552, 1559–1576 | 96 |
| `tests/sim/world_test.cpp` | 1–143 | 143 |
| `src/game/src/game_session.cpp` | 197–219, 387–407 | 44 |
| `src/game/src/seen_view.cpp` | 118–134 | 17 |
| `src/sim/src/animal_steer.cpp` | 57, 60, 68, 74–75, 162–172 | 16 |
| `src/sim/src/build_assign.cpp` | 115–116 | 2 |
| `src/sim/src/barracks.cpp` | 84, 96, 100, 105–107, 196, 198 | 8 |
| `src/sim/src/combat_fight.cpp` | 190 | 1 |
| `src/sim/src/citizen_home.cpp` | 218, 247–248, 283–285 | 6 |
| `src/sim/src/build_field.cpp` | 58, 68, 73, 76, 85, 95–96, 112, 114, 118, 142, 167–168, 172, 214, 245–246, 248, 253, 263, 279, 282, 301, 304–305 | 25 |
| `src/sim/src/build_hit.cpp` | 79–80, 115, 121 | 4 |
| `src/sim/src/build_dig.cpp` | 86–88, 93, 99, 102, 119, 162 | 8 |
| `src/sim/src/delivery_target.cpp` | 34, 37, 73–74, 101, 197–198 | 7 |
| `src/sim/src/field_growth.cpp` | 64 | 1 |
| `src/sim/src/group_order.cpp` | 129, 152–153, 156, 169, 182–183, 186–187, 192, 200, 206, 617–620 | 16 |
| `src/sim/src/plan.cpp` | 30, 33, 45–46, 76, 97–98, 102, 108, 150, 154–155, 195, 245, 247–249, 315, 320, 339, 346, 350, 370, 373 | 24 |
| `src/sim/src/inn.cpp` | 166–167, 181–182 | 4 |
| `src/sim/src/projectile.cpp` | 229, 243, 313 | 3 |
| `src/sim/src/house_work.cpp` | 328, 333–335, 342–343, 355, 359, 373–375, 389–390, 438, 480–481, 492, 508, 576–577, 619, 628, 641, 645, 649, 679–680, 704, 711, 720, 846, 896, 952 | 33 |
| `src/sim/src/logistics.cpp` | 29–30 | 2 |
| `src/sim/src/terrain_flatten.cpp` | 123 | 1 |
| `src/sim/src/tree_growth.cpp` | 75–78, 84, 88, 95, 98–99, 107, 114–115, 117–118, 132, 134, 152–154, 158, 160–161, 170, 176, 179, 181, 196, 199, 220, 228 | 30 |
| `src/sim/src/unit_interaction.cpp` | 341, 372, 379, 425–427, 438, 537–540, 571–573, 612–613, 718–721, 756–759, 792–793, 798 | 27 |
| `src/sim/src/unit_walk.cpp` | 97, 100–101, 147–148, 154–155, 162, 188, 234, 237–238, 241 | 13 |
| `src/sim/src/world_check.cpp` | 183–184 | 2 |
| `src/sim/src/world_commands.cpp` | 271, 278, 282, 289, 293, 296, 303, 306 | 8 |
| `src/sim/src/world_houses.cpp` | 58, 60, 62, 109, 112–113, 115, 117–118, 279, 350–351, 354–355, 363, 419–420, 425–426, 428, 432, 440–441, 444–445, 448, 537–538, 540, 542, 551, 566 | 32 |

| **Total** | | **1656** |

| Implementation write target | Estimated lines |
|---|---:|
| `src/sim/include/kr/sim/terrain_state.hpp` | 100 |
| `src/sim/src/terrain_state.cpp` | 145 |
| `src/sim/include/kr/sim/world.hpp` | 28 |
| `src/sim/src/world.cpp` | 35 |
| `src/sim/src/world_save.cpp` | 24 |
| `src/sim/src/world_fields.cpp` | 24 |
| `src/sim/include/kr/sim/terrain_dirty.hpp` | 9 |
| `src/sim/CMakeLists.txt` | 1 |
| `tests/sim/terrain_state_test.cpp` | 130 |
| `tests/sim/world_save_test.cpp` | 60 |
| `tests/CMakeLists.txt` | 1 |
| `src/sim/src/build_assign.cpp` | 2 |
| `src/sim/src/barracks.cpp` | 8 |
| `src/sim/src/animal_steer.cpp` | 5 |
| `src/sim/src/combat_fight.cpp` | 1 |
| `src/sim/src/citizen_home.cpp` | 6 |
| `src/sim/src/build_field.cpp` | 25 |
| `src/sim/src/build_hit.cpp` | 4 |
| `src/sim/src/build_dig.cpp` | 8 |
| `src/sim/src/delivery_target.cpp` | 7 |
| `src/sim/src/field_growth.cpp` | 1 |
| `src/sim/src/group_order.cpp` | 16 |
| `src/sim/src/plan.cpp` | 24 |
| `src/sim/src/inn.cpp` | 4 |
| `src/sim/src/projectile.cpp` | 3 |
| `src/sim/src/house_work.cpp` | 33 |
| `src/sim/src/logistics.cpp` | 2 |
| `src/sim/src/terrain_flatten.cpp` | 1 |
| `src/sim/src/tree_growth.cpp` | 30 |
| `src/sim/src/unit_interaction.cpp` | 27 |
| `src/sim/src/unit_walk.cpp` | 13 |
| `src/sim/src/world_check.cpp` | 2 |
| `src/sim/src/world_commands.cpp` | 8 |
| `src/sim/src/world_houses.cpp` | 32 |
| **Total** | **819** |

## Pinned excerpts

### `src/sim/include/kr/sim/world.hpp:260–273`

```cpp
        // Takes the terrain and field writes made since the last tick() (mission setup, tests) into the
        // derived state: the passability cache covers them and the next logistics pass is due, as in a
        // world loaded from a save taken now. Call it after the last setup write when anything reads the
        // world before tick(); tick() runs it first, so no tick reads a cache older than the state. The
        // writes still count as changes of the next tick() in lastTerrainDirty(). Idempotent; deterministic.
        void finishSetup();

        // Number of completed ticks; ticks are numbered from 1, so this is also the number of the last tick.
        [[nodiscard]] std::uint32_t tickCount() const noexcept { return m_tick; }
        [[nodiscard]] std::uint64_t seed() const noexcept { return m_seed; }

        [[nodiscard]] const Terrain& terrain() const noexcept { return m_terrain; }
        [[nodiscard]] TerrainView terrainView() const noexcept { return m_terrain.view(); }
        // Every tree, growing or full, by ascending tile index. State: saved and hashed.
```

### `src/sim/include/kr/sim/world.hpp:1551–1562`

```cpp
        JamMeter m_jam;               // per tile of m_terrain
        FogState m_fog;               // per tile of m_terrain; its viewers are derived
        std::vector<TreeAge> m_trees; // by strictly ascending tile
        std::vector<FallingTree> m_fallingTrees; // in felling order
        std::vector<FieldEntry> m_fields;        // by strictly ascending tile
        // The field registry's change journal, as Terrain::tileWrites: per changing write the tile and its
        // entry before it, in write order. Transient: cleared at the start and drained at the end of a tick.
        std::vector<std::pair<std::uint32_t, std::optional<FieldEntry>>> m_fieldWrites;
        std::vector<IssuedCommand> m_pending; // in enqueue order; saved and hashed
        // Terrain changes of the tick in progress and of the calls since the last tick(); not state.
        TerrainDirty m_tickDirty;
        TerrainDirty m_lastTerrainDirty;
```

### `src/sim/src/world.cpp:975–994`

```cpp
        // Writes between ticks (mission setup, tests) are the starting map, not changes a hand remembers;
        // dropping them keeps the unsaved journals out of the outcome of a save and load.
        m_terrain.clearTileWrites();
        m_terrain.clearVertexWrites();
        m_fieldWrites.clear();
        // A save taken after setup writes loads with a fully rebuilt cache, so the live world must start the
        // tick from the same cache, or the two read different passability in this tick. The writes stay in
        // m_tickDirty, so the consumers still learn of them from this tick's lastTerrainDirty().
        finishSetup();

        // Before everything else (ADR-0011 pkt 2), so a hit's outcome in this tick does not depend on slots.
        regenerateHitPoints();
        // Trees grow before the units act (economy-g1-production.md T7); a stage that changes passability
        // reaches the cache with the commands' changes at the end of the tick.
        // Falls end first, as in KaM Remake's terrain update (KM_Terrain.pas:5434-5436).
        TerrainDirty& dirty = m_tickDirty;
        updateFallingTrees(dirty);
        growTrees(dirty);
        // Fields grow right after the trees, before the units (economy-g3-production.md F3).
        growFields(dirty);
```

### `src/sim/src/world.cpp:1033–1052`

```cpp
        m_lastTerrainDirty = dirty;
        sweepUnits();
        // L14: the logistics pass comes after the update.
        applyTerrainDirty();
        m_tickDirty = {};
        // A3 (#35): every tick, after the passability update, before the logistics pass.
        updateBuilderAssignment();
        // L14, ADR-0015 pkt 10: after the commands, the sweep and the components, before the snapshot.
        if (logisticsDue()) {
            updateLogistics();
            m_logisticsDirty = false;
        }
        // ADR-0025: after every change to the hand statistics, so a goal is decided in the tick it is met.
        updateGoals();
        // ADR-0031 slot 15b: the mission events see the goals' result of this tick.
        updateEvents();
        // ADR-0025 G6: the charts read the tick's final statistics.
        sampleCharts();
        // Last of the tick's writes.
        rememberChangedTiles();
```

### `src/sim/src/world.cpp:1065–1088`

```cpp
        // Step 13 rule: terrain changes after the passability update would miss it until the next tick.
        assert(m_tickDirty.empty() && "World: terrain changed after the passability update");
        std::swap(m_previousSnapshot, m_currentSnapshot);
        m_currentSnapshot.capture(m_units, m_unitDefinitions.types, m_deliveries, m_houses, m_houseEconomy,
                                  0);
        matchSnapshotSizes();
        m_projectileSnapshot.capture(m_projectiles, m_tick);
    }

    void World::finishSetup() {
        applyTerrainDirty();
    }

    void World::applyTerrainDirty() {
        if (m_tickDirty.empty()) {
            return;
        }
        // A vertex is a corner of the four tiles around it.
        const auto& rect = m_tickDirty.rect;
        m_passability.update(m_terrain, m_passabilityRules,
                             TileRect{rect.x0 - 1, rect.y0 - 1, rect.x1, rect.y1});
        // L14: a route may open or close.
        markLogisticsDirty();
    }
```

### `src/sim/src/world_save.cpp:157–168`

```cpp
    template <class Ar, class Self> void World::visitFields(Ar& ar, Self& self) {
        ar.marker("world");
        ar.value(self.m_tick);
        ar.value(self.m_seed);
        // L14: a load resumes the pass schedule of the uninterrupted run. Writes since the last tick() make
        // the pass due once finishSetup() takes them in; a loaded world has none to take in, so it gets the
        // mark from the save.
        bool logisticsDirty = self.m_logisticsDirty || !self.m_tickDirty.empty();
        ar.value(logisticsDirty);
        if constexpr (Ar::kLoading) {
            self.m_logisticsDirty = logisticsDirty;
        }
```

### `src/sim/src/world_save.cpp:294–350`

```cpp
        if (!ar.ok()) {
            return;
        }
        Terrain::visit(ar, self.m_terrain);
        if (!ar.ok()) {
            return;
        }
        JamMeter::visit(ar, self.m_jam);
        ar.check(self.m_jam.size() == self.m_terrain.locks().size());
        if (!ar.ok()) {
            return;
        }
        ar.marker("trees");
        const auto tiles = static_cast<std::uint32_t>(self.m_terrain.objects().size());
        auto treeCount = static_cast<std::uint32_t>(self.m_trees.size());
        ar.count(treeCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_trees.resize(treeCount);
            }
        }
        for (std::size_t i = 0; i < self.m_trees.size() && ar.ok(); ++i) {
            auto& tree = self.m_trees[i];
            ar.value(tree.tile);
            ar.value(tree.age);
            // Strictly ascending tiles on the map: the growth wheel and the lookups rely on it.
            ar.check(tree.tile < tiles && (i == 0 || self.m_trees[i - 1].tile < tree.tile));
        }
        auto fallingCount = static_cast<std::uint32_t>(self.m_fallingTrees.size());
        ar.count(fallingCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_fallingTrees.resize(fallingCount);
            }
        }
        for (auto& falling : self.m_fallingTrees) {
            ar.value(falling.tile);
            ar.value(falling.dueTick);
            ar.value(falling.stump);
            ar.check(falling.tile < tiles);
        }
        ar.marker("fields");
        auto fieldCount = static_cast<std::uint32_t>(self.m_fields.size());
        ar.count(fieldCount, tiles);
        if constexpr (Ar::kLoading) {
            if (ar.ok()) {
                self.m_fields.resize(fieldCount);
            }
        }
        for (std::size_t i = 0; i < self.m_fields.size() && ar.ok(); ++i) {
            auto& field = self.m_fields[i];
            ar.value(field.tile);
            ar.value(field.kind);
            ar.value(field.age);
            ar.value(field.stubble);
            // The terrain (objects, locks) is loaded already.
            ar.check(self.fieldAllowed(field) && (i == 0 || self.m_fields[i - 1].tile < field.tile));
```

### `src/sim/src/world_save.cpp:542–577`

```cpp
    template <class Ar, class Self> void World::visit(Ar& ar, Self& self) {
        if constexpr (Ar::kLoading) {
            // The seed and the movement mode are read with the rest of the state.
            World loaded(Terrain(1, 1), self.m_seed, self.m_houseTypes, self.m_unitDefinitions,
                         self.m_passabilityRules, self.m_treeRules, self.m_houseEconomy, self.m_fieldStages,
                         self.m_wares, self.m_marketRatios, self.m_wareDistribution);
            visitFields(ar, loaded);
            if (ar.ok()) {
                loaded.rebuildCaches();
                // A source whose stamp covers tiles its hand never explored is no state the sim produces.
                ar.check(loaded.m_fog.viewersMatchSources(loaded.m_houseTypes));
            }
            if (ar.ok()) {
                loaded.rebuildPlanIndex();
                // Every vertex may differ from what consumers built before the load.
                const Terrain& terrain = loaded.m_terrain;
                loaded.m_lastTerrainDirty = TerrainDirty{
                    .rect = {0, 0, terrain.vertexWidth(), terrain.vertexHeight()},
                    .mask = TerrainDirtyMask::Height | TerrainDirtyMask::Kind | TerrainDirtyMask::Overlay};
                loaded.m_logisticsEveryTick = self.m_logisticsEveryTick;
                self = std::move(loaded);
            }
        } else {
            visitFields(ar, self);
        }
    }

    template void World::visit<core::SaveArchive, const World>(core::SaveArchive&, const World&);
    template void World::visit<core::LoadArchive, World>(core::LoadArchive&, World&);
    template void World::visit<core::HashArchive, const World>(core::HashArchive&, const World&);
    template void World::visit<core::SchemaArchive, const World>(core::SchemaArchive&, const World&);

    void World::hashState(core::StateHasher& hasher) const noexcept {
        core::HashArchive archive(hasher);
        visit(archive, *this);
    }
```

### `src/sim/src/terrain.cpp:118–171`

```cpp
    template <class Ar, class Self> void Terrain::visitFields(Ar& ar, Self& self) {
        ar.marker("terrain");
        ar.value(self.m_width);
        ar.value(self.m_height);
        ar.check(self.m_width >= 1 && self.m_width <= kMaxEdge && self.m_height >= 1 &&
                 self.m_height <= kMaxEdge);
        if (!ar.ok()) {
            return;
        }
        const std::size_t vertexCount =
            static_cast<std::size_t>(self.vertexWidth()) * static_cast<std::size_t>(self.vertexHeight());
        const std::size_t tileCount =
            static_cast<std::size_t>(self.m_width) * static_cast<std::size_t>(self.m_height);
        ar.bytes(self.m_heights, vertexCount);
        ar.bytes(self.m_kinds, vertexCount);
        ar.bytes(self.m_objects, tileCount);
        ar.bytes(self.m_overlays, tileCount);
        ar.bytes(self.m_locks, tileCount);
        ar.bytes(self.m_tileBases, tileCount);
        ar.bytes(self.m_mineSites, tileCount);
        ar.bytes(self.m_deposits, tileCount);
        ar.check(self.m_heights.size() == vertexCount && self.m_kinds.size() == vertexCount &&
                 self.m_objects.size() == tileCount && self.m_overlays.size() == tileCount &&
                 self.m_locks.size() == tileCount && self.m_tileBases.size() == tileCount &&
                 self.m_mineSites.size() == tileCount && self.m_deposits.size() == tileCount);
        // Heights and objects accept every byte value; the other arrays do not.
        if constexpr (Ar::kLoading) {
            ar.check(std::ranges::all_of(self.m_kinds, isValidTerrainKind));
            ar.check(
                std::ranges::all_of(self.m_overlays, [](std::uint8_t v) { return v <= kTileOverlayMax; }));
            ar.check(std::ranges::all_of(self.m_locks, [](std::uint8_t v) { return v <= kTileLockMax; }));
            ar.check(std::ranges::all_of(self.m_tileBases, isValidTileBase));
            ar.check(std::ranges::all_of(self.m_mineSites,
                                         [](std::uint8_t v) { return (v & ~kMineSiteMask) == 0; }));
            ar.check(std::ranges::all_of(self.m_deposits, isValidDeposit));
        }
    }

    template <class Ar, class Self> void Terrain::visit(Ar& ar, Self& self) {
        if constexpr (Ar::kLoading) {
            Terrain loaded(1, 1);
            visitFields(ar, loaded);
            if (ar.ok()) {
                self = std::move(loaded);
            }
        } else {
            visitFields(ar, self);
        }
    }

    template void Terrain::visit<core::SaveArchive, const Terrain>(core::SaveArchive&, const Terrain&);
    template void Terrain::visit<core::LoadArchive, Terrain>(core::LoadArchive&, Terrain&);
    template void Terrain::visit<core::HashArchive, const Terrain>(core::HashArchive&, const Terrain&);
    template void Terrain::visit<core::SchemaArchive, const Terrain>(core::SchemaArchive&, const Terrain&);
```

### `src/sim/include/kr/sim/terrain_dirty.hpp:8–16`

```cpp
    enum class TerrainDirtyMask : std::uint8_t {
        None = 0,
        Height = 1U << 0U,
        Kind = 1U << 1U,
        Object = 1U << 2U,  // a tile object changed in a way that changes the tile's passability
        Overlay = 1U << 3U, // a tile overlay (road, dug earth) changed
        Field = 1U << 4U,   // a field registry entry was set or removed (its ground is the stage's tile)
        Deposit = 1U << 5U, // a tile's deposit changed
    };
```

### `src/sim/include/kr/sim/terrain_dirty.hpp:46–66`

```cpp
    // Vertices whose state changed during one tick (ADR-0004, point 13), merged into one bounding rectangle.
    // Only the changed vertices are covered; consumers widen it for anything derived from neighbours (e.g.
    // lighting).
    struct TerrainDirty {
        VertexRect rect;
        TerrainDirtyMask mask = TerrainDirtyMask::None;

        [[nodiscard]] constexpr bool empty() const noexcept { return mask == TerrainDirtyMask::None; }

        constexpr void include(std::int32_t x, std::int32_t y, TerrainDirtyMask bits) noexcept {
            if (empty()) {
                rect = {x, y, x + 1, y + 1};
            } else {
                rect = {std::min(rect.x0, x), std::min(rect.y0, y), std::max(rect.x1, x + 1),
                        std::max(rect.y1, y + 1)};
            }
            mask |= bits;
        }

        friend constexpr bool operator==(const TerrainDirty&, const TerrainDirty&) = default;
    };
```
