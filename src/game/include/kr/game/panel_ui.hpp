#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/ui/army_panel.hpp>
#include <kr/ui/build_panel.hpp>
#include <kr/ui/house_panel.hpp>
#include <kr/ui/pause_overlay.hpp>
#include <kr/ui/ratios_panel.hpp>
#include <kr/ui/stats_panel.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace kr::game {

    // The box of tab `index` in a window `windowHeight` pixels tall (ADR-0010 point 4).
    [[nodiscard]] constexpr ui::Box tabBox(std::int32_t index, std::int32_t windowHeight) noexcept {
        return {kTabPadX + kTabStepX * index, panelControlsTop(windowHeight) + kTabOffsetY, kTabWidth,
                kTabHeight};
    }

    // A click on the house page, with the modifiers and the button as at the release: Shift keeps the erase
    // mode after Destroy/Cancel; the order buttons take the step from all three. `slot` is the order row's.
    struct HouseClick {
        ui::HouseAction action = ui::HouseAction::ToggleRepair;
        bool shift = false;
        std::uint8_t slot = 0;
        platform::MouseButton button = platform::MouseButton::Left;
        bool alt = false;
        bool ctrl = false;
    };

    struct PanelUpdate {
        // The world must not see the mouse: the pointer is over a control or in the panel column (x < 224),
        // or a press that began on a control is going on.
        bool captured = false;
        bool tabClicked = false;        // a tab was clicked with either button
        bool buildTabClicked = false;   // ... and it was the Build tab
        bool statsTabClicked = false;   // ... and it was the Stats tab
        bool ratiosTabClicked = false;  // ... and it was the Ratios tab
        bool backClicked = false;       // the Back button of the build page
        bool scrollClicked = false;     // the unit picture of the unit or group page, left button
        bool joinCancelClicked = false; // the Cancel button of the join page
        // What the player asked of the build page by click, in the order they happened.
        std::vector<ui::BuildAction> build;
        // What the player asked of the shown group, by click and by shortcut, in the order they happened.
        std::vector<ui::ArmyAction> army;
        // What the player asked of the house page by click.
        std::vector<HouseClick> house;
        // House types whose statistics icon was clicked with the left button, in the order they happened.
        std::vector<std::uint8_t> stats;
        // Ware tabs of the ratios page clicked, and the track bars the mouse moved, in the order they
        // happened.
        std::vector<std::size_t> ratioTabs;
        std::vector<ui::RatioChange> ratioChanges;
    };

    // The group page's origin below the tab row: (9, Top + 44) (ADR-0010 point 4).
    inline constexpr std::int32_t kGroupPageX = 9;
    inline constexpr std::int32_t kGroupPageOffsetY = 44;
    // The Build tab is the first of the four; its page replaces the tab row with a Back button (GUI 443,
    // hint 106) in the box of tab 0 (economy-g2-build-ui.md B11).
    inline constexpr std::int32_t kBuildTab = 0;
    inline constexpr std::int32_t kRatiosTab = 1;
    inline constexpr std::int32_t kStatsTab = 2;
    inline constexpr std::int32_t kBackButtonSprite = 443;
    inline constexpr std::uint32_t kBackHintText = 106;
    // Label_MenuTitle: text 107 beside Back, 45 px right of its box (Remake 54,4 against 9), 138 x 36.
    inline constexpr std::uint32_t kBuildTitleText = 107;
    inline constexpr std::int32_t kBuildTitleOffsetX = 45;
    inline constexpr std::int32_t kBuildTitleWidth = 138;
    inline constexpr std::int32_t kBuildTitleHeight = 36;
    // The flag on the page changes its frame this often, in real time (ADR-0010 point 8).
    inline constexpr float kFlagFrameSeconds = 0.1F;
    // The pause overlay's lines: "PAUSE" and `Press "P" to resume the game`.
    inline constexpr std::uint32_t kPauseTitleText = 181;
    inline constexpr std::uint32_t kPauseHintText = 338;
    // The mission-end hold popup: a 200 x 200 panel with the pause banner (GUI 556), a headline and two
    // 200 x 30 buttons. Texts 328 to 330 are the victory set (headline, continue, results), 331 to 333 the
    // defeat set.
    inline constexpr std::uint32_t kHoldWonText = 328;
    inline constexpr std::uint32_t kHoldLostText = 331;
    inline constexpr std::int32_t kHoldSize = 200;
    inline constexpr std::int32_t kHoldTitleY = 50;
    inline constexpr std::int32_t kHoldTitleHeight = 20;
    inline constexpr std::int32_t kHoldButtonY = 100;
    inline constexpr std::int32_t kHoldButtonHeight = 30;
    inline constexpr std::int32_t kHoldButtonStep = 40;

    // The button of the hold popup the player clicked.
    enum class HoldChoice : std::uint8_t { None, Continue, Results };

    // The side panel as a widget tree: the background layers, the four tabs and the group page (ADR-0010
    // points 4, 6 and 8). Window-free and GL-free; GameUi draws it.
    class PanelUi {
    public:
        // `assets` as ui::UiTree takes them; the hints and the page's texts come from `texts`.
        PanelUi(ui::UiAssets assets, data::LocalizedTexts texts);

        // Moves the layers, the tabs and the page for a window `windowHeight` pixels tall; cheap when it is
        // unchanged.
        void relayout(std::int32_t windowHeight);

        // Shows the group page for `model`, or hides it for none; `seconds` is the real frame time that
        // turns the flag. Call before update(), so the buttons' state is the one the mouse is tested
        // against.
        void showGroup(const std::optional<ui::GroupPanelModel>& model, float seconds);

        // Shows the house page for `model`, or hides it for none. A model hides the group page: at most one
        // of the two is shown. Call after showGroup(), which keeps the flag's clock.
        void showHouse(const ui::HousePanelModel* model);

        // Shows the build page for `model`, or hides it for none. A model replaces the four tabs with the
        // Back button and hides the group and house pages. Call after showGroup() and showHouse().
        void showBuild(const ui::BuildPanelModel* model);

        // Shows the statistics page for `model`, or hides it for none. A model hides the group and house
        // pages; the tabs stay. Call after showGroup() and showHouse().
        void showStats(const ui::StatsPanelModel* model);

        // Shows the ratios page for `model`, or hides it for none; otherwise as showStats().
        void showRatios(const ui::RatiosPanelModel* model);

        // The speed indicator: the clock, the speed label and the game time, shown while `speed` is not x1.
        // `realNs` is a monotonic real-time clock (not scaled by the speed) that turns the clock and paces
        // the time label.
        void showSpeed(int speed, std::int64_t tickCount, std::int64_t realNs);

        // Shows or hides the pause overlay. `blocking` dims the window and takes the pointer from everything
        // below it; without it the label only floats over the live game. `width` and `height` are the
        // window's; the overlay is fitted to them.
        void showPause(bool paused, bool blocking, std::int32_t width, std::int32_t height);

        // Shows the hold popup for a won (true) or lost (false) match and makes it the modal, or hides it for
        // none. It is centred in a window `width` x `height`.
        void showHold(std::optional<bool> won, std::int32_t width, std::int32_t height);

        // The popup button clicked since the last call, once. update() records it, so a frozen frame that
        // drops the page's other results still delivers it.
        [[nodiscard]] HoldChoice takeHoldChoice() noexcept {
            const HoldChoice choice = m_holdChoice;
            m_holdChoice = HoldChoice::None;
            return choice;
        }

        // `armyKeys` is false while a direction choice is going on: the page's shortcuts then do nothing and
        // the hint bar stays empty (the hover highlight stays).
        [[nodiscard]] PanelUpdate update(const platform::Input& input, bool armyKeys = true);

        // Tree order, hint bar last.
        void draw(render::UiDrawList& list, std::int32_t windowHeight) const {
            m_tree.draw(list, windowHeight);
        }

        [[nodiscard]] const ui::UiTree& tree() const noexcept { return m_tree; }

        // The click sound of the buttons pressed since the last call, once; the shell plays it, so the input
        // code that calls update() need not know of sound.
        [[nodiscard]] ui::ClickSound takeClickSound() noexcept {
            const ui::ClickSound sound = m_clickSound;
            m_clickSound = ui::ClickSound::None;
            return sound;
        }
        [[nodiscard]] const data::LocalizedTexts& texts() const noexcept { return m_texts; }
        [[nodiscard]] ui::ControlId tab(std::int32_t index) const noexcept {
            return m_tabs[static_cast<std::size_t>(index)];
        }
        [[nodiscard]] ui::ControlId swords() const noexcept { return m_swords; }
        [[nodiscard]] ui::ControlId bottom() const noexcept { return m_bottom; }

    private:
        ui::UiTree m_tree;
        ui::ClickSound m_clickSound = ui::ClickSound::None;
        data::LocalizedTexts m_texts;
        ui::ArmyPanel m_army;
        ui::HousePanel m_house;
        ui::BuildPanel m_build;
        ui::StatsPanel m_stats;
        const ui::StatsPanelModel* m_statsShown = nullptr; // the model last shown, to name a clicked icon
        ui::RatiosPanel m_ratios;
        const ui::RatiosPanelModel* m_ratiosShown = nullptr; // likewise, to name a moved bar
        ui::ControlId m_back = ui::kNoControl;
        ui::ControlId m_buildTitle = ui::kNoControl;
        ui::PauseOverlay m_pause;
        ui::ControlId m_holdRoot = ui::kNoControl; // the last controls made, so they draw over the rest
        ui::ControlId m_holdTitle = ui::kNoControl;
        ui::ControlId m_holdContinue = ui::kNoControl;
        ui::ControlId m_holdResults = ui::kNoControl;
        HoldChoice m_holdChoice = HoldChoice::None;
        std::optional<ui::GroupPanelModel> m_group;
        float m_flagClock = 0.0F; // seconds since the last flag frame
        std::int32_t m_flagFrame = 0;
        ui::ControlId m_swords = ui::kNoControl;
        ui::ControlId m_bottom = ui::kNoControl;
        ui::ControlId m_speedClock = ui::kNoControl;
        ui::ControlId m_speedLabel = ui::kNoControl;
        ui::ControlId m_timeLabel = ui::kNoControl;
        std::int64_t m_timeStep = -1; // real-time step of the last game-time text, -1 for none
        int m_shownSpeed = 0;
        std::array<ui::ControlId, kTabCount> m_tabs{};
        std::int32_t m_height = -1;
    };

}
