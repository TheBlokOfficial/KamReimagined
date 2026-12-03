#include "fog_debug_animation.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using kr::game::FogAnimation;

namespace {

    constexpr std::int64_t kSecond = 1'000'000'000;

    // Cycles `which` from the default Fade500 to `steps` variants on (1: Fade1000, 2: Noise, 3: Instant).
    void cycleTimes(FogAnimation& animation, FogAnimation::Transition which, int steps) {
        for (int i = 0; i < steps; ++i) {
            animation.cycle(which);
        }
    }

}

// Output is RG8 (R explored, G visible coverage); a fade shows only through values in between.
TEST_CASE("FogAnimation fades visible to grey part-way after half of a 1 s fade", "[game][fog]") {
    FogAnimation animation;
    cycleTimes(animation, FogAnimation::Grey, 1);
    std::vector<std::uint8_t> target{255, 0};
    std::vector<std::uint8_t> shown;
    CHECK(animation.step(target, 1, 0, shown));
    CHECK(shown == std::vector<std::uint8_t>{255, 255});

    target[0] = 128;
    animation.step(target, 1, kSecond, shown);
    CHECK(shown == std::vector<std::uint8_t>{255, 255});
    CHECK(animation.step(target, 1, kSecond + kSecond / 2, shown));
    CHECK(shown[0] == 255);
    CHECK(shown[1] > 0);
    CHECK(shown[1] < 255);
    animation.step(target, 1, 2 * kSecond + kSecond / 10, shown);
    CHECK(shown == std::vector<std::uint8_t>{255, 0});
}

// Owner report: unexplored stopped at grey before turning visible. It is one Explore transition, both
// coverages together, even with the grey transition set to instant.
TEST_CASE("FogAnimation fades unexplored straight to visible with the explore variant", "[game][fog]") {
    FogAnimation animation;
    cycleTimes(animation, FogAnimation::Explore, 1);
    cycleTimes(animation, FogAnimation::Grey, 3);
    std::vector<std::uint8_t> target{0, 0};
    std::vector<std::uint8_t> shown;
    animation.step(target, 1, 0, shown);
    target[0] = 255;
    animation.step(target, 1, kSecond, shown);
    CHECK(shown == std::vector<std::uint8_t>{0, 0});
    animation.step(target, 1, kSecond + kSecond / 2, shown);
    CHECK(shown[0] > 0);
    CHECK(shown[0] < 255);
    CHECK(shown[1] == shown[0]);
    animation.step(target, 1, 2 * kSecond + kSecond / 10, shown);
    CHECK(shown == std::vector<std::uint8_t>{255, 255});
}

TEST_CASE("FogAnimation fades unexplored to grey without visible coverage", "[game][fog]") {
    FogAnimation animation;
    cycleTimes(animation, FogAnimation::Explore, 1);
    std::vector<std::uint8_t> target{0, 0};
    std::vector<std::uint8_t> shown;
    animation.step(target, 1, 0, shown);
    target[0] = 128;
    animation.step(target, 1, kSecond, shown);
    animation.step(target, 1, kSecond + kSecond / 2, shown);
    CHECK(shown[0] > 0);
    CHECK(shown[0] < 255);
    CHECK(shown[1] == 0);
}
