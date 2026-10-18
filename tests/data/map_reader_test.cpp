#include <kr/core/binary_stream.hpp>
#include <kr/data/map_file.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using kr::core::BinaryWriter;
using kr::data::kMapDefaultBlending;
using kr::data::kMapObjectNone;
using kr::data::legacyLayerIdToGenInfo;
using kr::data::MapError;
using kr::data::MapFormat;
using kr::data::MapLayer;
using kr::data::MapReadResult;
using kr::data::MapTile;
using kr::data::parseMap;

namespace {

    constexpr std::uint16_t genInfo(unsigned kind, unsigned subType, unsigned maskKind, unsigned maskType) {
        return static_cast<std::uint16_t>((kind << 10U) | (subType << 8U) | (maskKind << 4U) | maskType);
    }

    struct FileLayer {
        std::uint16_t stored = 0; // genInfo, or the legacy sprite id for old revisions
        std::uint8_t rotation = 0;
    };

    // One record as it is written to the file (only the fields the given format / revision has are used).
    struct FileTile {
        std::uint16_t terrain = 0;
        std::uint8_t rotation = 0;
        std::uint8_t height = 0;
        std::uint16_t object = kMapObjectNone;
        bool isCustom = false;
        std::uint8_t overlay = 0;
        std::uint8_t corners = 0;
        std::uint8_t blending = 0;
        std::vector<FileLayer> layers;
    };

    FileTile layeredTile(std::uint8_t corners, std::uint8_t blending, std::vector<FileLayer> layers) {
        FileTile tile;
        tile.corners = corners;
        tile.blending = blending;
        tile.layers = std::move(layers);
        return tile;
    }

    struct Chunk {
        std::string_view signature = "ADDN";
        std::string_view subtype = "TILE";
        std::vector<std::int8_t> kinds;
    };

    Chunk addnChunk(std::vector<std::int8_t> kinds) {
        Chunk chunk;
        chunk.kinds = std::move(kinds);
        return chunk;
    }

    void writeTag(BinaryWriter& w, std::string_view tag) {
        for (const char c : tag) {
            w.writeU8(static_cast<std::uint8_t>(c));
        }
    }

    void writeChunk(BinaryWriter& w, const std::optional<Chunk>& chunk) {
        if (!chunk) {
            return;
        }
        writeTag(w, chunk->signature);
        writeTag(w, chunk->subtype);
        w.writeI32(static_cast<std::int32_t>(chunk->kinds.size()));
        w.writeI32(0);
        for (const std::int8_t kind : chunk->kinds) {
            w.writeI8(kind);
        }
    }

    // Size of a Remake tile record, for mapDataSize.
    std::uint32_t remakeRecordSize(const FileTile& tile, std::int32_t revision) {
        std::uint32_t size = revision > 10968 ? 9 : 8;
        if (!tile.layers.empty()) {
            size += revision > 10745 ? 2 : 1;
            size += 3 * static_cast<std::uint32_t>(tile.layers.size());
        }
        return size;
    }

    struct RemakeMap {
        std::int32_t sizeX = 0;
        std::int32_t sizeY = 0;
        std::int32_t revision = 16397;
        std::optional<std::u16string> revisionText; // overrides "r<revision>"
        std::optional<std::uint32_t> mapDataSize;   // overrides the computed one
        std::optional<Chunk> chunk;
    };

    RemakeMap remakeMap(std::int32_t sizeX, std::int32_t sizeY, std::int32_t revision = 16397) {
        RemakeMap map;
        map.sizeX = sizeX;
        map.sizeY = sizeY;
        map.revision = revision;
        return map;
    }

    std::vector<std::byte> build(const RemakeMap& map, const std::vector<FileTile>& tiles) {
        BinaryWriter w;
        w.writeI32(0);
        std::u16string text = map.revisionText.value_or(u"");
        if (!map.revisionText) {
            for (const char c : "r" + std::to_string(map.revision)) {
                text.push_back(static_cast<char16_t>(c));
            }
        }
        w.writeU16(static_cast<std::uint16_t>(text.size()));
        for (const char16_t c : text) {
            w.writeU16(static_cast<std::uint16_t>(c));
        }
        std::uint32_t dataSize = 0;
        for (const FileTile& tile : tiles) {
            dataSize += remakeRecordSize(tile, map.revision);
        }
        w.writeU32(map.mapDataSize.value_or(dataSize));
        w.writeI32(map.sizeX);
        w.writeI32(map.sizeY);
        for (const FileTile& tile : tiles) {
            w.writeU16(tile.terrain);
            w.writeU8(tile.rotation);
            w.writeU8(tile.height);
            w.writeU16(tile.object);
            w.writeU8(tile.isCustom ? 1 : 0);
            if (map.revision > 10968) {
                w.writeU8(tile.overlay);
            }
            w.writeU8(static_cast<std::uint8_t>(tile.layers.size()));
            if (tile.layers.empty()) {
                continue;
            }
            w.writeU8(tile.corners);
            if (map.revision > 10745) {
                w.writeU8(tile.blending);
            }
            for (const FileLayer& layer : tile.layers) {
                w.writeU16(layer.stored);
                w.writeU8(layer.rotation);
            }
        }
        writeChunk(w, map.chunk);
        return w.takeBuffer();
    }

    struct KaMMap {
        std::int32_t sizeX = 0;
        std::int32_t sizeY = 0;
        std::int32_t footerEntries = 2;
        std::optional<Chunk> chunk;
        std::string_view trailing; // bytes after everything else
    };

    KaMMap kamMap(std::int32_t sizeX, std::int32_t sizeY) {
        KaMMap map;
        map.sizeX = sizeX;
        map.sizeY = sizeY;
        return map;
    }

    std::vector<std::byte> build(const KaMMap& map, const std::vector<FileTile>& tiles) {
        BinaryWriter w;
        w.writeI32(map.sizeX);
        w.writeI32(map.sizeY);
        for (const FileTile& tile : tiles) {
            w.writeU8(static_cast<std::uint8_t>(tile.terrain));
            w.writeU8(0xAA);
            w.writeU8(tile.height);
            w.writeU8(tile.rotation);
            w.writeU8(0xBB);
            w.writeU8(static_cast<std::uint8_t>(tile.object));
            for (int i = 0; i < 17; ++i) {
                w.writeU8(0xCC);
            }
        }
        w.writeU16(7);
        w.writeI32(map.footerEntries);
        for (int i = 0; i < 4; ++i) {
            w.writeI32(-1);
        }
        for (int i = 0; i < map.footerEntries * 17; ++i) {
            w.writeU8(0xDD);
        }
        writeChunk(w, map.chunk);
        writeTag(w, map.trailing);
        return w.takeBuffer();
    }

    std::vector<FileTile> plainTiles(std::size_t count) {
        std::vector<FileTile> tiles(count);
        for (std::size_t i = 0; i < count; ++i) {
            tiles[i].terrain = static_cast<std::uint16_t>(i + 1);
            tiles[i].height = static_cast<std::uint8_t>(i * 10);
        }
        return tiles;
    }

    // Every strict prefix must fail cleanly (the file has no ADDN chunk, so it ends right after the tiles or
    // the footer).
    void requireAllPrefixesTruncated(const std::vector<std::byte>& bytes) {
        for (std::size_t length = 0; length < bytes.size(); ++length) {
            INFO("prefix length " << length);
            const MapReadResult result = parseMap(std::span(bytes).first(length));
            REQUIRE(result.error == MapError::TruncatedData);
            REQUIRE_FALSE(result.message.empty());
            REQUIRE(result.file.tiles.empty());
        }
    }

}

TEST_CASE("KaM format: 23-byte records, footer skipped, old ADDN numbering", "[data][map]") {
    std::vector<FileTile> tiles = plainTiles(6);
    tiles[0].terrain = 200;
    tiles[0].rotation = 6;
    tiles[0].height = 255;
    tiles[0].object = 61;
    tiles[5].rotation = 3;
    KaMMap map = kamMap(3, 2);
    map.chunk = addnChunk({0, 4, 23, 28, 29, -3});

    const MapReadResult result = parseMap(build(map, tiles));
    REQUIRE(result.ok());
    CHECK(result.message.empty());
    const auto& file = result.file;
    CHECK(file.format == MapFormat::KaM);
    CHECK(file.revision == 0);
    CHECK(file.verticesX == 3);
    CHECK(file.verticesY == 2);
    REQUIRE(file.tiles.size() == 6);

    const MapTile& first = file.tileAt(0, 0);
    CHECK(first.terrain == 200);
    CHECK(first.rotation == 2);
    CHECK(first.height == 255);
    CHECK(first.object == 61);
    CHECK_FALSE(first.isCustom);
    CHECK(first.overlay == 0);
    CHECK(first.blending == kMapDefaultBlending);
    CHECK(first.layerCount == 0);
    CHECK(file.tileAt(2, 1).terrain == 6);
    CHECK(file.tileAt(2, 1).rotation == 3);
    CHECK(file.tileAt(1, 1).height == 40);
    CHECK(file.tileAt(1, 1).object == kMapObjectNone);

    // Custom, GrassSand1, Water, Lava; 29 and negatives have no old meaning.
    CHECK(file.vertexKinds == std::vector<std::uint8_t>{0, 5, 27, 29, 0, 0});
}

TEST_CASE("KaM format without ADDN chunk ignores what follows the footer", "[data][map]") {
    KaMMap map = kamMap(2, 2);
    map.footerEntries = 0;
    map.trailing = "ADDX";
    const MapReadResult result = parseMap(build(map, plainTiles(4)));
    REQUIRE(result.ok());
    CHECK(result.file.vertexKinds.empty());

    KaMMap otherSubtype = kamMap(2, 2);
    otherSubtype.chunk = addnChunk({1, 1, 1, 1});
    otherSubtype.chunk->subtype = "TILF";
    const MapReadResult other = parseMap(build(otherSubtype, plainTiles(4)));
    REQUIRE(other.ok());
    CHECK(other.file.vertexKinds.empty());
}

TEST_CASE("Remake format: current revision with overlay, layers and ADDN", "[data][map]") {
    std::vector<FileTile> tiles = plainTiles(4);
    // Corner 0 -> base, 1 -> layer 0, 2 -> layer 1, 3 -> layer 0.
    tiles[0] = layeredTile(0b01'10'01'00, 15, {{genInfo(10, 0, 4, 2), 7}, {genInfo(27, 1, 5, 6), 2}});
    tiles[0].terrain = 600;
    tiles[0].rotation = 5;
    tiles[0].height = 150;
    tiles[0].object = 300;
    tiles[0].isCustom = true;
    tiles[0].overlay = 5;
    tiles[3] = layeredTile(0b11'10'01'00, 0,
                           {{genInfo(1, 0, 1, 1), 0}, {genInfo(2, 0, 1, 1), 1}, {genInfo(3, 0, 1, 1), 3}});
    tiles[3].overlay = 1;
    RemakeMap map = remakeMap(2, 2);
    map.chunk = addnChunk({1, 29, 30, -1});

    const MapReadResult result = parseMap(build(map, tiles));
    REQUIRE(result.ok());
    const auto& file = result.file;
    CHECK(file.format == MapFormat::Remake);
    CHECK(file.revision == 16397);

    const MapTile& t0 = file.tileAt(0, 0);
    CHECK(t0.terrain == 600);
    CHECK(t0.rotation == 1);
    CHECK(t0.height == 150);
    CHECK(t0.object == 300);
    CHECK(t0.isCustom);
    CHECK(t0.overlay == 5);
    CHECK(t0.blending == 15);
    REQUIRE(t0.layerCount == 2);
    CHECK(t0.layers[0] == MapLayer{genInfo(10, 0, 4, 2), 3, 0b1010});
    CHECK(t0.layers[1] == MapLayer{genInfo(27, 1, 5, 6), 2, 0b0100});
    CHECK(t0.layers[2] == MapLayer{});

    const MapTile& t1 = file.tileAt(1, 0);
    CHECK(t1.layerCount == 0);
    CHECK(t1.blending == kMapDefaultBlending);

    const MapTile& t3 = file.tileAt(1, 1);
    REQUIRE(t3.layerCount == 3);
    CHECK(t3.blending == 0);
    CHECK(t3.overlay == 1);
    CHECK(t3.layers[0].corners == 0b0010);
    CHECK(t3.layers[1].corners == 0b0100);
    CHECK(t3.layers[2].corners == 0b1000);
    CHECK(t3.layers[2].rotation == 3);

    CHECK(file.vertexKinds == std::vector<std::uint8_t>{1, 29, 0, 0});
}

TEST_CASE("Remake format: revision thresholds 10968 and 10745", "[data][map]") {
    FileTile layered = layeredTile(0b01'01'00'00, 3, {{genInfo(8, 0, 3, 1), 1}});
    layered.terrain = 9;
    layered.height = 30;
    layered.overlay = 4;

    SECTION("10969 has the overlay byte") {
        const auto result = parseMap(build(remakeMap(1, 1, 10969), {layered}));
        REQUIRE(result.ok());
        CHECK(result.file.tiles[0].overlay == 4);
        CHECK(result.file.tiles[0].blending == 3);
    }
    SECTION("10968 has blending but no overlay") {
        const auto result = parseMap(build(remakeMap(1, 1, 10968), {layered}));
        REQUIRE(result.ok());
        const MapTile& tile = result.file.tiles[0];
        CHECK(tile.overlay == 0);
        CHECK(tile.blending == 3);
        CHECK(tile.layers[0] == MapLayer{genInfo(8, 0, 3, 1), 1, 0b1100});
    }
    SECTION("10746 stores genInfo") {
        const auto result = parseMap(build(remakeMap(1, 1, 10746), {layered}));
        REQUIRE(result.ok());
        CHECK(result.file.tiles[0].layers[0].genInfo == genInfo(8, 0, 3, 1));
        CHECK(result.file.tiles[0].blending == 3);
    }
    SECTION("10745 stores legacy sprite ids and no blending") {
        FileTile legacy = layered;
        legacy.layers = {{4998, 2}, {5445, 1}};
        legacy.corners = 0b10'01'00'00;
        const auto result = parseMap(build(remakeMap(2, 1, 10745), {legacy, plainTiles(1)[0]}));
        REQUIRE(result.ok());
        const MapTile& tile = result.file.tiles[0];
        CHECK(tile.overlay == 0);
        CHECK(tile.blending == kMapDefaultBlending);
        CHECK(tile.layers[0] == MapLayer{genInfo(1, 0, 1, 1), 2, 0b0100});
        CHECK(tile.layers[1] == MapLayer{genInfo(29, 0, 5, 4), 1, 0b1000});
        CHECK(result.file.tiles[1].terrain == 1);
    }
    SECTION("legacy id outside the generated range is an error") {
        FileTile legacy = layered;
        legacy.layers = {{4997, 0}};
        const auto result = parseMap(build(remakeMap(1, 1, 900), {legacy}));
        CHECK(result.error == MapError::InvalidValue);
        CHECK(result.message.find("4997") != std::string::npos);
    }
}

TEST_CASE("Legacy layer ids map to canonical genInfo", "[data][map]") {
    CHECK(legacyLayerIdToGenInfo(4998) == genInfo(1, 0, 1, 1));
    CHECK(legacyLayerIdToGenInfo(4998 + 3) == genInfo(1, 0, 1, 4));
    CHECK(legacyLayerIdToGenInfo(4998 + 4) == genInfo(1, 0, 3, 1));
    CHECK(legacyLayerIdToGenInfo(4998 + 15) == genInfo(1, 0, 5, 4));
    // Kind index 13 is Ice (14); index 14 skips SnowOnGrass (15) and is SnowOnDirt (16).
    CHECK(legacyLayerIdToGenInfo(4998 + 13 * 16) == genInfo(14, 0, 1, 1));
    CHECK(legacyLayerIdToGenInfo(4998 + 14 * 16) == genInfo(16, 0, 1, 1));
    CHECK(legacyLayerIdToGenInfo(5445) == genInfo(29, 0, 5, 4));
    CHECK_FALSE(legacyLayerIdToGenInfo(4997).has_value());
    CHECK_FALSE(legacyLayerIdToGenInfo(5446).has_value());
    CHECK_FALSE(legacyLayerIdToGenInfo(0).has_value());
}

TEST_CASE("Truncated map files are errors, not crashes", "[data][map]") {
    std::vector<FileTile> tiles = plainTiles(4);
    tiles[1].corners = 0b00'00'00'01;
    tiles[1].layers = {{genInfo(2, 0, 1, 1), 0}};

    SECTION("Remake, current revision") {
        requireAllPrefixesTruncated(build(remakeMap(2, 2), tiles));
    }
    SECTION("Remake, legacy revision") {
        tiles[1].layers[0].stored = 5000;
        requireAllPrefixesTruncated(build(remakeMap(2, 2, 10000), tiles));
    }
    SECTION("KaM") {
        requireAllPrefixesTruncated(build(kamMap(2, 2), tiles));
    }
    SECTION("ADDN chunk cut inside its data") {
        RemakeMap map = remakeMap(2, 2);
        map.chunk = addnChunk({1, 2, 3, 4});
        auto bytes = build(map, tiles);
        bytes.pop_back();
        const auto result = parseMap(bytes);
        CHECK(result.error == MapError::TruncatedData);
        CHECK(result.message.find("ADDN") != std::string::npos);
    }
}

TEST_CASE("Invalid map contents are reported with a description", "[data][map]") {
    std::vector<FileTile> tiles = plainTiles(4);

    SECTION("more than three layers") {
        tiles[2].layers.resize(4);
        const auto result = parseMap(build(remakeMap(2, 2), tiles));
        CHECK(result.error == MapError::TooManyLayers);
        CHECK(result.message.find("x 0, y 1") != std::string::npos);
        CHECK(result.file.tiles.empty());
    }
    SECTION("mapDataSize differs from the records") {
        RemakeMap map = remakeMap(2, 2);
        map.mapDataSize = 37;
        CHECK(parseMap(build(map, tiles)).error == MapError::DataSizeMismatch);
    }
    SECTION("overlay out of range") {
        tiles[1].overlay = 6;
        CHECK(parseMap(build(remakeMap(2, 2), tiles)).error == MapError::InvalidValue);
    }
    SECTION("corner owned by a layer the tile does not have") {
        tiles[0] = layeredTile(0b00'00'10'00, 0, {{genInfo(2, 0, 1, 1), 0}});
        CHECK(parseMap(build(remakeMap(2, 2), tiles)).error == MapError::InvalidValue);
    }
    SECTION("size out of range") {
        CHECK(parseMap(build(remakeMap(257, 1), {})).error == MapError::InvalidSize);
        CHECK(parseMap(build(kamMap(2, 0), {})).error == MapError::InvalidSize);
        CHECK(parseMap(build(kamMap(-3, 2), {})).error == MapError::InvalidSize);
    }
    SECTION("revision not r<positive number>") {
        for (const std::u16string text : {u"", u"r", u"r0", u"r12a", u"r-5", u"r99999999999"}) {
            RemakeMap map = remakeMap(2, 2);
            map.revisionText = text;
            CHECK(parseMap(build(map, tiles)).error == MapError::InvalidRevision);
        }
        // The first character is not checked, as in KaM Remake.
        RemakeMap map = remakeMap(2, 2);
        map.revisionText = u"x16397";
        const auto result = parseMap(build(map, tiles));
        REQUIRE(result.ok());
        CHECK(result.file.revision == 16397);
    }
    SECTION("negative KaM footer count") {
        KaMMap map = kamMap(2, 2);
        map.footerEntries = -1;
        CHECK(parseMap(build(map, tiles)).error == MapError::InvalidValue);
    }
}

TEST_CASE("readMap reports a missing file", "[data][map]") {
    const auto result = kr::data::readMap("this/file/does/not/exist.map");
    CHECK(result.error == MapError::CannotReadFile);
    CHECK_FALSE(result.message.empty());
}
