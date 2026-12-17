#include <kr/game/game_speed.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::game::kNormalSpeed;
using kr::game::nextSpeed;
using kr::platform::Key;

// The F5..F8 speed keys and their scaling, as the scenario-tests spec E5 sets them.
TEST_CASE("nextSpeed selects the speed of F5..F8", "[game][speed]") {
    CHECK(nextSpeed(kNormalSpeed, Key::F6) == 15);
    CHECK(nextSpeed(kNormalSpeed, Key::F7) == 30);
    CHECK(nextSpeed(30, Key::F8) == 100);
}

TEST_CASE("nextSpeed returns to x1 on the key of the current speed", "[game][speed]") {
    CHECK(nextSpeed(30, Key::F7) == kNormalSpeed);
    CHECK(nextSpeed(kNormalSpeed, Key::F5) == kNormalSpeed);
    CHECK(nextSpeed(100, Key::F6) == 15);
}

TEST_CASE("nextSpeed returns to the start speed of a match, not to x1", "[game][speed]") {
    CHECK(nextSpeed(30, Key::F5, 15) == 15);
    CHECK(nextSpeed(15, Key::F5, 15) == 15);
    CHECK(nextSpeed(30, Key::F7, 15) == 15);
    CHECK(nextSpeed(15, Key::F6, 15) == 15);
    CHECK(nextSpeed(15, Key::F8, 15) == 100);
    CHECK(nextSpeed(30, Key::F4, 15) == 30);
}

TEST_CASE("nextSpeed ignores other keys", "[game][speed]") {
    CHECK(nextSpeed(30, Key::F4) == 30);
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

TEST_CASE("speedLabel is x and the multiplier, a fraction only when there is one", "[game][speed]") {
    CHECK(kr::game::speedLabel(30) == "x3");
    CHECK(kr::game::speedLabel(100) == "x10");
    CHECK(kr::game::speedLabel(15) == "x1.5");
}
