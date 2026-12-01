#include <kr/data/house_work_sounds.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using kr::data::HouseAction;
using kr::data::parseHouseWorkSounds;

namespace {
    std::string houseWorkJson(const std::string& entry) {
        return R"({"comment": "x", "houses": {"mill": [)" + entry + "]}}";
    }
}

TEST_CASE("a house work sound table reads its trigger and presentation columns", "[data][audio]") {
    const auto result = parseHouseWorkSounds(
        houseWorkJson(R"({"work": "work2", "steps": [0, 13], "effect": 10, "gainPercent": 150})"));
    REQUIRE(result.ok());
    const auto& sounds = result.table.houses.at("mill");
    REQUIRE(sounds.size() == 1);
    CHECK(sounds[0].work == HouseAction::Work2);
    CHECK(sounds[0].steps == std::vector<std::uint8_t>{0, 13});
    CHECK(sounds[0].effect == 10);
    CHECK(sounds[0].gainPercent == 150);
}

TEST_CASE("a house work sound table rejects bad entries", "[data][audio]") {
    SECTION("an unknown work") {
        CHECK_FALSE(parseHouseWorkSounds(
                        houseWorkJson(R"({"work": "work6", "steps": [0], "effect": 10, "gainPercent": 100})"))
                        .ok());
    }
    SECTION("no steps") {
        CHECK_FALSE(parseHouseWorkSounds(
                        houseWorkJson(R"({"work": "work1", "steps": [], "effect": 10, "gainPercent": 100})"))
                        .ok());
    }
    SECTION("an effect past sounds.dat") {
        CHECK_FALSE(parseHouseWorkSounds(
                        houseWorkJson(R"({"work": "work1", "steps": [0], "effect": 74, "gainPercent": 100})"))
                        .ok());
    }
    SECTION("a fractional gain") {
        CHECK_FALSE(parseHouseWorkSounds(
                        houseWorkJson(R"({"work": "work1", "steps": [0], "effect": 10, "gainPercent": 1.5})"))
                        .ok());
    }
    SECTION("an unknown member") {
        CHECK_FALSE(
            parseHouseWorkSounds(
                houseWorkJson(R"({"work": "work1", "steps": [0], "effect": 10, "gainPercent": 100, "x": 1})"))
                .ok());
    }
    SECTION("not JSON") {
        CHECK_FALSE(parseHouseWorkSounds("{").ok());
    }
}

TEST_CASE("a house work sound table reads and checks its beast noises", "[data][audio]") {
    const auto withNoises = [](const std::string& noises) {
        return parseHouseWorkSounds(R"({"houses": {}, "beastNoises": {"swine_farm": )" + noises + "}}");
    };
    const auto result = withNoises("[16, 17, 18, 19]");
    REQUIRE(result.ok());
    CHECK(result.table.beastNoises.at("swine_farm") == std::vector<std::uint8_t>{16, 17, 18, 19});
    CHECK_FALSE(withNoises("[]").ok());
    CHECK_FALSE(withNoises("[74]").ok());
    CHECK_FALSE(withNoises("16").ok());
}

TEST_CASE("house_work.json reads", "[data][audio]") {
    const auto result = kr::data::readHouseWorkSounds(KR_SOUND_ASSETS_DIR "/house_work.json");
    REQUIRE(result.ok());
    // KM_Houses.pas:2077-2115: the mill's Work2 step 0 plays sfxMill, the school's Work5 step 28 its ding.
    const auto& mill = result.table.houses.at("mill");
    REQUIRE(mill.size() == 1);
    CHECK(mill[0].work == HouseAction::Work2);
    CHECK(mill[0].steps == std::vector<std::uint8_t>{0});
    CHECK(mill[0].effect == 10);
    CHECK(result.table.houses.at("school").at(0).effect == 72);
    // KM_HouseSwineStable.pas:79-81: sfxHorse1..4 and sfxPig1..4.
    CHECK(result.table.beastNoises.at("stables") == std::vector<std::uint8_t>{66, 67, 68, 69});
    CHECK(result.table.beastNoises.at("swine_farm") == std::vector<std::uint8_t>{16, 17, 18, 19});
}
