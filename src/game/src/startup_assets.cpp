#include "startup_assets.hpp"

#include "minimap.hpp"

#include <kr/data/map_elements.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/tile_look_conversion.hpp>
#include <kr/game/data_file_policy.hpp>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace kr::game {

    namespace {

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
            const auto minimapPath = options.dataDir / "ui" / "minimap.json";
            const auto minimap = data::readMinimapSettings(minimapPath);
            if (!acceptDataFile(minimapPath, minimap, "the minimap frame uses its default margin and size",
                                error)) {
                return false;
            }
            if (minimap.ok()) {
                assets.minimapSettings = minimap.settings;
            }
            const auto maturityPath = options.dataDir / "ui" / "maturity.json";
            const auto maturity = data::readMaturity(maturityPath);
            if (!acceptDataFile(maturityPath, maturity, "every game area is greyed out in player mode",
                                error)) {
                return false;
            }
            if (maturity.ok()) {
                assets.maturity = maturity.table;
            }
            return true;
        }

    }

    std::filesystem::path resolveKamDir(const ApplicationOptions& options) {
        if (!options.kamDir.empty()) {
            return options.kamDir;
        }
        const char* fromEnvironment = std::getenv("KR_KAM_REMAKE_DIR");
        if (fromEnvironment != nullptr) {
            return std::filesystem::path(fromEnvironment);
        }
        // The portable package carries the game files it reads next to data/ (tools/package.ps1).
        std::error_code ignored;
        const std::filesystem::path packaged = options.dataDir.parent_path() / "kam";
        return std::filesystem::is_directory(packaged, ignored) ? packaged : std::filesystem::path();
    }

    std::vector<data::RxxSprite> loadHouseSprites(const std::filesystem::path& kamDir) {
        const std::filesystem::path spritesPath = kamDir / "data" / "Sprites" / "Houses_a.rxx";
        auto houses = data::readRxx(spritesPath, data::RxxLayout::Standard);
        if (!houses.ok()) {
            std::fprintf(stderr, "warning: cannot load '%s': %s; houses are not drawn\n",
                         spritesPath.string().c_str(), std::string(data::toString(houses.error)).c_str());
            return {};
        }
        return std::move(houses.file.sprites);
    }

    void attachHouseSprites(StartupAssets& assets, std::vector<data::RxxSprite> houses) {
        if (houses.empty()) {
            return;
        }
        assets.houseDat = assets.sim.houseDat;
        assets.houses = std::move(houses);
    }

    std::optional<StartupAssets> loadStartupAssets(const ApplicationOptions& options, std::string& error,
                                                   const LoadStepCallback& onStep) {
        const auto step = [&onStep, &error](std::string_view caption) {
            if (onStep && !onStep(caption)) {
                error = "loading stopped";
                return false;
            }
            return true;
        };
        const std::filesystem::path kamDir = resolveKamDir(options);
        if (kamDir.empty()) {
            error = "no KaM Remake directory: pass --kam-dir <path> or set KR_KAM_REMAKE_DIR";
            return std::nullopt;
        }
        if (!step("Reading game data ...")) {
            return std::nullopt;
        }
        const std::filesystem::path packDir = options.dataDir / "packs";
        auto simData = content::loadSimData(options.dataDir, packDir);
        if (!simData.ok()) {
            error = std::move(simData.error);
            return std::nullopt;
        }
        for (const std::string& warning : simData.warnings) {
            std::fprintf(stderr, "warning: unit.dat: %s\n", warning.c_str());
        }
        auto importData = content::loadImportData(options.dataDir, packDir, *simData.data);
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
        if (!step("Reading Tileset.rxx ...")) {
            return std::nullopt;
        }
        const std::filesystem::path tilesetPath = kamDir / "data" / "Sprites" / "Tileset.rxx";
        auto tileset = data::readRxx(tilesetPath, data::RxxLayout::Standard);
        if (!tileset.ok()) {
            error =
                "cannot load '" + tilesetPath.string() + "': " + std::string(data::toString(tileset.error));
            return std::nullopt;
        }
        // Taken before the terrain kinds move into the assets.
        auto baseTiles = simData.data->terrainKinds.baseTiles();
        // The minimap's terrain colours; the sprites leave the CPU once the renderer has them.
        MinimapColours colours;
        colours.tiles = meanTileColors(tileset.file.sprites);
        colours.kinds = kindColors(baseTiles, colours.tiles);
        colours.maskCoverage = maskCoverage(tileset.file.sprites, maskTiles.tileIds);
        std::vector<std::uint8_t> kindWater;
        for (const data::TerrainKindInfo& kind : simData.data->terrainKinds.kinds) {
            kindWater.push_back(kind.water ? 1 : 0);
        }
        StartupAssets assets{.sim = std::move(*simData.data),
                             .baseTiles = std::move(baseTiles),
                             .importData = std::move(*importData.data),
                             .maskTiles = std::move(maskTiles.tileIds),
                             .tileset = std::move(tileset.file.sprites),
                             .minimapColours = std::move(colours),
                             .kindWater = std::move(kindWater),
                             .overlays = std::nullopt,
                             .trees = {},
                             .houses = {},
                             .houseDat = {},
                             .units = {},
                             .gui = {},
                             .minimapSettings = {},
                             .maturity = {}};
        if (!step("Reading Trees_a.rxx ...")) {
            return std::nullopt;
        }
        loadMapObjectAssets(kamDir, assets);
        if (!step("Reading Units_a.rxx ...")) {
            return std::nullopt;
        }
        loadUnitSprites(kamDir, assets);
        if (!step("Reading GUI_a.rxx ...")) {
            return std::nullopt;
        }
        loadGuiSprites(kamDir, assets);
        if (!loadOptionalGameData(options, assets, error)) {
            return std::nullopt;
        }
        return assets;
    }

}
