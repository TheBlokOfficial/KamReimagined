#pragma once

#include "../game_ui.hpp"
#include "../startup_assets.hpp"

#include <kr/core/logger.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/application.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/run_paths.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>

#include <cstdint>
#include <optional>

namespace kr::game {

    // What the editor borrows from the run; all of it outlives the screen.
    struct EditorContext {
        const StartupAssets& assets;
        const RunPaths& paths; // maps are saved under mapsDir; the folder of settingsPath is the player's
        render::TerrainRenderer& terrain;
        render::WorldSpriteLayer* sprites; // null: objects, houses and units are not drawn
        platform::Window& window;
        platform::Clock& clock;
        core::Logger& log;
        GameUi& ui;
        data::Settings& settings;     // read every frame, so a changed scroll speed applies at once
        std::uint64_t mapSeed;        // picks the variants of computed terrain looks, as in a match
        std::optional<Camera> camera; // where the camera starts, in place of the first start screen
        std::optional<EditorShow> show = std::nullopt; // the state the editor opens in
    };

}
