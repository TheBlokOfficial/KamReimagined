#include <kr/ui/ui_scale.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::ui::autoUiScale;
using kr::ui::effectiveUiScale;

// Deviation #16: 150 is applied only while the logical size stays at least 1024x768 (framebuffer 1536x1152).
TEST_CASE("UI scale 150 is applied only where the window fits it", "[ui][scale]") {
    CHECK(effectiveUiScale(150, 1.0F, 3840, 2160) == 150);
    CHECK(effectiveUiScale(150, 1.0F, 1920, 1080) == 100); // 1080 * 100 / 150 = 720
    CHECK(effectiveUiScale(150, 1.0F, 1536, 1152) == 150);
    CHECK(effectiveUiScale(150, 1.0F, 1535, 1152) == 100);
    CHECK(effectiveUiScale(150, 1.0F, 1536, 1151) == 100);
    CHECK(effectiveUiScale(150, 1.0F, 0, 0) == 100); // minimised
    CHECK(effectiveUiScale(100, 2.0F, 3840, 2160) == 100);
    CHECK(effectiveUiScale(7, 1.0F, 3840, 2160) == 100); // an unknown choice counts as 100
}

TEST_CASE("UI scale Auto follows the system display scale", "[ui][scale]") {
    CHECK(autoUiScale(1.0F) == 100);
    CHECK(autoUiScale(1.25F) == 100);
    CHECK(autoUiScale(1.5F) == 150);
    CHECK(autoUiScale(2.0F) == 150);
    CHECK(effectiveUiScale(0, 1.5F, 3840, 2160) == 150);
    CHECK(effectiveUiScale(0, 1.0F, 3840, 2160) == 100);
    CHECK(effectiveUiScale(0, 1.5F, 1920, 1080) == 100); // the clamp still applies
}
