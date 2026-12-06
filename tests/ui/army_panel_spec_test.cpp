// The group page against the specification (ADR-0010 point 8, the ui review (in git history) "Co przypiac
// testami": "Nazwa oddzialu", "Pasek kondycji", "Stos szyku"), beyond army_panel_test.cpp: what the page
// shows for a model.

#include <kr/data/fntx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/army_panel.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::render::UiDrawList;
using kr::render::UiRect;
using kr::render::UiSprite;
using kr::ui::ArmyPanel;
using kr::ui::GroupPanelModel;
using kr::ui::UiTree;

namespace {

    // 'a' advances 6, so "a" * n is 6n - 1 wide.
    kr::data::FntxFont syntheticFont() {
        kr::data::FntxFont font;
        font.baseHeight = 10;
        font.charSpacing = 1;
        font.lineSpacing = 5;
        kr::data::FntxGlyph glyph;
        glyph.codePoint = U'a';
        glyph.width = 5;
        glyph.height = 8;
        glyph.yOffset = 2;
        font.glyphs = {glyph};
        return font;
    }

    constexpr std::uint32_t kNameText = 1;
    constexpr int kStack = 43;
    constexpr int kStackHighlighted = 50;

    struct Page {
        kr::data::FntxFont font = syntheticFont();
        UiTree tree;
        kr::data::LocalizedTexts texts;
        ArmyPanel panel;

        static kr::ui::UiAssets assets(const kr::data::FntxFont* font) {
            kr::ui::UiAssets result;
            result.atlas = kr::render::UiAtlasMap{600};
            result.spriteSizes.resize(600 + static_cast<std::size_t>(kr::render::kUiFlagCount));
            for (const int number : {kStack, kStackHighlighted}) {
                result.spriteSizes[result.atlas.gui(number)] = {56, 40};
            }
            result.fonts[static_cast<std::size_t>(kr::ui::FontId::Outline)].font = font;
            result.fonts[static_cast<std::size_t>(kr::ui::FontId::Grey)].font = font;
            return result;
        }

        static kr::data::LocalizedTexts textsOf(std::size_t nameLetters) {
            kr::data::TextLibrary library;
            library.set(kNameText, std::string(nameLetters, 'a'));
            std::vector<kr::data::TextLibrary> chain;
            chain.push_back(std::move(library));
            return kr::data::LocalizedTexts(std::move(chain));
        }

        explicit Page(std::size_t nameLetters = 1)
            : tree(assets(&font)), texts(textsOf(nameLetters)), panel(tree, texts) {
            panel.place(tree, 0, 0);
        }

        void show(const GroupPanelModel& model) { panel.apply(tree, texts, &model, 0); }

        UiDrawList draw() const {
            UiDrawList list;
            tree.draw(list, 768);
            return list;
        }
    };

    GroupPanelModel model(float condition, int members = 1, int perRow = 1) {
        GroupPanelModel result;
        result.unitNameText = kNameText;
        result.condition = condition;
        result.memberCount = members;
        result.unitsPerRow = perRow;
        return result;
    }

    // Width of the condition bar's green fill, -1 when none is drawn.
    int barFill(float condition) {
        Page page;
        page.show(model(condition));
        const UiDrawList list = page.draw();
        for (const auto& command : list.commands()) {
            const auto* rect = std::get_if<UiRect>(&command);
            if (rect != nullptr && rect->color.g > 0.6F && rect->color.r < 0.2F) {
                return rect->width;
            }
        }
        return -1;
    }

    // The drawn stack icons in order: their sprite numbers' gui() ids and positions.
    std::vector<UiSprite> stackIcons(const Page& page) {
        std::vector<UiSprite> icons;
        const UiDrawList list = page.draw();
        for (const auto& command : list.commands()) {
            const auto* sprite = std::get_if<UiSprite>(&command);
            if (sprite != nullptr && (sprite->sprite == page.tree.gui(kStack) ||
                                      sprite->sprite == page.tree.gui(kStackHighlighted))) {
                icons.push_back(*sprite);
            }
        }
        return icons;
    }

}

TEST_CASE("the unit name keeps off the flag: offset 0 up to 140 px, 20 up to 160, then max(180 - w, 0)",
          "[ui][army][spec]") {
    // ui.md "Nazwa oddzialu"; the edges of each class.
    using kr::ui::unitNameOffset;
    CHECK(unitNameOffset(0) == 0);
    CHECK(unitNameOffset(140) == 0);
    CHECK(unitNameOffset(141) == 20);
    CHECK(unitNameOffset(160) == 20);
    CHECK(unitNameOffset(161) == 19);
    CHECK(unitNameOffset(170) == 10);
    CHECK(unitNameOffset(179) == 1);
    CHECK(unitNameOffset(180) == 0);
    CHECK(unitNameOffset(250) == 0);
}

TEST_CASE("the page moves the name label by the offset of the measured width of the name's text",
          "[ui][army][spec]") {
    // "a" * n is 6n - 1 wide: 137 -> 0, 143 -> 20, 161 -> 19, 197 -> 0.
    for (const auto& [letters, offset] : {std::pair{23U, 0}, {24U, 20}, {27U, 19}, {33U, 0}}) {
        Page page(letters);
        page.show(model(1.0F));
        CHECK(page.tree.control(page.panel.unitName()).box.x == offset);
    }
}

TEST_CASE("the condition bar fill is Round(114 * condition), halves to even, nothing below half a pixel",
          "[ui][army][spec]") {
    // ui.md "Pasek kondycji": Round((w-2) * c / max) + 2 with w = 116; the model's condition is c / max.
    CHECK(barFill(0.0F) == -1);
    CHECK(barFill(0.001F) == -1); // 0.114 px -> 0, only the frame
    CHECK(barFill(0.25F) == 28);  // 28.5 -> 28 (even)
    CHECK(barFill(0.5F) == 57);
    CHECK(barFill(0.75F) == 86); // 85.5 -> 86 (even)
    CHECK(barFill(1.0F) == 114);
}

TEST_CASE("the formation stack shows one icon per member in unitsPerRow columns, member unitsPerRow div 2 "
          "highlighted",
          "[ui][army][spec]") {
    // ui.md "Stos szyku"; the icon size clamps are pinned in widgets_spec_test.cpp.
    for (const int perRow : {1, 2, 3, 4, 7}) {
        Page page;
        page.show(model(1.0F, 8, perRow));
        const std::vector<UiSprite> icons = stackIcons(page);
        REQUIRE(icons.size() == 8);
        for (std::size_t i = 0; i < icons.size(); ++i) {
            CHECK((icons[i].sprite == page.tree.gui(kStackHighlighted)) ==
                  (i == static_cast<std::size_t>(perRow / 2)));
            const auto column = i % static_cast<std::size_t>(perRow);
            const auto rowStart = i - column;
            CHECK(icons[i].x == icons[column].x);   // a column keeps its x
            CHECK(icons[i].y == icons[rowStart].y); // a row keeps its y
            if (column > 0) {
                CHECK(icons[i].x > icons[i - 1].x); // columns go to the right
            }
            if (rowStart > 0) {
                CHECK(icons[i].y > icons[0].y); // rows go down
            }
        }
    }
}

TEST_CASE("without a model the page is hidden and draws nothing", "[ui][army][spec]") {
    Page page;
    page.show(model(1.0F, 5, 2));
    CHECK_FALSE(stackIcons(page).empty());
    page.panel.apply(page.tree, page.texts, nullptr, 0);
    CHECK(stackIcons(page).empty());
    CHECK_FALSE(page.tree.control(page.panel.page()).visible);
}
