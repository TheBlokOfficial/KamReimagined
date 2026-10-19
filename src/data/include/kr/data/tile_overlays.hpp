#pragma once

#include <kr/data/json.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace kr::data {

    // How tile overlays (KaM Remake TKMTileOverlay: dig stages and roads, tile-overlays.md §1) are drawn,
    // kept in our own data file (assets_src/terrain/overlays.json, ADR-0005):
    //   {"digStages": [{"tile": 249, "rotation": 0}, ...],
    //    "roads": [{"mask": 0, "tile": 248, "rotation": 0}, ...]}
    // "digStages" has one entry per stage, Dig1 first; "roads" one per neighbour mask, in mask order, each
    // naming its mask so the table reads like the Remake's RoadsConnectivity. Tiles are 0-based Tileset tile
    // ids; rotation r turns the tile image r quarter turns clockwise, like a base tile's rotation.

    struct OverlayTile {
        std::uint16_t tile = 0;
        std::uint8_t rotation = 0; // 0..3

        friend bool operator==(const OverlayTile&, const OverlayTile&) = default;
    };

    inline constexpr std::size_t kDigStageCount = 4;
    inline constexpr std::size_t kRoadMaskCount = 16;

    // Bits of a road's neighbour mask: set when that neighbour is a road too.
    inline constexpr std::uint8_t kRoadNorth = 1;
    inline constexpr std::uint8_t kRoadEast = 2;
    inline constexpr std::uint8_t kRoadSouth = 4;
    inline constexpr std::uint8_t kRoadWest = 8;

    struct TileOverlayRules {
        std::array<OverlayTile, kDigStageCount> digStages{}; // Dig1..Dig4
        std::array<OverlayTile, kRoadMaskCount> roads{};     // indexed by neighbour mask
    };

    struct TileOverlayRulesResult {
        TileOverlayRules rules; // meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] TileOverlayRulesResult parseTileOverlayRules(std::string_view json);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] TileOverlayRulesResult readTileOverlayRules(const std::filesystem::path& path);

}
