#include "kr_map_json.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/deflate.hpp>
#include <kr/data/json.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/terrain_kind.hpp>

#include <algorithm>
#include <array>
#include <cstdio>
#include <set>
#include <system_error>
#include <utility>

namespace kr::content {

    namespace {

        namespace fs = std::filesystem;

        constexpr std::uint32_t kLayerMagic = 0x4C4D524BU; // "KRML"
        // Tile look base of a tile without a saved look.
        constexpr std::uint16_t kNoSavedLookTile = 0xFFFF;
        constexpr std::size_t kLookBytes = 4 + 4 * data::kTileLookMaxLayers;

        // In the order the file holds them.
        enum Layer : std::size_t {
            kHeight,
            kKind,
            kGround,
            kTarget,
            kObject,
            kOverlay,
            kDeposit,
            kTileBase,
            kMineSite,
            kLook,
            kLookKinds,
            kRoadOwner,
            kTileStyle,
            kLayerCount
        };

        struct LayerSpec {
            std::string_view name;
            bool perVertex;
            std::size_t cellBytes;
            bool required;
        };

        constexpr std::array<LayerSpec, kLayerCount> kLayers{{
            {"height", true, 1, true},
            {"kind", true, 1, true},
            {"ground", true, 1, true},
            {"target", true, 1, true},
            {"object", false, 1, true},
            {"overlay", false, 1, true},
            {"deposit", false, 1, true},
            {"tileBase", false, 1, true},
            {"mineSite", false, 1, true},
            {"look", false, kLookBytes, false},
            {"lookKinds", true, 1, false},
            {"roadOwner", false, 1, false}, // absent: no road has an owner
            {"tileStyle", false, 1, false}, // absent: no tile has a style
        }};

        // Uncompressed; an absent layer is empty.
        using RawLayers = std::array<std::vector<std::byte>, kLayerCount>;

        struct Size {
            std::int32_t width = 0;
            std::int32_t height = 0;

            [[nodiscard]] std::size_t layerBytes(const LayerSpec& spec) const noexcept {
                const std::size_t extra = spec.perVertex ? 1 : 0;
                return (static_cast<std::size_t>(width) + extra) *
                       (static_cast<std::size_t>(height) + extra) * spec.cellBytes;
            }
        };

        std::string layerWhere(std::size_t layer) {
            return "layers/" + std::string(kLayers[layer].name);
        }

        std::uint8_t toByte(std::byte value) {
            return std::to_integer<std::uint8_t>(value);
        }

        std::vector<std::byte> toBytes(std::span<const std::uint8_t> values) {
            const auto bytes = std::as_bytes(values);
            return {bytes.begin(), bytes.end()};
        }

        std::uint64_t hashOf(std::span<const std::byte> bytes) {
            core::StateHasher hasher;
            hasher.addBytes(bytes);
            return hasher.value();
        }

        std::string hashText(std::uint64_t hash) {
            std::array<char, 17> text{};
            std::snprintf(text.data(), text.size(), "%016llx", static_cast<unsigned long long>(hash));
            return std::string(text.data());
        }

        bool isValidLook(std::span<const std::byte> record, std::size_t tileCount) {
            core::BinaryReader reader(record);
            const std::uint16_t base = reader.readU16();
            bool valid = base == kNoSavedLookTile || base < tileCount;
            valid = reader.readU8() < 4 && valid; // rotation
            valid = reader.readU8() <= data::kTileLookMaxBlending && valid;
            for (std::size_t i = 0; i < data::kTileLookMaxLayers; ++i) {
                valid = sim::isValidTerrainKind(reader.readU8()) && valid;
                valid = reader.readU8() < data::kMaskImageCount && valid;
                valid = reader.readU8() < 4 && valid;  // rotation
                valid = reader.readU8() < 16 && valid; // one bit per corner
            }
            return valid && reader.ok();
        }

        bool isValidCell(std::size_t layer, std::span<const std::byte> cell, bool hasLook,
                         const KrMapRules& rules) {
            const std::uint8_t value = toByte(cell.front());
            switch (layer) {
            case kKind:
            case kGround:
                // Only a saved look can draw a Custom vertex, and mining turns ground into a vertex kind.
                return sim::isValidTerrainKind(value) &&
                       (hasLook || value != static_cast<std::uint8_t>(sim::TerrainKind::Custom));
            case kLookKinds:
                return sim::isValidTerrainKind(value);
            case kOverlay:
                return value <= sim::kTileOverlayMax;
            case kDeposit:
                return sim::isValidDeposit(value);
            case kTileBase:
                return sim::isValidTileBase(value);
            case kMineSite:
                return (value & ~sim::kMineSiteMask) == 0;
            case kRoadOwner:
                return value == sim::kRoadOwnerNone || value < kMaxPlayers;
            case kTileStyle:
                return data::isValidTileStyle(value);
            case kLook:
                return isValidLook(cell, rules.tiles.size());
            default:
                return true; // every byte is a height, a target and a map object
            }
        }

        // One issue per layer that holds an invalid cell. Layer lengths must be whole cells.
        void checkValues(const RawLayers& layers, const KrMapRules& rules, std::vector<MapIssue>& issues) {
            const bool hasLook = !layers[kLook].empty();
            for (std::size_t layer = 0; layer < kLayerCount; ++layer) {
                const std::size_t cellBytes = kLayers[layer].cellBytes;
                for (std::size_t at = 0; at < layers[layer].size(); at += cellBytes) {
                    const auto cell = std::span(layers[layer]).subspan(at, cellBytes);
                    if (!isValidCell(layer, cell, hasLook, rules)) {
                        issues.push_back({MapError::BadValue, layerWhere(layer),
                                          "invalid value in cell " + std::to_string(at / cellBytes)});
                        break;
                    }
                }
            }
        }

        std::vector<std::byte> encodeLooks(const std::vector<data::TileLook>& looks) {
            core::BinaryWriter writer;
            for (const data::TileLook& look : looks) {
                writer.writeU16(look.baseTile);
                writer.writeU8(look.rotation);
                writer.writeU8(look.blendingLvl);
                for (const data::TileLayerLook& layer : look.layers) {
                    writer.writeU8(layer.kind);
                    writer.writeU8(layer.maskImage);
                    writer.writeU8(layer.rotation);
                    writer.writeU8(layer.corners);
                }
            }
            return writer.takeBuffer();
        }

        std::vector<data::TileLook> decodeLooks(std::span<const std::byte> bytes) {
            core::BinaryReader reader(bytes);
            std::vector<data::TileLook> looks(bytes.size() / kLookBytes);
            for (data::TileLook& look : looks) {
                look.baseTile = reader.readU16();
                look.rotation = reader.readU8();
                look.blendingLvl = reader.readU8();
                for (data::TileLayerLook& layer : look.layers) {
                    layer.kind = reader.readU8();
                    layer.maskImage = reader.readU8();
                    layer.rotation = reader.readU8();
                    layer.corners = reader.readU8();
                }
            }
            return looks;
        }

        RawLayers encodeLayers(const OriginalMap& map) {
            const sim::Terrain& terrain = map.terrain;
            RawLayers layers;
            layers[kHeight] = toBytes(terrain.heights());
            layers[kKind] = toBytes(terrain.kinds());
            layers[kGround] = toBytes(terrain.ground());
            layers[kTarget] = toBytes(terrain.target());
            layers[kObject] = toBytes(terrain.objects());
            layers[kOverlay] = toBytes(terrain.overlays());
            layers[kDeposit] = toBytes(terrain.deposits());
            layers[kTileBase] = toBytes(terrain.tileBases());
            layers[kMineSite] = toBytes(terrain.mineSites());
            layers[kLook] = encodeLooks(map.look.looks);
            layers[kLookKinds] = toBytes(map.look.kindSnapshot);
            if (std::ranges::any_of(terrain.roadOwners(),
                                    [](std::uint8_t owner) { return owner != sim::kRoadOwnerNone; })) {
                layers[kRoadOwner] = toBytes(terrain.roadOwners());
            }
            if (std::ranges::any_of(map.look.styles, [](std::uint8_t style) { return style != 0; })) {
                layers[kTileStyle] = toBytes(map.look.styles);
            }
            return layers;
        }

        MapDocument emptyDocument() {
            return {.map = {.terrain = sim::Terrain(1, 1),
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

        // Fills the terrain and look of `document`. Precondition: the layers have the lengths of `size` and
        // passed checkValues().
        void decodeTerrain(Size size, const RawLayers& layers, MapDocument& document) {
            sim::Terrain terrain(size.width, size.height);
            // Kinds first: a kind write clears the base override and mine sites of the tiles around it.
            for (std::int32_t y = 0; y <= size.height; ++y) {
                for (std::int32_t x = 0; x <= size.width; ++x) {
                    const std::size_t i = terrain.vertexIndex(x, y);
                    terrain.setVertexHeight(x, y, toByte(layers[kHeight][i]));
                    terrain.setVertexKind(x, y, static_cast<sim::TerrainKind>(toByte(layers[kKind][i])));
                    terrain.setVertexGround(x, y, static_cast<sim::TerrainKind>(toByte(layers[kGround][i])));
                    terrain.setVertexTarget(x, y, toByte(layers[kTarget][i]));
                }
            }
            for (std::int32_t y = 0; y < size.height; ++y) {
                for (std::int32_t x = 0; x < size.width; ++x) {
                    const std::size_t i = terrain.tileIndex(x, y);
                    terrain.setTileObject(x, y, toByte(layers[kObject][i]));
                    terrain.setTileOverlay(x, y, static_cast<sim::TileOverlay>(toByte(layers[kOverlay][i])));
                    terrain.setDeposit(x, y, toByte(layers[kDeposit][i]));
                    terrain.setTileBase(x, y, toByte(layers[kTileBase][i]));
                    terrain.setMineSite(x, y, toByte(layers[kMineSite][i]));
                    if (!layers[kRoadOwner].empty()) {
                        terrain.setRoadOwner(x, y, toByte(layers[kRoadOwner][i]));
                    }
                }
            }
            // Building the terrain is not a change of it.
            terrain.clearTileWrites();
            terrain.clearVertexWrites();

            data::SavedTerrainLook look;
            look.looks = decodeLooks(layers[kLook]);
            look.kindSnapshot.reserve(layers[kLookKinds].size());
            for (const std::byte kind : layers[kLookKinds]) {
                look.kindSnapshot.push_back(toByte(kind));
            }
            for (const std::byte style : layers[kTileStyle]) {
                look.styles.push_back(toByte(style));
            }
            document.map.terrain = std::move(terrain);
            document.map.look = std::move(look);
        }

        std::vector<std::byte> encodeLayerFile(const OriginalMap& map) {
            const RawLayers layers = encodeLayers(map);
            const auto present = std::ranges::count_if(layers, [](const auto& raw) { return !raw.empty(); });
            core::BinaryWriter writer;
            writer.writeHeader(kLayerMagic, kKrMapFormatVersion);
            writer.writeU32(static_cast<std::uint32_t>(map.terrain.width()));
            writer.writeU32(static_cast<std::uint32_t>(map.terrain.height()));
            writer.writeU16(static_cast<std::uint16_t>(present));
            for (std::size_t layer = 0; layer < kLayerCount; ++layer) {
                if (layers[layer].empty()) {
                    continue;
                }
                writer.writeString(kLayers[layer].name);
                writer.writeU32(static_cast<std::uint32_t>(layers[layer].size()));
                writer.writeBytes(data::deflate(layers[layer]));
            }
            return writer.takeBuffer();
        }

        // What the JSON file holds: what it says about the layer file, and the map's content.
        struct Manifest {
            std::uint32_t version = 0;
            Size size;
            std::string layersHash;
            MapDocument content = emptyDocument(); // without terrain and look
        };

        // The format nests its values far less deeply.
        constexpr int kMaxJsonDepth = 16;

        // Refuses a repeated key in any object, which the readers would silently take the first of.
        std::optional<MapIssue> checkTree(const data::JsonValue& value, const std::string& where, int depth) {
            if (!value.isObject() && !value.isArray()) {
                return std::nullopt;
            }
            if (depth > kMaxJsonDepth) {
                return MapIssue{MapError::BadJson, where, "nested too deeply"};
            }
            const auto inside = [&](std::string_view part) {
                return where.empty() ? std::string(part) : where + "/" + std::string(part);
            };
            std::set<std::string_view> keys;
            for (const data::JsonMember& member : value.members()) {
                if (!keys.insert(member.key).second) {
                    return MapIssue{MapError::BadJson, inside(member.key), "duplicate key"};
                }
                if (auto issue = checkTree(member.value, inside(member.key), depth + 1)) {
                    return issue;
                }
            }
            const std::vector<data::JsonValue> elements = value.elements();
            for (std::size_t i = 0; i < elements.size(); ++i) {
                if (auto issue = checkTree(elements[i], inside(std::to_string(i)), depth + 1)) {
                    return issue;
                }
            }
            return std::nullopt;
        }

        // The version, the keys of the root and the size.
        std::optional<MapIssue> checkRoot(const data::JsonValue& root, Manifest& manifest) {
            if (!root.isObject()) {
                return MapIssue{MapError::BadJson, "json", "the root is not an object"};
            }
            if (auto issue = checkTree(root, {}, 0)) {
                return issue;
            }
            // Before the keys: a newer version may have keys this one does not know.
            const auto version = root.find("formatVersion").asUint64();
            if (!version) {
                return MapIssue{MapError::BadValue, "formatVersion", "not a whole number"};
            }
            if (*version < 1 || *version > kKrMapFormatVersion) {
                return MapIssue{MapError::UnsupportedVersion, "formatVersion", "unsupported version"};
            }
            manifest.version = static_cast<std::uint32_t>(*version);
            for (const data::JsonMember& member : root.members()) {
                if (member.key != "formatVersion" && member.key != "size" && member.key != "layersHash" &&
                    !detail::isSectionKey(member.key)) {
                    return MapIssue{MapError::UnknownKey, std::string(member.key), "unknown key"};
                }
            }

            const data::JsonValue size = root.find("size");
            if (!size.isArray() || size.size() != 2) {
                return MapIssue{MapError::BadValue, "size", "expected [width, height]"};
            }
            const std::vector<data::JsonValue> edges = size.elements();
            const auto width = edges[0].asInt64();
            const auto height = edges[1].asInt64();
            if (!width || !height) {
                return MapIssue{MapError::BadValue, "size", "expected [width, height]"};
            }
            if (*width < 1 || *width > sim::Terrain::kMaxEdge || *height < 1 ||
                *height > sim::Terrain::kMaxEdge) {
                return MapIssue{MapError::BadSize, "size", "map edge out of range"};
            }
            manifest.size = {static_cast<std::int32_t>(*width), static_cast<std::int32_t>(*height)};
            return std::nullopt;
        }

        std::optional<MapIssue> parseManifest(std::string_view text, const KrMapRules& rules,
                                              Manifest& manifest) {
            const data::JsonParseResult parsed = data::parseJson(text);
            if (!parsed.ok()) {
                return MapIssue{MapError::BadJson, "json", parsed.error.toString()};
            }
            const data::JsonValue root = parsed.document.root();
            if (auto issue = checkRoot(root, manifest)) {
                return issue;
            }
            const auto hash = root.find("layersHash").asString();
            if (!hash) {
                return MapIssue{MapError::BadValue, "layersHash", "not a string"};
            }
            manifest.layersHash = *hash;
            return detail::readSections(root, rules, manifest.content);
        }

        // Checks the whole directory of the file before inflating anything.
        std::optional<MapIssue> parseLayerFile(std::span<const std::byte> bytes, const Manifest& manifest,
                                               RawLayers& layers) {
            const auto corrupt = [](std::string where, std::string message) {
                return MapIssue{MapError::LayerCorrupt, std::move(where), std::move(message)};
            };
            core::BinaryReader reader(bytes);
            const std::uint32_t version = reader.readHeader(kLayerMagic, kKrMapFormatVersion);
            if (reader.error() == core::ReadError::BadMagic) {
                return MapIssue{MapError::BadMagic, "layers", "not a layer file"};
            }
            if (reader.error() == core::ReadError::UnsupportedVersion) {
                return MapIssue{MapError::UnsupportedVersion, "layers", "unsupported version"};
            }
            const std::uint32_t width = reader.readU32();
            const std::uint32_t height = reader.readU32();
            const std::uint16_t count = reader.readU16();
            if (!reader.ok()) {
                return corrupt("layers", "truncated header");
            }
            if (version != manifest.version || width != static_cast<std::uint32_t>(manifest.size.width) ||
                height != static_cast<std::uint32_t>(manifest.size.height)) {
                return MapIssue{MapError::LayerMismatch, "layers",
                                "version or size differs from the .krmap file"};
            }
            if (count > kKrMapMaxLayers) {
                return corrupt("layers", "too many layers");
            }

            std::array<std::optional<std::span<const std::byte>>, kLayerCount> streams;
            for (std::uint16_t i = 0; i < count; ++i) {
                const std::string name = reader.readString();
                const std::uint32_t rawSize = reader.readU32();
                const std::span<const std::byte> stream = reader.readBytes();
                if (!reader.ok()) {
                    return corrupt("layers", "truncated layer");
                }
                const auto spec = std::ranges::find(kLayers, std::string_view(name), &LayerSpec::name);
                if (spec == kLayers.end()) {
                    return MapIssue{MapError::UnknownLayer, "layers/" + name, "unknown layer"};
                }
                const auto layer = static_cast<std::size_t>(spec - kLayers.begin());
                if (streams[layer]) {
                    return corrupt(layerWhere(layer), "repeated layer");
                }
                if (rawSize != manifest.size.layerBytes(*spec)) {
                    return corrupt(layerWhere(layer), "length does not fit the map size");
                }
                streams[layer] = stream;
            }
            if (reader.remaining() != 0) {
                return corrupt("layers", "bytes after the last layer");
            }
            for (std::size_t layer = 0; layer < kLayerCount; ++layer) {
                if (kLayers[layer].required && !streams[layer]) {
                    return MapIssue{MapError::MissingLayer, layerWhere(layer), "missing layer"};
                }
            }
            if (streams[kLook].has_value() != streams[kLookKinds].has_value()) {
                const std::size_t missing = streams[kLook] ? kLookKinds : kLook;
                return MapIssue{MapError::MissingLayer, layerWhere(missing), "missing layer"};
            }

            for (std::size_t layer = 0; layer < kLayerCount; ++layer) {
                if (!streams[layer]) {
                    continue;
                }
                const std::size_t expected = manifest.size.layerBytes(kLayers[layer]);
                data::InflateResult inflated = data::inflate(*streams[layer], expected);
                if (!inflated.ok() || inflated.bytes.size() != expected) {
                    return corrupt(layerWhere(layer), "damaged or of the wrong length");
                }
                if (inflated.inputUsed != streams[layer]->size()) {
                    return corrupt(layerWhere(layer), "bytes after the compressed stream");
                }
                layers[layer] = std::move(inflated.bytes);
            }
            return std::nullopt;
        }

        // Leaves `bytes` empty on failure.
        std::optional<MapIssue> readBounded(const fs::path& path, std::size_t limit, std::string& bytes) {
            const std::string where = path.filename().string();
            std::error_code error;
            const std::uintmax_t size = fs::file_size(path, error);
            if (error) {
                return MapIssue{MapError::Unreadable, where, "cannot read the file"};
            }
            if (size > limit) {
                return MapIssue{MapError::BadSize, where, "the file is too large"};
            }
            auto content = data::readTextFile(path);
            if (!content) {
                return MapIssue{MapError::Unreadable, where, "cannot read the file"};
            }
            bytes = std::move(*content);
            return std::nullopt;
        }

        // Where a save keeps the new layer file until the .krmap naming it has replaced the old one.
        fs::path sideLayerPath(fs::path layerPath) {
            layerPath += ".new";
            return layerPath;
        }

        bool holdsHash(const fs::path& path, std::string_view hash) {
            std::string bytes;
            return !readBounded(path, kKrMapMaxLayerBytes, bytes) &&
                   hashText(hashOf(std::as_bytes(std::span(bytes.data(), bytes.size())))) == hash;
        }

        // Set values of `map` that the files have no place for.
        bool hasUnstoredContent(const OriginalMap& map) {
            return !map.events.events.empty() || map.defaultGoals != DefaultGoals::None;
        }

    }

    bool isKrMapPath(const fs::path& path) {
        // Compared as a path's own characters: a narrow copy of a name outside the code page would throw.
        const auto extension = path.extension().u8string();
        return std::ranges::equal(extension, std::u8string_view(u8".krmap"), [](char8_t a, char8_t b) {
            return (a >= u8'A' && a <= u8'Z' ? static_cast<char8_t>(a - u8'A' + u8'a') : a) == b;
        });
    }

    fs::path krMapLayerPath(const fs::path& krmapPath) {
        fs::path layerPath = fs::path(krmapPath).replace_extension(".krlayers");
        fs::path sidePath = sideLayerPath(layerPath);
        std::error_code error;
        if (!fs::is_regular_file(sidePath, error)) {
            return layerPath;
        }
        std::string json;
        if (readBounded(krmapPath, kKrMapMaxJsonBytes, json)) {
            return layerPath;
        }
        const data::JsonParseResult parsed = data::parseJson(json);
        if (!parsed.ok() || !parsed.document.root().isObject()) {
            return layerPath;
        }
        const auto hash = parsed.document.root().find("layersHash").asString();
        if (!hash || holdsHash(layerPath, *hash) || !holdsHash(sidePath, *hash)) {
            return layerPath;
        }
        return sidePath;
    }

    std::optional<KrMapSummary> readKrMapSummary(const fs::path& krmapPath,
                                                 std::span<const data::Rgb8> playerColors) {
        std::string json;
        if (readBounded(krmapPath, kKrMapMaxJsonBytes, json)) {
            return std::nullopt;
        }
        const data::JsonParseResult parsed = data::parseJson(json);
        if (!parsed.ok()) {
            return std::nullopt;
        }
        const data::JsonValue root = parsed.document.root();
        Manifest manifest;
        if (checkRoot(root, manifest) || detail::readSummarySections(root, playerColors, manifest.content)) {
            return std::nullopt;
        }
        MapDocument& content = manifest.content;
        return KrMapSummary{.width = manifest.size.width,
                            .height = manifest.size.height,
                            .meta = std::move(content.meta),
                            .fightMode = content.map.fightMode,
                            .playerColors = content.map.playerColors,
                            .alliances = std::move(content.map.alliances)};
    }

    KrMapReadResult readKrMap(const fs::path& krmapPath, const KrMapRules& rules) {
        const auto failed = [](MapIssue issue) {
            return KrMapReadResult{.document = std::nullopt, .issues = {std::move(issue)}};
        };
        std::string json;
        if (auto issue = readBounded(krmapPath, kKrMapMaxJsonBytes, json)) {
            return failed(std::move(*issue));
        }
        Manifest manifest;
        if (auto issue = parseManifest(json, rules, manifest)) {
            return failed(std::move(*issue));
        }
        std::string file;
        if (auto issue = readBounded(krMapLayerPath(krmapPath), kKrMapMaxLayerBytes, file)) {
            return failed(std::move(*issue));
        }
        const auto bytes = std::as_bytes(std::span(file.data(), file.size()));
        RawLayers layers;
        if (auto issue = parseLayerFile(bytes, manifest, layers)) {
            return failed(std::move(*issue));
        }
        std::vector<MapIssue> issues;
        checkValues(layers, rules, issues);
        if (!issues.empty()) {
            return {.document = std::nullopt, .issues = std::move(issues)};
        }
        // Last, so that damage inside the layer file is reported as what it is.
        if (hashText(hashOf(bytes)) != manifest.layersHash) {
            return failed({MapError::LayerMismatch, "layersHash", "the layer file does not match its hash"});
        }
        decodeTerrain(manifest.size, layers, manifest.content);
        issues = validateMap(manifest.content, rules);
        if (!issues.empty()) {
            return {.document = std::nullopt, .issues = std::move(issues)};
        }
        return {.document = std::move(manifest.content), .issues = {}};
    }

    std::vector<MapIssue> validateMap(const MapDocument& document, const KrMapRules& rules) {
        const OriginalMap& map = document.map;
        std::vector<MapIssue> issues;
        if (hasUnstoredContent(map)) {
            issues.push_back({MapError::BadValue, "map", "events and default goals are not stored"});
        }
        if (std::ranges::any_of(map.terrain.locks(), [](std::uint8_t lock) { return lock != 0; })) {
            issues.push_back({MapError::BadValue, "map", "tile locks are not stored"});
        }
        const RawLayers layers = encodeLayers(map);
        const Size size{map.terrain.width(), map.terrain.height()};
        const bool noLook = layers[kLook].empty() && layers[kLookKinds].empty();
        if (!noLook && (layers[kLook].size() != size.layerBytes(kLayers[kLook]) ||
                        layers[kLookKinds].size() != size.layerBytes(kLayers[kLookKinds]))) {
            issues.push_back({MapError::BadValue, layerWhere(kLook), "the look does not cover the map"});
        }
        if (!layers[kTileStyle].empty() &&
            layers[kTileStyle].size() != size.layerBytes(kLayers[kTileStyle])) {
            issues.push_back({MapError::BadValue, layerWhere(kTileStyle), "the styles do not cover the map"});
        }
        checkValues(layers, rules, issues);
        detail::checkContent(document, rules, issues);
        return issues;
    }

    std::vector<MapIssue> writeKrMap(const fs::path& folder, std::string_view name,
                                     const MapDocument& document, const KrMapRules& rules) {
        std::vector<MapIssue> issues = validateMap(document, rules);
        if (name.empty() || name.find_first_of("/\\:") != std::string_view::npos) {
            issues.push_back({MapError::BadValue, "name", "not a file name"});
        }
        if (!issues.empty()) {
            return issues;
        }

        const std::vector<std::byte> layers = encodeLayerFile(document.map);
        data::JsonWriter writer;
        writer.beginObject();
        writer.addInt("formatVersion", kKrMapFormatVersion);
        writer.beginArray("size");
        writer.addInt({}, document.map.terrain.width());
        writer.addInt({}, document.map.terrain.height());
        writer.endArray();
        writer.addString("layersHash", hashText(hashOf(layers)));
        detail::writeSections(writer, document, rules);
        writer.endObject();
        const std::string json = writer.finish();
        // What the reader would refuse to open is not written.
        if (json.size() > kKrMapMaxJsonBytes) {
            return {{MapError::BadSize, "json", "the file would be too large"}};
        }
        if (layers.size() > kKrMapMaxLayerBytes) {
            return {{MapError::BadSize, "layers", "the file would be too large"}};
        }

        const fs::path base = folder / fs::path(std::u8string(name.begin(), name.end()));
        fs::path layerPath = base;
        layerPath += ".krlayers";
        fs::path jsonPath = base;
        jsonPath += ".krmap";

        std::error_code error;
        fs::create_directories(folder, error);
        const std::string_view layerText(reinterpret_cast<const char*>(layers.data()), layers.size());
        const fs::path sidePath = sideLayerPath(layerPath);
        // An earlier save may have stopped with the .krmap replaced and its layers still under the side
        // name. That is then their only copy, so it takes the final name before anything is written there.
        if (krMapLayerPath(jsonPath) == sidePath) {
            fs::rename(sidePath, layerPath, error);
            if (error) {
                return {{MapError::Unreadable, "layers", "cannot write the file"}};
            }
        }
        // The old pair stays whole until the .krmap is replaced; from then on the new one is.
        if (!data::writeTextFileAtomic(sidePath, layerText)) {
            return {{MapError::Unreadable, "layers", "cannot write the file"}};
        }
        if (!data::writeTextFileAtomic(jsonPath, json)) {
            fs::remove(sidePath, error);
            return {{MapError::Unreadable, "json", "cannot write the file"}};
        }
        // A failure here loses nothing: readers find the layers under the side name, so the map is saved.
        fs::rename(sidePath, layerPath, error);
        return {};
    }

}
