#include <kr/data/movement_rules.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

using kr::data::parseMovementRules;
using kr::data::SpeedRules;
using kr::data::StepTicks;
using kr::data::stepTicksOf;

namespace {

    kr::data::MovementRules shippedRules() {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
        INFO(read.error.toString());
        REQUIRE(read.ok());
        return read.rules;
    }

    // movement.json with the text `from` replaced by `to` (which must occur exactly once).
    std::string edited(std::string_view from, std::string_view to) {
        auto text = kr::data::readTextFile(KR_UNITS_ASSETS_DIR "/movement.json");
        REQUIRE(text);
        const std::size_t at = text->find(from);
        REQUIRE(at != std::string::npos);
        REQUIRE(text->find(from, at + 1) == std::string::npos);
        return text->replace(at, from.size(), to);
    }

    std::string errorOf(std::string_view from, std::string_view to) {
        const auto result = parseMovementRules(edited(from, to));
        REQUIRE_FALSE(result.ok());
        return result.error.message;
    }

}

TEST_CASE("movement.json holds KaM Remake's walking constants", "[data][movement]") {
    const kr::data::MovementRules rules = shippedRules();
    CHECK(rules.speed.divisor == 240);
    CHECK(rules.speed.diagonalPercent == 141);
    CHECK(rules.speed.stormPercent == 150);
    CHECK(rules.pathCost.straight == 10);
    CHECK(rules.pathCost.diagonal == 14);
    CHECK(rules.pathCost.unit == 15);
    CHECK(rules.pathCost.locked == 200);
    CHECK(rules.pathCost.offRoad == 25);
    CHECK(rules.interaction.push == 1);
    CHECK(rules.interaction.dodge.after == 5);
    CHECK(rules.interaction.dodge.every == 8);
    CHECK(rules.interaction.avoid.every == 50);
    CHECK(rules.interaction.sideStep.every == 15);
    CHECK(rules.interaction.waiting == 40);
    CHECK(rules.outOfTheWay.free == 40000);
    CHECK(rules.outOfTheWay.jam == 300);
    CHECK(rules.outOfTheWay.badExchangeJam == 50);
    CHECK(rules.jam.period == 200);
    CHECK(rules.jam.max == 255);
    CHECK(rules.walk.closestTileDepth == 256);
    CHECK(rules.group.orderDoneEvery == 7);
    CHECK(rules.group.pushbackExponent100 == 107);
    CHECK(rules.group.exactAssignmentMax == 25);
    CHECK(rules.animal.initialStay == 10);
    CHECK(rules.animal.sideWeight == 6);
    CHECK(rules.animal.stuckTicks == 200);
}

TEST_CASE("readMovementRules rejects bad files with a located error", "[data][movement]") {
    CHECK(errorOf(R"("divisor": 240)", R"("divisor": 0)") == "'divisor' must be an integer in 1..1000");
    CHECK(errorOf(R"("diagonal": 14)", R"("diagonal": 21)") == "'diagonal' must be an integer in 10..20");
    CHECK(errorOf(R"("every": 8)", R"("every": 0)") == "'every' must be an integer in 1..1000");
    CHECK(errorOf(R"("max": 255)", R"("max": 256)") == "'max' must be an integer in 1..255");
    CHECK(errorOf(R"("sideWeight": 6, "otherWeight": 1)", R"("sideWeight": 0, "otherWeight": 0)") ==
          "'sideWeight' and 'otherWeight' cannot both be 0");
    CHECK(errorOf(R"("offRoad": 25)", R"("offRoad": 25, "extra": 1)") == "unknown key 'extra'");
    CHECK(errorOf(R"("waiting": 40)", R"("waiting": 40.5)") == "'waiting' must be an integer in 0..1000");
    CHECK(errorOf(R"(, "stuckTicks": 200)", "") == "missing key 'stuckTicks'");

    // ADR-0012 pkt 4: every key of `alternative` is required, flags are booleans.
    CHECK(errorOf(R"("rowDepart": true,)", "") == "missing key 'rowDepart'");
    CHECK(errorOf(R"("rowDepartGap": 4,)", "") == "missing key 'rowDepartGap'");
    CHECK(errorOf(R"("leaderFinish": true)", R"("leaderFinish": 1)") ==
          "'leaderFinish' must be true or false");
    CHECK(errorOf(R"("orderDoneEvery": 3,
    "laneOffPenalty")",
                  R"("orderDoneEvery": 0,
    "laneOffPenalty")") == "'orderDoneEvery' must be an integer in 1..255");
    CHECK(errorOf(R"("rowDepart": true,)", R"("rowDepart": true, "extra": true,)") == "unknown key 'extra'");

    const auto missing = kr::data::readMovementRules("no/such/movement.json");
    CHECK(missing.error.toString() == "no/such/movement.json: cannot read the file");
    const auto located = parseMovementRules(edited(R"("push": 1,)", R"("push": -1,)"));
    CHECK(located.error.line == 6);
    CHECK(located.error.column == 13);
}

// ADR-0009 pkt 1 and movement review §3.1: N = 240/S, D = 3384/(10*S), Ns = 160/S, Ds = 2256/(10*S).
TEST_CASE("Step ticks per unit.dat Speed (T1)", "[data][movement]") {
    const SpeedRules speed = shippedRules().speed;
    CHECK(stepTicksOf(speed, 24) == StepTicks{10, 14, 7, 9}); // citizens, infantry, archers, watersnake
    CHECK(stepTicksOf(speed, 40) == StepTicks{6, 8, 4, 6});   // scout, knight, vagabond, fish
    CHECK(stepTicksOf(speed, 39) == StepTicks{6, 9, 4, 6});   // the unpatched wolf: why vagabond is patched
    CHECK(stepTicksOf(speed, 8).straight == 30);              // crab
    CHECK(stepTicksOf(speed, 8).diagonal == 42);
    CHECK(stepTicksOf(speed, 6) == StepTicks{40, 56, 27, 38}); // duck
    CHECK(stepTicksOf(speed, 2).straight == 120);              // seastar, waterflower, waterleaf
    CHECK(stepTicksOf(speed, 2).diagonal == 169);
    CHECK(stepTicksOf(speed, 1).diagonal == 338); // why stepTotal is a u16

    // Ties round half to even: 240/32 = 7.5 -> 8, 160/64 = 2.5 -> 2, 240/96 = 2.5 -> 2.
    CHECK(stepTicksOf(speed, 32).straight == 8);
    CHECK(stepTicksOf(speed, 64).stormStraight == 2);
    CHECK(stepTicksOf(speed, 96).straight == 2);
    CHECK(stepTicksOf(speed, 160).straight == 2); // 1.5 -> 2

    // A positive speed always steps; no speed never does.
    CHECK(stepTicksOf(speed, 30000) == StepTicks{1, 1, 1, 1});
    CHECK(stepTicksOf(speed, 0) == StepTicks{});
    CHECK(stepTicksOf(speed, -5) == StepTicks{});

    const std::vector<kr::data::UnitStats> stats{{.speed = 24}, {.speed = 0}, {.speed = 40}};
    const std::vector<StepTicks> expected{{10, 14, 7, 9}, {}, {6, 8, 4, 6}};
    CHECK(kr::data::stepTicksTable(speed, stats) == expected);
}

// Opt-in: runs only when KR_KAM_REMAKE_DIR points at a KaM Remake installation.
TEST_CASE("Every unit type walks with the step ticks of its patched unit.dat Speed (T1)",
          "[data][movement][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    auto types = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    REQUIRE(types.ok());
    auto dat = kr::data::readUnitDat(std::filesystem::path(dir) / "data" / "defines" / "unit.dat");
    REQUIRE(dat.ok());
    REQUIRE(kr::data::applyStatPatches(types.table, dat.file).empty());
    std::vector<kr::data::UnitStats> stats;
    for (const auto& type : types.table.types) {
        stats.push_back(dat.file.records.at(type.datRecord).stats);
    }
    const auto table = kr::data::stepTicksTable(shippedRules().speed, stats);
    REQUIRE(table.size() == types.table.types.size());

    // Movement review §3.1; every type not named here walks at Speed 24.
    const std::map<std::string_view, StepTicks> special{{"scout", {6, 8, 4, 6}},
                                                        {"knight", {6, 8, 4, 6}},
                                                        {"vagabond", {6, 8, 4, 6}},
                                                        {"fish", {6, 8, 4, 6}},
                                                        {"wolf", {6, 9, 4, 6}},
                                                        {"crab", {30, 42, 20, 28}},
                                                        {"duck", {40, 56, 27, 38}},
                                                        {"seastar", {120, 169, 80, 113}},
                                                        {"waterflower", {120, 169, 80, 113}},
                                                        {"waterleaf", {120, 169, 80, 113}}};
    for (std::size_t i = 0; i < table.size(); ++i) {
        const std::string& key = types.table.types[i].key;
        INFO(key);
        const auto found = special.find(key);
        CHECK(table[i] == (found != special.end() ? found->second : StepTicks{10, 14, 7, 9}));
    }
}
