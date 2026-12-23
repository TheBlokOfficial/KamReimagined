// The side panel's widget tree (ADR-0010 points 4-6, docs/research/kam-remake/gui-gameplay-layout.md 1.1 and
// 1.3, 2.2): layers and tabs for both panel heights, the mouse the panel takes, and a tab click.

#include <kr/data/localized_texts.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/ui_draw_list.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::game::PanelUi;
using kr::game::tabBox;
using kr::platform::Input;
using kr::platform::MouseButton;
using kr::render::UiDrawList;
using kr::render::UiSprite;
using kr::ui::Box;

namespace {

    constexpr int kTall = 768;  // swords, Top 368
    constexpr int kShort = 720; // no swords, Top 190

    PanelUi makePanel() {
        kr::ui::UiAssets assets;
        assets.atlas = kr::render::UiAtlasMap{600};
        assets.spriteSizes.resize(600 + static_cast<std::size_t>(kr::render::kUiFlagCount));
        const auto setSize = [&assets](int number, int width, int height) {
            assets.spriteSizes[assets.atlas.gui(number)] = {width, height};
        };
        setSize(407, 224, 200);
        setSize(554, 224, 168);
        setSize(404, 224, 400);
        kr::data::TextLibrary library;
        for (std::uint32_t id = 102; id <= 105; ++id) {
            library.set(id, "hint " + std::to_string(id));
        }
        std::vector<kr::data::TextLibrary> chain;
        chain.push_back(std::move(library));
        return PanelUi(std::move(assets), kr::data::LocalizedTexts(std::move(chain)));
    }

    std::vector<UiSprite> spritesOf(const PanelUi& panel, int number, int windowHeight) {
        UiDrawList list;
        panel.draw(list, windowHeight);
        std::vector<UiSprite> found;
        for (const auto& command : list.commands()) {
            const auto* sprite = std::get_if<UiSprite>(&command);
            if (sprite != nullptr && sprite->sprite == panel.tree().gui(number)) {
                found.push_back(*sprite);
            }
        }
        return found;
    }

    void frame(Input& input, float x, float y) {
        input.beginFrame();
        input.onPointerMoved({x, y});
    }

    // A click of `button` at (x, y) in two frames; the result of the release frame.
    kr::game::PanelUpdate click(PanelUi& panel, Input& input, MouseButton button, float x, float y) {
        frame(input, x, y);
        input.onMouseButton(button, true);
        static_cast<void>(panel.update(input));
        frame(input, x, y);
        input.onMouseButton(button, false);
        return panel.update(input);
    }

}

TEST_CASE("the tabs sit at 9 + 46 i, Top + 4 with Top 368 under the swords and 190 without",
          "[game][panel]") {
    PanelUi panel = makePanel();
    for (const int height : {kTall, kShort}) {
        panel.relayout(height);
        const int top = height == kTall ? 368 : 190;
        for (int i = 0; i < 4; ++i) {
            const Box box = panel.tree().absoluteBox(panel.tab(i));
            CHECK(box.x == 9 + 46 * i);
            CHECK(box.y == top + 4);
            CHECK(box.width == 42);
            CHECK(box.height == 36);
            CHECK(box.x == tabBox(i, height).x);
            const kr::ui::Control& tab = panel.tree().control(panel.tab(i));
            CHECK(tab.kind == kr::ui::ControlKind::Button);
            CHECK(tab.sprite == panel.tree().gui(439 + i));
            CHECK(tab.hint == "hint " + std::to_string(102 + i));
        }
    }
}

TEST_CASE("the background is 407, the swords from 750 px, and 404 tiled from Top to the window's bottom",
          "[game][panel]") {
    PanelUi panel = makePanel();
    for (const int height : {kTall, kShort}) {
        panel.relayout(height);
        const int top = height == kTall ? 368 : 190;

        const auto head = spritesOf(panel, 407, height);
        REQUIRE(head.size() == 1);
        CHECK(head[0].x == 0);
        CHECK(head[0].y == 0);

        const auto swords = spritesOf(panel, 554, height);
        CHECK(swords.size() == (height == kTall ? 1U : 0U));
        if (!swords.empty()) {
            CHECK(swords[0].y == 200);
        }

        const auto bottom = spritesOf(panel, 404, height);
        REQUIRE(bottom.size() == 1);
        CHECK(bottom[0].tiled);
        CHECK(bottom[0].x == 0);
        CHECK(bottom[0].y == top);
        CHECK(bottom[0].width == 224);
        CHECK(bottom[0].height == height - top);
    }
}

TEST_CASE("the whole panel column belongs to the UI, the map does not", "[game][panel]") {
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    Input input;

    frame(input, 100, 600); // empty panel, below the tabs
    CHECK(panel.update(input).captured);
    frame(input, 223, 5);
    CHECK(panel.update(input).captured);
    frame(input, 224, 600);
    CHECK_FALSE(panel.update(input).captured);
    frame(input, 500, 300);
    CHECK_FALSE(panel.update(input).captured);

    frame(input, 30, 380); // over the first tab
    CHECK(panel.update(input).captured);

    // A press that began on a tab keeps the mouse over the map until the frame of its release.
    frame(input, 30, 380);
    input.onMouseButton(MouseButton::Left, true);
    CHECK(panel.update(input).captured);
    frame(input, 500, 300);
    CHECK(panel.update(input).captured);
    frame(input, 500, 300);
    input.onMouseButton(MouseButton::Left, false);
    const kr::game::PanelUpdate release = panel.update(input);
    CHECK(release.captured);
    CHECK_FALSE(release.tabClicked);
    frame(input, 500, 300);
    CHECK_FALSE(panel.update(input).captured);
}

TEST_CASE("the hint bar is empty while a troop direction is being chosen", "[game][panel]") {
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    Input input;

    frame(input, 30, 380); // over the first tab
    static_cast<void>(panel.update(input));
    CHECK(panel.tree().hintText() == "hint 102");

    static_cast<void>(panel.update(input, false));
    CHECK(panel.tree().hintText().empty());
    CHECK(panel.tree().hovered() == panel.tab(0)); // the highlight stays

    static_cast<void>(panel.update(input));
    CHECK(panel.tree().hintText() == "hint 102");
}

TEST_CASE("a desync wins over the mission-end popup, which wins over the wait for players and the pause",
          "[game][panel]") {
    using kr::game::chooseHalt;
    using kr::game::HaltState;
    CHECK(chooseHalt(true, true, true, true) == HaltState::Desync);
    CHECK(chooseHalt(true, false, false, false) == HaltState::Desync);
    CHECK(chooseHalt(false, true, true, true) == HaltState::Hold);
    CHECK(chooseHalt(false, true, false, true) == HaltState::Hold);
    CHECK(chooseHalt(false, true, true, false) == HaltState::Waiting);
    CHECK(chooseHalt(false, false, true, false) == HaltState::Waiting);
    CHECK(chooseHalt(false, true, false, false) == HaltState::Pause);
    CHECK(chooseHalt(false, false, false, false) == HaltState::None);
}

TEST_CASE("the waiting overlay names the awaited hands that have a nickname", "[game][panel]") {
    using kr::game::joinWaitNames;
    const std::vector<std::string> names{"Ann", "", "Bob", "Cy"};
    const std::vector<std::uint8_t> hands{3, 1, 0, 9};
    CHECK(joinWaitNames(hands, names) == "Cy, Ann");
    CHECK(joinWaitNames({}, names).empty());
    CHECK(kr::game::waitSecondsLeft(0) == 15);
    CHECK(kr::game::waitSecondsLeft(1'999'999'999) == 14);
    CHECK(kr::game::waitSecondsLeft(15'000'000'000) == 0);
}

TEST_CASE("the reconnect overlay keeps Quit confirmation and never offers Drop", "[game][reconnect]") {
    using kr::game::HaltState;
    using kr::game::MenuChoice;
    using kr::game::WaitMode;
    PanelUi panel = makePanel();
    Input input;
    constexpr int width = 1000;
    const auto show = [&](WaitMode mode) {
        panel.showHalt(HaltState::Waiting, true, false, width, kTall,
                       {.names = "Other", .secondsLeft = 0, .canDrop = true, .mode = mode});
    };
    const auto press = [&](float offset) {
        static_cast<void>(click(panel, input, MouseButton::Left, width / 2.0F, kTall / 2.0F + offset));
    };

    show(WaitMode::Reconnecting);
    press(90.0F); // The shared second button is hidden, even if Drop was available before.
    press(50.0F);
    CHECK(panel.takeMenuChoice() == MenuChoice::None);
    CHECK_FALSE(panel.takeDropRequest());

    show(WaitMode::Refused); // A refusal while the question is open leaves Cancel and Quit available.
    press(90.0F);
    show(WaitMode::Refused);
    press(50.0F);
    CHECK(panel.takeMenuChoice() == MenuChoice::None);
    show(WaitMode::Refused);
    press(50.0F);
    CHECK(panel.takeMenuChoice() == MenuChoice::Quit);
    CHECK_FALSE(panel.takeDropRequest());
}

TEST_CASE("Return to MapEd is offered only in a match started from the editor", "[game][panel]") {
    using kr::game::MenuChoice;
    using kr::game::ResultsChoice;
    using kr::game::ResultsKind;
    for (const bool editorMatch : {false, true}) {
        PanelUi panel = makePanel();
        panel.relayout(kTall);
        panel.setEditorMatch(editorMatch);
        Input input;
        const auto press = [&](std::int32_t x, std::int32_t y) {
            static_cast<void>(
                click(panel, input, MouseButton::Left, static_cast<float>(x), static_cast<float>(y)));
        };

        const Box tab = tabBox(kr::game::kMenuTab, kTall);
        const std::int32_t pageTop = kr::game::panelControlsTop(kTall) + kr::game::kGroupPageOffsetY;
        const std::int32_t pageMiddle = kr::game::kGroupPageX + kr::game::kMenuPageWidth / 2;
        const std::int32_t half = kr::game::kMenuButtonHeight / 2;
        press(tab.x + tab.width / 2, tab.y + tab.height / 2);
        press(pageMiddle, pageTop + kr::game::kMenuQuitY + half);
        press(pageMiddle, pageTop + kr::game::kQuitBackY + kr::ui::kSidePageButtonStep + half);
        CHECK(panel.takeMenuChoice() == (editorMatch ? MenuChoice::ReturnToEditor : MenuChoice::None));

        // In a window of the layout's own size the results screen's coordinates are the window's.
        const auto pressResults = [&](ResultsKind kind) {
            panel.showResults(kind, false, {}, {}, kr::game::kResultsWidth, kr::game::kResultsHeight);
            press(kr::game::kResultsButtonX + kr::game::kResultsButtonWidth / 2,
                  kr::game::kResultsContinueY + half);
            return panel.takeResultsChoice();
        };
        CHECK(pressResults(ResultsKind::Lost) ==
              (editorMatch ? ResultsChoice::ReturnToEditor : ResultsChoice::None));
        CHECK(pressResults(ResultsKind::Playing) == ResultsChoice::None);
    }
}

TEST_CASE("a tab is clicked with either button and an empty part of the panel is not a tab",
          "[game][panel]") {
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    Input input;

    CHECK(click(panel, input, MouseButton::Left, 30, 380).tabClicked);
    CHECK(click(panel, input, MouseButton::Right, 30 + 46 * 3, 380).tabClicked);
    CHECK_FALSE(click(panel, input, MouseButton::Left, 100, 600).tabClicked);

    // A press that began elsewhere and ends over a tab is no click.
    frame(input, 100, 600);
    input.onMouseButton(MouseButton::Left, true);
    static_cast<void>(panel.update(input));
    frame(input, 30, 380);
    input.onMouseButton(MouseButton::Left, false);
    CHECK_FALSE(panel.update(input).tabClicked);
}

TEST_CASE("a tab is lit only while its page is what the panel shows", "[game][panel]") {
    PanelUi panel = makePanel();
    panel.relayout(kTall);
    Input input;
    constexpr float kMenuTabX = 30 + 46 * 3;
    const auto lit = [&panel] {
        int count = 0;
        for (int i = 0; i < 4; ++i) {
            count += panel.tree().control(panel.tab(i)).down ? 1 : 0;
        }
        return count;
    };

    click(panel, input, MouseButton::Left, kMenuTabX, 380);
    REQUIRE(panel.tree().control(panel.tab(3)).down);
    const kr::ui::HousePanelModel house;
    panel.showHouse(&house);
    CHECK(lit() == 0);
    CHECK_FALSE(panel.closeMenuPage()); // the menu page is gone with its tab

    panel.showHouse(nullptr);
    panel.showGroup(kr::ui::GroupPanelModel{}, 0.0F);
    CHECK(lit() == 0);
    click(panel, input, MouseButton::Left, kMenuTabX, 380);
    CHECK(panel.tree().control(panel.tab(3)).down);
    CHECK(lit() == 1);
}