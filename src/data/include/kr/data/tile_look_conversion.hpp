#pragma once

#include <kr/data/map_file.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Translation of a parsed .map file into TileLook (ADR-0006, points 1 and 9): the KaM Remake genInfo of
    // each layer (docs/research/kam-remake/terrain-mask-sprites.md, sections 1 and 4) becomes a terrain kind
    // plus one of the kMaskImageCount mask images.
    //
    // genInfo = terKind << 10 | subType << 8 | maskKind << 4 | maskType. The mask kind and type select a
    // `masks` entry of terrain_transitions.json, the subType (0 Main, 1 Extra) one of its two tile ids, and
    // the tile id its mask image number.

    inline constexpr std::uint8_t kMaskKindCount = 5;     // mask kinds 1..5 (0 = none)
    inline constexpr std::uint8_t kMaskImagesPerKind = 4; // kMaskKindCount * this = kMaskImageCount

    enum class TileLookError : std::uint8_t {
        None,
        InvalidMaskTable,   // a mask kind 1..5 does not have exactly 4 distinct tile ids, or a mask lies
                            // outside them
        InvalidMapSize,     // negative map side, or the tile count is not verticesX * verticesY
        UnknownTerrainKind, // layer terrain kind >= kMapTerrainKindCount
        NoMaskKind,         // layer mask kind 0 (None)
        UnknownMask,        // no `masks` entry for the layer's mask kind and type
        InvalidSubType,     // subType other than 0 (Main) or 1 (Extra)
        NoExtraMask,        // subType Extra on a mask that has no extra image
    };

    [[nodiscard]] std::string_view toString(TileLookError error) noexcept;

    // Index = mask image 0..kMaskImageCount - 1, value = its 0-based tile id; numbered as tile_look.hpp
    // says (mask kinds in order, each kind's images by ascending tile id).
    struct MaskImageTilesResult {
        TileLookError error = TileLookError::None;
        std::string message;                // empty on success
        std::vector<std::uint16_t> tileIds; // kMaskImageCount entries; meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == TileLookError::None; }
    };

    // Fails (InvalidMaskTable) unless the main and extra ids of each mask kind 1..kMaskKindCount give exactly
    // kMaskImagesPerKind distinct tiles and no mask entry has another kind.
    [[nodiscard]] MaskImageTilesResult maskImageTiles(const TerrainTransitions& transitions);

    struct TileLayerLookResult {
        TileLookError error = TileLookError::None;
        std::string message;               // empty on success
        std::optional<TileLayerLook> look; // nullopt for a Custom (kind 0) layer, which is not drawn

        [[nodiscard]] bool ok() const noexcept { return error == TileLookError::None; }
    };

    // `imageTiles` is maskImageTiles(transitions).tileIds. A Custom layer is not checked further: KaM Remake
    // does not draw it whatever its mask fields say.
    [[nodiscard]] TileLayerLookResult tileLayerLook(const MapLayer& layer,
                                                    const TerrainTransitions& transitions,
                                                    std::span<const std::uint16_t> imageTiles);

    struct TileLooksResult {
        TileLookError error = TileLookError::None;
        std::string message; // empty on success; names the tile and layer
        std::int32_t tilesX = 0;
        std::int32_t tilesY = 0;
        std::vector<TileLook> looks; // tilesX * tilesY, row by row; meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == TileLookError::None; }
    };

    // Tile (x, y) comes from vertex record (x, y); the last vertex column and row have no tile, so a map one
    // vertex wide or high has none. Layers keep file order up to the first Custom one: KaM Remake stops
    // drawing a tile's layers there. Every layer is still checked, so a broken file is not half accepted.
    [[nodiscard]] TileLooksResult tileLooksFromMap(const MapFile& map, const TerrainTransitions& transitions);

}
