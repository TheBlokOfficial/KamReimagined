#pragma once

#include <kr/platform/input.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <cstdint>

namespace kr::game {

    // Zoom levels are whole screen pixels per tileset texel: only those keep the nearest-sampled tiles crisp.
    inline constexpr std::int32_t kMinZoom = 1;
    inline constexpr std::int32_t kMaxZoom = 4;

    // Where the player looks. Presentation state only, so floats are fine here; nothing of it reaches the
    // simulation except through picked integer coordinates.
    struct Camera {
        float centreX = 0.0F; // map point in tile units at the screen centre
        float centreY = 0.0F;
        std::int32_t zoom = 1; // screen pixels per tileset texel, kMinZoom..kMaxZoom
        // Wheel movement not yet worth a whole notch: high-resolution wheels and touchpads report fractions,
        // and they must add up to steps instead of being lost or each zooming a full level.
        float wheelCarry = 0.0F;
        bool dragging = false;                   // middle-mouse drag in progress
        platform::PointerPosition dragPointer{}; // pointer position of the last drag step

        [[nodiscard]] render::TerrainCamera terrainCamera() const noexcept {
            return {centreX, centreY, zoom};
        }
    };

    // Screen speed of keyboard panning; divided by the zoom so the picture moves equally fast at every zoom.
    inline constexpr float kPanTilesPerSecond = 24.0F;

    // Arrows / WASD pan, middle-mouse drag pans. Each wheel notch steps the zoom one level at once, keeping
    // the map point under the pointer in place; keys 1..4 jump to zoom 1..4 around the screen centre. The
    // centre stays within the map, so the map never leaves the screen entirely.
    void updateCamera(Camera& camera, const platform::Input& input, float seconds, std::int32_t mapWidth,
                      std::int32_t mapHeight, render::Viewport viewport) noexcept;

}
