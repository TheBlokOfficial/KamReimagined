#pragma once

#include "game_input.hpp"
#include "game_session.hpp"
#include "game_ui.hpp"
#include "map_view.hpp"
#include "match_origin.hpp"
#include "message_stack.hpp"
#include "minimap.hpp"
#include "notice_log.hpp"
#include "screen.hpp"
#include "sound_director.hpp"
#include "transition.hpp"
#include "transition_latch.hpp"

#include <kr/data/localized_texts.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/alert_tracker.hpp>
#include <kr/menu/lobby_players.hpp>
#include <kr/menu/menu.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/window.hpp>

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace kr::game {

    // Frames per second and tick count in the title bar, refreshed about once per second, plus a status
    // text (edit mode, hover) that is shown as soon as it changes.
    class TitleStats {
    public:
        explicit TitleStats(std::string baseTitle) : m_baseTitle(std::move(baseTitle)) {}

        void onFrame(platform::Window& window, std::int64_t nowNs, std::int64_t tickCount,
                     std::string status);

        // Text that leads the title from now on, shown with the next refresh. It goes first because a
        // long scenario description gets cut off at the end of the title bar.
        void setLead(const std::string& text) { m_lead = text + " | "; }

        // Starts over with another base title: no lead, no status, counters from zero.
        void restart(std::string baseTitle) { *this = TitleStats(std::move(baseTitle)); }

    private:
        std::string m_lead;
        std::string m_baseTitle;
        std::string m_status;
        std::int64_t m_fps = 0;
        std::int64_t m_tickCount = 0;
        std::int64_t m_framesSinceRefresh = 0;
        std::int64_t m_refreshStartNs = 0;
    };

    struct MatchScreenOptions {
        // Outline the tile under the mouse for the terrain editor. Whether edits are accepted is the input's
        // own option (GameInput::Options::terrainEditor), which a network match turns off.
        bool terrainEditor = false;
    };

    // What a match screen borrows from the shell, which outlives it.
    struct MatchHost {
        platform::Window& window;
        platform::Clock& clock;
        TitleStats& title;
        GameUi* ui; // null: a UI file is missing, the world has the whole window
        MatchScreenOptions options;
        const data::MinimapSettings& minimapSettings;
        const MinimapColours& minimapColours;       // minimap colour tables
        const std::vector<std::uint8_t>& kindWater; // per terrain kind, non-zero for water
        SoundDirector* sound = nullptr;             // null: silent run or no sound bank
        std::string mapName;                        // shown on the Menu page; empty when the match has none
        data::LocalizedTexts missionTexts;   // the mission's own libx in the UI language; empty without one
        std::filesystem::path saveDirectory; // where the Save page lists and writes this match's saves
        std::optional<std::uint64_t> rulesFingerprint; // empty: saves cannot be checked
        std::string lastSaveName;                      // the Save page's name field; empty: none yet
        data::Settings* settings = nullptr; // the live settings the panel's form edits; null: no form
    };

    // One running match with its input: the frame of the match phases. Building it leaves the shared panel,
    // title and cursor untouched; onEnter() takes them over and onLeave() gives them up.
    class MatchScreen final : public Screen {
    public:
        // Writes an autosave of the session as it is now, with the player's camera; the shell's. Not const:
        // a save first seals the intents in flight (GameSession::sealForSave()).
        using Autosave = std::function<void(GameSession& session, const Camera& camera)>;

        // Writes the session as the named save (the Save page's request); false when it could not be written.
        using SaveAs =
            std::function<bool(const std::string& name, GameSession& session, const Camera& camera)>;

        // `autosave`, if set, runs at tick 0 for solo matches and after each multiple of
        // kAutosaveInterval. `saveAs` empty: the match cannot be saved by hand and the Save button is off.
        MatchScreen(const MatchHost& host, GameSession session, const GameInput::Options& inputOptions,
                    const std::string& scenarioDescription, Autosave autosave = {}, SaveAs saveAs = {});

        // One frame, from polling the window to presenting. EndMatch once the player left the results
        // screen, Restart when they asked for it there, LoadSave from the sidebar. Once finished() it
        // simulates, writes and draws nothing and returns the latched transition.
        [[nodiscard]] Transition frame() override;
        // Ends the match with `transition` (TransitionLatch::set()); the screen is destroyed later, between
        // frames. Safe to call from inside this screen's frame.
        void finish(Transition transition) { m_latch.set(std::move(transition)); }
        [[nodiscard]] bool finished() const noexcept { return m_latch.get().has_value(); }
        void onEnter() override;
        void onLeave() override;
        [[nodiscard]] ui::ClickSound takeClickSound() override;
        [[nodiscard]] int takeTrackStep() override;
        void setTrackTitle(const std::string& title) override;

        // What the results screen's Restart button asks for; without it (--map, --scenario) there is no
        // button.
        void setRestart(Transition restart) { m_restart = std::move(restart); }
        // Where the match was started from (Menu until set) and its campaign mission, if it is one: the
        // results screen of a mission has Continue (to the campaign map), and a lobby match's Back says it
        // returns to the lobby.
        void setOrigin(MatchOrigin origin, std::optional<menu::CampaignRef> campaign) {
            m_origin = origin;
            m_campaign = std::move(campaign);
        }
        [[nodiscard]] MatchOrigin origin() const noexcept { return m_origin; }
        [[nodiscard]] const std::optional<menu::CampaignRef>& campaign() const noexcept { return m_campaign; }
        // The nickname of each hand's human, which the waiting overlay lists on the host machine.
        void setPlayerNames(std::array<std::string, sim::kMaxPlayers> names) {
            m_playerNames = std::move(names);
        }
        // The peers the host's player confirmed dropping from the waiting overlay since the last call; the
        // shell hands them to PeerRouter::dropPeer.
        [[nodiscard]] std::vector<host::LostPeer> takeDropped() { return std::exchange(m_dropped, {}); }
        // Takes the hands a remote owner confirmed dropping; the shell sends the requests to the server.
        [[nodiscard]] std::vector<std::uint8_t> takeGuestDrops() { return std::exchange(m_guestDrops, {}); }
        // The nickname of `hand`'s human, empty when unknown (setPlayerNames()).
        [[nodiscard]] const std::string& playerName(std::uint8_t hand) const {
            static const std::string kNone;
            return hand < m_playerNames.size() ? m_playerNames[hand] : kNone;
        }
        // Appends a local system chat line. The text may take a %s for the coloured name of `hand`;
        // kNoHand uses the text as given. Requires an attached chat log and does not enter the save.
        void postPlayerNotice(std::uint8_t hand, std::uint32_t text);
        // Formats a second %s with the number of votes needed. Zero uses the passed-vote text;
        // nullopt supplies only the player's name.
        void postPlayerNotice(std::uint8_t hand, std::uint32_t text, std::optional<std::uint8_t> needed);
        // Shows a return vote's new state in chat and keeps the menu's vote
        // button greyed from the local player's own vote until a vote fails.
        void postVoteState(const net::VoteState& state);
        // The local player clicked the vote button since the last call, once; the shell sends the vote.
        [[nodiscard]] bool takeReturnVote() noexcept { return std::exchange(m_returnVoteRequested, false); }
        // F12 was pressed since the last call, once; the shell acts on it in developer mode only, to send a
        // running network match back to the lobby without a vote.
        [[nodiscard]] bool takeDevReturn() noexcept { return std::exchange(m_devReturnRequested, false); }
        // A network match's chat: borrows the shell's `log` for the lifetime of the screen and keeps a copy
        // of the current room roster. Does nothing for a local match. The first
        // attachment opens the panel when the log holds an unsent text and posts "Game started".
        void setChat(menu::ChatLog& log, menu::LobbyPlayers players);
        // Notifies the player of a delivered post after it is added to the shared log.
        void onChatLine(menu::ChatMode mode);
        // The posts the player entered since the last call, once; the shell sends them to the room.
        [[nodiscard]] std::vector<ChatAction> takeChatPosts() { return std::exchange(m_chatPosts, {}); }
        // Writes the running match as the named save through the shell's writer (sealing the session's
        // intents in flight first); false when there is no writer or it failed.
        [[nodiscard]] bool saveNamed(const std::string& name) {
            return m_saveAs && m_saveAs(name, m_session, m_input.camera());
        }
        // Writes an autosave of the running match now through the shell's writer, at the world's tick
        // count; nothing when the match has none.
        void autosaveNow() {
            if (m_autosave) {
                m_autosave(m_session, m_input.camera());
            }
        }
        // The world's tick count, which a save taken now holds.
        [[nodiscard]] std::uint64_t worldTick() const noexcept { return m_session.world().tickCount(); }
        // The session's host (GameSession::host()); its address holds while the screen lives.
        [[nodiscard]] host::Host& matchHost() noexcept { return m_session.host(); }
        // A guest's match: keeps a turn the host sent until its tick (GameSession::pushTurn()).
        bool pushTurn(net::TurnBundle bundle) { return m_session.pushTurn(std::move(bundle)); }
        // A guest's first turn not yet run (GameSession::nextTurnKey()), read between frames when sending
        // Rejoin.
        [[nodiscard]] std::uint64_t nextTurnKey() const noexcept { return m_session.nextTurnKey(); }
        // Rebinds the guest session to the accepted link and restores its outstanding sends.
        void resumeGuest(GameSession::GuestLink link, std::uint32_t lastIntentSeq) {
            m_session.resumeGuest(link, lastIntentSeq);
        }
        // Chooses the waiting overlay's guest-link mode and whether it blocks match input.
        void setWaitMode(WaitMode mode) noexcept { m_waitMode = mode; }
        [[nodiscard]] WaitMode waitMode() const noexcept { return m_waitMode; }
        // Confirming Quit without a live link ends the attempts, even while the results page is open.
        [[nodiscard]] bool quitDuringLinkLoss() const noexcept { return m_quitDuringLinkLoss; }
        // A guest's match: the hands the host says it waits for (GameSession::setGuestWaited()).
        void setGuestWaited(std::vector<std::uint8_t> hands) { m_session.setGuestWaited(std::move(hands)); }
        // Whether the guest received room ownership and may ask the server to drop a waited-on hand.
        void setGuestCanDrop(bool canDrop) noexcept { m_guestCanDrop = canDrop; }
        // A guest's match: the speed the host announced (GameSession::setGuestSpeed()).
        void setGuestSpeed(int tenths) noexcept { m_session.setGuestSpeed(tenths); }
        // A hosted network match: the remote players' highest RTT (GameSession::setPeerRtt()).
        void setPeerRtt(std::uint32_t maxRttMs) noexcept { m_session.setPeerRtt(maxRttMs); }
        // Writes the frozen session as a diagnostic save, with the player's camera; the file's path, empty
        // when it could not be written. The shell's.
        using DiagnosticSave = std::function<std::string(const GameSession& session, const Camera& camera)>;

        // The host found a state hash mismatch: the match is frozen and the desync overlay, with only a Quit
        // button, takes the screen and blocks all input. The first notice counts, and only it runs
        // `writeSave` (if set) on the frozen session; the overlay then names the file or says it failed.
        void showDesync(const net::DesyncNotice& notice, const DiagnosticSave& writeSave);
        // The camera speed (GameInput::setScrollSpeed), set live from the settings form.
        void setScrollSpeed(float speed) noexcept { m_input.setScrollSpeed(speed); }
        // The mission's texts: a script message's text id resolves here (ADR-0031).
        [[nodiscard]] const data::LocalizedTexts& missionTexts() const noexcept { return m_missionTexts; }

    private:
        // What one frame reads from the clock and the window; valid for that frame only.
        struct FrameContext {
            std::int64_t nowNs;
            std::int64_t elapsedNs;
            const platform::Input* input;
            ScreenPointer screen;
        };

        // Why the screen stands still. The simulation's pause belongs to the match's host, which may refuse
        // it (more than one human), so the bits here are what the UI shows and blocks, and maySimulate()
        // asks the session. Whether the player may still act is a separate question: the P pause stands
        // still and lets the camera, selection and orders work (their commands wait in flight for the
        // resume), while a source that blocks input (the mission-end popup, the results screen) freezes the
        // player too, even where the host refused to pause.
        using PauseSource = host::PauseSource;
        [[nodiscard]] static constexpr bool blocksInput(PauseSource source) noexcept {
            return source != PauseSource::Key;
        }
        [[nodiscard]] bool maySimulate() const noexcept { return !m_session.paused(); }
        // Requests the pause of `source` from the host and sets its bit; the Key bit only when the host
        // accepted, since it blocks nothing and would show a pause that is not there.
        void setPause(PauseSource source, bool on);
        // While the wait overlay is up it blocks player input, even when buffered turns can still run.
        [[nodiscard]] bool waiting() const noexcept {
            return (m_waitMode != WaitMode::Others || m_session.waitingForPeers()) && !m_results;
        }
        // The frozen match's overlay is up; the results screen opened by its Quit takes over from it.
        [[nodiscard]] bool desynced() const noexcept { return m_session.desync() && !m_results; }
        // The desync overlay's message, with the diagnostic save's line under it once one was tried.
        [[nodiscard]] std::string desyncText() const;
        [[nodiscard]] bool blocksInput() const noexcept {
            if (desynced() || waiting()) {
                return true;
            }
            for (std::size_t i = 0; i < m_pauseSources.size(); ++i) {
                if (m_pauseSources.test(i) && blocksInput(static_cast<PauseSource>(i))) {
                    return true;
                }
            }
            return false;
        }
        [[nodiscard]] std::uint8_t viewHand() const noexcept {
            return m_input.viewpoint().hand.value_or(sim::kNoHand);
        }
        // False once the viewpoint's hand is defeated in a multiplayer match: the player keeps watching, the
        // world input stays off (a defeated solo player who continued keeps it, as in the original).
        [[nodiscard]] bool mayCommand() const {
            const std::uint8_t hand = viewHand();
            return canCommand(m_input.viewpoint(),
                              hand < sim::kMaxPlayers ? m_session.world().handOutcome(hand)
                                                      : sim::HandOutcome::Playing,
                              m_session.multiplayer());
        }
        [[nodiscard]] bool paused(PauseSource source) const noexcept {
            return m_pauseSources.test(static_cast<std::size_t>(source));
        }

        void phaseWindow();
        FrameContext beginFrame();
        void phaseInput(const FrameContext& frame);
        void phaseSimulation(const FrameContext& frame);
        void phaseStatus(const FrameContext& frame);
        void phaseEvents();
        void phaseCursor(const FrameContext& frame);
        void phaseRender();
        void openResults(ResultsKind kind);
        // Applies the clicks on the message stack and window, with their sounds.
        void applyMessageActions();
        // Applies the clicks on the message log: open and close, mark read, select and centre a group.
        void applyNoticeActions();
        // Applies the clicks on the chat icon and close image and collects its posts.
        void applyChatActions();
        // Opens or closes the chat panel; opening resets the unread count and closes the script message and
        // the message log, which share its place. Plays a sound on a change unless `audible` is false.
        void setChatOpen(bool open, bool audible = true);
        // Notifies the player of a local system line after it is added to the shared log.
        void onSystemChatLine();
        // Plays the line's cue, requests window attention and counts it as unread while chat is closed.
        void notifyChatLine(SoundDirector::ChatCue cue);
        // Marks a log entry read and shows its group: selected and centred while alive, else its posted tile
        // when `centreOnDead`.
        void showNotice(std::size_t row, bool centreOnDead);
        void updateLayout();
        void render();
        // How the match ends once the local hand's outcome is decided.
        [[nodiscard]] MatchResult endResult() const;
        [[nodiscard]] std::optional<int> cursorConfinement() const noexcept;
        [[nodiscard]] CursorKind cursorKind(const platform::Input& input, const ScreenPointer& screen) const;

        platform::Window& m_window;
        platform::Clock& m_clock;
        TitleStats& m_title;
        GameUi* m_ui;
        SoundDirector* m_sound;
        AlertTracker m_alerts; // the local hand's attack alerts, sounded through m_sound
        std::string m_mapName; // the Menu page's "Map:" line
        std::string m_scenarioDescription;
        std::filesystem::path m_saveDirectory;
        std::optional<std::uint64_t> m_rulesFingerprint;
        std::string m_lastSaveName;
        data::Settings* m_settings;
        data::LocalizedTexts m_missionTexts;
        MessageStack m_messages;    // the local hand's script messages (ADR-0031 E3)
        NoticeLog m_notices;        // the local hand's hungry-group notices (B-039b)
        bool m_noticesOpen = false; // the message log panel; never with a script message open
        bool m_chatOpen = false;    // the chat panel; never with a script message or the message log open
        int m_chatUnread = 0;       // lines that arrived while it was closed
        menu::ChatLog* m_chatLog = nullptr;
        menu::LobbyPlayers m_chatPlayers;
        std::vector<ChatAction> m_chatPosts;
        MatchScreenOptions m_options;
        GameSession m_session;
        Minimap m_minimap;   // the sidebar's overview image, rebuilt in render()
        int m_uiScale = 100; // the UI scale of the frame in percent (ui_scale.hpp); the panel is that wide
        MapRect m_map;       // the map view, set every frame
        GameInput m_input;
        Autosave m_autosave; // empty: this match is never autosaved
        SaveAs m_saveAs;     // empty: no hand-made saves
        // The desync's diagnostic save: its path, empty when it failed; unset until one was tried.
        std::optional<std::string> m_diagnosticSave;
        std::int64_t m_previousNs;
        std::bitset<static_cast<std::size_t>(PauseSource::Count)> m_pauseSources;
        bool m_verdictTitled = false;         // the scenario's expectation verdict is in the title
        std::optional<ResultsKind> m_results; // the results screen is up with this headline
        std::optional<Transition> m_restart;  // empty: no Restart button
        MatchOrigin m_origin = MatchOrigin::Menu;
        std::optional<menu::CampaignRef> m_campaign;
        TransitionLatch m_latch;
        bool m_decisionShown = false; // the hold popup of a multiplayer decision was raised
        bool m_continued = false;     // Continue (not Back to Menu) ended the match
        bool m_restarting = false;    // Restart was clicked: the frame returns m_restart
        std::array<std::string, sim::kMaxPlayers> m_playerNames; // nickname per hand; empty: unknown
        std::vector<host::LostPeer> m_dropped;                   // confirmed drops not yet taken by the shell
        std::vector<std::uint8_t> m_guestDrops;
        bool m_guestCanDrop = false;
        bool m_returnVoteRequested = false;        // the vote button was clicked, not yet taken
        bool m_devReturnRequested = false;         // F12 was pressed, not yet taken
        std::optional<std::int64_t> m_waitStartNs; // when the waiting overlay came up; empty while it is down
        WaitMode m_waitMode = WaitMode::Others;
        bool m_quitDuringLinkLoss = false;
        std::filesystem::path m_loadPath;   // the sidebar Load page picked a save: the frame returns LoadSave
        std::optional<MatchResult> m_ended; // Back (or no UI to show the popup) ended the match
    };

}
