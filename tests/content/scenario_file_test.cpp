#include <kr/content/scenario_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

using kr::content::parseScenario;
using kr::content::ScenarioDeliveryMode;
using kr::content::ScenarioField;
using kr::content::ScenarioHouseState;
using kr::content::ScenarioLock;
using kr::content::ScenarioOrderKind;
using kr::content::ScenarioOverlay;
using kr::content::ScenarioPlan;
using kr::content::ScenarioSubjectKind;
using kr::content::ScenarioThought;
using kr::content::ScenarioTimeKind;
using kr::content::ScenarioWoodcutterMode;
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

namespace {

    // The example with pass conditions, checks and the file flags added before the orders.
    // A function, not a constant: `replaced` uses REQUIRE, which needs a running test.
    std::string withExpect() {
        return replaced(kExample, R"("orders": [)", R"(
  "slow": true,
  "knownBug": "the group stalls at the pass",
  "checks": { "stallTicks": 300, "maxStalls": { "ticks": 30, "count": 2 } },
  "expect": [
    { "at": 5, "group": "west", "alive": 9, "orderDone": true, "onSlots": true, "inside": [0, 0, 5, 5],
      "pushbacksMax": 7 },
    { "by": 50, "group": "west", "aliveMin": 1, "aliveMax": 8,
      "distance": { "house": "barracks", "min100": 100, "max100": 800 } },
    { "during": [10, 20], "unit": "serf1", "alive": true, "onTile": [2, 2], "position": [250, 300] },
    { "at": 60, "unit": "serf1", "alive": false, "inside": [1, 1, 3, 3] },
    { "by": 70, "house": "barracks", "destroyed": true, "damageAtLeast": 40, "damageAtMost": 90 },
    { "at": 1, "group": "west", "alive": 0, "distance": { "tile": [3, 4], "max100": 250 } },
    { "by": 30, "group": "west", "movedSince": 10, "projectilesMin": 2 },
    { "at": 80, "house": "barracks", "outputMin": { "sword": 1, "axe": 0 }, "inputMax": { "leather": 3 } },
    { "at": 90, "area": [1, 1, 5, 5], "treesMin": 1, "treesMax": 4, "saplingsMax": 2 },
    { "at": 95, "unit": "serf1", "insideHouse": true },
    { "at": 96, "house": "barracks", "exhausted": "fishTooFar" },
    { "at": 97, "tile": [4, 2], "overlay": "dig2", "lock": "roadWork", "field": "wine", "fieldStage": 3,
      "fieldAge": 30, "object": 17, "houseState": "stone", "progressMin": 5, "progressMax": 9, "healthMin": 0,
      "healthMax": 100, "plan": "none", "deposit": "stone:5", "kind": "tkStone" },
    { "at": 98, "tile": [4, 2], "deposit": "none", "passable": { "crab": false, "walk": true } },
    { "at": 99, "tile": [4, 2], "deposit": "gold:exhausted" }
  ],
  "orders": [)");
    }

    void expectExpectError(const std::string& from, const std::string& to, const std::string& expected) {
        const auto result = parseScenario(replaced(withExpect(), from, to));
        INFO(result.error.toString());
        REQUIRE_FALSE(result.ok());
        CHECK(result.error.message.find(expected) != std::string::npos);
        CHECK(result.error.line > 0);
    }

}

TEST_CASE("scenario file: expectations, checks and flags parse into the structs", "[data][scenario]") {
    const auto result = parseScenario(withExpect());
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& s = result.scenario;

    CHECK(s.slow);
    CHECK(s.knownBug == "the group stalls at the pass");
    CHECK(s.checks.stallTicks == 300);
    CHECK(s.checks.stall);
    REQUIRE(s.checks.maxStalls);
    CHECK(s.checks.maxStalls->ticks == 30);
    CHECK(s.checks.maxStalls->count == 2);

    REQUIRE(s.expect.size() == 14);
    const auto& at = s.expect[0];
    CHECK(at.group.pushbacksMax == 7);
    CHECK(at.time == ScenarioTimeKind::At);
    CHECK(at.tick == 5);
    CHECK(at.lastTick == 5);
    CHECK(at.subject == ScenarioSubjectKind::Group);
    CHECK(at.id == "west");
    CHECK(at.group.alive == 9);
    CHECK_FALSE(at.group.aliveMin);
    CHECK(at.group.orderDone == true);
    CHECK(at.group.onSlots == true);
    REQUIRE(at.group.inside);
    CHECK(at.group.inside->x1 == 5);
    CHECK_FALSE(at.group.distance);

    const auto& by = s.expect[1];
    CHECK(by.time == ScenarioTimeKind::By);
    CHECK(by.tick == 50);
    CHECK(by.group.aliveMin == 1);
    CHECK(by.group.aliveMax == 8);
    REQUIRE(by.group.distance);
    CHECK(by.group.distance->house == "barracks");
    CHECK(by.group.distance->min100 == 100);
    CHECK(by.group.distance->max100 == 800);

    const auto& during = s.expect[2];
    CHECK(during.time == ScenarioTimeKind::During);
    CHECK(during.tick == 10);
    CHECK(during.lastTick == 20);
    CHECK(during.subject == ScenarioSubjectKind::Unit);
    CHECK(during.unit.alive == true);
    REQUIRE(during.unit.onTile);
    CHECK(during.unit.onTile->y == 2);
    REQUIRE(during.unit.position);
    CHECK(during.unit.position->x == 250);
    CHECK(during.unit.position->y == 300);

    CHECK(s.expect[3].unit.alive == false);
    CHECK(s.expect[3].unit.inside->y0 == 1);

    const auto& house = s.expect[4];
    CHECK(house.subject == ScenarioSubjectKind::House);
    CHECK(house.house.destroyed == true);
    CHECK(house.house.damageAtLeast == 40);
    CHECK(house.house.damageAtMost == 90);
    CHECK_FALSE(house.house.exhausted);
    CHECK(s.expect[10].house.exhausted == kr::content::ScenarioExhaustion::FishTooFar);

    CHECK(s.expect[6].group.movedSince == 10);
    CHECK(s.expect[6].group.projectilesMin == 2);
    CHECK_FALSE(s.expect[0].group.movedSince);

    const auto& tile = s.expect[5].group.distance;
    REQUIRE(tile);
    CHECK(tile->house.empty());
    CHECK(tile->tile.x == 3);
    CHECK_FALSE(tile->min100);

    // A file without the sections keeps the defaults.
    const auto plain = parseScenario(kExample);
    REQUIRE(plain.ok());
    CHECK(plain.scenario.expect.empty());
    CHECK_FALSE(plain.scenario.checks.stallTicks);
    CHECK(plain.scenario.checks.stall);
    CHECK_FALSE(plain.scenario.slow);
    CHECK(plain.scenario.knownBug.empty());
}

TEST_CASE("scenario file: ware, area and insideHouse vocabulary parses", "[data][scenario]") {
    const auto result =
        parseScenario(replaced(withExpect(), R"("owner": 0, "at": [4, 10] })",
                               R"("owner": 0, "at": [4, 10], "wares": { "wood": 5, "stone": 2 } })"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& s = result.scenario;

    REQUIRE(s.houses[0].wares.size() == 2);
    CHECK(s.houses[0].wares[0].ware == "wood");
    CHECK(s.houses[0].wares[0].count == 5);
    CHECK(s.houses[0].wares[1].ware == "stone");
    CHECK(s.houses[0].wares[1].count == 2);

    REQUIRE(s.expect.size() == 14);
    const auto& wares = s.expect[7];
    CHECK(wares.subject == ScenarioSubjectKind::House);
    REQUIRE(wares.house.outputMin.size() == 2);
    CHECK(wares.house.outputMin[0].ware == "sword");
    CHECK(wares.house.outputMin[1].count == 0); // a condition may name a count of 0, a house ware may not
    REQUIRE(wares.house.inputMax.size() == 1);
    CHECK(wares.house.inputMax[0].count == 3);
    CHECK(wares.house.outputMax.empty());
    CHECK(wares.house.inputMin.empty());

    const auto& area = s.expect[8];
    CHECK(area.subject == ScenarioSubjectKind::Area);
    CHECK(area.id.empty());
    CHECK(area.area.rect.x0 == 1);
    CHECK(area.area.rect.y1 == 5);
    CHECK(area.area.treesMin == 1);
    CHECK(area.area.treesMax == 4);
    CHECK_FALSE(area.area.saplingsMin);
    CHECK(area.area.saplingsMax == 2);

    CHECK(s.expect[9].unit.insideHouse == true);

    const auto& tile = s.expect[11];
    CHECK(tile.subject == ScenarioSubjectKind::Tile);
    CHECK(tile.id.empty());
    CHECK(tile.tile.tile.x == 4);
    CHECK(tile.tile.tile.y == 2);
    CHECK(tile.tile.overlay == ScenarioOverlay::Dig2);
    CHECK(tile.tile.lock == ScenarioLock::RoadWork);
    CHECK(tile.tile.field == ScenarioField::Wine);
    CHECK(tile.tile.fieldStage == 3);
    CHECK(tile.tile.fieldAge == 30);
    CHECK(tile.tile.object == 17);
    CHECK(tile.tile.houseState == ScenarioHouseState::Stone);
    CHECK(tile.tile.progressMin == 5);
    CHECK(tile.tile.progressMax == 9);
    CHECK(tile.tile.healthMin == 0);
    CHECK(tile.tile.healthMax == 100);
    CHECK(tile.tile.plan == ScenarioPlan::None);
    REQUIRE(tile.tile.deposit);
    CHECK_FALSE(tile.tile.deposit->none);
    CHECK(tile.tile.deposit->deposit == kr::data::Deposit{kr::data::DepositResource::Stone, 5, false});
    CHECK(tile.tile.kind == "tkStone");
    REQUIRE(s.expect[12].tile.deposit);
    CHECK(s.expect[12].tile.deposit->none);
    CHECK(s.expect[12].tile.passable[0] == true);
    CHECK_FALSE(s.expect[12].tile.passable[1].has_value());
    CHECK_FALSE(s.expect[12].tile.passable[2].has_value());
    CHECK(s.expect[12].tile.passable[3] == false);
    REQUIRE(s.expect[13].tile.deposit);
    CHECK(s.expect[13].tile.deposit->deposit == kr::data::Deposit{kr::data::DepositResource::Gold, 0, true});
}

TEST_CASE("scenario file: fishCount parses on a unit and as a unit condition", "[data][scenario]") {
    const auto withFish = [](const std::string& count, const std::string& condition) {
        return replaced(replaced(withExpect(), R"("owner": 0, "at": [2, 2] })",
                                 R"("owner": 0, "at": [2, 2], "fishCount": )" + count + " }"),
                        R"("unit": "serf1", "insideHouse": true })",
                        R"("unit": "serf1", "fishCount": )" + condition + " }");
    };
    const auto result = parseScenario(withFish("3", "2"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.scenario.units[0].fishCount == 3);
    CHECK(result.scenario.expect[9].unit.fishCount == 2);

    for (const char* bad : {"0", "256"}) {
        const auto unitResult = parseScenario(withFish(bad, "2"));
        REQUIRE_FALSE(unitResult.ok());
        CHECK(unitResult.error.message.find("units[0].fishCount") != std::string::npos);
        const auto conditionResult = parseScenario(withFish("3", bad));
        REQUIRE_FALSE(conditionResult.ok());
        CHECK(conditionResult.error.message.find("expect[9].fishCount") != std::string::npos);
    }
}

TEST_CASE("scenario file: condition and count vocabulary", "[data][scenario]") {
    const auto file = [](const std::string& units, const std::string& groups, const std::string& expect) {
        return R"({ "format": 1, "description": "x", "seed": 1, "localHand": 0,
  "terrain": { "legend": { ".": "grass" }, "rows": [ "...." ] }, "players": [ { "hand": 0 } ],
  "units": [)" +
               units + R"(], "groups": [)" + groups + R"(], "expect": [)" + expect + "] }";
    };
    const std::string serf = R"({ "id": "s", "type": "serf", "owner": 0, "at": [1, 1])";
    const std::string group = R"({ "id": "g", "type": "militia", "owner": 0, "at": [2, 2], "count": 3,
        "columns": 1, "facing": "N")";
    const std::string unitExpect = R"({ "at": 1, "unit": "s", )";
    const std::string groupExpect = R"({ "at": 1, "group": "g", )";

    const auto result = parseScenario(file(
        serf + R"(, "condition": 300 })", group + R"(, "conditions": [1, 2, 3] })",
        unitExpect + R"("condition": 300 }, )" + unitExpect + R"("conditionMin": 1, "conditionMax": 5 }, )" +
            groupExpect + R"("conditionMin": 1, "conditionMax": 5 }, )" +
            R"({ "at": 1, "units": "serf", "owner": 0, "in": [0, 0, 3, 3], "min": 1, "max": 2 }, )" +
            R"({ "at": 1, "groups": "militia", "min": 1 }, )" + unitExpect + R"("thought": "eat" }, )" +
            R"({ "at": 1, "units": "serf", "conditionMin": 1, "conditionMax": 359, "thought": "death", "min": 0 })"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& s = result.scenario;
    CHECK(s.units[0].condition == 300);
    CHECK_FALSE(s.groups[0].condition);
    CHECK(s.groups[0].conditions == std::vector<std::int32_t>{1, 2, 3});
    CHECK(s.expect[0].unit.condition == 300);
    CHECK(s.expect[1].unit.conditionMin == 1);
    CHECK(s.expect[1].unit.conditionMax == 5);
    CHECK(s.expect[2].group.conditionMax == 5);
    CHECK(s.expect[3].subject == ScenarioSubjectKind::Units);
    CHECK(s.expect[3].count.type == "serf");
    CHECK(s.expect[3].count.owner == 0);
    CHECK(s.expect[3].count.in->x1 == 3);
    CHECK(s.expect[3].count.max == 2);
    CHECK(s.expect[4].subject == ScenarioSubjectKind::Groups);
    CHECK_FALSE(s.expect[4].count.max);
    CHECK(s.expect[5].unit.thought == ScenarioThought::Eat);
    CHECK(s.expect[6].count.thought == ScenarioThought::Death);
    CHECK(s.expect[6].count.conditionMax == 359);

    const auto rejects = [&](const std::string& units, const std::string& groups, const std::string& expect,
                             const std::string& expected) {
        const auto bad = parseScenario(file(units, groups, expect));
        REQUIRE_FALSE(bad.ok());
        INFO(bad.error.toString());
        CHECK(bad.error.message.find(expected) != std::string::npos);
    };
    const std::string okExpect = unitExpect + R"("alive": true })";
    rejects(serf + R"(, "condition": -1 })", "", okExpect, "units[0].condition");
    rejects(serf + " }", group + R"(, "conditions": [1, 2] })", okExpect, "groups[0].conditions");
    rejects(serf + " }", group + R"(, "conditions": [1, 2, -3] })", okExpect, "groups[0].conditions[2]");
    rejects(serf + " }", group + R"(, "condition": 5, "conditions": [1, 2, 3] })", okExpect,
            "groups[0].conditions: cannot go with condition");
    rejects(serf + " }", "", unitExpect + R"("condition": 5, "conditionMin": 1 })", "expect[0].condition");
    rejects(serf + " }", "", unitExpect + R"("conditionMin": 9, "conditionMax": 1 })",
            "expect[0].conditionMin: must not exceed conditionMax");
    rejects(serf + " }", group + " }", groupExpect + R"("conditionMin": 9, "conditionMax": 1 })",
            "expect[0].conditionMin: must not exceed conditionMax");
    rejects(serf + " }", "", unitExpect + R"("thought": "hungry" })", "expect[0].thought");
    rejects(serf + " }", "", R"({ "at": 1, "units": "serf", "thought": "sad", "min": 1 })",
            "expect[0].thought");
    rejects(serf + " }", group + " }", groupExpect + R"("thought": "eat" })",
            "expect[0].thought: is not a condition");
    rejects(serf + " }", "",
            R"({ "at": 1, "units": "serf", "conditionMin": 9, "conditionMax": 1, "min": 1 })",
            "expect[0].conditionMin: must not exceed conditionMax");
    rejects(serf + " }", "", R"({ "at": 1, "units": "serf", "owner": 0 })", "expect[0]: needs min or max");
    rejects(serf + " }", "", R"({ "at": 1, "units": "serf", "min": 3, "max": 2 })",
            "expect[0].min: must not exceed max");
    rejects(serf + " }", "", R"({ "at": 1, "units": "serf", "min": 1, "condition": 5 })",
            "expect[0].condition: is not a condition of a units");
}

TEST_CASE("scenario file: a unit's insideHouse names a house", "[data][scenario]") {
    const auto file = [](const std::string& inside) {
        return R"({ "format": 1, "description": "x", "seed": 1, "localHand": 0,
  "terrain": { "legend": { ".": "grass" }, "rows": [ "...." ] }, "players": [ { "hand": 0 } ],
  "houses": [ { "id": "store", "type": "store", "owner": 0, "at": [2, 2] } ],
  "units": [ { "id": "s", "type": "serf", "owner": 0, "at": [1, 1])" +
               inside + R"( }, { "id": "t", "type": "serf", "owner": 0, "at": [0, 0] } ] })";
    };
    const auto result = parseScenario(file(R"(, "insideHouse": "store")"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.scenario.units[0].insideHouse == "store");
    CHECK(result.scenario.units[1].insideHouse.empty());

    const auto rejects = [&](const std::string& inside, const std::string& expected) {
        const auto bad = parseScenario(file(inside));
        REQUIRE_FALSE(bad.ok());
        INFO(bad.error.toString());
        CHECK(bad.error.message.find(expected) != std::string::npos);
    };
    rejects(R"(, "insideHouse": "inn")", "units[0].insideHouse: unknown id 'inn'");
    rejects(R"(, "insideHouse": "s")", "units[0].insideHouse: id 's' is a unit");
    rejects(R"(, "insideHouse": 3)", "units[0].insideHouse");
}

TEST_CASE("scenario file: beastAges parses on a house and as a house condition", "[data][scenario]") {
    const auto withAges = [](const std::string& setup, const std::string& condition) {
        return replaced(replaced(withExpect(), R"("owner": 0, "at": [4, 10] })",
                                 R"("owner": 0, "at": [4, 10], "beastAges": )" + setup + " }"),
                        R"("house": "barracks", "exhausted": "fishTooFar" })",
                        R"("house": "barracks", "beastAges": )" + condition + " }");
    };
    const auto result = parseScenario(withAges("[0, 1, 2, 3, 0]", "[3, 3, 0, 1, 2]"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.scenario.houses[0].beastAges == kr::content::ScenarioBeastAges{0, 1, 2, 3, 0});
    CHECK(result.scenario.expect[10].house.beastAges == kr::content::ScenarioBeastAges{3, 3, 0, 1, 2});

    for (const char* bad : {"[0, 1, 2, 3]", "[0, 1, 2, 3, 0, 1]", "[0, 1, 2, 3, 4]"}) {
        const auto houseResult = parseScenario(withAges(bad, "[0, 0, 0, 0, 0]"));
        REQUIRE_FALSE(houseResult.ok());
        CHECK(houseResult.error.message.find("houses[0].beastAges") != std::string::npos);
        const auto conditionResult = parseScenario(withAges("[0, 0, 0, 0, 0]", bad));
        REQUIRE_FALSE(conditionResult.ok());
        CHECK(conditionResult.error.message.find("expect[10].beastAges") != std::string::npos);
    }
}

TEST_CASE("scenario file: the fields setup list parses and rejects bad entries", "[data][scenario]") {
    const std::string anchor = R"("players": [)";
    const auto withFields = [&](const std::string& list) {
        return replaced(kExample, anchor, R"("fields": )" + list + ",\n  " + anchor);
    };
    const auto result = parseScenario(withFields(
        R"([ { "at": [3, 1], "kind": "corn", "age": 12 }, { "at": [4, 1], "kind": "wine", "age": 255, "stubble": false },
             { "at": [5, 1], "kind": "corn", "age": 0, "stubble": true } ])"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& fields = result.scenario.fields;
    REQUIRE(fields.size() == 3);
    CHECK(fields[0].at.x == 3);
    CHECK(fields[0].kind == ScenarioField::Corn);
    CHECK(fields[0].age == 12);
    CHECK_FALSE(fields[0].stubble);
    CHECK(fields[1].kind == ScenarioField::Wine);
    CHECK(fields[1].age == 255);
    CHECK(fields[2].stubble);

    const auto rejected = [&](const std::string& list, const std::string& expected) {
        const auto bad = parseScenario(withFields(list));
        INFO(bad.error.toString());
        REQUIRE_FALSE(bad.ok());
        CHECK(bad.error.message.find(expected) != std::string::npos);
    };
    rejected(R"([ { "at": [3, 1], "kind": "rye", "age": 1 } ])", "fields[0].kind");
    rejected(R"([ { "at": [3, 1], "kind": "none", "age": 1 } ])", "fields[0].kind");
    rejected(R"([ { "at": [3, 1], "kind": "corn", "age": 256 } ])", "fields[0].age");
    rejected(R"([ { "at": [3, 1], "kind": "corn" } ])", "age");
    rejected(R"([ { "at": [3, 1], "kind": "corn", "age": 1, "ripe": true } ])", "unknown key 'ripe'");
}

TEST_CASE("scenario file: expectation errors name the JSON path", "[data][scenario]") {
    SECTION("unknown key") {
        expectExpectError(R"("alive": 9,)", R"("alive": 9, "colour": 1,)", "expect[0]: unknown key 'colour'");
    }
    SECTION("two subjects or two time keys") {
        expectExpectError(
            R"({ "at": 5, "group": "west",)", R"({ "at": 5, "group": "west", "unit": "serf1",)",
            "expect[0]: needs exactly one of group, unit, house, area, tile, units, groups, hand (found 2)");
        expectExpectError(R"({ "at": 5, "group": "west",)", R"({ "at": 5, "by": 6, "group": "west",)",
                          "expect[0]: needs exactly one of at, by, during (found 2)");
    }
    SECTION("condition not valid for the subject kind") {
        expectExpectError(R"("destroyed": true,)", R"("destroyed": true, "onSlots": true,)",
                          "expect[4].onSlots: is not a condition of a house");
        expectExpectError(R"("onTile": [2, 2])", R"("onTile": [2, 2], "orderDone": true)",
                          "expect[2].orderDone: is not a condition of a unit");
    }
    SECTION("an entry without a condition") {
        expectExpectError(
            R"({ "by": 70, "house": "barracks", "destroyed": true, "damageAtLeast": 40, "damageAtMost": 90 })",
            R"({ "by": 70, "house": "barracks" })", "expect[4]: needs at least one condition");
    }
    SECTION("unknown id or an id of another kind") {
        expectExpectError(R"("unit": "serf1", "alive": true)", R"("unit": "ghost", "alive": true)",
                          "expect[2].unit: unknown id 'ghost'");
        expectExpectError(R"("house": "barracks", "destroyed")", R"("house": "serf1", "destroyed")",
                          "expect[4].house: id 'serf1' is a unit");
        expectExpectError(R"("house": "barracks", "min100")", R"("house": "serf1", "min100")",
                          "expect[1].distance.house: id 'serf1' is a unit");
    }
    SECTION("bad ranges and values") {
        expectExpectError(R"("during": [10, 20])", R"("during": [20, 10])",
                          "expect[2].during: the first tick");
        expectExpectError(R"("at": 5,)", R"("at": -5,)", "expect[0].at");
        expectExpectError(R"("inside": [0, 0, 5, 5])", R"("inside": [6, 0, 5, 5])",
                          "expect[0].inside: must have x0");
        expectExpectError(R"("aliveMin": 1, "aliveMax": 8)", R"("aliveMin": 9, "aliveMax": 8)",
                          "expect[1].aliveMin: must not exceed aliveMax");
        expectExpectError(R"("alive": 9,)", R"("alive": 9, "aliveMax": 9,)",
                          "expect[0].alive: is the exact count");
        expectExpectError(R"("tile": [3, 4], "max100": 250)", R"("tile": [3, 4])",
                          "expect[5].distance: needs min100, max100 or both");
        expectExpectError(R"("damageAtMost": 90)", R"("damageAtMost": 30)",
                          "expect[4].damageAtLeast: must not exceed damageAtMost");
        expectExpectError(R"("movedSince": 10)", R"("movedSince": 31)",
                          "expect[6].movedSince: must not be after the last tick");
        expectExpectError(R"("projectilesMin": 2)", R"("projectilesMin": 0)", "expect[6].projectilesMin");
        expectExpectError(R"("damageAtMost": 90)", R"("damageAtMost": 90, "movedSince": 1)",
                          "expect[4].movedSince: is not a condition of a house");
    }
    SECTION("economy conditions") {
        expectExpectError(R"("outputMin": { "sword": 1, "axe": 0 })", R"("outputMin": {})",
                          "expect[7].outputMin: must not be empty");
        expectExpectError(R"("inputMax": { "leather": 3 })", R"("inputMax": { "leather": 3, "leather": 4 })",
                          "expect[7].inputMax.leather: duplicate ware");
        expectExpectError(R"("inputMax": { "leather": 3 })", R"("inputMax": { "leather": -1 })",
                          "expect[7].inputMax.leather");
        expectExpectError(R"("alive": 9,)", R"("alive": 9, "outputMin": { "sword": 1 },)",
                          "expect[0].outputMin: is not a condition of a group");
        expectExpectError(R"("treesMin": 1, "treesMax": 4)", R"("treesMin": 5, "treesMax": 4)",
                          "expect[8].treesMin: must not exceed treesMax");
        expectExpectError(R"("saplingsMax": 2)", R"("saplingsMin": 3, "saplingsMax": 2)",
                          "expect[8].saplingsMin: must not exceed saplingsMax");
        expectExpectError(R"("area": [1, 1, 5, 5])", R"("area": [1, 1, 5])",
                          "expect[8].area: must be [x0, y0, x1, y1]");
        expectExpectError(R"("treesMin": 1,)", R"("treesMin": 1, "alive": 1,)",
                          "expect[8].alive: is not a condition of an area");
        expectExpectError(R"("area": [1, 1, 5, 5], "treesMin": 1, "treesMax": 4, "saplingsMax": 2)",
                          R"("area": [1, 1, 5, 5])", "expect[8]: needs at least one condition");
        expectExpectError(R"("insideHouse": true)", R"("insideHouse": 1)", "expect[9].insideHouse");
        expectExpectError(R"("insideHouse": true)", R"("insideHouse": true, "treesMin": 1)",
                          "expect[9].treesMin: is not a condition of a unit");
        expectExpectError(R"("exhausted": "fishTooFar")", R"("exhausted": true)", "expect[10].exhausted");
        expectExpectError(R"("exhausted": "fishTooFar")", R"("exhausted": "fish")", "expect[10].exhausted");
    }
    SECTION("tile conditions") {
        expectExpectError(R"("overlay": "dig2")", R"("overlay": "dig5")", "expect[11].overlay");
        expectExpectError(R"("plan": "none")", R"("plan": "bridge")", "expect[11].plan");
        expectExpectError(R"("plan": "none")", R"("plan": "none", "passable": {})",
                          "expect[11].passable: must not be empty");
        expectExpectError(R"("plan": "none")", R"("plan": "none", "passable": { "horse": true })",
                          "expect[11].passable");
        expectExpectError(R"("plan": "none")", R"("plan": "none", "passable": { "wolf": 1 })",
                          "expect[11].passable.wolf");
        expectExpectError(R"("deposit": "stone:5")", R"("deposit": "stone:6")", "expect[11].deposit");
        expectExpectError(R"("deposit": "stone:5")", R"("deposit": "coal:exhausted")", "expect[11].deposit");
        expectExpectError(R"("deposit": "stone:5")", R"("deposit": "clay:1")", "expect[11].deposit");
        expectExpectError(R"("fieldStage": 3)", R"("fieldStage": 256)", "expect[11].fieldStage");
        expectExpectError(R"("fieldAge": 30)", R"("fieldAge": 256)", "expect[11].fieldAge");
        expectExpectError(R"("progressMin": 5, "progressMax": 9)", R"("progressMin": 10, "progressMax": 9)",
                          "expect[11].progressMin: must not exceed progressMax");
        expectExpectError(R"("healthMin": 0,)", R"("healthMin": 101,)",
                          "expect[11].healthMin: must not exceed healthMax");
        expectExpectError(R"("tile": [4, 2],)", R"("tile": [4],)", "expect[11].tile: must be [x, y]");
        expectExpectError(R"("destroyed": true,)", R"("destroyed": true, "overlay": "road",)",
                          "expect[4].overlay: is not a condition of a house");
        expectExpectError(R"("plan": "none")", R"("plan": "none", "destroyed": true)",
                          "expect[11].destroyed: is not a condition of a tile");
    }
    SECTION("checks and flags") {
        expectExpectError(R"("stallTicks": 300)", R"("stallTicks": 0)", "checks.stallTicks");
        expectExpectError(R"("stallTicks": 300)", R"("stallTicks": 300, "stall": false)",
                          "checks.stallTicks: has no effect");
        expectExpectError(R"("ticks": 30,)", R"("ticks": 0,)", "checks.maxStalls.ticks");
        expectExpectError(R"("ticks": 30, "count": 2)", R"("ticks": 30)",
                          "checks.maxStalls.count: is required");
        expectExpectError(R"("ticks": 30, "count": 2)", R"("ticks": 30, "count": 2, "extra": 1)", "extra");
        expectExpectError(R"("pushbacksMax": 7)", R"("pushbacksMax": 70000)", "expect[0].pushbacksMax");
        expectExpectError(R"("knownBug": "the group stalls at the pass")", R"("knownBug": "")",
                          "knownBug must be a non-empty string");
        expectExpectError(R"("slow": true)", R"("slow": 1)", "slow");
    }
}

TEST_CASE("scenario file: a malformed terrain block is rejected", "[data][scenario]") {
    const auto terrain = [](const std::string& body) {
        return parseScenario(R"({"format": 1, "seed": 5, "terrain": )" + body + "}");
    };
    CHECK(terrain(R"({"legend": {".": "grass"}, "rows": [".."]})").ok());
    CHECK_FALSE(terrain(R"({"legend": {".": "grass"}, "rows": []})").ok());
    CHECK_FALSE(terrain(R"({"legend": {".": "grass"}, "rows": [""]})").ok());
    CHECK_FALSE(terrain(R"({"legend": {".": "grass", ".": "mountain"}, "rows": [".."]})").ok());
    CHECK_FALSE(terrain(R"({"legend": {"..": "grass"}, "rows": [".."]})").ok());
    CHECK_FALSE(terrain(R"({"legend": {" ": "grass"}, "rows": ["  "]})").ok());
    CHECK_FALSE(terrain(R"({"legend": {}, "rows": [".."]})").ok());
    CHECK_FALSE(terrain(R"({"rows": [".."]})").ok());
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

TEST_CASE("scenario file: roads parse into tiles and a bad tile names its path", "[data][scenario]") {
    const std::string head =
        R"({"format": 1, "seed": 5, "terrain": {"legend": {".": "grass"}, "rows": ["..", ".."]})";
    const auto good = parseScenario(head + R"(, "roads": [[0, 1], [1, 1]]})");
    INFO(good.error.toString());
    REQUIRE(good.ok());
    REQUIRE(good.scenario.roads.size() == 2);
    CHECK(good.scenario.roads[1].x == 1);
    CHECK(good.scenario.roads[1].y == 1);

    const auto bad = parseScenario(head + R"(, "roads": [[0, 1], [1]]})");
    REQUIRE_FALSE(bad.ok());
    CHECK(bad.error.message.find("roads[1]: must be [x, y]") != std::string::npos);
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
    SECTION("house wares: shape errors") {
        const std::string from = R"("owner": 0, "at": [4, 10] })";
        expectError(from, R"("owner": 0, "at": [4, 10], "wares": {} })",
                    "houses[0].wares: must not be empty");
        expectError(from, R"("owner": 0, "at": [4, 10], "wares": {"sword": 0} })", "houses[0].wares.sword");
        expectError(from, R"("owner": 0, "at": [4, 10], "wares": {"sword": 1, "sword": 2} })",
                    "houses[0].wares.sword: duplicate ware");
        expectError(from, R"("owner": 0, "at": [4, 10], "wares": [1] })", "houses[0].wares");
        expectError(from, R"("owner": 0, "at": [4, 10], "stock": {"wood": 3} })",
                    "houses[0]: unknown key 'stock'");
    }
    SECTION("fields the simulation cannot hold yet are unsupported, not ignored") {
        expectError(R"("owner": 0, "at": [4, 10] })", R"("owner": 0, "at": [4, 10], "construction": 2 })",
                    "houses[0].construction: unsupported");
        expectError(R"({ "hand": 0 })", R"({ "hand": 0, "controller": "ai" })",
                    "players[0].controller: unsupported");
    }
}

TEST_CASE("scenario file: hand orders parse into plan fields", "[data][scenario]") {
    const std::string tail = R"(
  "orders": [
    { "tick": 0, "hand": 0, "housePlan": { "type": "sawmill", "at": [4, 10] } },
    { "tick": 1, "hand": 1, "fieldPlan": { "kind": "wine", "at": [5, 6] } },
    { "tick": 2, "hand": 0, "removeHousePlan": { "at": [4, 10] } },
    { "tick": 3, "hand": 0, "removeFieldPlan": { "at": [5, 6] } },
    { "tick": 4, "hand": 0, "repair": { "house": "barracks", "on": true } },
    { "tick": 5, "group": "west", "halt": true }
  ]
})";
    const auto result = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + tail);
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& orders = result.scenario.orders;
    REQUIRE(orders.size() == 6);
    CHECK(orders[0].kind == ScenarioOrderKind::PlaceHousePlan);
    CHECK(orders[0].hand == 0);
    CHECK(orders[0].houseType == "sawmill");
    CHECK(orders[0].at.x == 4);
    CHECK(orders[0].at.y == 10);
    CHECK(orders[1].kind == ScenarioOrderKind::AddFieldPlan);
    CHECK(orders[1].hand == 1);
    CHECK(orders[1].field == kr::content::ScenarioFieldKind::Wine);
    CHECK(orders[2].kind == ScenarioOrderKind::RemoveHousePlan);
    CHECK(orders[3].kind == ScenarioOrderKind::RemoveFieldPlan);
    CHECK(orders[3].at.x == 5);
    CHECK(orders[4].kind == ScenarioOrderKind::Repair);
    CHECK(orders[4].target == "barracks");
    CHECK(orders[4].on);
    CHECK_FALSE(orders[5].hand.has_value());
}

TEST_CASE("scenario file: group and hand orders do not mix", "[data][scenario]") {
    const std::string walk = R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })";
    expectError(walk, R"({ "tick": 10, "group": "west", "fieldPlan": { "kind": "road", "at": [1, 1] } })",
                "a plan order is given with hand");
    expectError(walk, R"({ "tick": 10, "hand": 0, "walk": [20, 8] })", "a group order is given with group");
    expectError(walk, R"({ "tick": 10, "group": "west", "hand": 0, "walk": [20, 8] })", "found both");
    expectError(walk, R"({ "tick": 10, "walk": [20, 8] })", "found neither");
    expectError(walk, R"({ "tick": 10, "hand": 300, "fieldPlan": { "kind": "road", "at": [1, 1] } })",
                "hand");
}

TEST_CASE("scenario file: a kill order takes a unit id and neither group nor hand", "[data][scenario]") {
    const std::string halt = R"({ "tick": 30, "group": "west", "halt": true })";
    const auto good = parseScenario(replaced(kExample, halt, R"({ "tick": 30, "kill": "serf1" })"));
    INFO(good.error.toString());
    REQUIRE(good.ok());
    const auto& order = good.scenario.orders[4];
    CHECK(order.kind == ScenarioOrderKind::Kill);
    CHECK(order.target == "serf1");
    CHECK(order.tick == 30);
    CHECK_FALSE(order.hand.has_value());
    CHECK(order.group.empty());

    expectError(halt, R"({ "tick": 30, "group": "west", "kill": "serf1" })", "neither group nor hand");
    expectError(halt, R"({ "tick": 30, "hand": 0, "kill": "serf1" })", "neither group nor hand");
    expectError(halt, R"({ "tick": 30, "kill": "ghost" })", "orders[4].kill: unknown id 'ghost'");
    expectError(halt, R"({ "tick": 30, "kill": "west" })", "orders[4].kill: id 'west' is a group");
    expectError(halt, R"({ "tick": 30, "kill": 7 })", "orders[4].kill");
    expectError(halt, R"({ "tick": 30, "kill": "serf1", "halt": true })", "needs exactly one of");
}

TEST_CASE("scenario file: a handLeft order takes a hand number and neither group nor hand",
          "[data][scenario]") {
    const std::string halt = R"({ "tick": 30, "group": "west", "halt": true })";
    const auto good = parseScenario(replaced(kExample, halt, R"({ "tick": 30, "handLeft": 200 })"));
    INFO(good.error.toString());
    REQUIRE(good.ok());
    const auto& order = good.scenario.orders[4];
    CHECK(order.kind == ScenarioOrderKind::HandLeft);
    CHECK(order.leftTarget == 200);
    CHECK_FALSE(order.hand.has_value());
    CHECK(order.group.empty());

    expectError(halt, R"({ "tick": 30, "hand": 0, "handLeft": 1 })",
                "a handLeft order is given with neither group nor hand");
    expectError(halt, R"({ "tick": 30, "group": "west", "handLeft": 1 })", "neither group nor hand");
    expectError(halt, R"({ "tick": 30, "handLeft": 256 })", "orders[4].handLeft");
    expectError(halt, R"({ "tick": 30, "handLeft": "1" })", "orders[4].handLeft");
}

TEST_CASE("scenario file: a handAbsent order takes a hand number and neither group nor hand",
          "[data][scenario]") {
    const std::string halt = R"({ "tick": 30, "group": "west", "halt": true })";
    const auto good = parseScenario(replaced(kExample, halt, R"({ "tick": 30, "handAbsent": 2 })"));
    INFO(good.error.toString());
    REQUIRE(good.ok());
    const auto& order = good.scenario.orders[4];
    CHECK(order.kind == ScenarioOrderKind::HandAbsent);
    CHECK(order.leftTarget == 2);
    CHECK_FALSE(order.hand.has_value());

    expectError(halt, R"({ "tick": 30, "hand": 0, "handAbsent": 1 })",
                "a handAbsent order is given with neither group nor hand");
    expectError(halt, R"({ "tick": 30, "handAbsent": 256 })", "orders[4].handAbsent");
}

TEST_CASE("scenario file: terrain edits validate issuer, shape and range", "[data][scenario]") {
    const std::string halt = R"({ "tick": 30, "group": "west", "halt": true })";
    for (const std::string body : {R"("setVertexHeight": { "at": [0, 0], "height": 255 })",
                                   R"("adjustVertexHeight": { "at": [65535, 0], "delta": -2147483648 })",
                                   R"("setVertexKind": { "at": [0, 0], "kind": "tkDirt" })"}) {
        const auto good = parseScenario(replaced(kExample, halt, R"({ "tick": 30, )" + body + " }"));
        INFO(good.error.toString());
        REQUIRE(good.ok());
        expectError(halt, R"({ "tick": 30, "hand": 255, )" + body + " }", "neither group nor hand");
        expectError(halt, R"({ "tick": 30, "group": "west", )" + body + " }", "neither group nor hand");
    }

    expectError(halt, R"({ "tick": 30, "setVertexHeight": true })", "orders[4].setVertexHeight");
    expectError(halt, R"({ "tick": 30, "setVertexHeight": { "at": [0, 1], "height": 256 } })",
                "orders[4].setVertexHeight.height");
    expectError(halt, R"({ "tick": 30, "adjustVertexHeight": { "at": [0, 1], "delta": 2147483648 } })",
                "orders[4].adjustVertexHeight.delta");
    expectError(halt, R"({ "tick": 30, "setVertexKind": { "at": [0], "kind": "tkDirt" } })",
                "orders[4].setVertexKind.at");
    expectError(halt, R"({ "tick": 30, "setVertexKind": { "at": [0, -1], "kind": "tkDirt" } })",
                "orders[4].setVertexKind.at[1]");
    expectError(halt, R"({ "tick": 30, "setVertexKind": { "at": [0, 1], "kind": 10 } })",
                "orders[4].setVertexKind.kind");
}

TEST_CASE("scenario file: a surrender order is a hand order given as true", "[data][scenario]") {
    const std::string halt = R"({ "tick": 30, "group": "west", "halt": true })";
    const auto good =
        parseScenario(replaced(kExample, halt, R"({ "tick": 30, "hand": 1, "surrender": true })"));
    INFO(good.error.toString());
    REQUIRE(good.ok());
    const auto& order = good.scenario.orders[4];
    CHECK(order.kind == ScenarioOrderKind::Surrender);
    CHECK(order.hand == std::optional<std::uint8_t>{1});
    CHECK(order.group.empty());

    expectError(halt, R"({ "tick": 30, "hand": 1, "surrender": false })", "must be true");
    expectError(halt, R"({ "tick": 30, "group": "west", "surrender": true })", "orders[4].surrender");
}

TEST_CASE("scenario file: plan order errors name the JSON path", "[data][scenario]") {
    const std::string walk = R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })";
    expectError(walk, R"({ "tick": 10, "hand": 0, "fieldPlan": { "kind": "grain", "at": [1, 1] } })",
                "orders[0].fieldPlan.kind: unknown name 'grain'");
    expectError(walk, R"({ "tick": 10, "hand": 0, "repair": { "house": "nowhere", "on": true } })",
                "unknown id 'nowhere'");
    expectError(walk, R"({ "tick": 10, "hand": 0, "repair": { "house": "west", "on": true } })",
                "does not fit here");
    expectError(walk, R"({ "tick": 10, "hand": 0, "housePlan": { "at": [1, 1] } })", "type");
    expectError(walk, R"({ "tick": 10, "hand": 0, "removeFieldPlan": { "at": [1, 1], "kind": "road" } })",
                "unknown key 'kind'");
}

TEST_CASE("scenario file: school orders parse", "[data][scenario]") {
    const std::string tail = R"(
  "orders": [
    { "tick": 1, "hand": 0, "schoolEnqueue": { "house": "barracks", "type": "serf", "count": 3 } },
    { "tick": 2, "hand": 0, "schoolEnqueue": { "house": "barracks", "type": "builder", "count": 1, "moveTo": 1 } },
    { "tick": 3, "hand": 0, "schoolRemove": { "house": "barracks", "slot": 2, "following": true } },
    { "tick": 4, "hand": 0, "schoolRemove": { "house": "barracks", "slot": 0 } },
    { "tick": 5, "hand": 0, "schoolMove": { "house": "barracks", "from": 4, "to": 1 } }
  ]
})";
    const auto result = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + tail);
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& orders = result.scenario.orders;
    REQUIRE(orders.size() == 5);
    CHECK(orders[0].kind == ScenarioOrderKind::SchoolEnqueue);
    CHECK(orders[0].target == "barracks");
    CHECK(orders[0].unitType == "serf");
    CHECK(orders[0].count == 3);
    CHECK_FALSE(orders[0].moveTo.has_value());
    CHECK(orders[1].moveTo == 1);
    CHECK(orders[2].kind == ScenarioOrderKind::SchoolRemove);
    CHECK(orders[2].slot == 2);
    CHECK(orders[2].following);
    CHECK_FALSE(orders[3].following);
    CHECK(orders[4].kind == ScenarioOrderKind::SchoolMove);
    CHECK(orders[4].from == 4);
    CHECK(orders[4].to == 1);

    const std::string walk = R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })";
    expectError(walk,
                R"({ "tick": 10, "hand": 0, "schoolMove": { "house": "barracks", "from": 2, "to": 2 } })",
                "must be below from");
    expectError(
        walk,
        R"({ "tick": 10, "hand": 0, "schoolEnqueue": { "house": "barracks", "type": "serf", "count": 2, "moveTo": 0 } })",
        "needs count 1");
    expectError(walk, R"({ "tick": 10, "hand": 0, "schoolRemove": { "house": "barracks", "slot": 6 } })",
                "slot");
}

TEST_CASE("scenario file: inn vocabulary parses", "[data][scenario]") {
    const auto withInn = [](const std::string& unitExpect, const std::string& houseExpect) {
        return replaced(replaced(withExpect(), R"("house": "barracks", "exhausted": "fishTooFar" })",
                                 R"("house": "barracks", )" + houseExpect + " }"),
                        R"("unit": "serf1", "insideHouse": true })",
                        R"("unit": "serf1", )" + unitExpect + " }");
    };
    const auto result = parseScenario(withInn(R"("eatingIn": "barracks")", R"("eaters": 2)"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.scenario.expect[10].house.eaters == 2);
    const auto wrongKind = parseScenario(withInn(R"("eatingIn": "serf1")", R"("eaters": 2)"));
    REQUIRE_FALSE(wrongKind.ok());
    CHECK(wrongKind.error.message.find("eatingIn") != std::string::npos);
}

TEST_CASE("scenario file: feed order and food expectations parse", "[data][scenario]") {
    const auto fed =
        replaced(replaced(replaced(withExpect(), R"({ "tick": 40, "group": "west", "storm": true })",
                                   R"({ "tick": 40, "group": "west", "feed": true })"),
                          R"("by": 30, "group": "west", "movedSince": 10, "projectilesMin": 2)",
                          R"("by": 30, "group": "west", "foodRequested": true)"),
                 R"("unit": "serf1", "insideHouse": true })", R"("unit": "serf1", "carrying": "bread" })");
    const auto result = parseScenario(fed);
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.scenario.orders[5].kind == ScenarioOrderKind::Feed);
    CHECK(result.scenario.expect[6].group.foodRequested == true);
    CHECK(*result.scenario.expect[9].unit.carrying == "bread");
}

TEST_CASE("scenario file: barracks vocabulary parses", "[data][scenario]") {
    const auto withRecruits = [](const std::string& setup, const std::string& condition) {
        return replaced(replaced(withExpect(), R"("owner": 0, "at": [4, 10] })",
                                 R"("owner": 0, "at": [4, 10], "recruits": )" + setup + " }"),
                        R"("house": "barracks", "exhausted": "fishTooFar" })",
                        R"("house": "barracks", "recruits": )" + condition + " }");
    };
    const auto result = parseScenario(withRecruits("2", "1"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.scenario.houses[0].recruits == 2);
    CHECK(result.scenario.expect[10].house.recruits == 1);
    const auto badHouse = parseScenario(withRecruits("0", "1"));
    REQUIRE_FALSE(badHouse.ok());
    CHECK(badHouse.error.message.find("houses[0].recruits") != std::string::npos);

    const std::string tail = R"(
  "orders": [
    { "tick": 1, "hand": 0, "equip": { "house": "barracks", "type": "axe_fighter", "count": 5 } }
  ]
})";
    const auto orders = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + tail);
    INFO(orders.error.toString());
    REQUIRE(orders.ok());
    CHECK(orders.scenario.orders[0].kind == ScenarioOrderKind::EquipWarriors);
    CHECK(orders.scenario.orders[0].target == "barracks");
    CHECK(orders.scenario.orders[0].unitType == "axe_fighter");
    CHECK(orders.scenario.orders[0].count == 5);
    expectError(
        R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })",
        R"({ "tick": 10, "hand": 0, "equip": { "house": "barracks", "type": "axe_fighter", "count": 101 } })",
        "count");

    const std::string rally = R"(
  "orders": [
    { "tick": 1, "hand": 0, "rallyPoint": { "house": "barracks", "at": [9, 3] } }
  ]
})";
    const auto rallyOrders = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + rally);
    INFO(rallyOrders.error.toString());
    REQUIRE(rallyOrders.ok());
    CHECK(rallyOrders.scenario.orders[0].kind == ScenarioOrderKind::RallyPoint);
    CHECK(rallyOrders.scenario.orders[0].target == "barracks");
    CHECK((rallyOrders.scenario.orders[0].at.x == 9 && rallyOrders.scenario.orders[0].at.y == 3));
}

TEST_CASE("scenario file: market vocabulary parses", "[data][scenario]") {
    const auto withMarket = [](const std::string& setup, const std::string& condition) {
        return replaced(replaced(withExpect(), R"("owner": 0, "at": [4, 10] })",
                                 R"("owner": 0, "at": [4, 10], )" + setup + " }"),
                        R"("house": "barracks", "exhausted": "fishTooFar" })",
                        R"("house": "barracks", )" + condition + " }");
    };
    const auto result = parseScenario(
        withMarket(R"("market": { "from": "stone", "to": "trunk", "amount": 3 }, "marketIn": { "stone": 4 },
                      "marketOut": { "trunk": 2 })",
                   R"("marketIn": { "stone": 0 }, "marketOut": { "trunk": 5 })"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const kr::content::ScenarioHouse& house = result.scenario.houses[0];
    REQUIRE(house.market.has_value());
    CHECK(house.market->from == "stone");
    CHECK(house.market->to == "trunk");
    CHECK(house.market->amount == 3);
    REQUIRE(house.marketIn.size() == 1);
    CHECK((house.marketIn[0].ware == "stone" && house.marketIn[0].count == 4));
    REQUIRE(house.marketOut.size() == 1);
    CHECK((house.marketOut[0].ware == "trunk" && house.marketOut[0].count == 2));
    REQUIRE(result.scenario.expect[10].house.marketOut.size() == 1);
    CHECK(result.scenario.expect[10].house.marketOut[0].count == 5);
    CHECK(result.scenario.expect[10].house.marketIn[0].count == 0);
    const auto badKey =
        parseScenario(withMarket(R"("market": { "from": "stone", "ratio": 2 })", R"("eaters": 0)"));
    REQUIRE_FALSE(badKey.ok());
    CHECK(badKey.error.message.find("ratio") != std::string::npos);
    const auto badAmount = parseScenario(withMarket(R"("market": { "amount": 1000 })", R"("eaters": 0)"));
    REQUIRE_FALSE(badAmount.ok());
    CHECK(badAmount.error.message.find("amount") != std::string::npos);

    const std::string tail = R"(
  "orders": [
    { "tick": 1, "hand": 0, "setMarketWares": { "house": "barracks", "from": "stone", "to": "trunk" } },
    { "tick": 2, "hand": 0, "setMarketAmount": { "house": "barracks", "delta": -5 } }
  ]
})";
    const auto orders = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + tail);
    INFO(orders.error.toString());
    REQUIRE(orders.ok());
    CHECK(orders.scenario.orders[0].kind == ScenarioOrderKind::SetMarketWares);
    CHECK(orders.scenario.orders[0].target == "barracks");
    CHECK(orders.scenario.orders[0].fromWare == "stone");
    CHECK(orders.scenario.orders[0].toWare == "trunk");
    CHECK(orders.scenario.orders[1].kind == ScenarioOrderKind::SetMarketAmount);
    CHECK(orders.scenario.orders[1].delta == -5);
    const std::string order = R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })";
    expectError(order, R"({ "tick": 10, "hand": 0, "setMarketWares": { "house": "barracks" } })", "from, to");
    expectError(
        order,
        R"({ "tick": 10, "hand": 0, "setMarketWares": { "house": "barracks", "from": "stone", "to": "stone" } })",
        "differ");
    expectError(order,
                R"({ "tick": 10, "hand": 0, "setMarketAmount": { "house": "barracks", "delta": 1000 } })",
                "delta");
}

TEST_CASE("scenario file: delivery mode order and conditions parse", "[data][scenario]") {
    const std::string tail = R"(
  "orders": [
    { "tick": 1, "hand": 0, "setDeliveryMode": { "house": "barracks", "mode": "delivery" } },
    { "tick": 2, "hand": 0, "setDeliveryMode": { "house": "barracks", "mode": "closed" } },
    { "tick": 3, "hand": 0, "setDeliveryMode": { "house": "barracks", "mode": "takeOut" } }
  ]
})";
    const auto orders = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + tail);
    INFO(orders.error.toString());
    REQUIRE(orders.ok());
    CHECK(orders.scenario.orders[0].kind == ScenarioOrderKind::SetDeliveryMode);
    CHECK(orders.scenario.orders[0].target == "barracks");
    CHECK(orders.scenario.orders[0].mode == ScenarioDeliveryMode::Delivery);
    CHECK(orders.scenario.orders[1].mode == ScenarioDeliveryMode::Closed);
    CHECK(orders.scenario.orders[2].mode == ScenarioDeliveryMode::TakeOut);
    const std::string order = R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })";
    expectError(order,
                R"({ "tick": 10, "hand": 0, "setDeliveryMode": { "house": "barracks", "mode": "open" } })",
                "mode");
    expectError(order, R"({ "tick": 10, "hand": 0, "setDeliveryMode": { "house": "barracks" } })", "mode");

    const auto conditions =
        parseScenario(replaced(withExpect(), R"("house": "barracks", "exhausted": "fishTooFar" })",
                               R"("house": "barracks", "deliveryMode": "closed", )"
                               R"("pendingMode": "takeOut" })"));
    INFO(conditions.error.toString());
    REQUIRE(conditions.ok());
    CHECK(conditions.scenario.expect[10].house.deliveryMode == ScenarioDeliveryMode::Closed);
    CHECK(conditions.scenario.expect[10].house.pendingMode == ScenarioDeliveryMode::TakeOut);
}

TEST_CASE("scenario file: woodcutter mode order and condition parse", "[data][scenario]") {
    const std::string tail = R"(
  "orders": [
    { "tick": 1, "hand": 0, "setWoodcutterMode": { "house": "barracks", "mode": "plantAndFell" } },
    { "tick": 2, "hand": 0, "setWoodcutterMode": { "house": "barracks", "mode": "fellOnly" } },
    { "tick": 3, "hand": 0, "setWoodcutterMode": { "house": "barracks", "mode": "plantOnly" } }
  ]
})";
    const auto orders = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + tail);
    INFO(orders.error.toString());
    REQUIRE(orders.ok());
    CHECK(orders.scenario.orders[0].kind == ScenarioOrderKind::SetWoodcutterMode);
    CHECK(orders.scenario.orders[0].target == "barracks");
    CHECK(orders.scenario.orders[0].woodcutterMode == ScenarioWoodcutterMode::PlantAndFell);
    CHECK(orders.scenario.orders[1].woodcutterMode == ScenarioWoodcutterMode::FellOnly);
    CHECK(orders.scenario.orders[2].woodcutterMode == ScenarioWoodcutterMode::PlantOnly);
    const std::string order = R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })";
    expectError(order,
                R"({ "tick": 10, "hand": 0, "setWoodcutterMode": { "house": "barracks", "mode": "cut" } })",
                "mode");
    expectError(order, R"({ "tick": 10, "hand": 0, "setWoodcutterMode": { "house": "barracks" } })", "mode");

    const auto conditions =
        parseScenario(replaced(withExpect(), R"("house": "barracks", "exhausted": "fishTooFar" })",
                               R"("house": "barracks", "woodcutterMode": "fellOnly" })"));
    INFO(conditions.error.toString());
    REQUIRE(conditions.ok());
    CHECK(conditions.scenario.expect[10].house.woodcutterMode == ScenarioWoodcutterMode::FellOnly);
}

TEST_CASE("scenario file: accept flag orders and house start fields parse", "[data][scenario]") {
    const auto withSetup = [](const std::string& setup) {
        return replaced(kExample, R"("owner": 0, "at": [4, 10] })",
                        R"("owner": 0, "at": [4, 10], )" + setup + " }");
    };
    const auto placed = parseScenario(
        withSetup(R"("deliveryMode": "takeOut", "refuse": ["stone", "trunk"], "refuseRecruits": true)"));
    INFO(placed.error.toString());
    REQUIRE(placed.ok());
    const auto& house = placed.scenario.houses[0];
    CHECK(house.deliveryMode == ScenarioDeliveryMode::TakeOut);
    CHECK(house.refuse == std::vector<std::string>{"stone", "trunk"});
    CHECK(house.refuseRecruits);
    CHECK_FALSE(parseScenario(kExample).scenario.houses[0].deliveryMode.has_value());

    const std::string tail = R"(
  "orders": [
    { "tick": 1, "hand": 0, "setHouseAccept": { "house": "barracks", "ware": "stone", "accept": false } },
    { "tick": 2, "hand": 0, "setHouseAccept": { "house": "barracks", "ware": "stone", "accept": true, "all": true } },
    { "tick": 3, "hand": 0, "setRecruitAccept": { "house": "barracks", "accept": false } }
  ]
})";
    const auto orders = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + tail);
    INFO(orders.error.toString());
    REQUIRE(orders.ok());
    CHECK(orders.scenario.orders[0].kind == ScenarioOrderKind::SetHouseAccept);
    CHECK(orders.scenario.orders[0].fromWare == "stone");
    CHECK_FALSE(orders.scenario.orders[0].accept);
    CHECK_FALSE(orders.scenario.orders[0].all);
    CHECK(orders.scenario.orders[1].accept);
    CHECK(orders.scenario.orders[1].all);
    CHECK(orders.scenario.orders[2].kind == ScenarioOrderKind::SetRecruitAccept);
    CHECK_FALSE(orders.scenario.orders[2].accept);

    const std::string distribution = R"(
  "orders": [
    { "tick": 1, "hand": 0, "setWareDistribution": { "ware": "coal", "house": "weapon_smithy", "value": 5 } },
    { "tick": 2, "hand": 1, "setWareDistribution": { "ware": "coal", "house": "weapon_smithy", "value": 200 } }
  ]
})";
    const auto dist = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + distribution);
    INFO(dist.error.toString());
    REQUIRE(dist.ok());
    CHECK(dist.scenario.orders[0].kind == ScenarioOrderKind::SetWareDistribution);
    CHECK(dist.scenario.orders[0].fromWare == "coal");
    CHECK(dist.scenario.orders[0].houseType == "weapon_smithy");
    CHECK(dist.scenario.orders[0].value == 5);
    CHECK(dist.scenario.orders[1].value == 200);

    const std::string order = R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })";
    expectError(order,
                R"({ "tick": 10, "hand": 0, "setHouseAccept": { "house": "barracks", "ware": "stone" } })",
                "accept");
    expectError(order,
                R"({ "tick": 10, "hand": 0, "setWareDistribution": { "ware": "coal", "house": "x" } })",
                "value");
    expectError(
        order,
        R"({ "tick": 10, "hand": 0, "setWareDistribution": { "ware": "coal", "house": "x", "value": 256 } })",
        "value");
    expectError(order, R"({ "tick": 10, "hand": 0, "setRecruitAccept": { "house": "barracks" } })", "accept");
    CHECK_FALSE(parseScenario(withSetup(R"("deliveryMode": "open")")).ok());
    CHECK_FALSE(parseScenario(withSetup(R"("refuse": [])")).ok());
}

TEST_CASE("scenario file: take-out order and condition parse", "[data][scenario]") {
    const std::string tail = R"(
  "orders": [
    { "tick": 1, "hand": 0, "setHouseTakeOut": { "house": "barracks", "ware": "stone", "allow": false } },
    { "tick": 2, "hand": 0, "setHouseTakeOut": { "house": "barracks", "ware": "stone", "allow": true, "all": true } }
  ]
})";
    const auto orders = parseScenario(kExample.substr(0, kExample.find("\"orders\"")) + tail);
    INFO(orders.error.toString());
    REQUIRE(orders.ok());
    CHECK(orders.scenario.orders[0].kind == ScenarioOrderKind::SetHouseTakeOut);
    CHECK(orders.scenario.orders[0].fromWare == "stone");
    CHECK_FALSE(orders.scenario.orders[0].allow);
    CHECK_FALSE(orders.scenario.orders[0].all);
    CHECK(orders.scenario.orders[1].allow);
    CHECK(orders.scenario.orders[1].all);
    const std::string order = R"({ "tick": 10, "group": "west", "walk": [20, 8], "facing": "E" })";
    expectError(order,
                R"({ "tick": 10, "hand": 0, "setHouseTakeOut": { "house": "barracks", "ware": "stone" } })",
                "allow");

    const auto conditions =
        parseScenario(replaced(withExpect(), R"("house": "barracks", "exhausted": "fishTooFar" })",
                               R"("house": "barracks", "noTakeOut": ["stone", "trunk"] })"));
    INFO(conditions.error.toString());
    REQUIRE(conditions.ok());
    CHECK(conditions.scenario.expect[10].house.noTakeOut == std::vector<std::string>{"stone", "trunk"});
}

TEST_CASE("scenario file: school house conditions parse", "[data][scenario]") {
    const auto withSchool = [](const std::string& condition) {
        return replaced(withExpect(), R"("house": "barracks", "exhausted": "fishTooFar" })",
                        R"("house": "barracks", )" + condition + " }");
    };
    const auto result =
        parseScenario(withSchool(R"("schoolQueue": ["serf", "builder"], "training": "none")"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& house = result.scenario.expect[10].house;
    REQUIRE(house.schoolQueue.has_value());
    CHECK(*house.schoolQueue == std::vector<std::string>{"serf", "builder"});
    CHECK(house.training == std::string());

    CHECK(parseScenario(withSchool(R"("training": "serf")")).scenario.expect[10].house.training == "serf");
    const auto tooLong =
        parseScenario(withSchool(R"("schoolQueue": ["serf", "serf", "serf", "serf", "serf", "serf"])"));
    REQUIRE_FALSE(tooLong.ok());
    CHECK(tooLong.error.message.find("expect[10].schoolQueue") != std::string::npos);
}

TEST_CASE("scenario file: hand statistics vocabulary parses", "[data][scenario]") {
    const std::string last = R"({ "at": 99, "tile": [4, 2], "deposit": "gold:exhausted" })";
    const auto withHand = [&](const std::string& entry) { return replaced(withExpect(), last, entry); };
    const auto result = parseScenario(withHand(
        R"({ "at": 99, "hand": 2, "statsHouses": { "school": { "quantity": 1, "wip": 0, "open": 1 } },
             "statsUnits": { "serf": { "training": 3 } } })"));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& hand = result.scenario.expect[13].hand;
    CHECK(result.scenario.expect[13].subject == ScenarioSubjectKind::Hand);
    CHECK(hand.hand == 2);
    REQUIRE(hand.houses.size() == 1);
    CHECK(hand.houses[0].type == "school");
    CHECK(hand.houses[0].open == 1);
    REQUIRE(hand.units.size() == 1);
    CHECK(hand.units[0].training == 3);
    CHECK_FALSE(hand.units[0].quantity.has_value());

    // A house counter on a unit, an empty counter object and a foreign condition are errors.
    const auto bad = [&](const std::string& body, const std::string& expected) {
        const auto failed = parseScenario(withHand(R"({ "at": 99, "hand": 0, )" + body + " }"));
        REQUIRE_FALSE(failed.ok());
        CHECK(failed.error.message.find(expected) != std::string::npos);
    };
    bad(R"("statsUnits": { "serf": { "open": 1 } })", "expect[13].statsUnits.serf");
    bad(R"("statsHouses": { "school": {} })", "needs at least one counter");
    bad(R"("min": 1)", "is not a condition of a hand");
}

TEST_CASE("scenario file: house locks, unlock rules and houseUnlocked parse; bad names fail",
          "[data][scenario]") {
    const std::string players =
        R"("players": [ { "hand": 0, "houseLock": { "school": "blocked", "all": "granted" }, )"
        R"("unlockRule": [ { "when": "store", "type": "quarry", "mode": "default" } ] }, { "hand": 1, "allyOf": [0] } ],)";
    const std::string text = replaced(
        replaced(kExample, R"("players": [ { "hand": 0 }, { "hand": 1, "allyOf": [0] } ],)", players),
        R"("orders": [)",
        R"("expect": [ { "at": 3, "hand": 0, "houseUnlocked": { "school": true, "inn": false } } ], "orders": [)");
    const auto result = parseScenario(text);
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& player = result.scenario.players[0];
    REQUIRE(player.houseLock.size() == 2);
    CHECK(player.houseLock[0].type == "school");
    CHECK(player.houseLock[0].mode == kr::content::ScenarioLockMode::Blocked);
    CHECK(player.houseLock[1].type == kr::content::kAllHouses);
    REQUIRE(player.unlockRule.size() == 1);
    CHECK(player.unlockRule[0].when == "store");
    CHECK(player.unlockRule[0].mode == kr::content::ScenarioRuleMode::Default);
    REQUIRE(result.scenario.expect.size() == 1);
    const auto& unlocked = result.scenario.expect[0].hand.unlocked;
    REQUIRE(unlocked.size() == 2);
    CHECK(unlocked[0].unlocked);
    CHECK_FALSE(unlocked[1].unlocked);

    const auto fails = [&](const std::string& from, const std::string& to, const std::string& expected) {
        const auto bad = parseScenario(replaced(text, from, to));
        REQUIRE_FALSE(bad.ok());
        CHECK(bad.error.message.find(expected) != std::string::npos);
    };
    fails(R"("school": "blocked")", R"("school": "open")", "players[0].houseLock.school");
    fails(R"("all": "granted")", R"("all": "blocked")", "release-all");
    fails(R"("mode": "default")", R"("mode": "blocked")", "players[0].unlockRule[0].mode");
    fails(R"("inn": false)", R"("inn": 0)", "houseUnlocked.inn");
}

TEST_CASE("scenario file: goals and the outcome expectation parse; bad names fail", "[data][scenario]") {
    const std::string players =
        R"("players": [ { "hand": 0, "goals": [ { "kind": "victory", "condition": 3, "target": 1 }, )"
        R"({ "kind": "survive", "condition": 4, "target": 0 } ] }, { "hand": 1, "allyOf": [0] } ],)";
    const std::string text = replaced(
        replaced(kExample, R"("players": [ { "hand": 0 }, { "hand": 1, "allyOf": [0] } ],)", players),
        R"("orders": [)", R"("expect": [ { "at": 3, "hand": 1, "outcome": "lost" } ], "orders": [)");
    const auto result = parseScenario(text);
    INFO(result.error.toString());
    REQUIRE(result.ok());
    const auto& goals = result.scenario.players[0].goals;
    REQUIRE(goals.size() == 2);
    CHECK(goals[0].kind == kr::content::ScenarioGoalKind::Victory);
    CHECK(goals[0].condition == 3);
    CHECK(goals[0].target == 1);
    CHECK(goals[1].kind == kr::content::ScenarioGoalKind::Survive);
    CHECK(goals[1].condition == 4);
    REQUIRE(result.scenario.expect.size() == 1);
    CHECK(result.scenario.expect[0].hand.outcome == kr::content::ScenarioOutcome::Lost);

    const auto fails = [&](const std::string& from, const std::string& to, const std::string& expected) {
        const auto bad = parseScenario(replaced(text, from, to));
        REQUIRE_FALSE(bad.ok());
        CHECK(bad.error.message.find(expected) != std::string::npos);
    };
    fails(R"("kind": "survive")", R"("kind": "lose")", "players[0].goals[1].kind");
    fails(R"("condition": 4)", R"("condition": 300)", "players[0].goals[1].condition");
    fails(R"("outcome": "lost")", R"("outcome": "defeated")", "outcome");
}

// S4b: the barracks settings of an AI hand; "character" no longer needs "troups".
TEST_CASE("scenario file: AI army type, noBuild, equip rates and max soldiers", "[data][scenario]") {
    const std::string from = R"("players": [ { "hand": 0 }, { "hand": 1, "allyOf": [0] } ],)";
    const std::string players =
        R"("players": [ { "hand": 0 }, { "hand": 1, "allyOf": [0], "ai": { "armyType": "leather", )"
        R"("noBuild": true, "character": { "equipRateIron": 350, "equipRateLeather": 0, "maxSoldiers": 40 } } } ],)";
    const auto result = parseScenario(replaced(kExample, from, players));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    REQUIRE(result.scenario.players[1].ai.has_value());
    const kr::data::AiSetup& setup = *result.scenario.players[1].ai;
    CHECK(setup.armyType == kr::data::AiArmyType::Leather);
    CHECK(setup.noBuild);
    CHECK(setup.equipRateIron == 350);
    CHECK(setup.equipRateLeather == 0);
    CHECK(setup.maxSoldiers == 40);
    CHECK(setup.troops == kr::data::AiSetup{}.troops);

    const auto defaults =
        parseScenario(replaced(kExample, from, R"("players": [ { "hand": 0, "ai": {} }, { "hand": 1 } ],)"));
    INFO(defaults.error.toString());
    REQUIRE(defaults.ok());
    CHECK(*defaults.scenario.players[0].ai == kr::data::AiSetup{});

    const auto fails = [&](const std::string& to, const std::string& expected) {
        const auto failed = parseScenario(replaced(kExample, from, to));
        REQUIRE_FALSE(failed.ok());
        CHECK(failed.error.toString().find(expected) != std::string::npos);
    };
    fails(R"("players": [ { "hand": 0, "ai": { "armyType": "wood" } } ],)", "players[0].ai.armyType");
    fails(R"("players": [ { "hand": 0, "ai": { "character": { "maxSoldiers": -2 } } } ],)",
          "players[0].ai.character.maxSoldiers");
    fails(R"("players": [ { "hand": 0, "ai": { "character": { "equipRateIron": 65536 } } } ],)",
          "players[0].ai.character.equipRateIron");
}

TEST_CASE("scenario file: a forHand beyond the hands is an error", "[data][scenario]") {
    expectExpectError(R"("tile": [4, 2], "deposit": "none")",
                      R"("tile": [4, 2], "forHand": 27, "deposit": "none")", "forHand");
}

// The AI block's malformed input: each is an error naming its path, and a patched file cannot reach a bad
// enum.
TEST_CASE("scenario file: malformed AI blocks name their path", "[data][scenario]") {
    const std::string from = R"("players": [ { "hand": 0 }, { "hand": 1, "allyOf": [0] } ],)";
    const auto fails = [&](const std::string& ai, const std::string& expected) {
        const auto failed =
            parseScenario(replaced(kExample, from, R"("players": [ { "hand": 0, "ai": )" + ai + " } ],"));
        INFO(ai);
        REQUIRE_FALSE(failed.ok());
        CHECK(failed.error.toString().find(expected) != std::string::npos);
    };
    fails(R"({ "colour": 1 })", "colour");
    fails(R"({ "character": { "troups": { "navy": { "groupSize": 3, "unitsPerRow": 3 } } } })",
          "players[0].ai.character.troups.navy");
    fails(R"({ "character": { "troups": { "melee": { "groupSize": 3, "unitsPerRow": 0 } } } })",
          "players[0].ai.character.troups.melee.unitsPerRow");
    fails(R"({ "character": { "troups": { "melee": { "groupSize": 3, "unitsPerRow": 256 } } } })",
          "players[0].ai.character.troups.melee.unitsPerRow");
    fails(R"({ "defence": [ { "at": [1, 1], "facing": "E", "group": "navy", "radius": 3 } ] })",
          "players[0].ai.defence[0].group");
    fails(
        R"({ "defence": [ { "at": [1, 1], "facing": "E", "group": "melee", "radius": 3, "line": "side" } ] })",
        "players[0].ai.defence[0].line");
    fails(R"({ "attacks": [ { "type": "once", "target": "position" } ] })", "players[0].ai.attacks[0]");
    fails(R"({ "attacks": [ { "type": "once", "target": "unit", "position": [1, 1] } ] })",
          "players[0].ai.attacks[0]");
    fails(R"({ "attacks": [ { "type": "twice", "target": "unit" } ] })", "players[0].ai.attacks[0].type");
}

TEST_CASE("scenario file: saveAt and the pendingOrders group condition", "[data][scenario]") {
    const auto file = [](const std::string& top, const std::string& expect) {
        return R"({ "format": 1, "description": "x", "seed": 1, "localHand": 0,
  "terrain": { "legend": { ".": "grass" }, "rows": [ "...." ] }, "players": [ { "hand": 0 } ],
  "groups": [ { "id": "g", "type": "militia", "owner": 0, "at": [2, 2], "count": 3, "columns": 1,
    "facing": "N" } ], )" +
               top + R"("expect": [)" + expect + "] }";
    };
    const std::string pending = R"({ "at": 3, "group": "g", "pendingOrders": 2 })";

    const auto result = parseScenario(file(R"("saveAt": [2, 5, 9], )", pending));
    INFO(result.error.toString());
    REQUIRE(result.ok());
    CHECK(result.scenario.saveAt == std::vector<std::uint32_t>{2, 5, 9});
    CHECK(result.scenario.expect[0].group.pendingOrders == 2);

    const auto absent = parseScenario(file("", R"({ "at": 3, "group": "g", "alive": 3 })"));
    REQUIRE(absent.ok());
    CHECK(absent.scenario.saveAt.empty());
    CHECK_FALSE(absent.scenario.expect[0].group.pendingOrders);

    const auto rejects = [&](const std::string& top, const std::string& expect, const std::string& expected) {
        const auto bad = parseScenario(file(top, expect));
        REQUIRE_FALSE(bad.ok());
        INFO(bad.error.toString());
        CHECK(bad.error.message.find(expected) != std::string::npos);
    };
    rejects(R"("saveAt": [0], )", pending, "saveAt[0]");
    rejects(R"("saveAt": [4, 4], )", pending, "saveAt[1]: must be above the tick before it");
    rejects(R"("saveAt": [6, 3], )", pending, "saveAt[1]");
    rejects(R"("saveAt": 5, )", pending, "saveAt");
    rejects(R"("saveAt": ["a"], )", pending, "saveAt[0]");
    rejects("", R"({ "at": 3, "group": "g", "pendingOrders": -1 })", "pendingOrders");
    rejects("", R"({ "at": 3, "group": "g", "pendingOrders": true })", "pendingOrders");
    rejects("", R"({ "at": 3, "units": "militia", "pendingOrders": 1, "min": 0 })", "pendingOrders");
}

TEST_CASE("scenario file: demolish names a house or a tile, not both", "[data][scenario]") {
    const std::string head =
        R"({"format": 1, "seed": 5, "terrain": {"legend": {".": "grass"}, "rows": ["..", ".."]},
        "players": [ { "hand": 0 } ], "orders": [ { "tick": 0, "hand": 0, "demolish": )";
    const auto byTile = parseScenario(head + R"({ "at": [1, 0] } } ] })");
    INFO(byTile.error.toString());
    REQUIRE(byTile.ok());
    CHECK(byTile.scenario.orders[0].kind == ScenarioOrderKind::Demolish);
    CHECK(byTile.scenario.orders[0].target.empty());
    CHECK(byTile.scenario.orders[0].at.x == 1);
    CHECK(byTile.scenario.orders[0].at.y == 0);

    const auto both = parseScenario(head + R"({ "at": [1, 0], "house": "store" } } ] })");
    REQUIRE_FALSE(both.ok());
    CHECK(both.error.message.find("orders[0].demolish: unknown key 'house'") != std::string::npos);
}
