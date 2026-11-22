#include <kr/data/rxx_file.hpp>
#include <kr/game/panel_layout.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>

using namespace kr::game;

// ADR-0010 point 4: Top = 368 with the swords 554 (window height >= 750), 190 without.
TEST_CASE("panelControlsTop follows the swords threshold of 750 pixels", "[game][ui]") {
    CHECK(panelControlsTop(768) == 368);
    CHECK(panelControlsTop(750) == 368);
    CHECK(panelControlsTop(749) == 190);
    CHECK(panelControlsTop(720) == 190);
    CHECK(panelShowsSwords(750));
    CHECK_FALSE(panelShowsSwords(749));
}

TEST_CASE("cursorHotspot is max(-pivot + offset, 0)", "[game][ui]") {
    CHECK(cursorHotspot(0, 8) == 8);
    CHECK(cursorHotspot(-4, 8) == 12); // a negative pivot adds to the offset
    CHECK(cursorHotspot(5, 8) == 3);   // a positive pivot subtracts
    CHECK(cursorHotspot(20, 8) == 0);  // never below the sprite's corner
    CHECK(cursorHotspot(-3, 0) == 3);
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

// gui-widgets.md 3.2: sprite and hand-measured offset per cursor; the hotspot is max(-pivot + offset, 0)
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
        std::int32_t hotspotX;
        std::int32_t hotspotY;
    };
    constexpr Row kRows[] = {
        {1, 0, 0, 0, 0},       // Default
        {452, 0, 9, 11, 9},    // Info, pivot -11,0
        {4, 8, 0, 8, 0},       // Scroll0
        {7, 17, 0, 17, 0},     // Scroll1
        {3, 17, 8, 17, 8},     // Scroll2
        {9, 17, 17, 17, 17},   // Scroll3
        {5, 8, 17, 8, 17},     // Scroll4
        {8, 0, 17, 0, 17},     // Scroll5
        {2, 0, 8, 0, 8},       // Scroll6
        {6, 0, 0, 0, 0},       // Scroll7
        {451, 0, 0, 0, 0},     // Drag
        {457, 20, 10, 20, 10}, // Attack
        {460, 0, 18, 22, 18},  // JoinYes, pivot -22,0
        {450, 0, 20, 22, 20},  // JoinNo, pivot -22,0
    };
    for (const Row& row : kRows) {
        INFO("sprite " << row.sprite);
        REQUIRE(row.sprite <= static_cast<std::int32_t>(gui.file.sprites.size()));
        const kr::data::RxxSprite& sprite = gui.file.sprites[static_cast<std::size_t>(row.sprite - 1)];
        REQUIRE(sprite.present);
        CHECK(cursorHotspot(sprite.pivotX, row.offsetX) == row.hotspotX);
        CHECK(cursorHotspot(sprite.pivotY, row.offsetY) == row.hotspotY);
        // The hotspot is on the image or on its far edge (sprite 9 is 17 tall with offset 17).
        CHECK(cursorHotspot(sprite.pivotX, row.offsetX) <= sprite.width);
        CHECK(cursorHotspot(sprite.pivotY, row.offsetY) <= sprite.height);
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