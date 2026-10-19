#include <kr/data/tile_look_conversion.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using kr::data::MapFile;
using kr::data::MapLayer;
using kr::data::MapTile;
using kr::data::MaskImages;
using kr::data::maskImageTiles;
using kr::data::TerrainTransitions;
using kr::data::TileLayerLook;
using kr::data::tileLayerLook;
using kr::data::TileLook;
using kr::data::TileLookError;
using kr::data::tileLooksFromMap;

namespace {

    constexpr std::uint16_t kSoft1Base = 4949;

    constexpr std::uint16_t genInfo(unsigned terKind, unsigned subType, unsigned maskKind,
                                    unsigned maskType) {
        return static_cast<std::uint16_t>(terKind << 10 | subType << 8 | maskKind << 4 | maskType);
    }

    // KaM Remake's TILE_MASKS_FOR_LAYERS: per mask kind base b (4949, 4959, ...), types 1..7 use b, b+1,
    // b+2, b+3, b+2 (+ extra b), b+2 (+ extra b+3), b+2. Listed from the last kind down, so the numbering
    // cannot rely on file order.
    TerrainTransitions syntheticTransitions() {
        TerrainTransitions transitions;
        transitions.maskKinds.resize(6);
        transitions.maskTypes.resize(8);
        for (std::uint8_t kind = 5; kind >= 1; --kind) {
            const auto b = static_cast<std::uint16_t>(kSoft1Base + 10 * (kind - 1));
            const auto add = [&](std::uint8_t type, int main, std::optional<int> extra) {
                MaskImages mask{.kind = kind,
                                .type = type,
                                .mainTileId = static_cast<std::uint16_t>(b + main),
                                .extraTileId = std::nullopt};
                if (extra.has_value()) {
                    mask.extraTileId = static_cast<std::uint16_t>(b + *extra);
                }
                transitions.masks.push_back(mask);
            };
            add(7, 2, std::nullopt);
            add(6, 2, 3);
            add(5, 2, 0);
            add(4, 3, std::nullopt);
            add(3, 2, std::nullopt);
            add(2, 1, std::nullopt);
            add(1, 0, std::nullopt);
        }
        return transitions;
    }

    std::vector<std::uint16_t> syntheticImages(const TerrainTransitions& transitions) {
        const auto result = maskImageTiles(transitions);
        INFO(result.message);
        REQUIRE(result.ok());
        return result.tileIds;
    }

    TileLayerLook convert(const MapLayer& layer) {
        const TerrainTransitions transitions = syntheticTransitions();
        const auto result = tileLayerLook(layer, transitions, syntheticImages(transitions));
        INFO(result.message);
        REQUIRE(result.ok());
        REQUIRE(result.look.has_value());
        return *result.look;
    }

    TileLookError layerError(std::uint16_t info) {
        const TerrainTransitions transitions = syntheticTransitions();
        const auto result =
            tileLayerLook(MapLayer{.genInfo = info}, transitions, syntheticImages(transitions));
        CHECK_FALSE(result.ok());
        CHECK_FALSE(result.message.empty());
        return result.error;
    }

    MapFile mapOf(std::int32_t verticesX, std::int32_t verticesY) {
        MapFile map;
        map.verticesX = verticesX;
        map.verticesY = verticesY;
        map.tiles.resize(static_cast<std::size_t>(verticesX) * static_cast<std::size_t>(verticesY));
        for (std::size_t i = 0; i < map.tiles.size(); ++i) {
            map.tiles[i].terrain = static_cast<std::uint16_t>(100 + i);
        }
        return map;
    }

}

TEST_CASE("Mask images are numbered by mask kind, then by ascending tile id", "[data][terrain]") {
    const auto result = maskImageTiles(syntheticTransitions());
    INFO(result.message);
    REQUIRE(result.ok());
    REQUIRE(result.tileIds.size() == kr::data::kMaskImageCount);
    for (std::size_t kind = 0; kind < 5; ++kind) {
        for (std::size_t m = 0; m < 4; ++m) {
            CHECK(result.tileIds[kind * 4 + m] == kSoft1Base + 10 * kind + m);
        }
    }
}

TEST_CASE("A mask table that does not give 4 images per mask kind is rejected", "[data][terrain]") {
    SECTION("a kind with only 3 distinct tiles") {
        TerrainTransitions transitions = syntheticTransitions();
        // Soft3 type 2Opposite (b+3) now reuses b+2; type 3Opposite still has extra b+3, so drop that too.
        for (MaskImages& mask : transitions.masks) {
            if (mask.kind == 3 && mask.type == 4) {
                mask.mainTileId = 4971;
            }
            if (mask.kind == 3 && mask.type == 6) {
                mask.extraTileId.reset();
            }
        }
        const auto result = maskImageTiles(transitions);
        CHECK(result.error == TileLookError::InvalidMaskTable);
        CHECK(result.message.find("mask kind 3") != std::string::npos);
        CHECK(result.tileIds.empty());
    }
    SECTION("a kind with 5 distinct tiles") {
        TerrainTransitions transitions = syntheticTransitions();
        transitions.masks.front().mainTileId = 5000;
        CHECK(maskImageTiles(transitions).error == TileLookError::InvalidMaskTable);
    }
    SECTION("a kind with no masks") {
        TerrainTransitions transitions = syntheticTransitions();
        std::erase_if(transitions.masks, [](const MaskImages& mask) { return mask.kind == 2; });
        CHECK(maskImageTiles(transitions).error == TileLookError::InvalidMaskTable);
    }
    SECTION("a mask kind beyond the numbering") {
        TerrainTransitions transitions = syntheticTransitions();
        transitions.masks.push_back(
            MaskImages{.kind = 6, .type = 1, .mainTileId = 4999, .extraTileId = std::nullopt});
        CHECK(maskImageTiles(transitions).error == TileLookError::InvalidMaskTable);
    }
}

TEST_CASE("A layer's genInfo becomes its terrain kind and mask image", "[data][terrain]") {
    SECTION("Main images of the two-layer types") {
        // Soft1 2Straight = b -> image 0; Straight 2Diagonal = b+1 -> image 13.
        CHECK(convert(MapLayer{.genInfo = genInfo(5, 0, 1, 1)}) == TileLayerLook{5, 0, 0, 0});
        CHECK(convert(MapLayer{.genInfo = genInfo(29, 0, 4, 2)}) == TileLayerLook{29, 13, 0, 0});
        // Gradient 2Opposite = b+3 -> image 19.
        CHECK(convert(MapLayer{.genInfo = genInfo(1, 0, 5, 4)}) == TileLayerLook{1, 19, 0, 0});
    }
    SECTION("Main vs Extra of the aliased types") {
        // Soft2 3Straight: main b+2 -> 6, extra b -> 4; 3Opposite: main b+2 -> 6, extra b+3 -> 7.
        CHECK(convert(MapLayer{.genInfo = genInfo(7, 0, 2, 5)}).maskImage == 6);
        CHECK(convert(MapLayer{.genInfo = genInfo(7, 1, 2, 5)}).maskImage == 4);
        CHECK(convert(MapLayer{.genInfo = genInfo(7, 0, 2, 6)}).maskImage == 6);
        CHECK(convert(MapLayer{.genInfo = genInfo(7, 1, 2, 6)}).maskImage == 7);
        // 4Square: b+2.
        CHECK(convert(MapLayer{.genInfo = genInfo(7, 0, 3, 7)}).maskImage == 10);
    }
    SECTION("rotation keeps its two low bits, corners stay as they are") {
        CHECK(convert(MapLayer{.genInfo = genInfo(3, 0, 1, 3), .rotation = 6, .corners = 0b1011}) ==
              TileLayerLook{3, 2, 2, 0b1011});
        CHECK(convert(MapLayer{.genInfo = genInfo(3, 0, 1, 3), .rotation = 3, .corners = 0b0100}).rotation ==
              3);
    }
}

TEST_CASE("A Custom layer is dropped without checking its mask", "[data][terrain]") {
    const TerrainTransitions transitions = syntheticTransitions();
    const auto images = syntheticImages(transitions);
    for (const std::uint16_t info : {genInfo(0, 0, 1, 1), genInfo(0, 3, 0, 0), genInfo(0, 1, 15, 15)}) {
        const auto result = tileLayerLook(MapLayer{.genInfo = info}, transitions, images);
        CHECK(result.ok());
        CHECK_FALSE(result.look.has_value());
    }
}

TEST_CASE("An invalid genInfo is an error", "[data][terrain]") {
    CHECK(layerError(genInfo(30, 0, 1, 1)) == TileLookError::UnknownTerrainKind);
    CHECK(layerError(genInfo(63, 0, 1, 1)) == TileLookError::UnknownTerrainKind);
    CHECK(layerError(genInfo(5, 0, 0, 1)) == TileLookError::NoMaskKind);
    CHECK(layerError(genInfo(5, 0, 1, 0)) == TileLookError::UnknownMask);
    CHECK(layerError(genInfo(5, 0, 1, 8)) == TileLookError::UnknownMask);
    CHECK(layerError(genInfo(5, 0, 6, 1)) == TileLookError::UnknownMask);
    CHECK(layerError(genInfo(5, 2, 1, 1)) == TileLookError::InvalidSubType);
    CHECK(layerError(genInfo(5, 1, 1, 1)) == TileLookError::NoExtraMask);
    CHECK(layerError(genInfo(5, 1, 4, 7)) == TileLookError::NoExtraMask);
}

TEST_CASE("A map becomes one TileLook per tile, row by row", "[data][terrain]") {
    const TerrainTransitions transitions = syntheticTransitions();
    MapFile map = mapOf(3, 3);            // 2 x 2 tiles
    MapTile& tile = map.tiles[1 * 3 + 0]; // tile (0, 1)
    tile.rotation = 3;
    tile.blending = 200;
    tile.layerCount = 2;
    tile.layers[0] = MapLayer{.genInfo = genInfo(4, 0, 1, 4), .rotation = 1, .corners = 0b0001};
    tile.layers[1] = MapLayer{.genInfo = genInfo(9, 1, 5, 6), .rotation = 2, .corners = 0b0110};
    map.tiles[0].blending = 0;

    const auto result = tileLooksFromMap(map, transitions);
    INFO(result.message);
    REQUIRE(result.ok());
    CHECK(result.tilesX == 2);
    CHECK(result.tilesY == 2);
    REQUIRE(result.looks.size() == 4);
    // Records of the last vertex column (x = 2) and row (y = 2) have no tile.
    CHECK(result.looks[0] == TileLook{.baseTile = 100, .rotation = 0, .blendingLvl = 0, .layers = {}});
    CHECK(result.looks[1].baseTile == 101);
    CHECK(result.looks[1].blendingLvl == kr::data::kMapDefaultBlending);
    CHECK(result.looks[2] == TileLook{.baseTile = 103,
                                      .rotation = 3,
                                      .blendingLvl = 15,
                                      .layers = {TileLayerLook{4, 3, 1, 0b0001},
                                                 TileLayerLook{9, 19, 2, 0b0110}, TileLayerLook{}}});
    CHECK(result.looks[3].baseTile == 104);
}

TEST_CASE("Layers after a Custom one are not drawn but still checked", "[data][terrain]") {
    const TerrainTransitions transitions = syntheticTransitions();
    MapFile map = mapOf(2, 2);
    MapTile& tile = map.tiles[0];
    tile.layerCount = 3;
    tile.layers[0] = MapLayer{.genInfo = genInfo(4, 0, 1, 1)};
    tile.layers[1] = MapLayer{.genInfo = genInfo(0, 0, 0, 0)};
    tile.layers[2] = MapLayer{.genInfo = genInfo(6, 0, 2, 1)};

    const auto result = tileLooksFromMap(map, transitions);
    REQUIRE(result.ok());
    REQUIRE(result.looks.size() == 1);
    CHECK(result.looks[0].layers[0] == TileLayerLook{4, 0, 0, 0});
    CHECK(result.looks[0].layers[1] == TileLayerLook{});
    CHECK(result.looks[0].layers[2] == TileLayerLook{});

    tile.layers[2].genInfo = genInfo(6, 0, 0, 1);
    CHECK(tileLooksFromMap(map, transitions).error == TileLookError::NoMaskKind);
}

TEST_CASE("Map conversion errors name the tile and layer", "[data][terrain]") {
    const TerrainTransitions transitions = syntheticTransitions();
    MapFile map = mapOf(4, 3);
    MapTile& tile = map.tiles[1 * 4 + 2]; // tile (2, 1)
    tile.layerCount = 2;
    tile.layers[0] = MapLayer{.genInfo = genInfo(4, 0, 1, 1)};
    tile.layers[1] = MapLayer{.genInfo = genInfo(31, 0, 1, 1)};

    const auto result = tileLooksFromMap(map, transitions);
    CHECK(result.error == TileLookError::UnknownTerrainKind);
    CHECK(result.message.find("tile (2, 1) layer 1") != std::string::npos);
    CHECK(result.looks.empty());
}

TEST_CASE("Degenerate maps and mask tables", "[data][terrain]") {
    const TerrainTransitions transitions = syntheticTransitions();
    SECTION("one vertex wide or high has no tiles") {
        for (const auto& map : {mapOf(1, 5), mapOf(5, 1), mapOf(1, 1), mapOf(0, 0)}) {
            const auto result = tileLooksFromMap(map, transitions);
            CHECK(result.ok());
            CHECK(result.looks.empty());
            CHECK(result.tilesX == 0);
            CHECK(result.tilesY == 0);
        }
    }
    SECTION("record count differs from the size") {
        MapFile map = mapOf(3, 3);
        map.tiles.pop_back();
        CHECK(tileLooksFromMap(map, transitions).error == TileLookError::InvalidMapSize);
        map.verticesX = -3;
        map.verticesY = -3;
        CHECK(tileLooksFromMap(map, transitions).error == TileLookError::InvalidMapSize);
    }
    SECTION("broken mask table") {
        TerrainTransitions broken = transitions;
        broken.masks.pop_back();
        broken.masks.pop_back();
        const auto result = tileLooksFromMap(mapOf(2, 2), broken);
        CHECK(result.error == TileLookError::InvalidMaskTable);
    }
}
