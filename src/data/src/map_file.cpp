#include <kr/core/binary_stream.hpp>
#include <kr/data/map_file.hpp>

#include <array>
#include <fstream>
#include <limits>
#include <string>
#include <system_error>
#include <utility>

namespace kr::data {

    namespace {

        // KaM format record: terrain, ?, height, rotation, ?, object, then 17 unknown bytes.
        constexpr std::size_t kKaMUnknownTailBytes = 17;
        constexpr std::size_t kKaMFooterEntryBytes = 17;

        // Layer ids of KaM Remake's legacy transition generator (0-based sprite ids).
        constexpr std::uint16_t kLegacyLayerFirstId = 4998;
        constexpr std::uint16_t kLegacyLayerIdCount = 28 * 4 * 4;

        // Kind numbering of the ADDN chunk in KaM format files (before KaM Remake r9371), indexed by the old
        // value; the entries are the current numbers. Old values outside the table are Custom.
        constexpr std::array<std::uint8_t, 29> kOldTerrainKinds = {
            0,  // Custom
            1,  // Grass
            2,  // Moss
            3,  // PaleGrass
            5,  // GrassSand1
            9,  // GrassDirt
            4,  // CoastSand
            8,  // Sand
            10, // Dirt
            11, // CobbleStone
            7,  // GrassSand3
            6,  // GrassSand2
            12, // GrassyWater
            13, // Swamp
            14, // Ice
            16, // SnowOnDirt
            17, // Snow
            18, // DeepSnow
            19, // Stone
            20, // GoldMount
            21, // IronMount
            22, // Abyss
            23, // Gravel
            27, // Water
            24, // Coal
            25, // Gold
            26, // Iron
            28, // FastWater
            29, // Lava
        };

        std::string tileName(std::size_t index, std::int32_t verticesX) {
            const auto width = static_cast<std::size_t>(verticesX);
            return "record " + std::to_string(index) + " (x " + std::to_string(index % width) + ", y " +
                   std::to_string(index / width) + ")";
        }

        std::uint8_t vertexKindFromFile(std::int8_t value, MapFormat format) noexcept {
            if (value < 0) {
                return kMapTerrainKindCustom;
            }
            const auto raw = static_cast<std::uint8_t>(value);
            if (format == MapFormat::KaM) {
                return raw < kOldTerrainKinds.size() ? kOldTerrainKinds[raw] : kMapTerrainKindCustom;
            }
            return raw < kMapTerrainKindCount ? raw : kMapTerrainKindCustom;
        }

        class MapParser {
        public:
            explicit MapParser(std::span<const std::byte> bytes) noexcept : m_reader(bytes) {}

            MapReadResult parse() {
                if (!parseHeader() || !parseTiles() || !parseFooter() || !parseAddnChunk()) {
                    m_result.file = {};
                }
                return std::move(m_result);
            }

            MapReadResult parseHeaderOnly() {
                if (!parseHeader()) {
                    m_result.file = {};
                }
                return std::move(m_result);
            }

        private:
            // Records the first error; always returns false so callers can `return fail(...)`.
            bool fail(MapError error, std::string message) {
                if (m_result.ok()) {
                    m_result.error = error;
                    m_result.message = std::move(message);
                }
                return false;
            }

            bool failTruncated(const std::string& where) {
                return fail(MapError::TruncatedData, "file ends inside " + where);
            }

            // Consumes `count` bytes; checks the length first so a huge count cannot loop for long.
            bool skip(std::size_t count) noexcept {
                if (m_reader.remaining() < count) {
                    m_reader.fail(core::ReadError::Underflow);
                    return false;
                }
                for (std::size_t i = 0; i < count; ++i) {
                    (void)m_reader.readU8();
                }
                return true;
            }

            bool parseHeader() {
                MapFile& file = m_result.file;
                std::int32_t sizeX = m_reader.readI32();
                if (m_reader.ok() && sizeX == 0) {
                    file.format = MapFormat::Remake;
                    if (!parseRevision()) {
                        return false;
                    }
                    m_mapDataSize = m_reader.readU32();
                    sizeX = m_reader.readI32();
                }
                const std::int32_t sizeY = m_reader.readI32();
                if (!m_reader.ok()) {
                    return failTruncated("the header");
                }
                if (sizeX < 1 || sizeX > kMapMaxSize || sizeY < 1 || sizeY > kMapMaxSize) {
                    return fail(MapError::InvalidSize, "map size " + std::to_string(sizeX) + " x " +
                                                           std::to_string(sizeY) + " outside 1..256");
                }
                file.verticesX = sizeX;
                file.verticesY = sizeY;
                return true;
            }

            // u16 character count, then UTF-16LE "r<number>". Like KaM Remake, the first character is skipped
            // without checking it; unlike KaM Remake (TryStrToInt) only plain decimal digits are accepted.
            bool parseRevision() {
                const std::uint16_t length = m_reader.readU16();
                if (!m_reader.ok() || m_reader.remaining() < std::size_t{length} * 2) {
                    return failTruncated("the revision string");
                }
                std::int64_t revision = 0;
                bool valid = length >= 2;
                for (std::uint16_t i = 0; i < length; ++i) {
                    const std::uint16_t ch = m_reader.readU16();
                    if (i == 0) {
                        continue;
                    }
                    if (ch < u'0' || ch > u'9' || revision > std::numeric_limits<std::int32_t>::max()) {
                        valid = false;
                        continue;
                    }
                    revision = revision * 10 + (ch - u'0');
                }
                // Revision 0 is how the reader marks the KaM format, so a Remake file cannot claim it.
                if (!valid || revision <= 0 || revision > std::numeric_limits<std::int32_t>::max()) {
                    return fail(MapError::InvalidRevision, "unexpected game revision in map header");
                }
                m_result.file.revision = static_cast<std::int32_t>(revision);
                return true;
            }

            bool parseTiles() {
                MapFile& file = m_result.file;
                const std::size_t count =
                    static_cast<std::size_t>(file.verticesX) * static_cast<std::size_t>(file.verticesY);
                file.tiles.resize(count);
                const std::size_t start = m_reader.position();
                for (std::size_t i = 0; i < count; ++i) {
                    const bool parsed = file.format == MapFormat::KaM ? parseKaMTile(file.tiles[i])
                                                                      : parseRemakeTile(file.tiles[i], i);
                    if (!parsed) {
                        return m_result.ok() ? failTruncated(tileName(i, file.verticesX)) : false;
                    }
                }
                if (file.format == MapFormat::Remake && m_reader.position() - start != m_mapDataSize) {
                    return fail(MapError::DataSizeMismatch,
                                "header mapDataSize " + std::to_string(m_mapDataSize) +
                                    " but tile records take " + std::to_string(m_reader.position() - start) +
                                    " bytes");
                }
                return true;
            }

            bool parseKaMTile(MapTile& tile) {
                tile.terrain = m_reader.readU8();
                (void)m_reader.readU8();
                tile.height = m_reader.readU8();
                tile.rotation = static_cast<std::uint8_t>(m_reader.readU8() % 4U);
                (void)m_reader.readU8();
                tile.object = m_reader.readU8();
                return skip(kKaMUnknownTailBytes) && m_reader.ok();
            }

            bool parseRemakeTile(MapTile& tile, std::size_t index) {
                const std::int32_t revision = m_result.file.revision;
                tile.terrain = m_reader.readU16();
                tile.rotation = static_cast<std::uint8_t>(m_reader.readU8() % 4U);
                tile.height = m_reader.readU8();
                tile.object = m_reader.readU16();
                tile.isCustom = m_reader.readU8() != 0;
                if (revision > kMapRevisionNoOverlay) {
                    tile.overlay = m_reader.readU8();
                }
                tile.layerCount = m_reader.readU8();
                if (!m_reader.ok()) {
                    return false;
                }
                // Built only on error: the name costs an allocation and there are up to 65536 records.
                const auto where = [&] { return tileName(index, m_result.file.verticesX); };
                if (tile.overlay > kMapOverlayMax) {
                    return fail(MapError::InvalidValue,
                                where() + ": overlay " + std::to_string(tile.overlay));
                }
                if (tile.layerCount > kMapMaxLayers) {
                    return fail(MapError::TooManyLayers, where() + ": " + std::to_string(tile.layerCount) +
                                                             " layers, at most 3 allowed");
                }
                if (tile.layerCount == 0) {
                    return true;
                }

                const std::uint8_t corners = m_reader.readU8();
                if (revision > kMapRevisionLegacyLayers) {
                    tile.blending = m_reader.readU8();
                }
                for (std::uint8_t l = 0; l < tile.layerCount; ++l) {
                    MapLayer& layer = tile.layers[l];
                    const std::uint16_t stored = m_reader.readU16();
                    layer.rotation = static_cast<std::uint8_t>(m_reader.readU8() & 3U);
                    if (!m_reader.ok()) {
                        return false;
                    }
                    if (revision > kMapRevisionLegacyLayers) {
                        layer.genInfo = stored;
                    } else if (const auto genInfo = legacyLayerIdToGenInfo(stored)) {
                        layer.genInfo = *genInfo;
                    } else {
                        return fail(MapError::InvalidValue, where() + ": legacy layer id " +
                                                                std::to_string(stored) +
                                                                " outside 4998..5445");
                    }
                }
                return assignCorners(tile, corners, index);
            }

            // Two bits per corner (corner 0 in the lowest bits): 0 = base tile, k = layer k - 1.
            bool assignCorners(MapTile& tile, std::uint8_t corners, std::size_t index) {
                for (unsigned corner = 0; corner < 4; ++corner) {
                    const unsigned owner = (corners >> (corner * 2U)) & 3U;
                    if (owner == 0) {
                        continue;
                    }
                    if (owner > tile.layerCount) {
                        return fail(MapError::InvalidValue, tileName(index, m_result.file.verticesX) +
                                                                ": corner " + std::to_string(corner) +
                                                                " owned by missing layer " +
                                                                std::to_string(owner - 1));
                    }
                    tile.layers[owner - 1].corners |= static_cast<std::uint8_t>(1U << corner);
                }
                return true;
            }

            // KaM format only: u16, i32 allocated, 4 x i32, then 17 bytes per allocated entry.
            bool parseFooter() {
                if (m_result.file.format != MapFormat::KaM) {
                    return true;
                }
                (void)m_reader.readU16();
                const std::int32_t allocated = m_reader.readI32();
                for (int i = 0; i < 4; ++i) {
                    (void)m_reader.readI32();
                }
                if (!m_reader.ok()) {
                    return failTruncated("the KaM resource footer");
                }
                if (allocated < 0) {
                    return fail(MapError::InvalidValue,
                                "KaM resource footer allocates " + std::to_string(allocated) + " entries");
                }
                if (!skip(static_cast<std::size_t>(allocated) * kKaMFooterEntryBytes)) {
                    return failTruncated("the KaM resource footer entries");
                }
                return true;
            }

            // Optional; anything other than "ADDN" "TILE" after the tiles means there is no chunk.
            bool parseAddnChunk() {
                if (m_reader.remaining() < 4 || m_reader.readU32() != kAddnTag) {
                    return true;
                }
                const std::uint32_t subtype = m_reader.readU32();
                if (!m_reader.ok()) {
                    return failTruncated("the ADDN chunk");
                }
                if (subtype != kTileTag) {
                    return true;
                }
                (void)m_reader.readI32(); // declared size, ignored like in KaM Remake
                (void)m_reader.readI32(); // "cypher", always 0
                MapFile& file = m_result.file;
                const std::size_t count = file.tiles.size();
                if (!m_reader.ok() || m_reader.remaining() < count) {
                    return failTruncated("the ADDN/TILE chunk");
                }
                file.vertexKinds.resize(count);
                for (std::size_t i = 0; i < count; ++i) {
                    file.vertexKinds[i] = vertexKindFromFile(m_reader.readI8(), file.format);
                }
                return true;
            }

            // "ADDN" / "TILE" read as little-endian u32.
            static constexpr std::uint32_t kAddnTag = 0x4E444441U;
            static constexpr std::uint32_t kTileTag = 0x454C4954U;

            core::BinaryReader m_reader;
            std::uint32_t m_mapDataSize = 0;
            MapReadResult m_result;
        };

    }

    std::string_view toString(MapError error) noexcept {
        switch (error) {
        case MapError::None:
            return "no error";
        case MapError::CannotReadFile:
            return "cannot read file";
        case MapError::TruncatedData:
            return "truncated map data";
        case MapError::InvalidRevision:
            return "invalid game revision in map header";
        case MapError::InvalidSize:
            return "map size out of range";
        case MapError::TooManyLayers:
            return "tile has too many layers";
        case MapError::InvalidValue:
            return "invalid value in map data";
        case MapError::DataSizeMismatch:
            return "map data size differs from the header";
        }
        return "unknown error";
    }

    std::optional<std::uint16_t> legacyLayerIdToGenInfo(std::uint16_t legacyId) noexcept {
        if (legacyId < kLegacyLayerFirstId || legacyId - kLegacyLayerFirstId >= kLegacyLayerIdCount) {
            return std::nullopt;
        }
        // The legacy generator ran kinds 1..29 without SnowOnGrass (15), mask kinds Soft1, Soft3, Straight,
        // Gradient (1, 3, 4, 5; no Soft2) and 4 masks each; mask m is canonical mask type m + 1, sub type
        // main.
        constexpr std::array<unsigned, 4> kMaskKinds = {1, 3, 4, 5};
        const unsigned n = legacyId - kLegacyLayerFirstId;
        const unsigned kindIndex = n / 16U;
        const unsigned terrainKind = kindIndex < 14U ? kindIndex + 1U : kindIndex + 2U;
        const unsigned maskKind = kMaskKinds[(n / 4U) % 4U];
        const unsigned maskType = n % 4U + 1U;
        return static_cast<std::uint16_t>((terrainKind << 10U) | (maskKind << 4U) | maskType);
    }

    MapReadResult parseMap(std::span<const std::byte> fileBytes) {
        return MapParser(fileBytes).parse();
    }

    MapReadResult readMap(const std::filesystem::path& path) {
        MapReadResult failure;
        failure.error = MapError::CannotReadFile;
        failure.message = "cannot read " + path.string();

        std::error_code ec;
        const std::uintmax_t size = std::filesystem::file_size(path, ec);
        if (ec || size > kMapMaxFileBytes) {
            return failure;
        }
        std::ifstream stream(path, std::ios::binary);
        if (!stream) {
            return failure;
        }
        std::vector<std::byte> bytes(static_cast<std::size_t>(size));
        stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
            return failure;
        }
        return parseMap(bytes);
    }

    MapReadResult readMapSize(const std::filesystem::path& path) {
        // The header is a few dozen bytes; a longer revision string than this counts as truncated.
        constexpr std::size_t kHeaderPrefixBytes = 512;
        std::ifstream stream(path, std::ios::binary);
        std::vector<std::byte> bytes(kHeaderPrefixBytes);
        if (stream) {
            stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }
        if (!stream && stream.gcount() == 0) {
            MapReadResult failure;
            failure.error = MapError::CannotReadFile;
            failure.message = "cannot read " + path.string();
            return failure;
        }
        bytes.resize(static_cast<std::size_t>(stream.gcount()));
        return MapParser(bytes).parseHeaderOnly();
    }

}
