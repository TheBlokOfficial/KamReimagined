# Golden hashes

**Pin.** `main` at `4638fcc1`. The queue row is `golden-hashes` (`docs/status.md:46` at the pin). The compatibility contract is ADR-0052 and the Layout and hash / Saved logistics flag bullets in `docs/design/terrain-state.md` under Tests to write. Complete [scenario-terrain-orders](scenario-terrain-orders.md) first. Capture on main after that prerequisite, with the simulation and archive verified unchanged from the pin.

## Ordered spec and acceptance

| Order | Spec | Acceptance |
|---|---|---|
| 1 | Freeze one real mission with the existing TSK04 loader, seed and deterministic command schedule. Extend the run from 9,000 to 20,000 ticks. Sample immediately after ticks 100, 200, …, 20,000. | Exactly 200 ordered `(tick, hash)` pairs. Existing same-seed, split/link, non-idle and save/load checks remain. Keep the existing queued mid-run save at tick 4,500 and compare its hash separately so the tick-4,500 golden remains the immediately-after-tick sample. Check every resumed sample strictly after the save against the same table and compare the resumed final bytes against the uninterrupted run. |
| 2 | Freeze the trace from the dedicated local JSON fixture `tests/data/scenarios/local/terrain_edits.json` introduced by the prerequisite. Load and run it through `ScenarioRun`, which schedules the JSON orders through the existing handless terrain commands. | Run to tick 4,800 with a save at 2,400, yielding 48 rows. The prerequisite checks that the scheduled height and kind changes take effect, including at the map edge. Compare the resumed sample suffix and final state. |
| 3 | Capture a small pack-independent world with real setup field writes. Save at tick 0 before `finishSetup()` and again after `finishSetup()` while still at tick 0. | Compare each complete `saveWorld` output byte for byte with its baseline. If capture verifies they match, freeze one shared binary payload and compare both outputs against it. Check tick 0 in both windows and verify the crop changes passability only after setup, using a clear tile that was wolf-passable. Round-trip save equality alone would let a layout change replace both sides. |
| 4 | Pin the two existing authoring behaviors with pack-independent probes in the world-save test. | After a tick has drained setup logistics and reporting, re-place the same ripe wine field (age 255, no stubble). The field/object remain equal, but the result is successful and its `Field` dirty mark is visible after the next tick. To observe pending immediately, compare the pre-replacement and post-replacement state hashes at the same tick, after verifying the initial setup flag has cleared. Check that the corresponding saved logistics flag changes from false to true with unchanged remaining bytes. The field begins immediately after the save header, the `world` marker, tick and seed. Use `BinaryReader::readHeader`, `expectMarker("world")`, `readU32`, `readU64` and `readBool` to verify it. A fresh settled world with a locked footprint rejects a valid wine stage on the locked tile and retains the same immediate hash and original object. Use an in-bounds footprint and a valid stage with a different stage object so the scratch assignment and restoration are exercised. Assert that the cache is unchanged at the probe and no terrain report appears on the next otherwise idle tick. |
| 5 | Verify the existing world schema gold and all new fixtures on the pinned production code before W1. | World save version and current schema fingerprint row stay fixed at 94 and `0x7A5D'DE30'2DCC'939C`. Run the targeted tests and final quick suite through `tools/check.ps1`. After W1, use the same assertions and fixtures. |

**Mission activity gate.** TSK04 is the existing economy harness. At the pin its comments establish farms, its script tries quarry and other building plans, and the test checks a net increase in houses. The source does not establish that a quarry works, a mine operates or a house is destroyed. Before freezing, verify observable quarry and mine work (for example changing deposit or production statistics), successful construction and destruction in the scripted run. Keep the current script where it already supplies coverage. Reuse the initial-world deterministic selection pattern to add a supported order where needed, such as a late `DemolishHouse` targeting a stable known completed owned house. Confirm the quarry, mine, and destruction coverage in the capture run. Capture-time observations must also establish that the relevant tree/stage, Stone-phase, fence, dig and flatten writers are exercised across the traces. Keep the final assertions focused on high-level activity and frozen compatibility. If existing mission conditions fail to permit the complete path without new assets or a large new script, report the gap for a decision before freezing. Existing `quarry_dig_last.json`, `iron_mine_last.json` and `build_demolish.json` offer in-repo fixtures for added coverage only if the mission coverage requirement is explicitly revised. The TSK08 harness is a separate 12,000-tick AI/events test with a disk save and remains unchanged (`tests/content/mission_determinism_test.cpp:310-325,477-526,583-655`).

**Sampling and restart.** Preserve `kHashEvery = 50` for the TSK08 harness by giving TSK04 its own stride. A first-difference check must compare in the direction that detects missing resumed rows, and separately require the expected number of rows. The synthetic scenario has no controllers. `ScenarioRun::advance(1)` issues due scenario orders before stepping and invokes its observer after stepping. Schedule edits by the pre-step `world.tickCount()`, away from the mid-run checkpoint to keep its queue empty. Rebuild `ScenarioRun` after `loadWorld` so its cursor restarts at the loaded tick. The JSON fixture supplies both the terrain and the edit schedule. Its dedicated local harness exercises the archive path directly through the scenario runner.

**Tick 0 semantics.** `finishSetup()` calls `applyTerrainDirty()` without advancing time, consuming the rect or draining logistics. It updates passability and sets `m_logisticsDirty` when the pending rect has a change. Initial `m_logisticsDirty` is already `true` and the archive stores `m_logisticsDirty || !m_tickDirty.empty()` in both windows. The tick path explicitly clears the rect after its passability update and clears logistics after the pass. `scenario_build.cpp:467-472` calls `finishSetup()` before returning a scenario, so its tick-0 save is usable only for the second window. Use the existing synthetic world/field construction from `world_save_test.cpp` for the first window. The purpose of the second mature-field probe is to exercise a post-tick state whose logistics bit had a chance to clear. The new mutators' equal-value no-op, object mask rules, settle/rebuild equivalence, report windows, journals and Stone-only checks belong to the subsequent terrain map. Re-placing an identical field is an existing `World::placeField` behavior above the storage mutators.

**Existing goldens and save entry points.** The TSK04 and TSK08 runs compare runtime-generated sample maps. Scenario file tests compare per-run, replay and resumed hashes but do not freeze checkpoint values (`tests/content/scenario_files_test.cpp:191-200,240-260,283-304,374-401`). The generator already pins one terrain-only hash (`tests/sim/terrain_generator_test.cpp:173-178`) and world-save tests pin a versioned schema fingerprint (`tests/sim/world_save_test.cpp:384,1559-1574`). Use `testing::stateHash`, `testing::saveToMemory` and `sim::loadWorld` for world fixtures. `saveToMemory` delegates to `sim::saveWorld`, the direct world archive tool. The current `.krsave` tool path in TSK08 uses `content::writeSave` and `loadSave`; those container bytes include metadata and controller state, outside the two world-save baselines (`tests/content/mission_determinism_test.cpp:477-526`; `src/content/include/kr/content/save_file.hpp:173-244`).

## Capture and freeze

1. Start from the pin's sim and save code after merging the scenario vocabulary prerequisite, with the frozen installation and normal built packs available to the existing test harness. Check the baseline revision and record the pin, test inputs, sample point, seed, stride and save version next to the fixtures. TSK04 is optional in ordinary runs when game data is missing. Capture requires it to run, so verify the selected test did not skip. No mission source, map or imported pack becomes a fixture.
2. Add the final test entry points and traces. During capture only, use temporary writes inside those tests to emit each sampled tick and 16-digit hex hash in increasing order and each `saveWorld` vector as raw binary to a per-run directory. Use distinct filenames for both windows and compare their full bytes. Capture output from the uninterrupted run only. Invoke through `tools/check.ps1 -Full -Filter '<unique mission test name>|<unique terrain trace test name>|<unique tick-zero test name>'`. `-Full` lets the filtered slow mission run. Keep two independent captures and compare their files byte for byte, including both window files and the sorted hash streams. The existing save/load checks still run during capture. Treat any skip, mismatch, coverage gap or missing fixture as a failed capture.
3. Freeze the resulting 200 and 48 checkpoints as readable C++ arrays in adjacent test fixture headers, with explicit tick or an index-to-tick assertion. Freeze the exact world block as a small synthetic `.bin` fixture with the baseline revision in the test. Remove temporary recording code and its environment variable or directory argument before review. No runtime record/update switch, new tool, or build dependency is needed. The assertions report the first divergent fixture tick and expected/actual value. Compare exact raw bytes with the checked-in payload and report the first differing offset or a size mismatch.
4. Run `tools/check.ps1 -Full -Filter '<mission name>|<terrain trace name>|<tick-zero name>|<authoring test name>|<schema test name>'` from the final test-only diff. Check the output for skips and confirm the fixtures were read from the intended source path. Then run `tools/check.ps1` for the full quick suite. Keep the mission slow tag. Confirm that the final diff contains only tests and synthetic expectations and that no recording path remains.

## Pinned excerpts

**Current sampling constants.** `tests/content/mission_determinism_test.cpp:47-50`

```cpp
    constexpr std::uint64_t kSeed = 20240229;
    constexpr std::uint32_t kTicks = 9000;   // 15 in-game minutes at 10 ticks per second
    constexpr std::uint32_t kHashEvery = 50; // a hash every 5 in-game seconds
    constexpr std::uint32_t kSaveAt = kTicks / 2;
```

**Command schedule and checkpoint capture.** `tests/content/mission_determinism_test.cpp:213-250`

```cpp
    // Issues the script's commands due at `tick` (the save tick's go through issueAtSave instead).
    void issueDue(kr::sim::World& world, const std::vector<ScheduledCommand>& script, std::uint32_t tick) {
        for (const ScheduledCommand& item : script) {
            if (item.tick == tick) {
                world.enqueue(item.hand, item.command);
            }
        }
    }

    // Ticks the world to `until`, issuing the script's commands due at each tick and recording the hash after
    // every kHashEvery-th tick. The schedule is by tick, so a run resumed after a load issues the same.
    void runTo(kr::sim::World& world, const std::vector<ScheduledCommand>& script, std::uint32_t until,
               Hashes& hashes) {
        while (world.tickCount() < until) {
            // The save tick's commands are issued by the caller, before the save, so they are still queued.
            if (world.tickCount() != kSaveAt) {
                issueDue(world, script, world.tickCount());
            }
            world.tick();
            if (world.tickCount() % kHashEvery == 0) {
                hashes[world.tickCount()] = kr::content::testing::stateHash(world);
            }
        }
    }

    // First recorded tick at which the two runs differ, or 0.
    std::uint32_t firstDifference(const Hashes& a, const Hashes& b, std::uint32_t from = 0) {
        for (const auto& [tick, hash] : a) {
            if (tick < from) {
                continue;
            }
            const auto other = b.find(tick);
            if (other == b.end() || other->second != hash) {
                return tick;
            }
        }
        return 0;
    }
```

**Existing queued checkpoint.** `tests/content/mission_determinism_test.cpp:254-274`

```cpp
TEST_CASE("a real mission runs alike twice and across a mid-run save and load",
          "[game][determinism][mission][kam][slow]") {
    if (std::getenv("KR_KAM_REMAKE_DIR") == nullptr || kr::content::testing::gamePackDir().empty()) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }

    // Run A.
    kr::sim::World worldA = loadMission();
    const std::vector<ScheduledCommand> script = makeScript(worldA);
    const std::size_t housesAtStart = worldA.houses().size();
    const std::size_t groupsAtStart = worldA.groups().size();
    Hashes hashesA;
    runTo(worldA, script, kSaveAt, hashesA);
    const std::size_t groupsAtSave = worldA.groups().size();
    issueDue(worldA, script, kSaveAt);
    hashesA[kSaveAt] = kr::content::testing::stateHash(worldA); // the queue is part of the hash
    const std::size_t pendingAtSave = worldA.pendingCommands().size();
    REQUIRE(pendingAtSave >= 4);
    const std::vector<std::byte> savedA = kr::content::testing::saveToMemory(worldA);
    runTo(worldA, script, kTicks, hashesA);
    REQUIRE(hashesA.size() == kTicks / kHashEvery);
```

**Repeated and loaded runs.** `tests/content/mission_determinism_test.cpp:285-308`

```cpp
    // Run B: the same mission, seed and commands from the start.
    kr::sim::World worldB = loadMission();
    Hashes hashesB;
    runTo(worldB, script, kSaveAt, hashesB);
    issueDue(worldB, script, kSaveAt);
    hashesB[kSaveAt] = kr::content::testing::stateHash(worldB);
    runTo(worldB, script, kTicks, hashesB);
    INFO("run B: first differing tick " << firstDifference(hashesA, hashesB));
    CHECK(hashesB == hashesA);

    // Run C: A's world at the half, saved, loaded into a fresh world, saved again, then run on.
    kr::sim::World worldC = loadMission();
    REQUIRE(kr::sim::loadWorld(savedA, worldC) == kr::core::ReadError::None);
    CHECK(worldC.tickCount() == kSaveAt);
    CHECK(worldC.pendingCommands().size() == pendingAtSave);
    CHECK(kr::content::testing::stateHash(worldC) == hashesA.at(kSaveAt));
    CHECK(kr::content::testing::saveToMemory(worldC) == savedA);
    Hashes hashesC;
    runTo(worldC, script, kTicks, hashesC);
    INFO("run C: first differing tick " << firstDifference(hashesC, hashesA, kSaveAt));
    CHECK(firstDifference(hashesC, hashesA, kSaveAt) == 0);
    CHECK(hashesC.size() == (kTicks - kSaveAt) / kHashEvery);
    CHECK(kr::content::testing::saveToMemory(worldC) == kr::content::testing::saveToMemory(worldA));
}
```

**Synthetic fixture and world bytes.** `tests/content/scenario_support.hpp:54-91`

```cpp
    inline Scenario loadScenarioFile(const std::filesystem::path& path) {
        const ScenarioData* loaded = scenarioData();
        if (loaded == nullptr) {
            SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
        }
        auto result = loadScenario(path, loaded->sim, loaded->import, loaded->palette, testLogger());
        INFO(result.error);
        REQUIRE(result.ok());
        return std::move(*result.scenario);
    }

    // A fresh scenario from tests/data/scenarios/<name>.json.
    inline Scenario loadTestScenario(const std::string& name) {
        return loadScenarioFile(std::filesystem::path(KR_TEST_SCENARIOS_DIR) / (name + ".json"));
    }

    // Runs until the world's tickCount() is `tick`.
    inline void runToTick(ScenarioRun& run, const Scenario& scenario, std::uint32_t tick) {
        REQUIRE(scenario.world.tickCount() <= tick);
        run.advance(tick - scenario.world.tickCount());
    }

    inline std::uint64_t stateHash(const sim::World& world) {
        core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    inline std::vector<std::byte> saveToMemory(const sim::World& world) {
        return sim::saveWorld(world);
    }

    // Loads into `scenario.world`; make a new ScenarioRun afterwards.
    inline void loadFromMemory(const std::vector<std::byte>& bytes, Scenario& scenario) {
        const core::ReadError error = sim::loadWorld(bytes, scenario.world);
        REQUIRE(error == core::ReadError::None);
    }

```

**Scenario cursor and command loop.** `src/content/src/scenario_run.cpp:65-95`

```cpp
    std::size_t firstDueOrder(std::span<const ScenarioOrder> orders, std::uint32_t tickCount) noexcept {
        std::size_t index = 0;
        while (index < orders.size() && orders[index].tick < tickCount) {
            ++index;
        }
        return index;
    }

    ScenarioRun::ScenarioRun(Scenario& scenario, CommandSource controllers, std::vector<CommandLogEntry>* log)
        : m_scenario(scenario), m_cursor(firstDueOrder(scenario.orders, scenario.world.tickCount())),
          m_controllers(std::move(controllers)), m_log(log) {
    }

    void ScenarioRun::start() {
        startCommandLoop(m_scenario.world, m_controllers);
    }

    void ScenarioRun::advance(std::uint32_t ticks, const CommandSource& observe) {
        const CommandTick sources{.preTick = [this](sim::World& world) { issueDue(world); },
                                  .log = m_log,
                                  .observe = observe,
                                  .controllers = m_controllers};
        for (std::uint32_t i = 0; i < ticks; ++i) {
            runCommandTick(m_scenario.world, sources);
        }
    }

    void ScenarioRun::issueDue(sim::World& world) {
        issueDueOrders(world, m_scenario.orders, m_scenario.ids, m_cursor);
    }

```

**Observation point.** `src/content/src/command_loop.cpp:12-25`

```cpp
    void runCommandTick(sim::World& world, const CommandTick& sources) {
        if (sources.preTick) {
            sources.preTick(world);
        }
        if (sources.log != nullptr) {
            appendCommandLog(world, *sources.log);
        }
        world.tick();
        if (sources.observe) {
            sources.observe(world);
        }
        if (sources.controllers) {
            sources.controllers(world);
        }
```

**Scenario setup boundary.** `src/content/src/scenario_build.cpp:467-472`

```cpp
        if ((failure = placeFields(file, source, world))) {
            result.error = std::move(failure->text);
            return result;
        }
        // The expectations of tick 0 and the start snapshot read the world as a load of it would rebuild it.
        world.finishSetup();
```

**Tick consumption and logistics.** `src/sim/src/world.cpp:1033-1044`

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
```

**Explicit setup settlement.** `src/sim/src/world.cpp:1074-1088`

```cpp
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

**Canonical logistics archive field.** `src/sim/src/world_save.cpp:157-168`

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

**Authoring probe and mature replacement.** `src/sim/src/world_fields.cpp:96-132`

```cpp
        const FieldEntry entry{.tile = static_cast<std::uint32_t>(m_terrain.tileIndex(tile.x, tile.y)),
                               .kind = kind,
                               .age = age,
                               .stubble = stubble};
        // The rules see the stage's object, since a wine field needs one; the tile keeps its own until then.
        const std::uint8_t before = m_terrain.objectAt(tile.x, tile.y);
        const std::uint8_t object = stages[*stage].keepObject ? before : stages[*stage].object;
        m_terrain.setTileObject(tile.x, tile.y, object);
        const bool allowed = fieldAllowed(entry);
        m_terrain.setTileObject(tile.x, tile.y, before);
        if (!allowed) {
            return false;
        }
        setTreeObject(entry.tile, object, m_tickDirty);
        setField(entry);
        return true;
    }

    void World::setField(const FieldEntry& entry) {
        const auto found = std::ranges::lower_bound(m_fields, entry.tile, {}, &FieldEntry::tile);
        if (found != m_fields.end() && found->tile == entry.tile) {
            if (*found != entry) {
                m_fieldWrites.emplace_back(entry.tile, *found);
            }
            *found = entry;
        } else {
            m_fieldWrites.emplace_back(entry.tile, std::nullopt);
            m_fields.insert(found, entry);
        }
        queueFieldGrowth(entry);
        // Wolves and crabs avoid every field tile; the Field dirty mark below gets the passability updated.
        m_passability.setCropField(entry.tile, true);
        // The renderer draws a field's ground from the registry; the tile's top-left corner covers the tile.
        const auto width = static_cast<std::uint32_t>(m_terrain.width());
        m_tickDirty.include(static_cast<std::int32_t>(entry.tile % width),
                            static_cast<std::int32_t>(entry.tile / width), TerrainDirtyMask::Field);
    }
```

**Existing synthetic field-save fixture.** `tests/sim/world_save_test.cpp:493-523`

```cpp
    // that lacks the fields placed since the last one: a wolf hemmed in by them would step out live only.
    using kr::sim::Passability;
    const auto makeFieldWorld = [] {
        return World(Terrain(16, 16), kSeed, houseTypes(), unitDefinitions(), passabilityRules(), treeRules(),
                     std::vector<kr::data::HouseEconomy>{}, fieldStages());
    };
    // Every tick of the wolf's first stay and first steps, so one save falls just before a step.
    for (std::uint32_t saveTick = 0; saveTick < 24; ++saveTick) {
        CAPTURE(saveTick);
        World original = makeFieldWorld();
        const EntityId<kr::sim::Unit> wolf =
            original.insertUnit(kWolf, kr::sim::kNatureOwner, {8, 8}, Direction::S, 0);
        REQUIRE_FALSE(wolf.empty());
        while (original.tickCount() < saveTick) {
            original.tick();
        }
        const TilePos at = original.units().get(wolf)->tile;
        TilePos field{};
        for (std::int32_t code = 0; code < kr::sim::kDirectionCount; ++code) {
            field = kr::sim::neighbour(at, static_cast<Direction>(code));
            REQUIRE(original.placeField(field, kr::sim::FieldKind::Corn, 0, false));
        }
        const auto bytes = kr::sim::saveWorld(original);
        World loaded = makeFieldWorld();
        REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
        CHECK_FALSE(loaded.passability().passable(field.x, field.y, Passability::Wolf));
        if (saveTick == 0) {
            // Setup ends with finishSetup(), so what reads the world before tick 1 sees the fields too.
            original.finishSetup();
            CHECK_FALSE(original.passability().passable(field.x, field.y, Passability::Wolf));
        }
```

**Current schema gold.** `tests/sim/world_save_test.cpp:384-384`

```cpp
        SaveVersion{94, 0x7A5D'DE30'2DCC'939CULL}, // World m_absentHands and HandAbsent command (8.9j-a)
```

**Existing terrain-only gold.** `tests/sim/terrain_generator_test.cpp:173-178`

```cpp
TEST_CASE("generateTerrain output is pinned for a small seed", "[sim][terrain]") {
    // Golden value: any change to the generator, the RNG or the hash layout changes it. Update it only on
    // purpose.
    const Terrain terrain = generateTerrain({.width = 16, .height = 16, .seed = 42});
    CHECK(terrainHash(terrain) == 0x2979'B899'2F51'66AAULL); // hash layout with tile deposits
}
```

## Read and write estimate

Read only these additional ranges at the pin. The 290 pasted source lines above are excluded from the read column.

| Source | Additional ranges | Unique lines |
|---|---|---|
| `tests/content/mission_determinism_test.cpp` | 1-46, 51-212, 275-284, 310-325, 477-526, 583-655 | 357 |
| `tests/content/scenario_support.hpp` | 1-53, 92-104 | 66 |
| `tests/content/scenario_files_test.cpp` | 191-200, 240-260, 283-304, 374-401 | 81 |
| `src/content/include/kr/content/scenario.hpp` | 1-125 | 125 |
| `tests/data/scenarios/iron_mine_last.json` | 1-39 | 39 |
| `tests/data/scenarios/quarry_dig_last.json` | 1-39 | 39 |
| `tests/data/scenarios/build_demolish.json` | 1-27 | 27 |
| `tests/sim/world_save_test.cpp` | 1-126, 145-226, 485-492, 524-531, 1559-1574 | 240 |
| `src/sim/src/world_save.cpp` | 22-54, 169-230, 542-578 | 132 |
| `src/sim/src/world.cpp` | 87-136, 817-831, 970-1032 | 128 |
| `src/sim/include/kr/sim/world.hpp` | 253-318, 367-374, 725-729, 1043-1049, 1557-1577 | 107 |
| `src/sim/include/kr/sim/terrain.hpp` | 20-115 | 96 |
| `src/sim/include/kr/sim/terrain_dirty.hpp` | 1-67 | 67 |
| `src/sim/include/kr/sim/world_save.hpp` | 14-36 | 23 |
| `src/sim/include/kr/sim/terrain_kind.hpp` | 8-42 | 35 |
| `src/sim/include/kr/sim/command.hpp` | 106-118, 254-299 | 59 |
| `src/sim/src/world_commands.cpp` | 243-309 | 67 |
| `src/sim/src/world_fields.cpp` | 37-95 | 59 |
| `src/sim/src/field_growth.cpp` | 1-38 | 38 |
| `src/sim/src/tree_growth.cpp` | 151-163 | 13 |
| `src/sim/src/terrain.cpp` | 55-94 | 40 |
| `tests/CMakeLists.txt` | 104-158, 271-324 | 109 |
| `tools/check.ps1` | 11-37, 81-115 | 62 |
| `cmake/KrTests.cmake` | 1-22 | 22 |
| `src/core/include/kr/core/archive.hpp` | 90-94, 134-138 | 10 |
| `src/core/include/kr/core/binary_stream.hpp` | 72-99 | 28 |
| `src/core/src/binary_stream.cpp` | 77-84, 180-209 | 38 |
| `tests/content/scenario_run_test.cpp` | 1-22, 106-156 | 73 |
| **Total** | | **2180** |

| File | Work | Lines |
|---|---|---|
| `tests/content/mission_determinism_test.cpp` | TSK04-only cadence, script coverage, golden comparison and separate queued checkpoint checks | 60 |
| `tests/content/mission_golden_hashes.hpp` | 200 checkpoint hashes and provenance | 209 |
| `tests/content/scenario_run_test.cpp` | Load the prerequisite fixture and compare uninterrupted and resumed checkpoints | 60 |
| `tests/content/terrain_edit_golden_hashes.hpp` | 48 checkpoint hashes and provenance | 57 |
| `tests/sim/world_save_test.cpp` | Two tick-zero saves, synthetic fixture loader, and the two focused authoring probes | 75 |
| `tests/data/saves/terrain_setup_v94.bin` | One exact binary block when both windows are identical | 0 text lines |
| `tests/CMakeLists.txt` | Test data directory definition for the existing sim test executable | 1 |
| **Total** | | **462** |

Proposed queue size **`2180/462`**. Counting the 290 excerpt lines as context, a conservative 25 tokens per source or written line plus ~40k fixed overhead gives about 114k tokens against the 150k sonnet budget. The planned work fits one slice. Re-size if establishing the required mission activity needs more than a focused schedule adjustment.
