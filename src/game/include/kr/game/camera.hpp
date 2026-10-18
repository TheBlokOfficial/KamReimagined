#pragma once

#include <kr/platform/input.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <cstdint>

namespace kr::game {

    // Where the player looks. A plain struct for now (keyboard panning, fixed zoom steps); the proper camera
    // with mouse scrolling, smooth zoom and picking grows from here.
    struct Camera {
        float centreX = 0.0F; // map point in tile units at the screen centre
        float centreY = 0.0F;
        float zoom = 1.0F; // screen pixels per tileset texel

        [[nodiscard]] render::TerrainCamera terrainCamera() const noexcept {
            return {centreX, centreY, zoom};
        }
    };

    // Screen speed of keyboard panning; divided by the zoom so the picture moves equally fast at every zoom.
    inline constexpr float kPanTilesPerSecond = 24.0F;

    // Arrows / WASD pan, keys 1, 2 and 3 select zoom 1, 2 and 3. The centre stays within the map.
    void updateCamera(Camera& camera, const platform::Input& input, float seconds, std::int32_t mapWidth,
                      std::int32_t mapHeight) noexcept;

}
