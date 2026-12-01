// The statistics page's packing (deviation 62, docs/design/side-pages-layout.md section 2): 26 px tiles on a
// six-column grid, pad 4, the summary row 30 px high, sections of the economy chain below it, all inside the
// 180 x 312 page below the shared content top.

#include <kr/ui/stats_panel.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <vector>

using namespace kr::ui;

namespace {

    constexpr int kTile = kStatsTileWidth;

    StatsBlock blockOf(int tiles, bool sectionStart = false) {
        return {tiles * kTile, kStatsBlockHeight, sectionStart};
    }

    // The page's 15 blocks in page order, as the game hands them over: the summary row (two double tiles,
    // 30 px high), then five sections of the economy chain.
    std::vector<StatsBlock> pageBlocks() {
        return {{2 * kTile + kStatsPad + 2 * kTile, kStatsSummaryHeight, false},
                blockOf(2, true),
                blockOf(2),
                blockOf(4), // materials
                blockOf(2, true),
                blockOf(3),
                blockOf(3),
                blockOf(3),
                blockOf(3), // food
                blockOf(4, true),
                blockOf(3),
                blockOf(3), // iron, weapons
                blockOf(3, true),
                blockOf(1),
                blockOf(4)}; // army, services
    }

}

TEST_CASE("the statistics page packs its sections into ten rows", "[ui][stats]") {
    const std::vector<StatsBlock> blocks = pageBlocks();
    const auto spots = packStatsBlocks(blocks, kStatsPageWidth);
    REQUIRE(spots.size() == blocks.size());
    CHECK(spots.back().line == 9);
    // The summary row: the serf double tile on columns 1-2, the builder's on 3-4 with the normal gap.
    CHECK(spots[0].x == 0);
    CHECK(blocks[0].width == 4 * kTile + kStatsPad);
    // Sections start a new row; the block of two tiles below starts where the summary's builder does.
    CHECK(spots[1].line == 1);
    CHECK(spots[2].x == 2 * kTile + kStatsPad);
    // Two three-tile blocks share a row (156 + 4 px), a three- and a four-tile block do not.
    CHECK(spots[6].line == spots[7].line);
    CHECK(spots[3].line == spots[2].line + 1);
    CHECK(spots[14].line == spots[13].line + 1);
}

TEST_CASE("no statistics block lies outside the page box", "[ui][stats]") {
    const std::vector<StatsBlock> blocks = pageBlocks();
    const auto spots = packStatsBlocks(blocks, kStatsPageWidth);
    REQUIRE(spots.size() == blocks.size());
    const int contentHeight = kStatsPageHeight - kSidePageTop;
    for (std::size_t i = 0; i < spots.size(); ++i) {
        INFO("block " << i);
        CHECK(spots[i].x >= 0);
        CHECK(spots[i].x + blocks[i].width <= kStatsPageWidth);
        CHECK(spots[i].y >= 0);
        CHECK(spots[i].y + blocks[i].height <= contentHeight);
        if (i > 0 && spots[i].line == spots[i - 1].line) {
            CHECK(spots[i].x >= spots[i - 1].x + blocks[i - 1].width + kStatsPad);
        }
    }
    // The statistics button takes the next grid column of the summary row, inside the page.
    CHECK(spots[0].x + blocks[0].width + kStatsPad + kStatsShowSize <= kStatsPageWidth);
}
