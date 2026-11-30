#include "game_ui.hpp"
#include "shell.hpp"
#include "startup_assets.hpp"

#include <kr/core/version.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/application.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>

#include <array>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>

namespace kr::game {

    namespace {

        constexpr int kMinWidth = data::kMinWindowWidth; // the main menu's page size, the smallest window
        constexpr int kMinHeight = data::kMinWindowHeight;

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

    }

    int runApplication(const ApplicationOptions& options) {
        std::string error;
        auto assets = loadStartupAssets(options, error);
        if (!assets) {
            std::fprintf(stderr, "error: %s\n", error.c_str());
            return 1;
        }
        // Read once here: the window opens at the remembered size, and the shell keeps the value.
        data::Settings settings;
        if (shouldPersistSettings(options)) {
            data::JsonError settingsError;
            settings = data::readSettings(options.settingsPath, &settingsError);
            if (!settingsError.empty()) {
                std::fprintf(stderr, "warning: settings file ignored, defaults used: %s\n",
                             settingsError.toString().c_str());
            }
        }
        // An explicit --lang beats the stored language, which beats the default.
        const std::string& language =
            options.languageGiven || settings.language.empty() ? options.language : settings.language;
        auto uiAssets =
            loadUiAssets(resolveKamDir(options), options.dataDir, language, settings.display.loadFullFonts);
        auto created = platform::Window::create(settings.display.windowWidth, settings.display.windowHeight,
                                                std::string(core::engineName()));
        if (!created.ok()) {
            std::fprintf(stderr, "error: %s\n", created.error.c_str());
            return 1;
        }
        created.window->setMinimumSize(kMinWidth, kMinHeight);
        // The UI is shared by the menu and the match; without it there is no menu either.
        std::optional<GameUi> ui;
        if (uiAssets) {
            ui = GameUi::create(std::move(*uiAssets), assets->houses);
        }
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
        // The sprites now live on the GPU; the game data (sim, importData) stays for the whole run.
        assets->tileset = {};
        assets->maskTiles = {};
        assets->overlays.reset();
        assets->baseTiles = {};
        assets->trees = {};
        assets->houses = {};
        assets->units = {};
        assets->gui = {};
        // The shell owns the window, so the renderers built above are destroyed before it.
        Shell shell(options, settings, std::move(*created.window), std::move(*assets), std::move(ui),
                    std::move(*terrainRenderer.renderer), std::move(sprites));
        return shell.run();
    }

}
