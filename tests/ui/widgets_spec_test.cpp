// Widget tree against the specification (ADR-0010 points 5-6, docs/design/reviews/ui.md "Co przypiac
// testami", docs/research/kam-remake/gui-widgets.md 1.5 and 1.7, gui-unit-panel.md "Panel_Army"): the
// numbers and the capture and click rules, beyond widgets_test.cpp.

#include <kr/platform/input.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::render::UiDrawList;
using kr::render::UiGlyph;
using kr::render::UiPushScissor;
using kr::render::UiRect;
using kr::render::UiSprite;
using kr::ui::Box;
using kr::ui::ControlId;
using kr::ui::kNoControl;
using kr::ui::UiAssets;
using kr::ui::UiTree;
using kr::ui::UiUpdate;

namespace {

    // line height 15, 'a' advances 6 (text "a" * n is 6n - 1 wide)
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

    UiAssets spriteAssets(const kr::data::FntxFont* font, kr::ui::SpriteSize size) {
        UiAssets assets;
        assets.atlas = kr::render::UiAtlasMap{50};
        assets.spriteSizes.assign(55, size);
        assets.fonts[static_cast<std::size_t>(kr::ui::FontId::Outline)].font = font;
        return assets;
    }

    // One frame: the pointer at physical (x, y), optionally a button edge, then update.
    UiUpdate step(UiTree& tree, Input& input, float x, float y, int scale = 1,
                  std::optional<std::pair<MouseButton, bool>> edge = std::nullopt) {
        input.beginFrame();
        input.onPointerMoved({x, y});
        if (edge) {
            input.onMouseButton(edge->first, edge->second);
        }
        return tree.update(input, scale);
    }
    UiUpdate press(UiTree& t, Input& i, float x, float y, MouseButton b = MouseButton::Left) {
        return step(t, i, x, y, 1, std::make_pair(b, true));
    }
    UiUpdate release(UiTree& t, Input& i, float x, float y, MouseButton b = MouseButton::Left) {
        return step(t, i, x, y, 1, std::make_pair(b, false));
    }

    // Width of the green fill of a percent bar `width` wide; -1 when no fill is drawn.
    int fillWidth(int width, float percent) {
        UiTree tree{UiAssets{}};
        const ControlId bar = tree.addPercentBar({0, 0, width, 10});
        tree.control(bar).percent = percent;
        UiDrawList list;
        tree.draw(list, 100);
        for (const auto& command : list.commands()) {
            const auto* rect = std::get_if<UiRect>(&command);
            if (rect != nullptr && rect->color.g > 0.6F && rect->color.r < 0.2F) {
                return rect->width;
            }
        }
        return -1;
    }

    // Size of the first icon of a stack in a 56x40 box; the icon sprite is iconW x iconH.
    std::pair<int, int> iconSize(int iconW, int iconH, int count, int columns) {
        UiTree tree{spriteAssets(nullptr, {iconW, iconH})};
        const ControlId stack = tree.addImageStack({0, 0, 56, 40}, tree.gui(43), tree.gui(50));
        tree.control(stack).count = count;
        tree.control(stack).columns = columns;
        UiDrawList list;
        tree.draw(list, 768);
        REQUIRE(list.commands().size() == static_cast<std::size_t>(count));
        const auto& sprite = std::get<UiSprite>(list.commands().front());
        return {sprite.drawWidth, sprite.drawHeight};
    }

}

TEST_CASE("a percent bar fill is Round((w-2)*pos) wide at any width, halves to even, never below the frame",
          "[ui][widgets]") {
    // gui-widgets.md 1.5: barW = round((w-2)*pos)+2, the fill spans barW-2; (w-2)*pos is exact in binary.
    // w = 18: 16 * k/32 = k/2 -> 0.5 0, 1.5 2, 2.5 2, 3.5 4, 8.5 8, 9.5 10.
    CHECK(fillWidth(18, 1.0F / 32) == -1);
    CHECK(fillWidth(18, 3.0F / 32) == 2);
    CHECK(fillWidth(18, 5.0F / 32) == 2);
    CHECK(fillWidth(18, 7.0F / 32) == 4);
    CHECK(fillWidth(18, 17.0F / 32) == 8);
    CHECK(fillWidth(18, 19.0F / 32) == 10);
    // w = 10: 8 * pos; w = 3: 1 * pos.
    CHECK(fillWidth(10, 0.1875F) == 2);
    CHECK(fillWidth(10, 0.3125F) == 2);
    CHECK(fillWidth(3, 0.5F) == -1);
    CHECK(fillWidth(3, 0.75F) == 1);
    // The ends: empty draws no fill, full fills the frame's inside.
    CHECK(fillWidth(18, 0.0F) == -1);
    CHECK(fillWidth(18, 1.0F) == 16);
}

TEST_CASE("an image stack icon is clamp(56 div columns, 8, spriteW) by clamp(40 div rows, 6, spriteH)",
          "[ui][widgets]") {
    // gui-unit-panel.md Panel_Army: rows = ceil(count / columns); square icons keep their proportions.
    CHECK(iconSize(100, 100, 1, 1) == std::pair<int, int>{40, 40}); // 56 x 40 box, the height binds
    CHECK(iconSize(100, 100, 9, 4) == std::pair<int, int>{13, 13}); // 14 x (40 div 3)
    CHECK(iconSize(100, 100, 7, 7) == std::pair<int, int>{8, 8});   // 56 div 7 = 8, lower clamp edge
    CHECK(iconSize(100, 100, 10, 10) == std::pair<int, int>{8, 8}); // 56 div 10 = 5 -> 8
    CHECK(iconSize(100, 100, 7, 1) == std::pair<int, int>{6, 6});   // 40 div 7 = 5 -> 6
    CHECK(iconSize(10, 12, 1, 1) == std::pair<int, int>{10, 12});   // upper clamp: the sprite's own size
}

TEST_CASE("the hint bar follows the window height and the text, and a disabled control gives none",
          "[ui][widgets]") {
    const auto font = syntheticFont();
    UiTree tree{spriteAssets(&font, {4, 4})};
    const ControlId area = tree.addImage({0, 0, 50, 50}, kr::render::kNoUiSprite);
    tree.control(area).hint = "aaaa"; // 23 wide, 15 high
    tree.control(area).enabled = false;
    Input input;

    // Remake's HitControl skips disabled controls: no hover, no capture, no hint.
    UiDrawList list;
    CHECK_FALSE(step(tree, input, 5, 5).captured);
    CHECK(tree.hovered() == kNoControl);
    tree.draw(list, 500);
    for (const auto& command : list.commands()) {
        CHECK_FALSE(std::holds_alternative<UiGlyph>(command));
    }

    tree.control(area).enabled = true;
    step(tree, input, 5, 5);
    list.clear();
    tree.draw(list, 500);
    // Box 33 x 17 at (259, 500 - 17 - 2); the fill is the box inside its 1 px frame.
    const auto* fill = std::get_if<UiRect>(&list.commands().front());
    REQUIRE(fill != nullptr);
    CHECK(fill->x == 260);
    CHECK(fill->y == 482);
    CHECK(fill->width == 31);
    CHECK(fill->height == 15);
    const auto* last = std::get_if<UiGlyph>(&list.commands().back());
    REQUIRE(last != nullptr);
    CHECK(last->x == 259 + 5 + 3 * 6); // the fourth 'a'
    CHECK(last->y == 483 + 2);

    step(tree, input, 80, 80); // off the control: no hint, no bar
    list.clear();
    tree.draw(list, 500);
    for (const auto& command : list.commands()) {
        CHECK_FALSE(std::holds_alternative<UiGlyph>(command));
    }
}

TEST_CASE("the UI captures the mouse over a control and through a press that began on one", "[ui][widgets]") {
    UiTree tree{UiAssets{}};
    const ControlId button = tree.addButton({10, 10, 56, 40}, kr::render::kNoUiSprite);
    Input input;

    CHECK_FALSE(step(tree, input, 200, 200).captured);
    CHECK(tree.hovered() == kNoControl);
    CHECK(step(tree, input, 20, 20).captured);
    CHECK(tree.hovered() == button);

    // The pointer leaves while the button is held: still captured, until the release (which is captured too).
    CHECK(press(tree, input, 20, 20).captured);
    CHECK(step(tree, input, 300, 300).captured);
    CHECK(tree.pressed() == button);
    const UiUpdate ended = release(tree, input, 300, 300);
    CHECK(ended.captured);
    CHECK(ended.clicks.empty());
    CHECK_FALSE(step(tree, input, 300, 300).captured);
    CHECK(tree.pressed() == kNoControl);

    // A press that began on empty ground and is released over the button is not a click.
    CHECK_FALSE(press(tree, input, 300, 300).captured);
    CHECK(step(tree, input, 20, 20).captured); // hover alone
    CHECK(release(tree, input, 20, 20).clicks.empty());
}

TEST_CASE("a click is the release over the pressed control, by either button, with the release modifiers",
          "[ui][widgets]") {
    UiTree tree{UiAssets{}};
    const ControlId a = tree.addButton({10, 10, 56, 40}, kr::render::kNoUiSprite);
    const ControlId b = tree.addButton({100, 10, 56, 40}, kr::render::kNoUiSprite);
    Input input;

    press(tree, input, 20, 20, MouseButton::Right);
    auto update = release(tree, input, 20, 20, MouseButton::Right);
    REQUIRE(update.clicks.size() == 1);
    CHECK(update.clicks[0].control == a);
    CHECK(update.clicks[0].button == MouseButton::Right);

    // Press on A, release on B: no click on either.
    press(tree, input, 20, 20);
    CHECK(release(tree, input, 110, 20).clicks.empty());

    // Out and back onto the same control before the release is still a click.
    press(tree, input, 20, 20);
    step(tree, input, 300, 300);
    update = release(tree, input, 30, 30);
    REQUIRE(update.clicks.size() == 1);
    CHECK(update.clicks[0].control == a);

    // Ctrl held at the press only: the click carries the modifiers of the release.
    input.beginFrame();
    input.onPointerMoved({20, 20});
    input.onKey(Key::Ctrl, true);
    input.onMouseButton(MouseButton::Left, true);
    static_cast<void>(tree.update(input, 1));
    input.beginFrame();
    input.onKey(Key::Ctrl, false);
    input.onMouseButton(MouseButton::Left, false);
    update = tree.update(input, 1);
    REQUIRE(update.clicks.size() == 1);
    CHECK_FALSE(update.clicks[0].modifiers.ctrl);

    // A disabled button and the middle button give no click.
    tree.control(b).enabled = false;
    press(tree, input, 110, 20);
    CHECK(release(tree, input, 110, 20).clicks.empty());
    press(tree, input, 20, 20, MouseButton::Middle);
    CHECK(release(tree, input, 20, 20, MouseButton::Middle).clicks.empty());
}

TEST_CASE("the pointer is divided by the scale and truncated, and children sit in their parent's frame",
          "[ui][widgets]") {
    UiTree tree{UiAssets{}};
    const ControlId panel = tree.addPanel({100, 100, 80, 80});
    const ControlId child = tree.addButton({10, 10, 20, 20}, kr::render::kNoUiSprite, panel);
    Input input;

    // Logical 110..129 on both axes is the child.
    step(tree, input, 220, 220, 2);
    CHECK(tree.hovered() == child);
    step(tree, input, 259, 259, 2); // 129
    CHECK(tree.hovered() == child);
    step(tree, input, 260, 260, 2); // 130
    CHECK(tree.hovered() != child);
    step(tree, input, 219, 219, 2); // 109
    CHECK(tree.hovered() != child);
    step(tree, input, 389, 389, 3); // 129
    CHECK(tree.hovered() == child);
    step(tree, input, 15, 15, 1); // physical = logical at S = 1: the panel's origin is not the child
    CHECK(tree.hovered() == kNoControl);
}

TEST_CASE("controls draw in creation order, the hint last, and nothing under an invisible parent",
          "[ui][widgets]") {
    const auto font = syntheticFont();
    UiTree tree{spriteAssets(&font, {4, 4})};
    const ControlId first = tree.addImage({0, 0, 10, 10}, tree.gui(8)); // slots 7, 5, 9: not in id order
    const ControlId panel = tree.addPanel({20, 0, 40, 40});
    const ControlId nested = tree.addImage({0, 0, 10, 10}, tree.gui(6), panel);
    const ControlId last = tree.addImage({70, 0, 10, 10}, tree.gui(10));
    tree.control(first).hint = "a";

    const auto spritesAndHint = [&] {
        UiDrawList list;
        tree.draw(list, 100);
        std::vector<kr::render::UiSpriteId> ids;
        for (const auto& command : list.commands()) {
            if (const auto* sprite = std::get_if<UiSprite>(&command)) {
                CHECK(std::get_if<UiGlyph>(&list.commands().back()) !=
                      nullptr); // the hint is the last command
                ids.push_back(sprite->sprite);
            }
        }
        return ids;
    };

    Input input;
    step(tree, input, 5, 5);
    CHECK(spritesAndHint() == std::vector{tree.gui(8), tree.gui(6), tree.gui(10)});

    tree.control(panel).visible = false;
    CHECK(spritesAndHint() == std::vector{tree.gui(8), tree.gui(10)});
    // The hidden child is neither hovered nor does it hold the mouse.
    tree.control(nested).interactive = true;
    tree.control(nested).hint = "a";
    CHECK_FALSE(step(tree, input, 25, 5).captured);
    CHECK(tree.hovered() == kNoControl);
    static_cast<void>(last);
}

TEST_CASE("controls draw depth-first and the pointer goes to the topmost, the last drawn", "[ui][widgets]") {
    UiTree tree{spriteAssets(nullptr, {4, 4})};
    const ControlId panelA = tree.addPanel({0, 0, 100, 100});
    const ControlId panelB = tree.addPanel({0, 0, 100, 100});
    tree.addImage({0, 0, 10, 10}, tree.gui(7), panelB);
    tree.addImage({0, 0, 10, 10}, tree.gui(5), panelA); // created after B's first child
    tree.addImage({0, 0, 10, 10}, tree.gui(9), panelB);
    const ControlId buttonB = tree.addButton({0, 0, 50, 50}, kr::render::kNoUiSprite, panelB);
    tree.addButton({0, 0, 50, 50}, kr::render::kNoUiSprite, panelA);

    UiDrawList list;
    tree.draw(list, 100);
    std::vector<kr::render::UiSpriteId> ids;
    for (const auto& command : list.commands()) {
        if (const auto* sprite = std::get_if<UiSprite>(&command)) {
            ids.push_back(sprite->sprite);
        }
    }
    // A with its subtree (5), then B with its children in creation order (7, 9).
    CHECK(ids == std::vector{tree.gui(5), tree.gui(7), tree.gui(9)});

    // B's subtree is drawn after A's, so B's button is above A's, whichever was created last.
    Input input;
    step(tree, input, 20, 20);
    CHECK(tree.hovered() == buttonB);
}

TEST_CASE(
    "a disabled button keeps its icon bright under the black overlay, and the caption is drawn over the "
    "overlay, clipped to the button",
    "[ui][widgets]") {
    const auto font = syntheticFont();
    UiTree tree{spriteAssets(&font, {4, 4})};
    const ControlId icon = tree.addButton({10, 10, 56, 40}, tree.gui(8));
    const ControlId caption = tree.addButton({100, 10, 56, 40}, kr::render::kNoUiSprite);
    tree.control(caption).text = "aaa";
    tree.control(caption).font = kr::ui::FontId::Outline;
    tree.control(icon).enabled = false;
    tree.control(caption).enabled = false;

    UiDrawList list;
    tree.draw(list, 100);
    const auto& commands = list.commands();

    const std::size_t none = commands.size();
    std::size_t iconOverlay = none;
    std::size_t captionOverlay = none;
    std::size_t scissor = none;
    std::size_t glyph = none;
    for (std::size_t i = 0; i < commands.size(); ++i) {
        if (const auto* sprite = std::get_if<UiSprite>(&commands[i]); sprite != nullptr) {
            if (sprite->sprite == tree.gui(8)) {
                CHECK(sprite->enabled); // not dimmed
            }
        } else if (const auto* rect = std::get_if<UiRect>(&commands[i]); rect != nullptr) {
            if (rect->color.r == 0.0F && rect->color.a == 0.5F && rect->width == 56) {
                (rect->x == 10 ? iconOverlay : captionOverlay) = i;
            }
        } else if (const auto* push = std::get_if<UiPushScissor>(&commands[i]); push != nullptr) {
            CHECK(push->width == 56);
            scissor = i;
        } else if (std::holds_alternative<UiGlyph>(commands[i])) {
            glyph = i;
        }
    }
    REQUIRE(iconOverlay != none);
    REQUIRE(captionOverlay != none);
    REQUIRE(scissor != none);
    REQUIRE(glyph != none);
    CHECK(captionOverlay < scissor);
    CHECK(scissor < glyph);
}
