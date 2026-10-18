#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Base tile of every terrain kind: the tile drawn where all four corners of a tile have that kind, plus
    // the kind's layer order (KaM Remake: BASE_TERRAIN and TER_KIND_ORDER in KM_ResTilesetTypes.pas). Kinds
    // are raw numbers here because data sits below sim; the numbering is the one of sim::TerrainKind.
    //
    // Text format (assets_src/terrain/base_tiles.txt), one kind per line:
    //   <kind number> <base tile id> <order>   # optional comment
    // Blank lines and lines holding only a comment are ignored. Every kind from 0 to the largest one listed
    // must appear exactly once, so the table can be indexed by kind without gaps.
    struct TerrainBaseTile {
        std::uint16_t tileId = 0; // 0-based tile id (Tileset.rxx sprite index - 1)
        std::int16_t order = 0;   // lower = closer to the base layer; ties of corner counts are broken by it
    };

    struct TerrainBaseTilesResult {
        std::vector<TerrainBaseTile> kinds; // indexed by kind number; meaningful only when ok()
        std::string error;                  // empty on success, otherwise "line N: ..." for the first problem

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    [[nodiscard]] TerrainBaseTilesResult parseTerrainBaseTiles(std::string_view text);

    // Reads `path` from disk and parses it; a missing or unreadable file is reported as an error.
    [[nodiscard]] TerrainBaseTilesResult readTerrainBaseTiles(const std::filesystem::path& path);

}
