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
    const data::AiTactics tactics{.leashBeyondRadius = 8};
    const ai::ClassicController original(setup, tactics);
    const std::vector<std::byte> setupBytes = original.saveSetup();
    const std::vector<std::byte> stateBytes = original.saveState();

    const std::unique_ptr<ai::Controller> restored =
        ai::restoreController(ai::classicControllerFactory(tactics), original.kind(), original.setupVersion(),
                              setupBytes, original.kind(), original.stateVersion(), stateBytes);
    REQUIRE(restored);
    CHECK(restored->kind() == ai::kClassicControllerKind);
    CHECK(static_cast<const ai::ClassicController&>(*restored).setup() == setup);
    CHECK(static_cast<const ai::ClassicController&>(*restored).tactics() == tactics);

    CHECK_FALSE(
        ai::makeController(ai::kClassicControllerKind + 1, original.setupVersion(), setupBytes, tactics));
    CHECK_FALSE(
        ai::makeController(ai::kClassicControllerKind, original.setupVersion() + 1, setupBytes, tactics));
}

// ADR-0030 "Distances": long axis plus 0.41 times the short one, against radius x 100.
TEST_CASE("A defence radius uses the diagonal metric with the boundary inside", "[ai]") {
    const data::AiDefencePosition position{.x = 10, .y = 10, .radius = 10};
    CHECK(ai::isWithinDefenceRadius(position, {20, 10}));       // 1000
    CHECK_FALSE(ai::isWithinDefenceRadius(position, {21, 10})); // 1100
    CHECK(ai::isWithinDefenceRadius(position, {17, 3}));        // 700 + 287
    CHECK_FALSE(ai::isWithinDefenceRadius(position, {18, 2}));  // 800 + 328, though Chebyshev 8
}

TEST_CASE("The classic AI cycle runs every 27 ticks, staggered by hand", "[ai]") {
    CHECK(ai::isClassicCycleTick(0, 0));
    CHECK(ai::isClassicCycleTick(27, 0));
    CHECK_FALSE(ai::isClassicCycleTick(1, 0));
    CHECK(ai::isClassicCycleTick(25, 2));
    CHECK_FALSE(ai::isClassicCycleTick(27, 2));
}
