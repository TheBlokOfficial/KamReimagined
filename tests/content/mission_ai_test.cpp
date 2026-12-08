// readAiSetups: the classic AI settings of a mission script (ADR-0030 S1a,
// docs/research/kam-remake/ai-mission-settings.md Q1).
#include <kr/content/mission_ai.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string_view>

namespace {

    using kr::data::AiAttack;
    using kr::data::AiAttackTarget;
    using kr::data::AiAttackType;
    using kr::data::AiDefencePosition;
    using kr::data::AiTroopParams;
    using kr::data::UnitGroupType;

    kr::content::MissionAiSetups read(std::string_view text, int mapSize = 32) {
        const auto commands = kr::data::tokenizeMission(text);
        return kr::content::readAiSetups(commands, kr::sim::Terrain(mapSize, mapSize));
    }

}

TEST_CASE("AI positions on the edge column or row are off the map, as in Remake's PointInMap",
          "[content][ai]") {
    const auto setups = read("!SET_CURR_PLAYER 1 !SET_AI_PLAYER !SET_AI_START_POSITION 32 5 "
                             "!SET_AI_DEFENSE 32 5 0 0 1 0 !SET_AI_DEFENSE 5 32 0 0 1 0 "
                             "!SET_AI_DEFENSE 31 31 0 0 1 0");
    REQUIRE(setups[1].has_value());
    CHECK(setups[1]->startX == kr::data::AiSetup{}.startX); // the edge start was ignored
    REQUIRE(setups[1]->defence.size() == 1);
    CHECK(setups[1]->defence[0].x == 31);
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

// S4b: the barracks settings; EQUIP_RATE sets both rates, a later field overrides, out of range is ignored.
TEST_CASE("SET_AI_ARMY_TYPE, SET_AI_NO_BUILD, equip rates and MAX_SOLDIER land on the hand",
          "[content][ai]") {
    const auto setups = read("!SET_CURR_PLAYER 1 !SET_AI_PLAYER !SET_AI_ARMY_TYPE 2 !SET_AI_ARMY_TYPE 4 "
                             "!SET_AI_NO_BUILD !SET_AI_CHARACTER EQUIP_RATE 700 "
                             "!SET_AI_CHARACTER EQUIP_RATE_LEATHER 600 "
                             "!SET_AI_CHARACTER EQUIP_RATE_IRON 70000 " // over a Word: ignored
                             "!SET_AI_CHARACTER EQUIP_RATE_LEATHER -1 " // ignored
                             "!SET_AI_CHARACTER MAX_SOLDIER 40 "
                             "!SET_CURR_PLAYER 2 !SET_AI_PLAYER !SET_AI_CHARACTER EQUIP_RATE_IRON 350");
    REQUIRE(setups[1].has_value());
    const kr::data::AiSetup& first = *setups[1];
    CHECK(first.armyType == kr::data::AiArmyType::Iron);
    CHECK(first.noBuild);
    CHECK(first.equipRateIron == 700);
    CHECK(first.equipRateLeather == 600);
    CHECK(first.maxSoldiers == 40);

    REQUIRE(setups[2].has_value());
    const kr::data::AiSetup& second = *setups[2];
    CHECK(second.armyType == kr::data::AiArmyType::IronThenLeather);
    CHECK_FALSE(second.noBuild);
    CHECK(second.equipRateIron == 350);
    CHECK(second.equipRateLeather == 1000);
    CHECK(second.maxSoldiers == -1);
}

// The lines as TSK02.dat and TSK05.dat write them: every field, TAKEALL without a number, CLEAR after COPY.
TEST_CASE("SET_AI_ATTACK records are stored by COPY_AI_ATTACK in the campaign's form", "[content][ai]") {
    const auto setups = read("!SET_CURR_PLAYER 1 !SET_AI_PLAYER "
                             "!SET_AI_ATTACK TYPE 1 !SET_AI_ATTACK TOTAL_AMOUNT 30 "
                             "!SET_AI_ATTACK TROUP_AMOUNT 0 2 !SET_AI_ATTACK TROUP_AMOUNT 1 0 "
                             "!SET_AI_ATTACK TROUP_AMOUNT 2 1 !SET_AI_ATTACK TROUP_AMOUNT 3 0 "
                             "!SET_AI_ATTACK COUNTER 54000 !SET_AI_ATTACK TARGET 3 "
                             "!SET_AI_ATTACK POSITION 31 85 !COPY_AI_ATTACK 0 !CLEAR_AI_ATTACK "
                             "!SET_AI_ATTACK TYPE 0 !SET_AI_ATTACK TOTAL_AMOUNT 1 !SET_AI_ATTACK TAKEALL "
                             "!SET_AI_ATTACK COUNTER 1200 !SET_AI_ATTACK TARGET 2 !COPY_AI_ATTACK 1 "
                             "!CLEAR_AI_ATTACK",
                             128);
    REQUIRE(setups[1].has_value());
    CHECK(setups[1]->attacks == std::vector<AiAttack>{{.type = AiAttackType::Once,
                                                       .counter = 54000,
                                                       .total = 30,
                                                       .groupAmounts = {2, 0, 1, 0},
                                                       .takeAll = false,
                                                       .target = AiAttackTarget::Position,
                                                       .x = 31,
                                                       .y = 85},
                                                      {.type = AiAttackType::Repeating,
                                                       .counter = 1200,
                                                       .total = 1,
                                                       .groupAmounts = {},
                                                       .takeAll = true,
                                                       .target = AiAttackTarget::ClosestHouseFromStart}});
}

// Remake keeps one pending record for the script: COPY does not reset it, nor does a hand change.
TEST_CASE("SET_AI_ATTACK fields carry over after COPY_AI_ATTACK until CLEAR_AI_ATTACK", "[content][ai]") {
    const auto setups =
        read("!SET_CURR_PLAYER 1 !SET_AI_PLAYER "
             "!SET_AI_ATTACK TYPE 2 !SET_AI_ATTACK COUNTER 600 !SET_AI_ATTACK TOTAL_AMOUNT 12 "
             "!SET_AI_ATTACK TROUP_AMOUNT 3 2 !SET_AI_ATTACK TARGET 1 !COPY_AI_ATTACK 0 "
             "!SET_AI_ATTACK TYPE 1 !SET_AI_ATTACK TYPE 7 " // out of range: kept
             "!SET_AI_ATTACK TARGET 9 !SET_AI_ATTACK TROUP_AMOUNT 4 5 "
             "!SET_AI_ATTACK POSITION 40 2 !SET_AI_ATTACK RANGE 8 !COPY_AI_ATTACK 1 "
             "!SET_CURR_PLAYER 2 !SET_AI_PLAYER !COPY_AI_ATTACK 0 "
             "!CLEAR_AI_ATTACK !SET_AI_ATTACK COUNTER 5 !COPY_AI_ATTACK 1");
    const AiAttack first{.type = AiAttackType::Repeating,
                         .counter = 600,
                         .total = 12,
                         .groupAmounts = {0, 0, 0, 2},
                         .target = AiAttackTarget::ClosestHouseFromGroup};
    AiAttack second = first;
    second.type = AiAttackType::Once;
    REQUIRE(setups[1].has_value());
    CHECK(setups[1]->attacks == std::vector<AiAttack>{first, second});
    REQUIRE(setups[2].has_value());
    CHECK(setups[2]->attacks == std::vector<AiAttack>{second, AiAttack{.counter = 5}});
}

TEST_CASE("SET_AI_PLAYER with a hand number names that hand", "[content][ai]") {
    const auto setups = read("!SET_CURR_PLAYER 0 !SET_AI_PLAYER 3 !SET_CURR_PLAYER 1 !SET_AI_PLAYER 99");
    CHECK_FALSE(setups[0].has_value());
    CHECK(setups[1].has_value()); // out of range: the current hand
    CHECK(setups[3].has_value());
}
