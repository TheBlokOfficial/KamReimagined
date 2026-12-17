#include <kr/host/input_delay.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>

// Remake's input lag, ceil(speed x (maxRtt / 200 ms + 1.2)) clamped to 2..32 and 2 with one human
// (KM_GameInputProcess_Multi.pas AdjustDelay), in integers so no float decides D; the rows are the
// boundaries where a tick more of delay starts.
TEST_CASE("inputDelay follows Remake's formula at its boundaries", "[host][pacing]") {
    CHECK(kr::host::inputDelay(10, 0, 2) == 2);
    CHECK(kr::host::inputDelay(10, 160, 2) == 2);
    CHECK(kr::host::inputDelay(10, 161, 2) == 3);
    CHECK(kr::host::inputDelay(10, 360, 2) == 3);
    CHECK(kr::host::inputDelay(10, 361, 2) == 4);
    CHECK(kr::host::inputDelay(25, 0, 2) == 3);
    CHECK(kr::host::inputDelay(10, std::numeric_limits<std::uint32_t>::max(), 2) == 32);
    CHECK(kr::host::inputDelay(25, std::numeric_limits<std::uint32_t>::max(), 8) == 32);
    CHECK(kr::host::inputDelay(25, 5000, 1) == 2);
    CHECK(kr::host::inputDelay(10, 5000, 0) == 2);
}

// A running match follows a worse RTT at once but lowers D only once the RTT fell kDelayHysteresisMs below
// the boundary, so an RTT hovering at it does not move D at every evaluation.
TEST_CASE("adjustedInputDelay raises D at once and lowers it only past the hysteresis band",
          "[host][pacing]") {
    using kr::host::adjustedInputDelay;
    constexpr std::uint32_t kMax = std::numeric_limits<std::uint32_t>::max();
    // x1: D 3 starts at 161 ms.
    CHECK(adjustedInputDelay(2, 10, 160, 2) == 2);
    CHECK(adjustedInputDelay(2, 10, 161, 2) == 3);
    CHECK(adjustedInputDelay(3, 10, 160, 2) == 3);
    CHECK(adjustedInputDelay(3, 10, 111, 2) == 3);
    CHECK(adjustedInputDelay(3, 10, 110, 2) == 2);
    // A far better RTT lowers D in one step to the band's top, never below what the RTT needs.
    CHECK(adjustedInputDelay(10, 10, 361, 2) == 4);
    CHECK(adjustedInputDelay(10, 10, 0, 2) == 2);
    // A speed change alone moves D: x3 at 100 ms needs 6, x1 at 0 ms needs 2.
    CHECK(adjustedInputDelay(2, 30, 100, 2) == 6);
    CHECK(adjustedInputDelay(6, 10, 0, 2) == 2);
    // One human left: the minimum, whatever D was.
    CHECK(adjustedInputDelay(9, 10, 5000, 1) == 2);
    // Huge RTTs neither wrap nor leave the range; a D from outside it is brought back.
    CHECK(adjustedInputDelay(2, 10, kMax, 2) == 32);
    CHECK(adjustedInputDelay(32, 10, kMax - 10, 2) == 32);
    CHECK(adjustedInputDelay(1, 10, 0, 2) == 2);
    CHECK(adjustedInputDelay(40, 10, 0, 2) == 2);
}
