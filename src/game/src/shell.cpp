#include "shell.hpp"

#include "content_scenario_driver.hpp"

#include <kr/content/original_map.hpp>
#include <kr/content/scenario.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/version.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/player_colors.hpp>
#include <kr/data/saved_terrain_look.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/game/data_file_policy.hpp>
#include <kr/platform/gl.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    namespace {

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

        // player_colors.json's colours, for a world without a mission to set them; black past its list.
        std::array<data::Rgb8, content::kMaxPlayers> defaultPlayerColors(const StartupAssets& assets) {
            std::array<data::Rgb8, content::kMaxPlayers> colors{};
            const std::vector<data::Rgb8>& defaults = assets.importData.playerColors;
            std::copy_n(defaults.begin(), std::min(defaults.size(), content::kMaxPlayers), colors.begin());
            return colors;
        }

        content::OriginalMapResult loadMapWithMission(const std::filesystem::path& mapPath,
                                                      const StartupAssets& assets, std::string& missionNote) {
            const content::MissionTerrainRules rules = makeMissionRules(assets.sim, assets.importData);
            return loadMapFile(mapPath, assets.importData.transitions, &rules, missionNote);
        }

        // The world the game starts on: the --map file with its saved look and its mission, or a generated
        // one without.
        std::optional<content::OriginalMap> loadStartingMap(const ApplicationOptions& options,
                                                            const StartupAssets& assets, std::string& error) {
            if (options.mapPath.empty()) {
                return content::OriginalMap{
                    sim::generateTerrain({options.mapWidth, options.mapHeight, options.mapSeed}),
                    {},
                    {},
                    defaultPlayerColors(assets),
                    {},
                    {},
                    {},
                    {},
                    {},
                    {}};
            }
            std::string missionNote;
            content::OriginalMapResult loaded = loadMapWithMission(options.mapPath, assets, missionNote);
            if (!loaded.ok()) {
                error = "cannot load map '" + options.mapPath.string() + "': " + loaded.error;
                return std::nullopt;
            }
            if (!missionNote.empty()) {
                std::fprintf(stderr, "warning: %s; the map starts without its mission\n",
                             missionNote.c_str());
                loaded.map->playerColors = defaultPlayerColors(assets);
            } else {
                for (const std::string& warning : loaded.mission.warnings) {
                    std::fprintf(stderr, "mission warning: %s\n", warning.c_str());
                }
                const content::MissionTerrainStats& stats = loaded.mission;
                std::fprintf(stderr,
                             "mission: %zu road tiles, %zu fields, %zu houses (%zu rejected, %zu of them by "
                             "units), %zu units (%zu animals, %zu left out), %zu groups\n",
                             stats.roads, stats.fields, stats.houses, stats.housesRejected,
                             stats.housesRejectedByUnits, stats.units, stats.animals, stats.unitsRejected,
                             stats.groups);
            }
            return std::move(loaded.map);
        }

        // The --scenario file as a world, with the palette that sits next to the game's other data files. The
        // error names the file and the JSON path, as content::loadScenario() reports it.
        std::optional<content::Scenario> loadStartingScenario(const ApplicationOptions& options,
                                                              const StartupAssets& assets,
                                                              std::string& error) {
            const std::filesystem::path palettePath = options.dataDir / "scenarios" / "palette.json";
            const data::ScenarioPaletteResult palette = data::readScenarioPalette(palettePath);
            if (!palette.ok()) {
                error = palette.error.toString();
                return std::nullopt;
            }
            content::ScenarioLoadResult loaded = content::loadScenario(
                options.scenarioPath, assets.sim, assets.importData, palette.palette, options.matchSeed);
            if (!loaded.ok()) {
                error = "cannot load scenario: " + loaded.error;
                return std::nullopt;
            }
            return std::move(loaded.scenario);
        }

        // The match seed is an input of the match like the map, not simulation state, so it may come from the
        // platform's entropy; the simulation only ever sees the number (ADR-0002 point 5).
        std::uint64_t drawMatchSeed() {
            std::random_device device;
            const std::uint64_t high = device();
            return (high << 32U) | device();
        }

        // The hand the player commands (ADR-0010 point 5): --hand N when a human controls it, else the first
        // hand a human controls, else 0. Until the mission import gives hands a controller every hand is
        // Human, so the gate accepts any --hand N and only becomes effective once mission hands get AI
        // controllers.
        std::uint8_t chooseLocalHand(const sim::World& world, std::optional<std::uint8_t> requested) {
            const auto isHuman = [&world](std::size_t hand) {
                return world.handController(static_cast<std::uint8_t>(hand)) == sim::HandController::Human;
            };
            std::uint8_t first = 0;
            for (std::size_t hand = 0; hand < content::kMaxPlayers; ++hand) {
                if (isHuman(hand)) {
                    first = static_cast<std::uint8_t>(hand);
                    break;
                }
            }
            if (requested && *requested < content::kMaxPlayers && isHuman(*requested)) {
                return *requested;
            }
            if (requested) {
                std::fprintf(stderr, "warning: --hand %u is not controlled by a human; using hand %u\n",
                             static_cast<unsigned>(*requested), static_cast<unsigned>(first));
            }
            return first;
        }

        std::string engineTitle() {
            return std::string(core::engineName());
        }

    }

    Shell::Shell(const ApplicationOptions& options, platform::Window window, StartupAssets assets,
                 std::optional<GameUi> ui, render::TerrainRenderer terrainRenderer,
                 std::optional<render::WorldSpriteLayer> sprites)
        : m_options(options), m_window(std::move(window)), m_title(engineTitle()),
          m_assets(std::move(assets)), m_ui(std::move(ui)), m_terrainRenderer(std::move(terrainRenderer)),
          m_sprites(std::move(sprites)) {
    }

    int Shell::run() {
        // The UI is shared by the menu and the match; without it there is no menu either.
        if (m_ui && !m_options.startMatch) {
            openMenu();
        } else if (!startMatch()) {
            return 1;
        }
        std::int64_t frames = 0;
        while (!m_window.shouldClose()) {
            const Transition transition = m_match ? m_match->frame() : menuFrame();
            switch (transition.kind) {
            case Transition::Kind::Quit:
                return 0;
            case Transition::Kind::StartMission:
                if (m_menu && !m_pendingStart) {
                    // The loading page is drawn by the next menu frame, which then builds the match.
                    m_menu->showLoading();
                    m_pendingStart = true;
                } else if (!startMatch()) {
                    return 1;
                }
                break;
            case Transition::Kind::EndMatch:
                endMatch();
                break;
            case Transition::Kind::ShowError:
                std::fprintf(stderr, "error: %s\n", transition.text.c_str());
                return 1;
            case Transition::Kind::None:
                if (m_pendingStart) {
                    m_pendingStart = false;
                    if (!startMatch()) {
                        return 1;
                    }
                }
                break;
            case Transition::Kind::LoadSave: // no saves yet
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
        const platform::FramebufferSize size = m_window.framebufferSize();
        switch (m_menu->update(m_window.input(), size)) {
        case menu::MenuRequest::StartMatch:
            return Transition::startMission();
        case menu::MenuRequest::Quit:
            return Transition::quit();
        default:
            break;
        }
        glViewport(0, 0, size.width, size.height);
        glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        if (size.width > 0 && size.height > 0) {
            m_ui->drawMenu(*m_menu, {size.width, size.height});
        }
        m_window.swapBuffers();
        return Transition::none();
    }

    void Shell::openMenu() {
        m_menu.emplace(m_ui->assets(), m_ui->texts());
    }

    void Shell::endMatch() {
        m_match.reset();
        m_window.setCursorConfined(std::nullopt);
        m_window.setTitle(engineTitle());
        m_ui->resetPanel();
        if (!m_menu) {
            openMenu(); // the match came from the command line
        }
        m_menu->onMatchEnded();
    }

    bool Shell::startMatch() {
        std::string error;
        // Either the scenario's world or the map to build one from (--scenario excludes --map).
        std::optional<content::Scenario> scenario;
        std::optional<content::OriginalMap> start;
        if (!m_options.scenarioPath.empty()) {
            scenario = loadStartingScenario(m_options, m_assets, error);
        } else {
            start = loadStartingMap(m_options, m_assets, error);
        }
        if (!scenario && !start) {
            std::fprintf(stderr, "error: %s\n", error.c_str());
            return false;
        }
        // A scenario has no mission colours of its own: player_colors.json's.
        const std::array<data::Rgb8, content::kMaxPlayers> playerColors =
            start ? start->playerColors : defaultPlayerColors(m_assets);
        if (m_sprites) {
            // The two selection flag colours behind the players' (ADR-0010 point 9).
            m_sprites->setTeamColors(render::withSelectionColors(playerColors));
        }
        // The scenario's world is built with its seed already (--seed replaced the file's in loadScenario).
        const std::uint64_t matchSeed =
            scenario ? scenario->seed : (m_options.matchSeed ? *m_options.matchSeed : drawMatchSeed());
        std::printf("match seed %s (replay with --seed %s)\n", std::to_string(matchSeed).c_str(),
                    std::to_string(matchSeed).c_str());
        std::fflush(stdout);
        // Before the world leaves the scenario: the run takes its starting tick from it.
        std::unique_ptr<ContentScenarioDriver> driver;
        if (scenario) {
            driver = std::make_unique<ContentScenarioDriver>(*scenario);
        }
        sim::World world =
            scenario ? std::move(scenario->world) : buildWorld(*start, m_assets.sim, matchSeed);
        std::optional<std::uint8_t> requestedHand = m_options.hand;
        if (!requestedHand && scenario) {
            requestedHand = scenario->localHand;
        }
        const std::uint8_t localHand = chooseLocalHand(world, requestedHand);
        data::SavedTerrainLook look = scenario ? std::move(scenario->look) : std::move(start->look);
        GameSession session(m_terrainRenderer, m_sprites ? &*m_sprites : nullptr, m_options, std::move(world),
                            std::move(look), m_assets.sim.unitDat);
        session.setPlayerColors(playerColors);
        std::string description;
        if (scenario) {
            description = std::move(scenario->description);
            session.setScenarioDriver(std::move(driver));
        }
        const GameInput::Options inputOptions{.localHand = localHand,
                                              .terrainEditor = m_options.terrainEditor,
                                              .wares = m_assets.sim.wares,
                                              .buildMenu = buildMenuHouses(m_assets.sim)};
        m_match.emplace(MatchHost{m_window, m_clock, m_title, m_ui ? &*m_ui : nullptr, m_options},
                        std::move(session), inputOptions, description);
        return true;
    }

}
