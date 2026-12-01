// describeGoals: the goals page's rows from a hand's goal trees (deviations #57, side-pages-layout.md 1).

#include <kr/data/house_types.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/goal_text.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>

namespace {

    using kr::sim::CompareOp;
    using kr::sim::ConditionKind;
    using kr::sim::ConditionNode;
    using kr::sim::Goal;
    using kr::sim::GoalKind;

    kr::sim::World makeWorld() {
        const auto types = kr::data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        kr::data::HouseTypeTable houses;
        houses.types.push_back({.id = 0, .key = "wall", .scriptId = 0});
        kr::sim::World world(kr::sim::Terrain(16, 16), 2, houses,
                             kr::sim::makeUnitDefinitions(types.table, dat, {}),
                             kr::sim::PassabilityRules(kinds.table, objects));
        for (std::uint8_t hand = 1; hand < 4; ++hand) {
            world.setAlliance(0, hand, kr::sim::Alliance::Enemy);
        }
        return world;
    }

    const kr::data::LocalizedTexts& texts() {
        static const kr::data::LocalizedTexts value(
            {kr::data::parseLibx("0:Wall\n272:You\n1217:AI %d\n439:Time\n1522:destroyed\n1523:saved\n"
                                 "1524:buildings (%s)\n")});
        return value;
    }

    ConditionNode destroyWalls(std::uint8_t hand) {
        return {.kind = ConditionKind::Count, .op = CompareOp::Equal, .hand = hand, .value = 0, .houses = 1};
    }

    ConditionNode timeAt(std::uint32_t ticks) {
        return {.kind = ConditionKind::Time, .op = CompareOp::AtLeast, .value = ticks};
    }

}

TEST_CASE("describeGoals splits an All tree into rows, own hand first", "[game][goals]") {
    kr::sim::World world = makeWorld();
    Goal all;
    all.kind = GoalKind::Victory;
    all.nodes = {{.kind = ConditionKind::All, .size = 4},
                 destroyWalls(1),
                 {.kind = ConditionKind::Count, .op = CompareOp::AtLeast, .hand = 0, .value = 3, .houses = 1},
                 timeAt(600)};
    REQUIRE(world.setGoals(0, {all}));

    const auto rows = kr::game::describeGoals(world, 0, texts());

    REQUIRE(rows.size() == 3);
    CHECK(rows[0].text == "You: Have 3 buildings (Wall)");
    CHECK(rows[0].progress == "0/3");
    CHECK_FALSE(rows[0].met);
    CHECK(rows[1].text == "AI 2's buildings (Wall) destroyed");
    CHECK(rows[1].progress == "done");
    CHECK(rows[1].met);
    CHECK(rows[2].text == "Time 1:00");
    CHECK(rows[2].progress == "1:00 left");
    for (const auto& row : rows) {
        CHECK(row.group == kr::game::GoalGroup::Victory);
        CHECK(row.depth == 0);
        CHECK_FALSE(row.heading);
    }
}

TEST_CASE("describeGoals gives an Any tree a sub-heading and indented rows", "[game][goals]") {
    kr::sim::World world = makeWorld();
    Goal any;
    any.kind = GoalKind::Victory;
    any.nodes = {{.kind = ConditionKind::Any, .size = 3},
                 {.kind = ConditionKind::Outcome, .hand = 1, .outcome = kr::sim::HandOutcome::Lost},
                 timeAt(600)};
    REQUIRE(world.setGoals(0, {any}));

    const auto rows = kr::game::describeGoals(world, 0, texts());

    REQUIRE(rows.size() == 3);
    CHECK(rows[0].heading);
    CHECK(rows[0].text == "One of:");
    CHECK(rows[0].depth == 0);
    CHECK(rows[1].text == "AI 2 defeated");
    CHECK(rows[1].depth == 1);
    CHECK(rows[1].progress.empty());
    CHECK(rows[2].text == "Time 1:00");
    CHECK(rows[2].depth == 1);
}

TEST_CASE("describeGoals merges leaves that differ only in hand and groups Victory before Defeat",
          "[game][goals]") {
    kr::sim::World world = makeWorld();
    Goal survive;
    survive.kind = GoalKind::Survive;
    survive.nodes = {
        {.kind = ConditionKind::Count, .op = CompareOp::AtLeast, .hand = 0, .value = 1, .houses = 1}};
    Goal one;
    one.kind = GoalKind::Victory;
    one.nodes = {destroyWalls(1)};
    Goal two = one;
    two.nodes = {destroyWalls(2)};
    Goal three = one;
    three.nodes = {destroyWalls(3)};
    REQUIRE(world.setGoals(0, {survive, one, two, three}));

    const auto rows = kr::game::describeGoals(world, 0, texts());

    REQUIRE(rows.size() == 2);
    CHECK(rows[0].group == kr::game::GoalGroup::Victory);
    CHECK(rows[0].text == "Enemies' buildings (Wall) destroyed");
    CHECK(rows[0].progress == "done");
    CHECK(rows[1].group == kr::game::GoalGroup::Defeat);
    CHECK(rows[1].text == "Your buildings (Wall) saved");
}
