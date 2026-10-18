#pragma once

#include <kr/sim/terrain_kind.hpp>

#include <cstdint>
#include <variant>

namespace kr::sim {

    // Terrain-edit commands (ADR-0002, point 3: the only way to change sim state from outside). Coordinates
    // are vertex coordinates. A command with a vertex outside the map or a value outside its range is
    // ignored.

    struct SetVertexHeight {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint8_t height = 0; // 0..Terrain::kMaxHeight
    };

    // The result is clamped to 0..Terrain::kMaxHeight.
    struct AdjustVertexHeight {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::int32_t delta = 0;
    };

    struct SetVertexKind {
        std::int32_t x = 0;
        std::int32_t y = 0;
        TerrainKind kind = TerrainKind::Grass;
    };

    using Command = std::variant<SetVertexHeight, AdjustVertexHeight, SetVertexKind>;

}
