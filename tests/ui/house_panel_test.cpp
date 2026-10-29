// The house page (docs/research/kam-remake/combat-ui-hp-owner.md 2-3): the flag's Owner hint and the health
// bar's caption, white over a black shadow one pixel right and down.

#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/house_panel.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <variant>
#include <vector>

using kr::data::FntxFont;
using kr::data::FntxGlyph;
using kr::render::UiDrawList;
using kr::render::UiGlyph;
using kr::ui::FontId;
using kr::ui::HousePanel;
using kr::ui::HousePanelModel;
using kr::ui::UiAssets;
using kr::ui::UiTree;

namespace {

    FntxFont syntheticFont() {
        FntxFont font;
        font.baseHeight = 10;
        font.charSpacing = 1;
        font.lineSpacing = 5;
        FntxGlyph glyph;
        glyph.codePoint = U'a';
        glyph.width = 5;
        glyph.height = 8;
        font.glyphs = {glyph};
        return font;
    }

    std::vector<UiGlyph> glyphsOf(const UiDrawList& list) {
        std::vector<UiGlyph> glyphs;
        for (const auto& command : list.commands()) {
            if (const auto* glyph = std::get_if<UiGlyph>(&command)) {
                glyphs.push_back(*glyph);
            }
        }
        return glyphs;
    }

}

TEST_CASE("the house page: the flag's hint is the Owner text with the owner's name, and it is clickable",
          "[ui][house]") {
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("1113:Owner: %s\n")});
    UiTree tree{UiAssets{}};
    const HousePanel page(tree);
    HousePanelModel model;
    model.name = "Barracks";
    model.ownerName = "You";
    model.health = 0.5F;
    model.healthCaption = "275/550";

    page.apply(tree, texts, &model, 0);
    CHECK(tree.control(page.flag()).hint == "Owner: You");
    CHECK(tree.control(page.flag()).interactive);
    CHECK(tree.control(page.healthBar()).text == "275/550");
    CHECK(tree.control(page.page()).visible);
    page.apply(tree, texts, nullptr, 0);
    CHECK_FALSE(tree.control(page.page()).visible);
}

TEST_CASE("a percent bar caption is white over a black shadow at +1,+1; no caption draws no text",
          "[ui][house]") {
    const FntxFont font = syntheticFont();
    UiAssets assets;
    assets.fonts[static_cast<std::size_t>(FontId::Mini)].font = &font;
    UiTree tree{std::move(assets)};
    const kr::ui::ControlId bar = tree.addPercentBar({10, 20, 55, 15});
    UiDrawList list;
    tree.draw(list, 100);
    CHECK(glyphsOf(list).empty());

    tree.control(bar).text = "a";
    UiDrawList captioned;
    tree.draw(captioned, 100);
    const std::vector<UiGlyph> glyphs = glyphsOf(captioned);
    REQUIRE(glyphs.size() == 2);
    CHECK(glyphs[0].color.r == 0.0F); // the shadow first
    CHECK(glyphs[1].color.r == 1.0F);
    CHECK(glyphs[0].x == glyphs[1].x + 1);
    CHECK(glyphs[0].y == glyphs[1].y + 1);
    CHECK(glyphs[1].y == 20 + 15 / 2 - 5);
}
