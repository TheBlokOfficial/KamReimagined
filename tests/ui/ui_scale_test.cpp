#include <kr/ui/ui_scale.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::ui::autoUiScale;
using kr::ui::effectiveUiScale;

// Deviation #16: a scale is applied only while the logical size stays at least 1024x768; else it steps down.
TEST_CASE("UI scale is lowered where the window does not fit it", "[ui][scale]") {
    CHECK(effectiveUiScale(150, 3840, 2160) == 150);
    CHECK(effectiveUiScale(150, 1920, 1080) == 125); // 1080 * 100 / 150 = 720, but 1080 * 100 / 125 = 864
    CHECK(effectiveUiScale(150, 1536, 1152) == 150);
    CHECK(effectiveUiScale(150, 1535, 1152) == 125);
    CHECK(effectiveUiScale(150, 1536, 1151) == 125);
    CHECK(effectiveUiScale(200, 2048, 1536) == 200);
    CHECK(effectiveUiScale(200, 2047, 1536) == 175);
    CHECK(effectiveUiScale(200, 1280, 960) == 125);
    CHECK(effectiveUiScale(150, 0, 0) == 100); // minimised
    CHECK(effectiveUiScale(100, 3840, 2160) == 100);
    CHECK(effectiveUiScale(7, 3840, 2160) == 100);   // an unknown choice counts as 100
    CHECK(effectiveUiScale(250, 3840, 2160) == 100); // so does one past the top
    CHECK(effectiveUiScale(130, 3840, 2160) == 100); // and one off the 25 steps
}

TEST_CASE("UI scale Auto is the window height over 1440 in steps of 0.25", "[ui][scale]") {
    CHECK(autoUiScale(0) == 100);
    CHECK(autoUiScale(768) == 100);
    CHECK(autoUiScale(1080) == 100); // 0.75 is raised to 1
    CHECK(autoUiScale(1440) == 100);
    CHECK(autoUiScale(1619) == 100); // 1.12 rounds down
    CHECK(autoUiScale(1620) == 125); // 1.125 rounds up
    CHECK(autoUiScale(1800) == 125);
    CHECK(autoUiScale(2160) == 150);
    CHECK(autoUiScale(2880) == 200);
    CHECK(autoUiScale(4320) == 200); // capped
    CHECK(effectiveUiScale(0, 3840, 2160) == 150);
    CHECK(effectiveUiScale(0, 2560, 1440) == 100);
}
