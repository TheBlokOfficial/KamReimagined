#include "game_input.hpp"
#include "game_session.hpp"
#include "game_ui.hpp"
#include "map_view.hpp"

#include <kr/core/version.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/player_colors.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/scenario_palette.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look_conversion.hpp>
#include <kr/data/tile_overlays.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/application.hpp>
#include <kr/game/data_file_policy.hpp>
#include <kr/game/game_speed.hpp>
#include <kr/game/original_map.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/scenario.hpp>
#include <kr/game/terrain_editor.hpp>
#include <kr/game/world_assembly.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/gl.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>
#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    namespace {

        constexpr int kInitialWidth = 1280;
        constexpr int kInitialHeight = 720;
        constexpr std::int64_t kTitleRefreshNs = 1'000'000'000;
        // While the map is dragged, KaM Remake keeps the pointer one pixel inside the window, "to fix jump
        // viewport when drag-scrolling over the window border".
        constexpr int kDragConfineInset = 1;
        static_assert(kMaxMapEdge <= sim::Terrain::kMaxEdge,
                      "--map-size must stay inside the simulation's maps");

        std::optional<std::int64_t> parsePositive(std::string_view text) noexcept {
            std::int64_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (error != std::errc{} || end != text.data() + text.size() || value <= 0) {
                return std::nullopt;
            }
            return value;
        }

        std::optional<std::uint64_t> parseUnsigned(std::string_view text) noexcept {
            std::uint64_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (text.empty() || error != std::errc{} || end != text.data() + text.size()) {
                return std::nullopt;
            }
            return value;
        }

        // "N" (square) or "WxH", each edge within kMinMapEdge..kMaxMapEdge; false on anything else.
        bool parseMapSize(std::string_view text, std::int32_t& width, std::int32_t& height) noexcept {
            const std::size_t cross = text.find('x');
            const auto width64 = parsePositive(text.substr(0, cross));
            const auto height64 =
                cross == std::string_view::npos ? width64 : parsePositive(text.substr(cross + 1));
            const auto inRange = [](const std::optional<std::int64_t>& edge) {
                return edge && *edge >= kMinMapEdge && *edge <= kMaxMapEdge;
            };
            if (!inRange(width64) || !inRange(height64)) {
                return false;
            }
            width = static_cast<std::int32_t>(*width64);
            height = static_cast<std::int32_t>(*height64);
            return true;
        }

        bool hasMapExtension(const std::filesystem::path& path) {
            std::string extension = path.extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return extension == ".map";
        }

        // Frames per second and tick count in the title bar, refreshed about once per second, plus a status
        // text (edit mode, hover) that is shown as soon as it changes.
        class TitleStats {
        public:
            explicit TitleStats(std::string baseTitle) : m_baseTitle(std::move(baseTitle)) {}

            void onFrame(platform::Window& window, std::int64_t nowNs, std::int64_t tickCount,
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

            // Text that leads the title from now on, shown with the next refresh. It goes first because a
            // long scenario description gets cut off at the end of the title bar.
            void setLead(const std::string& text) { m_lead = text + " | "; }

        private:
            std::string m_lead;
            std::string m_baseTitle;
            std::string m_status;
            std::int64_t m_fps = 0;
            std::int64_t m_tickCount = 0;
            std::int64_t m_framesSinceRefresh = 0;
            std::int64_t m_refreshStartNs = 0;
        };

        // The build page's houses in grid order; the cost is the type's own or its houses.dat record's (the
        // load already checked that one of them exists).
        std::vector<GameInput::BuildHouse> buildMenuHouses(const SimData& sim) {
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

        // The editor's mode only shows with --terrain-editor; the hovered tile always does.
        std::string editStatus(const GameInput& input, const sim::TerrainView& terrain) {
            const std::optional<render::TerrainPick>& hover = input.hover();
            if (!input.terrainEditorEnabled()) {
                return hover ? "tile " + std::to_string(hover->tileX) + "," + std::to_string(hover->tileY)
                             : std::string("no tile");
            }
            const TerrainEditor& editor = input.editor();
            std::string status = "mode " + std::string(toString(editor.mode())) + " [H/K] | kind " +
                                 std::string(paintKindName(editor.paintKind())) + " [Q/E]";
            if (!hover) {
                return status;
            }
            const std::uint8_t height = terrain.heights[terrain.vertexIndex(hover->vertexX, hover->vertexY)];
            return status + " | tile " + std::to_string(hover->tileX) + "," + std::to_string(hover->tileY) +
                   " | vertex " + std::to_string(hover->vertexX) + "," + std::to_string(hover->vertexY) +
                   " height " + std::to_string(height);
        }

        // Game files loaded before the window opens, so a bad installation fails fast with a clear message.
        struct StartupAssets {
            // What the simulation needs; required, so the game does not start without it.
            SimData sim;
            std::vector<data::TerrainBaseTile> baseTiles;
            // The map import's data: terrain transitions, tile definitions, mission rules, player colours.
            ImportData importData;
            // Backing storage of render::TerrainTileInputs, alive until TerrainRenderer::create() returns.
            std::vector<std::uint16_t> maskTiles;
            std::vector<data::RxxSprite> tileset;
            // Road and dig stage pictures; none = overlays are not drawn.
            std::optional<data::TileOverlayRules> overlays;
            // Map object sprites and definitions; empty trees = objects are not drawn.
            std::vector<data::RxxSprite> trees;
            // House sprites and animations; empty houses = houses are not drawn.
            std::vector<data::RxxSprite> houses;
            data::HouseDatFile houseDat;
            // Unit and group flag sprites; empty = units are not drawn.
            std::vector<data::RxxSprite> units;
            // GUI.rxx for the marks that lie on the world; empty = they are not drawn.
            std::vector<data::RxxSprite> gui;
        };

        // Trees_a.rxx is Trees.rxx with soft shadows (map-objects-render.md §4). Objects are optional:
        // without their sprites the game still runs, only without them. mapelem.dat is part of the
        // simulation data.
        void loadMapObjectAssets(const std::filesystem::path& kamDir, StartupAssets& assets) {
            const std::filesystem::path treesPath = kamDir / "data" / "Sprites" / "Trees_a.rxx";
            auto trees = data::readRxx(treesPath, data::RxxLayout::Standard);
            if (!trees.ok()) {
                std::fprintf(stderr, "warning: cannot load '%s': %s; map objects are not drawn\n",
                             treesPath.string().c_str(), std::string(data::toString(trees.error)).c_str());
                return;
            }
            assets.trees = std::move(trees.file.sprites);
        }

        // Houses_a.rxx is Houses.rxx with soft shadows, like the trees. Optional too: without the sprites
        // the houses stay in the world but are not drawn. houses.dat is required by the simulation data.
        void loadHouseAssets(const std::filesystem::path& kamDir, StartupAssets& assets) {
            const std::filesystem::path spritesPath = kamDir / "data" / "Sprites" / "Houses_a.rxx";
            auto houses = data::readRxx(spritesPath, data::RxxLayout::Standard);
            if (!houses.ok()) {
                std::fprintf(stderr, "warning: cannot load '%s': %s; houses are not drawn\n",
                             spritesPath.string().c_str(), std::string(data::toString(houses.error)).c_str());
                return;
            }
            assets.houseDat = assets.sim.houseDat;
            assets.houses = std::move(houses.file.sprites);
        }

        // Units_a.rxx is Units.rxx with soft shadows, like the trees and houses; its sprites carry the body
        // bounds. Optional: without it the units stay in the world but are not drawn.
        void loadUnitSprites(const std::filesystem::path& kamDir, StartupAssets& assets) {
            const std::filesystem::path path = kamDir / "data" / "Sprites" / "Units_a.rxx";
            auto units = data::readRxx(path, data::RxxLayout::WithBodyBounds);
            if (!units.ok()) {
                std::fprintf(stderr, "warning: cannot load '%s': %s; units are not drawn\n",
                             path.string().c_str(), std::string(data::toString(units.error)).c_str());
                return;
            }
            assets.units = std::move(units.file.sprites);
        }

        // GUI_a.rxx again for the world layer (cursor marks, plan markup, fences, tablets); the UI parses its
        // own copy. Its plan, fence and tablet sprites have soft shadows where GUI.rxx has a dither
        // (sprite-soft-shadows.md). Optional.
        void loadGuiSprites(const std::filesystem::path& kamDir, StartupAssets& assets) {
            const std::filesystem::path path = kamDir / "data" / "Sprites" / "GUI_a.rxx";
            auto gui = data::readRxx(path, data::RxxLayout::Standard);
            if (!gui.ok()) {
                std::fprintf(stderr, "warning: cannot load '%s': %s; cursor marks are not drawn\n",
                             path.string().c_str(), std::string(data::toString(gui.error)).c_str());
                return;
            }
            assets.gui = std::move(gui.file.sprites);
        }

        // Decides what a result of reading one of our own data files means. An absent file only warns (the
        // game runs without it, minus `consequence`); a present but broken one is fatal and fills `error`
        // with the file, line and reason. Returns false on the fatal case; true otherwise, in which case
        // the caller uses the result only when it is ok().
        template <typename Result>
        bool acceptDataFile(const std::filesystem::path& path, const Result& result, const char* consequence,
                            std::string& error) {
            switch (classifyDataFile(path, result.ok())) {
            case DataFileState::Loaded:
                return true;
            case DataFileState::Missing:
                std::fprintf(stderr, "warning: %s; %s\n", result.error.toString().c_str(), consequence);
                return true;
            case DataFileState::Invalid:
                break;
            }
            error = result.error.toString();
            return false;
        }

        // Our own data files the game can run without: their absence only leaves roads out. A file that is
        // there but broken stops the game.
        bool loadOptionalGameData(const ApplicationOptions& options, StartupAssets& assets,
                                  std::string& error) {
            const auto overlaysPath = options.dataDir / "terrain" / "overlays.json";
            auto overlays = data::readTileOverlayRules(overlaysPath);
            if (!acceptDataFile(overlaysPath, overlays, "roads and dig stages are not drawn", error)) {
                return false;
            }
            if (overlays.ok()) {
                assets.overlays = overlays.rules;
            }
            return true;
        }

        std::filesystem::path resolveKamDir(const ApplicationOptions& options) {
            if (!options.kamDir.empty()) {
                return options.kamDir;
            }
            const char* fromEnvironment = std::getenv("KR_KAM_REMAKE_DIR");
            return fromEnvironment != nullptr ? std::filesystem::path(fromEnvironment)
                                              : std::filesystem::path();
        }

        std::optional<StartupAssets> loadStartupAssets(const ApplicationOptions& options,
                                                       std::string& error) {
            const std::filesystem::path kamDir = resolveKamDir(options);
            if (kamDir.empty()) {
                error = "no KaM Remake directory: pass --kam-dir <path> or set KR_KAM_REMAKE_DIR";
                return std::nullopt;
            }
            auto simData = loadSimData(options.dataDir, kamDir);
            if (!simData.ok()) {
                error = std::move(simData.error);
                return std::nullopt;
            }
            for (const std::string& warning : simData.warnings) {
                std::fprintf(stderr, "warning: unit.dat: %s\n", warning.c_str());
            }
            auto importData = loadImportData(options.dataDir, kamDir, *simData.data);
            if (!importData.ok()) {
                error = std::move(importData.error);
                return std::nullopt;
            }
            for (const std::string& warning : importData.warnings) {
                std::fprintf(stderr, "warning: %s\n", warning.c_str());
            }
            auto maskTiles = data::maskImageTiles(importData.data->transitions);
            if (!maskTiles.ok()) {
                error = "terrain_transitions.json: " + std::string(data::toString(maskTiles.error)) + ": " +
                        maskTiles.message;
                return std::nullopt;
            }
            // Reading the .rxx directly is a temporary shortcut ADR-0003 allows until the asset importer
            // exists.
            const std::filesystem::path tilesetPath = kamDir / "data" / "Sprites" / "Tileset.rxx";
            auto tileset = data::readRxx(tilesetPath, data::RxxLayout::Standard);
            if (!tileset.ok()) {
                error = "cannot load '" + tilesetPath.string() +
                        "': " + std::string(data::toString(tileset.error));
                return std::nullopt;
            }
            // Taken before the terrain kinds move into the assets.
            auto baseTiles = simData.data->terrainKinds.baseTiles();
            StartupAssets assets{.sim = std::move(*simData.data),
                                 .baseTiles = std::move(baseTiles),
                                 .importData = std::move(*importData.data),
                                 .maskTiles = std::move(maskTiles.tileIds),
                                 .tileset = std::move(tileset.file.sprites),
                                 .overlays = std::nullopt,
                                 .trees = {},
                                 .houses = {},
                                 .houseDat = {},
                                 .units = {},
                                 .gui = {}};
            loadMapObjectAssets(kamDir, assets);
            loadHouseAssets(kamDir, assets);
            loadUnitSprites(kamDir, assets);
            loadGuiSprites(kamDir, assets);
            if (!loadOptionalGameData(options, assets, error)) {
                return std::nullopt;
            }
            return assets;
        }

        // Map objects, houses and units in one layer (ADR-0007 point 4, ADR-0008 point 5); an archive whose
        // files are missing is empty. Needs the GL context; a failure only leaves all three out, like
        // missing files.
        std::optional<render::WorldSpriteLayer> createWorldSpriteLayer(const StartupAssets& assets) {
            if (assets.trees.empty() && assets.houses.empty() && assets.units.empty()) {
                return std::nullopt;
            }
            const std::array<std::span<const data::RxxSprite>, render::kWorldArchiveCount> archives{
                assets.trees, assets.houses, assets.units, assets.gui};
            auto sprites = render::SpriteRenderer::create(archives);
            if (!sprites.ok()) {
                std::fprintf(stderr, "warning: %s; map objects, houses and units are not drawn\n",
                             sprites.error.c_str());
                return std::nullopt;
            }
            return render::WorldSpriteLayer(
                std::move(*sprites.renderer),
                {render::spriteGeometry(assets.trees), render::spriteGeometry(assets.houses),
                 render::spriteGeometry(assets.units), render::spriteGeometry(assets.gui)},
                assets.sim.mapElements, assets.houseDat, assets.sim.houseTypes);
        }

        // player_colors.json's colours, for a world without a mission to set them; black past its list.
        std::array<data::Rgb8, kMaxPlayers> defaultPlayerColors(const StartupAssets& assets) {
            std::array<data::Rgb8, kMaxPlayers> colors{};
            const std::vector<data::Rgb8>& defaults = assets.importData.playerColors;
            std::copy_n(defaults.begin(), std::min(defaults.size(), kMaxPlayers), colors.begin());
            return colors;
        }

        OriginalMapResult loadMapWithMission(const std::filesystem::path& mapPath,
                                             const StartupAssets& assets, std::string& missionNote) {
            const MissionTerrainRules rules = makeMissionRules(assets.sim, assets.importData);
            return loadMapFile(mapPath, assets.importData.transitions, &rules, missionNote);
        }

        // The world the game starts on: the --map file with its saved look and its mission, or a generated
        // one without.
        std::optional<OriginalMap> loadStartingMap(const ApplicationOptions& options,
                                                   const StartupAssets& assets, std::string& error) {
            if (options.mapPath.empty()) {
                return OriginalMap{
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
            OriginalMapResult loaded = loadMapWithMission(options.mapPath, assets, missionNote);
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
                const MissionTerrainStats& stats = loaded.mission;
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
        // error names the file and the JSON path, as loadScenario() reports it.
        std::optional<Scenario> loadStartingScenario(const ApplicationOptions& options,
                                                     const StartupAssets& assets, std::string& error) {
            const std::filesystem::path palettePath = options.dataDir / "scenarios" / "palette.json";
            const data::ScenarioPaletteResult palette = data::readScenarioPalette(palettePath);
            if (!palette.ok()) {
                error = palette.error.toString();
                return std::nullopt;
            }
            ScenarioLoadResult loaded = loadScenario(options.scenarioPath, assets.sim, assets.importData,
                                                     palette.palette, options.matchSeed);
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
            for (std::size_t hand = 0; hand < kMaxPlayers; ++hand) {
                if (isHuman(hand)) {
                    first = static_cast<std::uint8_t>(hand);
                    break;
                }
            }
            if (requested && *requested < kMaxPlayers && isHuman(*requested)) {
                return *requested;
            }
            if (requested) {
                std::fprintf(stderr, "warning: --hand %u is not controlled by a human; using hand %u\n",
                             static_cast<unsigned>(*requested), static_cast<unsigned>(first));
            }
            return first;
        }

        // Where the world goes in a framebuffer: the map view right of the 224 px panel. Without UI the world
        // has the whole window.
        MapRect makeMapRect(platform::FramebufferSize framebuffer, bool hasUi) {
            return hasUi ? mapRect(framebuffer, kPanelWidth) : mapRect(framebuffer);
        }

        class Application {
        public:
            Application(platform::Window window, const ApplicationOptions& options, GameSession session,
                        std::optional<GameUi> ui, const GameInput::Options& inputOptions,
                        const std::string& scenarioDescription)
                : m_window(std::move(window)), m_options(options), m_title(baseTitle(scenarioDescription)),
                  m_session(std::move(session)), m_ui(std::move(ui)),
                  m_map(makeMapRect(m_window.framebufferSize(), m_ui.has_value())),
                  m_input(m_session.world().terrainView(), m_map, inputOptions) {}

            int run() {
                std::int64_t previousNs = m_clock.nowNs();
                std::int64_t frames = 0;
                while (!m_window.shouldClose()) {
                    phaseWindow();
                    const FrameContext frame = beginFrame(previousNs);
                    phaseInput(frame);
                    phaseSimulation(frame);
                    phaseStatus(frame);
                    phaseEvents();
                    phaseCursor(frame);
                    phaseRender();

                    ++frames;
                    m_title.onFrame(m_window, frame.nowNs, m_session.world().tickCount(),
                                    editStatus(m_input, m_session.world().terrainView()));
                    if (m_options.maxFrames && frames >= *m_options.maxFrames) {
                        break;
                    }
                }
                return 0;
            }

        private:
            // What one frame reads from the clock and the window; valid for that frame only.
            struct FrameContext {
                std::int64_t nowNs;
                std::int64_t elapsedNs;
                const platform::Input* input;
                ScreenPointer screen;
            };

            // First: the layout and the input state below are those after the events of this frame.
            void phaseWindow() {
                m_window.pollEvents();
                updateLayout();
            }

            // Right after polling, so the elapsed time covers the whole previous frame.
            FrameContext beginFrame(std::int64_t& previousNs) {
                const std::int64_t nowNs = m_clock.nowNs();
                const std::int64_t elapsedNs = nowNs - previousNs;
                previousNs = nowNs;
                // Edge panning follows the OS pointer on the screen, which input.pointer() does not
                // report once it left the window.
                return {nowNs, elapsedNs, &m_window.input(),
                        ScreenPointer{m_window.screenPointer(), m_window.screenBounds()}};
            }

            // Before the ticks: the speed keys set the multiplier the ticks use, and the commands the
            // input issues are queued into them.
            void phaseInput(const FrameContext& frame) {
                const platform::Input& input = *frame.input;
                // Esc leaves an open build tab instead (GameInput::updateBuild).
                if (input.wasPressed(platform::Key::Escape) && !m_input.buildOpen()) {
                    m_window.requestClose();
                }
                m_input.update(input, static_cast<float>(frame.elapsedNs) * 1.0e-9F,
                               m_session.world().terrainView(), m_map, m_session,
                               m_ui ? &m_ui->panel() : nullptr, frame.screen);
                // Only the game clock is scaled; the camera above keeps real time.
                for (const platform::Key key :
                     {platform::Key::F5, platform::Key::F6, platform::Key::F7, platform::Key::F8}) {
                    if (input.wasPressed(key)) {
                        m_speed = nextSpeed(m_speed, key);
                    }
                }
            }

            // After the input, which set the speed and the pending command; the events below come from here.
            void phaseSimulation(const FrameContext& frame) {
                const auto queueEdit = [this](sim::World& world) {
                    if (const auto command = m_input.commandForTick()) {
                        world.enqueue(*command);
                    }
                };
                if (m_session.advance(frame.elapsedNs, m_speed, queueEdit)) {
                    m_input.onTerrainHeightChanged(m_session.world().terrainView());
                }
            }

            // After the ticks: it shows the verdict and the tick count they produced.
            void phaseStatus(const FrameContext& frame) {
                if (!m_verdictTitled && !m_session.expectVerdict().empty()) {
                    m_title.setLead(m_session.expectVerdict());
                    m_verdictTitled = true;
                }
                if (m_ui) {
                    m_ui->panel().showSpeed(m_speed, m_session.world().tickCount(), frame.nowNs);
                }
            }

            // After the ticks, whose events it takes; the selection is validated only after the events
            // that may have removed its units.
            void phaseEvents() {
                m_input.onEvents(m_session.world(), m_session.frameEvents());
                m_input.afterTicks(m_session, m_ui ? &m_ui->panel() : nullptr);
                m_input.validateSelection(m_session.world());
            }

            // After the selection and march state are final for this frame.
            void phaseCursor(const FrameContext& frame) {
                m_input.march().syncCursor(m_window, m_ui.has_value());
                m_window.setCursorConfined(cursorConfinement());
                if (m_ui) {
                    m_ui->showCursor(m_window, cursorKind(*frame.input, frame.screen));
                }
            }

            // Last: it draws the state of the phases above, then presents it.
            void phaseRender() {
                render();
                m_window.swapBuffers();
            }

            static std::string baseTitle(const std::string& scenarioDescription) {
                const auto version = core::engineVersion();
                std::string title = std::string(core::engineName()) + " " + std::to_string(version.major) +
                                    "." + std::to_string(version.minor) + "." + std::to_string(version.patch);
                return scenarioDescription.empty() ? title : title + " | " + scenarioDescription;
            }

            // The map view of this frame, from the framebuffer as it is after polling the events.
            void updateLayout() {
                const platform::FramebufferSize framebuffer = m_window.framebufferSize();
                if (framebuffer.width <= 0 || framebuffer.height <= 0) {
                    return; // minimised: keep the map view
                }
                m_map = makeMapRect(framebuffer, m_ui.has_value());
                if (m_ui) {
                    m_ui->panel().relayout(framebuffer.height);
                }
            }

            // The pointer stays in the window for the whole map drag and for a troop direction choice, as in
            // KaM Remake; the drag keeps it one pixel off the border.
            [[nodiscard]] std::optional<int> cursorConfinement() const noexcept {
                if (m_input.camera().dragging) {
                    return kDragConfineInset;
                }
                return m_input.march().active() ? std::optional<int>(0) : std::nullopt;
            }

            // Drag while the middle button moves the map, a scroll arrow at a screen edge (the same test as
            // the panning), Attack over an enemy of the selected group, Info over a unit or house of the
            // local hand, else the arrow.
            [[nodiscard]] CursorKind cursorKind(const platform::Input& input,
                                                const ScreenPointer& screen) const {
                if (m_input.camera().dragging) {
                    return CursorKind::Drag;
                }
                const CursorKind scroll = input.focused()
                                              ? edgeScrollCursor(edgeScroll(screen.position, screen.bounds))
                                              : CursorKind::Default;
                if (scroll != CursorKind::Default) {
                    return scroll;
                }
                if (m_input.overEnemy()) {
                    return CursorKind::Attack;
                }
                return (m_input.overOwnUnit() || m_input.overOwnHouse()) ? CursorKind::Info
                                                                         : CursorKind::Default;
            }

            void render() {
                const platform::FramebufferSize size = m_window.framebufferSize();
                glViewport(0, 0, size.width, size.height);
                glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
                glClear(GL_COLOR_BUFFER_BIT);
                if (size.width > 0 && size.height > 0) {
                    // The hover highlight is an editor aid; the original has none.
                    // The build cursor under the mouse, from the tile the build click uses.
                    std::vector<CursorMark> marks;
                    if (m_input.buildOpen() && m_input.hover()) {
                        const sim::TilePos tile{m_input.hover()->tileX, m_input.hover()->tileY};
                        marks = cursorOverlay(m_session.world(), m_input.localHand(), m_input.buildMode(),
                                              m_input.buildHouse(), tile,
                                              m_input.dragErase() || m_input.planQueued(tile));
                    }
                    m_session.draw(m_map, m_input.camera().terrainCamera(),
                                   m_options.terrainEditor ? m_input.hover() : std::nullopt,
                                   m_input.selection() ? m_input.selection()->group
                                                       : sim::EntityId<sim::Group>{},
                                   marks, m_input.localHand(), m_input.queuedPlans());
                    // After the world, with its own whole-window viewport.
                    if (m_ui) {
                        m_ui->draw({size.width, size.height}, m_input.march().image());
                    }
                }
            }

            platform::Window m_window;
            ApplicationOptions m_options;
            platform::Clock m_clock;
            TitleStats m_title;
            GameSession m_session;
            std::optional<GameUi> m_ui; // empty: a UI file is missing, the world has the whole window
            MapRect m_map;              // the map view, set every frame
            GameInput m_input;
            int m_speed =
                kNormalSpeed; // game speed multiplier, x1 at every start; the speed indicator reads it
            bool m_verdictTitled = false; // the scenario's expectation verdict is in the title
        };

    }

    MapPathResult resolveMapPath(const std::filesystem::path& path) {
        namespace fs = std::filesystem;
        std::error_code ec;
        if (!fs::is_directory(path, ec)) {
            return {path, {}};
        }
        // A trailing separator leaves the last path element empty, and "." or ".." have no usable name.
        fs::path named = fs::absolute(path, ec).lexically_normal();
        if (!named.has_filename()) {
            named = named.parent_path();
        }
        // Built as a path, not through a narrow string: the directory name may not fit the active code page.
        fs::path stem = named.filename();
        stem += ".map";
        const fs::path sameName = path / stem;
        if (fs::is_regular_file(sameName, ec)) {
            return {sameName, {}};
        }
        // Error text must never throw: path::string() can throw on a name outside the code page.
        const auto text = [](const fs::path& p) {
            try {
                const std::u8string utf8 = p.u8string();
                return std::string(utf8.begin(), utf8.end());
            } catch (const std::exception&) {
                return std::string("<unprintable path>");
            }
        };
        std::vector<fs::path> maps;
        for (fs::directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code entryEc;
            if (it->is_regular_file(entryEc) && !entryEc && hasMapExtension(it->path())) {
                maps.push_back(it->path());
            }
        }
        if (ec) {
            return {{}, "cannot read map directory '" + text(path) + "': " + ec.message()};
        }
        if (maps.size() == 1) {
            return {maps.front(), {}};
        }
        if (maps.empty()) {
            return {{}, "map directory '" + text(path) + "' has no .map file"};
        }
        std::sort(maps.begin(), maps.end());
        std::string error = "map directory '" + text(path) + "' has no " + text(sameName.filename()) +
                            " and holds several .map files, name one of them:";
        for (const fs::path& map : maps) {
            error += " " + text(map.filename());
        }
        return {{}, error};
    }

    CommandLineResult parseCommandLine(std::span<const std::string_view> args) {
        CommandLineResult result;
        bool mapSeedGiven = false;
        bool mapSizeGiven = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string_view arg = args[i];
            const bool hasValue = i + 1 < args.size();
            if (arg == "--frames") {
                const auto frames = hasValue ? parsePositive(args[++i]) : std::nullopt;
                if (!frames) {
                    result.error = "--frames needs a positive frame count";
                    if (hasValue) {
                        result.error += ", got '" + std::string(args[i]) + "'";
                    }
                    return result;
                }
                result.options.maxFrames = frames;
                continue;
            }
            if (arg == "--seed" || arg == "--map-seed") {
                const auto seed = hasValue ? parseUnsigned(args[++i]) : std::nullopt;
                if (!seed) {
                    result.error = std::string(arg) + " needs a non-negative integer";
                    if (hasValue) {
                        result.error += ", got '" + std::string(args[i]) + "'";
                    }
                    return result;
                }
                if (arg == "--seed") {
                    result.options.matchSeed = *seed;
                } else {
                    result.options.mapSeed = *seed;
                    mapSeedGiven = true;
                }
                continue;
            }
            if (arg == "--map-size") {
                if (!hasValue ||
                    !parseMapSize(args[++i], result.options.mapWidth, result.options.mapHeight)) {
                    result.error = "--map-size needs N or WxH with each edge in " +
                                   std::to_string(kMinMapEdge) + ".." + std::to_string(kMaxMapEdge);
                    if (hasValue) {
                        result.error += ", got '" + std::string(args[i]) + "'";
                    }
                    return result;
                }
                mapSizeGiven = true;
                continue;
            }
            if (arg == "--map") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--map needs the path of a .map file or of a map directory";
                    return result;
                }
                const MapPathResult resolved = resolveMapPath(std::filesystem::path(args[++i]));
                if (!resolved.ok()) {
                    result.error = "--map: " + resolved.error;
                    return result;
                }
                result.options.mapPath = resolved.path;
                continue;
            }
            if (arg == "--scenario") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--scenario needs the path of a scenario file";
                    return result;
                }
                result.options.scenarioPath = std::filesystem::path(args[++i]);
                continue;
            }
            if (arg == "--kam-dir") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--kam-dir needs the KaM Remake directory";
                    return result;
                }
                result.options.kamDir = std::filesystem::path(args[++i]);
                continue;
            }
            if (arg == "--smooth-units") {
                result.options.smoothUnits = true;
                continue;
            }
            if (arg == "--terrain-editor") {
                result.options.terrainEditor = true;
                continue;
            }
            if (arg == "--lang") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--lang needs a language code of the KaM Remake's locales.txt";
                    return result;
                }
                result.options.language = std::string(args[++i]);
                continue;
            }
            if (arg == "--hand") {
                const auto hand = hasValue ? parseUnsigned(args[++i]) : std::nullopt;
                if (!hand || *hand >= kMaxPlayers) {
                    result.error = "--hand needs a hand number in 0.." + std::to_string(kMaxPlayers - 1);
                    if (hasValue) {
                        result.error += ", got '" + std::string(args[i]) + "'";
                    }
                    return result;
                }
                result.options.hand = static_cast<std::uint8_t>(*hand);
                continue;
            }
            result.error = "unknown argument '" + std::string(arg) + "'";
            return result;
        }
        if (!result.options.scenarioPath.empty()) {
            const char* excluded = !result.options.mapPath.empty() ? "--map"
                                   : mapSeedGiven                  ? "--map-seed"
                                   : mapSizeGiven                  ? "--map-size"
                                   : result.options.terrainEditor  ? "--terrain-editor"
                                                                   : nullptr;
            if (excluded != nullptr) {
                result.error = std::string("--scenario and ") + excluded +
                               " exclude each other: a scenario brings its own world";
            }
        } else if (mapSeedGiven && !result.options.mapPath.empty()) {
            result.error =
                "--map-seed and --map exclude each other: the map seed only shapes a generated map";
        } else if (mapSizeGiven && !result.options.mapPath.empty()) {
            result.error =
                "--map-size and --map exclude each other: the map size only shapes a generated map";
        }
        return result;
    }

    int runApplication(const ApplicationOptions& options) {
        std::string error;
        auto assets = loadStartupAssets(options, error);
        if (!assets) {
            std::fprintf(stderr, "error: %s\n", error.c_str());
            return 1;
        }
        // Either the scenario's world or the map to build one from (--scenario excludes --map).
        std::optional<Scenario> scenario;
        std::optional<OriginalMap> start;
        if (!options.scenarioPath.empty()) {
            scenario = loadStartingScenario(options, *assets, error);
        } else {
            start = loadStartingMap(options, *assets, error);
        }
        if (!scenario && !start) {
            std::fprintf(stderr, "error: %s\n", error.c_str());
            return 1;
        }
        // A scenario has no mission colours of its own: player_colors.json's.
        const std::array<data::Rgb8, kMaxPlayers> playerColors =
            start ? start->playerColors : defaultPlayerColors(*assets);
        auto uiAssets = loadUiAssets(resolveKamDir(options), options.language);
        auto created =
            platform::Window::create(kInitialWidth, kInitialHeight, std::string(core::engineName()));
        if (!created.ok()) {
            std::fprintf(stderr, "error: %s\n", created.error.c_str());
            return 1;
        }
        auto terrainRenderer = render::TerrainRenderer::create(
            assets->tileset,
            render::TerrainStyle(std::move(assets->baseTiles), std::move(assets->importData.transitions),
                                 assets->sim.deposits),
            render::TerrainTileInputs{.maskTiles = assets->maskTiles,
                                      .tiles = assets->importData.tileDefinitions,
                                      .overlays = assets->overlays ? &*assets->overlays : nullptr});
        if (!terrainRenderer.ok()) {
            std::fprintf(stderr, "error: %s\n", terrainRenderer.error.c_str());
            return 1;
        }
        auto sprites = createWorldSpriteLayer(*assets);
        if (sprites) {
            // The two selection flag colours behind the players' (ADR-0010 point 9).
            sprites->setTeamColors(render::withSelectionColors(playerColors));
        }
        std::optional<GameUi> ui;
        if (uiAssets) {
            ui = GameUi::create(std::move(*uiAssets), assets->houses);
        }
        // The scenario's world is built with its seed already (--seed replaced the file's in loadScenario).
        const std::uint64_t matchSeed =
            scenario ? scenario->seed : (options.matchSeed ? *options.matchSeed : drawMatchSeed());
        std::printf("match seed %s (replay with --seed %s)\n", std::to_string(matchSeed).c_str(),
                    std::to_string(matchSeed).c_str());
        std::fflush(stdout);
        sim::World world = scenario ? std::move(scenario->world) : buildWorld(*start, assets->sim, matchSeed);
        std::optional<std::uint8_t> requestedHand = options.hand;
        if (!requestedHand && scenario) {
            requestedHand = scenario->localHand;
        }
        const std::uint8_t localHand = chooseLocalHand(world, requestedHand);
        render::SavedTerrainLook look = scenario ? std::move(scenario->look) : std::move(start->look);
        data::UnitDatFile unitDat = std::move(assets->sim.unitDat);
        data::WareTable wares = std::move(assets->sim.wares);
        const auto buildMenu = buildMenuHouses(assets->sim);
        assets.reset(); // the tileset, the trees and the houses now live on the GPU
        GameSession session(std::move(*terrainRenderer.renderer), std::move(sprites), options,
                            std::move(world), std::move(look), std::move(unitDat));
        session.setPlayerColors(playerColors);
        std::string description;
        if (scenario) {
            description = std::move(scenario->description);
            session.setScenario(std::move(scenario->orders), std::move(scenario->ids),
                                std::move(scenario->expect), std::move(scenario->knownBug));
        }
        const GameInput::Options inputOptions{.localHand = localHand,
                                              .terrainEditor = options.terrainEditor,
                                              .wares = std::move(wares),
                                              .buildMenu = buildMenu};
        Application application(std::move(*created.window), options, std::move(session), std::move(ui),
                                inputOptions, description);
        return application.run();
    }

}
