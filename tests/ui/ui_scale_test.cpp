#include <kr/ui/ui_scale.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::ui::effectiveUiScale;

// Deviation #16: the chosen scale is lowered until the logical size stays at least 1024x768.
TEST_CASE("UI scale is clamped to what the window fits", "[ui][scale]") {
    CHECK(effectiveUiScale(1, 3840, 2160) == 1);
    CHECK(effectiveUiScale(3, 3840, 2160) == 2); // 2160 / 768 = 2
    CHECK(effectiveUiScale(3, 3840, 2304) == 3);
    CHECK(effectiveUiScale(2, 1024, 768) == 1);
    CHECK(effectiveUiScale(2, 2047, 1536) == 1);
    CHECK(effectiveUiScale(2, 2048, 1536) == 2);
    CHECK(effectiveUiScale(3, 3072, 1536) == 2); // the height limits
    CHECK(effectiveUiScale(3, 2048, 2304) == 2); // the width limits
    CHECK(effectiveUiScale(2, 0, 0) == 1);       // minimised
    CHECK(effectiveUiScale(0, 4096, 3072) == 1); // invalid choices count as 1
    CHECK(effectiveUiScale(7, 4096, 3072) == 1);
}
