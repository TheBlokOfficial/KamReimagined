# screen-flow

Source main: **4638fcc1**. Line spans are inclusive and refer to this baseline.

Queue row 5. Requires screen-core, with run-paths already landed by queue order. MatchLauncher and MultiplayerSession are later consumers of this seam.

| Order | Spec and integration | Acceptance |
|---:|---|---|
| 1 | Carry origin and optional campaign in the active match's data. Capture menu request and campaign together in the deferred launch. Distinguish menu, lobby host, lobby guest and command-line routes through origin plus session role. Keep lobby solo restart's origin even when no new net start exists. | No parallel booleans for destination. Restart resets map seed as before and loaded restart uses the original file path. |
| 2 | MenuScreen translates navigation actions to transition requests; ScreenFlow owns dispatch and pending launch, including ShowError and deferred language/developer-mode replacement. Keep immediate lobby/chat/options events in an explicit service handler. Define typed OpenEditor, PlayMap and ReturnToLobby request payloads without changing current users' behavior. | Loading appears for one frame before build or load. Menu memory survives. Only the frame driver applies screen changes and consumes live-resize requests. |
| 3 | ScreenFlow uses a narrow interim build adapter backed by Shell's four current builders until row 6. Have the adapter return or publish one screen plus origin and launch disposition; keep map/setup, save logic and wire protocol here through this slice. Route previously direct begin/abort/return actions from host and guest into a single between-frame apply path. ScreenFlow owns pending MatchScreen; late teardown still calls existing release logic before discarding it. | The row builds without MatchLauncher or typed exchange. Successful network start hands pending ownership to the stack exactly once. Abort or host loss clears pending state, preserves existing lobby/error UI, and drops staged turns for that start. |
| 4 | Pin destination rules with fake screens. Menu returns to Single Player. Campaign records a win only and opens campaign map only on Continue. Host returns to room via retained peers; guest normal exit closes link and returns through current menu behavior; actual host return reopens guest room. CLI installs menu atomically or exits when no UI. Add Editor routing when row 7 supplies its screen factory. | Plain exit, campaign win/Continue and loss/Back, host or guest return, CLI replacement and no-UI ShowError=1. Preserve existing menu load and restart behavior and default Cancel/Back. |
| 5 | Verify the old split between ordinary frames and the OS resize callback after the move. Stage terminal teardown before another screen frame can run; retain the old first stashed nonempty request and main-loop precedence. | Fake frame checks show no mid-frame owner replacement; format, game filter and full quick suite through tools/check.ps1. |

## Size and fit

**Status size: 1600/853.** The read count is unique baseline lines beyond the 285 excerpt lines below. The spans list the relevant regions, including pasted lines where a region overlaps. Write estimates count authored or transplanted destination lines and new test lines. Use the corresponding regions in the updated implementation after prerequisites land.

At 24 tokens per source or written line plus the 40k fixed allowance, the estimate is **105.712 k tokens** of 150k for Sonnet. Read the updated design and prerequisites as part of the fixed allowance.

| Extra source file | Inclusive baseline spans | Unique lines |
|---|---|---:|
| src/game/src/shell.cpp | 313–432, 516–778, 858–911, 1006–1048, 1187–1245, 1261–1279, 1310–1475, 1477–1520, 1586–2019 | 979 |
| src/game/src/shell.hpp | 72–302 | 216 |
| src/game/src/match_screen.cpp | 182–218, 632–749 | 155 |
| src/game/src/match_screen.hpp | 57–170 | 114 |
| src/menu/include/kr/menu/menu.hpp | 171–195 | 25 |
| tests/game/transition_test.cpp | 1–26 | 26 |
| src/game/CMakeLists.txt | 1–49 | 49 |
| tests/CMakeLists.txt | 320–355 | 36 |

| Proposed write destination | Lines |
|---|---:|
| transition.hpp | 62 |
| match_origin.hpp | 24 |
| screen_flow.hpp | 95 |
| screen_flow.cpp | 225 |
| menu_screen.hpp | 15 |
| menu_screen.cpp | 33 |
| shell.hpp | 30 |
| shell.cpp | 139 |
| match_screen.hpp | 19 |
| match_screen.cpp | 24 |
| src/game/CMakeLists.txt | 3 |
| tests/CMakeLists.txt | 3 |
| tests/game/transition_test.cpp | 31 |
| tests/game/screen_flow_test.cpp | 150 |

## Source excerpts

**src/game/src/transition.hpp:13–59**

~~~cpp
    // How a match ended.
    enum class MatchResult : std::uint8_t { Quit, Won, Lost };

    // What a screen's frame asks of the shell; the shell applies it between frames (ADR-0024 "Screens"), so a
    // screen never creates or destroys a screen.
    struct Transition {
        enum class Kind : std::uint8_t { None, StartMission, LoadSave, EndMatch, Restart, Quit, ShowError };

        Kind kind = Kind::None;
        MatchResult result = MatchResult::Quit;       // EndMatch
        bool toCampaign = false;                      // EndMatch: the results Continue of a campaign mission
        std::filesystem::path path;                   // LoadSave, Restart of a loaded match
        std::optional<content::MatchRequest> request; // Restart of a menu match
        std::string text;                             // ShowError

        [[nodiscard]] static Transition none() { return {}; }
        [[nodiscard]] static Transition startMission() { return ofKind(Kind::StartMission); }
        [[nodiscard]] static Transition loadSave(std::filesystem::path path) {
            Transition transition = ofKind(Kind::LoadSave);
            transition.path = std::move(path);
            return transition;
        }
        [[nodiscard]] static Transition endMatch(MatchResult result, bool toCampaign = false) {
            Transition transition = ofKind(Kind::EndMatch);
            transition.result = result;
            transition.toCampaign = toCampaign;
            return transition;
        }
        // Starts the match again from its request. The seed is reset so the shell draws a fresh one.
        [[nodiscard]] static Transition restart(content::MatchRequest request) {
            Transition transition = ofKind(Kind::Restart);
            request.seed = 0;
            transition.request = std::move(request);
            return transition;
        }
        // Starts the match again as the save at `path`.
        [[nodiscard]] static Transition restart(std::filesystem::path path) {
            Transition transition = ofKind(Kind::Restart);
            transition.path = std::move(path);
            return transition;
        }
        [[nodiscard]] static Transition quit() { return ofKind(Kind::Quit); }
        [[nodiscard]] static Transition showError(std::string text) {
            Transition transition = ofKind(Kind::ShowError);
            transition.text = std::move(text);
            return transition;
        }
~~~

**src/game/src/shell.cpp:534–650**

~~~cpp
    void Shell::liveFrame() {
        if (!m_match && !m_menu) {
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
~~~

**src/game/src/shell.cpp:658–700**

~~~cpp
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
~~~

**src/game/src/shell.cpp:752–765**

~~~cpp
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
~~~

**src/game/src/shell.cpp:1586–1600**

~~~cpp
    void Shell::closeMatch() {
        m_match.reset();
        m_saveTemplate.reset();
        m_diagnosticBase = {};
        m_window.setCursorConfined(std::nullopt);
        m_window.setTitle(engineTitle());
        m_ui->resetPanel();
        if (!m_menu) {
            openMenu(); // the match came from the command line
        }
    }

    void Shell::endMatch() {
        closeMatch();
        m_menu->onMatchEnded();
~~~

**src/game/src/shell.cpp:1818–1851**

~~~cpp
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
~~~

**src/game/src/shell.hpp:228–242**

~~~cpp
        std::optional<menu::Menu> m_menu;
        std::optional<MatchScreen> m_match;
        // What the window is in now: it starts windowed with VSync on, and applyDisplay compares against it.
        bool m_appliedVsync = true;
        data::WindowMode m_appliedMode = data::WindowMode::Windowed;
        std::string m_pendingLanguage; // the loading page is up; the next menu frame switches to this code
        std::optional<Transition> m_liveTransition; // a transition a live frame produced, for runLoop
        bool m_pendingStart = false; // the loading page is up; the next menu frame builds the match
        std::optional<std::filesystem::path> m_pendingLoad; // likewise for the save to continue
        // The campaign mission of the pending start (from the menu or a Restart) and of the running match;
        // none for any other match. A loaded save restores the one its session carries.
        std::optional<menu::CampaignRef> m_menuCampaign;
        std::optional<menu::CampaignRef> m_matchCampaign;
        std::optional<content::MatchRequest> m_menuRequest; // what the menu asked for; none = the options
        // The multiplayer maps the menu's lobby lists; the lobby room looks its map keys up here.
~~~
