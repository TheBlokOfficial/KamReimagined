# screen-core

Source main: **4638fcc1**. Line spans are inclusive and refer to this baseline.

Queue row 3. Work after the phase preparation. Leave the existing transition vocabulary and match builders usable by the old routes. ScreenFlow arrives in row 5.

| Order | Spec and integration | Acceptance |
|---:|---|---|
| 1 | Define Screen lifecycle/frame, virtual click sound and optional music panel in game. ScreenStack owns unique pointers with top-only frame dispatch. Use a permanent menu bottom once installed and allow a sole CLI match. | Fake screens record leave before cover, enter on initial push and resume, destruction before lower enter on pop. Rebuild the sole bottom as one operation. Prevent root pop during a live run. |
| 2 | Wrap menu in MenuScreen, leaving menu module independent. Move its actual frame work into the wrapper and keep concrete menu access for the existing Shell routing. Queue menu replacement from language/developer-mode changes until the wrapper frame returns, after the old menu memory has been captured. A language change keeps its loading frame. | A frame never deletes its receiver. Show Options with correct placement after rebuild. Ordinary lobby, chat, menu preview and briefing retain timing. |
| 3 | Make MatchScreen a Screen with explicit full entry binding. Retain the match map seed and saved look across entry. Rebind field grounds, wine soil, complete terrain upload, fog policy and new fog texture for sprites, team colours, title and panel configuration. Move cursor unconfine, title and panel reset into leave. Keep constructor effects that belong to assembly or initial autosave separate from every entry. | An equal-size second World with different seed/look still forces a full upload. Panel save/load/vote and settings reflect its own session. Check headless match and menu transitions. Same-size editor resume is tested in row 7. |
| 4 | Give a waiting host/guest match a separate unique owner in Shell until row 5 relocates it to ScreenFlow. During a loading frame only the menu runs; keep sync/guest-turn servicing and apply begin/abort after frame returns. If the hosted start reaches Match synchronously, install it during the launch operation. Separate a prepared network snapshot/inbox from the visible renderer binding. Any preparation GPU upload required before guest ready must be repeated on entry. | No waiting screen frames, no pending match title or panel/audio side effects in the menu. A guest receives turns during the wait. |
| 5 | Call the same services and top frame path for ordinary and live resize frames. Stash the live transition until the ordinary loop applies it. Keep existing main-frame arbitration and defer all owner changes out of the platform callback. Replace the sole CLI root with the menu when available and preserve exit 1 for ShowError without a menu. | Fake or focused driver checks verify no frame/resize callback applies a queued transition. Verify resize smoke and CLI with missing UI. |
| 6 | Establish the teardown invariant now wherever old logic still handles network. Running and pending screen references remain valid until router release. Start cancellation aborts if the room stays, resets router if closing, and permits destruction after expiry already moved it to Lobby. Match retains the existing keep-peers or close behavior. Declare owners after their run-long dependencies and clear them explicitly on close. | A room reset never invalidates a GuestLink or a router Host borrow still in use. The adversarial order regression belongs to row 8. |

Format and run the game filter through tools/check.ps1, then the full quick suite. The 3→5 split keeps stack mechanics separate from destination policy.

## Size and fit

**Status size: 1867/740.** The read count is unique baseline lines beyond the 255 excerpt lines below. The spans list the relevant regions, including pasted lines where a region overlaps. Write estimates count authored or transplanted destination lines and new test lines. Use the corresponding regions in the updated implementation after prerequisites land.

At 24 tokens per source or written line plus the 40k fixed allowance, the estimate is **108.688 k tokens** of 150k for Sonnet. Read the updated design and prerequisites as part of the fixed allowance.

| Extra source file | Inclusive baseline spans | Unique lines |
|---|---|---:|
| src/game/src/shell.cpp | 227–310, 313–778, 1006–1048, 1187–1245, 1261–1279, 1310–1475, 1477–1520, 1586–1602, 1818–1853, 1924–2019 | 903 |
| src/game/src/shell.hpp | 50–302 | 232 |
| src/game/src/transition.hpp | 13–67 | 55 |
| src/game/src/game_session.cpp | 37–54, 281–289, 321–425, 445–481 | 119 |
| src/game/src/game_session.hpp | 63–86, 278–400 | 147 |
| src/game/src/match_screen.cpp | 152–204, 905–990 | 110 |
| src/game/src/match_screen.hpp | 57–110, 248–323 | 130 |
| src/render/src/terrain_renderer.cpp | 426–486 | 33 |
| src/game/src/game_ui.cpp | 274–326 | 53 |
| src/game/CMakeLists.txt | 1–49 | 49 |
| tests/CMakeLists.txt | 320–355 | 36 |

| Proposed write destination | Lines |
|---|---:|
| screen.hpp | 32 |
| screen_stack.hpp | 64 |
| menu_screen.hpp | 42 |
| menu_screen.cpp | 105 |
| shell.hpp | 38 |
| shell.cpp | 185 |
| game_session.hpp | 17 |
| game_session.cpp | 42 |
| match_screen.hpp | 25 |
| match_screen.cpp | 69 |
| src/game/CMakeLists.txt | 3 |
| tests/CMakeLists.txt | 3 |
| tests/game/screen_stack_test.cpp | 115 |

## Source excerpts

**src/game/src/shell.cpp:313–319**

~~~cpp
    Transition Shell::currentFrame() {
        // A network match that waits for MatchBegin is built but not run: the menu's frame draws the loading
        // page, and its lobby frame services the router and steps the test guest.
        const bool waiting = m_match && m_awaitingBegin;
        if (m_match && !waiting) {
            applyLive(); // the settings form of the match edits them in place
            m_match->setScrollSpeed(scrollSpeedOfPosition(m_settings.input.scrollSpeed));
~~~

**src/game/src/shell.cpp:380–409**

~~~cpp
        Transition transition = m_match && !waiting ? m_match->frame() : menuFrame();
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
~~~

**src/game/src/shell.cpp:412–432**

~~~cpp
    void Shell::updateMusic() {
        // The track buttons are taken even without sound, so a click is not heard later.
        const int step = m_ui && m_match ? m_ui->panel().takeTrackStep() : 0;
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
        if (m_ui && m_match) {
            m_ui->panel().setTrackTitle(m_audio->musicTitle());
        }
    }
~~~

**src/game/src/shell.cpp:516–552**

~~~cpp
    void Shell::playClicks() {
        // Always taken, so a click made while no sound is loaded is not heard later.
        ui::ClickSound sound = m_menu ? m_menu->takeClickSound() : ui::ClickSound::None;
        if (m_ui && m_match) {
            const ui::ClickSound panel = m_ui->panel().takeClickSound();
            sound = sound == ui::ClickSound::Flat || panel == ui::ClickSound::None ? sound : panel;
        }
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

**src/game/src/shell.cpp:1952–1955**

~~~cpp
        if (m_sprites) {
            // The two selection flag colours behind the players' (ADR-0010 point 9).
            m_sprites->setTeamColors(render::withSelectionColors(playerColors));
        }
~~~

**src/game/src/shell.cpp:1995–2007**

~~~cpp
        if (m_ui) {
            m_ui->panel().setSaveSource(saveDirectory(session), m_rulesFingerprint);
            m_ui->panel().setLastSaveName(m_saveTemplate ? m_saveTemplate->session.lastSaveName
                                                         : std::string{});
            // After resetPanel, so the form shows the values of now; the languages stay out (no language
            // switch in a running match: it rebuilds the UI).
            m_ui->panel().attachSettings(m_settings);
        }
        m_match.emplace(
            MatchHost{
                m_window, m_clock, m_title, m_ui ? &*m_ui : nullptr, m_options, m_assets.minimapSettings,
                m_assets.minimapColours, m_assets.kindWater, m_soundDirector ? &*m_soundDirector : nullptr,
                m_saveTemplate ? m_saveTemplate->header.mapName : description, missionTexts(missionPath)},
~~~

**src/game/src/game_session.cpp:37–54**

~~~cpp
    GameSession::GameSession(render::TerrainRenderer& terrainRenderer, render::WorldSpriteLayer* sprites,
                             const ApplicationOptions& options, sim::World world, data::SavedTerrainLook look,
                             data::UnitDatFile unitDat, std::uint32_t inputDelay, int speedTenths,
                             std::optional<GuestLink> guest, std::optional<net::MatchStart> networkStart)
        : m_smoothUnits(options.smoothUnits), m_world(std::move(world)),
          m_link(net::makeLoopbackPair(kHostPeer, kPlayerPeer)), m_guest(guest),
          m_networkStart(std::move(networkStart)), m_guestSpeed(speedTenths), m_startSpeed(speedTenths),
          m_inbox(m_world.tickCount()), m_unitDat(std::move(unitDat)), m_terrainRenderer(terrainRenderer),
          m_sprites(sprites) {
        if (!guest) {
            m_host.emplace(host::TurnScheduler(inputDelay, m_world.tickCount()));
            m_host->setSpeed(speedTenths);
        }
        m_terrainRenderer.setFieldGrounds(render::fieldGrounds(m_world.fields(), m_world.fieldStages()));
        m_terrainRenderer.setWineSoilTile(render::wineSoilTile(m_world.fieldStages()));
        m_terrainRenderer.setTerrain(m_world.terrainView(), options.mapSeed, std::move(look));
        m_startSnapshot = sim::saveWorld(m_world);
    }
~~~

**src/game/src/game_session.cpp:281–289**

~~~cpp
    void GameSession::setViewpoint(const Viewpoint& viewpoint) {
        m_viewpoint = viewpoint;
        m_outcome = viewpoint.hand ? decidedOutcome(m_world, *viewpoint.hand) : std::nullopt;
        if (m_host && !m_peerAdded) {
            m_host->addPeer(*m_link.first, kPlayerPeer, viewpoint.hand.value_or(sim::kNoHand));
            m_host->setOwner(kPlayerPeer);
            m_peerAdded = true;
        }
    }
~~~

**src/game/src/game_session.cpp:363–385**

~~~cpp
    void GameSession::updateFog(std::uint8_t hand) {
        const std::uint64_t tick = m_world.tickCount();
        const sim::TerrainView terrain = m_world.terrainView();
        if (!m_fogBuilt || m_fogTick != tick || m_fogHand != hand) {
            if (m_fogHand != hand) {
                m_fogAnimation.reset();
            }
            buildFogVertices(m_world.fog(), hand, terrain.width, terrain.height, m_fog);
            m_fogTick = tick;
            m_fogHand = hand;
            m_fogBuilt = true;
        }
        // Wall-clock time: the animation is presentation only, the sim never sees it.
        const std::int64_t nowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                       std::chrono::steady_clock::now().time_since_epoch())
                                       .count();
        if (m_fogAnimation.step(m_fog.vertices, terrain.vertexWidth(), nowNs, m_fogShown)) {
            m_terrainRenderer.setFog(terrain.vertexWidth(), terrain.vertexHeight(), m_fogShown);
        }
    }

    // Brings the hand's view of the map (remembered objects, roads, fields, locks) in step with its memory:
    // the tiles whose entry appeared, changed or went get an extra renderer update, and the tiles on screen
~~~

**src/render/src/terrain_renderer.cpp:426–453**

~~~cpp
    void TerrainRenderer::setTerrain(const sim::TerrainView& view, std::uint64_t mapSeed,
                                     data::SavedTerrainLook saved) {
        Impl& impl = *m_impl;
        impl.width = view.width;
        impl.height = view.height;
        impl.mapSeed = mapSeed;
        impl.saved = terrainLookFits(saved, view) ? std::move(saved) : data::SavedTerrainLook{};
        impl.heights = createDataTexture(GL_R8UI, view.vertexWidth(), view.vertexHeight());
        impl.vertexHeights.assign(
            static_cast<std::size_t>(view.vertexWidth()) * static_cast<std::size_t>(view.vertexHeight()), 0);
        impl.appearance = createDataTexture(GL_RGBA16UI, view.width, view.height);
        impl.overlays = createDataTexture(GL_R16UI, view.width, view.height);
        // Storage starts undefined, and refreshOverlays() may upload nothing: every tile must read as none.
        glClearTexImage(impl.overlays.get(), 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT, nullptr);
        // No fog until setFog(): everything visible.
        impl.fog = createDataTexture(GL_RG8, view.vertexWidth(), view.vertexHeight(), GL_LINEAR);
        constexpr std::array<std::uint8_t, 2> kVisible{255, 255};
        glClearTexImage(impl.fog.get(), 0, GL_RG, GL_UNSIGNED_BYTE, kVisible.data());
        const std::size_t tileCount =
            static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height);
        impl.looks.assign(tileCount, data::TileLook{});
        impl.packed.assign(tileCount, PackedTileLook{});
        impl.overlayPacked.assign(tileCount, 0);
        impl.uploadHeights(view, {0, 0, view.vertexWidth(), view.vertexHeight()});
        impl.refreshAppearance(view, {0, 0, view.width, view.height});
    }

    void TerrainRenderer::setFieldGrounds(std::vector<FieldGround> grounds) {
~~~

**src/game/src/match_screen.cpp:152–180**

~~~cpp
    MatchScreen::MatchScreen(const MatchHost& host, GameSession session,
                             const GameInput::Options& inputOptions, const std::string& scenarioDescription,
                             Autosave autosave, SaveAs saveAs)
        : m_window(host.window), m_clock(host.clock), m_title(host.title), m_ui(host.ui), m_sound(host.sound),
          m_mapName(host.mapName), m_missionTexts(host.missionTexts), m_options(host.options),
          m_session(std::move(session)), m_minimap(host.minimapSettings, host.minimapColours, host.kindWater),
          m_uiScale(m_ui != nullptr ? m_ui->frameScale(m_window.framebufferSize()) : 100),
          m_map(makeMapRect(m_window.framebufferSize(), m_ui != nullptr, m_uiScale)),
          m_input(m_session.world().terrainView(), m_map, inputOptions), m_autosave(std::move(autosave)),
          m_saveAs(std::move(saveAs)), m_previousNs(m_clock.nowNs()) {
        m_session.setViewpoint(inputOptions.viewpoint);
        // A loaded match shows the messages it already had, without the horn, except those deleted before
        // the save (ADR-0031 E3b).
        m_messages.restore(localMessages(m_session.world(), viewHand()).size(), m_session.deletedMessages());
        m_notices = m_session.notices(); // a loaded match's message log, read flags and flash included
        if (m_ui != nullptr) {
            m_ui->panel().setSaveAvailable(static_cast<bool>(m_saveAs));
            if (m_session.isNetworkMatch()) {
                m_ui->panel().setLoadAvailable(false);
                m_ui->panel().setReturnVoteButton(true);
            } else {
                m_ui->panel().setLoadAvailable(true);
            }
        }
        m_title.restart(baseTitle(scenarioDescription));
        if (m_autosave && autosaveOnOpen(m_session.world().tickCount(), m_session.isNetworkMatch())) {
            m_autosave(m_session, m_input.camera());
        }
    }
~~~

**src/game/src/shell.hpp:222–242**

~~~cpp
        std::optional<GameUi> m_ui; // empty: a UI file is missing, no menu and the world has the whole window
        render::TerrainRenderer m_terrainRenderer;
        std::optional<render::WorldSpriteLayer> m_sprites;
        menu::ChatLog m_chatLog; // the lobby's and the match's chat; outlives m_menu, which is rebuilt
        // A roster change can also append a system line during the same frame.
        bool m_lobbySystemCue = false;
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
