# match-launcher

Source main: **4638fcc1**. Line spans are inclusive and refer to this baseline.

Queue row 6. Requires RunPaths and ScreenFlow. Keep the existing renderer and platform paths.

| Order | Spec and integration | Acceptance |
|---:|---|---|
| 1 | Map deferred start to MatchSource (FromMap, FromSave, FromScenario, FromLobby, AsGuest). Carry origin, optional campaign and request data. FromMap handles command-line generation and file maps, plus menu and eventual editor playback. AsGuest carries start/snapshot, peer identity, retained hands and interim guest link. Use a single private assembled value for enterMatch. | Preserve explicit/menu/room/CLI seed precedences, local hand, controllers, starting camera, look, colors, deleted messages and notices. Restored controllers skip start pass. CLI map/scenario is unsaved, and missing rules fingerprint disables normal saving. |
| 2 | Launcher returns unique screen ownership, page error and startup disposition. Return typed reason codes and wire snapshot for the room service. Reload host World from the wire snapshot before activation. Guest reports load after reconstruction and retains first-turn inbox. ScreenFlow alone pushes or parks. | Hosted load, fresh lobby start and guest build leave router/pending state as before. Assembly failure reaches correct network endpoint or menu. Launcher never tears down a screen or room. |
| 3 | Move currentSave, diagnostic base, named save and autosave into owned MatchSaver. Copy template per write and seal before taking World, log and turns. Retain the template's untouched network hands, live per-hand fields and fingerprint. Read autosave preference at time of call. Deliver taken save events to update menu last name or refresh lobby list; preserve construction autosave events until installation. | Save route uses isNetworkMatch, including fresh solo lobby, and candidate saves still require network hands. Desync diagnostic works with no normal template. Failed write emits no success event. Match has no Shell-capturing save lambdas. |
| 4 | Preserve legacy gate flag && !remotePlayers && inputDelay == 1 separately from save routing and future gizmo availability. Resumed multiplayer saves keep supplied delay. Distinguish developer test guest as in the old remote-human delay logic. | Pin fresh solo lobby delay 1/MP path, lobby start with guest, multiplayer resume and guest path. |
| 5 | Verify map, save and scenario at fixed seed/ticks against pre-move hashes and a save/load round trip. Compare parsed template/header/session/netMatch for FromMap, FromLobby and AsGuest field by field against baseline. Use actual assembly/write entry points, existing fixtures, and a narrow non-GL boundary or the existing GPU harness as needed. | No format/version or state change. Format, game filter and full quick suite through tools/check.ps1. |
| 6 | Provide editor playback integration for the next row. FromMap accepts the selected saved file and a single-player MatchRequest with Editor origin. Editing uses an independent authoring source handled by ScreenFlow. | No WorldBuilder or new file format. |

Assembly and saver need the same generated state and save template. Keep them together here, using the existing network service until rows 8–9.

## Size and fit

**Status size: 1129/1459.** The read count is unique baseline lines beyond the 295 excerpt lines below. The spans list the relevant regions, including pasted lines where a region overlaps. Write estimates count authored or transplanted destination lines and new test lines. Use the corresponding regions in the updated implementation after prerequisites land.

At 24 tokens per source or written line plus the 40k fixed allowance, the estimate is **109.192 k tokens** of 150k for Sonnet. Read the updated design and prerequisites as part of the fixed allowance.

| Extra source file | Inclusive baseline spans | Unique lines |
|---|---|---:|
| src/game/src/shell.cpp | 125–225, 947–1004, 1281–1308, 1368–1476, 1522–2019 | 517 |
| src/game/src/shell.hpp | 144–207, 290–302 | 77 |
| src/game/src/game_session.cpp | 37–61, 154–168, 230–325 | 118 |
| src/game/src/game_session.hpp | 72–122, 192–215 | 75 |
| src/game/src/match_screen.cpp | 152–180, 206–217 | 41 |
| src/game/src/match_screen.hpp | 57–110, 235–301 | 121 |
| src/content/include/kr/content/match_request.hpp | 1–55 | 55 |
| src/content/include/kr/content/map_catalog.hpp | 32–71 | 40 |
| src/game/CMakeLists.txt | 1–49 | 49 |
| tests/CMakeLists.txt | 320–355 | 36 |

| Proposed write destination | Lines |
|---|---:|
| match_launcher.hpp | 110 |
| match_launcher.cpp | 500 |
| match_saver.hpp | 62 |
| match_saver.cpp | 125 |
| screen_flow.hpp | 16 |
| screen_flow.cpp | 52 |
| shell.hpp | 25 |
| shell.cpp | 80 |
| match_screen.hpp | 35 |
| match_screen.cpp | 80 |
| game_session.hpp | 12 |
| game_session.cpp | 16 |
| src/game/CMakeLists.txt | 3 |
| tests/CMakeLists.txt | 3 |
| tests/game/match_launcher_test.cpp | 190 |
| tests/game/match_saver_test.cpp | 150 |

## Source excerpts

**src/game/src/shell.cpp:1385–1414**

~~~cpp
        if (m_rulesFingerprint) {
            content::SaveFile& save = m_saveTemplate.emplace();
            save.header.rulesFingerprint = *m_rulesFingerprint;
            save.header.mapName = match.mapName;
            save.header.mapPath = storeMapPath(match.mapPath, mapRoots(m_options));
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
~~~

**src/game/src/shell.cpp:1522–1583**

~~~cpp
    const std::filesystem::path& Shell::saveDirectory(const GameSession& session) const noexcept {
        return session.isNetworkMatch() ? m_options.savesMpDir : m_options.savesDir;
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
~~~

**src/game/src/shell.cpp:1624–1649**

~~~cpp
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
~~~

**src/game/src/shell.cpp:1719–1740**

~~~cpp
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
~~~

**src/game/src/shell.cpp:1747–1779**

~~~cpp
        m_saveTemplate.reset();
        if (setup && fromMenu && m_rulesFingerprint) {
            content::SaveFile& save = m_saveTemplate.emplace();
            save.header.rulesFingerprint = *m_rulesFingerprint;
            save.header.mapName = setup->mapName;
            save.header.mapPath = storeMapPath(setup->mapPath, mapRoots(m_options));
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
~~~

**src/game/src/shell.cpp:1818–1853**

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
        return true;
    }
~~~

**src/game/src/shell.cpp:1936–1975**

~~~cpp
        m_diagnosticBase = {};
        if (!m_saveTemplate) {
            // Before the session takes the world and look. The mission mode is not known here and stays the
            // default; it only labels the Load page's entry.
            content::SaveHeader& header = m_diagnosticBase.header;
            header.rulesFingerprint = m_rulesFingerprint.value_or(0);
            header.mapName =
                description.empty() ? std::filesystem::path(missionPath).stem().string() : description;
            header.mapPath = storeMapPath(missionPath, mapRoots(m_options));
            header.localHand = localHand;
            content::SaveSession& saved = m_diagnosticBase.session;
            saved.playerColors = playerColors;
            saved.look = look;
            saved.seed = world.seed();
            saved.localHand = localHand;
        }
        if (m_sprites) {
            // The two selection flag colours behind the players' (ADR-0010 point 9).
            m_sprites->setTeamColors(render::withSelectionColors(playerColors));
        }
        const bool remotePlayers = guest || (networkStart && networkStart->slots.size() > 1);
        GameSession session(m_terrainRenderer, m_sprites ? &*m_sprites : nullptr, m_options, std::move(world),
                            std::move(look), m_assets.sim.unitDat, inputDelay, speedTenths, guest,
                            std::move(networkStart));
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
~~~

**src/game/src/shell.cpp:1992–2019**

~~~cpp
        // A new match brings its mission's controllers, a loaded one its saved ones made again; a loaded
        // match must not rerun the start pass.
        session.setControllers(std::move(controllers), !restored);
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
            std::move(session), inputOptions, description,
            m_saveTemplate ? MatchScreen::Autosave([this](GameSession& running, const Camera& camera) {
                autosave(running, camera);
            })
                           : MatchScreen::Autosave{},
            m_saveTemplate
                ? MatchScreen::SaveAs([this](const std::string& name, GameSession& running,
                                             const Camera& camera) { return saveAs(name, running, camera); })
                : MatchScreen::SaveAs{});
        m_hostDropped = 0;
        m_hostDelay = std::max<std::uint32_t>(inputDelay, 1);
    }
~~~

**src/game/src/game_session.cpp:262–279**

~~~cpp
    void GameSession::sealForSave() {
        const auto acked = [this](std::uint32_t seq) { dropInFlight(seq); };
        if (!m_host) {
            // A guest seals nothing, but turn T must go into the world: the save's turns block starts after
            // T, so a held turn T left in the inbox would be lost.
            pacer().enqueueDueTurn(m_world, acked);
            return;
        }
        pacer().sealForSave(m_world, acked);
    }

    content::SavedTurns GameSession::savedTurns() const {
        if (!m_host) {
            return host::saveGuestTurns(m_inbox, m_networkStart ? m_networkStart->inputDelay : 1U,
                                        m_world.tickCount());
        }
        return host::saveTurns(m_host->scheduler(), m_inbox, m_world.tickCount());
    }
~~~
