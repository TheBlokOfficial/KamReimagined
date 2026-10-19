#pragma once

#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain.hpp>

#include <cstdint>
#include <optional>

namespace kr::render {

    // Picking works in map texel space scaled by kPickUnitsPerTexel, in integers: a vertex (x, y) of height
    // h sits at (x * 2720, y * 2720 - h * 48). That is exactly the terrain shader's lift of h * 48 / 85
    // texels (terrain_renderer.hpp), so every vertex position is exact and no rounding separates pick and
    // picture.
    inline constexpr std::int64_t kPickUnitsPerTexel = kLiftTexelsPerHeightDen; // 85
    inline constexpr std::int64_t kPickUnitsPerTile = kPickUnitsPerTexel * kTileTexels;
    inline constexpr std::int64_t kPickUnitsPerHeight = kLiftTexelsPerHeightNum; // 48

    struct PickPoint {
        std::int64_t x = 0; // map texels * kPickUnitsPerTexel, y down, heights not applied
        std::int64_t y = 0;

        friend constexpr bool operator==(const PickPoint&, const PickPoint&) = default;
    };

    struct TerrainPick {
        std::int32_t tileX = 0; // tile whose drawn quad covers the point
        std::int32_t tileY = 0;
        std::int32_t vertexX = 0; // the tile corner nearest to the point on screen
        std::int32_t vertexY = 0;

        friend constexpr bool operator==(const TerrainPick&, const TerrainPick&) = default;
    };

    // Where vertex (x, y) of height `height` is drawn, in pick units.
    [[nodiscard]] constexpr PickPoint projectVertex(std::int32_t x, std::int32_t y,
                                                    std::uint8_t height) noexcept {
        return {x * kPickUnitsPerTile, y * kPickUnitsPerTile - height * kPickUnitsPerHeight};
    }

    // The one floating-point step: a continuous screen position (pixel centres are at +0.5) to pick units,
    // the inverse of the terrain shader's `origin + texel * texelScale`.
    [[nodiscard]] PickPoint screenToPickPoint(const TerrainCamera& camera, Viewport viewport,
                                              ScreenPoint screen) noexcept;

    // The tile drawn on top at `point`, or nothing over empty screen. Tiles are drawn row by row from the top
    // of the map and left to right, each as the triangles (0,0)-(1,0)-(1,1) and (0,0)-(1,1)-(0,1), so the
    // answer is the last tile in that order whose triangles contain the point: a hill hides the tiles behind
    // it. Points on a shared edge belong to the tile drawn later.
    [[nodiscard]] std::optional<TerrainPick> pickTerrain(const sim::TerrainView& terrain,
                                                         PickPoint point) noexcept;

    // Screen-position convenience: screenToPickPoint, then pickTerrain.
    [[nodiscard]] std::optional<TerrainPick> pickTerrain(const sim::TerrainView& terrain,
                                                         const TerrainCamera& camera, Viewport viewport,
                                                         ScreenPoint screen) noexcept;

}
