#include <kr/ai/classic_controller.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <vector>

using namespace kr;

// A save restores who plays an AI hand from the kind and setup bytes alone (ADR-0030 "State").
TEST_CASE("The AI factory makes a ClassicController again from its saved setup", "[ai][save]") {
    data::AiSetup setup;
    setup.startX = 12;
    setup.defence.push_back({.x = 5,
                             .y = 9,
                             .direction = 2,
                             .groupType = data::UnitGroupType::AntiHorse,
                             .radius = 1,
                             .backLine = true});
    const ai::ClassicController original(setup);
    const std::vector<std::byte> setupBytes = original.saveSetup();
    const std::vector<std::byte> stateBytes = original.saveState();

    const std::unique_ptr<ai::Controller> restored =
        ai::restoreController(ai::makeController, original.kind(), original.setupVersion(), setupBytes,
                              original.kind(), original.stateVersion(), stateBytes);
    REQUIRE(restored);
    CHECK(restored->kind() == ai::kClassicControllerKind);
    CHECK(static_cast<const ai::ClassicController&>(*restored).setup() == setup);

    CHECK_FALSE(ai::makeController(ai::kClassicControllerKind + 1, original.setupVersion(), setupBytes));
    CHECK_FALSE(ai::makeController(ai::kClassicControllerKind, original.setupVersion() + 1, setupBytes));
}

TEST_CASE("The classic AI cycle runs every 27 ticks, staggered by hand", "[ai]") {
    CHECK(ai::isClassicCycleTick(0, 0));
    CHECK(ai::isClassicCycleTick(27, 0));
    CHECK_FALSE(ai::isClassicCycleTick(1, 0));
    CHECK(ai::isClassicCycleTick(25, 2));
    CHECK_FALSE(ai::isClassicCycleTick(27, 2));
}
