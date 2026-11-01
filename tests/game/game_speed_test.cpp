#include <kr/game/game_speed.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::game::kNormalSpeed;
using kr::game::nextSpeed;
using kr::platform::Key;

// Specification: docs/design/scenario-tests.md, E5.
TEST_CASE("nextSpeed selects the speed of F5..F8", "[game][speed]") {
    CHECK(nextSpeed(kNormalSpeed, Key::F6) == 3);
    CHECK(nextSpeed(kNormalSpeed, Key::F7) == 6);
    CHECK(nextSpeed(3, Key::F8) == 10);
}

TEST_CASE("nextSpeed returns to x1 on the key of the current speed", "[game][speed]") {
    CHECK(nextSpeed(6, Key::F7) == 1);
    CHECK(nextSpeed(1, Key::F5) == 1);
    CHECK(nextSpeed(10, Key::F6) == 3);
}

TEST_CASE("nextSpeed ignores other keys", "[game][speed]") {
    CHECK(nextSpeed(6, Key::F4) == 6);
}
