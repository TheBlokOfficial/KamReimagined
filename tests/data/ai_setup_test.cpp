#include <kr/data/ai_setup.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace kr;

namespace {

    data::AiSetup sampleSetup() {
        data::AiSetup setup;
        setup.startX = 40;
        setup.startY = 72;
        setup.troops[2] = {.groupSize = 6, .unitsPerRow = 2};
        setup.defence.push_back({.x = 30,
                                 .y = 50,
                                 .direction = 4,
                                 .groupType = data::UnitGroupType::Ranged,
                                 .radius = 1,
                                 .backLine = false});
        setup.defence.push_back({.x = 1023,
                                 .y = 7,
                                 .direction = 7,
                                 .groupType = data::UnitGroupType::Mounted,
                                 .radius = 20,
                                 .backLine = true});
        setup.attacks.push_back({.type = data::AiAttackType::Once,
                                 .counter = 54000,
                                 .total = 30,
                                 .groupAmounts = {2, 0, 1, 0},
                                 .takeAll = false,
                                 .target = data::AiAttackTarget::Position,
                                 .x = 31,
                                 .y = 85});
        setup.attacks.push_back({.type = data::AiAttackType::Repeating,
                                 .counter = 1200,
                                 .total = 65535,
                                 .groupAmounts = {0, 0, 0, 3},
                                 .takeAll = true,
                                 .target = data::AiAttackTarget::ClosestHouseFromStart,
                                 .x = 0,
                                 .y = 0});
        setup.armyType = data::AiArmyType::IronAndLeather;
        setup.equipRateIron = 350;
        setup.equipRateLeather = 65535;
        setup.maxSoldiers = -7;
        setup.noBuild = true;
        return setup;
    }

    // The version 3 army settings at the end: army type u8, two rates u16, max soldiers i32, noBuild bool.
    constexpr std::size_t kArmyBytes = 10;

    // What an older version loads: the army settings it did not have stay at their defaults.
    data::AiSetup withDefaultArmy(data::AiSetup setup) {
        const data::AiSetup defaults;
        setup.armyType = defaults.armyType;
        setup.equipRateIron = defaults.equipRateIron;
        setup.equipRateLeather = defaults.equipRateLeather;
        setup.maxSoldiers = defaults.maxSoldiers;
        setup.noBuild = defaults.noBuild;
        return setup;
    }

}

// The setup is a save's record of who plays an AI hand (ADR-0030 "State"), so it must come back whole.
TEST_CASE("AiSetup round-trips through its saved bytes", "[data][save]") {
    const data::AiSetup setup = sampleSetup();
    const std::vector<std::byte> bytes = data::saveAiSetup(setup);

    const std::optional<data::AiSetup> loaded = data::loadAiSetup(data::kAiSetupVersion, bytes);
    REQUIRE(loaded);
    CHECK(*loaded == setup);

    const std::optional<data::AiSetup> empty =
        data::loadAiSetup(data::kAiSetupVersion, data::saveAiSetup(data::AiSetup{}));
    REQUIRE(empty);
    CHECK(*empty == data::AiSetup{});
}

TEST_CASE("AiSetup refuses other versions, cut or trailing bytes and bad values", "[data][save]") {
    std::vector<std::byte> bytes = data::saveAiSetup(sampleSetup());

    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion + 1, bytes));
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, std::span(bytes).first(bytes.size() - 1)));

    std::vector<std::byte> trailing = bytes;
    trailing.push_back(std::byte{0});
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, trailing));

    // The army type is the first of the army settings at the end.
    std::vector<std::byte> badArmy = bytes;
    badArmy[badArmy.size() - kArmyBytes] = std::byte{4};
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, badArmy));

    // The last attack's target byte sits 5 bytes before the army settings (x and y u16 follow).
    bytes[bytes.size() - kArmyBytes - 5] = std::byte{4};
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, bytes));

    // Without attacks the last position's group type byte sits 8 bytes before the army settings (radius
    // u16, backLine bool, attack count u32 follow).
    data::AiSetup noAttacks = sampleSetup();
    noAttacks.attacks.clear();
    std::vector<std::byte> defenceOnly = data::saveAiSetup(noAttacks);
    defenceOnly[defenceOnly.size() - kArmyBytes - 8] = std::byte{4};
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, defenceOnly));
    // The defence count u32 follows the start position (4 bytes) and the troop params (16); a patched
    // count must not allocate, and a bad direction or attack type byte is refused.
    data::AiSetup withDefence = sampleSetup();
    REQUIRE_FALSE(withDefence.defence.empty());
    const std::vector<std::byte> full = data::saveAiSetup(withDefence);
    std::vector<std::byte> hugeDefence = full;
    for (std::size_t i = 20; i < 24; ++i) {
        hugeDefence[i] = std::byte{0xFF};
    }
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, hugeDefence));

    data::AiSetup oneAttack = sampleSetup();
    oneAttack.defence.clear();
    REQUIRE_FALSE(oneAttack.attacks.empty());
    std::vector<std::byte> hugeAttack = data::saveAiSetup(oneAttack);
    for (std::size_t i = 24; i < 28; ++i) { // the attack count follows the empty defence count
        hugeAttack[i] = std::byte{0xFF};
    }
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, hugeAttack));

    std::vector<std::byte> badAttackType = data::saveAiSetup(oneAttack);
    badAttackType[28] = std::byte{2}; // the first attack record starts with its type
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, badAttackType));

    std::vector<std::byte> badDirection = full;
    badDirection[28] = std::byte{8}; // the first defence record: x and y u16, then the direction
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, badDirection));
}

// A save written before the army settings keeps its AI hand: version 2 is the version 3 bytes without
// them, and loads with Remake's defaults.
TEST_CASE("AiSetup loads version 2 bytes with default army settings", "[data][save]") {
    std::vector<std::byte> bytes = data::saveAiSetup(sampleSetup());
    bytes.resize(bytes.size() - kArmyBytes);

    const std::optional<data::AiSetup> loaded = data::loadAiSetup(2, bytes);
    REQUIRE(loaded);
    CHECK(*loaded == withDefaultArmy(sampleSetup()));

    CHECK_FALSE(data::loadAiSetup(2, data::saveAiSetup(sampleSetup()))); // version 3 bytes are trailing in 2
}

// A save written before attacks existed keeps its AI hand: version 1 is the version 2 bytes without the
// attack count, and loads with no attacks.
TEST_CASE("AiSetup loads version 1 bytes without attacks", "[data][save]") {
    data::AiSetup setup = sampleSetup();
    setup.attacks.clear();
    std::vector<std::byte> bytes = data::saveAiSetup(setup);
    bytes.resize(bytes.size() - kArmyBytes - 4);

    const std::optional<data::AiSetup> loaded = data::loadAiSetup(1, bytes);
    REQUIRE(loaded);
    CHECK(*loaded == withDefaultArmy(setup));

    CHECK_FALSE(data::loadAiSetup(1, data::saveAiSetup(sampleSetup()))); // version 3 bytes are trailing in 1
    CHECK_FALSE(data::loadAiSetup(0, bytes));
}
