#pragma once

#include <kr/platform/input.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <cstdint>

namespace kr::game {

    inline constexpr float kMinZoom = 1.0F;
    inline constexpr float kMaxZoom = 4.0F;

    // Where the player looks. Presentation state only, so floats are fine here; nothing of it reaches the
    // simulation except through picked integer coordinates.
    struct Camera {
        float centreX = 0.0F; // map point in tile units at the screen centre
        float centreY = 0.0F;
        float zoom = 1.0F;                       // screen pixels per tileset texel, as drawn this frame
        float targetZoom = 1.0F;                 // where the smooth zoom is heading
        bool dragging = false;                   // middle-mouse drag in progress
        platform::PointerPosition dragPointer{}; // pointer position of the last drag step

        [[nodiscard]] render::TerrainCamera terrainCamera() const noexcept {
            return {centreX, centreY, zoom};
        }
    };

    // Screen speed of keyboard panning; divided by the zoom so the picture moves equally fast at every zoom.
    inline constexpr float kPanTilesPerSecond = 24.0F;

    // Zoom change of one wheel notch. A quarter keeps integer zooms reachable by the wheel, so the crisp,
    // pixel-snapped picture is never more than a few notches away.
    inline constexpr float kZoomPerNotch = 0.25F;

    // Rate of the exponential approach to the target zoom, per second (about 95 % of the way in 0.25 s).
    inline constexpr float kZoomApproachPerSecond = 12.0F;

    // Arrows / WASD pan, middle-mouse drag pans, the wheel zooms smoothly around the pointer, keys 1, 2 and 3
    // jump to zoom 1, 2 and 3. The centre stays within the map, so the map never leaves the screen entirely.
    void updateCamera(Camera& camera, const platform::Input& input, float seconds, std::int32_t mapWidth,
                      std::int32_t mapHeight, render::Viewport viewport) noexcept;

}
