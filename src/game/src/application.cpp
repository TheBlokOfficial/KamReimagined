#include "content_scenario_driver.hpp"
#include "game_input.hpp"
#include "game_session.hpp"
#include "game_ui.hpp"
#include "map_view.hpp"
#include "startup_assets.hpp"

#include <kr/content/original_map.hpp>
#include <kr/content/scenario.hpp>
#include <kr/content/world_assembly.hpp>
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
#include <kr/data/saved_terrain_look.hpp>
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
#include <kr/game/panel_layout.hpp>
#include <kr/game/terrain_editor.hpp>
#include <kr/menu/menu.hpp>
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

        constexpr int kInitialWidth = 1024; // the main menu's page size, which is also the smallest window
        constexpr int kInitialHeight = 768;
        constexpr std::int64_t kTitleRefreshNs = 1'000'000'000;
        // While the map is dragged, KaM Remake keeps the pointer one pixel inside the window, "to fix jump
        // viewport when drag-scrolling over the window border".
        constexpr int kDragConfineInset = 1;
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
                assets.sim.mapElements, assets.houseDat, assets.sim.houseTypes, assets.sim.marketLook);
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

        // Where the world goes in a framebuffer: the map view right of the 224 px panel. Without UI the world
        // has the whole window.
        MapRect makeMapRect(platform::FramebufferSize framebuffer, bool hasUi) {
            return hasUi ? mapRect(framebuffer, kPanelWidth) : mapRect(framebuffer);
        }

        class Application {
        public:
            Application(platform::Window& window, const ApplicationOptions& options, GameSession session,
                        std::optional<GameUi> ui, const GameInput::Options& inputOptions,
                        const std::string& scenarioDescription)
                : m_window(window), m_options(options), m_title(baseTitle(scenarioDescription)),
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
                // Esc leaves an open build tab or the join mode instead (GameInput).
                if (input.wasPressed(platform::Key::Escape) && !m_input.buildOpen() && !m_input.joining()) {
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
                if (const auto join = m_input.joinCursor()) {
                    return *join ? CursorKind::JoinYes : CursorKind::JoinNo;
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
                    m_session.draw(
                        m_map, m_input.camera().terrainCamera(),
                        m_options.terrainEditor ? m_input.hover() : std::nullopt,
                        m_input.selection() ? m_input.selection()->group : sim::EntityId<sim::Group>{},
                        m_input.houseSelection(), marks, m_input.localHand(), m_input.queuedPlans());
                    // After the world, with its own whole-window viewport.
                    if (m_ui) {
                        m_ui->draw({size.width, size.height}, m_input.march().image());
                    }
                }
            }

            platform::Window& m_window; // the run's: it must outlive the renderers' GL objects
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

        // The main menu before any match is built. StartMatch only when the player chose Single Player; Quit
        // also stands for a closed window and for the --frames limit.
        menu::MenuRequest runMenu(platform::Window& window, GameUi& ui, const ApplicationOptions& options) {
            menu::Menu menu(ui.assets(), ui.texts());
            std::int64_t frames = 0;
            while (!window.shouldClose()) {
                window.pollEvents();
                const platform::FramebufferSize size = window.framebufferSize();
                const menu::MenuRequest request = menu.update(window.input(), size);
                if (request != menu::MenuRequest::None) {
                    return request;
                }
                glViewport(0, 0, size.width, size.height);
                glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
                glClear(GL_COLOR_BUFFER_BIT);
                if (size.width > 0 && size.height > 0) {
                    ui.drawMenu(menu, {size.width, size.height});
                }
                window.swapBuffers();
                if (options.maxFrames && ++frames >= *options.maxFrames) {
                    break;
                }
            }
            return menu::MenuRequest::Quit;
        }

    }

    int runApplication(const ApplicationOptions& options) {
        std::string error;
        auto assets = loadStartupAssets(options, error);
        if (!assets) {
            std::fprintf(stderr, "error: %s\n", error.c_str());
            return 1;
        }
        auto uiAssets = loadUiAssets(resolveKamDir(options), options.language);
        auto created =
            platform::Window::create(kInitialWidth, kInitialHeight, std::string(core::engineName()));
        if (!created.ok()) {
            std::fprintf(stderr, "error: %s\n", created.error.c_str());
            return 1;
        }
        created.window->setMinimumSize(kInitialWidth, kInitialHeight);
        // The UI is shared by the menu and the match; without it there is no menu either.
        std::optional<GameUi> ui;
        if (uiAssets) {
            ui = GameUi::create(std::move(*uiAssets), assets->houses);
        }
        if (ui && !options.startMatch &&
            runMenu(*created.window, *ui, options) != menu::MenuRequest::StartMatch) {
            return 0;
        }
        // Either the scenario's world or the map to build one from (--scenario excludes --map).
        std::optional<content::Scenario> scenario;
        std::optional<content::OriginalMap> start;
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
        const std::array<data::Rgb8, content::kMaxPlayers> playerColors =
            start ? start->playerColors : defaultPlayerColors(*assets);
        auto terrainRenderer = render::TerrainRenderer::create(
            assets->tileset,
            render::TerrainStyle(std::move(assets->baseTiles), assets->importData.transitions,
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
        // The scenario's world is built with its seed already (--seed replaced the file's in loadScenario).
        const std::uint64_t matchSeed =
            scenario ? scenario->seed : (options.matchSeed ? *options.matchSeed : drawMatchSeed());
        std::printf("match seed %s (replay with --seed %s)\n", std::to_string(matchSeed).c_str(),
                    std::to_string(matchSeed).c_str());
        std::fflush(stdout);
        // Before the world leaves the scenario: the run takes its starting tick from it.
        std::unique_ptr<ContentScenarioDriver> driver;
        if (scenario) {
            driver = std::make_unique<ContentScenarioDriver>(*scenario);
        }
        sim::World world = scenario ? std::move(scenario->world) : buildWorld(*start, assets->sim, matchSeed);
        std::optional<std::uint8_t> requestedHand = options.hand;
        if (!requestedHand && scenario) {
            requestedHand = scenario->localHand;
        }
        const std::uint8_t localHand = chooseLocalHand(world, requestedHand);
        data::SavedTerrainLook look = scenario ? std::move(scenario->look) : std::move(start->look);
        const auto buildMenu = buildMenuHouses(assets->sim);
        // The sprites now live on the GPU; the game data (sim, importData) stays for the whole run.
        assets->tileset = {};
        assets->maskTiles = {};
        assets->overlays.reset();
        assets->baseTiles = {};
        assets->trees = {};
        assets->houses = {};
        assets->units = {};
        assets->gui = {};
        GameSession session(*terrainRenderer.renderer, sprites ? &*sprites : nullptr, options,
                            std::move(world), std::move(look), assets->sim.unitDat);
        session.setPlayerColors(playerColors);
        std::string description;
        if (scenario) {
            description = std::move(scenario->description);
            session.setScenarioDriver(std::move(driver));
        }
        const GameInput::Options inputOptions{.localHand = localHand,
                                              .terrainEditor = options.terrainEditor,
                                              .wares = assets->sim.wares,
                                              .buildMenu = buildMenu};
        Application application(*created.window, options, std::move(session), std::move(ui), inputOptions,
                                description);
        return application.run();
    }

}
