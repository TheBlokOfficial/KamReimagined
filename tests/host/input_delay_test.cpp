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
