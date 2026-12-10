#include "game_packs.hpp"
#include "test_logger.hpp"

#include <kr/content/scenario.hpp>
#include <kr/content/scenario_file.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/sim/passability.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>

namespace fs = std::filesystem;

namespace {

    // Grass with a mountain column at x = 8; a barracks, a serf and nine swordsmen in three columns.
    const std::string kScenario = R"({
  "format": 1,
  "seed": 5,
  "localHand": 0,
  "terrain": {
    "legend": { ".": "grass", "M": "mountain" },
    "rows": [
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M.......",
      "........M......."
    ]
  },
  "players": [ { "hand": 0 }, { "hand": 1 } ],
  "houses": [ { "id": "barracks", "type": "barracks", "owner": 0, "at": [3, 11] } ],
  "units": [ { "id": "serf1", "type": "serf", "owner": 0, "at": [12, 3] } ],
  "groups": [ { "id": "west", "type": "sword_fighter", "owner": 0, "at": [3, 3], "count": 9, "columns": 3, "facing": "E" } ],
  "orders": [ { "tick": 4, "group": "west", "halt": true } ]
})";

    struct Data {
        kr::content::SimData sim;
        kr::content::ImportData import;
        kr::data::ScenarioPalette palette;
    };

    // Everything the translation needs, or nullptr when the runtime packs are not built.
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

    kr::content::ScenarioLoadResult build(const std::string& text) {
        const Data* loaded = data();
        if (loaded == nullptr) {
            SKIP("KR_KAM_REMAKE_DIR is not set");
        }
        const auto parsed = kr::content::parseScenario(text);
        INFO(parsed.error.toString());
        REQUIRE(parsed.ok());
        return kr::content::buildScenario(parsed.scenario, "test.json", loaded->sim, loaded->import,
                                          loaded->palette, kr::content::testing::testLogger());
    }

    std::string replaced(std::string text, const std::string& from, const std::string& to) {
        const std::size_t at = text.find(from);
        REQUIRE(at != std::string::npos);
        return text.replace(at, from.size(), to);
    }

    void expectError(const std::string& from, const std::string& to, const std::string& expected) {
        const auto result = build(replaced(kScenario, from, to));
        INFO(result.error);
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.find("test.json") != std::string::npos);
        CHECK(result.error.find(expected) != std::string::npos);
    }

}

TEST_CASE("a scenario becomes a world with its entities under their ids", "[game][scenario]") {
    const auto result = build(kScenario);
    INFO(result.error);
    REQUIRE(result.ok());
    const kr::content::Scenario& scenario = *result.scenario;
    CHECK(scenario.seed == 5);
    CHECK(scenario.orders.size() == 1);
    REQUIRE(scenario.ids.size() == 3);

    const auto group = std::get<kr::sim::EntityId<kr::sim::Group>>(scenario.ids.find("west")->second);
    const kr::sim::Group* members = scenario.world.groups().get(group);
    REQUIRE(members != nullptr);
    CHECK(members->members.size() == 9);
    CHECK(members->owner == 0);

    const auto house = std::get<kr::sim::EntityId<kr::sim::House>>(scenario.ids.find("barracks")->second);
    CHECK_FALSE(house.empty());
    CHECK(scenario.world.houses().get(house)->owner == 0);
    const auto serf = std::get<kr::sim::EntityId<kr::sim::Unit>>(scenario.ids.find("serf1")->second);
    CHECK(scenario.world.units().get(serf)->tile == kr::sim::TilePos{12, 3});

    // The mountain is not walkable, the grass beside it is.
    CHECK_FALSE(scenario.world.passability().passable(8, 5, kr::sim::Passability::Walk));
    CHECK(scenario.world.passability().passable(6, 5, kr::sim::Passability::Walk));
}

TEST_CASE("a scenario with a name the palette does not know is an error naming the path",
          "[game][scenario]") {
    expectError(R"("M": "mountain")", R"("M": "lava_rock")", "terrain.legend.M.tile");
}

TEST_CASE("a palette tile the installation does not define is an error naming the path", "[game][scenario]") {
    const Data* loaded = data();
    if (loaded == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    kr::content::ImportData trimmed = loaded->import;
    trimmed.tileDefinitions.clear();
    const auto parsed = kr::content::parseScenario(kScenario);
    REQUIRE(parsed.ok());
    const auto result = kr::content::buildScenario(parsed.scenario, "test.json", loaded->sim, trimmed,
                                                   loaded->palette, kr::content::testing::testLogger());
    REQUIRE_FALSE(result.ok());
    CHECK(result.error.find("terrain.legend.") != std::string::npos);
    CHECK(result.error.find("is not defined") != std::string::npos);
}

TEST_CASE("a scenario with a place outside the map is an error naming the path", "[game][scenario]") {
    expectError(R"("at": [12, 3])", R"("at": [12, 30])", "units[0].at");
}

TEST_CASE("house wares with an unknown ware or one the house does not accept are errors naming the path",
          "[game][scenario]") {
    expectError(R"("at": [3, 11])", R"("at": [3, 11], "wares": { "no_such_ware": 1 })",
                "houses[0].wares.no_such_ware");
    // The barracks takes arms, not trunks.
    expectError(R"("at": [3, 11])", R"("at": [3, 11], "wares": { "trunk": 1 })",
                "house does not accept trunk");
}

TEST_CASE("a distribution order gets its table row and slot, and a pair outside the table is an error",
          "[game][scenario]") {
    const std::string halt = R"({ "tick": 4, "group": "west", "halt": true })";
    const auto order = [](const std::string& ware, const std::string& house) {
        return R"({ "tick": 4, "hand": 0, "setWareDistribution": { "ware": ")" + ware + R"(", "house": ")" +
               house + R"(", "value": 4 } })";
    };
    // Row 1 (coal), slot 2 (weapon_smithy) of ware_distribution.json.
    const auto result = build(replaced(kScenario, halt, order("coal", "weapon_smithy")));
    INFO(result.error);
    REQUIRE(result.ok());
    REQUIRE(result.scenario->orders.size() == 1);
    CHECK(result.scenario->orders[0].row == 1);
    CHECK(result.scenario->orders[0].slot == 2);

    // Timber has no slot for the weapon smithy.
    expectError(halt, order("timber", "weapon_smithy"), "orders[0].setWareDistribution");
    expectError(halt, order("stone", "weapon_smithy"), "no distribution for");
}

TEST_CASE("a market's trade and stock are set as plain state and its orders get ware ids",
          "[game][scenario]") {
    std::string text = replaced(kScenario, R"("type": "barracks", "owner": 0, "at": [3, 11] })",
                                R"("type": "marketplace", "owner": 0, "at": [3, 11],
            "market": { "from": "stone", "to": "trunk", "amount": 3 },
            "marketIn": { "stone": 4 }, "marketOut": { "trunk": 2, "timber": 1 } })");
    text = replaced(text, R"({ "tick": 4, "group": "west", "halt": true })",
                    R"({ "tick": 4, "hand": 0, "setMarketWares": { "house": "barracks", "to": "timber" } })");
    const auto result = build(text);
    INFO(result.error);
    REQUIRE(result.ok());
    const kr::content::Scenario& scenario = *result.scenario;
    const auto id = std::get<kr::sim::EntityId<kr::sim::House>>(scenario.ids.find("barracks")->second);
    const kr::sim::House& house = *scenario.world.houses().get(id);
    CHECK(house.marketFrom == 1); // stone
    CHECK(house.marketTo == 0);   // trunk
    CHECK(house.marketAmount == 3);
    // Setup runs no exchange, although In pays for a trade.
    CHECK(house.stock[1] == 4);
    CHECK(house.marketOut[0] == 2);
    CHECK(house.marketOut[2] == 1);
    REQUIRE(scenario.orders.size() == 1);
    CHECK(scenario.orders[0].toWareId == 2); // timber
    CHECK(scenario.orders[0].fromWare.empty());

    // Market stock on another house, and In of a ware that is not From, are errors naming the path.
    expectError(R"("at": [3, 11])", R"("at": [3, 11], "marketOut": { "trunk": 1 })",
                "houses[0].marketOut.trunk");
    std::string notFrom = replaced(text, R"("marketIn": { "stone": 4 })", R"("marketIn": { "trunk": 4 })");
    const auto refused = build(notFrom);
    REQUIRE_FALSE(refused.ok());
    CHECK(refused.error.find("houses[0].marketIn.trunk") != std::string::npos);
}

TEST_CASE("a house the importer rejects is an error, not a missing house", "[game][scenario]") {
    // The barracks' plan lies on the mountain column.
    expectError(R"("at": [3, 11])", R"("at": [9, 11])", "house");
}
