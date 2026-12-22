#pragma once

#include <kr/render/terrain_appearance.hpp>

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

    // A solid band running round tile (x, y) just inside its edges, lying on the ground. `inset` is the
    // gap between the tile's edges and the band, `width` the thickness of the band, both in the units of
    // MapPoint; together they are at most half a tile.
    struct MapFrame {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::uint16_t inset = 0;
        std::uint16_t width = 0;
        Rgba8 colour;
    };

    // What is drawn over the map, as plain data without GL objects. Lines, frames and marks lie on the map
    // (within it); later ones of a kind cover earlier ones, frames cover all lines and marks cover both.
    struct MapDrawList {
        TileColourField field;
        std::vector<MapLine> lines;
        std::vector<MapFrame> frames;
        std::vector<MapMark> marks;

        // Empties the list and keeps its allocations for the next frame.
        void clear() noexcept {
            field.rect = {};
            field.colours.clear();
            lines.clear();
            frames.clear();
            marks.clear();
        }
    };

}
