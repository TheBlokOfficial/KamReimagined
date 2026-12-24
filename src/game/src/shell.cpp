#include "shell.hpp"

#include "editor_screen.hpp"
#include "guest_start.hpp"
#include "join_text.hpp"
#include "match_launcher.hpp"
#include "speech_locale.hpp"

#include <kr/content/map_catalog.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/version.hpp>
#include <kr/data/house_work_sounds.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/data/unit_voices.hpp>
#include <kr/game/autosave.hpp>
#include <kr/game/data_file_policy.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/platform/gl.hpp>
#include <kr/render/screenshot.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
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
        constexpr std::uint32_t kMapUnreadableText = 630; // "An error has occurred while parsing the file %s"
        constexpr std::uint32_t kMapNotFoundText = 638;   // "Map not found: %s"
        constexpr std::uint32_t kLostConnectionText = 739; // "%s lost connection"
        constexpr std::uint32_t kReconnectedText = 741;    // "%s has reconnected"
        constexpr std::uint32_t kHostDroppedText = 752;    // "The host dropped %s from the game"
        constexpr std::uint32_t kReconnectAttemptText = 754;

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

        std::string engineTitle() {
            return std::string(core::engineName());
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
        for (std::filesystem::path* root :
             {&m_paths.mapsDir, &m_paths.mapsMpDir, &m_paths.campaignsDir, &m_paths.mapsDlDir}) {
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
        m_launcher.emplace(LaunchContext{.assets = m_assets,
                                         .paths = m_paths,
                                         .rulesFingerprint = m_rulesFingerprint,
                                         .terrain = m_terrainRenderer,
                                         .sprites = m_sprites ? &*m_sprites : nullptr,
                                         .log = m_log,
                                         .sound = m_soundDirector ? &*m_soundDirector : nullptr,
                                         .window = m_window,
                                         .clock = m_clock,
                                         .title = m_title,
                                         .ui = m_ui ? &*m_ui : nullptr,
                                         .options = m_options,
                                         .settings = m_settings});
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
        // A finished match only waits to be closed: nothing is sent to it or saved from it.
        if (m_match && !waiting && !m_match->finished()) {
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
                } else if (m_match->takeDevReturn() && !playerMode() &&
                           m_match->origin() == MatchOrigin::Lobby) {
                    // A match can run beside the hosted room without being its match (--scenario); ending
                    // that one into the lobby would leave the menu waiting for a room nothing reopens.
                    endIntoLobby({});
                }
            }
            if (m_remote) {
                if (std::optional<Transition> ended = serviceGuestMatch()) {
                    m_match->finish(*std::move(ended));
                }
            }
        }
        Transition transition = m_stack.top().frame();
        applySaveEvents();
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
        // A match keeps its form in the shared panel, another screen its own.
        const bool screenFormClosed = m_stack.top().takeSettingsClosed();
        if (screenFormClosed || m_stack.top().settingsOpen()) {
            applyLive();
        }
        if (screenFormClosed || (m_match && m_ui && m_ui->panel().takeSettingsClosed())) {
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
        if (const auto& map = m_options.editorMap) {
            if (!m_ui) {
                m_log.log(core::LogLevel::Error, "the map editor needs the interface files");
                return 1;
            }
            // The editor would show a missing file on its error page and end a scripted run with code 0.
            std::error_code ignored;
            if (!map->empty() && !std::filesystem::is_regular_file(*map, ignored)) {
                m_log.log(core::LogLevel::Error, "--editor: no map file '{}'", map->string());
                return 1;
            }
            openMenu(); // closing the editor uncovers it
            static_cast<void>(m_flow.apply(Transition::openEditor({.mapPath = *map,
                                                                   .multiplayer = false,
                                                                   .width = m_options.mapWidth,
                                                                   .height = m_options.mapHeight}),
                                           std::nullopt));
        } else if (m_ui && !m_options.startMatch) {
            openMenu();
        } else {
            MatchSource source =
                FromMap{.request = commandLineRequest(m_options), .origin = MatchOrigin::CommandLine};
            if (!m_options.scenarioPath.empty()) {
                source = FromScenario{m_options.scenarioPath};
            }
            if (std::string error; !launch(std::move(source), error)) {
                return 1;
            }
        }
        std::int64_t frames = 0;
        bool screenshotWritten = false;
        for (;;) {
            if (m_window.shouldClose()) {
                // A scripted run has nobody to answer a question.
                if (!shouldPersistSettings(m_options) || !m_stack.top().holdClose()) {
                    break;
                }
                m_window.cancelClose();
                m_window.requestAttention(); // a window closed from the task bar may show no question
            }
            if (!m_options.screenshotPath.empty() && m_options.maxFrames &&
                frames + 1 == *m_options.maxFrames) {
                m_window.setPresentHandler([this, &screenshotWritten] {
                    const platform::FramebufferSize size = m_window.framebufferSize();
                    screenshotWritten =
                        render::writeScreenshot(m_options.screenshotPath, size.width, size.height);
                });
            }
            Transition transition = currentFrame();
            m_window.setPresentHandler({});
            if (transition.kind == Transition::Kind::None && m_liveTransition) {
                transition = std::move(*std::exchange(m_liveTransition, std::nullopt));
            }
            m_liveTransition.reset();
            std::optional<MatchExit> running;
            if (m_match) {
                running = MatchExit{.origin = m_match->origin(), .campaign = m_match->campaign()};
            }
            if (transition.kind == Transition::Kind::ShowError && !canShowMenu()) {
                m_log.log(core::LogLevel::Error, "{}", transition.text); // no error page to show it on
            }
            if (const std::optional<int> code = m_flow.apply(std::move(transition), running)) {
                return *code;
            }
            // A scripted run must not report success over the editor's error page.
            if (m_options.editorMap && m_editorWithoutMap && m_options.maxFrames) {
                return 1;
            }
            if (m_options.maxFrames && ++frames >= *m_options.maxFrames) {
                break;
            }
        }
        if (!m_options.screenshotPath.empty() && !screenshotWritten) {
            m_log.log(core::LogLevel::Error, "--screenshot: no picture written");
            return 1;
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
            m_flow.queue(FromMap{.request = request.match,
                                 .origin = MatchOrigin::Menu,
                                 .campaign = m_menu->takeStartedCampaign()});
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
        case menu::MenuRequest::Kind::OpenEditor:
            m_editorFromMapPage = true;
            return Transition::openEditor(request.editor);
        case menu::MenuRequest::Kind::MapsChanged: {
            const std::string message = m_menu->mapEditorMessage();
            reloadMaps();
            m_menu->showMapEditorMessage(message);
            m_menu->place({size.width * 100 / scale, size.height * 100 / scale});
            saveSettings(); // the remembered map and the favourites follow the new name
            break;
        }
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
            m_lobby.emplace(m_lobbyMaps, m_ui->texts().text(kLocationText), roomEntropy(), own.name,
                            static_cast<std::uint32_t>(own.flagSprite), drawPlatformEntropy,
                            &m_assets.importData);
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
        std::optional<content::MatchRequest> lobbyStart = lobbyFrame();
        // Read clicks against the list drawn on the previous frame before applying discovery updates.
        serviceDiscovery();
        if (lobbyStart) {
            m_flow.queue(FromMap{.request = std::move(*lobbyStart), .origin = MatchOrigin::Lobby});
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
                m_flow.launching() ? net::BeaconState::Loading : net::BeaconState::Game;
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
            m_log.log(core::LogLevel::Warning, "cannot send LAN announcement ({}) on UDP port {}",
                      m_hostBeacon->snapshotRejected() ? "invalid snapshot" : "send failed",
                      net::kBeaconPort);
            m_hostBeaconWarned = true;
        }
    }

    std::optional<content::MatchRequest> Shell::lobbyFrame() {
        if (!m_lobby) {
            return std::nullopt;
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
        std::optional<content::MatchRequest> started;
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
                started = std::move(*start);
            } else if (std::holds_alternative<LobbyStartRefused>(event) && m_router &&
                       m_lobby->room().matchStart()) {
                // The abort line names the failing player from the start's slots. Without the abort the room
                // stays started and every player waits for a match nobody builds.
                m_netStart = *m_lobby->room().matchStart();
                m_router->abortStart(net::StartFailedReason::MapHash);
                abortToLobby(m_router->takeAborts());
            }
        }
        return started;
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
            host::LobbySave save = host::describeSave(*name, *read.save, m_assets.sim);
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
        m_flow.cancel();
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
        m_router->offerMapDownloads([this](std::string_view key) { return findLobbyMap(m_lobbyMaps, key); });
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
            m_remote.emplace(
                std::move(link), m_lobbyMaps, m_ui->texts().text(kLocationText),
                [](const content::MapEntry& map) { return content::mapContentHash(map); },
                &m_assets.importData);
            m_remote->enableMapDownloads(mapDownloadTarget());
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
            applySaveEvents(); // before the match closes
            return Transition::returnToLobby({});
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
            applySaveEvents(); // the match may close before it runs another frame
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
                            [match = m_match, tick = notice.ticks](const GameSession&, const Camera&) {
                                return match->writeDiagnostic(tick);
                            });
    }

    void Shell::remoteLobbyFrame() {
        if (!m_remote) {
            return;
        }
        const auto rosterVersion = m_remote->rosterVersion();
        std::vector<LobbyEvent> events = m_remote->poll();
        m_remote->expireDownload(nowMs());
        const std::optional<RemoteLobby::GuestAbort> abort = m_remote->takeAbort();
        // Listed before the pages below, one of which may choose it.
        if (std::optional<content::MapEntry> installed = m_remote->takeInstalled()) {
            m_menu->addLobbyMap(*installed);
            content::putMapEntry(m_lobbyMaps, *std::move(installed));
        }
        for (LobbyEvent& event : events) {
            if (auto* players = std::get_if<menu::LobbyPlayers>(&event)) {
                const bool syncing = std::exchange(m_syncingRemoteRoster, false);
                updateLobbyPlayers(std::move(*players), !syncing && !m_awaitingBegin && !abort);
            } else if (const auto* line = std::get_if<LobbyChat>(&event)) {
                addLobbyChatLine(*line);
            }
        }
        if (const MapDownload& download = m_remote->mapDownload();
            download.status == MapDownloadStatus::Failed && download.attempt != m_failedDownload) {
            m_failedDownload = download.attempt;
            // A whole transfer that does not install is a bad file; without one the host had no map to send.
            const std::uint32_t text =
                download.error == content::MapInstallError::None ? kMapNotFoundText : kMapUnreadableText;
            addLobbySystemLine(m_ui->texts().text(text, m_remote->players().mapName));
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
            *m_remote->start(), snapshot, m_remote->self(), m_remote->maps(),
            [](const content::MapEntry& map) { return content::mapContentHash(map); }, m_assets.sim,
            m_assets.importData, m_rulesFingerprint, m_log);
        if (!load.match) {
            m_log.log(core::LogLevel::Error, "cannot load the network match's start: {} ({})",
                      startFailureText(load.failure), load.detail);
            // The host answers with StartAborted, which brings this guest back to the lobby page.
            m_remote->reportLoad(load.failure);
            return;
        }
        park(m_launcher->launch(
            AsGuest{.match = std::move(*load.match),
                    .start = *m_remote->start(),
                    .link = {.toHost = &m_remote->transport(), .hostPeer = m_remote->hostPeer()},
                    .absentHands = host::absentSavedHands(m_remote->savedHands(), *m_remote->start())}));
        // The world is on the GPU and its first turns are ready before the guest acknowledges the start.
        m_remote->reportLoad(std::nullopt);
    }

    void Shell::dropLobby() {
        m_syncingRemoteRoster = false;
        m_failedDownload = 0;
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
    }

    void Shell::releaseRoom() {
        // The guests are told and stay in the room: one left in the match would wait for turns forever.
        if (m_router) {
            m_router->endMatch(host::KeepPeers{}, {});
        }
    }

    void Shell::endIntoLobby(const net::ReturnToLobby& notice) {
        // Ended before the screen is closed, so the guests stop waiting for turns that will not come.
        m_router->endMatch(host::KeepPeers{}, notice);
        m_match->finish(Transition::returnToLobby(notice));
    }

    void Shell::reopenLobby(const net::ReturnToLobby& notice) {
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
        applySaveEvents(); // before the match closes
        endIntoLobby({.saveName = name, .tick = m_match->worldTick()});
    }

    void Shell::selectReturnSave(const std::string& name) {
        refreshLobbySaves();
        host::LobbyRoom& room = m_lobby->room();
        if (m_rulesFingerprint) {
            const content::ReadSaveResult read =
                content::readSave(lobbySavePath(m_paths.savesMpDir, name), *m_rulesFingerprint);
            // Every kept peer is seated on the hand of its name, as with a save the owner picks.
            if (read.save && room.enterSaveMode(host::describeSave(name, *read.save, m_assets.sim))) {
                m_lobby->syncState();
                return;
            }
        }
        m_log.log(core::LogLevel::Warning, "cannot select the save {} in the lobby", name);
        room.refuseSave(name);
        m_lobby->syncState();
    }

    MapDownloadTarget Shell::mapDownloadTarget() const {
        return {.directory = m_paths.mapsDlDir,
                .rules = {.tiles = m_assets.importData.tileDefinitions,
                          .houses = m_assets.sim.houseTypes,
                          .units = m_assets.sim.unitDefinitions.types,
                          .wares = m_assets.sim.wares,
                          .fieldStages = m_assets.sim.fieldStages,
                          .playerColors = m_assets.importData.playerColors,
                          .houseMaxHealth = m_assets.sim.unitDefinitions.houseMaxHealth},
                .languageChain = m_ui->languageChain()};
    }

    void Shell::openMenu() {
        const bool firstMenu = !m_menu;
        m_discovery.reset();
        dropLobby(); // it reads the catalogue rescanned below
        const std::span ownMapColors{m_assets.importData.playerColors};
        m_mpMaps = content::MapCatalog::scan(m_paths.mapsMpDir, m_ui->languageChain(), ownMapColors);
        const content::MapCatalog downloads =
            content::MapCatalog::scan(m_paths.mapsDlDir, m_ui->languageChain(), ownMapColors);
        m_lobbyMaps = m_mpMaps.maps();
        for (const content::MapEntry& map : downloads.maps()) {
            content::putMapEntry(m_lobbyMaps, map);
        }
        m_menu.emplace(m_ui->assets(), m_ui->texts(),
                       content::MapCatalog::scan(m_paths.mapsDir, m_ui->languageChain(), ownMapColors),
                       m_mpMaps, m_assets.importData, m_assets.mapPreviewRules, m_settings.menu, m_settings,
                       menu::LanguageList{m_ui->languages(), m_ui->language(), m_ui->fontsFull()},
                       m_paths.savesDir, m_rulesFingerprint,
                       content::CampaignCatalog::scan(m_paths.campaignsDir, m_ui->languageChain(), m_log),
                       m_ui->campaignFolders(), m_options.unlockCampaigns,
                       data::areaAccess(m_assets.maturity, playerMode()), !playerMode(), m_chatLog, m_log);
        m_menu->useExternalLobby();
        for (const content::MapEntry& map : downloads.maps()) {
            m_menu->addLobbyMap(map);
        }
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

    void Shell::installMatch() {
        if (!m_pendingMatch) {
            return;
        }
        m_stack.push(std::move(m_pendingMatch));
        applySaveEvents(); // the autosave made while the match opened
    }

    void Shell::applySaveEvents() {
        if (m_match == nullptr) {
            return;
        }
        const SaveEvents events = m_match->takeSaveEvents();
        if (events.lastSaveName && m_menu) {
            m_menu->setLastSave(*events.lastSaveName);
        }
        if (events.lobbySavesChanged) {
            refreshLobbySaves();
        }
    }

    void Shell::closeMatch() {
        const bool shown = m_match != nullptr && !m_pendingMatch;
        m_match = nullptr; // before the screen is destroyed
        m_pendingMatch.reset();
        if (shown && m_menu) {
            m_stack.pop();
        }
        if (!m_menu) {
            openMenu(); // the match came from the command line; the menu takes its place on the stack
        }
    }

    void Shell::show(Destination destination, const std::string& campaignId) {
        switch (destination) {
        case Destination::SinglePlayer:
            m_menu->onMatchEnded();
            break;
        case Destination::MainMenu:
            m_menu->showMain();
            break;
        case Destination::CampaignMap:
            m_menu->showCampaignMap(campaignId);
            break;
        case Destination::Lobby:
            if (m_remote) {
                m_menu->returnToLobby(m_remote->players());
            }
            break;
        case Destination::Editor:
            break;
        }
    }

    void Shell::recordCampaignWin(const menu::CampaignRef& campaign) {
        if (!m_menu->recordCampaignWin(campaign)) {
            m_log.log(core::LogLevel::Warning, "cannot write the progress of campaign {}", campaign.id);
        }
    }

    void Shell::reloadMaps() {
        const bool onEditorPage = m_menu->mapEditorOpen();
        // What the player set on the old menu goes to the new one through the settings.
        m_settings.menu = m_menu->memory();
        openMenu();
        if (onEditorPage) {
            m_menu->showMapEditor();
        }
    }

    std::unique_ptr<Screen> Shell::makeEditor(const menu::EditorSource& source) {
        auto editor =
            std::make_unique<EditorScreen>(EditorContext{.assets = m_assets,
                                                         .paths = m_paths,
                                                         .terrain = m_terrainRenderer,
                                                         .sprites = m_sprites ? &*m_sprites : nullptr,
                                                         .window = m_window,
                                                         .clock = m_clock,
                                                         .log = m_log,
                                                         .ui = *m_ui,
                                                         .settings = m_settings,
                                                         .mapSeed = m_options.mapSeed,
                                                         .camera = m_options.camera,
                                                         .show = m_options.editorShow},
                                           source);
        m_editorWithoutMap = !editor->opened();
        // The loading page took the place of the menu page that closing the editor uncovers.
        if (std::exchange(m_editorFromMapPage, false)) {
            m_menu->showMapEditor();
        } else {
            m_menu->showMain();
        }
        return editor;
    }

    bool Shell::launch(MatchSource source, std::string& pageText) {
        saveSettings(); // a crash in the match must not lose what the menu changed
        std::optional<MatchOrigin> scenarioOrigin;
        if (auto* map = std::get_if<FromMap>(&source)) {
            if (!m_options.scenarioPath.empty()) {
                // --scenario stands in for every map asked for during the run. A scenario started for a lobby
                // is no lobby match.
                scenarioOrigin = map->origin == MatchOrigin::Lobby ? MatchOrigin::Menu : map->origin;
                source = FromScenario{m_options.scenarioPath};
            } else if (map->origin == MatchOrigin::Lobby && m_netStart) {
                // The hosted lobby's start. A Restart of its match has none and runs on this machine alone.
                source = hostedStart(std::move(map->request));
            }
        }
        const bool network = std::holds_alternative<FromLobby>(source);
        Launched launched = m_launcher->launch(std::move(source));
        // The start fails for every player at once: the router tells the peers, and all return to the lobby.
        const auto abandonStart = [this](net::StartFailedReason reason) {
            m_router->abortStart(reason);
            abortToLobby(m_router->takeAborts());
        };
        if (launched.startFailure) {
            abandonStart(*launched.startFailure);
            return true;
        }
        if (!launched.screen) {
            pageText = std::move(launched.pageText);
            return false;
        }
        // A local match starts with an empty chat; a network one goes on with the lobby's.
        if (!network) {
            m_chatLog.clear();
        }
        std::optional<net::MatchSnapshot> wire = std::move(launched.wire);
        park(std::move(launched));
        if (scenarioOrigin) {
            m_match->setOrigin(*scenarioOrigin, std::nullopt);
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

    FromLobby Shell::hostedStart(content::MatchRequest request) {
        const bool remoteHumans =
            std::ranges::any_of(m_netStart->slots, [this](const net::MatchStartSlot& slot) {
                return slot.kind == net::LobbySlotKind::Human && slot.peer != LobbySession::kOwnerPeer &&
                       !(m_devGuest && slot.peer == DevGuest::kGuestPeer);
            });
        return {.request = std::move(request),
                .start = *m_netStart,
                .save = m_lobby->room().saveDescription(),
                .remoteHumans = remoteHumans};
    }

    void Shell::park(Launched launched) {
        m_pendingMatch = std::move(launched.screen);
        m_match = m_pendingMatch.get();
        m_hostDropped = 0;
        m_hostDelay = std::max<std::uint32_t>(launched.inputDelay, 1);
    }

}
