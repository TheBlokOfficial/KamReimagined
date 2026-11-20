#pragma once

#include <kr/data/tile_look.hpp>

#include <cstdint>
#include <vector>

namespace kr::data {

    // Look of a map as saved in its file (ADR-0006, point 2), owned by the presentation side: game loads it
    // with the map and hands it to render. Empty = the map has none.
    struct SavedTerrainLook {
        std::vector<TileLook> looks;            // W * H, row-major by tile
        std::vector<std::uint8_t> kindSnapshot; // (W + 1) * (H + 1) vertex kinds when the map was loaded

        [[nodiscard]] bool empty() const noexcept { return looks.empty(); }
    };
}
