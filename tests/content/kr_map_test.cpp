#include <kr/content/kr_map.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/deflate.hpp>
#include <kr/data/json.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>

namespace {

    namespace fs = std::filesystem;
    using kr::content::MapDocument;
    using kr::content::MapError;
    using kr::sim::TerrainKind;

    constexpr std::int32_t kWidth = 5;
    constexpr std::int32_t kHeight = 3;

    const std::vector<kr::data::TileDefinition> kTiles(300);
    const kr::content::KrMapRules kRules{.tiles = kTiles};

    fs::path freshDir(const char* name) {
        const fs::path dir = fs::temp_directory_path() / name;
        fs::remove_all(dir);
        fs::create_directories(dir);
        return dir;
    }

    void writeFile(const fs::path& path, std::string_view text) {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    std::string readFile(const fs::path& path) {
        auto text = kr::data::readTextFile(path);
        REQUIRE(text);
        return *text;
    }

    MapDocument documentOf(kr::sim::Terrain terrain) {
        return {.map = {.terrain = std::move(terrain),
                        .look = {},
                        .houses = {},
                        .playerColors = {},
                        .units = {},
                        .groups = {},
                        .groupOrders = {},
                        .alliances = {},
                        .houseLocks = {},
                        .fields = {}}};
    }

    // Every layer holds something other than its default, a Custom vertex and a tile without a saved look
    // included.
    MapDocument makeDocument() {
        kr::sim::Terrain terrain(kWidth, kHeight);
        for (std::int32_t y = 0; y <= kHeight; ++y) {
            for (std::int32_t x = 0; x <= kWidth; ++x) {
                terrain.setVertexHeight(x, y, static_cast<std::uint8_t>(x * 40 + y));
                terrain.setVertexKind(x, y, static_cast<TerrainKind>((x + y) % 5));
            }
        }
        terrain.setTileObject(1, 1, 7);
        terrain.setTileOverlay(2, 1, kr::sim::TileOverlay::Road);
        terrain.setDeposit(3, 1, kr::sim::encodeDeposit({kr::data::DepositResource::Iron, 3, false}));
        terrain.setTileBase(4, 2, kr::sim::kTileBaseSet | 0x03);
        terrain.setMineSite(0, 2, kr::sim::kMineSiteGold);

        MapDocument document = documentOf(std::move(terrain));
        auto& look = document.map.look;
        look.looks.resize(kWidth * kHeight);
        look.looks[0].baseTile = 0xFFFF;
        look.looks[1] = {.baseTile = 299,
                         .rotation = 3,
                         .blendingLvl = 15,
                         .layers = {{{.kind = 2, .maskImage = 19, .rotation = 3, .corners = 15}}}};
        look.kindSnapshot.assign((kWidth + 1) * (kHeight + 1), 4);
        return document;
    }

    void checkSame(const MapDocument& a, const MapDocument& b) {
        const auto& left = a.map.terrain;
        const auto& right = b.map.terrain;
        REQUIRE(left.width() == right.width());
        REQUIRE(left.height() == right.height());
        CHECK(std::ranges::equal(left.heights(), right.heights()));
        CHECK(std::ranges::equal(left.kinds(), right.kinds()));
        CHECK(std::ranges::equal(left.objects(), right.objects()));
        CHECK(std::ranges::equal(left.overlays(), right.overlays()));
        CHECK(std::ranges::equal(left.locks(), right.locks()));
        CHECK(std::ranges::equal(left.tileBases(), right.tileBases()));
        CHECK(std::ranges::equal(left.mineSites(), right.mineSites()));
        CHECK(std::ranges::equal(left.deposits(), right.deposits()));
        CHECK(a.map.look.looks == b.map.look.looks);
        CHECK(a.map.look.kindSnapshot == b.map.look.kindSnapshot);
        CHECK(right.tileWrites().empty());
        CHECK(right.vertexWrites().empty());
    }

    struct Layer {
        std::string name;
        std::vector<std::byte> raw;
        std::uint32_t rawSize = 0;
        std::vector<std::byte> stream; // used instead of compressing `raw` when not empty
    };

    // A written pair taken apart, to be broken and put together again.
    struct Parts {
        std::uint32_t magic = 0;
        std::uint32_t version = 0;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::vector<Layer> layers;
        std::string trailing;
        std::string json; // "{hash}" stands for the hash of the layer file
        std::optional<std::uint16_t> layerCount;

        Layer& layer(std::string_view name) {
            const auto it = std::ranges::find(layers, name, &Layer::name);
            REQUIRE(it != layers.end());
            return *it;
        }

        std::string layerFile() const {
            kr::core::BinaryWriter writer;
            writer.writeHeader(magic, version);
            writer.writeU32(width);
            writer.writeU32(height);
            writer.writeU16(layerCount.value_or(static_cast<std::uint16_t>(layers.size())));
            for (const Layer& entry : layers) {
                writer.writeString(entry.name);
                writer.writeU32(entry.rawSize);
                writer.writeBytes(entry.stream.empty() ? kr::data::deflate(entry.raw) : entry.stream);
            }
            const auto& bytes = writer.buffer();
            return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()) + trailing;
        }

        // Writes the pair and returns the path of the .krmap.
        fs::path write(const fs::path& dir) const {
            const std::string file = layerFile();
            kr::core::StateHasher hasher;
            hasher.addBytes(std::as_bytes(std::span(file.data(), file.size())));
            char hash[17];
            std::snprintf(hash, sizeof(hash), "%016llx", static_cast<unsigned long long>(hasher.value()));
            std::string text = json;
            if (const auto at = text.find("{hash}"); at != std::string::npos) {
                text.replace(at, 6, hash);
            }
            writeFile(dir / "m.krlayers", file);
            writeFile(dir / "m.krmap", text);
            return dir / "m.krmap";
        }
    };

    Parts takeApart(const fs::path& dir) {
        const std::string file = readFile(dir / "m.krlayers");
        kr::core::BinaryReader reader(std::as_bytes(std::span(file.data(), file.size())));
        Parts parts;
        parts.magic = reader.readU32();
        parts.version = reader.readU32();
        parts.width = reader.readU32();
        parts.height = reader.readU32();
        parts.layers.resize(reader.readU16());
        for (Layer& layer : parts.layers) {
            layer.name = reader.readString();
            layer.rawSize = reader.readU32();
            auto inflated = kr::data::inflate(reader.readBytes(), layer.rawSize);
            REQUIRE(inflated.ok());
            layer.raw = std::move(inflated.bytes);
        }
        REQUIRE(reader.ok());
        parts.json = R"({"formatVersion": 1, "size": [5, 3], "layersHash": "{hash}"})";
        return parts;
    }

    struct Broken {
        const char* rule;
        MapError error;
        std::function<void(Parts&)> apply;
    };

    std::function<void(Parts&)> json(std::string text) {
        return [text = std::move(text)](Parts& parts) { parts.json = text; };
    }

    std::function<void(Parts&)> byteOf(const char* layer, std::size_t at, int value) {
        return [=](Parts& parts) { parts.layer(layer).raw.at(at) = static_cast<std::byte>(value); };
    }

    std::function<void(Parts&)> without(std::string name) {
        return [name = std::move(name)](Parts& parts) {
            std::erase_if(parts.layers, [&](const Layer& layer) { return layer.name == name; });
        };
    }

}

TEST_CASE("a map reads back as written and writes the same bytes again", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_round_trip");
    const bool withLook = GENERATE_COPY(true, false);
    MapDocument document = makeDocument();
    if (!withLook) {
        document.map.look = {};
        // Custom needs a look.
        for (std::int32_t y = 0; y <= kHeight; ++y) {
            for (std::int32_t x = 0; x <= kWidth; ++x) {
                if (document.map.terrain.kindAt(x, y) == TerrainKind::Custom) {
                    document.map.terrain.setVertexKind(x, y, TerrainKind::Grass);
                }
            }
        }
        // The kind writes cleared the base override and mine site of the tiles around them.
        document.map.terrain.setTileBase(4, 2, kr::sim::kTileBaseSet | 0x03);
        document.map.terrain.setMineSite(0, 2, kr::sim::kMineSiteGold);
        document.map.terrain.clearTileWrites();
        document.map.terrain.clearVertexWrites();
    }
    REQUIRE(kr::content::writeKrMap(dir / "first", "m", document, kRules).empty());

    const auto read = kr::content::readKrMap(dir / "first" / "m.krmap", kRules);
    REQUIRE(read.ok());
    CHECK(read.issues.empty());
    checkSame(document, *read.document);

    REQUIRE(kr::content::writeKrMap(dir / "second", "m", *read.document, kRules).empty());
    for (const char* file : {"m.krmap", "m.krlayers"}) {
        CHECK(readFile(dir / "first" / file) == readFile(dir / "second" / file));
    }
}

TEST_CASE("a broken map file is refused with its error", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_broken");
    REQUIRE(kr::content::writeKrMap(dir, "m", makeDocument(), kRules).empty());
    const Parts valid = takeApart(dir);
    // The harness itself must give a readable pair, or every case below would pass for nothing.
    REQUIRE(kr::content::readKrMap(valid.write(dir), kRules).ok());

    const std::vector<Broken> cases{
        {"not JSON", MapError::BadJson, json("{")},
        {"root", MapError::BadJson, json("[]")},
        {"duplicate key", MapError::BadJson,
         json(R"({"formatVersion": 1, "size": [5, 3], "size": [5, 3], "layersHash": "{hash}"})")},
        {"unknown key", MapError::UnknownKey,
         json(R"({"formatVersion": 1, "size": [5, 3], "layersHash": "{hash}", "sise": 1})")},
        {"no version", MapError::BadValue, json(R"({"size": [5, 3], "layersHash": "{hash}"})")},
        {"version 0", MapError::UnsupportedVersion, json(R"({"formatVersion": 0})")},
        {"newer version", MapError::UnsupportedVersion, json(R"({"formatVersion": 2, "new": 1})")},
        {"size shape", MapError::BadValue, json(R"({"formatVersion": 1, "size": [5], "layersHash": ""})")},
        {"size type", MapError::BadValue,
         json(R"({"formatVersion": 1, "size": [5.5, 3], "layersHash": ""})")},
        {"size 0", MapError::BadSize, json(R"({"formatVersion": 1, "size": [0, 3], "layersHash": ""})")},
        {"size over the edge", MapError::BadSize,
         json(R"({"formatVersion": 1, "size": [5, 1025], "layersHash": ""})")},
        {"no hash", MapError::BadValue, json(R"({"formatVersion": 1, "size": [5, 3]})")},
        {"wrong hash", MapError::LayerMismatch,
         json(R"({"formatVersion": 1, "size": [5, 3], "layersHash": "0000000000000000"})")},
        {"another size", MapError::LayerMismatch, [](Parts& p) { p.width = 6; }},
        {"magic", MapError::BadMagic, [](Parts& p) { p.magic ^= 1; }},
        {"layer version", MapError::UnsupportedVersion, [](Parts& p) { p.version = 2; }},
        {"too many layers", MapError::LayerCorrupt,
         [](Parts& p) { p.layerCount = static_cast<std::uint16_t>(65); }},
        {"count over the layers", MapError::LayerCorrupt,
         [](Parts& p) { p.layerCount = static_cast<std::uint16_t>(p.layers.size() + 1); }},
        {"unknown layer", MapError::UnknownLayer, [](Parts& p) { p.layer("object").name = "objects"; }},
        {"repeated layer", MapError::LayerCorrupt, [](Parts& p) { p.layers.push_back(p.layers.front()); }},
        {"trailing bytes", MapError::LayerCorrupt, [](Parts& p) { p.trailing = "x"; }},
        {"declared length", MapError::LayerCorrupt, [](Parts& p) { p.layer("height").rawSize += 1; }},
        {"inflates to more", MapError::LayerCorrupt,
         [](Parts& p) { p.layer("height").raw.resize(1U << 20U); }},
        {"inflates to less", MapError::LayerCorrupt, [](Parts& p) { p.layer("height").raw.pop_back(); }},
        {"not zlib", MapError::LayerCorrupt,
         [](Parts& p) { p.layer("height").stream = {std::byte{1}, std::byte{2}}; }},
        {"missing layer", MapError::MissingLayer, without("mineSite")},
        {"look without kinds", MapError::MissingLayer, without("lookKinds")},
        {"kinds without look", MapError::MissingLayer, without("look")},
        {"kind", MapError::BadValue, byteOf("kind", 1, 30)},
        {"Custom without a look", MapError::BadValue,
         [](Parts& p) {
             without("look")(p);
             without("lookKinds")(p);
         }},
        {"overlay", MapError::BadValue, byteOf("overlay", 0, 7)},
        {"deposit", MapError::BadValue, byteOf("deposit", 0, 0x40)},
        {"tile base", MapError::BadValue, byteOf("tileBase", 0, 1)},
        {"mine site", MapError::BadValue, byteOf("mineSite", 0, 4)},
        {"look tile", MapError::BadValue, byteOf("look", 16 + 1, 2)}, // 299 -> 555
        {"look rotation", MapError::BadValue, byteOf("look", 2, 4)},
        {"look blending", MapError::BadValue, byteOf("look", 3, 16)},
        {"look layer kind", MapError::BadValue, byteOf("look", 4, 30)},
        {"look mask", MapError::BadValue, byteOf("look", 5, 20)},
        {"look layer rotation", MapError::BadValue, byteOf("look", 6, 4)},
        {"look corners", MapError::BadValue, byteOf("look", 7, 16)},
        {"look kinds", MapError::BadValue, byteOf("lookKinds", 0, 30)},
    };
    for (const Broken& broken : cases) {
        INFO(broken.rule);
        Parts parts = valid;
        broken.apply(parts);
        const auto result = kr::content::readKrMap(parts.write(dir), kRules);
        CHECK_FALSE(result.document);
        REQUIRE_FALSE(result.issues.empty());
        CHECK(result.issues.front().error == broken.error);
    }
}

TEST_CASE("a cut, missing or oversized map file is refused", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_cut");
    REQUIRE(kr::content::writeKrMap(dir, "m", makeDocument(), kRules).empty());
    const fs::path krmap = dir / "m.krmap";
    const std::string jsonText = readFile(krmap);
    const std::string layers = readFile(dir / "m.krlayers");
    const auto error = [&] {
        const auto result = kr::content::readKrMap(krmap, kRules);
        REQUIRE_FALSE(result.document);
        REQUIRE_FALSE(result.issues.empty());
        return result.issues.front().error;
    };

    // Without its final line break the JSON is still whole.
    for (std::size_t length = 0; length + 1 < jsonText.size(); ++length) {
        INFO("json cut at " << length);
        writeFile(krmap, std::string_view(jsonText).substr(0, length));
        error();
    }
    writeFile(krmap, jsonText);
    for (std::size_t length = 0; length < layers.size(); ++length) {
        INFO("layers cut at " << length);
        writeFile(dir / "m.krlayers", std::string_view(layers).substr(0, length));
        error();
    }

    fs::resize_file(dir / "m.krlayers", kr::content::kKrMapMaxLayerBytes + 1);
    CHECK(error() == MapError::BadSize);
    fs::remove(dir / "m.krlayers");
    CHECK(error() == MapError::Unreadable);
    fs::resize_file(krmap, kr::content::kKrMapMaxJsonBytes + 1);
    CHECK(error() == MapError::BadSize);
    fs::remove(krmap);
    CHECK(error() == MapError::Unreadable);
}

TEST_CASE("a document the files cannot hold is not written", "[content][kr_map]") {
    const fs::path dir = freshDir("kr_map_refused");
    const std::vector<std::function<void(MapDocument&)>> breakers{
        [](MapDocument& d) { d.map.houses.emplace_back(); },
        [](MapDocument& d) { d.map.playerColors[0].r = 1; },
        [](MapDocument& d) { d.map.terrain.setTileLock(0, 0, kr::sim::TileLock::House); },
        [](MapDocument& d) { d.map.look.looks.pop_back(); },
        [](MapDocument& d) { d.map.look.looks[0].rotation = 4; },
        [](MapDocument& d) { d.map.look = {}; }, // leaves a Custom vertex
    };
    for (std::size_t i = 0; i < breakers.size(); ++i) {
        INFO("breaker " << i);
        MapDocument document = makeDocument();
        breakers[i](document);
        CHECK_FALSE(kr::content::writeKrMap(dir, "m", document, kRules).empty());
    }
    CHECK_FALSE(kr::content::writeKrMap(dir, "a/b", makeDocument(), kRules).empty());
    CHECK(fs::is_empty(dir));
}
