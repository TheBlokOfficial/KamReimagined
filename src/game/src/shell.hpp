#pragma once

#include "dev_guest.hpp"
#include "game_ui.hpp"
#include "join_flow.hpp"
#include "lan_room.hpp"
#include "lobby_session.hpp"
#include "match_origin.hpp"
#include "match_screen.hpp"
#include "menu_screen.hpp"
#include "remote_lobby.hpp"
#include "screen_flow.hpp"
#include "screen_stack.hpp"
#include "startup_assets.hpp"
#include "transition.hpp"

#include <kr/ai/controller.hpp>
#include <kr/audio/audio.hpp>
#include <kr/content/match_request.hpp>
#include <kr/content/save_file.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/application.hpp>
#include <kr/host/peer_router.hpp>
#include <kr/menu/menu.hpp>
#include <kr/net/beacon.hpp>
#include <kr/net/enet_library.hpp>
#include <kr/net/enet_transport.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::game {

    // Puts the volumes and the music switch of the options on the audio engine; live, like the sliders.
    void applyAudioSettings(audio::Audio& audio, const data::AudioSettings& settings);

    // What lives for the whole run: the window, the game data, the UI services, the renderers, the menu and
    // the stack of screens. A frame returns a Transition, which ScreenFlow applies between frames through
    // the shell; screens never create screens.
    class Shell : private FlowActions {
    public:
        // Destroys the screens while everything they borrow still lives.
        ~Shell();

        // Needs the GL context of `window` for the renderers it is given, which is why they are built by the
        // caller; the members below are declared so that the window outlives them.
        // `audio` (may be null: silent run) outlives the shell; the Options page's sound rows drive it.
        Shell(const ApplicationOptions& options, const RunPaths& paths, data::Settings settings,
              core::Logger& logger, audio::Audio* audio, platform::Window window, StartupAssets assets,
              std::optional<GameUi> ui, render::TerrainRenderer terrainRenderer,
              std::optional<render::WorldSpriteLayer> sprites);

        // The process exit code.
        [[nodiscard]] int run();

    private:
        [[nodiscard]] int runLoop();
        // One frame of the top screen, with the network services of a running match before it.
        Transition currentFrame();
        // The frame run from inside the OS's modal size/move loop (Window::setModalFrameHandler).
        void liveFrame();
        // Remembers the window size and writes settings.json; does nothing in a silent run.
        void saveSettings();
        // Brings the window to the VSync and window mode of `display`; only what differs from the last call.
        void applyDisplay(const data::DisplaySettings& display);
        // Display and audio of the settings, as far as they differ from what is applied.
        void applyLive();
        // The menu's frame: the page the player sees until they start a match.
        Transition menuFrame();
        // Keeps a discovery socket for the current server-list visit and publishes changed rooms.
        void serviceDiscovery();
        // Advertises the hosted room's current phase and connected players on the LAN.
        void serviceHostBeacon();
        // Passes the lobby room's answers to the lobby page; when the room started the match, its request,
        // with the MatchStart in m_netStart; the room stays for the match.
        [[nodiscard]] std::optional<content::MatchRequest> lobbyFrame();
        // Offers up to kMaxOfferedSaves valid multiplayer save names, newest first, in the hosted room.
        void refreshLobbySaves();
        // Answers the hosted room's pending save selection using the current header and session on disk.
        void serviceLobbySaveRequest();
        // Polls the hosted lobby's router once: logs the peers it lost and, when a start was abandoned,
        // returns to the lobby page (abortToLobby).
        void serviceRouter();
        // Ends the network start under way after the router abandoned it (`aborts`, which may be empty):
        // drops the match waiting for MatchBegin or the queued launch, shows the reopened lobby and, per
        // abort, a chat line naming the player at fault and why; the host's log gets the same.
        void abortToLobby(const std::vector<host::StartAbort>& aborts);
        // The entropy a lobby room draws its locations and match seeds from: --seed when given (so a lobby
        // match can be reproduced), else a fresh draw. Only the room's owner calls it, so every peer still
        // gets one seed, through MatchStart.
        [[nodiscard]] std::uint64_t roomEntropy() const;
        // Drops the lobby room and its test guest, or the guest's remote lobby and a join under way.
        void dropLobby();
        // The monotonic clock in milliseconds, for discovery and join timeouts.
        [[nodiscard]] std::uint64_t nowMs() const;
        // Starts joining the room the server list asked for; a failure to even start is shown on the list.
        void startJoin(const menu::MenuRequest& request);
        // Advances the join under way and, once joined, enters the remote lobby.
        void joinFrame();
        // Passes the host's answers to the guest's lobby page; the lobby ends when the host link does. Runs
        // the guest's side of a start: the loading page from MatchStart, the load of its snapshot, the return
        // to the lobby page on StartAborted and the match from MatchBegin.
        void remoteLobbyFrame();
        void updateLobbyPlayers(menu::LobbyPlayers players, bool announceRoster = true);
        void addLobbyChatLine(const LobbyChat& line);
        void addLobbySystemLine(std::string line);
        // During a guest's running match: reads the link to the host and gives the turns to the match. The
        // transition that ends the match when the host returned it to the lobby (after writing the guest's
        // paused save) or is gone (with its text), else empty.
        [[nodiscard]] std::optional<Transition> serviceGuestMatch();
        // Appends a chat line relayed during the match to the shared log, named by the lobby rows of
        // `players`; a muted sender's line is dropped.
        void addMatchChatLine(const menu::LobbyPlayers& players, const LobbyChat& line);
        // Hands the turns the remote lobby read to the match, if one is built.
        void passTurnsToMatch();
        // Logs both hashes and the tick of a desync the host found.
        void logDesync(const net::DesyncNotice& notice);
        // Logs the desync and freezes the match on it, which writes the diagnostic save of its first one.
        void reportDesync(const net::DesyncNotice& notice);
        // Writes the frozen match as the diagnostic save of the desync at `desyncTick` and logs where, or why
        // it failed; the file's path, empty on failure. The world is saved as it stands, unsealed, so its
        // state is the one the last tick's hash described.
        [[nodiscard]] std::string writeDiagnostic(std::uint64_t desyncTick, const GameSession& session,
                                                  const Camera& camera);
        // Loads the host's `snapshot` of the running start and builds its match, which runs from MatchBegin
        // on under the host's turns, then tells the host it loaded; a failure is logged and reported to the
        // host instead, which abandons the start.
        void startGuestMatch(const net::MatchSnapshot& snapshot);
        // Listens for the freshly opened lobby on `port`, wires the router and advertises the room as
        // `name`. On hosting failure returns the reason and leaves no router or listener.
        [[nodiscard]] std::optional<std::string> startHosting(int port, std::string_view name);
        // A return vote passed: writes the paused save at the match's tick and returns to the lobby with it
        // selected. When the write fails the vote fails and the match goes on.
        void returnAfterVote();
        // Tells the router and the guests that the hosted match is over and latches the screen with the
        // return to the lobby.
        void endIntoLobby(const net::ReturnToLobby& notice);
        // Offers the multiplayer saves again and puts the room in save mode on `name`, which seats each
        // kept peer on the hand of its name; the save stays unselected when it cannot be read.
        void selectReturnSave(const std::string& name);
        // Builds the match from the menu's request or the options; false with the error on stderr when the
        // world cannot be made. pageText then holds the message for the menu's error page. A start of the
        // hosted lobby (origin Lobby, m_netStart) is packed into the start snapshot and played from its
        // loaded world, and handed to the router; when it fails, the start is abandoned back to the lobby
        // and the call still returns true.
        [[nodiscard]] bool startMatch(MatchOrigin origin, std::string& pageText);
        // Continues the save at `path`; false with the message for the menu's error page.
        [[nodiscard]] bool loadMatch(const std::filesystem::path& path, MatchOrigin origin,
                                     std::string& pageText);
        // FlowActions; the contracts are there.
        [[nodiscard]] bool canShowMenu() const override { return m_ui.has_value(); }
        [[nodiscard]] bool launch(const PendingLaunch& launch, std::string& pageText) override;
        void closeMatch() override;
        void releaseRoom() override;
        void leaveLobby() override { dropLobby(); }
        void reopenLobby(const net::ReturnToLobby& notice) override;
        void show(Destination destination, const std::string& campaignId) override;
        void recordCampaignWin(const menu::CampaignRef& campaign) override;
        void setLastSave(const std::string& name) override { m_menu->setLastSave(name); }
        [[nodiscard]] std::unique_ptr<Screen> makeEditor(const menu::EditorSource& source) override;
        // What a loaded match brings from its file besides the world.
        struct RestoredStart {
            std::vector<std::byte> snapshot;
            std::vector<content::CommandLogEntry> log;
            host::RestoredTurns turns;
            std::optional<content::SaveCamera> camera;
            std::vector<std::uint32_t> deletedMessages;
            NoticeLog notices;
        };
        // The part of starting a match both a new and a loaded one share: colours, session, input, screen.
        // `inputDelay` and `speedTenths` go to the session's host (GameSession's constructor); `guest`, for
        // a network match whose host runs on another machine, makes it a host-less session.
        // `networkStart` is the hosted lobby's setup to retain for saving. `guestInbox` carries the guest's
        // first turn key and the sealed turns from its snapshot.
        void enterMatch(sim::World world, data::SavedTerrainLook look,
                        const std::array<data::Rgb8, content::kMaxPlayers>& playerColors,
                        std::uint8_t localHand, std::unique_ptr<ContentScenarioDriver> driver,
                        const std::string& description, std::optional<RestoredStart> restored,
                        const std::string& missionPath, std::vector<ai::Assignment> controllers = {},
                        std::optional<sim::TilePos> startTile = std::nullopt, std::uint32_t inputDelay = 1,
                        int speedTenths = host::kNormalSpeed,
                        std::optional<GameSession::GuestLink> guest = std::nullopt,
                        std::optional<net::MatchStart> networkStart = std::nullopt,
                        std::optional<host::TurnInbox> guestInbox = std::nullopt);
        // The libx texts beside the map file mapPath in the UI language; empty without a path or a UI.
        [[nodiscard]] data::LocalizedTexts missionTexts(const std::string& mapPath) const;
        // Puts the match enterMatch() built on the screen stack; nothing when none waits for that.
        void installMatch();
        // Directory used by the running match's Save page and its writes.
        [[nodiscard]] const std::filesystem::path& saveDirectory(const GameSession& session) const noexcept;
        // Writes the running match from m_saveTemplate as the newest autosave; a failure is a warning.
        void autosave(GameSession& session, const Camera& camera);
        // The Save page's request: the running match as `<savesDir>/<name>.krsave`.
        [[nodiscard]] bool saveAs(const std::string& name, GameSession& session, const Camera& camera);
        // Seals the session's intents in flight into its world first (GameSession::sealForSave()).
        [[nodiscard]] content::SaveFile currentSave(GameSession& session, const Camera& camera) const;
        void openMenu();
        [[nodiscard]] bool playerMode() const;
        void applyAudio(const data::AudioSettings& audio);
        // Registers the click sounds on m_audio from the Remake install; a missing file leaves that click
        // mute.
        void loadClickSounds();
        // Points the unit voices at the speech folder of the current text language; also called on a live
        // language switch.
        void applySpeech();
        // Plays the click of the buttons the menu or the panel pressed this frame.
        void playClicks();
        // The track buttons of the match's menu page, the playlist clock and the title shown on the page.
        void updateMusic();
        // Plays or stops the briefing clip the campaign map asked for.
        void playBriefing();
        // Live language switch from the Options page: reloads texts (and fonts if needed), rebuilds the menu
        // and returns to the Options page.
        void switchLanguage(const std::string& code);

        ApplicationOptions m_options;
        RunPaths m_paths;                            // the map and campaign folders are absolute
        core::Logger& m_log;                         // not owned; outlives the shell
        audio::Audio* m_audio;                       // not owned; null without sound
        data::AudioSettings m_appliedAudio;          // what m_audio has been given
        std::optional<audio::SoundId> m_flatClick;   // the original click (flat buttons)
        std::optional<audio::SoundId> m_buttonClick; // the stone buttons' click
        std::chrono::steady_clock::time_point m_lastMusicUpdate = std::chrono::steady_clock::now();
        std::optional<SoundDirector> m_soundDirector; // empty: no sound or no sound bank
        data::Settings
            m_settings; // the one copy; applyDisplay puts window mode and VSync from it on the window
        platform::Window m_window; // first: it must outlive the renderers' GL objects
        platform::Clock m_clock;
        TitleStats m_title;
        StartupAssets m_assets;     // only sim and importData are kept after the upload
        std::optional<GameUi> m_ui; // empty: a UI file is missing, no menu and the world has the whole window
        render::TerrainRenderer m_terrainRenderer;
        std::optional<render::WorldSpriteLayer> m_sprites;
        menu::ChatLog m_chatLog; // the lobby's and the match's chat; outlives m_menu, which is rebuilt
        // A roster change can also append a system line during the same frame.
        bool m_lobbySystemCue = false;
        std::optional<menu::Menu> m_menu;
        // What the window is in now: it starts windowed with VSync on, and applyDisplay compares against it.
        bool m_appliedVsync = true;
        data::WindowMode m_appliedMode = data::WindowMode::Windowed;
        std::string m_pendingLanguage; // the loading page is up; the next menu frame switches to this code
        std::optional<Transition> m_liveTransition; // a transition a live frame produced, for runLoop
        // What launch() hands to startMatch(): the menu's or a Restart's request (none = the options) and
        // its campaign mission.
        std::optional<menu::CampaignRef> m_menuCampaign;
        std::optional<content::MatchRequest> m_menuRequest;
        // The multiplayer maps the menu's lobby lists; the lobby room looks its map keys up here.
        content::MapCatalog m_mpMaps;
        // The library is created on first network use and must outlive every transport and beacon socket.
        std::optional<net::EnetLibrary> m_enet;
        std::optional<net::BeaconListener> m_discovery;
        // Details and ping of the selected LAN row; lives with m_discovery.
        std::optional<LanRoomDetails> m_lanDetails;
        std::optional<net::BeaconAnnouncer> m_hostBeacon;
        net::BeaconSnapshot m_hostBeaconSnapshot;
        bool m_hostBeaconWarned = false;
        // The hosted lobby's listener outlives the room.
        std::unique_ptr<net::EnetTransport> m_listener;
        // The lobby room the player hosts while the lobby page is shown and while a match started from it
        // runs; dropped on Back and when that match ends elsewhere than at the lobby.
        std::optional<LobbySession> m_lobby;
        // The room's MatchStart of the hosted lobby's start under way, from the room's Start until MatchBegin
        // or the start's abort; none otherwise (a Restart included, which runs on this machine alone).
        std::optional<net::MatchStart> m_netStart;
        // A network start waits for MatchBegin: the menu's loading page shows instead of the match, built or
        // not (a guest shows it from MatchStart on, before its snapshot arrives).
        bool m_awaitingBegin = false;
        // The running match host's dropped() count already logged; the log reports only its growth.
        std::size_t m_hostDropped = 0;
        // The running match host's D already logged; the log reports each change.
        std::uint32_t m_hostDelay = 1;
        // The test guest of the open lobby (developer mode only); declared after the lobby so it is destroyed
        // first, while the room still exists.
        std::optional<DevGuest> m_devGuest;
        // The join the player started from the server list, and the lobby it ends in; declared after the
        // library, which their transports must not outlive. Never both at once. Joining runs no match: a
        // guest's Start is not wired yet.
        std::optional<JoinFlow> m_join;
        bool m_passwordShown = false; // the join's Password window is open
        struct JoinTarget {
            std::string address;
            int port = 0;
        } m_joinTarget; // the joined room's address, for its title and for opening a rejoin link
        std::optional<RemoteLobby> m_remote;
        // The first roster after a match or aborted start sets the baseline for lobby arrivals and
        // departures.
        bool m_syncingRemoteRoster = false;
        // The only reader of the hosted lobby's endpoints (the owner's, the guest's, the listener's);
        // destroyed before all of them.
        std::optional<host::PeerRouter> m_router;
        // The shown screens: the menu at the bottom (or a command-line match alone), a running match on top.
        ScreenStack m_stack;
        // Applies the frames' transitions to m_stack and holds the launch waiting for its loading page.
        ScreenFlow m_flow{m_stack, *this};
        // A built match that is not on the stack yet: a network match waiting for MatchBegin.
        std::unique_ptr<MatchScreen> m_pendingMatch;
        // The built match, in m_pendingMatch or on the stack; not owning, null without one.
        MatchScreen* m_match = nullptr;
        // The rules a save is checked against, computed once per run; empty in a silent run or when a data
        // file cannot be read, and then nothing is saved.
        std::optional<std::uint64_t> m_rulesFingerprint;
        // What a save of the running match carries besides its world, snapshot, log, time and camera: the
        // header and session as the match was built (look, colours, map name, mode, seed, hand), which
        // nothing else keeps. Empty: the match is not saved (command-line or silent start, no fingerprint).
        std::optional<content::SaveFile> m_saveTemplate;
        // The header and session of a match without m_saveTemplate, built from what enterMatch() knows: its
        // diagnostic save, written on a desync, carries them.
        content::SaveFile m_diagnosticBase;
    };

}
