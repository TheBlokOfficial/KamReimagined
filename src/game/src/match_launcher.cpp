#include "match_launcher.hpp"

#include "content_scenario_driver.hpp"
#include "map_path.hpp"
#include "match_saver.hpp"
#include "notice_log.hpp"

#include <kr/ai/classic_controller.hpp>
#include <kr/ai/controller.hpp>
#include <kr/content/scenario.hpp>
#include <kr/content/start_snapshot.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/data/player_colors.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/host/controller_set.hpp>
#include <kr/host/start_snapshot_wire.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstdio>
#include <random>
#include <system_error>
#include <utility>
#include <vector>

namespace kr::game {

    namespace {

        // What a loaded match brings from its file besides the world.
        struct RestoredStart {
            std::vector<std::byte> snapshot;
            std::vector<content::CommandLogEntry> log;
            host::RestoredTurns turns;
            std::optional<content::SaveCamera> camera;
            std::vector<std::uint32_t> deletedMessages;
            NoticeLog notices;
        };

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

        // The scenario file at `path` as a world, with the palette that sits next to the game's other data
        // files. The error names the file and the JSON path, as content::loadScenario() reports it.
        std::optional<content::Scenario> loadStartingScenario(const std::filesystem::path& path,
                                                              const LaunchContext& context,
                                                              std::string& error) {
            const std::filesystem::path palettePath = context.paths.dataDir / "scenarios" / "palette.json";
            const data::ScenarioPaletteResult palette = data::readScenarioPalette(palettePath);
            if (!palette.ok()) {
                error = palette.error.toString();
                return std::nullopt;
            }
            content::ScenarioLoadResult loaded =
                content::loadScenario(path, context.assets.sim, context.assets.importData, palette.palette,
                                      context.log, context.options.matchSeed);
            if (!loaded.ok()) {
                error = "cannot load scenario: " + loaded.error;
                return std::nullopt;
            }
            return std::move(loaded.scenario);
        }

        // The nickname of each hand's human in a network start.
        std::array<std::string, sim::kMaxPlayers> playerNames(const net::MatchStart& start) {
            std::array<std::string, sim::kMaxPlayers> names;
            for (const net::MatchStartSlot& slot : start.slots) {
                if (slot.hand < names.size()) {
                    names[slot.hand] = slot.name;
                }
            }
            return names;
        }

    }

    struct MatchLauncher::Build {
        sim::World world;
        data::SavedTerrainLook look;
        std::array<data::Rgb8, content::kMaxPlayers> playerColors{};
        std::uint8_t localHand = 0;
        std::unique_ptr<ContentScenarioDriver> driver{};
        std::string description{};
        std::optional<RestoredStart> restored{};
        std::string missionPath{};
        std::vector<ai::Assignment> controllers{};
        std::optional<sim::TilePos> startTile{};
        // Both go to the session's host (GameSession's constructor).
        std::uint32_t inputDelay = 1;
        int speedTenths = host::kNormalSpeed;
        // For a network match whose host runs on another machine: makes it a host-less session.
        std::optional<GameSession::GuestLink> guest{};
        std::optional<net::MatchStart> networkStart{}; // a network start's setup, kept for saving
        std::optional<host::TurnInbox> guestInbox{};   // the first turn key and the sealed turns
        std::optional<content::SaveFile> saveTemplate{};
    };

    // A new match from a request, on this machine alone or as the hosted lobby's start.
    struct MatchLauncher::RequestedStart {
        content::MatchRequest request;
        MatchOrigin origin;
        std::optional<menu::CampaignRef> campaign;
        std::optional<net::MatchStart> netStart;
        std::optional<host::LobbySave> save;
        bool remoteHumans = false;
    };

    MatchLauncher::MatchLauncher(LaunchContext context) : m_context(context) {
    }

    Launched MatchLauncher::launch(MatchSource source) {
        return std::visit([this](auto&& start) { return from(std::move(start)); }, std::move(source));
    }

    Launched MatchLauncher::from(FromMap source) {
        return fromRequest({.request = std::move(source.request),
                            .origin = source.origin,
                            .campaign = std::move(source.campaign),
                            .netStart = std::nullopt,
                            .save = std::nullopt});
    }

    Launched MatchLauncher::from(FromLobby source) {
        return fromRequest({.request = std::move(source.request),
                            .origin = MatchOrigin::Lobby,
                            .campaign = std::nullopt,
                            .netStart = std::move(source.start),
                            .save = std::move(source.save),
                            .remoteHumans = source.remoteHumans});
    }

    Launched MatchLauncher::fromRequest(RequestedStart start) {
        const LaunchContext& context = m_context;
        const std::optional<net::MatchStart>& netStart = start.netStart;
        const host::LobbySave* saved = start.save ? &*start.save : nullptr;
        // Only matches started from the menu are saved and restartable, never one from the command line.
        const bool fromMenu = start.origin != MatchOrigin::CommandLine;
        const bool fromLobby = start.origin == MatchOrigin::Lobby;
        StartChoices choices =
            resolveStart(std::move(start.request), fromMenu, fromLobby, saved != nullptr,
                         context.options.matchSeed, context.options.hand, drawPlatformEntropy);
        const content::MatchRequest& request = choices.request;
        const std::uint64_t matchSeed = request.seed;

        Launched launched;
        // A hosted start fails for every player at once, so the caller is told why.
        const auto failed = [&launched](net::StartFailedReason reason) {
            launched.startFailure = reason;
            return std::move(launched);
        };
        content::AssembleResult assembled =
            content::assembleMatch(request, context.assets.sim, context.assets.importData, context.log);
        if (!assembled.ok()) {
            context.log.log(core::LogLevel::Error, "{}", assembled.error);
            if (netStart) {
                return failed(net::StartFailedReason::Other);
            }
            // The page names the file and puts the detail in a paragraph of its own.
            launched.pageText =
                request.mapPath.empty() || !context.ui
                    ? std::move(assembled.error)
                    : context.ui->texts().text(630, request.mapPath.string()) + "||" + assembled.error;
            return launched;
        }
        content::MatchSetup setup = std::move(*assembled.setup);

        std::optional<host::SavedMatchStart> savedStart;
        std::vector<ai::Assignment> savedControllers;
        if (netStart && !context.rulesFingerprint) {
            context.log.log(core::LogLevel::Error, "cannot start the network match: game data unavailable");
            return failed(net::StartFailedReason::Fingerprint);
        }
        if (netStart && saved) {
            auto loaded = host::loadSavedMatchStart(lobbySavePath(context.paths.savesMpDir, saved->name),
                                                    *saved, *netStart, setup.startTiles, context.assets.sim,
                                                    *context.rulesFingerprint);
            if (!loaded.match) {
                context.log.log(core::LogLevel::Error, "cannot load the network save: {}",
                                startFailureText(loaded.failure));
                return failed(loaded.failure);
            }
            savedStart = std::move(loaded.match);
            auto controllers = host::restoreControllers(
                savedStart->save.controllers, ai::classicControllerFactory(context.assets.sim.aiTactics),
                savedStart->world);
            if (!controllers) {
                return failed(net::StartFailedReason::Decode);
            }
            savedControllers = std::move(*controllers);
            const auto local =
                std::ranges::find(netStart->slots, LobbySession::kOwnerPeer, &net::MatchStartSlot::peer);
            setup.localHand = local->hand;
            setup.startTile = setup.startTiles[local->location];
            setup.world = std::move(savedStart->world);
            setup.mode = savedStart->save.session.mode;
            setup.playerColors = savedStart->save.session.playerColors;
            setup.look = std::move(savedStart->save.session.look);
            launched.wire = std::move(savedStart->snapshot);
        } else if (netStart) {
            // The host plays from the snapshot it sends, loaded by the same function as on every peer, so
            // all start from one world and a packing fault shows here first.
            const content::StartSnapshot snapshot = content::packStartSnapshot(
                setup, *context.rulesFingerprint, netStart->mapKey, netStart->mapHash);
            content::LoadStartSnapshotResult loaded = content::loadStartSnapshot(
                snapshot, context.assets.sim, context.rulesFingerprint, netStart->mapHash);
            if (!loaded.ok()) {
                const net::StartFailedReason reason = startFailure(loaded.status);
                context.log.log(core::LogLevel::Error, "cannot load the network match's start: {}",
                                startFailureText(reason));
                return failed(reason);
            }
            setup.world = std::move(*loaded.world);
            launched.wire = host::toMatchSnapshot(snapshot, netStart->startId, netStart->inputDelay);
        }

        std::optional<content::SaveFile> saveTemplate;
        if (fromMenu && context.rulesFingerprint) {
            // The untaken hands of a resumed save stay in every save of the match, so the next resume can
            // still seat a player on them.
            saveTemplate =
                makeSaveTemplate({.fingerprint = *context.rulesFingerprint,
                                  .mapName = setup.mapName,
                                  .mapPath = storeMapPath(setup.mapPath, mapRoots(context.paths)),
                                  .mode = setup.mode,
                                  .localHand = setup.localHand,
                                  .playerColors = setup.playerColors,
                                  .look = setup.look, // before the session takes it
                                  .seed = matchSeed,
                                  .campaign = start.campaign,
                                  .absentHands = savedStart ? std::move(savedStart->absentHands)
                                                            : decltype(content::SaveNetMatch::hands){}});
        }
        printSeed(matchSeed, fromLobby);
        logNotes(setup.notes);

        std::optional<RestoredStart> restored;
        if (savedStart) {
            restored = RestoredStart{.snapshot = std::move(savedStart->save.startSnapshot),
                                     .log = std::move(savedStart->save.commandLog),
                                     .turns = std::move(savedStart->turns),
                                     .camera = std::nullopt,
                                     .deletedMessages = {},
                                     .notices = {}};
        }
        launched.inputDelay = savedStart || start.remoteHumans ? netStart->inputDelay : 1U;
        launched.screen = enter(
            {.world = std::move(setup.world),
             .look = std::move(setup.look),
             .playerColors = setup.playerColors,
             .localHand = setup.localHand,
             .restored = std::move(restored),
             .missionPath = setup.mapPath,
             .controllers = savedStart ? std::move(savedControllers)
                                       : host::makeControllers(setup.aiSetups, context.assets.sim.aiTactics),
             .startTile = setup.startTile,
             .inputDelay = launched.inputDelay,
             .speedTenths = netStart ? netStart->speedTenths : host::kNormalSpeed,
             .networkStart = netStart,
             .saveTemplate = std::move(saveTemplate)});
        launched.screen->setOrigin(start.origin, std::move(start.campaign));
        if (choices.restart) {
            launched.screen->setRestart(Transition::restart(std::move(*choices.restart)));
        }
        if (netStart) {
            launched.screen->setPlayerNames(playerNames(*netStart));
        }
        return launched;
    }

    Launched MatchLauncher::from(FromScenario source) {
        const LaunchContext& context = m_context;
        Launched launched;
        std::string error;
        std::optional<content::Scenario> scenario = loadStartingScenario(source.path, context, error);
        if (!scenario) {
            context.log.log(core::LogLevel::Error, "{}", error);
            launched.pageText = std::move(error);
            return launched;
        }
        // The scenario's world is built with its seed already (--seed replaced the file's in loadScenario).
        printSeed(scenario->seed, false);
        // Before the world leaves the scenario: the run takes its starting tick from it.
        auto driver = std::make_unique<ContentScenarioDriver>(*scenario);
        sim::World world = std::move(scenario->world);
        std::vector<std::string> notes;
        const std::uint8_t localHand = content::chooseLocalHand(
            world, context.options.hand ? context.options.hand : scenario->localHand, notes);
        content::MissionAiSetups aiSetups = scenario->aiSetups;
        // As for a mission: the local hand is human even when the scenario makes it AI.
        if (localHand < content::kMaxPlayers && aiSetups[localHand]) {
            notes.push_back("warning: hand " + std::to_string(localHand) +
                            " is a computer player in the scenario; a human plays it instead");
            aiSetups[localHand].reset();
            world.setHandController(localHand, sim::HandController::Human);
        }
        logNotes(notes);
        launched.screen =
            enter({.world = std::move(world),
                   .look = std::move(scenario->look),
                   // A scenario has no mission colours of its own: player_colors.json's.
                   .playerColors = content::defaultPlayerColors(context.assets.importData),
                   .localHand = localHand,
                   .driver = std::move(driver),
                   .description = scenario->description,
                   .controllers = host::makeControllers(aiSetups, context.assets.sim.aiTactics)});
        launched.screen->setOrigin(MatchOrigin::CommandLine, std::nullopt);
        return launched;
    }

    Launched MatchLauncher::from(FromSave source) {
        const LaunchContext& context = m_context;
        const std::filesystem::path& path = source.path;
        Launched launched;
        content::LoadSaveResult loaded =
            content::loadSave(path, context.assets.sim, context.rulesFingerprint.value_or(0));
        // A loaded match must not rerun the controllers' start pass; one that cannot be rebuilt fails the
        // load.
        std::optional<std::vector<ai::Assignment>> controllers;
        if (loaded.status == content::SaveStatus::Ok) {
            controllers = host::restoreControllers(loaded.save->controllers,
                                                   ai::classicControllerFactory(context.assets.sim.aiTactics),
                                                   *loaded.world);
        }
        if (!controllers) {
            launched.pageText = "cannot load " + path.string();
            context.log.log(core::LogLevel::Error, "{}", launched.pageText);
            return launched;
        }
        const std::optional<std::string> resolvedMission =
            resolveMapPath(loaded.save->header.mapPath, mapRoots(context.paths));
        if (!resolvedMission) {
            launched.pageText = "cannot load " + path.string() + ": the map path leaves the game folders";
            context.log.log(core::LogLevel::Error, "{}", launched.pageText);
            return launched;
        }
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
        std::optional<menu::CampaignRef> campaign;
        if (!save.session.campaignId.empty()) {
            campaign =
                menu::CampaignRef{.id = save.session.campaignId, .mission = save.session.campaignMission};
        }
        launched.screen = enter({.world = std::move(*loaded.world),
                                 .look = std::move(look),
                                 .playerColors = playerColors,
                                 .localHand = localHand,
                                 .restored = std::move(restored),
                                 .missionPath = *resolvedMission,
                                 .controllers = std::move(*controllers),
                                 // header and session as saved; the next autosave refreshes the rest
                                 .saveTemplate = std::move(save)});
        launched.screen->setOrigin(source.origin, std::move(campaign));
        launched.screen->setRestart(Transition::restart(path)); // the save as it is on disk at that click
        return launched;
    }

    Launched MatchLauncher::from(AsGuest source) {
        const LaunchContext& context = m_context;
        GuestMatch& match = source.match;
        std::optional<content::SaveFile> saveTemplate;
        // A guest saves its own match too, so that after a lost host one of the guests can host it on.
        if (context.rulesFingerprint) {
            // The untaken hands as the host keeps them, so a guest hosting on after a lost host can still
            // offer them.
            saveTemplate = makeSaveTemplate({.fingerprint = *context.rulesFingerprint,
                                             .mapName = match.mapName,
                                             .mapPath = storeMapPath(match.mapPath, mapRoots(context.paths)),
                                             .mode = match.mode,
                                             .localHand = match.localHand,
                                             .playerColors = match.playerColors,
                                             .look = match.look, // before the session takes it
                                             .seed = match.world.seed(),
                                             .absentHands = std::move(source.absentHands)});
        }
        Launched launched;
        launched.inputDelay = match.inputDelay;
        std::array<std::string, sim::kMaxPlayers> names = playerNames(source.start);
        // No controllers: the host runs the computer hands and sends their commands with its turns.
        launched.screen = enter({.world = std::move(match.world),
                                 .look = std::move(match.look),
                                 .playerColors = match.playerColors,
                                 .localHand = match.localHand,
                                 .missionPath = match.mapPath,
                                 .startTile = match.startTile,
                                 .inputDelay = match.inputDelay,
                                 .speedTenths = match.speedTenths,
                                 .guest = source.link,
                                 .networkStart = std::move(source.start),
                                 .guestInbox = std::move(match.inbox),
                                 .saveTemplate = std::move(saveTemplate)});
        launched.screen->setPlayerNames(std::move(names));
        return launched;
    }

    std::unique_ptr<MatchScreen> MatchLauncher::enter(Build build) {
        const LaunchContext& context = m_context;
        // The header and session of a match without a save template: its diagnostic save, written on a
        // desync, carries them.
        content::SaveFile diagnosticBase;
        if (!build.saveTemplate) {
            // Before the session takes the world and look. The mission mode is not known here and stays the
            // default; it only labels the Load page's entry.
            content::SaveHeader& header = diagnosticBase.header;
            header.rulesFingerprint = context.rulesFingerprint.value_or(0);
            header.mapName = build.description.empty()
                                 ? std::filesystem::path(build.missionPath).stem().string()
                                 : build.description;
            header.mapPath = storeMapPath(build.missionPath, mapRoots(context.paths));
            header.localHand = build.localHand;
            content::SaveSession& saved = diagnosticBase.session;
            saved.playerColors = build.playerColors;
            saved.look = build.look;
            saved.seed = build.world.seed();
            saved.localHand = build.localHand;
        }
        const bool guest = build.guest.has_value();
        const std::size_t startSlots = build.networkStart ? build.networkStart->slots.size() : 0;
        GameSession session(context.terrain, context.sprites,
                            {.smoothUnits = context.options.smoothUnits, .mapSeed = context.options.mapSeed},
                            std::move(build.world), std::move(build.look), context.assets.sim.unitDat,
                            build.inputDelay, build.speedTenths, build.guest, std::move(build.networkStart));
        if (build.guestInbox) {
            session.restoreGuestInbox(std::move(*build.guestInbox));
        }
        session.setPlayerColors(build.playerColors);
        if (gizmoAllowed(context.options.gizmo, context.options.playerBuild, guest, startSlots)) {
            session.setGizmo(MatchGizmo::create(context.options.gizmoLayers, context.log));
        }
        if (build.driver) {
            session.setScenarioDriver(std::move(build.driver));
        }
        GameInput::Options inputOptions{
            .viewpoint = Viewpoint::of(build.localHand),
            .terrainEditor =
                terrainEditorAllowed(context.options.terrainEditor, guest, startSlots, build.inputDelay),
            .scrollSpeed = scrollSpeedOfPosition(context.settings.input.scrollSpeed),
            .wares = context.assets.sim.wares,
            .buildMenu = buildMenuHouses(context.assets.sim),
            .startCamera = std::nullopt};
        if (build.startTile) {
            // The centre of the tile the script names; zoom stays the default.
            inputOptions.startCamera = Camera{.centreX = static_cast<float>(build.startTile->x) + 0.5F,
                                              .centreY = static_cast<float>(build.startTile->y) + 0.5F};
        }
        if (build.restored) {
            RestoredStart& restored = *build.restored;
            session.restoreHistory(std::move(restored.snapshot), std::move(restored.log),
                                   std::move(restored.turns));
            session.setDeletedMessages(std::move(restored.deletedMessages));
            session.setNotices(std::move(restored.notices));
            if (restored.camera) {
                inputOptions.startCamera = Camera{.centreX = restored.camera->centreX,
                                                  .centreY = restored.camera->centreY,
                                                  .zoom = restored.camera->zoom};
            }
        }
        if (context.options.camera) {
            inputOptions.startCamera = context.options.camera;
        }
        // A new match brings its mission's controllers, a loaded one its saved ones made again; a loaded
        // match must not rerun the start pass.
        session.setControllers(std::move(build.controllers), !build.restored);
        const std::string mapName =
            build.saveTemplate ? build.saveTemplate->header.mapName : build.description;
        auto saver = std::make_unique<MatchSaver>(std::move(build.saveTemplate), std::move(diagnosticBase),
                                                  context.paths.savesDir, context.paths.savesMpDir,
                                                  context.settings.gameplay, context.log);
        // Read before the session and the saver move.
        const std::filesystem::path saveDirectory = saver->directory(session);
        const std::string lastSaveName = saver->lastSaveName();
        return std::make_unique<MatchScreen>(MatchHost{context.window,
                                                       context.clock,
                                                       context.title,
                                                       context.ui,
                                                       {.terrainEditor = context.options.terrainEditor},
                                                       context.assets.minimapSettings,
                                                       context.assets.minimapColours,
                                                       context.assets.kindWater,
                                                       context.sound,
                                                       mapName,
                                                       missionTexts(build.missionPath),
                                                       saveDirectory,
                                                       context.rulesFingerprint,
                                                       lastSaveName,
                                                       &context.settings},
                                             std::move(session), inputOptions, build.description,
                                             std::move(saver));
    }

    data::LocalizedTexts MatchLauncher::missionTexts(const std::string& mapPath) const {
        if (mapPath.empty() || !m_context.ui) {
            return {};
        }
        const std::filesystem::path map(mapPath);
        return data::loadMapTexts(map.parent_path(), map.stem().string(), m_context.ui->languageChain());
    }

    void MatchLauncher::printSeed(std::uint64_t seed, bool fromLobby) const {
        // A lobby match's seed comes from the room, so --seed would change the room's entropy, not this seed.
        if (fromLobby) {
            std::printf("match seed %s\n", std::to_string(seed).c_str());
        } else {
            std::printf("match seed %s (replay with --seed %s)\n", std::to_string(seed).c_str(),
                        std::to_string(seed).c_str());
        }
        std::fflush(stdout);
    }

    void MatchLauncher::logNotes(const std::vector<std::string>& notes) const {
        for (const std::string& note : notes) {
            // The notes carry their own prefix; the logger adds the level. A warning of the mission script
            // keeps its "mission warning: " text, so it is told apart from the shell's own warnings.
            constexpr std::string_view kWarning = "warning: ";
            std::string_view text = note;
            if (text.starts_with(kWarning)) {
                text.remove_prefix(kWarning.size());
            }
            m_context.log.log(core::LogLevel::Warning, "{}", text);
        }
    }

    StartChoices resolveStart(content::MatchRequest request, bool fromMenu, bool fromLobby, bool savedStart,
                              std::optional<std::uint64_t> cliSeed, std::optional<std::uint8_t> cliHand,
                              const std::function<std::uint64_t()>& drawSeed) {
        StartChoices choices;
        const auto humans = std::ranges::count_if(request.slots, [](const content::MatchSlot& slot) {
            return slot.kind == content::SlotKind::Human;
        });
        // A match of several humans has no Restart: they go back to the lobby together.
        if (fromMenu && humans <= 1 && !savedStart) {
            // Before --hand is put in, and without the lobby's seed: a restart draws a new one.
            choices.restart = request;
            choices.restart->seed = 0;
        }
        // A lobby start brings the room's seed, which every peer of the match must share; --seed reaches it
        // as the room's entropy instead of replacing it here.
        if (cliSeed && !fromLobby) {
            request.seed = *cliSeed;
        } else if (request.seed == 0 && !savedStart) {
            request.seed = drawSeed();
        }
        if (!request.hand) {
            request.hand = cliHand; // a hand chosen in the menu wins over --hand
        }
        choices.request = std::move(request);
        return choices;
    }

    bool terrainEditorAllowed(bool flag, bool guest, std::size_t startSlots, std::uint32_t inputDelay) {
        // An edit goes straight into the local world, past the host's turns, so with other machines in the
        // match it would desync them.
        return flag && !guest && startSlots <= 1 && inputDelay == 1;
    }

    bool gizmoAllowed(bool flag, bool playerBuild, bool guest, std::size_t startSlots) {
        return flag && !playerBuild && !guest && startSlots <= 1;
    }

    content::SaveFile makeSaveTemplate(const TemplateInput& input) {
        content::SaveFile save;
        save.header.rulesFingerprint = input.fingerprint;
        save.header.mapName = input.mapName;
        save.header.mapPath = input.mapPath;
        save.header.mode = input.mode;
        save.header.localHand = input.localHand;
        save.session.playerColors = input.playerColors;
        save.session.look = input.look;
        save.session.seed = input.seed;
        save.session.localHand = input.localHand;
        save.session.mode = input.mode;
        if (input.campaign) {
            save.session.campaignId = input.campaign->id;
            save.session.campaignMission = static_cast<std::uint8_t>(input.campaign->mission);
        }
        save.session.netMatch.hands = input.absentHands;
        return save;
    }

    std::uint64_t drawPlatformEntropy() {
        std::random_device device;
        const std::uint64_t high = device();
        return (high << 32U) | device();
    }

    std::filesystem::path lobbySavePath(const std::filesystem::path& directory, const std::string& name) {
        // Only stems offered from this directory reach the room. Their wire names are UTF-8.
        const std::string filename = name + std::string(kLobbySaveExtension);
        return directory / std::u8string(filename.begin(), filename.end());
    }

    std::string_view startFailureText(net::StartFailedReason reason) {
        // The original has no text for these.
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

}
