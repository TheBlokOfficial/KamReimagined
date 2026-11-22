// The GL-free part of the UI pass: the draw list, the atlas slot map and the selected-flag colour
// (ADR-0010 pkt 1, 9, 12).

#include <kr/render/sprite_renderer.hpp>
#include <kr/render/ui_atlas.hpp>
#include <kr/render/ui_draw_list.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <variant>
#include <vector>

using kr::data::Rgb8;
using namespace kr::render;

TEST_CASE("a draw list keeps its commands in order and balances scissors", "[render][ui]") {
    UiDrawList list;
    list.pushScissor(1, 2, 30, 40);
    list.fillRect(UiRect{5, 6, 7, 8, {}, UiBlend::Alpha});
    UiSprite sprite;
    sprite.sprite = 3;
    list.sprite(sprite);
    REQUIRE(list.scissorDepth() == 1);
    list.popScissor();
    REQUIRE(list.scissorDepth() == 0);

    REQUIRE(list.commands().size() == 4);
    CHECK(std::holds_alternative<UiPushScissor>(list.commands()[0]));
    CHECK(std::get<UiRect>(list.commands()[1]).width == 7);
    CHECK(std::get<UiSprite>(list.commands()[2]).sprite == 3);
    CHECK(std::holds_alternative<UiPopScissor>(list.commands()[3]));

    list.clear();
    CHECK(list.commands().empty());
}

TEST_CASE("the atlas map puts the flags after the GUI sprites", "[render][ui]") {
    const UiAtlasMap map(600, 20);
    CHECK(map.guiMain(1) == 605);
    CHECK(map.guiMain(20) == 624);
    CHECK(map.guiMain(0) == kNoUiSprite);
    CHECK(map.guiMain(21) == kNoUiSprite);
    CHECK(UiAtlasMap(600).guiMain(1) == kNoUiSprite);
    CHECK(map.gui(1) == 0);
    CHECK(map.gui(407) == 406);
    CHECK(map.gui(600) == 599);
    CHECK(map.gui(0) == kNoUiSprite);
    CHECK(map.gui(601) == kNoUiSprite);
    CHECK(map.flag(0) == 600);
    CHECK(map.flag(4) == 604);
    CHECK(map.flag(5) == kNoUiSprite);
    CHECK(map.slotCount() == 625);

    // Houses_a.rxx sprites 1159..1163 are frames 0..4.
    std::vector<kr::data::RxxSprite> houses(1161);
    houses[1158].present = true;
    houses[1158].width = 7;
    const std::vector<kr::data::RxxSprite> flags = uiFlagSprites(houses);
    REQUIRE(flags.size() == 5);
    CHECK(flags[0].width == 7);
    CHECK_FALSE(flags[1].present);
    CHECK_FALSE(flags[4].present); // beyond the archive
}

TEST_CASE("the selected flag is white, or dark above a colour sum of 0x240", "[render][ui]") {
    const Rgb8 white{255, 255, 255};
    const Rgb8 dark{0x40, 0x40, 0x40};
    CHECK(selectedFlagColor({0xC0, 0xC0, 0xC0}) == white); // sum 0x240: not above
    CHECK(selectedFlagColor({0xC0, 0xC0, 0xC1}) == dark);  // sum 0x241
    CHECK(selectedFlagColor({0, 0, 0}) == white);
    CHECK(selectedFlagColor({255, 255, 255}) == dark);

    const std::array<Rgb8, 2> players{Rgb8{255, 0, 0}, Rgb8{255, 255, 255}};
    const std::vector<Rgb8> table = withSelectionColors(players);
    REQUIRE(table.size() == 4);
    // Team index k is table entry k - 1.
    CHECK(table[selectedFlagTeam(players.size(), players[0]) - 1] == white);
    CHECK(table[selectedFlagTeam(players.size(), players[1]) - 1] == dark);
}
