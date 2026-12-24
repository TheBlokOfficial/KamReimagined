#include "join_text.hpp"
#include "panel_backdrop.hpp"
#include "quit_page.hpp"

#include <kr/game/game_speed.hpp>
#include <kr/game/goal_text.hpp>
#include <kr/game/panel_ui.hpp>
#include <kr/menu/main_page.hpp>
#include <kr/menu/save_name.hpp>

#include <algorithm>
#include <cmath>
#include <ranges>
#include <utility>

namespace kr::game {

    namespace {

        constexpr std::uint32_t kWaitReconnectingText = 611;

        constexpr std::int32_t kChatIconSprite = 494;
        constexpr std::int32_t kChatToggleSprite = 663;
        constexpr std::int32_t kChatMinHeight = 190;
        constexpr std::int32_t kChatMaxHeight = 390;
        constexpr std::uint32_t kChatHintText = 340;
        constexpr std::uint32_t kChatToggleHintText = 1245;
        constexpr std::int32_t kChatUnreadY = 30; // the label's top above the window's bottom edge
        constexpr std::int32_t kChatUnreadHeight = 36;
        constexpr std::uint32_t kChatUnreadColor = 0xFF0000FF; // ABGR red
        constexpr ui::Box kChatResizeBox{45, 36, 470, 10};
        constexpr ui::Box kChatToggleBox{563, 153, 24, 22};
        constexpr ui::Box kChatCloseBox{520, 18, 32, 32};
        constexpr menu::ChatPanel::Placement kChatPlacement{.left = 45,
                                                            .width = 515,
                                                            .postY = 154,
                                                            .postHeight = 20,
                                                            .menuWidth = 120,
                                                            .memoTop = 50,
                                                            .memoHeight = 101};

    }

    PanelUi::PanelUi(ui::UiAssets assets, data::LocalizedTexts texts)
        : m_tree(std::move(assets)), m_texts(std::move(texts)) {
        const PanelBackdrop backdrop = addPanelBackdrop(m_tree);
        m_swords = backdrop.swords;
        m_bottom = backdrop.bottom;
        m_minimap = backdrop.minimap;
        // Windowing the stone by screen position gives the tabs the same shade as the panel behind them.
        m_tabRow = m_tree.addPanel(tabRowBox(0));
        m_tree.control(m_tabRow).screenStone = true;
        for (std::int32_t i = 0; i < kTabCount; ++i) {
            const ui::ControlId tab = m_tree.addButton(tabInRow(i), m_tree.gui(kTabIconSprite + i), m_tabRow);
            m_tree.control(tab).hint = m_texts.text(static_cast<std::uint32_t>(kTabHintText + i));
            m_tabs[static_cast<std::size_t>(i)] = tab;
        }
        m_speedClock = m_tree.addImage({kSpeedClockX, kSpeedClockY, kSpeedClockWidth, kSpeedClockHeight},
                                       m_tree.gui(kSpeedClockFirstSprite));
        const auto addCentered = [this](std::int32_t y, ui::FontId font) {
            return m_tree.addLabel(
                {kSpeedLabelCenterX - kSpeedLabelWidth / 2, y, kSpeedLabelWidth, kSpeedLabelHeight}, {}, font,
                ui::kNoControl, ui::TextAlign::Center);
        };
        m_speedLabel = addCentered(kSpeedLabelY, ui::FontId::Metal);
        m_timeLabel = addCentered(kGameTimeLabelY, ui::FontId::Outline);
        for (const ui::ControlId id : {m_speedClock, m_speedLabel, m_timeLabel}) {
            m_tree.control(id).visible = false; // shown from x3 up
        }
        m_army = ui::ArmyPanel(m_tree, m_texts); // above the background, so created after it
        m_house = ui::HousePanel(m_tree);
        m_build = ui::BuildPanel(m_tree);
        m_stats = ui::StatsPanel(m_tree);
        m_ratios = ui::RatiosPanel(m_tree);
        m_tree.control(m_stats.showButton()).hint = m_texts.text(kStatsShowHintText);
        // The menu page and the quit page: sub-panels under the tab row, shown one at a time.
        m_menuRoot = m_tree.addPanel({});
        m_quitRoot = m_tree.addPanel({});
        const auto addButton = [this](ui::ControlId parent, std::int32_t y, std::uint32_t text,
                                      bool enabled) {
            const ui::ControlId id =
                m_tree.addGameButton({0, y, kMenuPageWidth, kMenuButtonHeight}, m_texts.text(text), parent);
            m_tree.control(id).enabled = enabled;
            return id;
        };
        const auto addLine = [this](ui::ControlId parent, std::int32_t y, ui::FontId font, std::string text) {
            return m_tree.addLabel({0, y, kMenuPageWidth, kMenuLabelHeight}, std::move(text), font, parent,
                                   ui::TextAlign::Center);
        };
        m_menuLoad = addButton(m_menuRoot, kMenuLoadY, kMenuLoadText, true);
        m_loadRoot = m_tree.addPanel({});
        m_loadPage = menu::LoadSidebar(m_tree, m_loadRoot, m_texts);
        m_menuSave = addButton(m_menuRoot, kMenuSaveY, kMenuSaveText, true);
        m_saveRoot = m_tree.addPanel({});
        m_savePage = menu::SavePage(m_tree, m_saveRoot, m_texts);
        for (const ui::ControlId root : {m_menuRoot, m_quitRoot, m_loadRoot, m_saveRoot}) {
            m_tree.control(root).screenStone = true;
        }
        m_menuSettings =
            addButton(m_menuRoot, kMenuSettingsY, kMenuSettingsText, false); // attachSettings enables
        m_menuQuit = addButton(m_menuRoot, kMenuQuitY, kMenuQuitText, true);
        m_goalsRoot = m_tree.addPanel({});
        // Positions and texts are set by setGoalRows; the slots start hidden.
        m_goalTitle = m_tree.addLabel({0, ui::kSidePageTop, kMenuPageWidth, ui::kSidePageLabelHeight},
                                      m_texts.text(kGoalsText), ui::FontId::Outline, m_goalsRoot,
                                      ui::TextAlign::Center);
        for (ui::ControlId& heading : m_goalHeadings) {
            heading = m_tree.addLabel({0, 0, kMenuPageWidth, ui::kSidePageLabelHeight}, {},
                                      ui::FontId::Outline, m_goalsRoot);
            m_tree.control(heading).visible = false;
        }
        for (GoalSlot& slot : m_goalSlots) {
            slot.bevel = m_tree.addBevel({}, m_goalsRoot);
            slot.text = m_tree.addLabel({}, {}, ui::FontId::Grey, m_goalsRoot);
            slot.progress = m_tree.addLabel({}, {}, ui::FontId::Grey, m_goalsRoot, ui::TextAlign::Right);
            m_tree.control(slot.text).wrap = true;
            for (const ui::ControlId id : {slot.bevel, slot.text, slot.progress}) {
                m_tree.control(id).visible = false;
            }
        }
        addLine(m_menuRoot, kMenuTimeLabelY, ui::FontId::Outline, m_texts.text(kMenuGameTimeText));
        m_menuTime = addLine(m_menuRoot, kMenuTimeValueY, ui::FontId::Grey, {});
        addLine(m_menuRoot, kMenuMapLabelY, ui::FontId::Outline, m_texts.text(kMenuMapText));
        m_menuMap = addLine(m_menuRoot, kMenuMapValueY, ui::FontId::Grey, {});
        // The music player: title, then the track name between the stone arrows.
        addLine(m_menuRoot, kMenuTrackY, ui::FontId::Outline, m_texts.text(kMenuTrackText));
        m_trackTitle = m_tree.addLabel({kMenuTrackArrowWidth + 3, kMenuTrackRowY + 6,
                                        kMenuPageWidth - 2 * (kMenuTrackArrowWidth + 3), kMenuButtonHeight},
                                       "-", ui::FontId::Grey, m_menuRoot, ui::TextAlign::Center);
        m_tree.control(m_trackTitle).wrap = true;
        m_trackPrevious = m_tree.addGameButton({0, kMenuTrackRowY, kMenuTrackArrowWidth, kMenuButtonHeight},
                                               "<", m_menuRoot);
        m_trackNext = m_tree.addGameButton(
            {kMenuPageWidth - kMenuTrackArrowWidth, kMenuTrackRowY, kMenuTrackArrowWidth, kMenuButtonHeight},
            ">", m_menuRoot);
        m_tree.control(m_trackPrevious).hint = m_texts.text(kMenuTrackPreviousHintText);
        m_tree.control(m_trackNext).hint = m_texts.text(kMenuTrackNextHintText);
        const QuitPage quit = addQuitPage(m_tree, m_quitRoot, m_texts.text(kMenuQuestionText),
                                          m_texts.text(kMenuQuitText), m_texts.text(kMenuGoBackText));
        m_quitYes = quit.yes;
        m_quitBack = quit.back;
        m_quitToEditor =
            addButton(m_quitRoot, kQuitBackY + ui::kSidePageButtonStep, kReturnToEditorText, true);
        m_tree.control(m_quitToEditor).visible = false;
        applyChrome();
        // The message window and log panel, placed by showMessages and showNoticeLog. Default anchors (left,
        // top) draw the scroll at its own size from the panel's corner. The icons are created after both
        // panels so they draw and hit-test above them.
        m_messageRoot = m_tree.addPanel({});
        m_tree.control(m_messageRoot).visible = false;
        m_tree.addImage({0, 0, kMessageWindowWidth, kMessageScrollHeight}, m_tree.gui(kMessageScrollSprite),
                        m_messageRoot);
        m_messageText = m_tree.addLabel(kMessageTextBox, {}, ui::FontId::Antiqua, m_messageRoot);
        m_tree.control(m_messageText).wrap = true;
        m_messageDelete =
            m_tree.addGameButton(kMessageDeleteBox, m_texts.text(kMessageDeleteText), m_messageRoot);
        m_tree.control(m_messageDelete).font = ui::FontId::Antiqua;
        m_tree.control(m_messageDelete).hint = m_texts.text(kMessageDeleteHintText);
        m_messageClose = m_tree.addImage(kMessageCloseBox, m_tree.gui(kMessageCloseSprite), m_messageRoot);
        m_tree.control(m_messageClose).interactive = true;
        m_tree.control(m_messageClose).hint = m_texts.text(kMessageCloseHintText);
        // The message log panel. The rows are an icon image that takes the clicks (drawn at its own size from
        // its corner, the box spanning the row) under a text label.
        m_noticeRoot = m_tree.addPanel({});
        m_tree.control(m_noticeRoot).visible = false;
        m_tree.addImage({0, 0, kMessageWindowWidth, kMessageScrollHeight}, m_tree.gui(kMessageScrollSprite),
                        m_noticeRoot);
        m_noticeClose = m_tree.addImage(kMessageCloseBox, m_tree.gui(kMessageCloseSprite), m_noticeRoot);
        m_tree.control(m_noticeClose).interactive = true;
        m_tree.control(m_noticeClose).hint = m_texts.text(kMessageCloseHintText);
        for (std::int32_t row = 0; row < kNoticeRows; ++row) {
            const auto slot = static_cast<std::size_t>(row);
            const std::int32_t y = kNoticeListBox.y + kNoticeRowHeight * row;
            m_noticeRowIcons[slot] = m_tree.addImage({kNoticeListBox.x + kNoticeIconX, y + 1,
                                                      kNoticeListBox.width - kNoticeIconX, kNoticeRowHeight},
                                                     m_tree.gui(kNoticeRowSprite), m_noticeRoot);
            m_tree.control(m_noticeRowIcons[slot]).interactive = true;
            m_noticeRowTexts[slot] =
                m_tree.addLabel({kNoticeListBox.x + kNoticeTextX, y + 2,
                                 kNoticeListBox.width - kNoticeTextX - 4, kNoticeRowHeight},
                                {}, ui::FontId::Grey, m_noticeRoot);
            m_tree.control(m_noticeRowTexts[slot]).middle = true;
        }
        // The message stack: script icons, then the log icon; the icons sit on their cell's bottom.
        for (ui::ControlId& icon : m_messageIcons) {
            icon = m_tree.addImage({}, m_tree.gui(kMessageIconSprite));
            ui::Control& control = m_tree.control(icon);
            control.interactive = true;
            control.anchors = {true, false, false, true};
            control.visible = false;
        }
        m_noticeIcon = m_tree.addImage({}, m_tree.gui(kNoticeIconSprite));
        {
            ui::Control& icon = m_tree.control(m_noticeIcon);
            icon.interactive = true;
            icon.anchors = {true, false, false, true};
            icon.visible = false;
            icon.hint = m_texts.text(kNoticeIconHintText);
        }
        m_pause = ui::addHaltOverlay(m_tree, ui::FontId::Antiqua, 0);
        m_hold = ui::addHaltOverlay(m_tree, ui::FontId::Outline, 2);
        m_wait = ui::addHaltOverlay(m_tree, ui::FontId::Outline, 2);
        m_desync = ui::addHaltOverlay(m_tree, ui::FontId::Outline, 1);
        // Players can chat while a match is paused or waiting for the network.
        m_chatRoot = m_tree.addPanel({kPanelWidth, 0, kMessageWindowWidth, kChatMinHeight});
        m_tree.control(m_chatRoot).visible = false;
        m_tree.addImage({0, 0, kMessageWindowWidth, kMessageScrollHeight}, m_tree.gui(kMessageScrollSprite),
                        m_chatRoot);
        m_chatResize = m_tree.addGameButton(kChatResizeBox, {}, m_chatRoot);
        m_chat.emplace(m_tree, m_chatRoot, m_texts, kChatPlacement);
        m_chat->setExternal(true);
        m_chat->setTextActions(m_tree, false);
        m_chatToggle = m_tree.addFlatButton(kChatToggleBox, m_tree.gui(kChatToggleSprite), m_chatRoot);
        m_tree.control(m_chatToggle).hint = m_texts.text(kChatToggleHintText);
        m_chatClose = m_tree.addImage(kChatCloseBox, m_tree.gui(kMessageCloseSprite), m_chatRoot);
        m_tree.control(m_chatClose).interactive = true;
        m_tree.control(m_chatClose).hint = m_texts.text(kMessageCloseHintText);
        // The leaf stays visible and clickable where the parchment overlaps it.
        m_chatIcon = m_tree.addImage({}, m_tree.gui(kChatIconSprite));
        {
            ui::Control& icon = m_tree.control(m_chatIcon);
            icon.interactive = true;
            icon.anchors = {true, false, false, true};
            icon.visible = false;
            icon.hint = m_texts.text(kChatHintText);
        }
        m_chatUnread = m_tree.addLabel({}, {}, ui::FontId::Outline, ui::kNoControl, ui::TextAlign::Center);
        {
            ui::Control& unread = m_tree.control(m_chatUnread);
            unread.wrap = true;
            unread.textColor = kChatUnreadColor;
            unread.anchors = {true, false, false, true};
            unread.visible = false;
        }
        m_resultsRoot = m_tree.addPanel({});
        m_tree.control(m_resultsRoot).visible = false;
        m_resultsWall = m_tree.addImage({}, m_tree.guiMain(kResultsWallSprite), m_resultsRoot);
        m_tree.control(m_resultsWall).tileX = true;
        m_tree.control(m_resultsWall).tileY = true;
        m_resultsBackground = m_tree.addImage({}, m_tree.guiMain(kResultsBackgroundSprite), m_resultsRoot);
        m_tree.control(m_resultsBackground).anchors = {false, false, false, false}; // its own size, centred
        m_resultsDim = m_tree.addBevel({}, m_resultsRoot);
        m_tree.control(m_resultsDim).backAlpha = kResultsDimAlpha;
        m_tree.control(m_resultsDim).edgeAlpha = 0.0F;
        m_resultsLayout = m_tree.addPanel({}, m_resultsRoot);
        m_resultsHeader =
            m_tree.addLabel({kResultsHeaderX, kResultsHeaderY, kResultsHeaderWidth, kResultsHeaderHeight}, {},
                            ui::FontId::Metal, m_resultsLayout, ui::TextAlign::Center);
        const ui::ControlId backplate = m_tree.addImage(
            {kResultsRowsX - 10, kResultsRowsY - 10, kResultsBackplateWidth, kResultsBackplateHeight},
            m_tree.guiMain(kResultsBackplateSprite), m_resultsLayout);
        m_tree.control(backplate).anchors = {true, true, true, true};
        std::int32_t rowY = kResultsRowsY;
        for (std::int32_t row = 1; row <= kResultsRowCount; ++row) {
            rowY += 25 + (row == 4 || row == 7 || row == 8 ? 15 : 0) + (row == kResultsRowCount ? 45 : 0);
            const ui::ControlId label =
                m_tree.addLabel({kResultsRowsX + 20, rowY, kResultsRowLabelWidth, kResultsRowHeight},
                                m_texts.text(kResultsRowTexts[static_cast<std::size_t>(row - 1)]),
                                ui::FontId::Metal, m_resultsLayout);
            if (row == kResultsRowCount) {
                m_resultsTimeLabel = label;
            }
            m_resultsValues[static_cast<std::size_t>(row - 1)] = m_tree.addLabel(
                {kResultsRowsX + kResultsRowValueX, rowY, kResultsRowValueWidth, kResultsRowHeight}, {},
                ui::FontId::Metal, m_resultsLayout, ui::TextAlign::Right);
        }
        for (std::int32_t tab = 0; tab < kChartTabCount; ++tab) {
            const std::int32_t x = kChartPanelX + tab * (kChartTabWidth + kChartTabGap);
            m_chartTabs[static_cast<std::size_t>(tab)] = m_tree.addFlatButton(
                {x, kChartPanelY, kChartTabWidth, kChartTabHeight},
                m_tree.gui(kChartTabIcons[static_cast<std::size_t>(tab)]), m_resultsLayout);
            m_tree.control(m_chartTabs[static_cast<std::size_t>(tab)]).hint =
                m_texts.text(kChartTitleText + static_cast<std::uint32_t>(tab));
        }
        m_chart = m_tree.addChart({kChartPanelX, kChartPanelY + kChartY, kChartWidth, kChartHeight},
                                  m_resultsLayout);
        m_resultsRestart =
            m_tree.addMenuButton({kResultsButtonX, kResultsRestartY, kResultsButtonWidth, kMenuButtonHeight},
                                 m_texts.text(kResultsRestartText), m_resultsLayout);
        m_resultsContinue =
            m_tree.addMenuButton({kResultsButtonX, kResultsContinueY, kResultsButtonWidth, kMenuButtonHeight},
                                 m_texts.text(kResultsContinueText), m_resultsLayout);
        m_resultsBack =
            m_tree.addMenuButton({kResultsButtonX, kResultsBackY, kResultsButtonWidth, kMenuButtonHeight},
                                 m_texts.text(kResultsBackText), m_resultsLayout);
        m_resultsToEditor =
            m_tree.addMenuButton({kResultsButtonX, kResultsContinueY, kResultsButtonWidth, kMenuButtonHeight},
                                 m_texts.text(kReturnToEditorText), m_resultsLayout);
        m_tree.control(m_resultsToEditor).visible = false;
        relayout(0);
    }

    namespace {

        ui::ChartLine makeLine(std::uint32_t color, std::string name, std::vector<std::uint32_t> values) {
            ui::ChartLine line;
            line.color = 0xFF000000U | static_cast<std::uint32_t>(color);
            line.name = std::move(name);
            line.values = std::move(values);
            return line;
        }
        std::uint32_t abgr(const data::Rgb8& rgb) {
            return static_cast<std::uint32_t>(rgb.r) | static_cast<std::uint32_t>(rgb.g) << 8 |
                   static_cast<std::uint32_t>(rgb.b) << 16;
        }

    }

    void PanelUi::setEditorMatch(bool editorMatch) {
        m_editorMatch = editorMatch;
        m_tree.control(m_quitToEditor).visible = editorMatch;
    }

    void PanelUi::showResults(std::optional<ResultsKind> kind, bool restartable, const sim::HandStats& stats,
                              const ResultsCharts& charts, std::int32_t width, std::int32_t height) {
        m_tree.control(m_resultsRoot).visible = kind.has_value();
        if (!kind) {
            m_chartTab = 0;
            m_chartHiddenTab = 0;
            m_chartHidden = {};
            m_tree.chart(m_chart).hidden.clear();
            if (m_tree.modal() == m_resultsRoot) {
                m_tree.clearModal();
            }
            return;
        }
        const ui::Box window = {0, 0, width, height};
        m_tree.control(m_resultsRoot).box = window;
        const ui::Box layout = {std::max((width - kResultsWidth) / 2, 0),
                                std::max((height - kResultsHeight) / 2, 0), kResultsWidth, kResultsHeight};
        m_tree.control(m_resultsLayout).box = layout;
        // The picture keeps its own proportions in the middle; the main menu's stone wall fills the rest,
        // tiled from the window centre like the menu does.
        m_tree.control(m_resultsBackground).box = layout;
        m_tree.control(m_resultsDim).box = layout;
        const ui::SpriteSize tile = m_tree.assets().spriteSize(m_tree.control(m_resultsWall).sprite);
        const std::int32_t startX =
            tile.width > 0 ? (width / 2 - tile.width / 2) % tile.width - tile.width : 0;
        const std::int32_t startY =
            tile.height > 0 ? (height / 2 - tile.height / 2) % tile.height - tile.height : 0;
        m_tree.control(m_resultsWall).box = {startX, startY, width - startX, height - startY};
        const bool playing = *kind == ResultsKind::Playing;
        const std::uint32_t headline = *kind == ResultsKind::Won    ? kResultsWonText
                                       : *kind == ResultsKind::Lost ? kResultsLostText
                                                                    : kResultsCanceledText;
        // No verdict is shown while the match goes on, so the header stays empty.
        m_tree.control(m_resultsHeader).text =
            playing ? std::string{}
                    : m_texts.text(headline) + (m_mapName.empty() ? std::string{} : " - " + m_mapName);
        m_tree.control(m_resultsTimeLabel).text =
            m_texts.text(playing ? kResultsMissionTimeText : kResultsRowTexts.back());
        m_tree.control(m_resultsBack).text = m_texts.text(playing          ? kResultsBackToGameText
                                                          : m_lobbyResults ? kResultsBackToLobbyText
                                                                           : kResultsBackText);
        // Citizens dismissed (row 2) stays 0: nothing dismisses citizens.
        const std::array<std::uint32_t, kResultsRowCount - 1> counts = {stats.citizensLost +
                                                                            stats.warriorsLost,
                                                                        0,
                                                                        stats.unitsKilled,
                                                                        stats.housesLost,
                                                                        stats.housesDestroyed,
                                                                        stats.housesBuilt,
                                                                        stats.citizensTrained,
                                                                        stats.warfareProduced,
                                                                        stats.warriorsEquipped};
        for (std::size_t row = 0; row < counts.size(); ++row) {
            m_tree.control(m_resultsValues[row]).text = std::to_string(counts[row]);
        }
        m_tree.control(m_resultsValues.back()).text = formatGameTime(m_tickCount);
        ui::Control& proceed = m_tree.control(m_resultsContinue);
        proceed.visible = m_campaignResults && !playing;
        proceed.text =
            m_texts.text(*kind == ResultsKind::Won ? kResultsContinueWonText : kResultsContinueText);
        m_tree.control(m_resultsRestart).visible = restartable && *kind != ResultsKind::Won && !playing;
        m_tree.control(m_resultsToEditor).visible = m_editorMatch && !playing;
        // Citizens, Houses and Resources need an economy: they are off in a fighting mission.
        if (charts.fight) {
            m_chartTab = 0;
        }
        for (std::int32_t tab = 0; tab < kChartTabCount; ++tab) {
            ui::Control& button = m_tree.control(m_chartTabs[static_cast<std::size_t>(tab)]);
            button.enabled = tab == 0 || !charts.fight;
            button.down = tab == m_chartTab;
        }
        ui::ChartState& chart = m_tree.chart(m_chart);
        if (m_chartHiddenTab != m_chartTab) {
            m_chartHidden[static_cast<std::size_t>(m_chartHiddenTab)] = std::move(chart.hidden);
            chart.hidden = m_chartHidden[static_cast<std::size_t>(m_chartTab)];
            m_chartHiddenTab = m_chartTab;
        }
        chart.lines.clear();
        chart.minSeconds = 0;
        chart.maxSeconds = static_cast<std::uint32_t>(m_tickCount / 10);
        // Each tab names what it plots; only Resources counts produced quantity.
        chart.yTitle = m_texts.text(m_chartTab == kChartTabCount - 1
                                        ? kChartAxisText
                                        : kChartTitleText + static_cast<std::uint32_t>(m_chartTab));
        chart.noData = m_texts.text(kChartNoDataText);
        if (charts.world != nullptr) {
            const sim::World& world = *charts.world;
            // Hands with no history had nothing placed at the start. The others' lines are the spoiler.
            for (std::uint8_t hand = 0; hand < sim::kMaxPlayers && m_chartTab < 3; ++hand) {
                const sim::HandChart& history = world.handChart(hand);
                if (history.size() == 0 || (hand != charts.localHand && !charts.showAI)) {
                    continue;
                }
                const std::vector<std::uint32_t>& series = m_chartTab == 0   ? history.army
                                                           : m_chartTab == 1 ? history.citizens
                                                                             : history.houses;
                chart.lines.push_back(makeLine(abgr(charts.colors[hand]),
                                               hand == charts.localHand
                                                   ? m_texts.text(kChartYouText)
                                                   : "Player " + std::to_string(hand + 1),
                                               series));
            }
            const sim::HandChart& mine = world.handChart(charts.localHand);
            for (std::size_t ware = 0; m_chartTab == 3 && ware < sim::kWareCount; ++ware) {
                std::vector<std::uint32_t> series;
                for (std::size_t at = ware; at < mine.wares.size(); at += sim::kWareCount) {
                    series.push_back(mine.wares[at]);
                }
                if (std::ranges::any_of(series, [](std::uint32_t v) { return v != 0; })) {
                    const data::WareDefinition& def = world.wares().types[ware];
                    chart.lines.push_back(
                        makeLine(abgr(def.color), m_texts.text(def.nameText), std::move(series)));
                }
            }
        }
        ui::trimChartToFirstVariation(chart);
        m_tree.setModal(m_resultsRoot);
    }

    void PanelUi::showMessages(std::size_t count, std::optional<std::size_t> open, const std::string& text,
                               std::int32_t height, std::int32_t lowestCell) {
        for (std::size_t i = 0; i < m_messageIcons.size(); ++i) {
            ui::Control& icon = m_tree.control(m_messageIcons[i]);
            const auto cell = static_cast<std::int32_t>(i) + lowestCell + (m_chatShown ? 1 : 0);
            icon.box = {kPanelWidth, height - kMessageIconHeight - kMessageIconHeight * cell,
                        kMessageIconWidth, kMessageIconHeight};
            icon.visible = i < count;
            icon.lightness = open == i ? kMessageOpenLift : 0.0F;
        }
        ui::Control& root = m_tree.control(m_messageRoot);
        root.box = {kPanelWidth, height - kMessageWindowHeight, kMessageWindowWidth, kMessageWindowHeight};
        root.visible = open.has_value();
        if (ui::Control& label = m_tree.control(m_messageText); label.text != text) {
            label.text = text;
        }
    }

    void PanelUi::setChatLog(menu::ChatLog& log) {
        m_chatLog = &log;
        m_chat->bind(log);
    }

    void PanelUi::showChat(const menu::LobbyPlayers* players, bool open, int unread, bool blink,
                           std::int32_t height) {
        m_chatPlayers = players;
        m_chatShown = players != nullptr;
        const bool visible = open && m_chatShown && m_chatLog != nullptr;
        ui::Control& icon = m_tree.control(m_chatIcon);
        icon.box = {kPanelWidth, height - kMessageIconHeight, kMessageIconWidth, kMessageIconHeight};
        icon.visible = m_chatShown;
        icon.lightness = open || unread > 0 ? kMessageOpenLift : 0.0F;
        ui::Control& label = m_tree.control(m_chatUnread);
        label.box = {kPanelWidth, height - kChatUnreadY, kMessageIconWidth, kChatUnreadHeight};
        label.visible = m_chatShown && !open && unread > 0 && blink;
        if (unread != m_chatUnreadShown) {
            m_chatUnreadShown = unread;
            label.text = std::to_string(unread);
        }
        ui::Control& root = m_tree.control(m_chatRoot);
        root.box.y = height - root.box.height;
        root.visible = visible;
        if (!visible) {
            if (m_chatOpenShown || m_chat->editFocused(m_tree)) {
                m_tree.clearFocus();
            }
        } else if (!m_chatOpenShown) {
            m_chat->showLatest(m_tree);
            m_chatAddedShown = m_chatLog->addedCount();
        } else if (m_chatLog->addedCount() != m_chatAddedShown) {
            m_chatAddedShown = m_chatLog->addedCount();
            m_chat->refreshMemo(m_tree);
        }
        if (visible && (m_chatFocusedNow || !m_chatOpenShown)) {
            m_chat->focusEdit(m_tree);
        }
        m_chatOpenShown = visible;
    }

    void PanelUi::focusChat() {
        m_chatFocusedNow =
            true; // applied by showChat(), once the panel is shown: a hidden edit takes no focus
    }

    void PanelUi::showNoticeLog(std::span<const NoticeRow> rows, bool open, bool flash, std::int32_t height) {
        ui::Control& icon = m_tree.control(m_noticeIcon);
        icon.box = {kPanelWidth, height - kMessageIconHeight * (m_chatShown ? 2 : 1), kMessageIconWidth,
                    kMessageIconHeight};
        icon.visible = !rows.empty(); // hidden until the first entry
        icon.lightness = flash ? kMessageOpenLift : 0.0F;
        ui::Control& root = m_tree.control(m_noticeRoot);
        root.box = {kPanelWidth, height - kNoticeWindowHeight, kMessageWindowWidth, kNoticeWindowHeight};
        root.visible = open;
        for (std::size_t i = 0; i < m_noticeRowIcons.size(); ++i) {
            const bool used = i < rows.size();
            ui::Control& rowIcon = m_tree.control(m_noticeRowIcons[i]);
            rowIcon.visible = used;
            ui::Control& label = m_tree.control(m_noticeRowTexts[i]);
            label.visible = used;
            if (!used) {
                continue;
            }
            rowIcon.sprite = m_tree.gui(rows[i].group ? kNoticeRowSprite : kNoticeHouseRowSprite);
            std::string text = m_texts.text(rows[i].text);
            const bool hover = !rows[i].read && m_tree.hovered() == m_noticeRowIcons[i];
            if (rows[i].read) {
                label.textColor = kNoticeReadColor;
            } else {
                label.textColor = hover ? kNoticeUnreadHoverColor : kNoticeUnreadColor;
            }
            if (label.text != text) {
                label.text = text;
            }
        }
    }

    void PanelUi::showHalt(HaltState state, bool pauseBlocking, bool won, std::int32_t width,
                           std::int32_t height, const WaitInfo& wait, std::string_view desync) {
        ui::placeHaltOverlay(m_tree, m_desync, width, height, kPanelWidth);
        if (state == HaltState::Desync) {
            const std::string quit = m_texts.text(kWaitQuitText);
            const std::array<std::string_view, 1> buttons{quit};
            ui::showHaltOverlay(m_tree, m_desync, true, true, desync, {}, buttons);
        } else {
            ui::showHaltOverlay(m_tree, m_desync, false, true, {}, {});
        }
        ui::placeHaltOverlay(m_tree, m_pause, width, height, kPanelWidth);
        ui::placeHaltOverlay(m_tree, m_hold, width, height, kPanelWidth);
        ui::placeHaltOverlay(m_tree, m_wait, width, height, kPanelWidth);
        const bool pause = state == HaltState::Pause;
        ui::showHaltOverlay(m_tree, m_pause, pause, pauseBlocking, pause ? m_texts.text(kPauseTitleText) : "",
                            pause ? m_texts.text(kPauseHintText, "\"P\"") : "");

        const bool hold = state == HaltState::Hold;
        if (hold) {
            const std::uint32_t first = won ? kHoldWonText : kHoldLostText;
            const std::string title = m_texts.text(first);
            const std::string continueText = m_texts.text(first + 1);
            const std::string resultsText = m_texts.text(first + 2);
            const std::array<std::string_view, 2> buttons{continueText, resultsText};
            ui::showHaltOverlay(m_tree, m_hold, true, true, title, {}, buttons);
        } else {
            ui::showHaltOverlay(m_tree, m_hold, false, true, {}, {});
        }

        if (state != HaltState::Waiting) {
            m_waitConfirming = false; // a wait that ends starts on the button page next time
            m_waitDropping = false;
            ui::showHaltOverlay(m_tree, m_wait, false, true, {}, {});
            return;
        }
        const bool dropAllowed = wait.mode == WaitMode::Others && wait.canDrop && wait.secondsLeft == 0;
        if (m_waitConfirming && m_waitDropping && !dropAllowed) {
            m_waitConfirming = false; // the right to drop went away while the question was up
            m_waitDropping = false;
        }
        // One pair of buttons serves both pages: Quit and Drop, then the question's Yes and Cancel.
        const std::string quit = m_texts.text(m_waitDropping ? kWaitDropText : kWaitQuitText);
        const std::string second = m_texts.text(m_waitConfirming ? kWaitCancelText : kWaitDropText);
        const std::array<std::string_view, 2> buttons{quit, second};
        std::string headline;
        switch (wait.mode) {
        case WaitMode::Others:
            headline = m_texts.text(kWaitHeadlineText);
            if (!wait.names.empty()) {
                headline += ' ' + wait.names;
            }
            break;
        case WaitMode::Reconnecting:
            headline = m_texts.text(kWaitReconnectingText);
            break;
        case WaitMode::Refused:
            headline = rejoinFailureText(m_texts, net::RejoinRefusedReason::Dropped);
            break;
        }
        std::string question;
        if (m_waitConfirming) {
            question = m_texts.text(m_waitDropping ? kWaitDropConfirmText : kWaitConfirmText);
        } else if (wait.mode == WaitMode::Others && wait.secondsLeft > 0) {
            question = m_texts.text(kWaitCountdownText);
            const std::size_t at = question.find("%d");
            if (at != std::string::npos) {
                question.replace(at, 2, std::to_string(wait.secondsLeft));
            }
        } else if (wait.mode == WaitMode::Others) {
            question = m_texts.text(kWaitAllowedText);
        }
        ui::showHaltOverlay(m_tree, m_wait, true, true, headline, question, buttons);
        m_tree.control(m_wait.buttons[1]).visible = m_waitConfirming || dropAllowed;
    }

    void PanelUi::showCloseQuestion(bool shown, std::int32_t width, std::int32_t height) {
        if (!m_close) {
            if (!shown) {
                return;
            }
            m_close = ui::addHaltOverlay(m_tree, ui::FontId::Outline, 2);
        }
        ui::placeHaltOverlay(m_tree, *m_close, width, height, 0);
        const std::string question = m_texts.text(kMenuQuestionText);
        const std::string quit = m_texts.text(kMenuQuitText);
        const std::string back = m_texts.text(kMenuGoBackText);
        const std::array<std::string_view, 2> buttons{quit, back};
        ui::showHaltOverlay(m_tree, *m_close, shown, true, question, {}, buttons);
    }

    SettingsWindow::SettingsWindow(ui::UiTree& tree, const data::LocalizedTexts& texts,
                                   data::Settings& settings) {
        m_root = tree.addPanel({});
        tree.control(m_root).visible = false;
        // Remake's modal form: a dim over the running game, the parchment, the content area on it.
        tree.addBevel(
            {-kSettingsDimExtent, -kSettingsDimExtent, 2 * kSettingsDimExtent, 2 * kSettingsDimExtent},
            m_root);
        m_form = tree.addImage({}, tree.guiMain(kSettingsFormSprite), m_root);
        // The parchment is 1071x822; all four anchors stretch it over the form box, as the original does.
        tree.control(m_form).anchors = {true, true, true, true};
        m_items = tree.addPanel({}, m_root);
        m_options.emplace(tree, m_items, texts, settings);
        static_cast<void>(tree.addLabel({0, kSettingsTitleY, menu::GameOptionsPage::kContentWidth, 20},
                                        texts.text(kGameSettingsText), ui::FontId::Outline, m_items,
                                        ui::TextAlign::Center));
    }

    void SettingsWindow::place(ui::UiTree& tree, std::int32_t width, std::int32_t height) {
        tree.control(m_root).visible = m_open;
        if (!m_open) {
            if (tree.modal() == m_root) {
                tree.clearModal();
            }
            return;
        }
        tree.control(m_root).box = {0, 0, width, height};
        // Centred on the whole window; a window smaller than the form clips its right and bottom.
        const std::int32_t formX = std::max((width - kSettingsFormWidth) / 2, 0);
        const std::int32_t formY = std::max((height - kSettingsFormHeight) / 2, 0);
        tree.control(m_form).box = {formX, formY, kSettingsFormWidth, kSettingsFormHeight};
        tree.control(m_items).box = {formX + kSettingsMarginSide, formY + kSettingsMarginTop,
                                     menu::GameOptionsPage::kContentWidth,
                                     menu::GameOptionsPage::kContentHeight};
        tree.setModal(m_root);
    }

    void PanelUi::attachSettings(data::Settings& settings) {
        m_settingsWindow.emplace(m_tree, m_texts, settings);
        m_tree.control(m_menuSettings).enabled = true;
    }

    void PanelUi::showSettings(std::int32_t width, std::int32_t height) {
        if (m_settingsWindow) {
            m_settingsWindow->place(m_tree, width, height);
        }
    }

    void PanelUi::relayout(std::int32_t windowHeight) {
        if (windowHeight == m_height) {
            return;
        }
        m_height = windowHeight;
        const std::int32_t top = panelControlsTop(windowHeight);
        placePanelBackdrop(m_tree, {.swords = m_swords, .bottom = m_bottom}, windowHeight);
        m_tree.control(m_tabRow).box = tabRowBox(windowHeight);
        m_army.place(m_tree, kGroupPageX, top + kGroupPageOffsetY);
        m_house.place(m_tree, kGroupPageX, top + kGroupPageOffsetY);
        m_build.place(m_tree, kGroupPageX, top + kGroupPageOffsetY);
        m_stats.place(m_tree, kGroupPageX, top + kGroupPageOffsetY);
        m_ratios.place(m_tree, kGroupPageX, top + kGroupPageOffsetY);
        const ui::Box page = {kGroupPageX, top + kGroupPageOffsetY, kMenuPageWidth,
                              kMenuTrackY + kMenuTrackHeight};
        m_tree.control(m_menuRoot).box = page;
        m_tree.control(m_quitRoot).box = page;
        m_tree.control(m_goalsRoot).box = page;
        m_tree.control(m_loadRoot).box = page;
        m_tree.control(m_saveRoot).box = page;
    }

    // The one tab whose page is what the panel shows, -1 with none (a selection's page or an empty panel).
    std::int32_t PanelUi::activeTab() const {
        if (m_group || m_houseShown) {
            return -1;
        }
        if (m_buildShown) {
            return kBuildTab;
        }
        if (m_ratiosShown != nullptr) {
            return kRatiosTab;
        }
        if (m_statsShown != nullptr) {
            return kStatsTab;
        }
        return m_menuPage != MenuPage::None ? kMenuTab : -1;
    }

    // The four tabs stay in their strip; the open one is drawn pressed, whichever page it is.
    void PanelUi::applyChrome() {
        const std::int32_t active = activeTab();
        for (std::int32_t i = 0; i < kTabCount; ++i) {
            m_tree.control(tab(i)).down = i == active;
        }
        m_tree.control(m_menuRoot).visible = m_menuPage == MenuPage::Menu;
        m_tree.control(m_quitRoot).visible = m_menuPage == MenuPage::Quit;
        m_tree.control(m_goalsRoot).visible = m_menuPage == MenuPage::Goals;
        m_tree.control(m_loadRoot).visible = m_menuPage == MenuPage::Load;
        m_tree.control(m_saveRoot).visible = m_menuPage == MenuPage::Save;
    }

    void PanelUi::setGoalRows(const std::vector<GoalRow>& rows, const std::string& banner) {
        const auto setText = [this](ui::ControlId id, const std::string& text) {
            if (m_tree.control(id).text != text) {
                m_tree.control(id).text = text;
            }
        };
        setText(m_goalTitle, banner.empty() ? m_texts.text(kGoalsText) : banner);

        // The vertical cost of a row, with the group heading it opens. The rows that fit are shown whole;
        // with more, the last slot that fits becomes "+N more".
        const auto headingCost = [&](std::size_t i) {
            return i == 0 || rows[i].group != rows[i - 1].group ? kGoalHeadingStep : 0;
        };
        const auto rowCost = [&](std::size_t i) {
            return headingCost(i) + (rows[i].heading ? ui::kSidePageLabelHeight : kGoalRowStep);
        };
        const std::int32_t limit = ui::kSidePageHeight;
        const std::int32_t first = ui::kSidePageTop + kGoalTitleStep;
        std::size_t shown = 0;
        std::int32_t used = first;
        while (shown < rows.size() && shown < m_goalSlots.size() && used + rowCost(shown) <= limit) {
            used += rowCost(shown);
            ++shown;
        }
        const bool overflow = shown < rows.size();
        if (overflow) {
            // Make room for the "+N more" row: drop shown rows until it fits in a slot and in the height.
            while (shown > 0 && (shown >= m_goalSlots.size() || used + kGoalRowStep > limit)) {
                --shown;
                used -= rowCost(shown);
            }
        }

        std::array<bool, 2> headingUsed{};
        std::int32_t y = first;
        for (std::size_t i = 0; i < m_goalSlots.size(); ++i) {
            const GoalSlot& slot = m_goalSlots[i];
            const bool more = overflow && i == shown;
            const bool active = i < shown || more;
            for (const ui::ControlId id : {slot.bevel, slot.text, slot.progress}) {
                m_tree.control(id).visible = false;
            }
            if (!active) {
                continue;
            }
            GoalRow row;
            if (more) {
                std::string hint;
                for (std::size_t r = shown; r < rows.size(); ++r) {
                    hint += (hint.empty() ? "" : "; ") + rows[r].text +
                            (rows[r].progress.empty() ? "" : " (" + rows[r].progress + ")");
                }
                row.text = "+" + std::to_string(rows.size() - shown) + " more";
                row.progress = {};
                m_tree.control(slot.bevel).hint = hint;
            } else {
                row = rows[i];
                if (const std::int32_t cost = headingCost(i); cost != 0) {
                    const ui::ControlId heading = m_goalHeadings[row.group == GoalGroup::Victory ? 0 : 1];
                    headingUsed[row.group == GoalGroup::Victory ? 0 : 1] = true;
                    m_tree.control(heading).box = {0, y, kMenuPageWidth, ui::kSidePageLabelHeight};
                    setText(heading, row.group == GoalGroup::Victory ? "Victory" : "Defeat");
                    y += cost;
                }
                m_tree.control(slot.bevel).hint =
                    row.heading ? std::string()
                                : row.text + (row.progress.empty() ? "" : " - " + row.progress);
            }
            const std::int32_t x = row.depth * kGoalIndent;
            if (row.heading) {
                m_tree.control(slot.text).box = {x, y, kMenuPageWidth - x, ui::kSidePageLabelHeight};
                m_tree.control(slot.text).font = ui::FontId::Outline;
                m_tree.control(slot.text).visible = true;
                y += ui::kSidePageLabelHeight;
            } else {
                m_tree.control(slot.bevel).box = {x, y, kMenuPageWidth - x, kGoalRowHeight};
                m_tree.control(slot.bevel).visible = true;
                m_tree.control(slot.text).box = {x + 4, y + 2, kMenuPageWidth - x - kGoalProgressWidth - 8,
                                                 kGoalRowHeight - 4};
                m_tree.control(slot.text).font = ui::FontId::Grey;
                m_tree.control(slot.text).visible = true;
                m_tree.control(slot.progress).box = {kMenuPageWidth - kGoalProgressWidth - 4,
                                                     y + kGoalRowHeight - ui::kSidePageLabelHeight - 2,
                                                     kGoalProgressWidth, ui::kSidePageLabelHeight};
                m_tree.control(slot.progress).visible = true;
                y += kGoalRowStep;
            }
            setText(slot.text, row.text);
            setText(slot.progress, row.progress);
        }
        for (std::size_t g = 0; g < m_goalHeadings.size(); ++g) {
            m_tree.control(m_goalHeadings[g]).visible = headingUsed[g];
        }
    }

    void PanelUi::setMatchInfo(const std::string& mapName, std::int64_t tickCount) {
        m_mapName = mapName;
        m_tickCount = tickCount;
        if (m_menuPage == MenuPage::Menu) {
            m_tree.control(m_menuTime).text = formatGameTime(m_tickCount);
            m_tree.control(m_menuMap).text = m_mapName;
        }
    }

    void PanelUi::openMenuPage(MenuPage page) {
        if (m_menuPage == MenuPage::None) {
            m_tree.control(m_menuTime).text = formatGameTime(m_tickCount);
            m_tree.control(m_menuMap).text = m_mapName;
        }
        m_menuPage = page;
        // The menu takes the whole panel, also while nothing redraws the selection under it.
        m_group.reset();
        m_houseShown = false;
        m_army.apply(m_tree, m_texts, nullptr, m_flagFrame);
        m_house.apply(m_tree, m_texts, nullptr, m_flagFrame);
        applyChrome();
    }

    void PanelUi::setReturnVoteButton(bool enabled) {
        ui::Control& button = m_tree.control(m_menuLoad);
        if (!m_voteButton) {
            m_voteButton = true;
            button.text = m_texts.text(kNoticeVoteButtonText);
            button.hint = m_texts.text(kNoticeVoteHintText);
        }
        button.enabled = enabled;
    }

    void PanelUi::setTrackTitle(const std::string& title) {
        const std::string shown = title.empty() ? "-" : title;
        if (m_tree.control(m_trackTitle).text != shown) {
            m_tree.control(m_trackTitle).text = shown;
        }
        for (const ui::ControlId id : {m_trackTitle, m_trackPrevious, m_trackNext}) {
            m_tree.control(id).enabled = !title.empty();
        }
    }

    bool PanelUi::closeMenuPage() {
        const bool wasOpen = m_menuPage != MenuPage::None;
        m_menuPage = MenuPage::None;
        applyChrome();
        return wasOpen;
    }

    bool PanelUi::backMenuPage() {
        if (m_settingsWindow && m_settingsWindow->close()) { // the form is on top of the menu page
            m_settingsClosed = true;
            return true;
        }
        if (m_menuPage == MenuPage::Quit || m_menuPage == MenuPage::Goals || m_menuPage == MenuPage::Load ||
            m_menuPage == MenuPage::Save) {
            openMenuPage(MenuPage::Menu);
            return true;
        }
        return closeMenuPage();
    }

    void PanelUi::showBuild(const ui::BuildPanelModel* model) {
        const bool open = model != nullptr;
        if (open) {
            m_group.reset();
            m_houseShown = false;
            m_menuPage = MenuPage::None; // the build hotkeys open the build page over the menu
            m_army.apply(m_tree, m_texts, nullptr, m_flagFrame);
            m_house.apply(m_tree, m_texts, nullptr, m_flagFrame);
        }
        m_build.apply(m_tree, m_texts, model);
        m_buildShown = open;
        applyChrome();
    }

    void PanelUi::showStats(const ui::StatsPanelModel* model) {
        if (model != nullptr) {
            m_group.reset();
            m_houseShown = false;
            m_army.apply(m_tree, m_texts, nullptr, m_flagFrame);
            m_house.apply(m_tree, m_texts, nullptr, m_flagFrame);
        }
        m_stats.apply(m_tree, model);
        m_statsShown = model;
        applyChrome();
    }

    void PanelUi::showRatios(const ui::RatiosPanelModel* model) {
        if (model != nullptr) {
            m_group.reset();
            m_houseShown = false;
            m_army.apply(m_tree, m_texts, nullptr, m_flagFrame);
            m_house.apply(m_tree, m_texts, nullptr, m_flagFrame);
        }
        m_ratios.apply(m_tree, model);
        m_ratiosShown = model;
        applyChrome();
    }

    void PanelUi::showGroup(const std::optional<ui::GroupPanelModel>& model, float seconds) {
        m_group = model;
        if (model) {
            m_menuPage = MenuPage::None; // selecting in the map gives the sidebar to the selection
        }
        m_flagClock += seconds;
        const auto steps = static_cast<std::int32_t>(std::floor(m_flagClock / kFlagFrameSeconds));
        if (steps > 0) {
            m_flagClock -= static_cast<float>(steps) * kFlagFrameSeconds;
            m_flagFrame = (m_flagFrame + steps) % render::kUiFlagCount;
        }
        m_army.apply(m_tree, m_texts, m_group ? &*m_group : nullptr, m_flagFrame);
        if (m_group) {
            m_house.apply(m_tree, m_texts, nullptr, m_flagFrame);
            m_houseShown = false;
        }
        applyChrome();
    }

    void PanelUi::showHouse(const ui::HousePanelModel* model) {
        if (model != nullptr) {
            m_group.reset();
            m_menuPage = MenuPage::None;
            m_army.apply(m_tree, m_texts, nullptr, m_flagFrame);
        }
        m_house.apply(m_tree, m_texts, model, m_flagFrame);
        m_houseShown = model != nullptr;
        applyChrome();
    }

    void PanelUi::showSpeed(int speed, int quietSpeed, std::int64_t tickCount, std::int64_t realNs) {
        const bool shown = speed != quietSpeed;
        for (const ui::ControlId id : {m_speedClock, m_speedLabel, m_timeLabel}) {
            m_tree.control(id).visible = shown;
        }
        if (!shown) {
            m_timeStep = -1; // the time is current again when the indicator comes back
            return;
        }
        m_tree.control(m_speedClock).sprite = m_tree.gui(kSpeedClockFirstSprite + speedClockFrame(realNs));
        if (speed != m_shownSpeed) {
            m_shownSpeed = speed;
            m_tree.control(m_speedLabel).text = speedLabel(speed);
        }
        // Remake refreshes the time every 100 ms of real time, not on every frame.
        const std::int64_t step = realNs / kSpeedClockStepNs;
        if (step != m_timeStep) {
            m_timeStep = step;
            m_tree.control(m_timeLabel).text = formatGameTime(tickCount);
        }
    }

    void PanelUi::updateText(const platform::Input& input) {
        if (m_chat && (m_chat->editFocused(m_tree) || m_chat->memoFocused(m_tree))) {
            m_chatInput = input;
        } else if (m_menuPage == MenuPage::Save) {
            m_savePage.updateText(m_tree, input);
        }
    }

    bool PanelUi::updateChatResize(const platform::Input& input) {
        const auto button = platform::MouseButton::Left;
        const bool ongoing = m_chatResizeDrag.has_value();
        ui::Control& handle = m_tree.control(m_chatResize);
        ui::Control& root = m_tree.control(m_chatRoot);
        if (input.focusLost() || !root.visible || m_tree.modalActive()) {
            m_chatResizeDrag.reset();
            handle.down = false;
            return ongoing;
        }

        const int pointerY = static_cast<int>(std::floor(input.pointer().y)) * 100 / m_scale;
        if (!ongoing && input.wasPressed(button) && m_tree.pressed() == m_chatResize) {
            m_chatResizeDrag = ChatResizeDrag{root.box.height, pointerY};
        }
        if (!m_chatResizeDrag) {
            return false;
        }

        if (input.isDown(button) || input.wasReleased(button)) {
            const auto [startHeight, startY] = *m_chatResizeDrag;
            const int height = std::clamp(startHeight + startY - pointerY, kChatMinHeight, kChatMaxHeight);
            if (height != root.box.height) {
                root.box.y += root.box.height - height;
                root.box.height = height;
                const int extra = height - kChatMinHeight;
                m_chat->resize(m_tree, kChatPlacement.memoHeight + extra, kChatPlacement.postY + extra);
                m_tree.control(m_chatToggle).box.y = kChatToggleBox.y + extra;
            }
        }
        handle.down = input.isDown(button) && !input.wasReleased(button);
        if (!handle.down) {
            m_chatResizeDrag.reset();
        }
        return true;
    }

    PanelUpdate PanelUi::update(const platform::Input& input, bool armyKeys) {
        // Hints are off during the direction choice, so the hint bar stays empty while the player aims.
        m_tree.setHintsEnabled(armyKeys);
        const platform::Input& treeInput = m_chatInput ? *m_chatInput : input;
        const bool chatEditFocused = m_chat && m_chat->editFocused(m_tree);
        const ui::UiUpdate update = m_tree.update(treeInput);
        const bool resizingChat = updateChatResize(input);
        if (m_chat && m_chatLog && m_chatPlayers && m_tree.control(m_chatRoot).visible) {
            using platform::MouseButton;
            // Keep the draft ready for typing or recall when the player presses the toggle from the edit.
            if (chatEditFocused && m_tree.hovered() == m_chatToggle && !treeInput.focusLost() &&
                treeInput.wasPressed(MouseButton::Left)) {
                m_chat->focusEdit(m_tree);
            }
            if (std::ranges::any_of(update.clicks, [this](const ui::UiClick& click) {
                    return click.control == m_chatToggle && click.button == MouseButton::Left;
                })) {
                ui::Control& toggle = m_tree.control(m_chatToggle);
                toggle.down = !toggle.down;
                m_chat->setTextActions(m_tree, toggle.down);
            }
            // The Enter that opened the chat must not post.
            const platform::Input keyless = m_chatFocusedNow ? treeInput.withoutKeys() : platform::Input{};
            if (std::optional<menu::ChatPanel::Post> posted = m_chat->update(
                    m_tree, m_chatFocusedNow ? keyless : treeInput, update, *m_chatPlayers, m_tree.nowMs())) {
                m_chatActions.push_back(
                    {ChatAction::Kind::Post, posted->mode, posted->target, std::move(posted->text)});
            }
        }
        m_chatFocusedNow = false;
        m_chatInput.reset();
        // Delete uses the window's closing sound. The resize handle has no separate click action.
        const bool silentClick =
            !update.clicks.empty() && std::ranges::all_of(update.clicks, [this](const ui::UiClick& c) {
                return c.control == m_messageDelete || c.control == m_chatResize;
            });
        if (update.clickSound != ui::ClickSound::None && !silentClick) {
            m_clickSound = update.clickSound;
        }
        if (m_menuPage == MenuPage::Load) {
            if (std::filesystem::path picked = m_loadPage.update(m_tree, update); !picked.empty()) {
                m_loadRequest = std::move(picked);
            }
        }
        if (m_menuPage == MenuPage::Save) {
            if (std::optional<std::string> name = m_savePage.update(m_tree, update)) {
                m_saveRequest = std::move(name);
            }
        }
        if (m_settingsWindow && m_settingsWindow->update(update)) {
            m_settingsClosed = true;
        }
        PanelUpdate result;
        result.captured =
            resizingChat || update.captured ||
            (input.pointerInside() && input.pointer().x < static_cast<float>(kPanelWidth * m_scale / 100));
        // The scroll is not hit-testable, but the open window keeps the pointer from the world under it.
        for (const ui::ControlId window : {m_messageRoot, m_noticeRoot, m_chatRoot}) {
            if (m_tree.control(window).visible && input.pointerInside()) {
                const ui::Box box = m_tree.absoluteBox(window);
                const auto factor = static_cast<float>(m_scale) / 100.0F;
                const platform::PointerPosition pointer = input.pointer();
                result.captured =
                    result.captured || (pointer.x >= static_cast<float>(box.x) * factor &&
                                        pointer.x < static_cast<float>(box.x + box.width) * factor &&
                                        pointer.y >= static_cast<float>(box.y) * factor &&
                                        pointer.y < static_cast<float>(box.y + box.height) * factor);
            }
        }
        // The tree's hit test decides, so a modal above the minimap blocks it.
        result.overMinimap = m_tree.hovered() == m_minimap;
        result.minimapAim = m_minimapDrag.update(input, result.overMinimap, m_tree.modalActive(), m_scale);
        if (result.overMinimap && input.wasPressed(platform::MouseButton::Right)) {
            result.minimapOrder = minimapPointer(input.pointer(), m_scale);
        }
        for (const ui::UiClick& click : update.clicks) {
            const bool left = click.button == platform::MouseButton::Left;
            if (const auto icon = std::ranges::find(m_messageIcons, click.control);
                icon != m_messageIcons.end()) {
                m_messageActions.push_back({left ? MessageAction::Kind::Open : MessageAction::Kind::Remove,
                                            static_cast<std::size_t>(icon - m_messageIcons.begin())});
            } else if (left && click.control == m_messageClose) {
                m_messageActions.push_back({MessageAction::Kind::Close});
            } else if (left && click.control == m_messageDelete) {
                m_messageActions.push_back({MessageAction::Kind::Delete});
            } else if (left && click.control == m_chatIcon) {
                m_chatActions.push_back(
                    {.kind = ChatAction::Kind::Toggle, .mode = {}, .target = -1, .text = {}});
            } else if (left && click.control == m_chatClose) {
                m_chatActions.push_back(
                    {.kind = ChatAction::Kind::Close, .mode = {}, .target = -1, .text = {}});
            } else if (left && click.control == m_noticeIcon) {
                m_noticeActions.push_back({NoticeAction::Kind::Toggle});
            } else if (left && click.control == m_noticeClose) {
                m_noticeActions.push_back({NoticeAction::Kind::Close});
            } else if (const auto row = std::ranges::find(m_noticeRowIcons, click.control);
                       row != m_noticeRowIcons.end()) {
                m_noticeActions.push_back({left ? NoticeAction::Kind::Select : NoticeAction::Kind::Read,
                                           static_cast<std::size_t>(row - m_noticeRowIcons.begin())});
            }
            const auto clicked = std::ranges::find(m_tabs, click.control);
            if (clicked != m_tabs.end()) {
                // One rule for the four tabs: a tab opens its page; the pressed one closes it, except a menu
                // sub-page, which goes back to the menu root. The game side learns only which tab opened.
                const auto index = static_cast<std::int32_t>(clicked - m_tabs.begin());
                const bool wasOpen = index == activeTab();
                const bool toRoot = wasOpen && index == kMenuTab && m_menuPage != MenuPage::Menu;
                result.tabClicked = true;
                result.tabClosed = result.tabClosed || (wasOpen && !toRoot);
                result.buildTabClicked = result.buildTabClicked || (index == kBuildTab && !wasOpen);
                result.statsTabClicked = result.statsTabClicked || (index == kStatsTab && !wasOpen);
                result.ratiosTabClicked = result.ratiosTabClicked || (index == kRatiosTab && !wasOpen);
                if (index == kMenuTab && !(wasOpen && !toRoot)) {
                    openMenuPage(MenuPage::Menu);
                } else {
                    closeMenuPage();
                }
            }
            if (click.button == platform::MouseButton::Left) {
                if (click.control == m_menuLoad && m_voteButton) {
                    m_voteRequested = true;
                } else if (click.control == m_menuLoad) {
                    m_loadPage.open(m_tree, m_savesDir, m_fingerprint);
                    openMenuPage(MenuPage::Load);
                } else if (click.control == m_menuSave) {
                    m_savePage.open(m_tree, m_savesDir, m_fingerprint,
                                    menu::isValidSaveName(m_lastSaveName) ? m_lastSaveName : m_mapName);
                    openMenuPage(MenuPage::Save);
                } else if (click.control == m_menuSettings && m_settingsWindow) {
                    m_settingsWindow->open();
                } else if (click.control == m_menuQuit) {
                    openMenuPage(MenuPage::Quit);
                } else if (click.control == m_quitBack) {
                    openMenuPage(MenuPage::Menu);
                } else if (click.control == m_quitYes) {
                    m_menuChoice = MenuChoice::Quit;
                } else if (click.control == m_quitToEditor) {
                    m_menuChoice = MenuChoice::ReturnToEditor;
                } else if (click.control == m_stats.showButton()) {
                    m_menuChoice = MenuChoice::Statistics;
                } else if (click.control == m_trackNext) {
                    m_trackStep = 1;
                } else if (click.control == m_trackPrevious) {
                    m_trackStep = -1;
                }
                if (click.control == m_hold.buttons[0]) {
                    m_holdChoice = HoldChoice::Continue;
                } else if (click.control == m_hold.buttons[1]) {
                    m_holdChoice = HoldChoice::Results;
                }
                if (m_close && click.control == m_close->buttons[0]) {
                    m_closeAnswer = true;
                } else if (m_close && click.control == m_close->buttons[1]) {
                    m_closeAnswer = false;
                }
                if (click.control == m_desync.buttons[0]) {
                    m_menuChoice = MenuChoice::Quit;
                }
                if (click.control == m_wait.buttons[0]) {
                    if (m_waitConfirming && m_waitDropping) {
                        m_dropRequested = true;
                        m_waitConfirming = false;
                        m_waitDropping = false;
                    } else {
                        if (m_waitConfirming) {
                            m_menuChoice = MenuChoice::Quit;
                        }
                        m_waitConfirming = true;
                    }
                } else if (click.control == m_wait.buttons[1]) {
                    // Cancel on a question, Drop on the button page (shown only when it is allowed).
                    m_waitDropping = !m_waitConfirming;
                    m_waitConfirming = !m_waitConfirming;
                }
                for (std::int32_t tab = 0; tab < kChartTabCount; ++tab) {
                    if (click.control == m_chartTabs[static_cast<std::size_t>(tab)]) {
                        m_chartTab = tab;
                    }
                }
                if (click.control == m_resultsRestart) {
                    m_resultsChoice = ResultsChoice::Restart;
                } else if (click.control == m_resultsBack) {
                    m_resultsChoice = ResultsChoice::Back;
                } else if (click.control == m_resultsContinue) {
                    m_resultsChoice = ResultsChoice::Continue;
                } else if (click.control == m_resultsToEditor) {
                    m_resultsChoice = ResultsChoice::ReturnToEditor;
                }
            }
            result.scrollClicked = result.scrollClicked || (click.control == m_army.scroll() &&
                                                            click.button == platform::MouseButton::Left);
            result.joinCancelClicked =
                result.joinCancelClicked ||
                (m_army.isJoinCancel(click) && click.button == platform::MouseButton::Left);
            if (const auto action = m_army.actionOf(click)) {
                result.army.push_back(*action);
            }
            if (const auto action = m_build.actionOf(click)) {
                result.build.push_back(*action);
            }
            if (const auto action = m_house.actionOf(click)) {
                result.house.push_back({.action = action->action,
                                        .shift = click.modifiers.shift,
                                        .slot = action->slot,
                                        .button = click.button,
                                        .alt = click.modifiers.alt,
                                        .ctrl = click.modifiers.ctrl});
            }
            if (m_statsShown != nullptr && click.button == platform::MouseButton::Left) {
                if (const auto type = m_stats.houseOf(click, *m_statsShown)) {
                    result.stats.push_back(*type);
                }
            }
            if (m_ratiosShown != nullptr && click.button == platform::MouseButton::Left) {
                if (const auto ware = m_ratios.tabOf(click)) {
                    result.ratioTabs.push_back(*ware);
                }
            }
        }
        for (const ui::UiWheel& wheel : update.wheels) {
            if (const auto action = m_house.wheelActionOf(wheel)) {
                result.house.push_back({.action = action->action,
                                        .shift = wheel.modifiers.shift,
                                        .slot = action->slot,
                                        .wheel = wheel.steps});
            }
        }
        for (const ui::UiRadioChange& change : update.radioChanges) {
            if (const auto action = m_house.radioActionOf(change)) {
                result.house.push_back({.action = action->action, .slot = action->slot});
            }
        }
        if (m_ratiosShown != nullptr) {
            for (const ui::UiChange& change : update.changes) {
                if (const auto ratio = m_ratios.changeOf(change, *m_ratiosShown)) {
                    result.ratioChanges.push_back(*ratio);
                }
            }
        }
        if (armyKeys && m_group) {
            if (const auto action = ui::armyKeyAction(input, *m_group)) {
                result.army.push_back(*action);
            }
        }
        return result;
    }

}
