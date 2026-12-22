#include "shell.hpp"

#include "content_scenario_driver.hpp"
#include "guest_start.hpp"
#include "join_text.hpp"
#include "map_path.hpp"
#include "speech_locale.hpp"

#include <kr/ai/classic_controller.hpp>
#include <kr/content/map_catalog.hpp>
#include <kr/content/match_assembly.hpp>
#include <kr/content/scenario.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/core/version.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/house_work_sounds.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/data/player_colors.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/data/unit_voices.hpp>
#include <kr/game/autosave.hpp>
#include <kr/game/data_file_policy.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/platform/gl.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

namespace kr::game {

    namespace {

        menu::GameState beaconGameState(net::BeaconState state) {
            switch (state) {
            case net::BeaconState::Lobby:
                return menu::GameState::Lobby;
            case net::BeaconState::Loading:
                return menu::GameState::Loading;
            case net::BeaconState::Game:
                return menu::GameState::Game;
            }
            return menu::GameState::None;
        }

        constexpr std::size_t kClickOrdinal = 9;     // sfxClick in sounds.dat
        constexpr std::uint32_t kLocationText = 561; // "Location %d", as the lobby's Setup panel names them
        constexpr std::uint32_t kWaitingText = 577;  // "Waiting for players:", while the start loads
        constexpr std::uint32_t kLostConnectionText = 739; // "%s lost connection"
        constexpr std::uint32_t kReconnectedText = 741;    // "%s has reconnected"
        constexpr std::uint32_t kHostDroppedText = 752;    // "The host dropped %s from the game"
        constexpr std::uint32_t kReconnectAttemptText = 754;
        constexpr std::string_view kLobbySaveExtension = ".krsave";

        std::filesystem::path lobbySavePath(const std::filesystem::path& directory, const std::string& name) {
            // Only stems offered from this directory reach the room. Their wire names are UTF-8.
            const std::string filename = name + std::string(kLobbySaveExtension);
            return directory / std::u8string(filename.begin(), filename.end());
        }

        void postPeerNotices(MatchScreen& match, const std::vector<net::PeerStatus>& statuses) {
            for (const net::PeerStatus& status : statuses) {
                switch (status.status) {
                case net::PeerPresence::Lost:
                    match.postPlayerNotice(status.hand, kLostConnectionText);
                    break;
                case net::PeerPresence::Returned:
                    match.postPlayerNotice(status.hand, kReconnectedText);
                    break;
                case net::PeerPresence::Left:
                    if (status.dropped) {
                        match.postPlayerNotice(status.hand, kHostDroppedText);
                    }
                    break;
                }
            }
        }

        // Why a player could not load a network start, for the lobby's chat line; Remake has no text for it.
        std::string_view startFailureText(net::StartFailedReason reason) {
            switch (reason) {
            case net::StartFailedReason::Fingerprint:
                return "different game data";
            case net::StartFailedReason::MapHash:
                return "different map";
            case net::StartFailedReason::StateHash:
                return "different start state";
            case net::StartFailedReason::Decode:
                return "damaged start data";
            case net::StartFailedReason::Other:
                break;
            }
            return "load error";
        }

        // The lobby's chat line for an abandoned start, naming the player at fault (`name`, empty when
        // unknown) and why.
        std::string startAbortLine(const data::LocalizedTexts& texts, const net::StartAborted& message,
                                   std::string name) {
            if (name.empty()) {
                name = "A player";
            }
            return message.reason == net::StartAbortedReason::PeerLost
                       ? texts.text(kLostConnectionText, name)
                       : name +
                             " could not load the match: " + std::string(startFailureText(message.failure));
        }

        MapRoots mapRoots(const RunPaths& paths) {
            return {.maps = paths.mapsDir, .mapsMp = paths.mapsMpDir, .campaigns = paths.campaignsDir};
        }
        // The build page's houses in grid order; the cost is the type's own or its houses.dat record's (the
        // load already checked that one of them exists).
        std::vector<GameInput::BuildHouse> buildMenuHouses(const content::SimData& sim) {
            std::vector<GameInput::BuildHouse> houses;
            for (const std::uint8_t id : sim.buildMenu.houses) {
                const data::HouseTypeDefinition& type = sim.houseTypes.types[id];
                const data::HouseBuildCost cost = data::houseBuildCost(type, sim.houseDat);
                houses.push_back({.type = id,
                                  .scriptId = type.scriptId,
                                  .icon = type.guiIcon,
                                  .woodCost = cost.wood,
                                  .stoneCost = cost.stone});
            }
            return houses;
        }

        // The --scenario file as a world, with the palette that sits next to the game's other data files. The
        // error names the file and the JSON path, as content::loadScenario() reports it.
        std::optional<content::Scenario> loadStartingScenario(const ApplicationOptions& options,
                                                              const std::filesystem::path& dataDir,
                                                              const StartupAssets& assets, std::string& error,
                                                              core::Logger& log) {
            const std::filesystem::path palettePath = dataDir / "scenarios" / "palette.json";
            const data::ScenarioPaletteResult palette = data::readScenarioPalette(palettePath);
            if (!palette.ok()) {
                error = palette.error.toString();
                return std::nullopt;
            }
            content::ScenarioLoadResult loaded = content::loadScenario(
                options.scenarioPath, assets.sim, assets.importData, palette.palette, log, options.matchSeed);
            if (!loaded.ok()) {
                error = "cannot load scenario: " + loaded.error;
                return std::nullopt;
            }
            return std::move(loaded.scenario);
        }

        // The generated world or the map the command line asks for; the seed and the hand are filled in by
        // the caller, as for a request from the menu.
        content::MatchRequest commandLineRequest(const ApplicationOptions& options) {
            return {.mapPath = options.mapPath,
                    .generatedWidth = options.mapWidth,
                    .generatedHeight = options.mapHeight,
                    .generatedSeed = options.mapSeed,
                    .seed = 0,
                    .hand = std::nullopt,
                    .color = std::nullopt,
                    .dynamicFog = options.dynamicFog};
        }

        std::uint64_t drawPlatformEntropy() {
            std::random_device device;
            const std::uint64_t high = device();
            return (high << 32U) | device();
        }

        std::string engineTitle() {
            return std::string(core::engineName());
        }

        // The Load page's version column: short, as the column is narrow.
        std::string buildId() {
            const core::Version version = core::engineVersion();
            return std::to_string(version.major) + "." + std::to_string(version.minor) + "." +
                   std::to_string(version.patch);
        }

        // `base` with the running match's world, history and session state as they are now, without its
        // turns.
        content::SaveFile matchSave(content::SaveFile base, const GameSession& session,
                                    const Camera& camera) {
            content::SaveFile save = std::move(base);
            save.header.buildId = buildId(); // also for a resumed save: the build that wrote this file
            save.header.saveTime = std::chrono::duration_cast<std::chrono::seconds>(
                                       std::chrono::system_clock::now().time_since_epoch())
                                       .count();
            save.header.gameTicks = session.world().tickCount();
            save.session.camera = {.centreX = camera.centreX, .centreY = camera.centreY, .zoom = camera.zoom};
            save.startSnapshot = session.startSnapshot();
            save.commandLog = session.commandLog();
            save.world = sim::saveWorld(session.world());
            save.controllers = session.savedControllers();
            save.session.deletedMessages = session.deletedMessages();
            storeNotices(session.notices(), save.session);
            return save;
        }

    }

    void applyAudioSettings(audio::Audio& audio, const data::AudioSettings& settings) {
        audio.setMusicVolume(static_cast<float>(settings.musicVolume) / data::kMaxVolume);
        audio.setSfxVolume(static_cast<float>(settings.sfxVolume) / data::kMaxVolume);
        audio.setMusicShuffle(settings.shuffle);
        audio.setMusicEnabled(settings.musicEnabled);
    }

    Shell::Shell(const ApplicationOptions& options, const RunPaths& paths, data::Settings settings,
                 core::Logger& logger, audio::Audio* audio, platform::Window window, StartupAssets assets,
                 std::optional<GameUi> ui, render::TerrainRenderer terrainRenderer,
                 std::optional<render::WorldSpriteLayer> sprites)
        : m_options(options), m_paths(paths), m_log(logger), m_audio(audio), m_appliedAudio(settings.audio),
          m_settings(std::move(settings)), m_window(std::move(window)), m_title(engineTitle()),
          m_assets(std::move(assets)), m_ui(std::move(ui)), m_terrainRenderer(std::move(terrainRenderer)),
          m_sprites(std::move(sprites)) {
        // Saves store map paths relative to these folders; fixing them now keeps the stored form and its
        // resolution independent of the working directory at save and at load time.
        for (std::filesystem::path* root : {&m_paths.mapsDir, &m_paths.mapsMpDir, &m_paths.campaignsDir}) {
            std::error_code error;
            const std::filesystem::path absolute = std::filesystem::absolute(*root, error);
            if (!error) {
                *root = absolute.lexically_normal();
            }
        }
        if (shouldPersistSettings(m_options)) {
            m_rulesFingerprint = content::rulesFingerprint(m_paths.dataDir, m_paths.dataDir / "packs");
        }
        if (m_audio != nullptr) {
            loadClickSounds();
        }
    }

    void Shell::applyDisplay(const data::DisplaySettings& display) {
        if (display.vsync != m_appliedVsync) {
            m_window.setVSync(display.vsync);
            m_appliedVsync = display.vsync;
        }
        if (display.windowMode != m_appliedMode) {
            m_window.setBorderless(display.windowMode == data::WindowMode::BorderlessFullscreen);
            m_appliedMode = display.windowMode;
        }
        if (m_ui) {
            m_ui->setChosenScale(display.uiScale); // the next frame's frameScale() applies it
        }
    }

    void Shell::applyAudio(const data::AudioSettings& audio) {
        if (m_audio != nullptr && audio != m_appliedAudio) {
            applyAudioSettings(*m_audio, audio);
            m_appliedAudio = audio;
        }
    }

    int Shell::run() {
        applyDisplay(m_settings.display); // runApplication has shown the window already, so no flash
        m_window.setModalFrameHandler([this] { liveFrame(); });
        const int code = runLoop();
        m_window.setModalFrameHandler({}); // the handler points at this shell
        saveSettings();
        return code;
    }

    void Shell::saveSettings() {
        if (!shouldPersistSettings(m_options)) {
            return;
        }
        if (m_menu) {
            m_settings.menu = m_menu->memory();
            if (!m_options.languageGiven) {
                m_settings.language = m_menu->language();
            }
        }
        // The restored rectangle, also while maximised or borderless (then the one to come back to). A
        // minimised window reports a sane one too; the size guard only keeps a bad reading out.
        const platform::WindowPlacement placement = m_window.placement();
        if (placement.width >= data::kMinWindowWidth && placement.height >= data::kMinWindowHeight) {
            m_settings.display.windowWidth = std::min(placement.width, data::kMaxWindowSize);
            m_settings.display.windowHeight = std::min(placement.height, data::kMaxWindowSize);
            m_settings.display.windowX = std::clamp(placement.x, -data::kMaxWindowSize, data::kMaxWindowSize);
            m_settings.display.windowY = std::clamp(placement.y, -data::kMaxWindowSize, data::kMaxWindowSize);
            m_settings.display.windowPositioned = true;
            m_settings.display.windowMaximized = placement.maximized;
        }
        if (!data::writeSettings(m_paths.settingsPath, m_settings)) {
            m_log.log(core::LogLevel::Warning, "cannot write {}", m_paths.settingsPath.string());
        }
    }

    void Shell::applyLive() {
        applyDisplay(m_settings.display);
        applyAudio(m_settings.audio);
    }

    Shell::~Shell() {
        // The router borrows the match's host, so it goes before the match.
        m_router.reset();
        m_match = nullptr;
        m_pendingMatch.reset();
        m_stack.clear();
    }

    Transition Shell::currentFrame() {
        // A network match that waits for MatchBegin is built but not run: the menu's frame draws the loading
        // page, and its lobby frame services the router and steps the test guest.
        const bool waiting = m_match && m_awaitingBegin;
        if (m_match && !waiting) {
            applyLive(); // the settings form of the match edits them in place
            m_match->setScrollSpeed(scrollSpeedOfPosition(m_settings.input.scrollSpeed));
            if (m_router) {
                // Nothing else reads the lobby's endpoints during the match: the remote players' intents
                // and their losses reach the match's host only through the router.
                if (m_devGuest) {
                    m_devGuest->step(m_lobby->room().state());
                }
                for (const host::LostPeer& dropped : m_match->takeDropped()) {
                    if (m_router->dropPeer(dropped.peer)) {
                        m_log.log(core::LogLevel::Info, "{}",
                                  m_ui->texts().text(kHostDroppedText, m_match->playerName(dropped.hand)));
                    }
                }
                if (m_match->takeReturnVote()) {
                    static_cast<void>(m_match->matchHost().castReturnVote(LobbySession::kOwnerPeer, nowMs()));
                }
                serviceRouter();
                m_match->setChat(m_chatLog, m_lobby->players());
                for (const LobbyEvent& event : m_lobby->poll()) {
                    if (const auto* line = std::get_if<LobbyChat>(&event)) {
                        addMatchChatLine(m_lobby->players(), *line);
                    }
                }
                postPeerNotices(*m_match, m_router->takeStatus());
                bool returnPassed = false;
                for (const net::VoteState& vote : m_router->takeVoteStates()) {
                    m_match->postVoteState(vote);
                    returnPassed = returnPassed || vote.outcome == net::VoteOutcome::Passed;
                }
                m_match->setPeerRtt(m_router->matchRttMs());
                // The change the last frame's ticks or speed key made; a frame late in the log only.
                if (const std::uint32_t delay = m_match->matchHost().scheduler().delay();
                    delay != m_hostDelay) {
                    m_log.log(core::LogLevel::Info, "input delay {} -> {} ticks (highest RTT {} ms)",
                              m_hostDelay, delay, m_router->matchRttMs());
                    m_hostDelay = delay;
                }
                for (const host::LostPeer& lost : m_match->matchHost().takeLostPeers()) {
                    m_log.log(core::LogLevel::Info, "player of hand {} left the match; the hand idles",
                              lost.hand);
                }
                for (const net::DesyncNotice& desync : m_match->matchHost().takeDesyncs()) {
                    reportDesync(desync);
                }
                if (const std::size_t dropped = m_match->matchHost().dropped(); dropped > m_hostDropped) {
                    m_log.log(core::LogLevel::Debug, "host dropped {} messages", dropped - m_hostDropped);
                    m_hostDropped = dropped;
                }
                // Between two frames: no tick has run since the vote passed and none runs before the save.
                if (returnPassed) {
                    returnAfterVote();
                } else if (m_match->takeDevReturn() && !playerMode()) {
                    returnToLobby();
                }
            }
            if (m_remote) {
                if (std::optional<Transition> ended = serviceGuestMatch()) {
                    return *std::move(ended);
                }
            }
        }
        Transition transition = m_stack.top().frame();
        if (m_match && !waiting) {
            // The posts the player entered this frame go to the room like the lobby's.
            for (ChatAction& post : m_match->takeChatPosts()) {
                menu::LobbyRequest request;
                request.kind = menu::LobbyRequest::Kind::Chat;
                request.text = std::move(post.text);
                request.value = post.target;
                request.chatMode = post.mode;
                if (m_router) {
                    m_lobby->send(request);
                } else if (m_remote) {
                    m_remote->send(request);
                }
            }
        }
        if (waiting && m_router && m_router->phase() == host::RouterPhase::Match) {
            m_awaitingBegin = false;
            m_netStart.reset();
            installMatch();
        }
        serviceHostBeacon();
        if (m_match && m_ui && m_ui->panel().takeSettingsClosed()) {
            saveSettings(); // the form closed: written once, as when the Options page closes
        }
        playClicks();
        if (std::exchange(m_lobbySystemCue, false) && m_soundDirector) {
            m_soundDirector->playChat(SoundDirector::ChatCue::System);
        }
        updateMusic();
        return transition;
    }

    void Shell::updateMusic() {
        // The track buttons are taken even without sound, so a click is not heard later.
        const int step = m_stack.top().takeTrackStep();
        if (m_audio == nullptr) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        // The first frame, and a long stall (a modal drag), count as one short frame.
        const float seconds = std::min(std::chrono::duration<float>(now - m_lastMusicUpdate).count(), 1.0F);
        m_lastMusicUpdate = now;
        if (step != 0) {
            step > 0 ? m_audio->nextTrack() : m_audio->previousTrack();
        }
        m_audio->updateMusic(seconds);
        if (m_soundDirector) {
            m_soundDirector->update(seconds);
        }
        m_stack.top().setTrackTitle(m_audio->musicTitle());
    }

    // The briefing plays on its own stream while the music fades out and pauses; the same track comes back
    // once the briefing ends or is stopped (Remake's PauseMusicToPlayFile).
    void Shell::playBriefing() {
        const std::optional<std::filesystem::path> clip = m_menu->takeBriefingAudio();
        if (!clip || m_audio == nullptr) {
            return;
        }
        if (clip->empty()) {
            m_audio->stopOtherFile();
        } else if (const std::string error = m_audio->pauseMusicToPlayFile(*clip); !error.empty()) {
            m_log.log(core::LogLevel::Warning, "{}", error);
        }
    }

    void Shell::applySpeech() {
        // The speech follows the text language, so the units talk in the language the player reads, and is
        // re-picked on a live language switch. A missing folder, file or table leaves the units mute.
        auto voices = data::readUnitVoices(m_paths.dataDir / "sound" / "voices.json");
        if (!voices.ok()) {
            m_log.log(core::LogLevel::Warning, "{}; no unit voices", voices.error.toString());
            return;
        }
        const std::vector<std::string> english{"eng"};
        m_soundDirector->setVoices(
            speechFolder(m_paths.dataDir / "packs" / "speech", m_ui ? m_ui->languageChain() : english),
            std::move(voices.table));
    }

    void Shell::loadClickSounds() {
        const std::filesystem::path packDir = m_paths.dataDir / "packs";
        // Stone buttons fall back to the flat click when their own clip is missing.
        const auto bank = data::readSoundPack(packDir / "sounds.krpk");
        if (bank.ok()) {
            if (const data::SoundClip* clip = bank.value.clip(kClickOrdinal)) {
                m_flatClick = m_audio->addSound(clip->samples, clip->sampleRate);
                m_buttonClick = m_flatClick;
            }
            m_soundDirector.emplace(*m_audio, bank.value);
            applySpeech();
            auto houseWork = data::readHouseWorkSounds(m_paths.dataDir / "sound" / "house_work.json");
            if (houseWork.ok()) {
                m_soundDirector->setHouseWork(std::move(houseWork.table), bank.value);
            } else {
                m_log.log(core::LogLevel::Warning, "{}; no house work sounds", houseWork.error.toString());
            }
            auto workerSteps = data::readWorkerStepSounds(m_paths.dataDir / "sound" / "worker_steps.json");
            if (workerSteps.ok()) {
                m_soundDirector->setWorkerSteps(std::move(workerSteps.table), bank.value);
            } else {
                m_log.log(core::LogLevel::Warning, "{}; no worker step sounds", workerSteps.error.toString());
            }
        } else {
            m_log.log(core::LogLevel::Warning, "{}; no click sounds", bank.message);
        }
        const auto wav = data::readWavFile(packDir / "sounds" / "UI" / "ButtonClick.wav");
        if (wav.clip) {
            m_buttonClick = m_audio->addSound(wav.clip->samples, wav.clip->sampleRate);
        }
        if (m_soundDirector) {
            if (const auto victory = data::readWavFile(packDir / "sounds" / "Misc" / "Victory.wav");
                victory.clip) {
                m_soundDirector->setVictorySound(*victory.clip);
            }
            const auto trade =
                data::readWavFile(packDir / "sounds" / "Buildings" / "MarketPlace" / "Trade.wav");
            if (trade.clip) {
                m_soundDirector->setTradeSound(*trade.clip);
            }
            using ChatCue = SoundDirector::ChatCue;
            constexpr std::pair<ChatCue, const char*> chatSounds[] = {
                {ChatCue::Open, "ChatOpen.wav"},     {ChatCue::Close, "ChatClose.wav"},
                {ChatCue::Arrive, "ChatArrive.wav"}, {ChatCue::Team, "ChatTeam.wav"},
                {ChatCue::System, "ChatSystem.wav"},
            };
            for (const auto& [cue, file] : chatSounds) {
                if (const auto chat = data::readWavFile(packDir / "sounds" / "Chat" / file); chat.clip) {
                    m_soundDirector->setChatSound(cue, *chat.clip);
                }
            }
        }
    }

    void Shell::playClicks() {
        // Always taken, so a click made while no sound is loaded is not heard later.
        const ui::ClickSound sound = m_stack.top().takeClickSound();
        if (m_audio == nullptr || sound == ui::ClickSound::None) {
            return;
        }
        const std::optional<audio::SoundId>& id = sound == ui::ClickSound::Flat ? m_flatClick : m_buttonClick;
        if (id) {
            m_audio->playSound(*id);
        }
    }

    // The window is being dragged or resized and the OS has the event loop. One normal frame keeps the
    // picture and the fixed-step clock going; the viewport and layout follow the new size as in any frame.
    void Shell::liveFrame() {
        if (m_stack.empty()) {
            return;
        }
        Transition transition = currentFrame();
        if (transition.kind != Transition::Kind::None && !m_liveTransition) {
            m_liveTransition = std::move(transition); // runLoop acts on it once the OS returns the loop
        }
    }

    int Shell::runLoop() {
        // The UI is shared by the menu and the match; without it there is no menu either.
        if (m_ui && !m_options.startMatch) {
            openMenu();
        } else if (std::string error; !startMatch(error)) {
            return 1;
        }
        std::int64_t frames = 0;
        while (!m_window.shouldClose()) {
            Transition transition = currentFrame();
            if (transition.kind == Transition::Kind::None && m_liveTransition) {
                transition = std::move(*std::exchange(m_liveTransition, std::nullopt));
            }
            m_liveTransition.reset();
            switch (transition.kind) {
            case Transition::Kind::Quit:
                return 0;
            case Transition::Kind::StartMission:
                if (m_menu && !m_pendingStart) {
                    // The loading page is drawn by the next menu frame, which then builds the match.
                    m_menu->showLoading();
                    m_pendingStart = true;
                } else if (std::string error; !startMatch(error)) {
                    return 1;
                }
                break;
            case Transition::Kind::EndMatch: {
                const std::optional<menu::CampaignRef> campaign =
                    std::exchange(m_matchCampaign, std::nullopt);
                if (!campaign) {
                    if (m_matchFromLobby && m_lobby) {
                        returnToLobby();
                    } else {
                        endMatch();
                        if (m_remote || m_lobby) {
                            dropLobby();
                        }
                    }
                    break;
                }
                // Only a win changes the progress; Quit and Lost leave it as it was.
                closeMatch();
                if (transition.result == MatchResult::Won && !m_menu->recordCampaignWin(*campaign)) {
                    m_log.log(core::LogLevel::Warning, "cannot write the progress of campaign {}",
                              campaign->id);
                }
                if (transition.toCampaign) {
                    m_menu->showCampaignMap(campaign->id); // reopens it, so the newly opened flag shows
                } else {
                    m_menu->showMain();
                }
                break;
            }
            case Transition::Kind::Restart:
                // Only menu matches carry a Restart, so the menu exists; it draws the loading page, then the
                // next frame builds the match as StartMission does.
                m_menuCampaign = m_matchCampaign; // a restart is the same mission
                if (m_matchFromLobby && m_router) {
                    // The room stays with the local restart, but its router must release this match's host.
                    m_router->endMatch(host::KeepPeers{}, {});
                }
                m_lobbyStartPending = m_matchFromLobby; // a solo lobby's restart still returns to the lobby
                endMatch();
                m_menu->showLoading();
                if (transition.request) {
                    m_menuRequest = std::move(transition.request);
                    m_pendingStart = true;
                } else {
                    m_pendingLoad = std::move(transition.path);
                }
                break;
            case Transition::Kind::ShowError:
                if (!m_menu) {
                    m_log.log(core::LogLevel::Error, "{}", transition.text);
                    return 1;
                }
                endMatch();
                dropLobby();
                m_menu->showError(transition.text);
                break;
            case Transition::Kind::None:
                if (m_pendingStart) {
                    m_pendingStart = false;
                    if (std::string error; !startMatch(error)) {
                        dropLobby();
                        m_menu->showError(std::move(error)); // the menu keeps running
                    }
                } else if (m_pendingLoad) {
                    const std::filesystem::path path = std::move(*m_pendingLoad);
                    m_pendingLoad.reset();
                    if (std::string error; !loadMatch(path, error)) {
                        m_menu->showError(std::move(error));
                    }
                }
                break;
            case Transition::Kind::LoadSave:
                // From a running match (the sidebar Load page) the match closes silently first. The loading
                // page is drawn by the next menu frame, which then loads the save.
                if (m_match) {
                    closeMatch();
                }
                dropLobby();
                m_menu->setLastSave(transition.path.stem().string());
                m_menu->showLoading();
                m_pendingLoad = transition.path;
                break;
            }
            if (m_options.maxFrames && ++frames >= *m_options.maxFrames) {
                break;
            }
        }
        return 0;
    }

    Transition Shell::menuFrame() {
        m_window.pollEvents();
        if (!m_pendingLanguage.empty()) {
            switchLanguage(std::exchange(m_pendingLanguage, {}));
        }
        const platform::FramebufferSize size = m_window.framebufferSize();
        // before the cursor: a change rebuilds it
        const int scale = m_ui->frameScale(size);
        m_ui->showCursor(m_window, CursorKind::Default);
        const auto chatLinesBefore = m_chatLog.addedCount();
        const menu::MenuRequest request =
            m_menu->update(m_window.input(), {size.width * 100 / scale, size.height * 100 / scale}, scale);
        m_lobbySystemCue |= m_chatLog.addedCount() != chatLinesBefore;
        applyLive(); // the Options page changes it live
        switch (request.kind) {
        case menu::MenuRequest::Kind::StartMission:
            m_menuRequest = request.match;
            m_menuCampaign = m_menu->takeStartedCampaign();
            return Transition::startMission();
        case menu::MenuRequest::Kind::Quit:
            return Transition::quit();
        case menu::MenuRequest::Kind::SettingsClosed:
            saveSettings(); // leaving the options page writes the file; silent runs never do
            break;
        case menu::MenuRequest::Kind::LanguageChosen:
            // The loading page is drawn below; the next menu frame switches.
            m_menu->showLoading(m_ui->texts().text(316));
            m_pendingLanguage = request.language;
            break;
        case menu::MenuRequest::Kind::LoadSave:
            return Transition::loadSave(request.savePath);
        case menu::MenuRequest::Kind::DeveloperModeChanged:
            // Rebuilt at once (the language switch needs a frame for its loading page, this does not); what
            // the player set on the old menu goes through the settings.
            m_settings.menu = m_menu->memory();
            // The flag only sets the mode at startup (never written to the settings); the player's choice
            // in Options, already in m_settings, takes over from here.
            m_options.playerMode.reset();
            openMenu();
            m_menu->showOptions();
            // The new menu is drawn below without an update(): place it, or its pages flash unplaced.
            m_menu->place({size.width * 100 / scale, size.height * 100 / scale});
            break;
        case menu::MenuRequest::Kind::LobbyOpened: {
            dropLobby();
            m_chatLog.clear();
            const menu::LobbyPlayers& players = m_menu->lobbyPlayers();
            const menu::LobbySlot& own = players.slots[static_cast<std::size_t>(players.myRow)];
            m_lobby.emplace(m_mpMaps.maps(), m_ui->texts().text(kLocationText), roomEntropy(), own.name,
                            static_cast<std::uint32_t>(own.flagSprite), drawPlatformEntropy);
            if (const std::optional<std::string> failure = startHosting(request.port, request.serverName)) {
                m_log.log(core::LogLevel::Warning, "cannot host the lobby: {}", *failure);
                dropLobby();
                m_menu->showHostFailure(*failure);
            } else {
                refreshLobbySaves();
                m_lobbySystemCue = true;
            }
            break;
        }
        case menu::MenuRequest::Kind::LobbyLeft:
            dropLobby();
            break;
        case menu::MenuRequest::Kind::LobbyRequests:
            if (m_lobby) {
                for (const menu::LobbyRequest& lobbyRequest : request.lobby) {
                    m_lobby->send(lobbyRequest);
                }
            } else if (m_remote) {
                for (const menu::LobbyRequest& lobbyRequest : request.lobby) {
                    m_remote->send(lobbyRequest);
                }
            }
            break;
        case menu::MenuRequest::Kind::JoinRequested:
            startJoin(request);
            break;
        case menu::MenuRequest::Kind::JoinPassword:
            if (m_join && m_join->state() == JoinState::AwaitingPassword) {
                m_passwordShown = false;
                m_join->submitPassword(request.password, nowMs());
            }
            break;
        case menu::MenuRequest::Kind::JoinCancelled:
            if (m_join) {
                m_join->cancel();
                m_join.reset();
                m_passwordShown = false;
            }
            break;
        case menu::MenuRequest::Kind::RefreshServers:
            if (m_discovery) {
                m_discovery->refresh();
            }
            m_lanDetails.reset();
            break;
        case menu::MenuRequest::Kind::None:
            break;
        }
        joinFrame();
        remoteLobbyFrame();
        const bool startLobbyMatch = lobbyFrame();
        // Read clicks against the list drawn on the previous frame before applying discovery updates.
        serviceDiscovery();
        if (startLobbyMatch) {
            m_menuCampaign.reset();
            return Transition::startMission();
        }
        playBriefing();
        glViewport(0, 0, size.width, size.height);
        glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        if (size.width > 0 && size.height > 0) {
            if (std::optional<content::MapPreviewImage> preview = m_menu->takeMapPreview()) {
                m_ui->setMenuPreview(std::move(*preview));
            }
            m_ui->drawMenu(*m_menu, {size.width, size.height});
        }
        m_window.swapBuffers();
        return Transition::none();
    }

    void Shell::serviceDiscovery() {
        if (!m_menu->serverListOpen()) {
            m_discovery.reset();
            m_lanDetails.reset();
            return;
        }
        if (!m_discovery) {
            if (!m_enet) {
                m_enet.emplace();
            }
            m_discovery.emplace(m_enet->ok() ? net::openBeaconReceiver() : nullptr);
            if (!m_discovery->listening()) {
                m_log.log(core::LogLevel::Warning, "cannot listen for LAN servers on UDP port {}",
                          net::kBeaconPort);
            }
        }
        const bool listChanged =
            m_discovery->poll(nowMs(), m_hostBeacon ? m_hostBeacon->instanceId() : std::nullopt);
        if (!m_lanDetails) {
            m_lanDetails.emplace(m_enet->ok() ? net::openBeaconSender() : nullptr);
        }
        // Polled every frame: replies and the request timer do not depend on the beacon table changing.
        const bool detailsChanged =
            m_lanDetails->update(nowMs(), m_menu->selectedServerRoom(), m_discovery->entries());
        if (!listChanged && !detailsChanged) {
            return;
        }
        std::vector<menu::ServerRoom> rooms;
        rooms.reserve(m_discovery->entries().size());
        for (const net::BeaconEntry& entry : m_discovery->entries()) {
            menu::ServerRoom room;
            room.address = entry.address;
            room.port = entry.snapshot.gamePort;
            room.name = entry.snapshot.name;
            room.type = menu::ServerType::Local;
            room.locked = entry.snapshot.locked;
            room.state = beaconGameState(entry.snapshot.state);
            room.playerCount = entry.snapshot.players;
            room.beaconInstanceId = entry.instanceId;
            rooms.push_back(std::move(room));
        }
        m_lanDetails->apply(rooms, m_ui->languages());
        m_menu->setServerRooms(std::move(rooms));
    }

    void Shell::serviceHostBeacon() {
        if (!m_hostBeacon) {
            return;
        }
        switch (m_router->phase()) {
        case host::RouterPhase::Lobby:
            m_hostBeaconSnapshot.state = net::BeaconState::Lobby;
            break;
        case host::RouterPhase::Start:
            m_hostBeaconSnapshot.state = net::BeaconState::Loading;
            break;
        case host::RouterPhase::Match:
            m_hostBeaconSnapshot.state =
                m_pendingStart || m_pendingLoad ? net::BeaconState::Loading : net::BeaconState::Game;
            break;
        }
        const net::LobbyState& lobby = m_lobby->room().state();
        m_hostBeaconSnapshot.players =
            static_cast<std::uint8_t>(std::ranges::count_if(lobby.slots, [](const net::LobbySlotState& slot) {
                return slot.kind == net::LobbySlotKind::Human && slot.peer != DevGuest::kGuestPeer;
            }));
        m_hostBeaconSnapshot.maxPlayers = static_cast<std::uint8_t>(lobby.slots.size());
        m_hostBeaconSnapshot.locked = lobby.locked;
        const auto details = [this] {
            return net::lanDetailsFromLobby(m_lobby->room().state(), DevGuest::kGuestPeer);
        };
        if (!m_hostBeacon->tick(nowMs(), m_hostBeaconSnapshot, details) && !m_hostBeaconWarned) {
            m_log.log(core::LogLevel::Warning, "cannot send LAN announcement on UDP port {}",
                      net::kBeaconPort);
            m_hostBeaconWarned = true;
        }
    }

    bool Shell::lobbyFrame() {
        if (!m_lobby) {
            return false;
        }
        // The router is the only reader of the room's endpoints, so it runs first: what it routes reaches
        // the owner within this poll.
        serviceRouter();
        serviceLobbySaveRequest();
        std::vector<LobbyEvent> events = m_lobby->poll();
        if (m_devGuest) {
            // The guest answers a state change (an option takes its ready back) within the same frame, so the
            // menu never draws the one frame in which Start is grey. Only the newest state is shown.
            m_devGuest->step(m_lobby->room().state());
            serviceRouter();
            for (LobbyEvent& event : m_lobby->poll()) {
                events.push_back(std::move(event));
            }
            const auto isPlayers = [](const LobbyEvent& event) {
                return std::holds_alternative<menu::LobbyPlayers>(event);
            };
            std::vector<LobbyEvent> shown;
            for (std::size_t i = events.size(); i-- > 0;) {
                // Walking backwards keeps the newest state and drops the older ones.
                if (!isPlayers(events[i]) || std::ranges::none_of(shown, isPlayers)) {
                    shown.push_back(std::move(events[i]));
                }
            }
            std::ranges::reverse(shown);
            events = std::move(shown);
        }
        bool startsMatch = false;
        for (LobbyEvent& event : events) {
            if (auto* players = std::get_if<menu::LobbyPlayers>(&event)) {
                updateLobbyPlayers(std::move(*players), !m_awaitingBegin);
            } else if (const auto* line = std::get_if<LobbyChat>(&event)) {
                addLobbyChatLine(*line);
            } else if (auto* start = std::get_if<content::MatchRequest>(&event)) {
                // An aborted start reopened the room after its MatchStart was read: nothing to start.
                if (!m_lobby->room().matchStart()) {
                    continue;
                }
                // The room is this machine's, so its MatchStart is read there rather than carried in the
                // event. The room stays, inert, for the lobby the match returns to. The chat lines that
                // follow the start in this batch are still delivered.
                m_netStart = *m_lobby->room().matchStart();
                m_menuRequest = std::move(*start);
                m_lobbyStartPending = true;
                startsMatch = true;
            }
        }
        return startsMatch;
    }

    void Shell::updateLobbyPlayers(menu::LobbyPlayers players, bool announceRoster) {
        if (announceRoster) {
            const auto peers = [this](const menu::LobbyPlayers& roster) {
                std::vector<std::uint32_t> ids;
                for (std::size_t row = 0; row < roster.slots.size(); ++row) {
                    const menu::LobbySlot& slot = roster.slots[row];
                    if (static_cast<int>(row) != roster.myRow && slot.kind == menu::LobbySlotKind::Human &&
                        !(m_devGuest && slot.playerId == DevGuest::kGuestPeer)) {
                        ids.push_back(slot.playerId);
                    }
                }
                std::ranges::sort(ids);
                return ids;
            };
            m_lobbySystemCue |= peers(m_menu->lobbyPlayers()) != peers(players);
        }
        const auto chatLinesBefore = m_chatLog.addedCount();
        m_menu->setLobbyPlayers(std::move(players));
        m_lobbySystemCue |= m_chatLog.addedCount() != chatLinesBefore;
    }

    void Shell::addLobbyChatLine(const LobbyChat& line) {
        const auto chatLinesBefore = m_chatLog.addedCount();
        m_menu->addLobbyChatLine(line.senderRow, line.mode, line.target, line.text);
        if (m_soundDirector && m_chatLog.addedCount() != chatLinesBefore) {
            using ChatCue = SoundDirector::ChatCue;
            m_soundDirector->playChat(line.mode == menu::ChatMode::All ? ChatCue::Arrive : ChatCue::Team);
        }
    }

    void Shell::addLobbySystemLine(std::string line) {
        const auto chatLinesBefore = m_chatLog.addedCount();
        m_menu->addLobbySystemLine(std::move(line));
        m_lobbySystemCue |= m_chatLog.addedCount() != chatLinesBefore;
    }

    void Shell::refreshLobbySaves() {
        if (!m_lobby || !m_rulesFingerprint) {
            return;
        }
        std::vector<std::pair<std::int64_t, std::string>> saves;
        std::error_code error;
        for (std::filesystem::directory_iterator it(m_paths.savesMpDir, error), end; !error && it != end;
             it.increment(error)) {
            std::error_code fileError;
            const std::filesystem::path& path = it->path();
            if (path.extension() != kLobbySaveExtension || !it->is_regular_file(fileError)) {
                continue;
            }
            const std::u8string stem = path.stem().u8string();
            if (stem.empty() || stem.size() > net::kMaxLobbyText) {
                continue;
            }
            const content::SaveSessionResult read = content::readSaveSession(path, *m_rulesFingerprint);
            if (read.status == content::SaveStatus::Ok && !read.session->netMatch.hands.empty()) {
                saves.emplace_back(read.header->saveTime, std::string(stem.begin(), stem.end()));
            }
        }
        std::ranges::sort(saves, [](const auto& a, const auto& b) {
            return a.first == b.first ? a.second < b.second : a.first > b.first;
        });
        std::vector<std::string> names;
        const std::size_t count = std::min(saves.size(), net::kMaxOfferedSaves);
        names.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            names.push_back(std::move(saves[i].second));
        }
        m_lobby->room().setOfferedSaves(std::move(names));
    }

    void Shell::serviceLobbySaveRequest() {
        host::LobbyRoom& room = m_lobby->room();
        const std::optional<std::string> name = room.takeSaveRequest();
        if (!name || !m_rulesFingerprint) {
            return;
        }
        const content::ReadSaveResult read =
            content::readSave(lobbySavePath(m_paths.savesMpDir, *name), *m_rulesFingerprint);
        if (read.save && !read.save->session.netMatch.hands.empty()) {
            host::LobbySave save = host::describeSave(*name, *read.save);
            const auto seated =
                std::ranges::count(room.state().slots, net::LobbySlotKind::Human, &net::LobbySlotState::kind);
            if (static_cast<std::size_t>(seated) > save.hands.size()) {
                return; // the save is still valid for a room with fewer players
            }
            if (room.enterSaveMode(std::move(save))) {
                return;
            }
        }
        room.refuseSave(*name);
        if (room.state().owner == LobbySession::kOwnerPeer) {
            addLobbySystemLine(m_ui->texts().text(data::kTextSaveUnreadable));
        }
    }

    void Shell::serviceRouter() {
        m_router->poll(nowMs());
        for (const host::PeerLoss& loss : m_router->takeLost()) {
            if (!m_match) {
                m_log.log(core::LogLevel::Debug, "lobby peer {} left", loss.peer);
            }
        }
        if (const std::vector<host::StartAbort> aborts = m_router->takeAborts(); !aborts.empty()) {
            abortToLobby(aborts);
        }
    }

    void Shell::abortToLobby(const std::vector<host::StartAbort>& aborts) {
        const std::optional<net::MatchStart> start = std::exchange(m_netStart, std::nullopt);
        std::vector<std::string> lines;
        for (const host::StartAbort& abort : aborts) {
            std::string name;
            if (start) {
                for (const net::MatchStartSlot& slot : start->slots) {
                    if (slot.kind == net::LobbySlotKind::Human && slot.peer == abort.peer) {
                        name = slot.name;
                    }
                }
            }
            std::string line = startAbortLine(m_ui->texts(), abort.message, std::move(name));
            m_log.log(core::LogLevel::Info, "start aborted: {}", line);
            lines.push_back(std::move(line));
        }
        if (m_match) {
            closeMatch();
        }
        m_awaitingBegin = false;
        m_pendingStart = false;
        m_menuRequest.reset();
        m_lobbyStartPending = false;
        m_matchFromLobby = false;
        // The router reopened the room already; the owner's view only has to catch up with it.
        m_lobby->syncState();
        m_menu->returnToLobby(m_lobby->players());
        for (std::string& line : lines) {
            addLobbySystemLine(std::move(line));
        }
    }

    std::uint64_t Shell::roomEntropy() const {
        return m_options.matchSeed ? *m_options.matchSeed : drawPlatformEntropy();
    }

    std::optional<std::string> Shell::startHosting(int port, std::string_view name) {
        // The listener's peers count up from here, above the local peers (room 0, owner 1, test guest 2).
        constexpr net::PeerId kFirstRemotePeer = 3;
        constexpr std::size_t kPendingPeers = 4;
        if (port <= 0 || port > 65535) {
            return "invalid port";
        }
        // Without the rules fingerprint a joiner cannot be checked; only a developer run hosts like that.
        if (!m_rulesFingerprint && playerMode()) {
            return "game data unavailable";
        }
        if (!m_enet) {
            m_enet.emplace();
        }
        if (!m_enet->ok()) {
            return "network unavailable";
        }
        m_listener = net::EnetTransport::listen(*m_enet, kFirstRemotePeer, static_cast<std::uint16_t>(port),
                                                net::kMaxLobbySlots + kPendingPeers);
        if (!m_listener) {
            return "port " + std::to_string(port) + " is unavailable";
        }
        if (m_rulesFingerprint) {
            m_lobby->room().setJoinPolicy({.label = core::versionLabel(),
                                           .rulesFingerprint = *m_rulesFingerprint,
                                           .playerBuild = m_options.playerBuild});
        } else {
            // Reached only in a development build (a player build returned above without a fingerprint).
            m_lobby->room().acceptAnyBuild();
        }
        m_router.emplace(m_lobby->room(), LobbySession::kOwnerPeer, [this] { return roomEntropy(); }, &m_log);
        m_router->addLocal(m_lobby->roomEnd(), LobbySession::kOwnerPeer);
        m_lobby->setRouted();
        if (!playerMode()) {
            m_devGuest.emplace(m_lobby->room(), LobbySession::kRoomPeer);
            m_router->addStandIn(m_devGuest->roomEnd(), DevGuest::kGuestPeer);
        }
        m_router->addEndpoint(*m_listener);
        m_hostBeacon.emplace(net::openBeaconSender());
        if (!m_hostBeacon->instanceId()) {
            m_log.log(core::LogLevel::Warning, "cannot open LAN announcement on UDP port {}",
                      net::kBeaconPort);
            m_hostBeacon.reset();
        } else {
            m_hostBeaconSnapshot.name = net::lanLabel(name, net::kMaxBeaconNameBytes);
            m_hostBeaconSnapshot.gamePort = m_listener->port();
            m_hostBeaconWarned = false;
        }
        return std::nullopt;
    }

    std::uint64_t Shell::nowMs() const {
        return static_cast<std::uint64_t>(m_clock.nowNs() / 1'000'000);
    }

    void Shell::startJoin(const menu::MenuRequest& request) {
        dropLobby();
        if (!m_rulesFingerprint && playerMode()) {
            m_menu->showJoinFailure("game data unavailable");
            return;
        }
        if (!m_enet) {
            m_enet.emplace();
        }
        if (!m_enet->ok()) {
            m_menu->showJoinFailure("network unavailable");
            return;
        }
        constexpr net::PeerId kHostPeer = 1;
        if (request.port <= 0 || request.port > 65535) {
            m_menu->showJoinFailure("invalid port");
            return;
        }
        std::unique_ptr<net::EnetTransport> transport = net::EnetTransport::connect(
            *m_enet, kHostPeer, request.address, static_cast<std::uint16_t>(request.port));
        if (!transport) {
            m_menu->showJoinFailure("address " + request.address + " does not resolve");
            return;
        }
        m_joinTarget = {.address = request.address, .port = request.port};
        m_join.emplace(std::move(transport), kHostPeer,
                       net::LobbyJoin{.name = request.playerName,
                                      .flag = static_cast<std::uint32_t>(request.flagSprite),
                                      .label = core::versionLabel(),
                                      .rulesFingerprint = m_rulesFingerprint.value_or(0)},
                       nowMs());
    }

    void Shell::joinFrame() {
        if (!m_join) {
            return;
        }
        m_join->poll(nowMs());
        switch (m_join->state()) {
        case JoinState::Connecting:
            break;
        case JoinState::AwaitingPassword:
            if (!m_passwordShown) {
                m_passwordShown = true;
                m_menu->showJoinPassword();
            }
            break;
        case JoinState::Failed:
            m_menu->showJoinFailure(joinFailureText(*m_join->error(), m_ui->texts(), core::versionLabel()));
            m_join.reset();
            m_passwordShown = false;
            break;
        case JoinState::Cancelled:
            m_join.reset();
            m_passwordShown = false;
            break;
        case JoinState::Joined: {
            JoinedLink link = *m_join->takeLink();
            m_join.reset();
            m_passwordShown = false;
            m_chatLog.clear();
            m_remote.emplace(std::move(link), m_mpMaps.maps(), m_ui->texts().text(kLocationText),
                             [](const content::MapEntry& map) { return content::mapContentHash(map); });
            const std::string address = m_joinTarget.address;
            m_menu->showLobby(menu::LobbyRole::Guest,
                              {.serverName = address + ":" + std::to_string(m_joinTarget.port),
                               .roomIndex = 0,
                               .address = address,
                               .port = m_joinTarget.port,
                               .description = {},
                               .password = {}},
                              m_remote->players(), true);
            m_lobbySystemCue = true;
            break;
        }
        }
    }

    std::optional<Transition> Shell::serviceGuestMatch() {
        if (m_match->quitDuringLinkLoss()) {
            m_remote->leave();
            return std::nullopt;
        }
        const auto rosterVersion = m_remote->rosterVersion();
        const RemoteLobby::MatchLinkUpdate update =
            m_remote->pollMatch(nowMs(), m_match->nextTurnKey(), [this] {
                m_match->postPlayerNotice(sim::kNoHand, kReconnectAttemptText);
                return net::EnetTransport::connect(*m_enet, m_remote->hostPeer(), m_joinTarget.address,
                                                   static_cast<std::uint16_t>(m_joinTarget.port));
            });
        m_match->setChat(m_chatLog, m_remote->players());
        for (const LobbyChat& line : m_remote->takeChat()) {
            addMatchChatLine(m_remote->players(), line);
        }
        postPeerNotices(*m_match, m_remote->takeStatus());
        for (const net::VoteState& vote : m_remote->takeVotes()) {
            m_match->postVoteState(vote);
        }
        if (const auto* accepted = std::get_if<net::RejoinAccepted>(&update)) {
            m_match->resumeGuest({.toHost = &m_remote->transport(), .hostPeer = m_remote->hostPeer()},
                                 accepted->lastIntentSeq);
        }
        if (m_remote->takeReturn()) {
            m_syncingRemoteRoster = rosterVersion == m_remote->rosterVersion();
            // The host's room state follows on this link and reaches the lobby page through remoteLobbyFrame.
            m_log.log(core::LogLevel::Info, "the host returned the match to the lobby");
            // The guest's own paused, at its own tick; the lobby loads the host's.
            if (const std::string name(kPausedSaveName); !m_match->saveNamed(name)) {
                m_log.log(core::LogLevel::Warning, "cannot write the save {}", name);
            }
            closeMatch();
            m_menu->returnToLobby(m_remote->players());
            return Transition::none();
        }
        passTurnsToMatch();
        const auto* wait = std::get_if<WaitMode>(&update);
        // The host-lost autosave, from which a guest can host the match on: once when the link is lost
        // (before a reconnect, which may still succeed) and when the host quit on purpose (610). A refusal
        // writes none: this player was put out of the match. A link that cannot come back after a
        // Reconnecting wait was saved when the wait began.
        const bool linkLost = wait != nullptr && *wait == WaitMode::Reconnecting &&
                              m_match->waitMode() != WaitMode::Reconnecting;
        const auto* error = std::get_if<GuestMatchError>(&update);
        if (linkLost || (error != nullptr && *error == GuestMatchError::HostQuit)) {
            m_match->autosaveNow();
        }
        if (error != nullptr) {
            std::string text = guestMatchErrorText(m_ui->texts(), *error, m_remote->hostName());
            m_log.log(core::LogLevel::Info, "lost the host during the match: {}", text);
            return Transition::showError(std::move(text));
        }
        m_match->setWaitMode(wait != nullptr ? *wait : WaitMode::Others);
        for (const std::uint8_t hand : m_match->takeGuestDrops()) {
            m_remote->requestDrop(hand);
        }
        return std::nullopt;
    }

    void Shell::addMatchChatLine(const menu::LobbyPlayers& players, const LobbyChat& line) {
        if (line.senderRow >= 0 && line.senderRow < menu::kLobbySlots) {
            const menu::LobbySlot& sender = players.slots[static_cast<std::size_t>(line.senderRow)];
            if (sender.kind == menu::LobbySlotKind::Human && m_chatLog.isMuted(sender.playerId)) {
                return; // a muted player's lines are dropped in every mode
            }
        }
        m_chatLog.addLine(menu::formatReceivedLine(players, line.senderRow, line.mode, line.target, line.text,
                                                   menu::chatLabels(m_ui->texts())));
        if (m_match) {
            m_match->onChatLine(line.mode);
        }
    }

    void Shell::passTurnsToMatch() {
        if (!m_match) {
            return;
        }
        for (net::TurnBundle& bundle : m_remote->takeTurns()) {
            static_cast<void>(m_match->pushTurn(std::move(bundle)));
        }
        if (m_match->takeReturnVote()) {
            m_remote->sendReturnVote();
        }
        m_match->setGuestWaited(m_remote->waitedHands());
        m_match->setGuestCanDrop(m_remote->ownsMatch());
        if (const std::optional<int> speed = m_remote->hostSpeed()) {
            m_match->setGuestSpeed(*speed);
        }
        if (const std::optional<net::DesyncNotice> desync = m_remote->takeDesync()) {
            reportDesync(*desync);
        }
    }

    void Shell::logDesync(const net::DesyncNotice& notice) {
        m_log.log(
            core::LogLevel::Error,
            "desync detected at tick {}: host hash {:016x}, hash of peer {} {:016x}; the match is frozen",
            notice.ticks, notice.hostHash, notice.peer, notice.peerHash);
    }

    void Shell::reportDesync(const net::DesyncNotice& notice) {
        logDesync(notice);
        m_match->showDesync(notice,
                            [this, tick = notice.ticks](const GameSession& session, const Camera& camera) {
                                return writeDiagnostic(tick, session, camera);
                            });
    }

    std::string Shell::writeDiagnostic(std::uint64_t desyncTick, const GameSession& session,
                                       const Camera& camera) {
        const DiagnosticSaveResult written = writeDiagnosticSave(
            m_paths.savesDir, desyncTick,
            matchSave(m_saveTemplate ? *m_saveTemplate : m_diagnosticBase, session, camera));
        if (!written.error.empty()) {
            m_log.log(core::LogLevel::Error, "cannot write the diagnostic save {}: {}", written.path.string(),
                      written.error);
            return {};
        }
        m_log.log(core::LogLevel::Info, "diagnostic save of the desync written to {}", written.path.string());
        return written.path.string();
    }

    void Shell::remoteLobbyFrame() {
        if (!m_remote) {
            return;
        }
        const auto rosterVersion = m_remote->rosterVersion();
        std::vector<LobbyEvent> events = m_remote->poll();
        const std::optional<RemoteLobby::GuestAbort> abort = m_remote->takeAbort();
        for (LobbyEvent& event : events) {
            if (auto* players = std::get_if<menu::LobbyPlayers>(&event)) {
                const bool syncing = std::exchange(m_syncingRemoteRoster, false);
                updateLobbyPlayers(std::move(*players), !syncing && !m_awaitingBegin && !abort);
            } else if (const auto* line = std::get_if<LobbyChat>(&event)) {
                addLobbyChatLine(*line);
            }
        }
        // Turns that follow MatchBegin in the same batch, or precede it, wait in the match from here on.
        passTurnsToMatch();
        if (m_remote->left()) {
            // Name the host if they leave while guests are waiting for the start.
            const bool inStart = m_remote->starting() || m_awaitingBegin;
            if (m_match) {
                closeMatch();
            }
            m_awaitingBegin = false;
            const std::string text = inStart && *m_remote->left() == JoinFailure::ServerStopped
                                         ? m_ui->texts().text(kHostQuitText, m_remote->hostName())
                                         : joinFailureText({.kind = *m_remote->left()}, m_ui->texts(), {});
            m_log.log(core::LogLevel::Info, "left the remote lobby: {}", text);
            dropLobby();
            m_menu->showLobbyEnded(text);
            return;
        }
        if (abort) {
            m_syncingRemoteRoster = rosterVersion == m_remote->rosterVersion();
            if (m_match) {
                closeMatch();
            }
            m_awaitingBegin = false;
            std::string line = startAbortLine(m_ui->texts(), abort->message, abort->name);
            m_log.log(core::LogLevel::Info, "start aborted: {}", line);
            m_menu->returnToLobby(m_remote->players());
            addLobbySystemLine(std::move(line));
        }
        if (m_remote->starting() && !m_awaitingBegin) {
            m_awaitingBegin = true;
            m_menu->showLoading(m_ui->texts().text(kWaitingText));
        }
        if (const std::optional<net::MatchSnapshot> snapshot = m_remote->takeSnapshot()) {
            startGuestMatch(*snapshot);
        }
        if (m_remote->takeBegun()) {
            m_awaitingBegin = false;
            installMatch(); // the next frame runs the match
            if (m_match) {
                // After the screen has set up the panel the chat goes into.
                m_match->setChat(m_chatLog, m_remote->players());
            }
        }
    }

    void Shell::startGuestMatch(const net::MatchSnapshot& snapshot) {
        GuestLoad load = loadGuestStart(
            *m_remote->start(), snapshot, m_remote->self(), m_mpMaps.maps(),
            [](const content::MapEntry& map) { return content::mapContentHash(map); }, m_assets.sim,
            m_assets.importData, m_rulesFingerprint, m_log);
        if (!load.match) {
            m_log.log(core::LogLevel::Error, "cannot load the network match's start: {} ({})",
                      startFailureText(load.failure), load.detail);
            // The host answers with StartAborted, which brings this guest back to the lobby page.
            m_remote->reportLoad(load.failure);
            return;
        }
        GuestMatch& match = *load.match;
        m_matchFromLobby = false;
        m_matchCampaign.reset();
        m_saveTemplate.reset();
        // A guest saves its own match too, so that after a lost host one of the guests can host it on.
        if (m_rulesFingerprint) {
            content::SaveFile& save = m_saveTemplate.emplace();
            save.header.rulesFingerprint = *m_rulesFingerprint;
            save.header.mapName = match.mapName;
            save.header.mapPath = storeMapPath(match.mapPath, mapRoots(m_paths));
            save.header.mode = match.mode;
            save.header.localHand = match.localHand;
            save.session.playerColors = match.playerColors;
            save.session.look = match.look; // before the session takes it
            save.session.seed = match.world.seed();
            save.session.localHand = match.localHand;
            save.session.mode = match.mode;
            // As the host keeps them, so a guest hosting on after a lost host can still offer these hands.
            save.session.netMatch.hands = host::absentSavedHands(m_remote->savedHands(), *m_remote->start());
        }
        // No controllers: the host runs the computer hands and sends their commands with its turns.
        enterMatch(std::move(match.world), std::move(match.look), match.playerColors, match.localHand,
                   nullptr, {}, std::nullopt, match.mapPath, {}, match.startTile, match.inputDelay,
                   match.speedTenths,
                   GameSession::GuestLink{.toHost = &m_remote->transport(), .hostPeer = m_remote->hostPeer()},
                   *m_remote->start(), std::move(match.inbox));
        std::array<std::string, sim::kMaxPlayers> names;
        for (const net::MatchStartSlot& slot : m_remote->start()->slots) {
            if (slot.hand < names.size()) {
                names[slot.hand] = slot.name;
            }
        }
        m_match->setPlayerNames(std::move(names));
        // The world is on the GPU and its first turns are ready before the guest acknowledges the start.
        m_remote->reportLoad(std::nullopt);
    }

    void Shell::dropLobby() {
        m_syncingRemoteRoster = false;
        m_hostBeacon.reset();
        m_join.reset();
        m_passwordShown = false;
        if (m_remote) {
            m_remote->leave();
            m_remote.reset();
        }
        m_router.reset();
        m_devGuest.reset();
        m_lobby.reset();
        m_listener.reset();
        m_lobbyStartPending = false;
        m_matchFromLobby = false;
    }

    void Shell::returnToLobby(const net::ReturnToLobby& notice) {
        // The guests are told and stay in the room: one left in the match would wait for turns forever.
        if (m_router) {
            m_router->endMatch(host::KeepPeers{}, notice);
        }
        closeMatch();
        m_matchFromLobby = false;
        m_lobby->reopen(roomEntropy());
        if (!notice.saveName.empty()) {
            selectReturnSave(notice.saveName);
        }
        m_menu->returnToLobby(m_lobby->players());
    }

    void Shell::returnAfterVote() {
        const std::string name(kPausedSaveName);
        // The write seals the intents in flight first, so the file holds the world at its tick T with the
        // turns after it.
        if (!m_match->saveNamed(name)) {
            m_log.log(core::LogLevel::Warning, "cannot write the save {}; the return vote fails", name);
            m_router->failReturnVote();
            return;
        }
        returnToLobby({.saveName = name, .tick = m_match->worldTick()});
    }

    void Shell::selectReturnSave(const std::string& name) {
        refreshLobbySaves();
        host::LobbyRoom& room = m_lobby->room();
        if (m_rulesFingerprint) {
            const content::ReadSaveResult read =
                content::readSave(lobbySavePath(m_paths.savesMpDir, name), *m_rulesFingerprint);
            // Every kept peer is seated on the hand of its name, as with a save the owner picks.
            if (read.save && room.enterSaveMode(host::describeSave(name, *read.save))) {
                m_lobby->syncState();
                return;
            }
        }
        m_log.log(core::LogLevel::Warning, "cannot select the save {} in the lobby", name);
        room.refuseSave(name);
        m_lobby->syncState();
    }

    void Shell::openMenu() {
        const bool firstMenu = !m_menu;
        m_discovery.reset();
        dropLobby(); // it reads the catalogue rescanned below
        m_mpMaps = content::MapCatalog::scan(m_paths.mapsMpDir, m_ui->languageChain());
        m_menu.emplace(m_ui->assets(), m_ui->texts(),
                       content::MapCatalog::scan(m_paths.mapsDir, m_ui->languageChain()), m_mpMaps,
                       m_assets.importData, m_assets.mapPreviewRules, m_settings.menu, m_settings,
                       menu::LanguageList{m_ui->languages(), m_ui->language(), m_ui->fontsFull()},
                       m_paths.savesDir, m_rulesFingerprint,
                       content::CampaignCatalog::scan(m_paths.campaignsDir, m_ui->languageChain(), m_log),
                       m_ui->campaignFolders(), m_options.unlockCampaigns,
                       data::areaAccess(m_assets.maturity, playerMode()), !playerMode(), m_chatLog, m_log);
        m_menu->useExternalLobby();
        // A rebuilt menu keeps its screen, which may be the one whose frame asked for the rebuild.
        if (firstMenu) {
            m_stack.replaceBottom(std::make_unique<MenuScreen>(MenuScreen::Calls{
                .frame = [this] { return menuFrame(); },
                .takeClickSound = [this] { return m_menu->takeClickSound(); },
                .showLoading =
                    [this](const std::string& title) {
                        title.empty() ? m_menu->showLoading() : m_menu->showLoading(title);
                    },
                .showError = [this](const std::string& text) { m_menu->showError(text); }}));
        }
    }

    // Precedence: the command-line flag, then the Options setting, then the build default.
    bool Shell::playerMode() const {
        if (m_options.playerMode) {
            return *m_options.playerMode;
        }
        if (m_settings.developerMode) {
            return !*m_settings.developerMode;
        }
        return m_options.playerBuild;
    }

    void Shell::switchLanguage(const std::string& code) {
        // The old texts and fonts stay when the files cannot be read (a warning is printed). Fonts already
        // full stay full until the next start.
        if (auto language = loadUiLanguage(m_paths.dataDir / "packs", m_paths.dataDir, code,
                                           m_settings.display.loadFullFonts || m_ui->fontsFull(), m_log)) {
            m_ui->setLanguage(std::move(*language));
        }
        if (m_soundDirector) {
            applySpeech();
        }
        // What the player set on the old menu goes to the new one through the settings.
        m_settings.menu = m_menu->memory();
        if (!m_options.languageGiven) {
            m_settings.language = m_ui->language(); // written when the Options page closes
        }
        openMenu(); // rescans the maps with the new language chain
        m_menu->showOptions();
    }

    const std::filesystem::path& Shell::saveDirectory(const GameSession& session) const noexcept {
        return session.isNetworkMatch() ? m_paths.savesMpDir : m_paths.savesDir;
    }

    bool Shell::saveAs(const std::string& name, GameSession& session, const Camera& camera) {
        content::SaveFile save = currentSave(session, camera);
        save.session.lastSaveName = name;
        if (!writeNamedSave(saveDirectory(session), name, save)) {
            m_log.log(core::LogLevel::Warning, "cannot write the save {}", name);
            return false;
        }
        if (m_menu && !session.isNetworkMatch()) {
            m_menu->setLastSave(name);
        }
        if (session.isNetworkMatch()) {
            refreshLobbySaves();
        }
        return true;
    }

    void Shell::autosave(GameSession& session, const Camera& camera) {
        if (!m_settings.gameplay.autosave) {
            return; // read at call time: the settings form can switch it during the match
        }
        const std::filesystem::path& directory = saveDirectory(session);
        if (!writeAutosave(directory, currentSave(session, camera))) {
            m_log.log(core::LogLevel::Warning, "cannot write an autosave to {}", directory.string());
        } else if (session.isNetworkMatch()) {
            refreshLobbySaves();
        }
    }

    // The running match from m_saveTemplate as it is now; the template already holds the rows of the saved
    // hands nobody took at a resume.
    content::SaveFile Shell::currentSave(GameSession& session, const Camera& camera) const {
        // The saved world owns turn T, so the hash and turns block must both come after the seal.
        session.sealForSave();
        content::SaveFile save = matchSave(*m_saveTemplate, session, camera);
        save.turns = session.savedTurns();
        if (const auto& start = session.networkStart()) {
            content::SaveNetMatch& match = save.session.netMatch;
            match.mapKey = start->mapKey;
            match.mapHash = start->mapHash;
            match.speedTenths = start->speedTenths;
            core::StateHasher hasher;
            session.world().hashState(hasher);
            match.stateHash = hasher.value();
            for (const net::MatchStartSlot& slot : start->slots) {
                if (slot.kind == net::LobbySlotKind::Human) {
                    match.hands.push_back(
                        {.hand = slot.hand,
                         .location = slot.location,
                         .team = slot.team,
                         .color = slot.color,
                         .name = slot.name,
                         .inMatch = session.world().handOutcome(slot.hand) == sim::HandOutcome::Playing &&
                                    !session.handDeparted(slot.hand)});
                }
            }
        }
        return save;
    }

    void Shell::installMatch() {
        if (!m_pendingMatch) {
            return;
        }
        m_stack.push(std::move(m_pendingMatch));
    }

    void Shell::closeMatch() {
        const bool shown = m_match != nullptr && !m_pendingMatch;
        m_match = nullptr; // before the screen is destroyed
        m_pendingMatch.reset();
        if (shown && m_menu) {
            m_stack.pop();
        }
        m_saveTemplate.reset();
        m_diagnosticBase = {};
        if (!m_menu) {
            openMenu(); // the match came from the command line; the menu takes its place on the stack
        }
    }

    void Shell::endMatch() {
        closeMatch();
        m_menu->onMatchEnded();
    }

    bool Shell::startMatch(std::string& pageText) {
        saveSettings(); // a crash in the match must not lose what the menu changed
        std::string error;
        // Either the scenario's world or the map to build one from (--scenario excludes --map).
        std::optional<content::Scenario> scenario;
        std::optional<content::MatchSetup> setup;
        const host::LobbySave* saved = m_lobbyStartPending && m_lobby->room().saveDescription()
                                           ? &*m_lobby->room().saveDescription()
                                           : nullptr;
        m_matchFromLobby = false;
        std::uint64_t matchSeed = 0;
        bool fromMenu = false;             // only menu matches are saved, never --map or --scenario
        std::optional<Transition> restart; // what the results screen's Restart does; none: no button
        if (!m_options.scenarioPath.empty()) {
            scenario = loadStartingScenario(m_options, m_paths.dataDir, m_assets, error, m_log);
            if (scenario) {
                // The scenario's world is built with its seed already (--seed replaced the file's in
                // loadScenario).
                matchSeed = scenario->seed;
            }
        } else {
            fromMenu = m_menuRequest.has_value();
            m_matchCampaign = fromMenu ? std::exchange(m_menuCampaign, std::nullopt) : std::nullopt;
            content::MatchRequest request = m_menuRequest ? *m_menuRequest : commandLineRequest(m_options);
            m_matchFromLobby = fromMenu && std::exchange(m_lobbyStartPending, false);
            const auto humans = std::ranges::count_if(request.slots, [](const content::MatchSlot& slot) {
                return slot.kind == content::SlotKind::Human;
            });
            // A match of several humans has no Restart: they go back to the lobby together.
            if (fromMenu && humans <= 1 && !saved) {
                // Before --hand is put in, and without the lobby's seed: a restart draws a new one.
                content::MatchRequest again = request;
                again.seed = 0;
                restart = Transition::restart(std::move(again));
            }
            m_menuRequest.reset();
            // A lobby start brings the room's seed, which every peer of the match must share; --seed reaches
            // it as the room's entropy instead of replacing it here.
            if (m_options.matchSeed && !m_matchFromLobby) {
                request.seed = *m_options.matchSeed;
            } else if (request.seed == 0 && !saved) {
                request.seed = drawPlatformEntropy();
            }
            if (!request.hand) {
                request.hand = m_options.hand; // --hand; a hand chosen in the menu wins
            }
            matchSeed = request.seed;
            content::AssembleResult assembled =
                content::assembleMatch(request, m_assets.sim, m_assets.importData, m_log);
            if (assembled.ok()) {
                setup = std::move(assembled.setup);
            } else {
                error = std::move(assembled.error);
                // The page names the file and puts the detail in a paragraph of its own.
                pageText = request.mapPath.empty() || !m_ui
                               ? error
                               : m_ui->texts().text(630, request.mapPath.string()) + "||" + error;
            }
        }
        // The hosted lobby's start; a Restart of its match has none, and runs on this machine alone.
        const std::optional<net::MatchStart> netStart = m_matchFromLobby ? m_netStart : std::nullopt;
        // The players of other machines; the developer's test guest only stands in for one.
        const bool remoteHumans =
            netStart && std::ranges::any_of(netStart->slots, [this](const net::MatchStartSlot& slot) {
                return slot.kind == net::LobbySlotKind::Human && slot.peer != LobbySession::kOwnerPeer &&
                       !(m_devGuest && slot.peer == DevGuest::kGuestPeer);
            });
        // The start fails for every player at once: the router tells the peers, and all return to the lobby.
        const auto abandonStart = [this](net::StartFailedReason reason) {
            m_router->abortStart(reason);
            abortToLobby(m_router->takeAborts());
        };
        if (!scenario && !setup) {
            m_log.log(core::LogLevel::Error, "{}", error);
            if (netStart) {
                abandonStart(net::StartFailedReason::Other);
                return true;
            }
            if (pageText.empty()) {
                pageText = std::move(error);
            }
            return false;
        }
        std::optional<net::MatchSnapshot> wire;
        std::optional<host::SavedMatchStart> savedStart;
        std::vector<ai::Assignment> savedControllers;
        if (netStart) {
            if (!m_rulesFingerprint) {
                m_log.log(core::LogLevel::Error, "cannot start the network match: game data unavailable");
                abandonStart(net::StartFailedReason::Fingerprint);
                return true;
            }
        }
        if (netStart && saved) {
            auto loaded =
                host::loadSavedMatchStart(lobbySavePath(m_paths.savesMpDir, saved->name), *saved, *netStart,
                                          setup->startTiles, m_assets.sim, *m_rulesFingerprint);
            if (!loaded.match) {
                m_log.log(core::LogLevel::Error, "cannot load the network save: {}",
                          startFailureText(loaded.failure));
                abandonStart(loaded.failure);
                return true;
            }
            savedStart = std::move(loaded.match);
            auto controllers = host::restoreControllers(savedStart->save.controllers,
                                                        ai::classicControllerFactory(m_assets.sim.aiTactics),
                                                        savedStart->world);
            if (!controllers) {
                abandonStart(net::StartFailedReason::Decode);
                return true;
            }
            savedControllers = std::move(*controllers);
            const auto local =
                std::ranges::find(netStart->slots, LobbySession::kOwnerPeer, &net::MatchStartSlot::peer);
            setup->localHand = local->hand;
            setup->startTile = setup->startTiles[local->location];
            setup->world = std::move(savedStart->world);
            setup->mode = savedStart->save.session.mode;
            setup->playerColors = savedStart->save.session.playerColors;
            setup->look = std::move(savedStart->save.session.look);
            wire = std::move(savedStart->snapshot);
        } else if (netStart) {
            // The host plays from the snapshot it sends, loaded by the same function as on every peer, so
            // all start from one world and a packing fault shows here first.
            const content::StartSnapshot snapshot =
                content::packStartSnapshot(*setup, *m_rulesFingerprint, netStart->mapKey, netStart->mapHash);
            content::LoadStartSnapshotResult loaded =
                content::loadStartSnapshot(snapshot, m_assets.sim, m_rulesFingerprint, netStart->mapHash);
            if (!loaded.ok()) {
                const net::StartFailedReason reason = startFailure(loaded.status);
                m_log.log(core::LogLevel::Error, "cannot load the network match's start: {}",
                          startFailureText(reason));
                abandonStart(reason);
                return true;
            }
            setup->world = std::move(*loaded.world);
            wire = host::toMatchSnapshot(snapshot, netStart->startId, netStart->inputDelay);
        }
        std::vector<std::string> notes;
        std::string missionPath;
        if (setup) {
            notes = std::move(setup->notes);
            missionPath = setup->mapPath;
        }
        m_saveTemplate.reset();
        if (setup && fromMenu && m_rulesFingerprint) {
            content::SaveFile& save = m_saveTemplate.emplace();
            save.header.rulesFingerprint = *m_rulesFingerprint;
            save.header.mapName = setup->mapName;
            save.header.mapPath = storeMapPath(setup->mapPath, mapRoots(m_paths));
            save.header.mode = setup->mode;
            save.header.localHand = setup->localHand;
            save.session.playerColors = setup->playerColors;
            save.session.look = setup->look; // before the session takes it
            save.session.seed = matchSeed;
            save.session.localHand = setup->localHand;
            save.session.mode = setup->mode;
            if (savedStart) {
                // Kept in every save of the match, so the next resume can still seat a player on such a hand.
                save.session.netMatch.hands = std::move(savedStart->absentHands);
            }
            if (m_matchCampaign) {
                save.session.campaignId = m_matchCampaign->id;
                save.session.campaignMission = static_cast<std::uint8_t>(m_matchCampaign->mission);
            }
        }
        // A scenario has no mission colours of its own: player_colors.json's.
        const std::array<data::Rgb8, content::kMaxPlayers> playerColors =
            setup ? setup->playerColors : content::defaultPlayerColors(m_assets.importData);
        // A lobby match's seed comes from the room, so --seed would change the room's entropy, not this seed.
        if (m_matchFromLobby) {
            std::printf("match seed %s\n", std::to_string(matchSeed).c_str());
        } else {
            std::printf("match seed %s (replay with --seed %s)\n", std::to_string(matchSeed).c_str(),
                        std::to_string(matchSeed).c_str());
        }
        std::fflush(stdout);
        // Before the world leaves the scenario: the run takes its starting tick from it.
        std::unique_ptr<ContentScenarioDriver> driver;
        if (scenario) {
            driver = std::make_unique<ContentScenarioDriver>(*scenario);
        }
        sim::World world = scenario ? std::move(scenario->world) : std::move(setup->world);
        const std::uint8_t localHand =
            scenario ? content::chooseLocalHand(world, m_options.hand ? m_options.hand : scenario->localHand,
                                                notes)
                     : setup->localHand;
        data::SavedTerrainLook look = scenario ? std::move(scenario->look) : std::move(setup->look);
        content::MissionAiSetups aiSetups = scenario ? scenario->aiSetups : setup->aiSetups;
        // As for a mission: the local hand is human even when the scenario makes it AI.
        if (scenario && localHand < content::kMaxPlayers && aiSetups[localHand]) {
            notes.push_back("warning: hand " + std::to_string(localHand) +
                            " is a computer player in the scenario; a human plays it instead");
            aiSetups[localHand].reset();
            world.setHandController(localHand, sim::HandController::Human);
        }
        for (const std::string& note : notes) {
            // The notes carry their own prefix; the logger adds the level. A warning of the mission script
            // keeps its "mission warning: " text, so it is told apart from the shell's own warnings.
            constexpr std::string_view kWarning = "warning: ";
            std::string_view text = note;
            if (text.starts_with(kWarning)) {
                text.remove_prefix(kWarning.size());
            }
            m_log.log(core::LogLevel::Warning, "{}", text);
        }
        std::optional<RestoredStart> restored;
        if (savedStart) {
            restored = RestoredStart{.snapshot = std::move(savedStart->save.startSnapshot),
                                     .log = std::move(savedStart->save.commandLog),
                                     .turns = std::move(savedStart->turns),
                                     .camera = std::nullopt,
                                     .deletedMessages = {},
                                     .notices = {}};
        }
        enterMatch(std::move(world), std::move(look), playerColors, localHand, std::move(driver),
                   scenario ? scenario->description : std::string{}, std::move(restored), missionPath,
                   savedStart ? std::move(savedControllers)
                              : host::makeControllers(aiSetups, m_assets.sim.aiTactics),
                   setup ? setup->startTile : std::nullopt,
                   savedStart || remoteHumans ? netStart->inputDelay : 1U,
                   netStart ? netStart->speedTenths : host::kNormalSpeed, std::nullopt, netStart);
        m_match->setCampaign(m_matchCampaign.has_value());
        m_match->setFromLobby(m_matchFromLobby);
        if (netStart) {
            std::array<std::string, sim::kMaxPlayers> names;
            for (const net::MatchStartSlot& slot : netStart->slots) {
                if (slot.hand < names.size()) {
                    names[slot.hand] = slot.name;
                }
            }
            m_match->setPlayerNames(std::move(names));
        }
        if (restart) {
            m_match->setRestart(std::move(*restart));
        }
        if (wire) {
            if (!m_router->startMatch(m_match->matchHost(), std::move(*wire))) {
                abandonStart(net::StartFailedReason::Decode);
                return true;
            }
            // With nobody to wait for the router begins at once; else the match waits for MatchBegin.
            m_awaitingBegin = m_router->phase() != host::RouterPhase::Match;
            if (m_awaitingBegin) {
                m_menu->showLoading(m_ui->texts().text(kWaitingText));
            } else {
                m_netStart.reset();
            }
        }
        if (!m_awaitingBegin) {
            installMatch();
        }
        return true;
    }

    bool Shell::loadMatch(const std::filesystem::path& path, std::string& pageText) {
        saveSettings();
        content::LoadSaveResult loaded =
            content::loadSave(path, m_assets.sim, m_rulesFingerprint.value_or(0));
        // A loaded match must not rerun the controllers' start pass; one that cannot be rebuilt fails the
        // load.
        std::optional<std::vector<ai::Assignment>> controllers;
        if (loaded.status == content::SaveStatus::Ok) {
            controllers =
                host::restoreControllers(loaded.save->controllers,
                                         ai::classicControllerFactory(m_assets.sim.aiTactics), *loaded.world);
        }
        if (!controllers) {
            pageText = "cannot load " + path.string();
            m_log.log(core::LogLevel::Error, "{}", pageText);
            return false;
        }
        const std::optional<std::string> resolvedMission =
            resolveMapPath(loaded.save->header.mapPath, mapRoots(m_paths));
        if (!resolvedMission) {
            pageText = "cannot load " + path.string() + ": the map path leaves the game folders";
            m_log.log(core::LogLevel::Error, "{}", pageText);
            return false;
        }
        const std::string missionPath = *resolvedMission;
        content::SaveFile& save = *loaded.save;
        std::vector<NoticeLog::Entry> noticeEntries;
        for (const content::SavedNotice& notice : save.session.notices) {
            noticeEntries.push_back({.group = notice.group,
                                     .house = notice.house,
                                     .tile = notice.tile,
                                     .text = notice.text,
                                     .read = notice.read});
        }
        NoticeLog notices;
        notices.restore(std::move(noticeEntries), save.session.noticesUnseen);
        RestoredStart restored{.snapshot = std::move(save.startSnapshot),
                               .log = std::move(save.commandLog),
                               .turns = host::restoreTurns(save.turns, loaded.world->tickCount()),
                               .camera = save.session.camera,
                               .deletedMessages = save.session.deletedMessages,
                               .notices = std::move(notices)};
        save.world.clear();
        const std::array<data::Rgb8, content::kMaxPlayers> playerColors = save.session.playerColors;
        const std::uint8_t localHand = save.session.localHand;
        data::SavedTerrainLook look = save.session.look;
        // The save carries its own campaign; a Restart of a loaded campaign match left its copy here.
        m_menuCampaign.reset();
        m_matchCampaign.reset();
        if (!save.session.campaignId.empty()) {
            m_matchCampaign =
                menu::CampaignRef{.id = save.session.campaignId, .mission = save.session.campaignMission};
        }
        m_saveTemplate = std::move(save); // header and session as saved; the next autosave refreshes the rest
        enterMatch(std::move(*loaded.world), std::move(look), playerColors, localHand, nullptr, {},
                   std::move(restored), missionPath, std::move(*controllers));
        m_match->setCampaign(m_matchCampaign.has_value());
        m_match->setRestart(Transition::restart(path)); // the save as it is on disk when Restart is clicked
        installMatch();
        return true;
    }

    data::LocalizedTexts Shell::missionTexts(const std::string& mapPath) const {
        if (mapPath.empty() || !m_ui) {
            return {};
        }
        const std::filesystem::path map(mapPath);
        return data::loadMapTexts(map.parent_path(), map.stem().string(), m_ui->languageChain());
    }

    void Shell::enterMatch(sim::World world, data::SavedTerrainLook look,
                           const std::array<data::Rgb8, content::kMaxPlayers>& playerColors,
                           std::uint8_t localHand, std::unique_ptr<ContentScenarioDriver> driver,
                           const std::string& description, std::optional<RestoredStart> restored,
                           const std::string& missionPath, std::vector<ai::Assignment> controllers,
                           std::optional<sim::TilePos> startTile, std::uint32_t inputDelay, int speedTenths,
                           std::optional<GameSession::GuestLink> guest,
                           std::optional<net::MatchStart> networkStart,
                           std::optional<host::TurnInbox> guestInbox) {
        if (!guest && !networkStart) {
            m_chatLog.clear();
        }
        m_diagnosticBase = {};
        if (!m_saveTemplate) {
            // Before the session takes the world and look. The mission mode is not known here and stays the
            // default; it only labels the Load page's entry.
            content::SaveHeader& header = m_diagnosticBase.header;
            header.rulesFingerprint = m_rulesFingerprint.value_or(0);
            header.mapName =
                description.empty() ? std::filesystem::path(missionPath).stem().string() : description;
            header.mapPath = storeMapPath(missionPath, mapRoots(m_paths));
            header.localHand = localHand;
            content::SaveSession& saved = m_diagnosticBase.session;
            saved.playerColors = playerColors;
            saved.look = look;
            saved.seed = world.seed();
            saved.localHand = localHand;
        }
        const bool remotePlayers = guest || (networkStart && networkStart->slots.size() > 1);
        GameSession session(m_terrainRenderer, m_sprites ? &*m_sprites : nullptr,
                            {.smoothUnits = m_options.smoothUnits, .mapSeed = m_options.mapSeed},
                            std::move(world), std::move(look), m_assets.sim.unitDat, inputDelay, speedTenths,
                            guest, std::move(networkStart));
        if (guestInbox) {
            session.restoreGuestInbox(std::move(*guestInbox));
        }
        session.setPlayerColors(playerColors);
        if (driver) {
            session.setScenarioDriver(std::move(driver));
        }
        GameInput::Options inputOptions{.viewpoint = Viewpoint::of(localHand),
                                        // An edit goes straight into the local world, past the host's
                                        // turns, so with other machines in the match it would desync them.
                                        .terrainEditor =
                                            m_options.terrainEditor && !remotePlayers && inputDelay == 1,
                                        .scrollSpeed = scrollSpeedOfPosition(m_settings.input.scrollSpeed),
                                        .wares = m_assets.sim.wares,
                                        .buildMenu = buildMenuHouses(m_assets.sim),
                                        .startCamera = std::nullopt};
        if (startTile) {
            // The centre of the tile the script names; zoom stays the default.
            inputOptions.startCamera = Camera{.centreX = static_cast<float>(startTile->x) + 0.5F,
                                              .centreY = static_cast<float>(startTile->y) + 0.5F};
        }
        if (restored) {
            session.restoreHistory(std::move(restored->snapshot), std::move(restored->log),
                                   std::move(restored->turns));
            session.setDeletedMessages(std::move(restored->deletedMessages));
            session.setNotices(std::move(restored->notices));
            if (restored->camera) {
                inputOptions.startCamera = Camera{.centreX = restored->camera->centreX,
                                                  .centreY = restored->camera->centreY,
                                                  .zoom = restored->camera->zoom};
            }
        }
        // A new match brings its mission's controllers, a loaded one its saved ones made again; a loaded
        // match must not rerun the start pass.
        session.setControllers(std::move(controllers), !restored);
        const std::filesystem::path matchSaveDirectory = saveDirectory(session); // before the session moves
        m_pendingMatch = std::make_unique<MatchScreen>(
            MatchHost{m_window,
                      m_clock,
                      m_title,
                      m_ui ? &*m_ui : nullptr,
                      {.terrainEditor = m_options.terrainEditor},
                      m_assets.minimapSettings,
                      m_assets.minimapColours,
                      m_assets.kindWater,
                      m_soundDirector ? &*m_soundDirector : nullptr,
                      m_saveTemplate ? m_saveTemplate->header.mapName : description,
                      missionTexts(missionPath),
                      matchSaveDirectory,
                      m_rulesFingerprint,
                      m_saveTemplate ? m_saveTemplate->session.lastSaveName : std::string{},
                      &m_settings},
            std::move(session), inputOptions, description,
            m_saveTemplate ? MatchScreen::Autosave([this](GameSession& running, const Camera& camera) {
                autosave(running, camera);
            })
                           : MatchScreen::Autosave{},
            m_saveTemplate
                ? MatchScreen::SaveAs([this](const std::string& name, GameSession& running,
                                             const Camera& camera) { return saveAs(name, running, camera); })
                : MatchScreen::SaveAs{});
        m_match = m_pendingMatch.get();
        m_hostDropped = 0;
        m_hostDelay = std::max<std::uint32_t>(inputDelay, 1);
    }

}
