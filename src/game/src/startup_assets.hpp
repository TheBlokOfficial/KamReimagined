#pragma once

#include "minimap.hpp"

#include <kr/content/world_assembly.hpp>
#include <kr/data/color.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/minimap_settings.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/tile_overlays.hpp>
#include <kr/game/application.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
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
        // Minimap margin and minimum size; the defaults without assets_src/ui/minimap.json.
        data::MinimapSettings minimapSettings;
    };

    // --kam-dir, else KR_KAM_REMAKE_DIR; empty when neither is set.
    [[nodiscard]] std::filesystem::path resolveKamDir(const ApplicationOptions& options);

    // Loads every game file the start needs; nullopt with `error` filled when a required one fails.
    [[nodiscard]] std::optional<StartupAssets> loadStartupAssets(const ApplicationOptions& options,
                                                                 std::string& error);

}
