#pragma once

#include <kr/data/tile_look.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace kr::data {

    // A tile's style: what the map's author chose for the picture of a tile where it is free to vary.
    // Bits 0-2: 0 leaves the rotation to the tile's place, 1..4 fix it at 0..3 quarter turns clockwise.
    // Bit 3: the kind's base picture instead of a variant of it. 0 is a tile with no choice made.
    inline constexpr std::uint8_t kTileStyleTurnMask = 7;
    inline constexpr std::uint8_t kTileStylePlain = 8;

    // `turn` is 0..3 quarter turns clockwise, none to leave the rotation to the tile's place.
    [[nodiscard]] constexpr std::uint8_t makeTileStyle(std::optional<std::uint8_t> turn,
                                                       bool variants) noexcept {
        const unsigned fixed = turn ? (*turn & 3U) + 1U : 0U;
        return static_cast<std::uint8_t>(fixed | (variants ? 0U : kTileStylePlain));
    }

    [[nodiscard]] constexpr std::optional<std::uint8_t> tileStyleTurn(std::uint8_t style) noexcept {
        const unsigned fixed = style & kTileStyleTurnMask;
        if (fixed == 0) {
            return std::nullopt;
        }
        return static_cast<std::uint8_t>((fixed - 1U) & 3U);
    }

    [[nodiscard]] constexpr bool isValidTileStyle(std::uint8_t style) noexcept {
        return style < 2 * kTileStylePlain && (style & kTileStyleTurnMask) <= 4;
    }

    // Look of a map as saved in its file (ADR-0006, point 2), owned by the presentation side: game loads it
    // with the map and hands it to render.
    struct SavedTerrainLook {
        std::vector<TileLook> looks;            // W * H, row-major by tile
        std::vector<std::uint8_t> kindSnapshot; // (W + 1) * (H + 1) vertex kinds when the map was loaded
        std::vector<std::uint8_t> styles = {};  // W * H tile styles, or empty when no tile has one

        // Whether the map has no saved pictures; it may still have styles.
        [[nodiscard]] bool empty() const noexcept { return looks.empty(); }
    };
}
