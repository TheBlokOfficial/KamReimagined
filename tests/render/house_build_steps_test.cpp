#include <kr/render/house_build_steps.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::render::houseBuildSteps;
using kr::render::kBuildStepOne;

// Rule: docs/design/economy-g2-build-ui.md C2. Costs 5 wood and 3 stone: wood phase 0..250, stone phase
// 250..400.
TEST_CASE("house build steps follow the wood then stone phases", "[render]") {
    CHECK(houseBuildSteps(0, 5, 3).wood == 0);
    CHECK(houseBuildSteps(0, 5, 3).stone == 0);

    const auto half = houseBuildSteps(100, 5, 3);
    CHECK(half.wood == kBuildStepOne * 2 / 5);
    CHECK(half.stone == 0);

    // Non-multiple of 50: a hammer hit of 5 reveals part of a ware.
    CHECK(houseBuildSteps(55, 5, 3).wood == 55 * kBuildStepOne / 250);

    // Flip point: the wood body is whole and the stone body starts.
    const auto flip = houseBuildSteps(250, 5, 3);
    CHECK(flip.wood == kBuildStepOne);
    CHECK(flip.stone == 0);

    const auto stone = houseBuildSteps(300, 5, 3);
    CHECK(stone.wood == kBuildStepOne);
    CHECK(stone.stone == 50 * kBuildStepOne / 150);

    CHECK(houseBuildSteps(400, 5, 3).stone == kBuildStepOne);
}

TEST_CASE("house build steps survive a zero cost", "[render]") {
    CHECK(houseBuildSteps(100, 0, 3).wood == kBuildStepOne);
    CHECK(houseBuildSteps(100, 0, 3).stone == 100 * kBuildStepOne / 150);
    CHECK(houseBuildSteps(250, 5, 0).stone == kBuildStepOne);
}
