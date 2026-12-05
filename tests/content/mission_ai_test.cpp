// readAiSetups: the classic AI settings of a mission script (ADR-0030 S1a,
// docs/research/kam-remake/ai-mission-settings.md Q1).
#include <kr/content/mission_ai.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string_view>

namespace {

    using kr::data::AiDefencePosition;
    using kr::data::AiTroopParams;
    using kr::data::UnitGroupType;

    kr::content::MissionAiSetups read(std::string_view text) {
        const auto commands = kr::data::tokenizeMission(text);
        return kr::content::readAiSetups(commands, kr::sim::Terrain(32, 32));
    }

}

TEST_CASE("SET_AI_PLAYER hands get their start position, troop params and defence positions",
          "[content][ai]") {
    const auto setups = read("!SET_CURR_PLAYER 0 !SET_AI_DEFENSE 5 5 0 0 1 0 "
                             "!SET_CURR_PLAYER 2 !SET_AI_PLAYER !SET_AI_START_POSITION 7 9 "
                             "!SET_AI_CHARACTER TROUP_PARAM 2 8 4 "
                             "!SET_AI_CHARACTER TROUP_PARAM 4 1 1 " // no such group type
                             "!SET_AI_DEFENSE 10 12 3 1 5 0 "
                             "!SET_AI_DEFENSE 200 12 3 1 5 0 " // off the map
                             "!SET_AI_DEFENSE 11 4 2 240 5 0 " // the TPR 3 typo: skipped
                             "!SET_AI_DEFENSE 20 21 7 2 10 1 "
                             "!SET_AI_START_POSITION 300 300 "); // off the map: ignored
    CHECK_FALSE(setups[0].has_value()); // settings without SET_AI_PLAYER make no computer hand
    CHECK_FALSE(setups[1].has_value());
    REQUIRE(setups[2].has_value());
    const kr::data::AiSetup& setup = *setups[2];
    CHECK(setup.startX == 7);
    CHECK(setup.startY == 9);
    CHECK(setup.troops[0] == AiTroopParams{.groupSize = 9, .unitsPerRow = 3});
    CHECK(setup.troops[2] == AiTroopParams{.groupSize = 8, .unitsPerRow = 4});
    CHECK(setup.defence == std::vector<AiDefencePosition>{{.x = 10,
                                                           .y = 12,
                                                           .direction = 3,
                                                           .groupType = UnitGroupType::AntiHorse,
                                                           .radius = 5,
                                                           .backLine = false},
                                                          {.x = 20,
                                                           .y = 21,
                                                           .direction = 7,
                                                           .groupType = UnitGroupType::Ranged,
                                                           .radius = 10,
                                                           .backLine = true}});
}

TEST_CASE("SET_AI_PLAYER with a hand number names that hand", "[content][ai]") {
    const auto setups = read("!SET_CURR_PLAYER 0 !SET_AI_PLAYER 3 !SET_CURR_PLAYER 1 !SET_AI_PLAYER 99");
    CHECK_FALSE(setups[0].has_value());
    CHECK(setups[1].has_value()); // out of range: the current hand
    CHECK(setups[3].has_value());
}
