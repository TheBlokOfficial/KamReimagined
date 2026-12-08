#include "scenario_support.hpp"

#include <kr/content/command_loop.hpp>
#include <kr/content/scenario.hpp>
#include <kr/content/scenario_file.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/sim/command_codec.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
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
            const char* kam = std::getenv("KR_KAM_REMAKE_DIR");
            const fs::path packDir = kr::content::testing::gamePackDir();
            if (kam == nullptr || packDir.empty()) {
                return std::nullopt;
            }
            auto sim = kr::content::loadSimData(KR_ASSETS_DIR, kam);
            REQUIRE(sim.ok());
            auto imported = kr::content::loadImportData(KR_ASSETS_DIR, kam, packDir, *sim.data);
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
                                                 loaded->palette);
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
