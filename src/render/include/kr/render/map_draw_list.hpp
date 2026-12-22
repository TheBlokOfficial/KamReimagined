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

    // What is drawn over the map, as plain data without GL objects.
    struct MapDrawList {
        TileColourField field;

        // Empties the list and keeps its allocations for the next frame.
        void clear() noexcept {
            field.rect = {};
            field.colours.clear();
        }
    };

}
