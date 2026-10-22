#include <kr/data/rxx_file.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/ui_scale.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>

using namespace kr::game;

// ADR-0010 point 4: Top = 368 with the swords 554 (logical height >= 750), 190 without.
TEST_CASE("panelControlsTop follows the swords threshold of 750 logical pixels", "[game][ui]") {
    CHECK(panelControlsTop(768) == 368);
    CHECK(panelControlsTop(750) == 368);
    CHECK(panelControlsTop(749) == 190);
    CHECK(panelControlsTop(720) == 190);
    CHECK(panelShowsSwords(750));
    CHECK_FALSE(panelShowsSwords(749));
}

// ADR-0010 point 3: the threshold takes the logical height floor(H / S), not the rounded-up one that tiles
// the background to the bottom edge.
TEST_CASE("the swords threshold uses floor(H / S)", "[game][ui]") {
    // H = 1499 at --ui-scale 2: floor = 749 (no swords), ceil would give 750.
    const std::int32_t height = logicalWindowHeight(1499, 2);
    CHECK(height == 749);
    CHECK_FALSE(panelShowsSwords(height));
    CHECK(panelControlsTop(height) == 190);

    CHECK(panelShowsSwords(logicalWindowHeight(1500, 2)));
    CHECK(panelControlsTop(logicalWindowHeight(768, 1)) == 368);
}

TEST_CASE("cursorHotspot is max(-pivot + offset, 0) * S", "[game][ui]") {
    CHECK(cursorHotspot(0, 8, 1) == 8);
    CHECK(cursorHotspot(0, 8, 3) == 24);
    CHECK(cursorHotspot(-4, 8, 2) == 24); // a negative pivot adds to the offset
    CHECK(cursorHotspot(5, 8, 2) == 6);   // a positive pivot subtracts
    CHECK(cursorHotspot(20, 8, 2) == 0);  // never below the sprite's corner
    CHECK(cursorHotspot(-3, 0, 4) == 12);
}

TEST_CASE("edgeScrollCursor maps the pointer's edge to the arrow pointing at it", "[game][ui]") {
    CHECK(edgeScrollCursor({0.0F, 0.0F}) == CursorKind::Default);
    CHECK(edgeScrollCursor({0.0F, -1.0F}) == CursorKind::Scroll0);
    CHECK(edgeScrollCursor({1.0F, -1.0F}) == CursorKind::Scroll1);
    CHECK(edgeScrollCursor({1.0F, 0.0F}) == CursorKind::Scroll2);
    CHECK(edgeScrollCursor({1.0F, 1.0F}) == CursorKind::Scroll3);
    CHECK(edgeScrollCursor({0.0F, 1.0F}) == CursorKind::Scroll4);
    CHECK(edgeScrollCursor({-1.0F, 1.0F}) == CursorKind::Scroll5);
    CHECK(edgeScrollCursor({-1.0F, 0.0F}) == CursorKind::Scroll6);
    CHECK(edgeScrollCursor({-1.0F, -1.0F}) == CursorKind::Scroll7);
}

// gui-widgets.md 3.2: sprite and hand-measured offset per cursor; the hotspot is max(-pivot + offset, 0) * S
// with the pivot read from GUI.rxx (0,0 for every arrow, -11,0 for the Info cursor 452).
TEST_CASE("cursor hotspots on the real GUI.rxx", "[game][ui][kam-remake]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR is not set");
    }
    const auto gui = kr::data::readRxx(std::filesystem::path(dir) / "data" / "Sprites" / "GUI.rxx",
                                       kr::data::RxxLayout::Standard);
    REQUIRE(gui.ok());

    struct Row {
        std::int32_t sprite;
        std::int32_t offsetX;
        std::int32_t offsetY;
        std::int32_t hotspotX; // at S = 1
        std::int32_t hotspotY;
    };
    constexpr Row kRows[] = {
        {1, 0, 0, 0, 0},     // Default
        {452, 0, 9, 11, 9},  // Info, pivot -11,0
        {4, 8, 0, 8, 0},     // Scroll0
        {7, 17, 0, 17, 0},   // Scroll1
        {3, 17, 8, 17, 8},   // Scroll2
        {9, 17, 17, 17, 17}, // Scroll3
        {5, 8, 17, 8, 17},   // Scroll4
        {8, 0, 17, 0, 17},   // Scroll5
        {2, 0, 8, 0, 8},     // Scroll6
        {6, 0, 0, 0, 0},     // Scroll7
        {451, 0, 0, 0, 0},   // Drag
    };
    for (const Row& row : kRows) {
        INFO("sprite " << row.sprite);
        REQUIRE(row.sprite <= static_cast<std::int32_t>(gui.file.sprites.size()));
        const kr::data::RxxSprite& sprite = gui.file.sprites[static_cast<std::size_t>(row.sprite - 1)];
        REQUIRE(sprite.present);
        for (const std::int32_t scale : {1, 3}) {
            CHECK(cursorHotspot(sprite.pivotX, row.offsetX, scale) == row.hotspotX * scale);
            CHECK(cursorHotspot(sprite.pivotY, row.offsetY, scale) == row.hotspotY * scale);
        }
        // The hotspot is on the image or on its far edge (sprite 9 is 17 tall with offset 17).
        CHECK(cursorHotspot(sprite.pivotX, row.offsetX, 1) <= sprite.width);
        CHECK(cursorHotspot(sprite.pivotY, row.offsetY, 1) <= sprite.height);
    }

    // The game's table holds the same sprite and offsets for the cursors it shows.
    for (std::size_t i = 0; i < kCursorKindCount; ++i) {
        const CursorSpec& spec = cursorSpec(static_cast<CursorKind>(i));
        bool found = false;
        for (const Row& row : kRows) {
            if (row.sprite == spec.sprite) {
                found = true;
                CHECK(spec.offsetX == row.offsetX);
                CHECK(spec.offsetY == row.offsetY);
            }
        }
        CHECK(found);
    }
}