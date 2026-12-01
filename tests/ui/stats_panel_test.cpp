// The statistics page's packing (docs/research/kam-remake/economy-g5-stats.md Q1): pad 4, 30 px blocks,
// (332 - 20) div 34 = 9 lines in a 180 px page below the shared content top.

#include <kr/ui/stats_panel.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>

using namespace kr::ui;

TEST_CASE("fourteen stats blocks pack into nine lines inside the page", "[ui][stats]") {
    // The plan's rows: houses 30 px each, units 26 px each, the serf and builder row two 52 px tiles.
    const std::array<int, 14> widths{56, 56, 56, 86, 86, 86, 86, 86, 86, 116, 116, 116, 120, 104};
    const auto spots = packStatsBlocks(widths, kStatsPageWidth, kStatsLines);
    REQUIRE(spots.size() == widths.size());
    CHECK(kStatsLines == 9);
    int lastLine = 0;
    for (std::size_t i = 0; i < spots.size(); ++i) {
        CHECK(spots[i].x + widths[i] <= kStatsPageWidth);
        CHECK(spots[i].line < kStatsLines);
        CHECK(spots[i].line >= lastLine); // in order, left to right
        if (i > 0 && spots[i].line == spots[i - 1].line) {
            CHECK(spots[i].x >= spots[i - 1].x + widths[i - 1] + kStatsPad);
        }
        lastLine = spots[i].line;
    }
    // The show-statistics button takes the right end of the last line.
    CHECK(spots.back().x + widths.back() + kStatsPad <= kStatsPageWidth - kStatsShowSize);
    // On a taller page every block gets its own line.
    const auto tall = packStatsBlocks(widths, kStatsPageWidth, 14);
    for (std::size_t i = 0; i < tall.size(); ++i) {
        CHECK(tall[i].line == static_cast<int>(i));
    }
}
