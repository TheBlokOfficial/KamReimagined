#include <kr/data/house_types.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/data/work_plans.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>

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
