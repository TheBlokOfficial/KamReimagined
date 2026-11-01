#include <kr/data/scenario_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

using kr::data::parseScenario;
using kr::data::ScenarioOrderKind;
using kr::data::UnitDirection;

namespace {

    // The example of the design note (scenario-tests.md E2), extended with the remaining order kinds.
    const std::string kExample = R"({
  "format": 1,
  "description": "Nine swordsmen march east through a one-tile mountain pass.",
  "seed": 1,
  "localHand": 0,
  "terrain": {
    "legend": { ".": "grass", "M": "mountain", "T": { "tile": "grass", "object": "tree" }, "1": { "tile": "grass", "height": 30 }, "7": { "tile": 7, "object": 12 } },
    "rows": [
      "........MMMMMM..........",
      "........MM..MM..........",
      "........................"
    ]
  },
  "players": [ { "hand": 0 }, { "hand": 1, "allyOf": [0] } ],
  "houses": [ { "id": "barracks", "type": "barracks", "owner": 0, "at": [4, 10] } ],
  "units": [ { "id": "serf1", "type": "serf", "owner": 0, "at": [2, 2] } ],
  "groups": [ { "id": "west", "type": "sword_fighter", "owner": 0, "at": [3, 8], "count": 9, "columns": 3, "facing": "E" } ],
  "orders": [
    { "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" },
    { "tick": 10, "group": "west", "formation": { "turn": -1, "rows": 2 } },
    { "tick": 20, "group": "west", "attackUnit": "serf1" },
    { "tick": 20, "group": "west", "attackHouse": "barracks" },
    { "tick": 30, "group": "west", "halt": true },
    { "tick": 40, "group": "west", "storm": true }
  ]
})";

    std::string replaced(std::string text, const std::string& from, const std::string& to) {
        const std::size_t at = text.find(from);
        REQUIRE(at != std::string::npos);
        return text.replace(at, from.size(), to);
    }

    // Parses the example with one fragment changed and expects an error mentioning `expected`.
    void expectError(const std::string& from, const std::string& to, const std::string& expected) {
        const auto result = parseScenario(replaced(kExample, from, to));
        INFO(result.error.toString());
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.message.find(expected) != std::string::npos);
        CHECK(result.error.line > 0);
    }

}

TEST_CASE("scenario file: the design note example parses into names and numbers", "[data][scenario]") {
    const auto result = parseScenario(kExample);
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& s = result.scenario;

    CHECK(s.seed == 1);
    CHECK(s.localHand == 0);
    CHECK(s.terrain.width() == 24);
    CHECK(s.terrain.height() == 3);
    REQUIRE(s.terrain.legend.size() == 5);
    CHECK(s.terrain.find('.')->tile.name == "grass");
    CHECK(s.terrain.find('T')->object->name == "tree");
    CHECK(s.terrain.find('1')->height == 30);
    CHECK(s.terrain.find('7')->tile.isNumber);
    CHECK(s.terrain.find('7')->tile.number == 7);
    CHECK(s.terrain.find('7')->object->number == 12);
    CHECK(s.terrain.find('x') == nullptr);

    REQUIRE(s.players.size() == 2);
    CHECK(s.players[1].hand == 1);
    CHECK(s.players[1].allyOf == std::vector<std::uint8_t>{0});
    REQUIRE(s.houses.size() == 1);
    CHECK(s.houses[0].type == "barracks");
    CHECK(s.houses[0].at.x == 4);
    CHECK(s.houses[0].at.y == 10);
    REQUIRE(s.groups.size() == 1);
    CHECK(s.groups[0].id == "west");
    CHECK(s.groups[0].count == 9);
    CHECK(s.groups[0].columns == 3);
    CHECK(s.groups[0].facing == UnitDirection::E);

    REQUIRE(s.orders.size() == 6);
    CHECK(s.orders[0].kind == ScenarioOrderKind::Walk);
    CHECK(s.orders[0].walkTo.x == 20);
    CHECK(s.orders[0].facing == UnitDirection::E);
    CHECK(s.orders[1].kind == ScenarioOrderKind::Formation);
    CHECK(s.orders[1].turn == -1);
    CHECK(s.orders[1].rows == 2);
    CHECK(s.orders[2].target == "serf1");
    CHECK(s.orders[3].kind == ScenarioOrderKind::AttackHouse);
    CHECK(s.orders[5].kind == ScenarioOrderKind::Storm);
    CHECK(s.orders[5].tick == 40);
}

TEST_CASE("scenario file: a minimal file has defaults and no entities", "[data][scenario]") {
    const auto result = parseScenario(
        R"({"format": 1, "seed": 5, "terrain": {"legend": {".": "grass"}, "rows": ["..", ".."]}})");
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.scenario.localHand == 0);
    CHECK(result.scenario.description.empty());
    CHECK(result.scenario.orders.empty());
}

TEST_CASE("scenario file: errors name the JSON path", "[data][scenario]") {
    SECTION("unknown key at the top level and in an entry") {
        expectError(R"("seed": 1,)", R"("seed": 1, "sead": 2,)", "unknown key 'sead'");
        expectError(R"("count": 9,)", R"("count": 9, "colour": "red",)", "groups[0]: unknown key 'colour'");
    }
    SECTION("wrong type") {
        expectError(R"("count": 9)", R"("count": "nine")", "groups[0].count must be an integer");
        expectError(R"("format": 1)", R"("format": 2)", "unsupported format 2");
    }
    SECTION("grid character outside the legend, with row and column") {
        expectError(R"("........................"
    ])",
                    R"("..............X........."
    ])",
                    "terrain.rows[2]: character 'X' at row 2, column 14 is not in the legend");
    }
    SECTION("rows of different length") {
        expectError(R"("........................"
    ])",
                    R"(".........."
    ])",
                    "terrain.rows[2]: row 2 has 10 tiles, the first row has 24");
    }
    SECTION("decreasing tick") {
        expectError(R"("tick": 30,)", R"("tick": 5,)", "orders[4].tick: ticks must not decrease");
    }
    SECTION("duplicate id across houses, units and groups") {
        expectError(R"("id": "serf1")", R"("id": "barracks")", "units[0].id: duplicate id 'barracks'");
    }
    SECTION("facing outside the compass") {
        expectError(R"("facing": "E" } ],)", R"("facing": "EE" } ],)", "groups[0].facing");
        expectError(R"("walk": [20, 8], "facing": "E")", R"("walk": [20, 8], "facing": "up")",
                    "orders[0].facing");
    }
    SECTION("order with no kind or with two kinds") {
        expectError(R"("halt": true)", R"("tick2": 1)", "unknown key 'tick2'");
        expectError(R"({ "tick": 30, "group": "west", "halt": true })", R"({ "tick": 30, "group": "west" })",
                    "orders[4]: needs exactly one of");
        expectError(R"("halt": true)", R"("halt": true, "storm": true)", "orders[4]: needs exactly one of");
    }
    SECTION("references to ids that do not exist or have the wrong kind") {
        expectError(R"("walk": [20, 8], "facing": "E" })",
                    R"("walk": [20, 8], "facing": "E" })"
                    R"(, { "tick": 10, "group": "east", "halt": true })",
                    "unknown id 'east'");
        expectError(R"("attackUnit": "serf1")", R"("attackUnit": "ghost")",
                    "orders[2].attackUnit: unknown id 'ghost'");
        expectError(R"("attackHouse": "barracks")", R"("attackHouse": "serf1")",
                    "orders[3].attackHouse: id 'serf1' is a unit");
    }
    SECTION("fields the simulation cannot hold yet are unsupported, not ignored") {
        expectError(R"("owner": 0, "at": [4, 10] })", R"("owner": 0, "at": [4, 10], "stock": {"wood": 3} })",
                    "houses[0].stock: unsupported");
        expectError(R"({ "hand": 0 })", R"({ "hand": 0, "controller": "ai" })",
                    "players[0].controller: unsupported");
    }
}
