#include <kr/game/game_speed.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::game::kNormalSpeed;
using kr::game::nextSpeed;
using kr::platform::Key;

// The F5..F8 speed keys and their scaling, as the scenario-tests spec E5 sets them.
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

// The time text of the speed indicator: HH:mm:ss from 10 ticks a second, as scenario-tests E6 sets it.
TEST_CASE("formatGameTime writes HH:mm:ss from 10 ticks a second", "[game][speed]") {
    CHECK(kr::game::formatGameTime(0) == "00:00:00");
    CHECK(kr::game::formatGameTime(9) == "00:00:00");
    CHECK(kr::game::formatGameTime(3030) == "00:05:03");
    CHECK(kr::game::formatGameTime(36000) == "01:00:00");
    // Hours are not capped at 24: 72 h 12 min 34 s.
    CHECK(kr::game::formatGameTime(2599540) == "72:12:34");
}

TEST_CASE("speedClockFrame turns every 100 ms of real time and wraps after 16 frames", "[game][speed]") {
    CHECK(kr::game::speedClockFrame(0) == 0);
    CHECK(kr::game::speedClockFrame(99'999'999) == 0);
    CHECK(kr::game::speedClockFrame(100'000'000) == 1);
    CHECK(kr::game::speedClockFrame(1'500'000'000) == 15);
    CHECK(kr::game::speedClockFrame(1'600'000'000) == 0);
}

TEST_CASE("speedLabel is x and the whole multiplier", "[game][speed]") {
    CHECK(kr::game::speedLabel(3) == "x3");
    CHECK(kr::game::speedLabel(10) == "x10");
}
