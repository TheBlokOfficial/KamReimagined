#include <kr/game/ui_scale.hpp>

#include <catch2/catch_test_macros.hpp>

using kr::game::uiScale;

// ADR-0010 point 3: S = max(1, min(floor(H / 768), floor(W / 1024))).
TEST_CASE("uiScale follows the smaller of the two axes, at least 1", "[game][ui]") {
    CHECK(uiScale(1280, 720, std::nullopt).scale == 1);
    CHECK(uiScale(1920, 1080, std::nullopt).scale == 1);
    CHECK(uiScale(2048, 1536, std::nullopt).scale == 2);
    CHECK(uiScale(3840, 2160, std::nullopt).scale == 2); // the height gives 2, the width 3
    CHECK(uiScale(3072, 1100, std::nullopt).scale == 1); // the width alone would give 3
    CHECK(uiScale(2560, 1440, std::nullopt).scale == 1); // 1440 / 768 = 1, the width alone would give 2
    CHECK(uiScale(800, 600, std::nullopt).scale == 1);   // a window under the design size
    CHECK_FALSE(uiScale(3840, 2160, std::nullopt).clamped);
}

// --ui-scale replaces S, cut so floor(W / S) x floor(H / S) stays at least 1024 x 720.
TEST_CASE("uiScale cuts a requested scale to keep the logical window at 1024x720", "[game][ui]") {
    const auto fits = uiScale(3840, 2160, 3); // 1280 x 720 logical
    CHECK(fits.scale == 3);
    CHECK_FALSE(fits.clamped);

    const auto tooBig = uiScale(3840, 2160, 4); // 960 x 540 logical
    CHECK(tooBig.scale == 3);
    CHECK(tooBig.clamped);

    const auto small = uiScale(1920, 1080, 2); // 960 x 540 logical
    CHECK(small.scale == 1);
    CHECK(small.clamped);

    // The request may also be smaller than the automatic scale.
    const auto lower = uiScale(3840, 2160, 1);
    CHECK(lower.scale == 1);
    CHECK_FALSE(lower.clamped);

    // A window under 1024 x 720 cannot be helped; S never drops below 1.
    CHECK(uiScale(800, 600, 5).scale == 1);
}
