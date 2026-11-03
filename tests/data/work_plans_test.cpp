#include <kr/data/house_types.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/data/work_plans.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

using kr::data::FieldWorkKind;
using kr::data::HouseAction;
using kr::data::parseWorkPlans;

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
    CHECK(sawmill->houseSteps[1].repeat == 25);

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
