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

    // A terrain kind on the vertices of brushVertices(). A vertex is left alone when a house stands on a
    // tile around it, or when the kind would leave a road there unroadable or a field there without soil
    // under it. A deposit on a tile around a changed vertex is removed unless the new kind is its own:
    // Stone, Coal, Iron or IronMount, Gold or GoldMount.
    // Painting a mountain kind keeps the ground and its height underneath; any other kind replaces them.
    // Erasing ignores `kind` and takes mountains away: each mountain vertex gets its ground kind and height
    // back, or Dirt at the same height where the map names no ground other than rock, ore or coal.
    struct KindBrush {
        sim::TerrainKind kind = sim::TerrainKind::Grass;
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

    using Brush = std::variant<KindBrush, TreeBrush, ObjectBrush>;

    // The tiles of `area` around `centre` that lie on the map, row-major: what a sample paints and what
    // the cursor outlines.
    [[nodiscard]] std::vector<sim::TilePos> brushTiles(const sim::TerrainView& terrain, BrushArea area,
                                                       sim::TilePos centre);

    // The vertices a KindBrush sample paints, row-major, as vertex coordinates: the corners of
    // brushTiles(), or with radius 0 the one vertex `centre` (0 <= x <= width, 0 <= y <= height; none
    // outside that).
    [[nodiscard]] std::vector<sim::TilePos> brushVertices(const sim::TerrainView& terrain, BrushArea area,
                                                          sim::TilePos centre);

    // One sample of `brush` around `centre`. Houses, units and fields are read from `display`, which must
    // show the stroke's document; terrain bytes are read from the stroke. A KindBrush of radius 0 takes
    // `centre` as a vertex.
    void paint(Stroke& stroke, const sim::World& display, const Brush& brush, BrushArea area,
               sim::TilePos centre, std::int32_t elapsedMs, bool erase);

}
