#include "scenario_support.hpp"
#include "terrain_edit_golden_hashes.hpp"
#include "terrain_invariants.hpp"
#include "terrain_work_golden_hashes.hpp"
#include "test_logger.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/content/scenario.hpp>
#include <kr/content/scenario_file.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/sim/command_codec.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace fs = std::filesystem;

namespace {

    // Open grass with nine swordsmen of hand 0 in three columns; the orders are filled in per test.
    const std::string kHead = R"({
  "format": 1,
  "seed": 5,
  "localHand": 0,
  "terrain": {
    "legend": { ".": "grass" },
    "rows": [
      "................",
      "................",
      "................",
      "................",
      "................",
      "................",
      "................",
      "................",
      "................",
      "................",
      "................",
      "................",
      "................"
    ]
  },
  "players": [ { "hand": 0 }, { "hand": 1 } ],
  "groups": [ { "id": "west", "type": "sword_fighter", "owner": 0, "at": [3, 3], "count": 9, "columns": 3, "facing": "E" } ],
  "orders": [)";

    struct Data {
        kr::content::SimData sim;
        kr::content::ImportData import;
        kr::data::ScenarioPalette palette;
    };

    const Data* data() {
        static const std::optional<Data> loaded = []() -> std::optional<Data> {
            const fs::path packDir = kr::content::testing::gamePackDir();
            if (packDir.empty()) {
                return std::nullopt;
            }
            auto sim = kr::content::loadSimData(KR_ASSETS_DIR, packDir);
            REQUIRE(sim.ok());
            auto imported = kr::content::loadImportData(KR_ASSETS_DIR, packDir, *sim.data);
            REQUIRE(imported.ok());
            auto palette = kr::data::readScenarioPalette(fs::path(KR_SCENARIOS_ASSETS_DIR) / "palette.json");
            REQUIRE(palette.ok());
            return Data{std::move(*sim.data), std::move(*imported.data), std::move(palette.palette)};
        }();
        return loaded ? &*loaded : nullptr;
    }

    // The scenario with `orders` (the inside of the JSON array).
    kr::content::Scenario build(const std::string& orders) {
        const Data* loaded = data();
        if (loaded == nullptr) {
            SKIP("KR_KAM_REMAKE_DIR is not set");
        }
        const auto parsed = kr::content::parseScenario(kHead + orders + "]\n}");
        INFO(parsed.error.toString());
        REQUIRE(parsed.ok());
        auto result = kr::content::buildScenario(parsed.scenario, "test.json", loaded->sim, loaded->import,
                                                 loaded->palette, kr::content::testing::testLogger());
        INFO(result.error);
        REQUIRE(result.ok());
        return std::move(*result.scenario);
    }

    kr::sim::TilePos leaderTile(const kr::content::Scenario& scenario) {
        const auto group = std::get<kr::sim::EntityId<kr::sim::Group>>(scenario.ids.find("west")->second);
        const kr::sim::Group* members = scenario.world.groups().get(group);
        REQUIRE(members != nullptr);
        return scenario.world.units().get(members->members.front())->tile;
    }

    std::int32_t distanceTo(kr::sim::TilePos from, kr::sim::TilePos to) {
        return std::abs(from.x - to.x) + std::abs(from.y - to.y);
    }

}

TEST_CASE("an order with tick 0 is queued before the first tick and moves the group", "[game][scenario]") {
    auto scenario = build(R"({ "tick": 0, "group": "west", "walk": [3, 10] })");
    const kr::sim::TilePos start = leaderTile(scenario);
    const kr::sim::TilePos goal{3, 10};

    kr::content::ScenarioRun run(scenario);
    CHECK(run.cursor() == 0);
    run.advance(60);
    CHECK(run.cursor() == 1);
    CHECK(distanceTo(leaderTile(scenario), goal) < distanceTo(start, goal));
}

TEST_CASE("orders of one tick are queued in file order", "[game][scenario]") {
    // Walk, then halt: the halt wins and the group stays. Reversed, the walk wins and the group leaves.
    auto halted = build(R"({ "tick": 0, "group": "west", "walk": [3, 10] },
                          { "tick": 0, "group": "west", "halt": true })");
    auto walking = build(R"({ "tick": 0, "group": "west", "halt": true },
                           { "tick": 0, "group": "west", "walk": [3, 10] })");
    const kr::sim::TilePos start = leaderTile(halted);

    kr::content::ScenarioRun haltedRun(halted);
    haltedRun.advance(40);
    kr::content::ScenarioRun walkingRun(walking);
    walkingRun.advance(40);

    CHECK(leaderTile(halted) == start);
    CHECK(leaderTile(walking) != start);
}

TEST_CASE("local terrain edits apply at their scheduled tick in file order", "[game][scenario]") {
    using kr::content::testing::runToTick;
    auto scenario = kr::content::testing::loadTestScenario("local/terrain_edits");
    const kr::sim::Terrain& terrain = scenario.world.terrain();
    std::vector<kr::content::CommandLogEntry> log;
    kr::content::ScenarioRun run(scenario, {}, &log);
    run.start();

    runToTick(run, scenario, 99);
    CHECK(terrain.heightAt(10, 5) == 0);
    run.advance(1);
    CHECK(terrain.heightAt(10, 5) == 23);

    runToTick(run, scenario, 199);
    CHECK(terrain.kindAt(10, 5) == kr::sim::TerrainKind::Grass);
    run.advance(1);
    CHECK(terrain.kindAt(10, 5) == kr::sim::TerrainKind::Dirt);

    runToTick(run, scenario, 2401);
    CHECK(terrain.heightAt(terrain.width(), 6) == 0);
    run.advance(1);
    CHECK(terrain.heightAt(terrain.width(), 6) == 20);
    runToTick(run, scenario, 2500);
    CHECK(terrain.heightAt(terrain.width(), 6) == 23);
    CHECK(terrain.heightAt(0, 7) == 0);

    REQUIRE(log.size() == 4);
    for (const auto& entry : log) {
        const auto commands = kr::sim::decodeCommands(entry.commands);
        REQUIRE(commands);
        for (const auto& issued : *commands) {
            CHECK(issued.hand == kr::sim::kNoHand);
        }
    }
}

TEST_CASE("local terrain edits reject an unknown terrain kind during load", "[game][scenario]") {
    const auto* data = kr::content::testing::scenarioData();
    if (data == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set or the packs are not built");
    }
    const auto parsed = kr::content::parseScenario(R"({
        "format": 1, "seed": 1,
        "terrain": { "legend": { ".": "grass" }, "rows": [ "....", "...." ] },
        "players": [ { "hand": 0 } ],
        "orders": [ { "tick": 0, "setVertexKind": { "at": [1, 1], "kind": "unknown_kind" } } ]
    })");
    INFO(parsed.error.toString());
    REQUIRE(parsed.ok());
    const auto loaded = kr::content::buildScenario(parsed.scenario, "unknown-kind", data->sim, data->import,
                                                   data->palette, kr::content::testing::testLogger());
    INFO(loaded.error);
    REQUIRE_FALSE(loaded.ok());
    CHECK(loaded.error.find("orders[0].setVertexKind.kind") != std::string::npos);
    CHECK(loaded.error.find("unknown terrain kind 'unknown_kind'") != std::string::npos);
}

TEST_CASE("local terrain edits preserve the world trace across a save", "[game][scenario][determinism]") {
    using kr::content::testing::kTerrainEditHashes;
    using kr::content::testing::loadFromMemory;
    using kr::content::testing::loadTestScenario;
    using kr::content::testing::saveToMemory;
    using kr::content::testing::stateHash;
    constexpr std::uint32_t stride = 100;
    constexpr std::uint32_t saveAt = 2400;
    constexpr std::uint32_t endAt = 4800;
    static_assert(kTerrainEditHashes.size() == endAt / stride);
    auto original = loadTestScenario("local/terrain_edits");
    kr::content::ScenarioRun run(original);
    run.start();

    std::size_t next = 0;
    const auto sample = [&](const kr::sim::World& world) {
        if (world.tickCount() % stride == 0) {
            const auto tick = world.tickCount();
            CAPTURE(tick);
            REQUIRE(next < kTerrainEditHashes.size());
            REQUIRE(tick == (next + 1) * stride);
            REQUIRE(stateHash(world) == kTerrainEditHashes[next]);
            ++next;
        }
    };
    const auto initialVine = original.world.terrain().objectAt(1, 0);
    bool vineChanged = false;
    auto mirror = loadTestScenario("local/terrain_edits");
    kr::content::testing::TerrainInvariants invariants(original.world, mirror.world, 100);
    const auto observe = [&](const kr::sim::World& world) {
        invariants.afterTick(world);
        vineChanged |= world.terrain().objectAt(1, 0) != initialVine;
        sample(world);
    };
    run.advance(saveAt, observe);
    REQUIRE(original.world.pendingCommands().empty());
    const auto saved = saveToMemory(original.world);
    run.advance(endAt - saveAt, observe);
    invariants.check();
    REQUIRE(next == kTerrainEditHashes.size());
    REQUIRE(vineChanged);

    auto resumed = loadTestScenario("local/terrain_edits");
    loadFromMemory(saved, resumed);
    REQUIRE(resumed.world.tickCount() == saveAt);
    CHECK(stateHash(resumed.world) == kTerrainEditHashes[saveAt / stride - 1]);
    CHECK(saveToMemory(resumed.world) == saved);
    next = saveAt / stride;
    kr::content::ScenarioRun resumedRun(resumed);
    resumedRun.advance(endAt - saveAt, sample);
    CHECK(next == kTerrainEditHashes.size());
    CHECK(saveToMemory(resumed.world) == saveToMemory(original.world));
}

TEST_CASE("local terrain work does every kind of terrain write and keeps cache and report current",
          "[game][scenario][determinism][slow]") {
    using kr::content::testing::kTerrainWorkHashes;
    using kr::sim::TilePos;
    auto scenario = kr::content::testing::loadTestScenario("local/terrain_work");
    auto mirror = kr::content::testing::loadTestScenario("local/terrain_work");
    const kr::sim::World& world = scenario.world;
    const kr::sim::Terrain& terrain = world.terrain();
    kr::content::testing::TerrainInvariants invariants(world, mirror.world, 1);

    constexpr std::uint32_t stride = 100;
    constexpr std::uint32_t saveAt = 1400; // houses, fields and roads half built
    constexpr std::uint32_t endAt = 8000;
    static_assert(kTerrainWorkHashes.size() == endAt / stride);
    CHECK(terrain.depositAt(8, 31) != kr::sim::kDepositNone);
    CHECK(terrain.depositAt(21, 35) != kr::sim::kDepositNone);
    std::vector<std::uint64_t> hashes;
    std::vector<std::byte> saved;
    const std::vector<std::uint8_t> heights(terrain.heights().begin(), terrain.heights().end());
    const std::size_t treesAtStart = world.trees().size();
    bool cornPlanned = false;
    bool housePlanned = false;
    bool cornReaped = false;
    bool winePicked = false;
    bool siteStood = false;
    bool sawmillStood = !world.houseAt({36, 10}).empty();
    std::size_t mostTrees = treesAtStart;
    bool felled = false;
    std::map<std::uint32_t, std::uint8_t> plantedObjects;
    bool grew = false;
    kr::content::ScenarioRun run(scenario);
    run.start();
    const auto observe = [&](const kr::sim::World& w) {
        invariants.afterTick(w);
        if (w.tickCount() % stride == 0) {
            hashes.push_back(kr::content::testing::stateHash(w));
        }
        cornPlanned |= !w.plansAt({34, 14}).empty();
        housePlanned |= !w.plansAt({31, 10}).empty();
        const auto corn = w.fieldAt({8, 26});
        const auto wine = w.fieldAt({18, 26});
        cornReaped |= corn && corn->age < 255;
        winePicked |= wine && wine->age < 255;
        const kr::sim::House* site = w.houses().get(w.houseAt({22, 10}));
        siteStood |= site != nullptr && site->buildState != kr::sim::BuildState::Done;
        felled |= w.trees().size() < mostTrees;
        mostTrees = std::max(mostTrees, w.trees().size());
        for (const auto& tree : w.trees()) {
            const auto x = static_cast<std::int32_t>(tree.tile % static_cast<std::uint32_t>(terrain.width()));
            const auto y = static_cast<std::int32_t>(tree.tile / static_cast<std::uint32_t>(terrain.width()));
            if (x >= 34) {
                const auto found = plantedObjects.try_emplace(tree.tile, terrain.objectAt(x, y)).first;
                grew |= found->second != terrain.objectAt(x, y);
            }
        }
    };
    run.advance(saveAt, observe);
    REQUIRE(world.pendingCommands().empty());
    saved = kr::content::testing::saveToMemory(world);
    run.advance(endAt - saveAt, observe);
    invariants.check();

    // Building from the plans.
    CHECK(world.fieldAt({9, 14}).has_value());
    CHECK(world.fieldAt({13, 14}).has_value());
    CHECK(terrain.overlayAt(11, 12) == kr::sim::TileOverlay::Road);
    CHECK(cornPlanned);
    CHECK(housePlanned);
    CHECK_FALSE(world.fieldAt({34, 14}).has_value());
    CHECK(world.houseAt({31, 10}).empty());
    // The school on uneven ground was levelled and finished, the other one demolished while a site.
    const kr::sim::House* school = world.houses().get(world.houseAt({13, 10}));
    REQUIRE(school != nullptr);
    CHECK(school->buildState == kr::sim::BuildState::Done);
    CHECK_FALSE(std::ranges::equal(heights, terrain.heights()));
    CHECK(siteStood);
    CHECK(world.houseAt({22, 10}).empty());
    CHECK(sawmillStood);
    CHECK(world.houseAt({36, 10}).empty());
    CHECK(world.handStats(0).housesSelfDemolished == 1);
    // Harvest, trees and deposits.
    CHECK(cornReaped);
    CHECK(winePicked);
    CHECK(felled);
    CHECK_FALSE(plantedObjects.empty());
    CHECK(grew);
    CHECK(terrain.depositAt(8, 31) == kr::sim::kDepositNone);
    CHECK(terrain.depositAt(21, 35) == kr::sim::kDepositNone);

    auto resumed = kr::content::testing::loadTestScenario("local/terrain_work");
    kr::content::testing::loadFromMemory(saved, resumed);
    kr::content::ScenarioRun resumedRun(resumed);
    resumedRun.advance(endAt - saveAt);
    CHECK(kr::content::testing::saveToMemory(resumed.world) == kr::content::testing::saveToMemory(world));

    // Last, so stale golden values do not stop the checks above.
    CHECK(std::ranges::equal(hashes, kTerrainWorkHashes));
}

TEST_CASE("a resumed run starts at the first order not yet due", "[game][scenario]") {
    auto scenario = build(R"({ "tick": 0, "group": "west", "halt": true },
                            { "tick": 4, "group": "west", "halt": true },
                            { "tick": 4, "group": "west", "halt": true },
                            { "tick": 10, "group": "west", "halt": true })");
    const auto& orders = scenario.orders;
    CHECK(kr::content::firstDueOrder(orders, 0) == 0);
    CHECK(kr::content::firstDueOrder(orders, 1) == 1);
    CHECK(kr::content::firstDueOrder(orders, 4) == 1);
    CHECK(kr::content::firstDueOrder(orders, 5) == 3);
    CHECK(kr::content::firstDueOrder(orders, 11) == 4);

    // A world already at tick 5 (as after loadWorld) gives a run that continues at the order for tick 10.
    for (int i = 0; i < 5; ++i) {
        scenario.world.tick();
    }
    kr::content::ScenarioRun resumed(scenario);
    CHECK(resumed.cursor() == 3);
    resumed.advance(6);
    CHECK(resumed.cursor() == 4);
}

TEST_CASE("a controller's commands are logged and replay without the controller", "[game][scenario]") {
    // ADR-0030 "Single command loop": the controller runs before the first tick and after every tick; what
    // it queues after tick N-1 is in the log entry of tick N, and the start snapshot plus the log alone give
    // the same world.
    auto scenario = build("");
    const auto group = std::get<kr::sim::EntityId<kr::sim::Group>>(scenario.ids.find("west")->second);
    const kr::sim::TilePos start = leaderTile(scenario);
    std::vector<std::uint32_t> calls;
    const kr::content::CommandSource controller = [&](kr::sim::World& world) {
        calls.push_back(world.tickCount());
        if (world.tickCount() == 5) {
            world.enqueue(
                0, kr::sim::OrderGroupWalk{.group = group, .tile = {3, 10}, .direction = std::nullopt});
        }
    };
    const std::vector<std::byte> startSnapshot = kr::content::testing::saveToMemory(scenario.world);
    std::vector<kr::content::CommandLogEntry> log;
    kr::content::ScenarioRun run(scenario, controller, &log);
    run.start();
    run.advance(60);

    REQUIRE(calls.size() == 61);
    CHECK(calls.front() == 0);
    CHECK(calls.back() == 60);
    REQUIRE(log.size() == 1);
    CHECK(log.front().tick == 5);
    const auto logged = kr::sim::decodeCommands(log.front().commands);
    REQUIRE(logged);
    REQUIRE(logged->size() == 1);
    CHECK(logged->front().hand == 0);
    CHECK(std::holds_alternative<kr::sim::OrderGroupWalk>(logged->front().command));
    CHECK(leaderTile(scenario) != start);

    auto replay = build("");
    REQUIRE(kr::content::testing::replayLog(replay, startSnapshot, log, 60, {}));
    CHECK(calls.size() == 61);
    CHECK(kr::content::testing::stateHash(replay.world) == kr::content::testing::stateHash(scenario.world));
    CHECK(leaderTile(replay) == leaderTile(scenario));
}
