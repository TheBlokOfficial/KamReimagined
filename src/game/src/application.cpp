#include "game_input.hpp"
#include "game_session.hpp"
#include "game_ui.hpp"
#include "map_view.hpp"

#include <kr/core/version.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/map_file.hpp>
#include <kr/data/map_object_rules.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/player_colors.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look_conversion.hpp>
#include <kr/data/tile_overlays.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/application.hpp>
#include <kr/game/data_file_policy.hpp>
#include <kr/game/original_map.hpp>
#include <kr/game/panel_layout.hpp>
#include <kr/game/terrain_editor.hpp>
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
                         sim::MovementMode movementMode, std::string status) {
                ++m_framesSinceRefresh;
                const std::int64_t spanNs = nowNs - m_refreshStartNs;
                const bool statsDue = spanNs >= kTitleRefreshNs;
                if (!statsDue && status == m_status && movementMode == m_movementMode) {
                    return;
                }
                if (statsDue) {
                    m_fps = (m_framesSinceRefresh * 1'000'000'000 + spanNs / 2) / spanNs;
                    m_tickCount = tickCount;
                    m_framesSinceRefresh = 0;
                    m_refreshStartNs = nowNs;
                }
                m_status = std::move(status);
                m_movementMode = movementMode;
                // The mode is shown so a tester can confirm which rule set a match runs without trusting the
                // command line (deviation #25).
                const char* modeName = movementMode == sim::MovementMode::Alternative ? "alternative"
                                       : movementMode == sim::MovementMode::Flow      ? "flow"
                                       : movementMode == sim::MovementMode::Flow2     ? "flow2"
                                       : movementMode == sim::MovementMode::Standard2 ? "standard2"
                                                                                      : "standard";
                window.setTitle(m_baseTitle + " | " + std::to_string(m_fps) + " FPS | tick " +
                                std::to_string(m_tickCount) + " | movement " + modeName + " | " + m_status);
            }

        private:
            std::string m_baseTitle;
            std::string m_status;
            sim::MovementMode m_movementMode = sim::MovementMode::Standard;
            std::int64_t m_fps = 0;
            std::int64_t m_tickCount = 0;
            std::int64_t m_framesSinceRefresh = 0;
            std::int64_t m_refreshStartNs = 0;
        };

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
            std::vector<data::TerrainBaseTile> baseTiles;
            data::TerrainTransitions transitions;
            // Backing storage of render::TerrainTileInputs, alive until TerrainRenderer::create() returns.
            std::vector<std::uint16_t> maskTiles;
            std::vector<data::TileDefinition> tileDefinitions;
            std::vector<data::RxxSprite> tileset;
            // Road and dig stage pictures; none = overlays are not drawn.
            std::optional<data::TileOverlayRules> overlays;
            // Map object sprites and definitions; empty trees = objects are not drawn.
            std::vector<data::RxxSprite> trees;
            render::MapElementTable mapElements{};
            bool mapElementsLoaded = false;
            // House sprites and animations; empty houses = houses are not drawn.
            std::vector<data::RxxSprite> houses;
            data::HouseDatFile houseDat;
            // Unit and group flag sprites; empty = units are not drawn.
            std::vector<data::RxxSprite> units;
            // Rules a --map's mission needs besides the above; without object rules or map elements the
            // mission is left out.
            data::TerrainKindTable terrainKinds;
            std::optional<data::MapObjectRuleTable> objectRules;
            // Empty = missions place no houses; no colours = all black until the mission sets them.
            data::HouseTypeTable houseTypes;
            std::vector<data::Rgb8> playerColors;
            std::optional<data::Palette> palette; // pal0.bbm for SET_MAP_COLOR
            // units.json and unit.dat with its stat patches; without either, missions place no units.
            data::UnitTypeTable unitTypes;
            data::UnitDatFile unitDat;
            std::optional<sim::UnitDefinitions> unitDefinitions;
        };

        // Trees_a.rxx is Trees.rxx with soft shadows (map-objects-render.md §4). Objects are optional:
        // without their files the game still runs, only without them. mapelem.dat also serves missions.
        void loadMapObjectAssets(const std::filesystem::path& kamDir, StartupAssets& assets) {
            const std::filesystem::path treesPath = kamDir / "data" / "Sprites" / "Trees_a.rxx";
            const std::filesystem::path elementsPath = kamDir / "data" / "defines" / "mapelem.dat";
            const auto elements = data::readMapElements(elementsPath);
            if (!elements.ok()) {
                std::fprintf(stderr, "warning: cannot load '%s': %s; map objects are not drawn\n",
                             elementsPath.string().c_str(),
                             (elements.message.empty() ? std::string(data::toString(elements.error))
                                                       : elements.message)
                                 .c_str());
                return;
            }
            assets.mapElements = elements.elements;
            assets.mapElementsLoaded = true;
            auto trees = data::readRxx(treesPath, data::RxxLayout::Standard);
            if (!trees.ok()) {
                std::fprintf(stderr, "warning: cannot load '%s': %s; map objects are not drawn\n",
                             treesPath.string().c_str(), std::string(data::toString(trees.error)).c_str());
                return;
            }
            assets.trees = std::move(trees.file.sprites);
        }

        // Houses_a.rxx is Houses.rxx with soft shadows, like the trees. Optional too: without the sprites or
        // houses.dat the houses stay in the world but are not drawn.
        void loadHouseAssets(const std::filesystem::path& kamDir, StartupAssets& assets) {
            const std::filesystem::path datPath = kamDir / "data" / "defines" / "houses.dat";
            const std::filesystem::path spritesPath = kamDir / "data" / "Sprites" / "Houses_a.rxx";
            auto dat = data::readHouseDat(datPath);
            if (!dat.ok()) {
                std::fprintf(
                    stderr, "warning: cannot load '%s': %s; houses are not drawn\n", datPath.string().c_str(),
                    (dat.message.empty() ? std::string(data::toString(dat.error)) : dat.message).c_str());
                return;
            }
            auto houses = data::readRxx(spritesPath, data::RxxLayout::Standard);
            if (!houses.ok()) {
                std::fprintf(stderr, "warning: cannot load '%s': %s; houses are not drawn\n",
                             spritesPath.string().c_str(), std::string(data::toString(houses.error)).c_str());
                return;
            }
            assets.houseDat = std::move(dat.file);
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

        // Our own data files the game can run without: their absence only leaves roads or missions out. A
        // file that is there but broken stops the game.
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
            const auto objectRulesPath = options.dataDir / "objects" / "map_objects.json";
            auto objectRules = data::readMapObjectRules(objectRulesPath);
            if (!acceptDataFile(objectRulesPath, objectRules, "map missions are not loaded", error)) {
                return false;
            }
            if (objectRules.ok()) {
                assets.objectRules = std::move(objectRules.table);
            }
            const auto houseTypesPath = options.dataDir / "houses" / "houses.json";
            auto houseTypes = data::readHouseTypes(houseTypesPath);
            if (!acceptDataFile(houseTypesPath, houseTypes, "missions place no houses", error)) {
                return false;
            }
            if (houseTypes.ok()) {
                assets.houseTypes = std::move(houseTypes.table);
            }
            const auto playerColorsPath = options.dataDir / "players" / "player_colors.json";
            auto playerColors = data::readPlayerColors(playerColorsPath);
            if (!acceptDataFile(playerColorsPath, playerColors, "players have no default colours", error)) {
                return false;
            }
            if (playerColors.ok()) {
                assets.playerColors = std::move(playerColors.colors);
            }
            return true;
        }

        // Unit types (our units.json) and their stats and animations (KaM Remake unit.dat, patched as the
        // Remake patches it). Optional: without them missions place no units. Broken units.json or
        // movement.json stop the game; false means `error` is set.
        bool loadUnitData(const ApplicationOptions& options, const std::filesystem::path& kamDir,
                          StartupAssets& assets, std::string& error) {
            // Read first so a broken movement.json is caught even when units cannot be loaded anyway.
            // Absent: the units are placed but cannot walk.
            data::MovementRules rules;
            const auto movementPath = options.dataDir / "units" / "movement.json";
            const auto movement = data::readMovementRules(movementPath);
            if (!acceptDataFile(movementPath, movement, "units do not walk", error)) {
                return false;
            }
            if (movement.ok()) {
                rules = movement.rules;
            }
            const auto typesPath = options.dataDir / "units" / "units.json";
            auto types = data::readUnitTypes(typesPath);
            if (!acceptDataFile(typesPath, types, "missions place no units", error)) {
                return false;
            }
            if (!types.ok()) {
                return true;
            }
            const std::filesystem::path datPath = kamDir / "data" / "defines" / "unit.dat";
            auto dat = data::readUnitDat(datPath);
            if (!dat.ok()) {
                std::fprintf(
                    stderr, "warning: cannot load '%s': %s; missions place no units\n",
                    datPath.string().c_str(),
                    (dat.message.empty() ? std::string(data::toString(dat.error)) : dat.message).c_str());
                return true;
            }
            for (const std::string& warning : data::applyStatPatches(types.table, dat.file)) {
                std::fprintf(stderr, "warning: unit.dat: %s\n", warning.c_str());
            }
            assets.unitTypes = std::move(types.table);
            assets.unitDat = std::move(dat.file);
            assets.unitDefinitions = sim::makeUnitDefinitions(assets.unitTypes, assets.unitDat, rules.speed);
            assets.unitDefinitions->animal = rules.animal;
            assets.unitDefinitions->pathCost = rules.pathCost;
            assets.unitDefinitions->walk = rules.walk;
            assets.unitDefinitions->group = rules.group;
            assets.unitDefinitions->interaction = rules.interaction;
            assets.unitDefinitions->outOfTheWay = rules.outOfTheWay;
            assets.unitDefinitions->jam = rules.jam;
            assets.unitDefinitions->alternative = rules.alternative;
            assets.unitDefinitions->flow = rules.flow;
            const auto combatPath = options.dataDir / "units" / "combat.json";
            const auto combat = data::readCombatRules(combatPath, assets.unitTypes);
            if (!acceptDataFile(combatPath, combat, "hit points do not regenerate", error)) {
                return false;
            }
            if (combat.ok()) {
                assets.unitDefinitions->combat = combat.rules;
                // Needs houses.dat, which is optional like the other KaM assets, so a failure only warns.
                auto health = data::houseMaxHealthTable(assets.houseTypes, assets.houseDat,
                                                        combat.rules.houseAttack.healthPerResource);
                if (health.ok()) {
                    assets.unitDefinitions->houseMaxHealth = std::move(health.maxHealth);
                } else {
                    std::fprintf(stderr, "warning: %s; houses are never destroyed\n", health.error.c_str());
                }
            }
            return true;
        }

        void loadPalette(const std::filesystem::path& kamDir, StartupAssets& assets) {
            const std::filesystem::path path = kamDir / "data" / "gfx" / "pal0.bbm";
            auto palette = data::readPalette(path);
            if (palette.ok()) {
                assets.palette = palette.colors;
            } else {
                std::fprintf(
                    stderr, "warning: cannot load '%s': %s; SET_MAP_COLOR is ignored\n",
                    path.string().c_str(),
                    (palette.message.empty() ? std::string(data::toString(palette.error)) : palette.message)
                        .c_str());
            }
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
            const auto terrainKinds =
                data::readTerrainKinds(options.dataDir / "terrain" / "terrain_kinds.json");
            if (!terrainKinds.ok()) {
                error = terrainKinds.error.toString();
                return std::nullopt;
            }
            auto transitions = data::readTerrainTransitions(
                options.dataDir / "terrain" / "terrain_transitions.json", terrainKinds.table);
            if (!transitions.ok()) {
                error = transitions.error.toString();
                return std::nullopt;
            }
            auto maskTiles = data::maskImageTiles(transitions.transitions);
            if (!maskTiles.ok()) {
                error = "terrain_transitions.json: " + std::string(data::toString(maskTiles.error)) + ": " +
                        maskTiles.message;
                return std::nullopt;
            }
            auto tileDefinitions =
                data::readKamTiles(kamDir / "data" / "defines" / "tiles.json", terrainKinds.table);
            if (!tileDefinitions.ok()) {
                error = tileDefinitions.error.toString();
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
            StartupAssets assets{.baseTiles = terrainKinds.table.baseTiles(),
                                 .transitions = std::move(transitions.transitions),
                                 .maskTiles = std::move(maskTiles.tileIds),
                                 .tileDefinitions = std::move(tileDefinitions.tiles),
                                 .tileset = std::move(tileset.file.sprites),
                                 .overlays = std::nullopt,
                                 .trees = {},
                                 .mapElements = {},
                                 .mapElementsLoaded = false,
                                 .houses = {},
                                 .houseDat = {},
                                 .units = {},
                                 .terrainKinds = terrainKinds.table,
                                 .objectRules = std::nullopt,
                                 .houseTypes = {},
                                 .playerColors = {},
                                 .palette = std::nullopt,
                                 .unitTypes = {},
                                 .unitDat = {},
                                 .unitDefinitions = std::nullopt};
            loadMapObjectAssets(kamDir, assets);
            loadHouseAssets(kamDir, assets);
            loadUnitSprites(kamDir, assets);
            if (!loadOptionalGameData(options, assets, error) ||
                !loadUnitData(options, kamDir, assets, error)) {
                return std::nullopt;
            }
            loadPalette(kamDir, assets);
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
                assets.trees, assets.houses, assets.units};
            auto sprites = render::SpriteRenderer::create(archives);
            if (!sprites.ok()) {
                std::fprintf(stderr, "warning: %s; map objects, houses and units are not drawn\n",
                             sprites.error.c_str());
                return std::nullopt;
            }
            return render::WorldSpriteLayer(std::move(*sprites.renderer),
                                            {render::spriteGeometry(assets.trees),
                                             render::spriteGeometry(assets.houses),
                                             render::spriteGeometry(assets.units)},
                                            assets.mapElements, assets.houseDat, assets.houseTypes);
        }

        // player_colors.json's colours, for a world without a mission to set them; black past its list.
        std::array<data::Rgb8, kMaxPlayers> defaultPlayerColors(const StartupAssets& assets) {
            std::array<data::Rgb8, kMaxPlayers> colors{};
            std::copy_n(assets.playerColors.begin(), std::min(assets.playerColors.size(), kMaxPlayers),
                        colors.begin());
            return colors;
        }

        OriginalMapResult loadMapWithMission(const std::filesystem::path& mapPath,
                                             const StartupAssets& assets, std::string& missionNote) {
            if (!assets.objectRules || !assets.mapElementsLoaded) {
                return loadMapFile(mapPath, assets.transitions, nullptr, missionNote);
            }
            const MissionTerrainRules rules{*assets.objectRules,
                                            assets.terrainKinds,
                                            assets.tileDefinitions,
                                            assets.mapElements,
                                            assets.houseTypes,
                                            assets.playerColors,
                                            assets.palette ? &*assets.palette : nullptr,
                                            assets.unitDefinitions ? &*assets.unitDefinitions : nullptr};
            return loadMapFile(mapPath, assets.transitions, &rules, missionNote);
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

        // The match seed is an input of the match like the map, not simulation state, so it may come from the
        // platform's entropy; the simulation only ever sees the number (ADR-0002 point 5).
        std::uint64_t drawMatchSeed() {
            std::random_device device;
            const std::uint64_t high = device();
            return (high << 32U) | device();
        }

        // Houses first, then units and groups in mission order (ADR-0008 point 4). The mission import
        // already checked every place, so anything that does not go in is a bug.
        // Takes the map's terrain.
        sim::World buildWorld(OriginalMap& map, const StartupAssets& assets, std::uint64_t matchSeed,
                              sim::MovementMode movementMode) {
            sim::PassabilityRules passabilityRules;
            if (assets.mapElementsLoaded) {
                passabilityRules = sim::PassabilityRules(assets.terrainKinds, assets.mapElements);
            }
            sim::World world(std::move(map.terrain), matchSeed, assets.houseTypes,
                             assets.unitDefinitions.value_or(sim::UnitDefinitions{}),
                             std::move(passabilityRules), movementMode);
            const PopulateFailures failures = populateWorld(world, map);
            if (failures != PopulateFailures{}) {
                std::fprintf(stderr,
                             "warning: %zu houses, %zu units and %zu groups were not inserted, %zu group "
                             "orders not given\n",
                             failures.houses, failures.units, failures.groups, failures.groupOrders);
            }
            return world;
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
                        std::optional<GameUi> ui, const GameInput::Options& inputOptions)
                : m_window(std::move(window)), m_options(options), m_title(baseTitle()),
                  m_session(std::move(session)), m_ui(std::move(ui)),
                  m_map(makeMapRect(m_window.framebufferSize(), m_ui.has_value())),
                  m_input(m_session.world().terrainView(), m_map, inputOptions) {}

            int run() {
                std::int64_t previousNs = m_clock.nowNs();
                std::int64_t frames = 0;
                while (!m_window.shouldClose()) {
                    m_window.pollEvents();
                    updateLayout();

                    const std::int64_t nowNs = m_clock.nowNs();
                    const std::int64_t elapsedNs = nowNs - previousNs;
                    previousNs = nowNs;

                    const platform::Input& input = m_window.input();
                    if (input.wasPressed(platform::Key::Escape)) {
                        m_window.requestClose();
                    }
                    // Edge panning follows the OS pointer on the screen, which input.pointer() does not
                    // report once it left the window.
                    const ScreenPointer screen{m_window.screenPointer(), m_window.screenBounds()};
                    m_input.update(input, static_cast<float>(elapsedNs) * 1.0e-9F,
                                   m_session.world().terrainView(), m_map, m_session,
                                   m_ui ? &m_ui->panel() : nullptr, screen);
                    if (m_session.advance(elapsedNs, [this] { return m_input.commandForTick(); })) {
                        m_input.onTerrainHeightChanged(m_session.world().terrainView());
                    }
                    m_input.onEvents(m_session.world(), m_session.frameEvents());
                    m_input.validateSelection(m_session.world());
                    m_input.march().syncCursor(m_window, m_ui.has_value());
                    m_window.setCursorConfined(cursorConfinement());
                    if (m_ui) {
                        m_ui->showCursor(m_window, cursorKind(input, screen));
                    }

                    render();
                    m_window.swapBuffers();

                    ++frames;
                    m_title.onFrame(m_window, nowNs, m_session.world().tickCount(),
                                    m_session.world().movementMode(),
                                    editStatus(m_input, m_session.world().terrainView()));
                    if (m_options.maxFrames && frames >= *m_options.maxFrames) {
                        break;
                    }
                }
                return 0;
            }

        private:
            static std::string baseTitle() {
                const auto version = core::engineVersion();
                return std::string(core::engineName()) + " " + std::to_string(version.major) + "." +
                       std::to_string(version.minor) + "." + std::to_string(version.patch);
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
            // the panning), Attack over an enemy of the selected group, Info over a unit of the local hand,
            // else the arrow.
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
                return m_input.overOwnUnit() ? CursorKind::Info : CursorKind::Default;
            }

            void render() {
                const platform::FramebufferSize size = m_window.framebufferSize();
                glViewport(0, 0, size.width, size.height);
                glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
                glClear(GL_COLOR_BUFFER_BIT);
                if (size.width > 0 && size.height > 0) {
                    // The hover highlight is an editor aid; the original has none.
                    m_session.draw(m_map, m_input.camera().terrainCamera(),
                                   m_options.terrainEditor ? m_input.hover() : std::nullopt,
                                   m_input.selection() ? m_input.selection()->group
                                                       : sim::EntityId<sim::Group>{});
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
            if (arg == "--movement-mode") {
                const std::string_view mode = hasValue ? args[++i] : std::string_view{};
                if (mode == "standard") {
                    result.options.movementMode = sim::MovementMode::Standard;
                } else if (mode == "alternative") {
                    result.options.movementMode = sim::MovementMode::Alternative;
                } else if (mode == "flow") {
                    result.options.movementMode = sim::MovementMode::Flow;
                } else if (mode == "flow2") {
                    result.options.movementMode = sim::MovementMode::Flow2;
                } else if (mode == "standard2") {
                    result.options.movementMode = sim::MovementMode::Standard2;
                } else {
                    result.error = "--movement-mode needs standard, alternative, flow, flow2 or standard2";
                    if (hasValue) {
                        result.error += ", got '" + std::string(args[i]) + "'";
                    }
                    return result;
                }
                continue;
            }
            result.error = "unknown argument '" + std::string(arg) + "'";
            return result;
        }
        if (mapSeedGiven && !result.options.mapPath.empty()) {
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
        auto start = loadStartingMap(options, *assets, error);
        if (!start) {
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
        auto terrainRenderer = render::TerrainRenderer::create(
            assets->tileset,
            render::TerrainStyle(std::move(assets->baseTiles), std::move(assets->transitions)),
            render::TerrainTileInputs{.maskTiles = assets->maskTiles,
                                      .tiles = assets->tileDefinitions,
                                      .overlays = assets->overlays ? &*assets->overlays : nullptr});
        if (!terrainRenderer.ok()) {
            std::fprintf(stderr, "error: %s\n", terrainRenderer.error.c_str());
            return 1;
        }
        auto sprites = createWorldSpriteLayer(*assets);
        if (sprites) {
            // The two selection flag colours behind the players' (ADR-0010 point 9).
            sprites->setTeamColors(render::withSelectionColors(start->playerColors));
        }
        std::optional<GameUi> ui;
        if (uiAssets) {
            ui = GameUi::create(std::move(*uiAssets), assets->houses);
        }
        const std::uint64_t matchSeed = options.matchSeed ? *options.matchSeed : drawMatchSeed();
        std::printf("match seed %s (replay with --seed %s)\n", std::to_string(matchSeed).c_str(),
                    std::to_string(matchSeed).c_str());
        std::fflush(stdout);
        sim::World world = buildWorld(*start, *assets, matchSeed, options.movementMode);
        const std::uint8_t localHand = chooseLocalHand(world, options.hand);
        data::UnitDatFile unitDat = std::move(assets->unitDat);
        assets.reset(); // the tileset, the trees and the houses now live on the GPU
        GameSession session(std::move(*terrainRenderer.renderer), std::move(sprites), options,
                            std::move(world), std::move(start->look), std::move(unitDat));
        session.setPlayerColors(start->playerColors);
        const GameInput::Options inputOptions{.localHand = localHand, .terrainEditor = options.terrainEditor};
        Application application(std::move(*created.window), options, std::move(session), std::move(ui),
                                inputOptions);
        return application.run();
    }

}
