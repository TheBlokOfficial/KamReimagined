#pragma once

#include <kr/data/localized_texts.hpp>
#include <kr/game/goal_text.hpp>
#include <kr/game/minimap_drag.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/host/wait_timing.hpp>
#include <kr/menu/chat_panel.hpp>
#include <kr/menu/game_options_page.hpp>
#include <kr/menu/ingame_load.hpp>
#include <kr/menu/ingame_save.hpp>
#include <kr/platform/input.hpp>
#include <kr/render/ui_draw_list.hpp>
#include <kr/sim/hand_stats.hpp>
#include <kr/sim/world.hpp>
#include <kr/ui/army_panel.hpp>
#include <kr/ui/build_panel.hpp>
#include <kr/ui/halt_overlay.hpp>
#include <kr/ui/house_panel.hpp>
#include <kr/ui/ratios_panel.hpp>
#include <kr/ui/stats_panel.hpp>
#include <kr/ui/widgets.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    // The box of tab `index` in a window `windowHeight` pixels tall (ADR-0010 point 4).
    [[nodiscard]] constexpr ui::Box tabBox(std::int32_t index, std::int32_t windowHeight) noexcept {
        return {kTabPadX + kTabStepX * index, panelControlsTop(windowHeight) + kTabOffsetY, kTabWidth,
                kTabHeight};
    }

    // The strip holding the four tabs, and tab `index` inside it.
    [[nodiscard]] constexpr ui::Box tabRowBox(std::int32_t windowHeight) noexcept {
        return {0, panelControlsTop(windowHeight) + kTabOffsetY, kPanelWidth, kTabHeight};
    }
    [[nodiscard]] constexpr ui::Box tabInRow(std::int32_t index) noexcept {
        return {kTabPadX + kTabStepX * index, 0, kTabWidth, kTabHeight};
    }

    // A click on the house page, with the modifiers and the button as at the release or a held button's
    // repeat: Shift keeps the erase mode after Destroy/Cancel; the order buttons take the step from all
    // three. `slot` is the order row's.
    struct HouseClick {
        ui::HouseAction action = ui::HouseAction::ToggleRepair;
        bool shift = false;
        std::uint8_t slot = 0;
        platform::MouseButton button = platform::MouseButton::Left;
        bool alt = false;
        bool ctrl = false;
        int wheel = 0; // signed wheel notches over an order row, up positive; 0 for a click
    };

    struct PanelUpdate {
        // The world must not see the mouse: the pointer is over a control or in the panel column (x < 224),
        // or a press that began on a control is going on.
        bool captured = false;
        // The pointer is over the minimap: it is captured, but the wheel still belongs to the map zoom.
        bool overMinimap = false;
        // A left press on the minimap image, and each frame of the drag that follows (it goes on while the
        // button is held, also off the image): the pointer in logical pixels from the image's top-left
        // corner, 0..176 on it.
        std::optional<platform::PointerPosition> minimapAim;
        // A right press on the minimap image, in the same pixels as minimapAim.
        std::optional<platform::PointerPosition> minimapOrder;
        bool tabClicked = false;        // a tab was clicked with either button
        bool tabClosed = false;         // ... and it was the pressed one, so its page closes
        bool buildTabClicked = false;   // ... and it opens the Build page
        bool statsTabClicked = false;   // ... and it opens the Stats page
        bool ratiosTabClicked = false;  // ... and it opens the Ratios page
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
    // The four tabs stay in their strip; the open one is drawn pressed (deviations.md, no Remake back arrow).
    inline constexpr std::int32_t kBuildTab = 0;
    inline constexpr std::int32_t kRatiosTab = 1;
    inline constexpr std::int32_t kStatsTab = 2;
    // The flag on the page changes its frame this often, in real time, whatever the game speed, and not while
    // the game is paused.
    inline constexpr float kFlagFrameSeconds = 0.1F;
    // The pause overlay's lines: "PAUSE" and `Press "P" to resume the game`.
    inline constexpr std::uint32_t kPauseTitleText = 181;
    inline constexpr std::uint32_t kGameSettingsText = 1531; // "Game Settings", the form's title
    // The settings form (Remake's fbYellow TKMForm around a 600 x 510 content area): the parchment is
    // GUIMain #18 stretched over content plus margins, the title sits 30 px above the content.
    inline constexpr std::int32_t kSettingsFormSprite = 18;
    inline constexpr std::int32_t kSettingsMarginSide = 35;
    inline constexpr std::int32_t kSettingsMarginTop = 80;
    inline constexpr std::int32_t kSettingsMarginBottom = 50;
    inline constexpr std::int32_t kSettingsFormWidth =
        menu::GameOptionsPage::kContentWidth + 2 * kSettingsMarginSide;
    inline constexpr std::int32_t kSettingsFormHeight =
        menu::GameOptionsPage::kContentHeight + kSettingsMarginTop + kSettingsMarginBottom;
    inline constexpr std::int32_t kSettingsTitleY = -30;
    inline constexpr std::int32_t kSettingsDimExtent = 5000; // the modal bevel reaches far past any window
    inline constexpr std::uint32_t kPauseHintText = 338;
    // The mission-end hold popup, a halt overlay with a headline and two buttons. Texts 328 to 330 are the
    // victory set (headline, continue, results), 331 to 333 the defeat set.
    inline constexpr std::uint32_t kHoldWonText = 328;
    inline constexpr std::uint32_t kHoldLostText = 331;

    // The button of the hold popup the player clicked.
    enum class HoldChoice : std::uint8_t { None, Continue, Results };

    // The waiting-for-players overlay (Remake's texts): the headline, the Quit button (the same text as the
    // menu's quit-to-menu), the question that follows a click on it and the button that takes it back.
    inline constexpr std::uint32_t kWaitHeadlineText = 577;
    inline constexpr std::uint32_t kWaitQuitText = 336;
    inline constexpr std::uint32_t kWaitConfirmText = 612;
    inline constexpr std::uint32_t kWaitCancelText = 614;
    // The countdown line under the headline: "... after %d seconds", then the sentence that the wait may be
    // acted on now.
    inline constexpr std::uint32_t kWaitCountdownText = 608;
    inline constexpr std::uint32_t kWaitAllowedText = 609;
    // The host's Drop button (also the Yes of its question) and the question.
    inline constexpr std::uint32_t kWaitDropText = 607;
    inline constexpr std::uint32_t kWaitDropConfirmText = 613;

    // Seconds the countdown line counts from, the time after which the host may act on a wait.
    inline constexpr std::int32_t kWaitCountdownSeconds = host::kWaitDropSeconds;

    // The waiting overlay can wait for peers, retry the host link or show a final refusal.
    enum class WaitMode : std::uint8_t { Others, Reconnecting, Refused };

    // In Others mode, the known awaited names joined with ", ", whole seconds until Drop (0 when
    // elapsed), and whether local Drop is permitted. The other modes show Quit with confirmation only.
    struct WaitInfo {
        std::string names;
        std::int32_t secondsLeft = kWaitCountdownSeconds;
        bool canDrop = false;
        WaitMode mode = WaitMode::Others;
    };

    // The nicknames of `hands`, in that order, joined with ", "; `names` is indexed by hand. A hand with no
    // name (out of range or empty: an AI, or a machine that was not told) is left out.
    [[nodiscard]] inline std::string joinWaitNames(std::span<const std::uint8_t> hands,
                                                   std::span<const std::string> names) {
        std::string joined;
        for (const std::uint8_t hand : hands) {
            if (hand >= names.size() || names[hand].empty()) {
                continue;
            }
            joined += joined.empty() ? "" : ", ";
            joined += names[hand];
        }
        return joined;
    }

    // The countdown's whole seconds left after `elapsedNs` of waiting: kWaitCountdownSeconds, one less each
    // second, 0 from the 15th on. Wall-clock presentation only, never sim state.
    [[nodiscard]] constexpr std::int32_t waitSecondsLeft(std::int64_t elapsedNs) noexcept {
        const std::int64_t elapsed = elapsedNs < 0 ? 0 : elapsedNs / 1'000'000'000;
        return elapsed >= kWaitCountdownSeconds ? 0
                                                : static_cast<std::int32_t>(kWaitCountdownSeconds - elapsed);
    }

    // The states that halt the game and draw the shared overlay.
    enum class HaltState : std::uint8_t { None, Pause, Waiting, Hold, Desync };

    // The one halt state to show when several are on: the desync of a frozen match wins over the mission-end
    // popup, which wins over the wait for players, which wins over the P pause, so there is a single dim and
    // a single banner.
    [[nodiscard]] constexpr HaltState chooseHalt(bool desync, bool pause, bool waiting, bool hold) noexcept {
        if (desync) {
            return HaltState::Desync;
        }
        if (hold) {
            return HaltState::Hold;
        }
        if (waiting) {
            return HaltState::Waiting;
        }
        return pause ? HaltState::Pause : HaltState::None;
    }

    // The results screen (mission-goals-end.md): a 1024 x 768 layout centred in the window over a dimmed
    // rxGuiMain 7. Texts 243, 244 and 280 head it; Restart (239, y 620) and Back to Menu (232, y 670) are
    // 280 x 30 buttons at x 30. The rows and charts of G5 and G6 go in the empty area.
    // Playing is the statistics opened during a running match: no header, "Mission time" and Back to game.
    enum class ResultsKind : std::uint8_t { Won, Lost, Canceled, Playing };
    enum class ResultsChoice : std::uint8_t { None, Restart, Back, Continue, ReturnToEditor };
    // "Return to MapEd", on the quit page and the results screen of a match played from the map editor.
    inline constexpr std::uint32_t kReturnToEditorText = 1050;
    inline constexpr std::int32_t kResultsBackgroundSprite = 7;
    inline constexpr std::int32_t kResultsWallSprite = 17; // the main menu's stone wall
    inline constexpr std::int32_t kResultsWidth = 1024;
    inline constexpr std::int32_t kResultsHeight = 768;
    inline constexpr std::int32_t kResultsHeaderX = 50; // Remake's RESULTS_X_PADDING
    inline constexpr std::int32_t kResultsHeaderY = 70;
    inline constexpr std::int32_t kResultsHeaderWidth = 900;
    inline constexpr std::int32_t kResultsHeaderHeight = 20;
    inline constexpr std::int32_t kResultsButtonX = 30;
    inline constexpr std::int32_t kResultsButtonWidth = 280; // Remake's KM_GUIGameResultsSP :499-509
    inline constexpr std::int32_t kResultsRestartY = 620;
    inline constexpr std::int32_t kResultsBackY = 670;
    // A campaign mission adds Continue (win: 238, otherwise "To Campaign Map" 1535) above Restart.
    inline constexpr std::int32_t kResultsContinueY = 570;
    inline constexpr std::uint32_t kResultsContinueWonText = 238;
    inline constexpr std::uint32_t kResultsContinueText = 1535;
    inline constexpr std::uint32_t kResultsWonText = 243;
    inline constexpr std::uint32_t kResultsLostText = 244;
    inline constexpr std::uint32_t kResultsCanceledText = 280;
    inline constexpr std::uint32_t kResultsRestartText = 239;
    inline constexpr std::uint32_t kResultsBackText = 232;
    // "Back to Multiplayer": the frozen texts have no "back to lobby", and this is the nearest.
    inline constexpr std::uint32_t kResultsBackToLobbyText = 274;
    // The left panel of ten rows (Remake: panel at 20,146; label 20 / number right-aligned in 260..340).
    inline constexpr std::int32_t kResultsRowCount = 10;
    inline constexpr std::int32_t kResultsBackplateSprite = 18;
    inline constexpr std::int32_t kResultsRowsX =
        20; // the parchment starts 10 px left of it, at the 10 px margin
    inline constexpr std::int32_t kResultsRowsY = 146;
    inline constexpr std::int32_t kResultsBackplateWidth = 385;
    inline constexpr std::int32_t kResultsBackplateHeight = 399;
    inline constexpr std::int32_t kResultsRowLabelWidth = 240;
    inline constexpr std::int32_t kResultsRowValueX = 260;
    inline constexpr std::int32_t kResultsRowValueWidth = 80;
    inline constexpr std::int32_t kResultsRowHeight = 20;
    // Text ids of the row labels; the last is Mission completed in.
    inline constexpr std::array<std::uint32_t, kResultsRowCount> kResultsRowTexts = {
        245, 1604, 246, 247, 248, 249, 250, 251, 252, 253};
    inline constexpr std::uint32_t kResultsMissionTimeText = 1512; // the time row while the match goes on
    inline constexpr std::uint32_t kResultsBackToGameText = 1171;
    inline constexpr std::uint32_t kStatsShowHintText = 1172;
    inline constexpr float kResultsDimAlpha = 0.625F; // Remake's $A0000000 shape
    // The chart panel: one row of four icon-only flat tabs (53 Army, 588 Citizens, 587 Houses, 360 Resources)
    // spanning the chart's width, the 610 x 574 chart under them at x 400, 5 px right of the parchment, as in
    // Remake. Texts 266-269 name the tabs and head the chart, 270 heads the Resources chart, 271 is an empty
    // chart and 272 the local hand's line.
    inline constexpr std::int32_t kChartTabCount = 4;
    inline constexpr std::array<std::int32_t, kChartTabCount> kChartTabIcons = {53, 588, 587, 360};
    inline constexpr std::int32_t kChartPanelX = 400;
    inline constexpr std::int32_t kChartPanelY = 110;
    inline constexpr std::int32_t kChartTabWidth = 148;
    inline constexpr std::int32_t kChartTabHeight = 32;
    inline constexpr std::int32_t kChartTabGap = 6;
    inline constexpr std::int32_t kChartY = 36;
    inline constexpr std::int32_t kChartWidth = 610;
    inline constexpr std::int32_t kChartHeight = 574;
    inline constexpr std::uint32_t kChartTitleText = 266; // + tab
    inline constexpr std::uint32_t kChartAxisText = 270;
    inline constexpr std::uint32_t kChartNoDataText = 271;
    inline constexpr std::uint32_t kChartYouText = 272;
    // What the charts show: the world's history, which hands are drawn and in what colour. The spoiler rule
    // (`showAI`) keeps the other hands out unless the local hand won; a fighting mission has only Army.
    struct ResultsCharts {
        const sim::World* world = nullptr;
        std::uint8_t localHand = 0;
        bool fight = false;
        bool showAI = false;
        std::array<data::Rgb8, sim::kMaxPlayers> colors{};
    };

    // The Menu tab's pages (gui-ingame-menu.md section 1): a 180 wide sub-panel at the group page's origin.
    // The menu does not pause the game. Title text 110 replaces the build title while a page is open.
    inline constexpr std::int32_t kMenuTab = 3;
    inline constexpr std::int32_t kMenuPageWidth = ui::kSidePageWidth;
    inline constexpr std::int32_t kMenuButtonHeight = ui::kSidePageButtonHeight;
    inline constexpr std::uint32_t kMenuLoadText = 111;
    inline constexpr std::uint32_t kMenuSaveText = 112;
    inline constexpr std::uint32_t kMenuQuestionText = 113;
    inline constexpr std::uint32_t kMenuQuitText = 114;
    inline constexpr std::uint32_t kMenuGoBackText = 115;
    inline constexpr std::uint32_t kMenuSettingsText = 116;
    inline constexpr std::uint32_t kMenuGameTimeText = 1035;
    inline constexpr std::uint32_t kMenuMapText = 1102;
    // Button and label rows of the menu page, then of the quit page, from the sub-panel's top.
    inline constexpr std::int32_t kMenuLoadY = ui::kSidePageTop;
    // The first four buttons step by the shared button step; each label block (name, value) follows after the
    // shared gap, and the music player closes the page (all spacing from panel_kit.hpp).
    inline constexpr std::int32_t kMenuSaveY = kMenuLoadY + ui::kSidePageButtonStep;
    inline constexpr std::int32_t kMenuSettingsY = kMenuSaveY + ui::kSidePageButtonStep;
    // Quit stays apart from the rest: Remake leaves 30 px between Settings (y 100) and Quit (y 160).
    inline constexpr std::int32_t kMenuQuitGap = 30;
    inline constexpr std::int32_t kMenuQuitY = kMenuSettingsY + kMenuButtonHeight + kMenuQuitGap;
    inline constexpr std::int32_t kMenuTimeLabelY = kMenuQuitY + kMenuButtonHeight + ui::kSidePageGap;
    inline constexpr std::int32_t kMenuTimeValueY = kMenuTimeLabelY + ui::kSidePageLabelStep;
    inline constexpr std::int32_t kMenuMapLabelY =
        kMenuTimeValueY + ui::kSidePageLabelHeight + ui::kSidePageGap;
    inline constexpr std::int32_t kMenuMapValueY = kMenuMapLabelY + ui::kSidePageLabelStep;
    inline constexpr std::int32_t kMenuLabelHeight = ui::kSidePageLabelHeight;
    // The music player at the foot of the page: its title, then the stone arrows under it (a 30 px row).
    inline constexpr std::int32_t kMenuTrackY = kMenuMapValueY + ui::kSidePageLabelHeight + ui::kSidePageGap;
    inline constexpr std::int32_t kMenuTrackRowY = kMenuTrackY + ui::kSidePageLabelStep;
    inline constexpr std::int32_t kMenuTrackHeight = ui::kSidePageLabelStep + kMenuButtonHeight;
    inline constexpr std::int32_t kMenuTrackArrowWidth = 20;
    inline constexpr std::uint32_t kMenuTrackText = 124;
    inline constexpr std::uint32_t kMenuTrackPreviousHintText = 125;
    inline constexpr std::uint32_t kMenuTrackNextHintText = 126;
    inline constexpr std::int32_t kQuitQuestionY = 30;
    // Remake stacks Quit and Back at y 100 and 190 with a hidden button between; here Back follows the Quit
    // button after the shared gap, and the question ends a gap above Quit.
    inline constexpr std::int32_t kQuitYesY = 100;
    inline constexpr std::int32_t kQuitQuestionHeight = kQuitYesY - kQuitQuestionY - ui::kSidePageGap;
    inline constexpr std::int32_t kQuitBackY = kQuitYesY + ui::kSidePageButtonStep;

    // The Goals button sits after Settings, above the Quit gap; the goals page lists the local hand's goals
    // (deviations #57) as bevelled rows under a title and the Victory / Defeat headings (side-pages-layout.md
    // 1): at most kGoalSlots rows fit, the last one then reads "+N more".
    inline constexpr std::int32_t kGoalSlots = 8;
    inline constexpr std::int32_t kGoalRowHeight = 34;
    inline constexpr std::int32_t kGoalRowStep = kGoalRowHeight + 2;
    inline constexpr std::int32_t kGoalHeadingStep = ui::kSidePageLabelHeight + 2;
    inline constexpr std::int32_t kGoalTitleStep = ui::kSidePageLabelHeight + ui::kSidePageGap;
    inline constexpr std::int32_t kGoalIndent = 8;
    inline constexpr std::int32_t kGoalProgressWidth = 48;

    // The mission message stack and window (e3-map.md Part 1, Remake's KM_InterfaceGamePlay): 30 x 48 icons
    // stacked up from the window's bottom right of the panel, at most kMessageIcons drawn; the window is a
    // 600 x 190 panel at the bottom holding the scroll (GUI 409, drawn at its own size), the wrapped text,
    // Delete and the close image (GUI 52).
    inline constexpr std::int32_t kMessageIcons = 33;
    inline constexpr std::int32_t kMessageIconSprite = 491; // a script text message
    inline constexpr std::int32_t kMessageIconWidth = 30;
    inline constexpr std::int32_t kMessageIconHeight = 48;
    inline constexpr std::int32_t kMessageWindowWidth = 600;
    inline constexpr std::int32_t kMessageWindowHeight = 190;
    inline constexpr std::int32_t kMessageScrollSprite = 409;
    inline constexpr std::int32_t kMessageScrollHeight = 500;
    inline constexpr ui::Box kMessageTextBox{47, 58, 432, 112};
    inline constexpr ui::Box kMessageDeleteBox{490, 74, 100, 24}; // Go to is never shown, so Delete moves up
    inline constexpr ui::Box kMessageCloseBox{524, 24, 32, 32};
    inline constexpr std::int32_t kMessageCloseSprite = 52;
    inline constexpr std::uint32_t kMessageDeleteText = 168;
    inline constexpr std::uint32_t kMessageDeleteHintText = 169;
    inline constexpr std::uint32_t kMessageCloseHintText = 173;
    inline constexpr float kMessageOpenLift = 0.4F; // the open message's icon, Remake's Highlight

    // A click on the message stack or window, in the order they happened. `slot` is the icon's (0 the
    // bottom one); Close and Delete act on the open message.
    struct MessageAction {
        enum class Kind : std::uint8_t { Open, Remove, Close, Delete };
        Kind kind = Kind::Open;
        std::size_t slot = 0;
    };

    // The message log (Remake's Panel_MessageLog, B-039b): its icon (GUI 495) sits lowest in the message
    // column, the panel is a 600 x 247 window holding the scroll, the close image and up to kNoticeRows
    // rows of an icon (GUI 588 for a group, 587 otherwise) and a game text, 20 px apart. Colours are ABGR:
    // gold unread, dark gold read, each with a lighter hover.
    inline constexpr std::int32_t kNoticeRows = 8;
    inline constexpr std::int32_t kNoticeIconSprite = 495;
    inline constexpr std::int32_t kNoticeRowSprite = 588;
    inline constexpr std::int32_t kNoticeHouseRowSprite = 587;
    inline constexpr std::int32_t kNoticeWindowHeight = 247;
    inline constexpr std::int32_t kNoticeRowHeight = 20;
    inline constexpr ui::Box kNoticeListBox{45, 60, 510, 162};
    inline constexpr std::int32_t kNoticeIconX = 4;  // the row icon's inset in the list
    inline constexpr std::int32_t kNoticeTextX = 29; // the text's inset: the icon column's 25 plus the inset
    inline constexpr std::uint32_t kNoticeHungryText = 180;
    inline constexpr std::uint32_t kNoticeOrderDoneText = 829;
    inline constexpr std::uint32_t kNoticeHandWonText = 1024; // "%s has won!"
    inline constexpr std::uint32_t kNoticeHandLostText = 606; // "%s was defeated!"
    // Remake TX_NET_HAS_QUIT: a player left the match; leaving never defeats the hand.
    inline constexpr std::uint32_t kNoticeHandQuitText = 740; // "%s has quit"
    // The return-to-lobby vote: the notice rows and the Menu page's button with its hint.
    inline constexpr std::uint32_t kNoticeVoteText =
        796; // "%s voted to return to the lobby (need %s more votes)"
    inline constexpr std::uint32_t kNoticeVoteHintText = 797;
    inline constexpr std::uint32_t kNoticeVoteButtonText = 798; // "Vote Go to Lobby"
    inline constexpr std::uint32_t kNoticeVotePassedText =
        799; // "%s voted to return to the lobby (vote passed)"
    inline constexpr std::uint32_t kNoticeVoteFailedText = 800;
    inline constexpr std::uint32_t kNoticeIconHintText = 354;
    inline constexpr std::uint32_t kNoticeUnreadColor = 0xFF00B0FFU;
    inline constexpr std::uint32_t kNoticeUnreadHoverColor = 0xFF4AC7FFU;
    inline constexpr std::uint32_t kNoticeReadColor = 0xFF0080B0U;

    // One message log row: its game text, whether it names a group (else a house) and whether it was read.
    struct NoticeRow {
        std::uint32_t text = 0;
        bool group = false;
        bool read = false;
    };

    // A click on the message log, in the order they happened. `row` is the list position (0 the oldest
    // shown) for Select and Read.
    struct NoticeAction {
        enum class Kind : std::uint8_t { Toggle, Close, Select, Read };
        Kind kind = Kind::Toggle;
        std::size_t row = 0;
    };

    // What the player did with the match chat: clicked its icon or its close image, or entered a post
    // (`mode`, `target` the whispered lobby row or -1, `text`).
    struct ChatAction {
        enum class Kind : std::uint8_t { Toggle, Close, Post };
        Kind kind = Kind::Toggle;
        menu::ChatMode mode = menu::ChatMode::All;
        int target = -1;
        std::string text;
    };

    enum class MenuPage : std::uint8_t { None, Menu, Quit, Goals, Load, Save };
    // What the player confirmed on a menu page, or asked for with the statistics page's button, once.
    enum class MenuChoice : std::uint8_t { None, Quit, Statistics, ReturnToEditor };

    // The settings form a menu page opens, the same in a match and the editor: a dim over the screen and on
    // it the parchment with the game options and their Close button. It starts closed.
    class SettingsWindow {
    public:
        // Adds its controls to `tree`, above what is there, so make it after everything it covers.
        // `settings` must outlive the window; every change lands in it at once.
        SettingsWindow(ui::UiTree& tree, const data::LocalizedTexts& texts, data::Settings& settings);

        void open() noexcept { m_open = true; }
        // False when it was not open.
        bool close() noexcept { return std::exchange(m_open, false); }
        [[nodiscard]] bool isOpen() const noexcept { return m_open; }

        // Applies one frame's changes; true when the Close button closed the form.
        [[nodiscard]] bool update(const ui::UiUpdate& update) {
            return m_open && m_options->update(update) && close();
        }

        // Shows the form centred in a window `width` x `height` as the modal while it is open, and hides it
        // otherwise; call every frame.
        void place(ui::UiTree& tree, std::int32_t width, std::int32_t height);

    private:
        ui::ControlId m_root = ui::kNoControl;
        ui::ControlId m_form = ui::kNoControl;  // the parchment
        ui::ControlId m_items = ui::kNoControl; // the content area on it
        std::optional<menu::GameOptionsPage> m_options;
        bool m_open = false;
    };

    // The side panel as a widget tree: the background layers, the four tabs and the group page (ADR-0010
    // points 4, 6 and 8). Window-free and GL-free; GameUi draws it.
    class PanelUi {
    public:
        // `assets` as ui::UiTree takes them; the hints and the page's texts come from `texts`.
        PanelUi(ui::UiAssets assets, data::LocalizedTexts texts);

        // Moves the layers, the tabs and the page for a window `windowHeight` pixels tall; cheap when it is
        // unchanged.
        void relayout(std::int32_t windowHeight);

        // The UI scale of the frame in percent: the pointer reaches the tree mapped by it, and the panel's
        // capture test uses its on-screen width. Every size here is logical (framebuffer * 100 / scale).
        void setScale(int scale) noexcept {
            m_scale = scale;
            m_tree.setPointerScale(scale);
        }

        // Shows the group page for `model`, or hides it for none; `seconds` is the real frame time that
        // turns the flag. Call before update(), so the buttons' state is the one the mouse is tested
        // against.
        void showGroup(const std::optional<ui::GroupPanelModel>& model, float seconds);

        // Ends the hold of a button that repeats. Call when the page starts showing another house.
        void cancelHeldRepeat() noexcept { m_tree.cancelHeldRepeat(); }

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

        // The speed indicator: the clock, the speed label and the game time, shown while `speed` is not
        // `quietSpeed` (the speed the match started at). `realNs` is a monotonic real-time clock (not scaled
        // by the speed) that turns the clock and paces the time label.
        void showSpeed(int speed, int quietSpeed, std::int64_t tickCount, std::int64_t realNs);

        // Shows the overlay of `state` and hides the other two, so one dim and one banner are ever on screen.
        // Pause: `pauseBlocking` dims the window and takes the pointer from everything below it, without it
        // the label only floats over the live game. Waiting: the headline and a Quit button that asks first;
        // it blocks the pointer, message icons included. Hold: the popup for a won (true) or lost (false)
        // match, which is the modal. `won` matters only for Hold. `width` and `height` are the window's;
        // the overlays are fitted to them. `wait` matters only for Waiting: the names go after the headline,
        // the countdown line takes the place of the Quit question while that is not up. Desync: the match is
        // frozen for good; `desync` is its message, under a single Quit button that quits at once; it blocks
        // the pointer, message icons included.
        void showHalt(HaltState state, bool pauseBlocking, bool won, std::int32_t width, std::int32_t height,
                      const WaitInfo& wait = {}, std::string_view desync = {});

        // The popup button clicked since the last call, once. update() records it, so a frozen frame that
        // drops the page's other results still delivers it.
        [[nodiscard]] HoldChoice takeHoldChoice() noexcept {
            const HoldChoice choice = m_holdChoice;
            m_holdChoice = HoldChoice::None;
            return choice;
        }

        // Shows the results screen for `kind` and makes it the modal, or hides it for none. The header adds
        // the map name set by setMatchInfo; Restart shows only for a lost or canceled match when
        // `restartable`. The rows show `stats` of the local hand and the game time of setMatchInfo.
        void showResults(std::optional<ResultsKind> kind, bool restartable, const sim::HandStats& stats,
                         const ResultsCharts& charts, std::int32_t width, std::int32_t height);

        // Whether the next showResults belongs to a campaign mission, which adds the Continue button.
        void setCampaignResults(bool campaign) noexcept { m_campaignResults = campaign; }

        // Whether the next showResults belongs to a match started from the lobby, whose Back returns there.
        void setLobbyResults(bool lobby) noexcept { m_lobbyResults = lobby; }

        // Whether the match was started from the map editor: adds "Return to MapEd" to the quit page and,
        // once the match has ended, to the results screen.
        void setEditorMatch(bool editorMatch);

        // The results button clicked since the last call, once.
        [[nodiscard]] ResultsChoice takeResultsChoice() noexcept {
            const ResultsChoice choice = m_resultsChoice;
            m_resultsChoice = ResultsChoice::None;
            return choice;
        }

        // The map name and game time the menu page shows; the rows follow while the page is shown, so the
        // time runs live (Remake refreshes only on page show).
        void setMatchInfo(const std::string& mapName, std::int64_t tickCount);

        // The rows the goals page shows (describeGoals) and the title (the decided banner, else "Goals");
        // called every frame, assigns only what changed.
        void setGoalRows(const std::vector<GoalRow>& rows, const std::string& banner);

        // The message stack: `count` icons (at most kMessageIcons drawn), the window open on slot `open` with
        // `text`, in a window `height` logical pixels tall; called every frame, before update().
        // `lowestCell` is the cell the first icon takes: 1 while the log icon sits below the stack.
        void showMessages(std::size_t count, std::optional<std::size_t> open, const std::string& text,
                          std::int32_t height, std::int32_t lowestCell = 0);

        // The message clicks since the last call, once, in order.
        [[nodiscard]] std::vector<MessageAction> takeMessageActions() {
            return std::exchange(m_messageActions, {});
        }

        // The message log: its icon shows once `rows` (oldest first, at most kNoticeRows) is not empty, lit
        // while `flash`; the panel shows while `open`. Called every frame, before update().
        void showNoticeLog(std::span<const NoticeRow> rows, bool open, bool flash, std::int32_t height);

        // The message log clicks since the last call, once, in order.
        [[nodiscard]] std::vector<NoticeAction> takeNoticeActions() {
            return std::exchange(m_noticeActions, {});
        }

        // The match chat: the log it shows and posts to, which must outlive the panel or the next call. Chat
        // widgets show nothing until it is set.
        void setChatLog(menu::ChatLog& log);

        // The chat's icon and panel, for the room's `players` as this player sees them (null: no chat in this
        // match, no icon). `open` shows the panel; `unread` is the count of lines that arrived while it was
        // closed, drawn blinking while `blink`. The icon is the lowest of the stack, so the message icons and
        // the log icon sit one cell higher while it shows, so call it before showMessages(). `height` is the
        // window's logical height. Called every frame, before update().
        void showChat(const menu::LobbyPlayers* players, bool open, int unread, bool blink,
                      std::int32_t height);

        // Puts the keyboard focus in the chat's edit; for the frame the panel opens.
        void focusChat();

        // The chat clicks and posts since the last call, once, in order.
        [[nodiscard]] std::vector<ChatAction> takeChatActions() { return std::exchange(m_chatActions, {}); }

        // Closes an open menu page whole; false when none was open.
        bool closeMenuPage();
        // One level back (Esc): a sub-page returns to the menu root, the root closes; false when none was
        // open.
        bool backMenuPage();

        // Where the Save and Load pages list files, with the running game's rules fingerprint.
        void setSaveSource(std::filesystem::path savesDir, std::optional<std::uint64_t> fingerprint) {
            m_savesDir = std::move(savesDir);
            m_fingerprint = fingerprint;
        }

        // The name the last save of this match went under (or the save it was loaded from); the Save page
        // presets it, else the map name.
        void setLastSaveName(std::string name) { m_lastSaveName = std::move(name); }

        // Builds the settings form over `settings` (the shell's, which must outlive the panel) and enables
        // the menu's Settings button. The form is the Options page without the language rows: a language
        // switch rebuilds the UI, which a running match cannot take. Every change lands in `settings` at
        // once.
        void attachSettings(data::Settings& settings);

        // Shows the form centred in a window `width` x `height` as the modal while it is open; call every
        // frame, after showHold.
        void showSettings(std::int32_t width, std::int32_t height);

        // The form was closed (its Back or Esc) since the last call, once; the shell writes the settings.
        [[nodiscard]] bool takeSettingsClosed() noexcept { return std::exchange(m_settingsClosed, false); }

        // Whether the Menu page's Save button works: a match with no save template cannot be saved.
        void setSaveAvailable(bool available) { m_tree.control(m_menuSave).enabled = available; }
        // Whether the Menu page can open Load. Network matches can only load from a lobby.
        void setLoadAvailable(bool available) { m_tree.control(m_menuLoad).enabled = available; }
        // Turns the Menu page's Load button into the return-to-lobby vote button (text 798, hint 797), for a
        // network match. Its click is read with takeVoteRequest(); `enabled` greys it after the own vote.
        void setReturnVoteButton(bool enabled);
        // The vote button was clicked since the last call, once.
        [[nodiscard]] bool takeVoteRequest() noexcept { return std::exchange(m_voteRequested, false); }

        // The Save field or a chat text control has keyboard focus, so game hotkeys are suspended.
        [[nodiscard]] bool textFocus() const noexcept {
            return m_menuPage == MenuPage::Save ||
                   (m_chat && (m_chat->editFocused(m_tree) || m_chat->memoFocused(m_tree)));
        }
        // Whether a list with the keyboard focus is shown (the Load page's): its arrow and page keys then
        // belong to it, and the camera must not scroll or zoom with them.
        [[nodiscard]] bool listFocus() const noexcept { return m_menuPage == MenuPage::Load; }
        // Supplies this frame's keys to the focused Save or chat control; call before update().
        void updateText(const platform::Input& input);

        // The name the Save page asked to save under since the last call, once; none when not asked. The
        // caller saves and then closes the page.
        [[nodiscard]] std::optional<std::string> takeSaveRequest() noexcept {
            return std::exchange(m_saveRequest, std::nullopt);
        }

        // The save the Load page asked for since the last call, once; empty when none.
        [[nodiscard]] std::filesystem::path takeLoadRequest() noexcept {
            return std::exchange(m_loadRequest, {});
        }

        // The Quit page's Yes since the last call, once.
        [[nodiscard]] MenuChoice takeMenuChoice() noexcept {
            const MenuChoice choice = m_menuChoice;
            m_menuChoice = MenuChoice::None;
            return choice;
        }

        // The waiting overlay's Drop question answered with Yes since the last call, once.
        [[nodiscard]] bool takeDropRequest() noexcept { return std::exchange(m_dropRequested, false); }

        // Shows or hides the Quit page's question as a popup over everything else, the pointer blocked,
        // for a close request: the page under it is left as it was. `width` and `height` are the window's.
        // Call every frame, after the other popups.
        void showCloseQuestion(bool shown, std::int32_t width, std::int32_t height);
        // The popup's answer since the last call, once: true to quit, false to go back.
        [[nodiscard]] std::optional<bool> takeCloseAnswer() noexcept {
            return std::exchange(m_closeAnswer, std::nullopt);
        }

        // The track name on the menu page; blank shows "-" (no music), as Remake does.
        void setTrackTitle(const std::string& title);
        // The track buttons since the last call, once: +1 next, -1 previous, 0 none.
        [[nodiscard]] int takeTrackStep() noexcept { return std::exchange(m_trackStep, 0); }

        // `armyKeys` is false while a direction choice is going on: the page's shortcuts then do nothing and
        // the hint bar stays empty (the hover highlight stays).
        [[nodiscard]] PanelUpdate update(const platform::Input& input, bool armyKeys = true);

        // Tree order, hint bar last.
        void draw(render::UiDrawList& list, std::int32_t windowHeight) const {
            m_tree.draw(list, windowHeight);
        }

        // The minimap view rectangle's edge rectangles in logical pixels relative to the minimap's corner,
        // drawn over its image until the next call. The minimap is a widget created after the sidebar images,
        // so the settings dim and the results wall, created later, draw over it and a modal blocks its input.
        void setMinimapEdges(std::vector<ui::Box> edges) {
            m_tree.setMinimapEdges(m_minimap, std::move(edges));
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
        [[nodiscard]] bool updateChatResize(const platform::Input& input);

        // Presses the tab of the open page and shows the menu's sub-panel.
        void applyChrome();
        [[nodiscard]] std::int32_t activeTab() const;
        void openMenuPage(MenuPage page);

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
        // The menu pages are made before the overlay and the popup, so those draw over them.
        ui::ControlId m_menuRoot = ui::kNoControl;
        ui::ControlId m_quitRoot = ui::kNoControl;
        ui::ControlId m_quitYes = ui::kNoControl;
        ui::ControlId m_quitBack = ui::kNoControl;
        ui::ControlId m_quitToEditor = ui::kNoControl;
        ui::ControlId m_menuQuit = ui::kNoControl;
        ui::ControlId m_menuLoad = ui::kNoControl;
        ui::ControlId m_loadRoot = ui::kNoControl;
        menu::LoadSidebar m_loadPage;
        ui::ControlId m_menuSave = ui::kNoControl;
        ui::ControlId m_menuSettings = ui::kNoControl;
        std::optional<SettingsWindow> m_settingsWindow; // made after the popups, so it draws over them
        bool m_settingsClosed = false;
        ui::ControlId m_saveRoot = ui::kNoControl;
        menu::SavePage m_savePage;
        std::optional<std::string> m_saveRequest;
        std::filesystem::path m_savesDir;
        std::optional<std::uint64_t> m_fingerprint;
        std::filesystem::path m_loadRequest;
        ui::ControlId m_goalsRoot = ui::kNoControl;
        struct GoalSlot {
            ui::ControlId bevel = ui::kNoControl;
            ui::ControlId text = ui::kNoControl;
            ui::ControlId progress = ui::kNoControl;
        };
        ui::ControlId m_goalTitle = ui::kNoControl;
        std::array<ui::ControlId, 2> m_goalHeadings{}; // Victory, Defeat
        std::array<GoalSlot, kGoalSlots> m_goalSlots{};
        ui::ControlId m_menuTime = ui::kNoControl;
        ui::ControlId m_menuMap = ui::kNoControl;
        MenuPage m_menuPage = MenuPage::None;
        MenuChoice m_menuChoice = MenuChoice::None;
        bool m_voteButton = false;    // the Load button is the return vote's
        bool m_voteRequested = false; // the vote button was clicked, not yet taken
        ui::ControlId m_trackTitle = ui::kNoControl;
        ui::ControlId m_trackPrevious = ui::kNoControl;
        ui::ControlId m_trackNext = ui::kNoControl;
        int m_trackStep = 0;
        std::string m_mapName;
        std::string m_lastSaveName;
        std::int64_t m_tickCount = 0;
        bool m_buildShown = false;
        // Made before the pause overlay and the popups, so those draw over them.
        std::array<ui::ControlId, kMessageIcons> m_messageIcons{};
        ui::ControlId m_messageRoot = ui::kNoControl;
        ui::ControlId m_messageText = ui::kNoControl;
        ui::ControlId m_messageDelete = ui::kNoControl;
        ui::ControlId m_messageClose = ui::kNoControl;
        std::vector<MessageAction> m_messageActions;
        ui::ControlId m_noticeIcon = ui::kNoControl;
        ui::ControlId m_noticeRoot = ui::kNoControl;
        ui::ControlId m_noticeClose = ui::kNoControl;
        std::array<ui::ControlId, kNoticeRows> m_noticeRowIcons{};
        std::array<ui::ControlId, kNoticeRows> m_noticeRowTexts{};
        std::vector<NoticeAction> m_noticeActions;
        // The match chat, made after the wait overlay so that it draws over it and players can chat while
        // the match waits.
        std::optional<menu::ChatPanel> m_chat;
        ui::ControlId m_chatIcon = ui::kNoControl;
        ui::ControlId m_chatUnread = ui::kNoControl;
        ui::ControlId m_chatRoot = ui::kNoControl;
        ui::ControlId m_chatResize = ui::kNoControl;
        ui::ControlId m_chatToggle = ui::kNoControl;
        ui::ControlId m_chatClose = ui::kNoControl;
        struct ChatResizeDrag {
            int height;
            int pointerY;
        };
        std::optional<ChatResizeDrag> m_chatResizeDrag;
        menu::ChatLog* m_chatLog = nullptr;
        const menu::LobbyPlayers* m_chatPlayers = nullptr;
        bool m_chatShown = false; // the icon shows, so the message stack sits one cell higher
        bool m_chatFocusedNow =
            false; // focusChat() ran since the last update(): its Enter only opened the chat
        bool m_chatOpenShown = false;       // the panel was visible on the last showChat()
        std::uint64_t m_chatAddedShown = 0; // the log's addedCount() the memo shows
        int m_chatUnreadShown = -1;
        std::optional<platform::Input> m_chatInput; // the frame's keys for the chat text control
        std::vector<ChatAction> m_chatActions;
        ui::HaltOverlay m_pause;
        ui::HaltOverlay m_hold; // made after the pause, so it draws over it
        HoldChoice m_holdChoice = HoldChoice::None;
        ui::HaltOverlay m_wait;
        ui::HaltOverlay m_desync;
        bool m_waitConfirming = false; // a question is up instead of the Quit and Drop buttons
        bool m_waitDropping = false;   // the question up is the Drop one, not the Quit one
        bool m_dropRequested = false;
        std::optional<ui::HaltOverlay> m_close; // made when first asked, so it draws over everything
        std::optional<bool> m_closeAnswer;
        ui::ControlId m_resultsRoot = ui::kNoControl; // after the popup: it draws over it
        ui::ControlId m_resultsWall = ui::kNoControl;
        ui::ControlId m_resultsBackground = ui::kNoControl;
        ui::ControlId m_resultsDim = ui::kNoControl;
        ui::ControlId m_resultsLayout = ui::kNoControl; // the 1024 x 768 area the rows are placed in
        ui::ControlId m_resultsHeader = ui::kNoControl;
        std::array<ui::ControlId, kResultsRowCount> m_resultsValues{}; // the right-aligned numbers, then time
        ui::ControlId m_resultsTimeLabel =
            ui::kNoControl; // the time row's label: its text depends on the kind
        ui::ControlId m_resultsRestart = ui::kNoControl;
        ui::ControlId m_resultsBack = ui::kNoControl;
        ui::ControlId m_resultsContinue = ui::kNoControl;
        ui::ControlId m_resultsToEditor = ui::kNoControl; // in Continue's place, which no editor match has
        bool m_editorMatch = false;
        bool m_campaignResults = false;
        bool m_lobbyResults = false;
        ResultsChoice m_resultsChoice = ResultsChoice::None;
        std::array<ui::ControlId, kChartTabCount> m_chartTabs{};
        ui::ControlId m_chart = ui::kNoControl;
        std::int32_t m_chartTab = 0; // opens on Army
        // The legend toggles of the tabs not shown, kept until the results screen closes; those of the shown
        // tab are in the chart's own state.
        std::array<std::vector<bool>, kChartTabCount> m_chartHidden;
        std::int32_t m_chartHiddenTab = 0; // the tab whose toggles the chart's state holds
        std::optional<ui::GroupPanelModel> m_group;
        bool m_houseShown = false; // the house page is up
        float m_flagClock = 0.0F;  // seconds since the last flag frame
        std::int32_t m_flagFrame = 0;
        ui::ControlId m_swords = ui::kNoControl;
        ui::ControlId m_bottom = ui::kNoControl;
        ui::ControlId m_minimap = ui::kNoControl;
        ui::ControlId m_speedClock = ui::kNoControl;
        ui::ControlId m_speedLabel = ui::kNoControl;
        ui::ControlId m_timeLabel = ui::kNoControl;
        std::int64_t m_timeStep = -1; // real-time step of the last game-time text, -1 for none
        int m_shownSpeed = 0;
        ui::ControlId m_tabRow = ui::kNoControl;
        std::array<ui::ControlId, kTabCount> m_tabs{};
        std::int32_t m_height = -1;
        int m_scale = 100;
        MinimapDrag m_minimapDrag;
    };

}
