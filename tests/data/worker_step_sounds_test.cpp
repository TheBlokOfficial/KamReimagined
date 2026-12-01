#include <kr/data/worker_step_sounds.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using kr::data::parseWorkerStepSounds;
using kr::data::UnitAction;

namespace {
    std::string workerStepJson(const std::string& entry) {
        return R"({"comment": "x", "units": {"woodcutter": [)" + entry + "]}}";
    }
}

TEST_CASE("a worker step sound table reads its trigger and presentation columns", "[data][audio]") {
    const auto result = parseWorkerStepSounds(workerStepJson(
        R"({"anim": "work1", "steps": [0, 8], "directions": ["n", "nw"], "effect": 29, "gainPercent": 140})"));
    REQUIRE(result.ok());
    const auto& sounds = result.table.units.at("woodcutter");
    REQUIRE(sounds.size() == 1);
    CHECK(sounds[0].anim == UnitAction::Work1);
    CHECK(sounds[0].steps == std::vector<std::uint8_t>{0, 8});
    CHECK(sounds[0].directions == 0x81);
    CHECK(sounds[0].effect == 29);
    CHECK(sounds[0].gainPercent == 140);
    // Without `directions` every facing sounds.
    const auto open = parseWorkerStepSounds(
        workerStepJson(R"({"anim": "work", "steps": [3], "effect": 6, "gainPercent": 100})"));
    REQUIRE(open.ok());
    CHECK(open.table.units.at("woodcutter")[0].directions == 0xFF);
}

TEST_CASE("a worker step sound table rejects bad entries", "[data][audio]") {
    SECTION("an animation that is not work") {
        CHECK_FALSE(parseWorkerStepSounds(
                        workerStepJson(R"({"anim": "walk", "steps": [0], "effect": 6, "gainPercent": 100})"))
                        .ok());
    }
    SECTION("an unknown direction") {
        CHECK_FALSE(
            parseWorkerStepSounds(workerStepJson(R"({"anim": "work", "steps": [0], "directions": ["north"],
                                                             "effect": 6, "gainPercent": 100})"))
                .ok());
    }
    SECTION("a repeated direction") {
        CHECK_FALSE(
            parseWorkerStepSounds(workerStepJson(R"({"anim": "work", "steps": [0], "directions": ["n", "n"],
                                                             "effect": 6, "gainPercent": 100})"))
                .ok());
    }
    SECTION("no steps") {
        CHECK_FALSE(parseWorkerStepSounds(
                        workerStepJson(R"({"anim": "work", "steps": [], "effect": 6, "gainPercent": 100})"))
                        .ok());
    }
    SECTION("an effect past sounds.dat") {
        CHECK_FALSE(parseWorkerStepSounds(
                        workerStepJson(R"({"anim": "work", "steps": [0], "effect": 74, "gainPercent": 100})"))
                        .ok());
    }
    SECTION("not JSON") {
        CHECK_FALSE(parseWorkerStepSounds("{").ok());
    }
}

TEST_CASE("worker_steps.json reads", "[data][audio]") {
    const auto result = kr::data::readWorkerStepSounds(KR_SOUND_ASSETS_DIR "/worker_steps.json");
    REQUIRE(result.ok());
    // KM_UnitActionStay.pas:78-91: the woodcutter chops at Work step 3 facing away from north and plants
    // at step 0 facing north; the farmer sows at gain 0.6.
    const auto& woodcutter = result.table.units.at("woodcutter");
    REQUIRE(woodcutter.size() == 2);
    CHECK(woodcutter[0].effect == 6);
    CHECK(woodcutter[0].directions == 0xFE);
    CHECK(woodcutter[1].effect == 29);
    CHECK(woodcutter[1].directions == 0x01);
    CHECK(result.table.units.at("farmer").at(1).gainPercent == 60);
}
