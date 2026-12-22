#pragma once

#include <array>
#include <cstdint>

namespace kr::data {

    // What a terrain tile looks like (ADR-0006, point 1): a base tile plus up to 3 transition layers. A
    // neutral type: the .map conversion produces it, render consumes it, nothing here knows sim.
    //
    // A layer draws terrain kind `kind` (its BASE_TERRAIN tile) through mask image `maskImage` over the
    // base. Mask images are numbered 0..kMaskImageCount - 1: 5 mask kinds (Soft1, Soft2, Soft3, Straight,
    // Gradient) x the 4 distinct images of each, in mask kind order, each kind's images by ascending tile
    // id (terrain_transitions.json holds the tile ids).

    inline constexpr std::uint8_t kTileLookMaxLayers = 3;
    inline constexpr std::uint8_t kMaskImageCount = 20;
    inline constexpr std::uint8_t kTileLookMaxBlending = 15;
    // As TileLook::baseTile: the tile has no look of its own and is drawn from its corner kinds.
    inline constexpr std::uint16_t kNoSavedLook = 0xFFFF;

    struct TileLayerLook {
        std::uint8_t kind = 0;      // terrain kind number (sim::TerrainKind numbering); 0 (Custom) = no layer
        std::uint8_t maskImage = 0; // 0..kMaskImageCount - 1
        std::uint8_t rotation = 0;  // quarter turns clockwise of tile and mask together, 0..3
        std::uint8_t corners = 0;   // corners the layer owns: bit 0 NW, 1 NE, 2 SE, 3 SW

        friend bool operator==(const TileLayerLook&, const TileLayerLook&) = default;
    };

    struct TileLook {
        std::uint16_t baseTile = 0;   // 0-based tile id (Tileset.rxx sprite index - 1)
        std::uint8_t rotation = 0;    // quarter turns clockwise, 0..3
        std::uint8_t blendingLvl = 0; // 0..kTileLookMaxBlending; 0 = corner alpha off
        // Drawn in order over the base; present layers come first, the rest have kind 0.
        std::array<TileLayerLook, kTileLookMaxLayers> layers{};

        friend bool operator==(const TileLook&, const TileLook&) = default;
    };

}
