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

    // The last attack's target byte sits 5 bytes from the end (x and y u16 follow).
    bytes[bytes.size() - 5] = std::byte{4};
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, bytes));

    // Without attacks the last position's group type byte sits 8 bytes from the end (radius u16, backLine
    // bool, attack count u32 follow).
    data::AiSetup noAttacks = sampleSetup();
    noAttacks.attacks.clear();
    std::vector<std::byte> defenceOnly = data::saveAiSetup(noAttacks);
    defenceOnly[defenceOnly.size() - 8] = std::byte{4};
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, defenceOnly));
}

// A save written before attacks existed keeps its AI hand: version 1 is the version 2 bytes without the
// attack count, and loads with no attacks.
TEST_CASE("AiSetup loads version 1 bytes without attacks", "[data][save]") {
    data::AiSetup setup = sampleSetup();
    setup.attacks.clear();
    std::vector<std::byte> bytes = data::saveAiSetup(setup);
    bytes.resize(bytes.size() - 4);

    const std::optional<data::AiSetup> loaded = data::loadAiSetup(1, bytes);
    REQUIRE(loaded);
    CHECK(*loaded == setup);

    CHECK_FALSE(data::loadAiSetup(1, data::saveAiSetup(sampleSetup()))); // version 2 bytes are trailing in 1
    CHECK_FALSE(data::loadAiSetup(0, bytes));
}
