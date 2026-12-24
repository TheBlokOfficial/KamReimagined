// Widget tree (ADR-0010 points 5-6, docs/research/kam-remake/gui-widgets.md 1-2): the numbers the layout
// must produce and the click semantics, on a synthetic font and a draw list without GL.

#include <kr/platform/input.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/widgets.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <variant>

using kr::data::FntxFont;
using kr::data::FntxGlyph;
using kr::platform::Input;
using kr::platform::Key;
using kr::platform::MouseButton;
using kr::render::UiDrawList;
using kr::render::UiGlyph;
using kr::render::UiRect;
using kr::render::UiSprite;
using kr::ui::Box;
using kr::ui::ControlId;
using kr::ui::FontId;
using kr::ui::UiAssets;
using kr::ui::UiTree;

namespace {

    FntxFont syntheticFont() {
        FntxFont font; // line height 15, 'a' advances 6
        font.baseHeight = 10;
        font.charSpacing = 1;
        font.lineSpacing = 5;
        FntxGlyph glyph;
        glyph.codePoint = U'a';
        glyph.width = 5;
        glyph.height = 8;
        glyph.yOffset = 2;
        font.glyphs = {glyph};
        return font;
    }

    UiAssets assetsWith(const FntxFont& font) {
        UiAssets assets;
        assets.fonts[static_cast<std::size_t>(FontId::Outline)].font = &font;
        return assets;
    }

    void frame(Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
    }

    // Width of the green fill of a percent bar 6 px wide, -1 when there is none.
    int fillWidth(float percent) {
        UiTree tree{UiAssets{}};
        const ControlId bar = tree.addPercentBar({0, 0, 6, 10});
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

}

TEST_CASE("a percent bar fill is Round((w-2)*pos)+2 wide with halves going to even, as Delphi's Round",
          "[ui][widgets]") {
    // (6 - 2) * pos = 0.5, 1.5, 2.5, 3.5 -> 0, 2, 2, 4; the fill is that width minus 2 inside the frame.
    CHECK(fillWidth(0.125F) == -1);
    CHECK(fillWidth(0.375F) == 2);
    CHECK(fillWidth(0.625F) == 2);
    CHECK(fillWidth(0.875F) == 4);
}

TEST_CASE("a click needs the release over the button the press began on, with the modifiers of the release",
          "[ui][widgets]") {
    UiTree tree{UiAssets{}};
    const ControlId button = tree.addButton({10, 10, 56, 40}, kr::render::kNoUiSprite);
    const ControlId other = tree.addButton({100, 10, 56, 40}, kr::render::kNoUiSprite);
    Input input;

    frame(input, 20, 20);
    input.onMouseButton(MouseButton::Right, true);
    CHECK(tree.update(input).captured);
    CHECK(tree.pressed() == button);

    frame(input, 105, 20); // released over the other button
    input.onMouseButton(MouseButton::Right, false);
    auto update = tree.update(input);
    CHECK(update.captured); // the press just ended
    CHECK(update.clicks.empty());
    CHECK(tree.hovered() == other);

    frame(input, 20, 20);
    input.onMouseButton(MouseButton::Left, true);
    static_cast<void>(tree.update(input));
    frame(input, 20, 20);
    input.onKey(Key::Shift, true);
    input.onMouseButton(MouseButton::Left, false);
    update = tree.update(input);
    REQUIRE(update.clicks.size() == 1);
    CHECK(update.clicks[0].control == button);
    CHECK(update.clicks[0].button == MouseButton::Left);
    CHECK(update.clicks[0].modifiers.shift);

    // A disabled button does not take the pointer (Remake's HitControl skips it) and cannot be pressed.
    tree.control(button).enabled = false;
    frame(input, 20, 20);
    input.onMouseButton(MouseButton::Left, true);
    CHECK_FALSE(tree.update(input).captured);
    CHECK(tree.pressed() == kr::ui::kNoControl);

    // A press cancelled by a lost window focus gives no click.
    tree.control(button).enabled = true;
    frame(input, 20, 20);
    input.onMouseButton(MouseButton::Left, false);
    static_cast<void>(tree.update(input));
    frame(input, 20, 20);
    input.onMouseButton(MouseButton::Left, true);
    static_cast<void>(tree.update(input));
    CHECK(tree.pressed() == button);
    frame(input, 20, 20);
    input.onFocusChanged(false);
    input.onMouseButton(MouseButton::Left, false);
    CHECK(tree.update(input).clicks.empty());
    CHECK(tree.pressed() == kr::ui::kNoControl);
}

TEST_CASE("the hint bar sits at x 259, H - boxH - 2, text + 10 by text + 2, with the text at +5,+2",
          "[ui][widgets]") {
    const FntxFont font = syntheticFont();
    UiTree tree{assetsWith(font)};
    const ControlId area = tree.addImage({0, 0, 50, 50}, kr::render::kNoUiSprite);
    tree.control(area).hint = "aa"; // 11 wide, 15 high
    Input input;
    frame(input, 5, 5);
    static_cast<void>(tree.update(input));

    UiDrawList list;
    tree.draw(list, 700);
    const Box bar{259, 700 - 17 - 2, 21, 17};
    const auto* fill = std::get_if<UiRect>(&list.commands().front());
    REQUIRE(fill != nullptr);
    CHECK(fill->x == bar.x + 1);
    CHECK(fill->y == bar.y + 1);
    CHECK(fill->width == bar.width - 2);
    CHECK(fill->height == bar.height - 2);
    CHECK(fill->color.a == 0.5F);
    const auto* glyph = std::get_if<UiGlyph>(&list.commands().back());
    REQUIRE(glyph != nullptr);
    CHECK(glyph->x == bar.x + 5 + 6); // the second 'a'
    CHECK(glyph->y == bar.y + 2 + 2); // plus the glyph's yOffset
}

TEST_CASE(
    "an image stack shrinks its icons to the box, keeping proportions, and highlights unitsPerRow div 2",
    "[ui][widgets]") {
    UiAssets assets;
    assets.atlas = kr::render::UiAtlasMap{50};
    assets.spriteSizes.assign(55, {});
    assets.spriteSizes[42] = {20, 30};
    UiTree tree{std::move(assets)};
    const ControlId stack = tree.addImageStack({0, 0, 56, 40}, tree.gui(43), tree.gui(50));
    tree.control(stack).count = 8;
    tree.control(stack).columns = 4;
    tree.control(stack).highlight = 4 / 2;

    UiDrawList list;
    tree.draw(list, 768);
    REQUIRE(list.commands().size() == 8);
    // 56 div 4 = 14 wide, 40 div 2 = 20 high; 20 * (20/30) = 13.3 fits in 14, so the width becomes 13.
    for (std::size_t i = 0; i < 8; ++i) {
        const auto& sprite = std::get<UiSprite>(list.commands()[i]);
        CHECK(sprite.drawWidth == 13);
        CHECK(sprite.drawHeight == 20);
        CHECK(sprite.sprite == (i == 2 ? tree.gui(50) : tree.gui(43)));
    }
}

TEST_CASE("a flat button shows the white frame only for its Down field, not while the mouse holds it",
          "[ui][widgets]") {
    UiTree tree{UiAssets{}};
    const ControlId button = tree.addFlatButton({10, 10, 32, 36}, kr::render::kNoUiSprite);
    Input input;
    const auto whiteEdges = [&tree] {
        UiDrawList list;
        tree.draw(list, 100);
        int edges = 0;
        for (const auto& command : list.commands()) {
            const auto* rect = std::get_if<UiRect>(&command);
            if (rect != nullptr && rect->color.r == 1.0F && rect->color.g == 1.0F && rect->color.b == 1.0F &&
                rect->color.a == 1.0F && (rect->width == 1 || rect->height == 1)) {
                ++edges;
            }
        }
        return edges;
    };

    frame(input, 20, 20);
    input.onMouseButton(MouseButton::Left, true);
    static_cast<void>(tree.update(input));
    CHECK(tree.pressed() == button);
    CHECK(whiteEdges() == 0);

    tree.control(button).down = true;
    CHECK(whiteEdges() == 4);
}

TEST_CASE("a track bar maps the pointer to its value on press and drag, and reports only real changes",
          "[ui][widgets][trackbar]") {
    // No fonts, so the thumb is 24 px wide: value = round((x - 12) / 72 * 5) for a 100 px bar.
    UiTree tree{UiAssets{}};
    const ControlId bar = tree.addTrackBar({10, 10, 100, 40}, 5);
    tree.control(bar).text = "House";
    Input input;

    // The bar strip is y 30..49; the caption strip above it does not start a drag.
    frame(input, 100, 15);
    input.onMouseButton(MouseButton::Left, true);
    auto update = tree.update(input);
    CHECK(update.changes.empty());
    CHECK(tree.pressed() == kr::ui::kNoControl);
    frame(input, 100, 15);
    input.onMouseButton(MouseButton::Left, false);
    static_cast<void>(tree.update(input));

    frame(input, 10 + 84, 35); // 84 px into the bar: the top of the range
    input.onMouseButton(MouseButton::Left, true);
    update = tree.update(input);
    REQUIRE(update.changes.size() == 1);
    CHECK(update.changes[0].control == bar);
    CHECK(update.changes[0].value == 5);
    CHECK(update.captured);

    frame(input, 10 + 84, 36); // held, same value: nothing reported
    CHECK(tree.update(input).changes.empty());

    frame(input, 10 + 47, 36); // 2.49 rounds to 2
    update = tree.update(input);
    REQUIRE(update.changes.size() == 1);
    CHECK(update.changes[0].value == 2);

    frame(input, 10 + 48, 36); // 2.5 rounds up
    CHECK(tree.update(input).changes[0].value == 3);

    frame(input, 0, 36); // left of the bar clamps to 0
    CHECK(tree.update(input).changes[0].value == 0);

    frame(input, 10 + 60, 5); // out of the strip's rows while held: no change
    CHECK(tree.update(input).changes.empty());

    frame(input, 10 + 60, 36);
    input.onMouseButton(MouseButton::Left, false);
    static_cast<void>(tree.update(input));
    CHECK(tree.control(bar).value == 0); // the release itself does not move it
    CHECK(tree.pressed() == kr::ui::kNoControl);

    // The wheel over the bar steps by one, up raises, and stops at the ends.
    frame(input, 50, 35);
    input.onScroll({0.0F, 1.0F});
    update = tree.update(input);
    REQUIRE(update.changes.size() == 1);
    CHECK(update.changes[0].value == 1);
    frame(input, 50, 35);
    input.onScroll({0.0F, -1.0F});
    CHECK(tree.update(input).changes[0].value == 0);
    tree.control(bar).value = 5;
    frame(input, 50, 35);
    input.onScroll({0.0F, 1.0F});
    CHECK(tree.update(input).changes.empty());
}

TEST_CASE("a held button that repeats clicks on in time, and ends when released, left, hidden or cancelled",
          "[ui][widgets]") {
    UiTree tree{UiAssets{}};
    const ControlId button = tree.addButton({10, 10, 20, 20}, kr::render::kNoUiSprite);
    tree.control(button).repeats = true;
    Input input;
    std::int64_t now = 1000;
    const auto clicksAt = [&](std::int64_t after, float x = 15) {
        frame(input, x, 15);
        return tree.update(input, now + after).clicks.size();
    };
    const auto press = [&] {
        now += 1000;
        frame(input, 15, 15);
        input.onMouseButton(MouseButton::Left, true);
        CHECK(tree.update(input, now).clicks.empty());
    };
    const auto release = [&](std::int64_t after) {
        frame(input, 15, 15);
        input.onMouseButton(MouseButton::Left, false);
        return tree.update(input, now + after).clicks.size();
    };

    press();
    CHECK(clicksAt(150) == 0);
    CHECK(clicksAt(200) == 1);
    CHECK(clicksAt(250) == 0);
    CHECK(clicksAt(300) == 1);
    CHECK(clicksAt(900) == 1); // a late update catches nothing up
    CHECK(clicksAt(1200, 50) == 0);
    CHECK(clicksAt(1300) == 1);
    CHECK(release(1500) == 0);
    CHECK(clicksAt(1900) == 0);

    press();
    CHECK(release(100) == 1);

    press();
    tree.control(button).visible = false;
    CHECK(clicksAt(300) == 0);
    tree.control(button).visible = true;
    CHECK(clicksAt(400) == 0);
    CHECK(release(500) == 0);

    press();
    tree.control(button).enabled = false;
    CHECK(clicksAt(300) == 0);
    tree.control(button).enabled = true;
    CHECK(release(400) == 0);

    press();
    tree.cancelHeldRepeat();
    CHECK(clicksAt(300) == 0);
    CHECK(release(400) == 0);

    press(); // a new press is free of the cancelled one
    CHECK(clicksAt(200) == 1);
}

TEST_CASE("wheel notches are collected over a control that reports them", "[ui][widgets]") {
    UiTree tree{UiAssets{}};
    const ControlId button = tree.addButton({10, 10, 20, 20}, kr::render::kNoUiSprite);
    static_cast<void>(tree.addButton({50, 10, 20, 20}, kr::render::kNoUiSprite));
    tree.control(button).wheels = true;
    Input input;
    const auto turn = [&](float x, float notches) {
        frame(input, x, 15);
        input.onScroll({0.0F, notches});
        return tree.update(input, 0).wheels;
    };

    CHECK(turn(15, 0.5F).empty());
    const auto wheels = turn(15, 0.5F);
    REQUIRE(wheels.size() == 1);
    CHECK(wheels[0].control == button);
    CHECK(wheels[0].steps == 1);
    CHECK(turn(55, -1.0F).empty());
}

TEST_CASE("Selectable memo copies displayed wrapped UTF-8 text and drops inactive focus", "[ui][memo]") {
    const char* dir = std::getenv("KR_KAM_REMAKE_DIR");
    if (dir == nullptr) {
        SKIP("KR_KAM_REMAKE_DIR not set");
    }
    const auto font = kr::data::readFntx(std::filesystem::path(dir) / "data/gfx/fonts/outline.fntx");
    REQUIRE(font.ok());
    struct FakeClipboard final : kr::platform::Clipboard {
        std::string value;
        [[nodiscard]] std::string text() const override { return value; }
        void setText(std::string_view text) override { value = text; }
    } clipboard;

    UiTree tree{assetsWith(font.font)};
    Input input;
    input.setClipboard(&clipboard);
    const auto memo = tree.addMemo({10, 10, 48 + kr::ui::kScrollBarWidth + 8, 40}, FontId::Outline);
    tree.setMemoText(memo, "[$FF0000]AAA aaa[]|S\xC3\xA9");
    const auto click = [&](float x, float y) {
        frame(input, x, y);
        input.onMouseButton(MouseButton::Left, true);
        input.onMouseButton(MouseButton::Left, false);
        static_cast<void>(tree.update(input));
    };
    const auto ctrl = [&](Key key) {
        input.beginFrame();
        input.onKey(Key::Ctrl, true);
        input.onKey(key, true);
        input.onKey(key, false);
        input.onKey(Key::Ctrl, false);
        static_cast<void>(tree.update(input));
    };

    click(14, 14);
    CHECK(tree.focusedMemo() == kr::ui::kNoControl);
    tree.setMemoSelectable(memo, true);
    click(10.0F + static_cast<float>(tree.control(memo).box.width - 1), 14);
    CHECK(tree.focusedMemo() == kr::ui::kNoControl);

    frame(input, 14, 14);
    input.onMouseButton(MouseButton::Left, true);
    static_cast<void>(tree.update(input));
    frame(input, 58, 34);
    input.onMouseButton(MouseButton::Left, false);
    static_cast<void>(tree.update(input));
    REQUIRE(tree.focusedMemo() == memo);
    ctrl(Key::C);
    CHECK(clipboard.value == "AAA\naaa");

    click(14, 14);
    input.beginFrame();
    input.onKey(Key::Shift, true);
    input.onKey(Key::Down, true);
    input.onKey(Key::Down, false);
    input.onKey(Key::Shift, false);
    static_cast<void>(tree.update(input));
    ctrl(Key::C);
    CHECK(clipboard.value == "AAA\n");

    ctrl(Key::A);
    ctrl(Key::X);
    CHECK(clipboard.value == "AAA\naaa\nS\xC3\xA9");
    clipboard.value.clear();
    ctrl(Key::C);
    CHECK(clipboard.value == "AAA\naaa\nS\xC3\xA9");

    const auto noCopy = [&] {
        clipboard.value.clear();
        ctrl(Key::C);
        CHECK(clipboard.value.empty());
        CHECK(tree.focusedMemo() == kr::ui::kNoControl);
    };
    click(200, 200);
    noCopy();

    click(14, 14);
    ctrl(Key::A);
    tree.setMemoSelectable(memo, false);
    noCopy();

    tree.setMemoSelectable(memo, true);
    click(14, 14);
    ctrl(Key::A);
    tree.control(memo).visible = false;
    noCopy();

    tree.control(memo).visible = true;
    click(14, 14);
    ctrl(Key::A);
    input.onFocusChanged(false);
    noCopy();
}
