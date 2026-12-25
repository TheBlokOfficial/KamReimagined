#include "match_screen.hpp"

#include "close_request.hpp"

#include <kr/content/world_assembly.hpp>
#include <kr/core/version.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/game/autosave.hpp>
#include <kr/game/game_speed.hpp>
#include <kr/game/goal_text.hpp>
#include <kr/game/hand_name.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/menu/lobby_chat.hpp>
#include <kr/platform/gl.hpp>
#include <kr/render/terrain_picking.hpp>

#include <cmath>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace kr::game {

    namespace {

        constexpr std::int64_t kTitleRefreshNs = 1'000'000'000;
        constexpr std::uint32_t kGameStartedText = 568;

        std::string hoverStatus(const GameInput& input) {
            const std::optional<render::TerrainPick>& hover = input.hover();
            return hover ? "tile " + std::to_string(hover->tileX) + "," + std::to_string(hover->tileY)
                         : std::string("no tile");
        }

        // The local hand's script messages; none for a hand outside the world's players.
        std::span<const sim::MessageLogEntry> localMessages(const sim::World& world, std::uint8_t hand) {
            return hand < sim::kMaxPlayers ? world.messageLog(hand) : std::span<const sim::MessageLogEntry>{};
        }

        std::string baseTitle(const std::string& scenarioDescription) {
            const auto version = core::engineVersion();
            std::string title = std::string(core::engineName()) + " " + std::to_string(version.major) + "." +
                                std::to_string(version.minor) + "." + std::to_string(version.patch);
            return scenarioDescription.empty() ? title : title + " | " + scenarioDescription;
        }

        // A living group's leader and the tile it stands on; nullopt for a dead or empty group.
        std::optional<std::pair<sim::EntityId<sim::Unit>, sim::TilePos>>
        groupLeader(const sim::World& world, sim::EntityId<sim::Group> id) {
            const sim::Group* group = world.groups().get(id);
            if (group == nullptr || !world.groups().isAlive(id) || group->members.empty()) {
                return std::nullopt;
            }
            const sim::Unit* leader = world.units().get(group->members.front());
            if (leader == nullptr) {
                return std::nullopt;
            }
            return std::pair{group->members.front(), leader->tile};
        }

        // A standing house's entrance tile; nullopt for a destroyed one.
        std::optional<sim::TilePos> houseEntrance(const sim::World& world, sim::EntityId<sim::House> id) {
            const sim::House* house = world.houses().get(id);
            if (house == nullptr || !world.houses().isAlive(id)) {
                return std::nullopt;
            }
            const auto& types = world.houseTypes().types;
            const int offset = house->type < types.size() ? types[house->type].entranceOffsetX() : 0;
            return sim::TilePos{house->x + offset, house->y};
        }

        // Remake's message texts of a house whose search found nothing; the woodcutter's depends on its
        // mode when the message is posted, so a planting-only woodcutter reports no room to plant.
        std::uint32_t exhaustedText(const sim::World& world, const sim::HouseExhausted& event) {
            constexpr std::uint32_t kStoneText = 174;
            constexpr std::uint32_t kCoalText = 175;
            constexpr std::uint32_t kIronText = 176;
            constexpr std::uint32_t kGoldText = 177;
            constexpr std::uint32_t kNoTreesText = 178;
            constexpr std::uint32_t kNoPlantingRoomText = 1022;
            constexpr std::uint32_t kFishTooFarText = 355;
            constexpr std::uint32_t kCannotCatchText = 356;
            switch (event.reason) {
            case sim::HouseExhaustion::NoTrees: {
                const sim::House* house = world.houses().get(event.house);
                const bool plantOnly = house != nullptr && world.houses().isAlive(event.house) &&
                                       house->woodcutterMode == sim::WoodcutterMode::PlantOnly;
                return plantOnly ? kNoPlantingRoomText : kNoTreesText;
            }
            case sim::HouseExhaustion::Stone:
                return kStoneText;
            case sim::HouseExhaustion::Coal:
                return kCoalText;
            case sim::HouseExhaustion::Iron:
                return kIronText;
            case sim::HouseExhaustion::Gold:
                return kGoldText;
            case sim::HouseExhaustion::FishTooFar:
                return kFishTooFarText;
            case sim::HouseExhaustion::CannotCatch:
                return kCannotCatchText;
            case sim::HouseExhaustion::None:
                break;
            }
            return 0;
        }

    }

    void TitleStats::onFrame(platform::Window& window, std::int64_t nowNs, std::int64_t tickCount,
                             std::string status) {
        ++m_framesSinceRefresh;
        const std::int64_t spanNs = nowNs - m_refreshStartNs;
        const bool statsDue = spanNs >= kTitleRefreshNs;
        if (!statsDue && status == m_status) {
            return;
        }
        if (statsDue) {
            m_fps = (m_framesSinceRefresh * 1'000'000'000 + spanNs / 2) / spanNs;
            m_tickCount = tickCount;
            m_framesSinceRefresh = 0;
            m_refreshStartNs = nowNs;
        }
        m_status = std::move(status);
        window.setTitle(m_lead + m_baseTitle + " | " + std::to_string(m_fps) + " FPS | tick " +
                        std::to_string(m_tickCount) + " | " + m_status);
    }

    MatchScreen::MatchScreen(const MatchHost& host, GameSession session,
                             const GameInput::Options& inputOptions, const std::string& scenarioDescription,
                             std::unique_ptr<MatchSaver> saver)
        : m_window(host.window), m_clock(host.clock), m_title(host.title), m_ui(host.ui), m_sound(host.sound),
          m_mapName(host.mapName), m_scenarioDescription(scenarioDescription),
          m_saveDirectory(host.saveDirectory), m_rulesFingerprint(host.rulesFingerprint),
          m_lastSaveName(host.lastSaveName), m_settings(host.settings), m_missionTexts(host.missionTexts),
          m_session(std::move(session)), m_minimap(host.minimapSettings, host.minimapColours, host.kindWater),
          m_uiScale(m_ui != nullptr ? m_ui->frameScale(m_window.framebufferSize()) : 100),
          m_map(makeMapRect(m_window.framebufferSize(), m_ui != nullptr, m_uiScale)),
          m_input(m_session.world().terrainView(), m_map, inputOptions), m_saver(std::move(saver)),
          m_previousNs(m_clock.nowNs()) {
        m_session.setViewpoint(inputOptions.viewpoint);
        // A loaded match shows the messages it already had, without the horn, except those deleted before
        // the save.
        m_messages.restore(localMessages(m_session.world(), viewHand()).size(), m_session.deletedMessages());
        m_notices = m_session.notices(); // a loaded match's message log, read flags and flash included
        if (autosaveOnOpen(m_session.world().tickCount(), m_session.isNetworkMatch())) {
            autosaveNow();
        }
    }

    void MatchScreen::onEnter() {
        m_session.bindRenderers();
        if (m_ui != nullptr) {
            m_ui->panel().setSaveAvailable(m_saver->canSave());
            m_ui->panel().setEditorMatch(m_origin == MatchOrigin::Editor);
            if (m_session.isNetworkMatch()) {
                m_ui->panel().setLoadAvailable(false);
                m_ui->panel().setReturnVoteButton(true);
            } else {
                m_ui->panel().setLoadAvailable(true);
            }
        }
        m_title.restart(baseTitle(m_scenarioDescription));
        if (m_ui != nullptr) {
            m_ui->panel().setSaveSource(m_saveDirectory, m_rulesFingerprint);
            m_ui->panel().setLastSaveName(m_lastSaveName);
            // The panel is fresh or reset, so the form shows the values of now; the languages stay out (no
            // language switch in a running match: it rebuilds the UI).
            if (m_settings != nullptr) {
                m_ui->panel().attachSettings(*m_settings);
            }
        }
    }

    void MatchScreen::onLeave() {
        m_window.setCursorConfined(std::nullopt);
        m_window.setTitle(std::string(core::engineName()));
        if (m_ui != nullptr) {
            m_ui->resetPanel();
        }
    }

    ui::ClickSound MatchScreen::takeClickSound() {
        return m_ui != nullptr ? m_ui->panel().takeClickSound() : ui::ClickSound::None;
    }

    int MatchScreen::takeTrackStep() {
        return m_ui != nullptr ? m_ui->panel().takeTrackStep() : 0;
    }

    void MatchScreen::setTrackTitle(const std::string& title) {
        if (m_ui != nullptr) {
            m_ui->panel().setTrackTitle(title);
        }
    }

    Transition MatchScreen::frame() {
        if (finished()) {
            return *m_latch.get();
        }
        phaseWindow();
        // Polling the window can run a whole frame of its own (a window drag), which may end the match.
        if (finished()) {
            return *m_latch.get();
        }
        const FrameContext context = beginFrame();
        phaseInput(context);
        phaseSimulation(context);
        phaseStatus(context);
        phaseEvents();
        phaseCursor(context);
        phaseRender();

        m_title.onFrame(m_window, context.nowNs, m_session.world().tickCount(),
                        hoverStatus(m_input) + (m_session.fogAnimation().panelOpen()
                                                    ? " | " + m_session.fogAnimation().panelText()
                                                    : std::string()));
        if (m_restarting && m_restart) {
            finish(*m_restart);
        } else if (!m_loadPath.empty()) {
            finish(Transition::loadSave(m_loadPath));
        } else if (m_ended) {
            finish(Transition::endMatch(*m_ended, m_continued));
        } else if (m_leaveForClose) {
            if (m_origin == MatchOrigin::Editor) {
                // The editor under the match has its own unsaved changes to ask about.
                m_window.requestClose();
                finish(Transition::endMatch(m_results == ResultsKind::Won    ? MatchResult::Won
                                            : m_results == ResultsKind::Lost ? MatchResult::Lost
                                                                             : MatchResult::Quit));
            } else {
                finish(Transition::quit());
            }
        }
        return m_latch.get().value_or(Transition::none());
    }

    bool MatchScreen::holdClose() {
        if (finished()) {
            return false;
        }
        switch (matchClose({.hasUi = m_ui != nullptr,
                            .results = m_results,
                            .desynced = desynced(),
                            .dropped = m_waitMode == WaitMode::Refused,
                            .editorMatch = m_origin == MatchOrigin::Editor})) {
        case MatchClose::Close:
            return false;
        case MatchClose::Ask:
            setPause(PauseSource::Question, true);
            break;
        case MatchClose::LeaveToEditor:
            m_leaveForClose = true;
            break;
        }
        return true;
    }

    void MatchScreen::surrenderAsGuest() {
        // Every simulation then defeats the hand. The intent goes out before the link closes (the
        // transport closes only after everything queued was delivered).
        const std::uint8_t hand = viewHand();
        if (m_waitMode == WaitMode::Others && m_session.isGuest() && m_session.multiplayer() &&
            hand < sim::kMaxPlayers && m_session.world().handOutcome(hand) == sim::HandOutcome::Playing) {
            m_session.enqueue(hand, sim::Surrender{});
        }
    }

    // The results screen is a pause source of its own and blocks the player like the hold popup.
    void MatchScreen::openResults(ResultsKind kind) {
        m_results = kind;
        setPause(PauseSource::Results, true);
        // A decided match is autosaved once its results open, so the save holds the end the player saw.
        if (kind == ResultsKind::Won || kind == ResultsKind::Lost) {
            autosaveNow();
        }
        if (m_ui != nullptr) {
            m_ui->panel().closeMenuPage();
        }
    }

    void MatchScreen::setPause(PauseSource source, bool on) {
        if (m_session.requestPause(source, on) || source != PauseSource::Key) {
            m_pauseSources.set(static_cast<std::size_t>(source), on);
        }
    }

    void MatchScreen::applyMessageActions() {
        if (m_ui == nullptr) {
            return;
        }
        const auto play = [this](bool open) {
            if (m_sound != nullptr) {
                m_sound->playMessageWindow(open);
            }
        };
        for (const MessageAction& action : m_ui->panel().takeMessageActions()) {
            switch (action.kind) {
            case MessageAction::Kind::Open:
                if (m_messages.shown() == action.slot) {
                    m_messages.close();
                    play(false);
                } else {
                    m_messages.open(action.slot);
                    m_noticesOpen = false; // the message and the log share one place
                    setChatOpen(false, false);
                    play(true);
                }
                break;
            case MessageAction::Kind::Remove:
                m_messages.remove(action.slot);
                m_session.setDeletedMessages(m_messages.deleted());
                break;
            case MessageAction::Kind::Close:
                if (m_messages.isOpen()) {
                    m_messages.close();
                    play(false);
                }
                break;
            case MessageAction::Kind::Delete:
                if (const std::optional<std::size_t> open = m_messages.shown()) {
                    play(false);
                    m_messages.remove(*open);
                    m_session.setDeletedMessages(m_messages.deleted());
                }
                break;
            }
        }
    }

    // Remake's MessageLog_ShowMessage: marks `row` read and, while its group lives or its house stands,
    // selects it and centres the camera on it (a house on its entrance); a gone entity's entry centres on the
    // tile it was posted at when `centreOnDead`.
    void MatchScreen::showNotice(std::size_t row, bool centreOnDead) {
        if (row >= m_notices.entries().size()) {
            return;
        }
        m_notices.markRead(row);
        const NoticeLog::Entry& entry = m_notices.entries()[row];
        sim::TilePos tile = entry.tile;
        if (!entry.house.empty()) {
            if (const auto entrance = houseEntrance(m_session.world(), entry.house)) {
                m_input.selectHouse(entry.house);
                tile = *entrance;
            } else if (!centreOnDead) {
                return;
            }
        } else if (const auto leader = groupLeader(m_session.world(), entry.group)) {
            m_input.select(GroupSelection{entry.group, leader->first});
            tile = leader->second;
        } else if (!centreOnDead) {
            return;
        }
        m_input.centreCamera(static_cast<float>(tile.x) + 0.5F, static_cast<float>(tile.y) + 0.5F, m_map);
    }

    void MatchScreen::setChat(menu::ChatLog& log, menu::LobbyPlayers players) {
        if (m_ui == nullptr || !m_session.isNetworkMatch()) {
            return;
        }
        m_chatPlayers = std::move(players);
        if (m_chatLog == &log) {
            return;
        }
        const bool firstAttachment = m_chatLog == nullptr;
        m_chatLog = &log;
        m_ui->panel().setChatLog(log);
        if (!log.unsent.empty()) {
            setChatOpen(true); // the player was typing in the lobby
        }
        if (firstAttachment) {
            postPlayerNotice(sim::kNoHand, kGameStartedText);
        }
    }

    void MatchScreen::setChatOpen(bool open, bool audible) {
        if (open == m_chatOpen) {
            return;
        }
        m_chatOpen = open;
        if (open) {
            m_chatUnread = 0;
            m_messages.close();
            m_noticesOpen = false;
        }
        if (audible && m_sound != nullptr) {
            m_sound->playChat(open ? SoundDirector::ChatCue::Open : SoundDirector::ChatCue::Close);
        }
    }

    void MatchScreen::onChatLine(menu::ChatMode mode) {
        notifyChatLine(mode == menu::ChatMode::All ? SoundDirector::ChatCue::Arrive
                                                   : SoundDirector::ChatCue::Team);
    }

    void MatchScreen::onSystemChatLine() {
        notifyChatLine(SoundDirector::ChatCue::System);
    }

    void MatchScreen::notifyChatLine(SoundDirector::ChatCue cue) {
        if (!m_chatOpen) {
            ++m_chatUnread;
        }
        if (m_sound != nullptr) {
            m_sound->playChat(cue);
        }
        m_window.requestAttention();
    }

    void MatchScreen::applyChatActions() {
        if (m_ui == nullptr) {
            return;
        }
        for (ChatAction& action : m_ui->panel().takeChatActions()) {
            switch (action.kind) {
            case ChatAction::Kind::Toggle:
                setChatOpen(!m_chatOpen);
                if (m_chatOpen) {
                    m_ui->panel().focusChat();
                }
                break;
            case ChatAction::Kind::Close:
                setChatOpen(false);
                break;
            case ChatAction::Kind::Post:
                // A guest that lost its link has nobody to send to; the post would only vanish.
                if (m_waitMode != WaitMode::Reconnecting) {
                    m_chatPosts.push_back(std::move(action));
                }
                break;
            }
        }
    }

    // The message log clicks: the icon opens and closes the panel (and closes a script message), a left
    // click on a row marks it read and, while its group lives, selects it and centres the camera on it, a
    // right click only marks it read.
    void MatchScreen::applyNoticeActions() {
        if (m_ui == nullptr) {
            return;
        }
        const auto play = [this](bool open) {
            if (m_sound != nullptr) {
                m_sound->playMessageWindow(open);
            }
        };
        for (const NoticeAction& action : m_ui->panel().takeNoticeActions()) {
            switch (action.kind) {
            case NoticeAction::Kind::Toggle:
                m_noticesOpen = !m_noticesOpen;
                if (m_noticesOpen) {
                    m_messages.close();
                    setChatOpen(false, false);
                    m_notices.markSeen();
                }
                play(m_noticesOpen);
                break;
            case NoticeAction::Kind::Close:
                if (m_noticesOpen) {
                    m_noticesOpen = false;
                    play(false);
                }
                break;
            case NoticeAction::Kind::Select:
                // A dead group's row only marks the notice as read.
                showNotice(action.row, false);
                break;
            case NoticeAction::Kind::Read:
                m_notices.markRead(action.row);
                break;
            }
        }
        m_session.setNotices(m_notices);
    }

    // First: the layout and the input state below are those after the events of this frame.
    void MatchScreen::phaseWindow() {
        m_window.pollEvents();
        updateLayout();
    }

    // Right after polling, so the elapsed time covers the whole previous frame.
    MatchScreen::FrameContext MatchScreen::beginFrame() {
        const std::int64_t nowNs = m_clock.nowNs();
        const std::int64_t elapsedNs = nowNs - m_previousNs;
        m_previousNs = nowNs;
        // Edge panning follows the OS pointer on the screen, which input.pointer() does not
        // report once it left the window.
        return {nowNs, elapsedNs, &m_window.input(),
                ScreenPointer{m_window.screenPointer(), m_window.screenBounds()}};
    }

    // Before the ticks: the speed keys set the multiplier the ticks use, and the commands the
    // input issues are queued into them.
    void MatchScreen::phaseInput(const FrameContext& frame) {
        const platform::Input& input = *frame.input;
        // A text field with focus takes the keys: the hotkeys below and in GameInput see none, Esc excepted.
        // The close question takes every key; only Esc answers it.
        const bool asking = paused(PauseSource::Question);
        const bool typing = !asking && m_ui != nullptr && m_ui->panel().textFocus();
        // Esc closes an open message first so that the same key press cannot dismiss another panel.
        const bool messageEsc =
            m_ui != nullptr && m_messages.isOpen() && input.wasPressed(platform::Key::Escape);
        const bool noticeEsc =
            m_ui != nullptr && !messageEsc && m_noticesOpen && input.wasPressed(platform::Key::Escape);
        const bool chatEsc = m_ui != nullptr && !messageEsc && !noticeEsc && m_chatOpen &&
                             input.wasPressed(platform::Key::Escape);
        if (typing && !messageEsc && !noticeEsc && !chatEsc) {
            m_ui->panel().updateText(input);
        }
        // Enter opens the chat and puts the cursor in its field, in a network match only; it is not a hotkey
        // of the game, and a typing player's Enter posts instead.
        if (m_ui != nullptr && m_chatLog != nullptr && !typing && !asking && !m_results &&
            input.wasPressed(platform::Key::Enter)) {
            setChatOpen(true);
            m_ui->panel().focusChat();
        }
        const bool keysTaken = asking || typing || messageEsc || noticeEsc || chatEsc;
        const platform::Input keyless = keysTaken ? input.withoutKeys() : platform::Input{};
        const platform::Input& hotkeys = keysTaken ? keyless : input;
        // Join mode and the build tab handle Esc before the menu. Without a UI, Esc closes the game.
        if (asking) {
            if (input.wasPressed(platform::Key::Escape)) {
                setPause(PauseSource::Question, false);
            }
        } else if (messageEsc) {
            m_messages.close();
            if (m_sound != nullptr) {
                m_sound->playMessageWindow(false);
            }
        } else if (noticeEsc) {
            m_noticesOpen = false;
        } else if (chatEsc) {
            setChatOpen(false);
        } else if (input.wasPressed(platform::Key::Escape) && !m_input.buildOpen() && !m_input.joining()) {
            if (m_ui != nullptr) {
                m_ui->panel().backMenuPage();
            } else {
                m_window.requestClose();
            }
        }
        // P owns the Key source only; it is ignored while the mission-end popup or results are open.
        if (hotkeys.wasPressed(platform::Key::P) && !paused(PauseSource::Hold) &&
            !paused(PauseSource::Results)) {
            setPause(PauseSource::Key, !paused(PauseSource::Key));
        }
        // Space, also while paused: the latest attack alert first, untouched; else
        // the newest unread notice, read and shown, which also stops the log icon flashing.
        if (m_ui != nullptr && !blocksInput() && hotkeys.wasPressed(platform::Key::Space)) {
            if (const std::optional<sim::TilePos> alert = m_alerts.latestTile()) {
                m_input.centreCamera(static_cast<float>(alert->x) + 0.5F, static_cast<float>(alert->y) + 0.5F,
                                     m_map);
            } else if (const std::optional<std::size_t> row = m_notices.newestUnread()) {
                showNotice(*row, true);
                m_notices.markSeen();
                m_session.setNotices(m_notices);
            }
        }
        if (m_ui != nullptr) {
            // The popups centre in the logical window (the UI's pixels).
            const platform::FramebufferSize framebuffer = m_window.framebufferSize();
            const platform::FramebufferSize size{framebuffer.width * 100 / m_uiScale,
                                                 framebuffer.height * 100 / m_uiScale};
            m_ui->panel().setMatchInfo(m_mapName, m_session.world().tickCount());
            m_ui->panel().setGoalRows(
                describeGoals(m_session.world(), viewHand(), m_ui->panel().texts()),
                describeGoalsBanner(m_session.world(), viewHand(), m_ui->panel().texts()));
            std::string messageText;
            if (const std::optional<std::size_t> open = m_messages.shown()) {
                const std::span<const sim::MessageLogEntry> log =
                    localMessages(m_session.world(), viewHand());
                messageText = m_missionTexts.text(log[m_messages.items()[*open]].text);
            }
            // The chat icon sits lowest of all, so it is placed first: it moves the other icons up a cell.
            // The count blinks like the message log's icon.
            constexpr std::int64_t kBlinkNs = 100'000'000;
            m_ui->panel().showChat(m_chatLog != nullptr ? &m_chatPlayers : nullptr, m_chatOpen, m_chatUnread,
                                   frame.nowNs / kBlinkNs % 10 >= 5, size.height);
            // The log icon sits above it and pushes the script icons up by one cell.
            m_ui->panel().showMessages(m_messages.items().size(), m_messages.shown(), messageText,
                                       size.height, m_notices.entries().empty() ? 0 : 1);
            std::array<NoticeRow, NoticeLog::kCapacity> rows{};
            for (std::size_t i = 0; i < m_notices.entries().size(); ++i) {
                const NoticeLog::Entry& entry = m_notices.entries()[i];
                rows[i] = {.text = entry.text, .group = entry.house.empty(), .read = entry.read};
            }
            // Use wall time so the notice icon keeps blinking at the same pace at any game speed.
            constexpr std::int64_t kFlashUpdateNs = 100'000'000;
            const bool flash =
                m_notices.hasUnseen() && !m_noticesOpen && frame.nowNs / kFlashUpdateNs % 10 >= 5;
            m_ui->panel().showNoticeLog(std::span<const NoticeRow>(rows.data(), m_notices.entries().size()),
                                        m_noticesOpen, flash, size.height);
            WaitInfo wait;
            wait.mode = m_waitMode;
            if (waiting() && wait.mode == WaitMode::Others) {
                // Wall clock from the frame the overlay first showed, restarted by the next wait.
                m_waitStartNs = m_waitStartNs.value_or(frame.nowNs);
                const std::vector<std::uint8_t> hands = m_session.waitedHands();
                wait.names = joinWaitNames(hands, m_playerNames);
                wait.secondsLeft = waitSecondsLeft(frame.nowNs - *m_waitStartNs);
                wait.canDrop = !m_session.isGuest() || m_guestCanDrop;
            } else {
                m_waitStartNs.reset();
            }
            const HaltState halt =
                wait.mode != WaitMode::Others && waiting()
                    ? HaltState::Waiting
                    : chooseHalt(desynced(), paused(PauseSource::Key), waiting(), paused(PauseSource::Hold));
            m_ui->panel().showHalt(halt, blocksInput(), m_session.matchOutcome() == sim::HandOutcome::Won,
                                   size.width, size.height, wait,
                                   halt == HaltState::Desync ? desyncText() : std::string());
            m_ui->panel().showSettings(size.width, size.height);
            ResultsCharts charts;
            charts.world = &m_session.world();
            charts.localHand = viewHand();
            // The chart period is the mission mode's (150 ticks to build, 30 to fight).
            charts.fight = m_session.world().chartPeriod() == content::kFightChartPeriod;
            charts.showAI = m_results == ResultsKind::Won ||
                            (m_session.world().handOutcome(charts.localHand) == sim::HandOutcome::Won);
            for (std::uint8_t hand = 0; hand < sim::kMaxPlayers; ++hand) {
                charts.colors[hand] = m_session.playerColor(hand).value_or(data::Rgb8{255, 255, 255});
            }
            // A campaign save played from the editor ends back there, so it offers no way on to the campaign.
            m_ui->panel().setCampaignResults(m_campaign.has_value() && m_origin != MatchOrigin::Editor);
            m_ui->panel().setLobbyResults(m_origin == MatchOrigin::Lobby);
            m_ui->panel().showResults(m_results, m_restart.has_value(),
                                      m_session.world().handStats(viewHand()), charts, size.width,
                                      size.height);
            m_ui->panel().showCloseQuestion(paused(PauseSource::Question), size.width, size.height);
        }
        const auto selectedBefore = m_input.selection();
        const auto citizenBefore = m_input.unitSelection();
        m_input.setMinimapFit(&m_minimap.fit());
        const auto chatLinesBefore = m_chatLog != nullptr ? m_chatLog->addedCount() : 0;
        std::function<bool(bool)> layerPanel;
        if (MatchGizmo* gizmo = m_session.gizmo(); gizmo != nullptr && m_ui != nullptr) {
            layerPanel = [this, gizmo, &hotkeys](bool uiCaptured) {
                const int logicalWidth = m_window.framebufferSize().width * 100 / m_uiScale;
                return gizmo->updatePanel(hotkeys, m_ui->assets(), m_ui->texts(), logicalWidth, m_uiScale,
                                          uiCaptured);
            };
        }
        m_input.update(hotkeys, static_cast<float>(frame.elapsedNs) * 1.0e-9F,
                       m_session.world().terrainView(), m_map, m_session, m_ui ? &m_ui->panel() : nullptr,
                       frame.screen, !blocksInput() && mayCommand(), layerPanel);
        // The edit can append a warning for a departed whisper recipient. Posts enter the log on delivery.
        if (m_chatLog != nullptr && m_chatLog->addedCount() != chatLinesBefore) {
            onSystemChatLine();
        }
        applyMessageActions();
        applyNoticeActions();
        applyChatActions();
        if (m_ui != nullptr) {
            if (const std::optional<bool> quit = m_ui->panel().takeCloseAnswer()) {
                if (*quit) {
                    surrenderAsGuest();
                    m_leaveForClose = true;
                } else {
                    setPause(PauseSource::Question, false);
                }
            }
        }
        if (m_ui != nullptr && m_saver->canSave()) {
            if (const std::optional<std::string> name = m_ui->panel().takeSaveRequest();
                name && saveNamed(*name)) {
                m_lastSaveName = *name;
                m_ui->panel().setLastSaveName(m_lastSaveName);
                m_ui->panel().closeMenuPage();
            }
        }
        if (m_ui != nullptr && m_loadPath.empty()) {
            m_loadPath = m_ui->panel().takeLoadRequest();
        }
        // Use the current wait list because a player can return while the confirmation is open.
        if (m_ui != nullptr && m_ui->panel().takeDropRequest()) {
            if (!m_session.isGuest()) {
                const std::vector<host::LostPeer> waited =
                    m_session.host().waitedPeers(m_session.world().tickCount());
                m_dropped.insert(m_dropped.end(), waited.begin(), waited.end());
            } else if (m_guestCanDrop && m_waitMode == WaitMode::Others) {
                m_guestDrops = m_session.waitedHands();
            }
        }
        if (m_ui != nullptr && m_ui->panel().takeVoteRequest()) {
            m_returnVoteRequested = true;
            m_ui->panel().setReturnVoteButton(false);
        }
        const MenuChoice menuChoice = m_ui != nullptr ? m_ui->panel().takeMenuChoice() : MenuChoice::None;
        if (menuChoice == MenuChoice::Quit) {
            m_quitDuringLinkLoss = m_waitMode != WaitMode::Others;
            // The host's quit ends the match for everyone and needs no surrender.
            surrenderAsGuest();
            const std::optional<sim::HandOutcome> outcome = m_session.matchOutcome();
            openResults(outcome == sim::HandOutcome::Won    ? ResultsKind::Won
                        : outcome == sim::HandOutcome::Lost ? ResultsKind::Lost
                                                            : ResultsKind::Canceled);
        } else if (menuChoice == MenuChoice::Statistics) {
            openResults(ResultsKind::Playing);
        } else if (menuChoice == MenuChoice::ReturnToEditor) {
            m_ended = MatchResult::Quit;
        }
        if (m_ui != nullptr && m_results) {
            switch (m_ui->panel().takeResultsChoice()) {
            case ResultsChoice::Restart:
                m_restarting = m_restart.has_value();
                break;
            case ResultsChoice::Continue:
                m_continued = true;
                [[fallthrough]];
            case ResultsChoice::ReturnToEditor: // the same end as Back, so a won campaign save is recorded
            case ResultsChoice::Back:
                if (*m_results == ResultsKind::Playing) { // Back to game: the match goes on
                    m_results.reset();
                    setPause(PauseSource::Results, false);
                    break;
                }
                m_ended = *m_results == ResultsKind::Won    ? MatchResult::Won
                          : *m_results == ResultsKind::Lost ? MatchResult::Lost
                                                            : MatchResult::Quit;
                break;
            case ResultsChoice::None:
                break;
            }
        }
        // A new selection of the local hand speaks; an ally's or enemy's never selects.
        const auto uiSounds = m_input.takeUiSounds();
        if (m_sound != nullptr) {
            for (const auto& sound : uiSounds) {
                m_sound->playUi(sound.ordinal, sound.gain);
            }
            if (m_input.selection() && m_input.selection() != selectedBefore) {
                m_sound->onSelect(m_session.world(), m_input.selection()->member);
            } else if (!m_input.unitSelection().empty() && m_input.unitSelection() != citizenBefore) {
                m_sound->onSelect(m_session.world(), m_input.unitSelection());
            }
        }
        if (m_ui != nullptr && paused(PauseSource::Hold)) {
            switch (m_ui->panel().takeHoldChoice()) {
            case HoldChoice::Continue:
                setPause(PauseSource::Hold, false);
                break;
            case HoldChoice::Results:
                setPause(PauseSource::Hold, false);
                openResults(endResult() == MatchResult::Won ? ResultsKind::Won : ResultsKind::Lost);
                break;
            case HoldChoice::None:
                break;
            }
        }
        // Temporary fog animation panel: F9 shows it in the title, F10 and F11
        // cycle.
        if (!blocksInput()) {
            FogAnimation& fog = m_session.fogAnimation();
            if (hotkeys.wasPressed(platform::Key::F9)) {
                fog.togglePanel();
            }
            if (hotkeys.wasPressed(platform::Key::F10)) {
                fog.cycle(FogAnimation::Explore);
            }
            if (hotkeys.wasPressed(platform::Key::F11)) {
                fog.cycle(FogAnimation::Grey);
            }
        }
        if (!blocksInput() && hotkeys.wasPressed(platform::Key::F12)) {
            m_devReturnRequested = true;
        }
        // Only the game clock is scaled; the camera above keeps real time. The speed keys work in the P
        // pause too: they set the speed the ticks run at after the resume.
        for (const platform::Key key :
             {platform::Key::F5, platform::Key::F6, platform::Key::F7, platform::Key::F8}) {
            if (!blocksInput() && hotkeys.wasPressed(key)) {
                static_cast<void>(
                    m_session.requestSpeed(nextSpeed(m_session.speed(), key, m_session.startSpeed())));
            }
        }
    }

    // After the input, which set the speed and the pending command; the events below come from here.
    void MatchScreen::phaseSimulation(const FrameContext& frame) {
        if (!maySimulate()) {
            m_session.holdFrame(); // phaseEvents would deliver the last frame's events again
            return;
        }
        GameSession::AfterTick autosaveDue;
        if (m_saver->canSave()) {
            autosaveDue = [this](std::uint32_t tick) {
                if (tick % kAutosaveInterval == 0) {
                    autosaveNow();
                }
            };
        }
        if (m_session.advance(frame.elapsedNs, autosaveDue)) {
            m_input.onTerrainHeightChanged(m_session.world().terrainView());
        }
        if (m_session.outcomeHeld()) {
            if (m_ui != nullptr) {
                m_pauseSources.set(static_cast<std::size_t>(PauseSource::Hold));
            } else { // no popup to show: the match ends at the decision, as before
                m_ended = endResult();
            }
        } else if (m_ui != nullptr && !m_decisionShown && !m_results && m_session.matchOutcome() &&
                   m_session.multiplayer()) {
            // The host refused the hold: the others play on, so only the popup shows, once. Not over the
            // results page: a quitting player's own surrender turns his hand Lost a few ticks after he left.
            m_decisionShown = true;
            m_pauseSources.set(static_cast<std::size_t>(PauseSource::Hold));
        }
    }

    MatchResult MatchScreen::endResult() const {
        return *m_session.matchOutcome() == sim::HandOutcome::Won ? MatchResult::Won : MatchResult::Lost;
    }

    std::string MatchScreen::desyncText() const {
        std::string text = m_ui->panel().texts().text(data::kTextDesync);
        if (const std::size_t at = text.find("%d"); at != std::string::npos) {
            text.replace(at, 2, std::to_string(m_session.desync()->ticks));
        }
        if (m_diagnosticSave) {
            const data::LocalizedTexts& texts = m_ui->panel().texts();
            text += '|';
            text += m_diagnosticSave->empty() ? texts.text(data::kTextDiagnosticSaveFailed)
                                              : texts.text(data::kTextDiagnosticSave, *m_diagnosticSave);
        }
        return text;
    }

    void MatchScreen::showDesync(const net::DesyncNotice& notice, const DiagnosticSave& writeSave) {
        if (m_session.desync()) {
            return;
        }
        m_session.setDesync(notice);
        if (writeSave) {
            m_diagnosticSave = writeSave(m_session, m_input.camera());
        }
    }

    // After the ticks: it shows the verdict and the tick count they produced.
    void MatchScreen::phaseStatus(const FrameContext& frame) {
        if (!m_verdictTitled && !m_session.expectVerdict().empty()) {
            m_title.setLead(m_session.expectVerdict());
            m_verdictTitled = true;
        }
        // Paused: the game time stays, and the label follows the speed keys.
        if (m_ui && !blocksInput()) {
            m_ui->panel().showSpeed(m_session.speed(), m_session.startSpeed(), m_session.world().tickCount(),
                                    frame.nowNs);
        }
    }

    void MatchScreen::postPlayerNotice(std::uint8_t hand, std::uint32_t text) {
        postPlayerNotice(hand, text, std::nullopt);
    }

    void MatchScreen::postPlayerNotice(std::uint8_t hand, std::uint32_t text,
                                       std::optional<std::uint8_t> needed) {
        if (m_chatLog == nullptr) {
            return;
        }
        const data::LocalizedTexts& texts = m_ui->panel().texts();
        std::string line = texts.text(needed == 0 ? kNoticeVotePassedText : text);
        if (hand != sim::kNoHand) {
            if (const std::size_t nameAt = line.find("%s"); nameAt != std::string::npos) {
                if (needed && *needed > 0) {
                    if (const std::size_t countAt = line.find("%s", nameAt + 2);
                        countAt != std::string::npos) {
                        line.replace(countAt, 2, std::to_string(*needed));
                    }
                }
                const std::string& name = playerName(hand);
                const std::optional<data::Rgb8> color = m_session.playerColor(hand);
                const std::uint32_t abgr = color ? 0xFF000000U | static_cast<std::uint32_t>(color->r) |
                                                       static_cast<std::uint32_t>(color->g) << 8 |
                                                       static_cast<std::uint32_t>(color->b) << 16
                                                 : 0U;
                line.replace(
                    nameAt, 2,
                    menu::coloredName({.text = name.empty() ? handOwnerName(hand, viewHand(), texts) : name,
                                       .colorAbgr = abgr}));
            }
        }
        m_chatLog->addLine(std::move(line));
        onSystemChatLine();
    }

    void MatchScreen::postVoteState(const net::VoteState& state) {
        if (state.outcome == net::VoteOutcome::Failed) {
            postPlayerNotice(sim::kNoHand, kNoticeVoteFailedText);
            if (m_ui != nullptr) {
                m_ui->panel().setReturnVoteButton(true);
            }
            return;
        }
        // A passed vote that no cast caused (a recount) names nobody; the return that follows shows it.
        if (state.hand == sim::kNoHand) {
            return;
        }
        postPlayerNotice(state.hand, kNoticeVoteText, state.needMore);
        if (state.hand == viewHand() && m_ui != nullptr) {
            m_ui->panel().setReturnVoteButton(false);
        }
    }

    // After the ticks, whose events it takes; the selection is validated only after the events
    // that may have removed its units.
    void MatchScreen::phaseEvents() {
        m_input.onEvents(m_session.world(), m_session.frameEvents());
        const std::vector<sim::Command> issued = m_session.takeIssued();
        // A defeated player can still read new script messages and hears their horn.
        const std::size_t delivered = m_messages.sync(localMessages(m_session.world(), viewHand()).size());
        if (delivered > 0 && m_sound != nullptr) {
            m_sound->playMessageNotice(4.0F);
        }
        // A multiplayer match keeps running through results, so chat lets every player follow each hand's
        // outcome, including after their own defeat.
        if (m_ui != nullptr && m_session.multiplayer()) {
            for (const sim::WorldEvent& event : m_session.frameEvents()) {
                if (const auto* won = std::get_if<sim::HandWon>(&event)) {
                    postPlayerNotice(won->hand, kNoticeHandWonText);
                } else if (const auto* lost = std::get_if<sim::HandLost>(&event)) {
                    postPlayerNotice(lost->hand, kNoticeHandLostText);
                } else if (const auto* dropped = std::get_if<sim::HandDropped>(&event)) {
                    postPlayerNotice(dropped->hand, kNoticeHandQuitText);
                }
            }
        }
        // A defeated player's buildings and troops no longer need their attention.
        if (m_ui != nullptr && m_session.world().handOutcome(viewHand()) != sim::HandOutcome::Lost) {
            const sim::World& world = m_session.world();
            const std::uint8_t hand = viewHand();
            const auto addHouse = [&](sim::EntityId<sim::House> house, std::uint32_t text) {
                if (text != 0) {
                    m_notices.add(house, houseEntrance(world, house).value_or(sim::TilePos{}), text);
                }
            };
            for (const sim::WorldEvent& event : m_session.frameEvents()) {
                if (const auto* hungry = std::get_if<sim::TroopHungry>(&event);
                    hungry != nullptr && hungry->hand == hand) {
                    const auto leader = groupLeader(world, hungry->group);
                    m_notices.add(hungry->group, leader ? leader->second : sim::TilePos{}, kNoticeHungryText);
                } else if (const auto* unstaffed = std::get_if<sim::HouseUnstaffed>(&event);
                           unstaffed != nullptr && unstaffed->owner == hand) {
                    const auto& types = world.houseTypes().types;
                    addHouse(unstaffed->house,
                             unstaffed->type < types.size() ? types[unstaffed->type].unoccupiedText : 0U);
                } else if (const auto* exhausted = std::get_if<sim::HouseExhausted>(&event);
                           exhausted != nullptr && exhausted->owner == hand) {
                    addHouse(exhausted->house, exhaustedText(world, *exhausted));
                } else if (const auto* done = std::get_if<sim::WareOrderCompleted>(&event);
                           done != nullptr && done->owner == hand) {
                    addHouse(done->house, kNoticeOrderDoneText);
                }
            }
        }
        if (m_noticesOpen) {
            m_notices.markSeen(); // Remake refreshes the open panel, which counts as seen
        }
        m_session.setNotices(m_notices);
        if (m_sound != nullptr) { // a paused frame holds no events
            m_sound->onOrders(issued, m_session.world());
            m_sound->onFrame(m_session.frameEvents(), m_session.frameEventTicks(), m_session.world(),
                             viewHand(), m_input.camera().centreX, m_input.camera().centreY);
            // The flat map view, as Remake's minimap clip: hills lifting tiles into view are not counted.
            const Camera& camera = m_input.camera();
            const VisibleTiles visible = visibleTiles(camera, m_map.size);
            const AlertView view{.x0 = visible.x0, .y0 = visible.y0, .x1 = visible.x1, .y1 = visible.y1};
            for (const sim::AlertKind kind :
                 m_alerts.onFrame(m_session.frameEvents(), m_session.frameEventTicks(), viewHand(),
                                  m_session.world().tickCount(), view)) {
                m_sound->playAlert(kind, m_session.world().tickCount());
            }
        }
        m_input.afterTicks(m_session, m_ui ? &m_ui->panel() : nullptr);
        m_input.validateSelection(m_session.world());
    }

    // After the selection and march state are final for this frame.
    void MatchScreen::phaseCursor(const FrameContext& frame) {
        m_input.march().syncCursor(m_window, m_ui != nullptr);
        m_window.setCursorConfined(cursorConfinement());
        if (m_ui) {
            m_ui->showCursor(m_window, cursorKind(*frame.input, frame.screen));
        }
    }

    // Last: it draws the state of the phases above, then presents it.
    void MatchScreen::phaseRender() {
        render();
        m_window.swapBuffers();
    }

    // The map view of this frame, from the framebuffer as it is after polling the events.
    void MatchScreen::updateLayout() {
        const platform::FramebufferSize framebuffer = m_window.framebufferSize();
        if (framebuffer.width <= 0 || framebuffer.height <= 0) {
            return; // minimised: keep the map view
        }
        if (m_ui) {
            m_uiScale = m_ui->frameScale(framebuffer);
            m_ui->panel().setScale(m_uiScale);
            m_ui->panel().relayout(framebuffer.height * 100 / m_uiScale);
        }
        m_map = makeMapRect(framebuffer, m_ui != nullptr, m_uiScale);
    }

    // The pointer stays in the window for the whole map drag and for a troop direction choice, as in
    // KaM Remake; the drag keeps it one pixel off the border.
    std::optional<int> MatchScreen::cursorConfinement() const noexcept {
        if (const std::optional<int> drag = dragConfinement(m_input.camera())) {
            return drag;
        }
        return m_input.march().active() ? std::optional<int>(0) : std::nullopt;
    }

    // Drag while the middle button moves the map, a scroll arrow at a screen edge (the same test as
    // the panning), Attack over an enemy of the selected group, Info over a unit or house of the
    // local hand, else the arrow.
    CursorKind MatchScreen::cursorKind(const platform::Input& input, const ScreenPointer& screen) const {
        if (const CursorKind view = mapViewCursor(m_input.camera(), input.focused(), screen);
            view != CursorKind::Default) {
            return view;
        }
        if (const auto join = m_input.joinCursor()) {
            return *join ? CursorKind::JoinYes : CursorKind::JoinNo;
        }
        if (m_input.overEnemy()) {
            return CursorKind::Attack;
        }
        return selectCursor(m_input.overOwnUnit() || m_input.overOwnHouse());
    }

    void MatchScreen::render() {
        const platform::FramebufferSize size = m_window.framebufferSize();
        glViewport(0, 0, size.width, size.height);
        glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        if (size.width > 0 && size.height > 0) {
            // The build cursor under the mouse, from the tile the build click uses.
            const PendingPlans pending(m_session.world(), m_session.pendingQueue());
            std::vector<CursorMark> marks;
            if (m_input.buildOpen() && m_input.hover()) {
                const sim::TilePos tile{m_input.hover()->tileX, m_input.hover()->tileY};
                marks = cursorOverlay(m_session.world(), pending, viewHand(), m_input.buildMode(),
                                      m_input.buildHouse(), tile, m_input.dragErase());
            }
            m_session.draw(m_map, m_input.camera().terrainCamera(),
                           m_input.selection() ? m_input.selection()->group : sim::EntityId<sim::Group>{},
                           m_input.houseSelection(), marks, viewHand(), pending);
            // After the world, with its own whole-window viewport.
            if (m_ui) {
                const sim::World& world = m_session.world();
                const MatchGizmo* gizmo = m_session.gizmo();
                const gizmo::Registry* layers = gizmo != nullptr ? &gizmo->registry() : nullptr;
                const MinimapRebuildKey key{.tickBucket = static_cast<std::uint32_t>(world.tickCount() / 10),
                                            .hand = viewHand(),
                                            .fogMode = world.fog().mode(),
                                            .uiScale = m_uiScale,
                                            .windowWidth = size.width,
                                            .windowHeight = size.height,
                                            .imageSize = m_ui->minimapImageSize(),
                                            .tintRevision = layers != nullptr ? layers->revision() : 0};
                if (m_minimap.needsRebuild(key)) {
                    std::array<data::Rgb8, sim::kMaxPlayers> colours{};
                    for (std::uint8_t hand = 0; hand < sim::kMaxPlayers; ++hand) {
                        colours[hand] = m_session.playerColor(hand).value_or(data::Rgb8{});
                    }
                    m_minimap.rebuild(world, m_session.seenTerrain(), m_session.tileLooks(), key, colours,
                                      gizmoMinimapTint(layers,
                                                       {&world.terrain(), &world.passability(), &world},
                                                       m_session.multiplayer()));
                    m_ui->setMinimapImage(key.imageSize, m_minimap.rgba());
                }
                // Every frame, outside the 10-tick image, so it follows the camera and a paused match.
                m_ui->setMinimapView(minimapCameraEdges(m_minimap.fit(), m_input.camera(), m_map.size));
                m_ui->draw({size.width, size.height}, m_input.march().image(),
                           gizmo != nullptr ? gizmo->panelTree() : nullptr);
            }
        }
    }

}
