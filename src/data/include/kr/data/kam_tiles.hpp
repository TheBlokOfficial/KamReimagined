#pragma once

#include <kr/data/json.hpp>
#include <kr/data/terrain_kinds.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace kr::data {

    // Tile properties from KaM Remake's data/defines/tiles.json, in neutral structures.
    //
    // Source format: {"Tiles": [{"ID": 4, "Walkable": true, ..., "CornersTerKinds": ["tkIce", "tkIce",
    // "tkSnow", "tkSnow"], "AnimLayers": [{"Frames": 1, "Anims": [5001, ...]}]}, ...]}. A missing field
    // means false / 0; keys this reader does not know are ignored, because the file belongs to the Remake and
    // may grow. Kind names are resolved through the terrain kind table; an unknown name is an error.
    struct TileAnimLayer {
        std::uint8_t frames = 0;          // "Frames" as in the file (TKMTileAnimLayer.Frames)
        std::vector<std::uint16_t> anims; // "Anims": animation sprite ids, in file order

        bool operator==(const TileAnimLayer&) const = default;
    };

    struct TileDefinition {
        std::uint16_t id = 0; // 0-based tile id (Tileset.rxx sprite index - 1)
        bool walkable = false;
        bool roadable = false;
        // Resource amounts left on the tile (stone/coal/iron/gold deposits).
        std::uint8_t stone = 0;
        std::uint8_t coal = 0;
        std::uint8_t iron = 0;
        std::uint8_t gold = 0;
        bool ironMinable = false;
        bool goldMinable = false;
        bool water = false;
        bool hasWater = false;
        bool ice = false;
        bool snow = false;
        bool sand = false;
        bool soil = false;
        bool corn = false;
        bool wine = false;
        // Terrain kind of each corner of the unrotated tile, clockwise from the top left: [0] top left,
        // [1] top right, [2] bottom right, [3] bottom left (the Remake reads them as
        // TerKinds[(corner + 4 - rotation) mod 4]).
        std::array<std::uint8_t, 4> cornerKinds{};
        std::vector<TileAnimLayer> animLayers;

        bool operator==(const TileDefinition&) const = default;
    };

    struct TileDefinitionsResult {
        std::vector<TileDefinition> tiles; // indexed by tile id; meaningful only when ok()
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // Tile ids must cover 0..N-1 exactly once (in any order), so the result can be indexed by id.
    [[nodiscard]] TileDefinitionsResult parseKamTiles(std::string_view json, const TerrainKindTable& kinds);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] TileDefinitionsResult readKamTiles(const std::filesystem::path& path,
                                                     const TerrainKindTable& kinds);

}
