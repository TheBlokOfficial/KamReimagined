#pragma once

#include "minimap.hpp"

#include <kr/content/map_preview.hpp>
#include <kr/content/world_assembly.hpp>
#include <kr/core/logger.hpp>
#include <kr/data/color.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/maturity.hpp>
#include <kr/data/minimap_settings.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/tile_overlays.hpp>
#include <kr/game/application.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kr::game {

    // Game files loaded before the window opens, so a bad installation fails fast with a clear message.
    struct StartupAssets {
        // What the simulation needs; required, so the game does not start without it.
        content::SimData sim;
        std::vector<data::TerrainBaseTile> baseTiles;
        // The map import's data: terrain transitions, tile definitions, mission rules, player colours.
        content::ImportData importData;
        // Backing storage of render::TerrainTileInputs, alive until TerrainRenderer::create() returns.
        std::vector<std::uint16_t> maskTiles;
        std::vector<data::RxxSprite> tileset;
        // The minimap's colour tables (tile and kind means, mask coverage), taken before `tileset` leaves
        // the CPU.
        MinimapColours minimapColours;
        // Per terrain kind, non-zero for water: the minimap's light lifts water.
        std::vector<std::uint8_t> kindWater;
        // What the menu's map preview needs to read a mission script, with the tileset's mean colours.
        content::MapPreviewRules mapPreviewRules;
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
        // Minimap road and animal colours; the defaults without assets_src/ui/minimap.json.
        data::MinimapSettings minimapSettings;
        // Maturity of the game's areas; all in progress without assets_src/ui/maturity.json.
        data::MaturityTable maturity;
    };

    // Told the caption of each step as it begins ("Reading tileset sprites ..."), for the loading page; false
    // stops the loading (the window was closed).
    using LoadStepCallback = std::function<bool(std::string_view caption)>;

    // Loads every game file the start needs but the house sprites (loadHouseSprites, which the UI atlas
    // needs first); nullopt with `error` filled when a required one fails or `onStep` stopped it.
    [[nodiscard]] std::optional<StartupAssets> loadStartupAssets(const ApplicationOptions& options,
                                                                 std::string& error, core::Logger& log,
                                                                 const LoadStepCallback& onStep = {});

    // `<packDir>/sprites/houses.krpk`, from Houses_a.rxx (Houses.rxx with soft shadows like the trees).
    // Optional: empty (with a warning) when it cannot be read, and the houses stay in the world but are not
    // drawn.
    [[nodiscard]] std::vector<data::RxxSprite> loadHouseSprites(const std::filesystem::path& packDir,
                                                                core::Logger& log);

    // Hands the house sprites to `assets` with the houses.dat they are drawn with; empty sprites leave both
    // out.
    void attachHouseSprites(StartupAssets& assets, std::vector<data::RxxSprite> houses);

}
