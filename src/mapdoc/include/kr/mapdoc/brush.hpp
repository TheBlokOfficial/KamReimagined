#pragma once

#include <kr/mapdoc/stroke.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/world.hpp>

#include <cstdint>
#include <variant>
#include <vector>

namespace kr::mapdoc {

    enum class Shape : std::uint8_t { Circle, Square };

    inline constexpr std::int32_t kMaxBrushRadius = 16;

    struct BrushArea {
        Shape shape = Shape::Circle;
        std::int32_t radius = 2; // tiles, 0..kMaxBrushRadius; 0 is one tile
    };

    // Full-grown trees of the species that suit the ground. `densityPercent` of the tiles are chosen by
    // tile and `seed` alone, so holding the brush over a place with one seed adds nothing more. A tile
    // takes a tree only when it is walkable soil with no object, overlay, deposit, field, house or unit
    // on it, no house or road on it or to its west, north and north west, and no tree or stump next to
    // it. Erasing removes trees and stumps.
    struct TreeBrush {
        std::uint8_t densityPercent = 50; // 0..100
        std::uint32_t seed = 0;
    };

    // One map object on every tile of the area without a field or house; a blocking one not on a unit or
    // road either. Erasing, or sim::Terrain::kNoObject, removes whatever object a tile without a field has.
    struct ObjectBrush {
        std::uint8_t object = sim::Terrain::kNoObject;
    };

    using Brush = std::variant<TreeBrush, ObjectBrush>;

    // The tiles of `area` around `centre` that lie on the map, row-major: what a sample paints and what
    // the cursor outlines.
    [[nodiscard]] std::vector<sim::TilePos> brushTiles(const sim::TerrainView& terrain, BrushArea area,
                                                       sim::TilePos centre);

    // One sample of `brush` around `centre`. Houses, units and fields are read from `display`, which must
    // show the stroke's document; terrain bytes are read from the stroke.
    void paint(Stroke& stroke, const sim::World& display, const Brush& brush, BrushArea area,
               sim::TilePos centre, std::int32_t elapsedMs, bool erase);

}
