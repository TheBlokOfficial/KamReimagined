#pragma once

#include <kr/sim/fog.hpp>

#include <cstdint>
#include <vector>

namespace kr::game {

    // What the renderer reads of the local hand's fog (ADR-0029 S2).
    struct FogBuffers {
        // RG8, (width + 1) x (height + 1) vertices row by row: R the visibility level (0 unexplored,
        // render::kFogGreyLevel explored but not visible, 255 visible), G the animation phase (0 until S8).
        std::vector<std::uint8_t> vertices;
        // One byte per tile, y * width + x: non-zero when the tile is visible. WorldDrawFilter::visibleTiles.
        std::vector<std::uint8_t> visibleTiles;
        // One byte per tile, y * width + x: non-zero when the tile is explored (visible or grey).
        std::vector<std::uint8_t> exploredTiles;
    };

    // A vertex takes the lowest level of the up to 4 tiles that touch it, so a vertex is lit only where all
    // its tiles are visible and the unexplored ring around them is one tile of soft edge. In classic mode
    // `fog` makes visible mean explored, so no tile is ever grey. A `hand` the fog does not track sees
    // everything.
    void buildFogVertices(const sim::FogState& fog, std::uint8_t hand, std::int32_t width,
                          std::int32_t height, FogBuffers& out);

}
