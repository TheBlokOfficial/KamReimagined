#pragma once

#include <kr/render/terrain_appearance.hpp>

#include <array>
#include <cstdint>
#include <vector>

namespace kr::render {

    // A colour with straight (not premultiplied) alpha; a == 0 is fully transparent.
    struct Rgba8 {
        std::uint8_t r = 0;
        std::uint8_t g = 0;
        std::uint8_t b = 0;
        std::uint8_t a = 0;

        friend constexpr bool operator==(const Rgba8&, const Rgba8&) = default;
    };
    static_assert(sizeof(Rgba8) == 4, "an array of colours is uploaded as RGBA8 texels as it is");

    // One tint per tile of `rect`. `colours` is row-major over `rect`, so its size is the rectangle's area
    // (none for an empty rectangle); a tile with a == 0 has no tint.
    struct TileColourField {
        TileRect rect;
        std::vector<Rgba8> colours;
    };

    inline constexpr std::int32_t kMapPointsPerTile = 256;

    // A point of the map in 1/kMapPointsPerTile of a tile from vertex (0, 0). It has no height: it lies on
    // the ground wherever that is drawn.
    struct MapPoint {
        std::int32_t x = 0;
        std::int32_t y = 0;

        friend constexpr bool operator==(const MapPoint&, const MapPoint&) = default;
    };

    // A line one screen pixel wide that follows the ground between its ends.
    struct MapLine {
        MapPoint from;
        MapPoint to;
        Rgba8 colour;
    };

    // A square standing upright on the screen, centred on a point of the ground; `size` is its edge in the
    // units of MapPoint, so it grows with the zoom.
    struct MapMark {
        MapPoint at;
        std::uint16_t size = 0;
        Rgba8 colour;
    };

    // A filled triangle. It is flat between its corners, so one that follows the ground lies within one
    // of the two triangles a tile is split into along its NW-SE diagonal.
    struct MapTriangle {
        std::array<MapPoint, 3> corners;
        Rgba8 colour;
    };

    // What is drawn over the map, as plain data without GL objects. Triangles, lines and marks lie on the
    // map (their points within it); later ones cover earlier ones, all lines cover all triangles and all
    // marks cover all lines.
    struct MapDrawList {
        TileColourField field;
        std::vector<MapLine> lines;
        std::vector<MapMark> marks;
        std::vector<MapTriangle> triangles;

        // Empties the list and keeps its allocations for the next frame.
        void clear() noexcept {
            field.rect = {};
            field.colours.clear();
            lines.clear();
            marks.clear();
            triangles.clear();
        }
    };

}
