#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/data/work_plans.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

using kr::data::DepositResource;
using kr::data::FieldWorkKind;
using kr::data::HouseAction;
using kr::data::parseWorkPlans;
using kr::data::StepRepeat;

namespace {

    std::string plansJson(const std::string& entries) {
        return R"({"plans": [)" + entries + "]}";
    }

    constexpr const char* kSawmill = R"({"house": "sawmill", "consumes": [{"ware": "trunk", "count": 1}],
        "produces": ["timber"], "houseSteps": [{"action": "work1", "repeat": 1}, {"action": "work2", "repeat": 25}]})";

}

TEST_CASE("parseWorkPlans reads a house plan and a field plan", "[data][houses]") {
    const auto read = parseWorkPlans(
        plansJson(std::string(kSawmill) + R"(, {"house": "woodcutter", "fieldRange": 10, "fieldWork": [
            {"kind": "chop", "workCycle": 15, "beforeEffect": 10, "afterWorkDelay": 20, "product": "trunk"},
            {"kind": "plant", "workCycle": 12, "afterWorkDelay": 0}]})"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    REQUIRE(read.table.plans.size() == 2);

    const auto* sawmill = read.table.find("sawmill");
    REQUIRE(sawmill != nullptr);
    CHECK(sawmill->consumes.at(0).ware == "trunk");
    CHECK(sawmill->produces.at(0) == "timber");
    REQUIRE(sawmill->houseSteps.size() == 2);
    CHECK(sawmill->houseSteps[1].action == HouseAction::Work2);
    CHECK(sawmill->houseSteps[1].repeat == StepRepeat{25, 1});

    const auto* woodcutter = read.table.find("woodcutter");
    REQUIRE(woodcutter != nullptr);
    CHECK(woodcutter->fieldRange == 10);
    REQUIRE(woodcutter->fieldWork.size() == 2);
    CHECK(woodcutter->fieldWork[0].kind == FieldWorkKind::Chop);
    CHECK(woodcutter->fieldWork[0].beforeEffect == 10);
    CHECK(woodcutter->fieldWork[0].product == "trunk");
    CHECK(woodcutter->fieldWork[1].beforeEffect == 1); // the default
    CHECK(woodcutter->fieldWork[1].product.empty());
    CHECK(read.table.find("quarry") == nullptr);
}

// ADR-0019 §6: every field kind by name, and the hand layers with their defaults.
TEST_CASE("parseWorkPlans reads the field kinds and their hand layers", "[data][houses]") {
    const auto read = parseWorkPlans(plansJson(R"({"house": "farm", "fieldRange": 6, "fieldWork": [
        {"kind": "chop", "workCycle": 1, "afterWorkDelay": 0, "walkOut": "walk_booty", "walkBack": "walk_tool2"},
        {"kind": "plant", "workCycle": 1, "afterWorkDelay": 0, "walkOut": "walk_tool", "walkBackEmpty": "walk_arm"},
        {"kind": "stone", "workCycle": 1, "afterWorkDelay": 0},
        {"kind": "fish", "workCycle": 1, "afterWorkDelay": 0},
        {"kind": "cornCut", "workCycle": 1, "afterWorkDelay": 0},
        {"kind": "cornSow", "workCycle": 1, "afterWorkDelay": 0},
        {"kind": "wine", "workCycle": 1, "afterWorkDelay": 0}]})"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& work = read.table.plans.at(0).fieldWork;
    REQUIRE(work.size() == 7);
    for (std::size_t i = 0; i < work.size(); ++i) {
        CHECK(work[i].kind == static_cast<FieldWorkKind>(i));
    }
    using kr::data::UnitAction;
    CHECK(work[0].walkOut == UnitAction::WalkBooty);
    CHECK(work[0].walkBack == UnitAction::WalkTool2);
    CHECK(work[0].walkBackEmpty == UnitAction::WalkBooty); // defaults to walkOut
    CHECK(work[1].walkOut == UnitAction::WalkTool);
    CHECK(work[1].walkBackEmpty == UnitAction::WalkArm);
    CHECK(work[2].walkOut == UnitAction::WalkArm); // the default
    CHECK(work[2].walkBack == UnitAction::WalkArm);
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"house": "farm", "fieldRange": 6, "fieldWork": [
        {"kind": "chop", "workCycle": 1, "afterWorkDelay": 0, "walkOut": "walk"}]})"))
                    .ok()); // not a hand layer
}

TEST_CASE("parseWorkPlans reads a field kind's work animation and retarget layer", "[data][houses]") {
    const auto read = parseWorkPlans(plansJson(R"({"house": "farm", "fieldRange": 6, "fieldWork": [
        {"kind": "cornCut", "workCycle": 1, "afterWorkDelay": 0, "walkOut": "walk_tool"},
        {"kind": "cornSow", "workCycle": 1, "afterWorkDelay": 0, "workAnimation": "work1",
         "walkBackRetarget": "walk_booty"},
        {"kind": "wine", "workCycle": 1, "afterWorkDelay": 0, "workAnimation": "work2"}]})"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& work = read.table.plans.at(0).fieldWork;
    REQUIRE(work.size() == 3);
    using kr::data::UnitAction;
    CHECK(work[0].workAnimation == UnitAction::Work);        // the default
    CHECK(work[0].walkBackRetarget == UnitAction::WalkTool); // defaults to walkOut
    CHECK(work[1].workAnimation == UnitAction::Work1);
    CHECK(work[1].walkBackRetarget == UnitAction::WalkBooty);
    CHECK(work[2].workAnimation == UnitAction::Work2);
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"house": "farm", "fieldRange": 6, "fieldWork": [
        {"kind": "cornSow", "workCycle": 1, "afterWorkDelay": 0, "workAnimation": "walk"}]})"))
                    .ok()); // not a work animation
}

// economy-g3-production.md §4 Fish row: throw 13 ticks, loop 10 x frames, pull 15 ticks.
TEST_CASE("work_plans.json gives the fisherman three work phases", "[data][houses]") {
    using kr::data::FieldWorkPhase;
    using kr::data::UnitAction;
    const auto plans = kr::data::readWorkPlans(KR_HOUSES_ASSETS_DIR "/work_plans.json");
    INFO(plans.error.toString());
    REQUIRE(plans.ok());
    const auto* fisherman = plans.table.find("fisherman");
    REQUIRE(fisherman != nullptr);
    CHECK(fisherman->fieldRange == 14);
    REQUIRE(fisherman->fieldWork.size() == 1);
    const auto& fish = fisherman->fieldWork[0];
    CHECK(fish.kind == FieldWorkKind::Fish);
    CHECK(fish.walkOut == UnitAction::WalkArm); // plain Walk
    CHECK(fish.walkBack == UnitAction::WalkTool);
    CHECK(fish.walkBackEmpty == UnitAction::WalkArm);
    CHECK(fish.workPhases == std::vector<FieldWorkPhase>{{UnitAction::Work1, 13, 0},
                                                         {UnitAction::Work2, 0, 10},
                                                         {UnitAction::Work, 15, 0}});
}

TEST_CASE("parseWorkPlans rejects a malformed work phase list", "[data][houses]") {
    const auto field = [](const std::string& members) {
        return parseWorkPlans(plansJson(R"({"house": "fisherman", "fieldRange": 14, "fieldWork": [
            {"kind": "fish", "afterWorkDelay": 0, )" +
                                        members + "}]}"));
    };
    CHECK(field(R"("workPhases": [{"animation": "work", "ticks": 3}])").ok());
    CHECK_FALSE(field(R"("workCycle": 2, "workPhases": [{"animation": "work", "ticks": 3}])").ok());
    CHECK_FALSE(field(R"("workPhases": [{"animation": "work", "ticks": 3, "cycles": 1}])").ok());
    CHECK_FALSE(field(R"("workPhases": [{"animation": "work"}])").ok());
    CHECK_FALSE(field(R"("workPhases": [{"animation": "work", "cycles": 0}])").ok());
    CHECK_FALSE(field(R"("workPhases": [])").ok());
    CHECK_FALSE(field(R"("workPhases": [{"animation": "work", "ticks": 1}, {"animation": "work", "ticks": 1},
        {"animation": "work", "ticks": 1}, {"animation": "work", "ticks": 1},
        {"animation": "work", "ticks": 1}])")
                    .ok());
    CHECK_FALSE(field("").ok()); // neither workCycle nor workPhases
}

// economy-g3-production.md, per-kind data: the farm cuts, then sows.
TEST_CASE("work_plans.json gives the farm its corn cut and sow", "[data][houses]") {
    const auto plans = kr::data::readWorkPlans(KR_HOUSES_ASSETS_DIR "/work_plans.json");
    INFO(plans.error.toString());
    REQUIRE(plans.ok());
    const auto* farm = plans.table.find("farm");
    REQUIRE(farm != nullptr);
    CHECK(farm->fieldRange == 10);
    CHECK(farm->produces == std::vector<std::string>{"corn"});
    CHECK(farm->houseSteps.empty());
    REQUIRE(farm->fieldWork.size() == 2);
    using kr::data::UnitAction;
    const auto& cut = farm->fieldWork[0];
    CHECK(cut.kind == FieldWorkKind::CornCut);
    CHECK(cut.workCycle == 6);
    CHECK(cut.afterWorkDelay == 0);
    CHECK(cut.product == "corn");
    CHECK(cut.workAnimation == UnitAction::Work);
    CHECK(cut.walkOut == UnitAction::WalkTool);
    CHECK(cut.walkBack == UnitAction::WalkBooty);
    CHECK(cut.walkBackRetarget == UnitAction::WalkTool); // sowed instead, back with the tool
    const auto& sow = farm->fieldWork[1];
    CHECK(sow.kind == FieldWorkKind::CornSow);
    CHECK(sow.workCycle == 10);
    CHECK(sow.afterWorkDelay == 0);
    CHECK(sow.product.empty());
    CHECK(sow.workAnimation == UnitAction::Work1);
    CHECK(sow.walkOut == UnitAction::WalkArm); // plain Walk
    CHECK(sow.walkBackEmpty == UnitAction::WalkArm);
}

TEST_CASE("houseEconomyTable normalises a field work to a non-empty phase list", "[data][houses]") {
    using kr::data::FieldWorkPhase;
    using kr::data::UnitAction;
    const auto houses = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    const auto units = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    const auto plans = kr::data::readWorkPlans(KR_HOUSES_ASSETS_DIR "/work_plans.json");
    REQUIRE(houses.ok());
    REQUIRE(wares.ok());
    REQUIRE(units.ok());
    REQUIRE(plans.ok());
    kr::data::HouseDatFile dat;
    for (std::size_t id = 0; id < dat.records.size(); ++id) {
        if (id != kr::data::kHouseDatUnusedRecord) {
            dat.records[id].emplace();
        }
    }
    const auto economy =
        kr::data::houseEconomyTable(houses.table, dat, wares.table, units.table, plans.table);
    INFO(economy.error);
    REQUIRE(economy.ok());
    const auto of = [&](const char* key) -> const kr::data::HouseEconomy& {
        return economy
            .houses[std::ranges::find(houses.table.types, key, &kr::data::HouseTypeDefinition::key)->id];
    };
    CHECK(of("fisherman").fieldWork.at(0).phases == std::vector<FieldWorkPhase>{{UnitAction::Work1, 13, 0},
                                                                                {UnitAction::Work2, 0, 10},
                                                                                {UnitAction::Work, 15, 0}});
    // Woodcutter chop: workCycle 15 of the default work animation.
    CHECK(of("woodcutter").fieldWork.at(0).phases == std::vector<FieldWorkPhase>{{UnitAction::Work, 0, 15}});
    // Vineyard: workCycle 5 of work2.
    CHECK(of("vineyard").fieldWork.at(0).phases == std::vector<FieldWorkPhase>{{UnitAction::Work2, 0, 5}});
}

// economy-g3-production.md C3: a group is unrolled in place and a decimal repeat stays an exact fraction.
TEST_CASE("parseWorkPlans unrolls a step group and reads a fractional repeat", "[data][houses]") {
    const auto read = parseWorkPlans(plansJson(R"({"house": "iron_smithy", "houseSteps": [
        {"group": [{"action": "work2", "repeat": 1}, {"action": "work3", "repeat": 1}], "times": 4},
        {"action": "work2", "repeat": 2.5}, {"action": "work3", "repeat": 0.25}, {"action": "work3", "repeat": 0.1}]})"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& steps = read.table.plans.at(0).houseSteps;
    REQUIRE(steps.size() == 11);
    for (std::size_t i = 0; i < 8; ++i) {
        CHECK(steps[i].action == (i % 2 == 0 ? HouseAction::Work2 : HouseAction::Work3));
        CHECK(steps[i].repeat == StepRepeat{1, 1});
    }
    CHECK(steps[8].repeat == StepRepeat{5, 2});
    CHECK(steps[9].repeat == StepRepeat{1, 4});
    CHECK(steps[10].repeat == StepRepeat{1, 10});
}

TEST_CASE("parseWorkPlans rejects a bad repeat and a plan over 24 house steps", "[data][houses]") {
    const auto steps = [](const std::string& list) {
        return parseWorkPlans(plansJson(R"({"house": "mill", "houseSteps": [)" + list + "]}")).ok();
    };
    const auto step = [](const std::string& repeat) {
        return R"({"action": "work2", "repeat": )" + repeat + "}";
    };
    CHECK(steps(step("255")));
    CHECK(steps(step("0.001")));
    for (const char* bad : {"0", "0.0", "-1", "256", "255.5", "0.0001", "1e1", "\"1\""}) {
        INFO(bad);
        CHECK_FALSE(steps(step(bad)));
    }
    const std::string twelve = R"({"group": [)" + step("1") + ", " + step("1") + R"(], "times": 6})";
    CHECK(steps(twelve + ", " + twelve));                          // 24 steps: Remake's MAX_WORKPLAN
    CHECK_FALSE(steps(twelve + ", " + twelve + ", " + step("1"))); // 25
    CHECK_FALSE(steps(R"({"group": [], "times": 1})"));
    CHECK_FALSE(steps(R"({"group": [)" + step("1") + R"(], "times": 0})"));
}

TEST_CASE("parseWorkPlans rejects a malformed file", "[data][houses]") {
    CHECK_FALSE(parseWorkPlans("{").ok());
    CHECK_FALSE(parseWorkPlans(R"({"plans": 3})").ok());
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"consumes": []})")).ok());                 // no house
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"house": "sawmill", "extra": 1})")).ok()); // unknown member
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"house": "sawmill", "houseSteps": [
        {"action": "idle", "repeat": 1}]})"))
                    .ok()); // not a work step
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"house": "sawmill", "houseSteps": [
        {"action": "work1", "repeat": 0}]})"))
                    .ok()); // repeat is at least 1
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"house": "woodcutter", "fieldWork": [
        {"kind": "dig", "workCycle": 1, "afterWorkDelay": 0}]})"))
                    .ok()); // unknown kind
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"house": "woodcutter", "fieldWork": [
        {"kind": "chop", "workCycle": 0, "afterWorkDelay": 0}]})"))
                    .ok()); // no work cycles
    CHECK_FALSE(parseWorkPlans(plansJson(R"({"house": "woodcutter", "fieldWork": [
        {"kind": "chop", "workCycle": 1, "afterWorkDelay": 0}]})"))
                    .ok()); // field work without a range
    CHECK_FALSE(parseWorkPlans(plansJson(std::string(kSawmill) + ", " + kSawmill)).ok()); // a house twice
}

TEST_CASE("parseWorkPlans reads an order house's recipes", "[data][houses]") {
    const auto read = parseWorkPlans(plansJson(R"({"house": "armor_workshop", "recipes": [
        {"ware": "wooden_shield", "consumes": [{"ware": "timber"}]},
        {"ware": "leather_armor", "consumes": [{"ware": "leather", "count": 2}]}]})"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& recipes = read.table.plans.at(0).recipes;
    REQUIRE(recipes.size() == 2);
    CHECK(recipes[0].consumes.at(0).count == 1);
    CHECK(recipes[1].ware == "leather_armor");
    CHECK(recipes[1].consumes.at(0).ware == "leather");
    CHECK(recipes[1].consumes.at(0).count == 2);
    CHECK_FALSE(
        parseWorkPlans(plansJson(R"({"house": "armor_workshop", "recipes": [{"consumes": []}]})")).ok());
}

// economy-g3-production.md C5: a plan uses only its house's slots, and an order house has one recipe per
// output, joined by the output's slot.
TEST_CASE("houseEconomyTable joins recipes by output slot and rejects plans off the house's slots",
          "[data][houses]") {
    const auto houses = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    const auto units = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    const auto plans = kr::data::readWorkPlans(KR_HOUSES_ASSETS_DIR "/work_plans.json");
    REQUIRE(houses.ok());
    REQUIRE(wares.ok());
    REQUIRE(units.ok());
    REQUIRE(plans.ok());
    kr::data::HouseDatFile dat;
    for (std::size_t id = 0; id < dat.records.size(); ++id) {
        if (id != kr::data::kHouseDatUnusedRecord) {
            dat.records[id].emplace();
        }
    }
    const auto economy = [&](const auto& change) {
        kr::data::WorkPlanTable table = plans.table;
        change(table);
        return kr::data::houseEconomyTable(houses.table, dat, wares.table, units.table, table);
    };
    const auto plan = [](kr::data::WorkPlanTable& table, const char* key) -> kr::data::HouseWorkPlan& {
        return *std::ranges::find(table.plans, key, &kr::data::HouseWorkPlan::house);
    };
    // houses.json: the armor workshop's outputs are wooden_shield, leather_armor.
    const auto reversed =
        economy([&](auto& table) { std::ranges::reverse(plan(table, "armor_workshop").recipes); });
    INFO(reversed.error);
    REQUIRE(reversed.ok());
    const auto of = [&](const char* key) -> const kr::data::HouseEconomy& {
        return reversed
            .houses[std::ranges::find(houses.table.types, key, &kr::data::HouseTypeDefinition::key)->id];
    };
    REQUIRE(of("armor_workshop").recipes.size() == 2);
    CHECK(of("armor_workshop").recipes[1].at(0).ware == *wares.table.idOfKey("leather"));
    CHECK(of("sawmill").recipes.empty());

    CHECK_FALSE(economy([&](auto& table) { plan(table, "armor_workshop").recipes[0].ware = "sword"; }).ok());
    CHECK_FALSE(economy([&](auto& table) { plan(table, "sawmill").consumes[0].ware = "iron"; }).ok());
    CHECK_FALSE(economy([&](auto& table) {
                    plan(table, "weapon_workshop").recipes[0].consumes[0].ware = "iron";
                }).ok());
    CHECK_FALSE(economy([&](auto& table) { plan(table, "armor_smithy").recipes.pop_back(); }).ok());
    CHECK_FALSE(economy([&](auto& table) {
                    auto& recipes = plan(table, "armor_smithy").recipes;
                    recipes[1].ware = recipes[0].ware;
                }).ok());
    CHECK_FALSE(economy([&](auto& table) { plan(table, "weapon_smithy").produces = {"sword"}; }).ok());
    CHECK_FALSE(economy([&](auto& table) { plan(table, "sawmill").recipes = {{.ware = "timber"}}; }).ok());
}

TEST_CASE("checkWorkPlanReferences finds an unknown house or ware", "[data][houses]") {
    const auto houses = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    REQUIRE(houses.ok());
    REQUIRE(wares.ok());
    const auto check = [&](const std::string& entry) {
        const auto read = parseWorkPlans(plansJson(entry));
        REQUIRE(read.ok());
        return kr::data::checkWorkPlanReferences(read.table, houses.table, wares.table);
    };
    CHECK(check(kSawmill).empty());
    CHECK_FALSE(check(R"({"house": "sawmil"})").empty());
    CHECK_FALSE(check(R"({"house": "sawmill", "produces": ["plank"]})").empty());
    CHECK_FALSE(check(R"({"house": "sawmill", "consumes": [{"ware": "log"}]})").empty());
    CHECK_FALSE(check(R"({"house": "woodcutter", "fieldRange": 1, "fieldWork": [
        {"kind": "chop", "workCycle": 1, "afterWorkDelay": 0, "product": "log"}]})")
                    .empty());
}

TEST_CASE("work_plans.json gives the mines their ore areas and steps", "[data][houses]") {
    // The mines' ore areas and steps as Remake's deposit table gives them (economy-g3-deposits.md DP:18-29).
    const auto plans = kr::data::readWorkPlans(KR_HOUSES_ASSETS_DIR "/work_plans.json");
    REQUIRE(plans.ok());
    struct Expected {
        const char* house;
        DepositResource ore;
        int left, top, right, bottom;
        std::uint32_t work2;
    };
    for (const Expected& e : {Expected{"coal_mine", DepositResource::Coal, 4, 5, 5, 2, 23},
                              Expected{"iron_mine", DepositResource::Iron, 7, 11, 5, 2, 24},
                              Expected{"gold_mine", DepositResource::Gold, 7, 11, 6, 2, 24}}) {
        INFO(e.house);
        const auto* plan = plans.table.find(e.house);
        REQUIRE(plan != nullptr);
        REQUIRE(plan->oreArea.has_value());
        CHECK(plan->oreArea->ore == e.ore);
        CHECK(plan->oreArea->left == e.left);
        CHECK(plan->oreArea->top == e.top);
        CHECK(plan->oreArea->right == e.right);
        CHECK(plan->oreArea->bottom == e.bottom);
        REQUIRE(plan->houseSteps.size() == 3);
        CHECK(plan->houseSteps[1].action == HouseAction::Work2);
        CHECK(plan->houseSteps[1].repeat == StepRepeat{e.work2, 1});
        CHECK(plan->fieldWork.empty());
    }
}

TEST_CASE("parseWorkPlans rejects a malformed oreArea", "[data][houses]") {
    const auto mine = [](const std::string& area) {
        return plansJson(R"({"house": "coal_mine", )" + area + "}");
    };
    CHECK(parseWorkPlans(mine(R"("oreArea": {"ore": "coal", "left": 1, "top": 1, "right": 1, "bottom": 1})"))
              .ok());
    CHECK_FALSE(
        parseWorkPlans(mine(R"("oreArea": {"ore": "stone", "left": 1, "top": 1, "right": 1, "bottom": 1})"))
            .ok());
    CHECK_FALSE(parseWorkPlans(mine(R"("oreArea": {"ore": "coal", "left": 1, "top": 1, "right": 1})")).ok());
    CHECK_FALSE(
        parseWorkPlans(mine(R"("oreArea": {"ore": "coal", "left": 32, "top": 1, "right": 1, "bottom": 1})"))
            .ok());
    CHECK_FALSE(
        parseWorkPlans(
            mine(R"("oreArea": {"ore": "coal", "left": 1, "top": 1, "right": 1, "bottom": 1, "x": 1})"))
            .ok());
    CHECK_FALSE(
        parseWorkPlans(
            mine(R"("fieldRange": 3, "fieldWork": [{"kind": "stone", "workCycle": 1, "afterWorkDelay": 0}],
            "oreArea": {"ore": "coal", "left": 1, "top": 1, "right": 1, "bottom": 1})"))
            .ok());
}

TEST_CASE("work_plans.json marks the swine farm and stables as beast houses", "[data][houses]") {
    // economy-g3-production.md: swine (w2, w3) x4 then w2; stables w1..w5; one corn per cycle
    const auto plans = kr::data::readWorkPlans(KR_HOUSES_ASSETS_DIR "/work_plans.json");
    REQUIRE(plans.ok());
    for (const auto& [house, produces, steps] : {std::tuple{"swine_farm", std::size_t{2}, std::size_t{9}},
                                                 std::tuple{"stables", std::size_t{1}, std::size_t{5}}}) {
        INFO(house);
        const auto* plan = plans.table.find(house);
        REQUIRE(plan != nullptr);
        CHECK(plan->beasts);
        REQUIRE(plan->consumes.size() == 1);
        CHECK(plan->consumes[0].ware == "corn");
        CHECK(plan->consumes[0].count == 1);
        CHECK(plan->produces.size() == produces);
        CHECK(plan->houseSteps.size() == steps);
    }
    CHECK_FALSE(plans.table.find("mill")->beasts);
}

TEST_CASE("parseWorkPlans rejects 'beasts' on a plan that is not a plain producer", "[data][houses]") {
    const auto plan = [](const std::string& body) {
        return plansJson(R"({"house": "stables", )" + body + "}");
    };
    CHECK(parseWorkPlans(plan(R"("beasts": true, "produces": ["horse"])")).ok());
    CHECK_FALSE(parseWorkPlans(plan(R"("beasts": true)")).ok());
    CHECK_FALSE(parseWorkPlans(plan(R"("beasts": 1, "produces": ["horse"])")).ok());
    CHECK_FALSE(parseWorkPlans(plan(R"("beasts": true, "produces": ["horse"],
        "recipes": [{"ware": "horse", "consumes": [{"ware": "corn", "count": 1}]}])"))
                    .ok());
    CHECK_FALSE(parseWorkPlans(plan(R"("beasts": true, "produces": ["horse"], "fieldRange": 3,
        "fieldWork": [{"kind": "stone", "workCycle": 1, "afterWorkDelay": 0}])"))
                    .ok());
}

TEST_CASE("work_plans.json parses and agrees with houses.json and wares.json", "[data][houses]") {
    const auto plans = kr::data::readWorkPlans(KR_HOUSES_ASSETS_DIR "/work_plans.json");
    INFO(plans.error.toString());
    REQUIRE(plans.ok());
    const auto houses = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    REQUIRE(houses.ok());
    REQUIRE(wares.ok());
    CHECK(kr::data::checkWorkPlanReferences(plans.table, houses.table, wares.table).empty());
}
