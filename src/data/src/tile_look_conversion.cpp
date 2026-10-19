#include <kr/data/tile_look_conversion.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>

namespace kr::data {

    namespace {

        struct GenInfo {
            std::uint8_t terKind = 0;
            std::uint8_t subType = 0;
            std::uint8_t maskKind = 0;
            std::uint8_t maskType = 0;
        };

        GenInfo unpack(std::uint16_t genInfo) noexcept {
            return {.terKind = static_cast<std::uint8_t>(genInfo >> 10),
                    .subType = static_cast<std::uint8_t>((genInfo >> 8) & 0x3),
                    .maskKind = static_cast<std::uint8_t>((genInfo >> 4) & 0xF),
                    .maskType = static_cast<std::uint8_t>(genInfo & 0xF)};
        }

        std::string hex(std::uint16_t value) {
            constexpr std::string_view kDigits = "0123456789abcdef";
            std::string text = "0x0000";
            for (std::size_t i = 0; i < 4; ++i) {
                text[5 - i] = kDigits[(value >> (4 * i)) & 0xF];
            }
            return text;
        }

        TileLayerLookResult layerFailure(TileLookError error, const MapLayer& layer, const std::string& why) {
            return {.error = error, .message = "genInfo " + hex(layer.genInfo) + ": " + why, .look = {}};
        }

        // Sorted, distinct tile ids of one mask kind's main and extra images.
        std::vector<std::uint16_t> tilesOfMaskKind(const TerrainTransitions& transitions, std::uint8_t kind) {
            std::vector<std::uint16_t> ids;
            for (const MaskImages& mask : transitions.masks) {
                if (mask.kind != kind) {
                    continue;
                }
                ids.push_back(mask.mainTileId);
                if (mask.extraTileId.has_value()) {
                    ids.push_back(*mask.extraTileId);
                }
            }
            std::sort(ids.begin(), ids.end());
            ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
            return ids;
        }

        std::optional<std::uint8_t> imageOfTile(std::span<const std::uint16_t> imageTiles,
                                                std::uint8_t maskKind, std::uint16_t tileId) noexcept {
            // Only the mask kind's own images count: two kinds sharing a tile would be ambiguous otherwise.
            const std::size_t first = static_cast<std::size_t>(maskKind - 1) * kMaskImagesPerKind;
            for (std::size_t i = first; i < first + kMaskImagesPerKind && i < imageTiles.size(); ++i) {
                if (imageTiles[i] == tileId) {
                    return static_cast<std::uint8_t>(i);
                }
            }
            return std::nullopt;
        }

        std::string tileName(std::int32_t x, std::int32_t y, std::size_t layer) {
            return "tile (" + std::to_string(x) + ", " + std::to_string(y) + ") layer " +
                   std::to_string(layer) + ": ";
        }

    }

    std::string_view toString(TileLookError error) noexcept {
        switch (error) {
        case TileLookError::None:
            return "no error";
        case TileLookError::InvalidMaskTable:
            return "invalid mask table";
        case TileLookError::InvalidMapSize:
            return "invalid map size";
        case TileLookError::UnknownTerrainKind:
            return "unknown terrain kind";
        case TileLookError::NoMaskKind:
            return "no mask kind";
        case TileLookError::UnknownMask:
            return "unknown mask";
        case TileLookError::InvalidSubType:
            return "invalid mask subtype";
        case TileLookError::NoExtraMask:
            return "no extra mask";
        }
        return "unknown error";
    }

    MaskImageTilesResult maskImageTiles(const TerrainTransitions& transitions) {
        MaskImageTilesResult result;
        for (const MaskImages& mask : transitions.masks) {
            if (mask.kind < 1 || mask.kind > kMaskKindCount) {
                result.error = TileLookError::InvalidMaskTable;
                result.message = "mask kind " + std::to_string(mask.kind) + " is outside 1.." +
                                 std::to_string(kMaskKindCount) + ", which the mask image numbering covers";
                return result;
            }
        }
        result.tileIds.reserve(kMaskImageCount);
        for (std::uint8_t kind = 1; kind <= kMaskKindCount; ++kind) {
            const std::vector<std::uint16_t> ids = tilesOfMaskKind(transitions, kind);
            if (ids.size() != kMaskImagesPerKind) {
                result.error = TileLookError::InvalidMaskTable;
                result.message = "mask kind " + std::to_string(kind) + " has " + std::to_string(ids.size()) +
                                 " distinct mask tiles, expected " + std::to_string(kMaskImagesPerKind);
                result.tileIds.clear();
                return result;
            }
            result.tileIds.insert(result.tileIds.end(), ids.begin(), ids.end());
        }
        return result;
    }

    TileLayerLookResult tileLayerLook(const MapLayer& layer, const TerrainTransitions& transitions,
                                      std::span<const std::uint16_t> imageTiles) {
        const GenInfo info = unpack(layer.genInfo);
        if (info.terKind >= kMapTerrainKindCount) {
            return layerFailure(TileLookError::UnknownTerrainKind, layer,
                                "terrain kind " + std::to_string(info.terKind) + " is outside 0.." +
                                    std::to_string(kMapTerrainKindCount - 1));
        }
        if (info.terKind == kMapTerrainKindCustom) {
            return {};
        }
        if (info.maskKind == 0) {
            return layerFailure(TileLookError::NoMaskKind, layer, "mask kind 0 (None) has no mask image");
        }
        const MaskImages* mask = transitions.findMask(info.maskKind, info.maskType);
        if (mask == nullptr) {
            return layerFailure(TileLookError::UnknownMask, layer,
                                "no mask for mask kind " + std::to_string(info.maskKind) + " and type " +
                                    std::to_string(info.maskType));
        }
        if (info.subType > 1) {
            return layerFailure(TileLookError::InvalidSubType, layer,
                                "mask subtype " + std::to_string(info.subType) +
                                    " is neither 0 (Main) nor 1 (Extra)");
        }
        if (info.subType == 1 && !mask->extraTileId.has_value()) {
            return layerFailure(TileLookError::NoExtraMask, layer,
                                "mask kind " + std::to_string(info.maskKind) + " type " +
                                    std::to_string(info.maskType) + " has no extra mask");
        }
        const std::uint16_t tileId = info.subType == 1 ? *mask->extraTileId : mask->mainTileId;
        const std::optional<std::uint8_t> image = imageOfTile(imageTiles, info.maskKind, tileId);
        if (!image.has_value()) {
            return layerFailure(TileLookError::InvalidMaskTable, layer,
                                "mask tile " + std::to_string(tileId) + " is not a mask image of its kind");
        }
        return {.error = TileLookError::None,
                .message = {},
                .look = TileLayerLook{.kind = info.terKind,
                                      .maskImage = *image,
                                      .rotation = static_cast<std::uint8_t>(layer.rotation & 0x3),
                                      .corners = layer.corners}};
    }

    TileLooksResult tileLooksFromMap(const MapFile& map, const TerrainTransitions& transitions) {
        TileLooksResult result;
        auto fail = [&result](TileLookError error, std::string message) {
            result.error = error;
            result.message = std::move(message);
            result.tilesX = 0;
            result.tilesY = 0;
            result.looks.clear();
            return result;
        };

        if (map.verticesX < 0 || map.verticesY < 0 ||
            map.tiles.size() !=
                static_cast<std::size_t>(map.verticesX) * static_cast<std::size_t>(map.verticesY)) {
            return fail(TileLookError::InvalidMapSize, "map of " + std::to_string(map.verticesX) + " x " +
                                                           std::to_string(map.verticesY) + " vertices has " +
                                                           std::to_string(map.tiles.size()) + " records");
        }
        const MaskImageTilesResult images = maskImageTiles(transitions);
        if (!images.ok()) {
            return fail(images.error, images.message);
        }

        result.tilesX = std::max(map.verticesX - 1, 0);
        result.tilesY = std::max(map.verticesY - 1, 0);
        if (result.tilesX == 0 || result.tilesY == 0) {
            result.tilesX = 0;
            result.tilesY = 0;
            return result;
        }
        result.looks.reserve(static_cast<std::size_t>(result.tilesX) *
                             static_cast<std::size_t>(result.tilesY));
        for (std::int32_t y = 0; y < result.tilesY; ++y) {
            for (std::int32_t x = 0; x < result.tilesX; ++x) {
                const MapTile& tile = map.tileAt(x, y);
                TileLook look{.baseTile = tile.terrain,
                              .rotation = static_cast<std::uint8_t>(tile.rotation & 0x3),
                              .blendingLvl = std::min(tile.blending, kTileLookMaxBlending),
                              .layers = {}};
                const std::size_t layerCount = std::min<std::size_t>(tile.layerCount, kTileLookMaxLayers);
                std::size_t kept = 0;
                bool customSeen = false;
                for (std::size_t i = 0; i < layerCount; ++i) {
                    TileLayerLookResult layer = tileLayerLook(tile.layers[i], transitions, images.tileIds);
                    if (!layer.ok()) {
                        return fail(layer.error, tileName(x, y, i) + layer.message);
                    }
                    customSeen = customSeen || !layer.look.has_value();
                    if (!customSeen) {
                        look.layers[kept++] = *layer.look;
                    }
                }
                result.looks.push_back(look);
            }
        }
        return result;
    }

}
