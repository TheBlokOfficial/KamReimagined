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

    // The last position's group type byte sits 4 bytes from the end (radius u16, backLine bool follow).
    bytes[bytes.size() - 4] = std::byte{4};
    CHECK_FALSE(data::loadAiSetup(data::kAiSetupVersion, bytes));
}
