#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // Reader for KaM and KaM Remake terrain files (.map), docs/research/kam-remake/map-file.md.
    //
    // Both formats store one record per map VERTEX, row by row (x fastest). Record (x, y) holds the height of
    // vertex (x, y) and the tile whose top-left corner is that vertex; the tile fields of the last column and
    // the last row are present in the file but no such tile exists, so a map of X x Y vertices has
    // (X - 1) x (Y - 1) tiles.
    //
    // - KaM format: i32 X (non-zero), i32 Y, X*Y records of 23 bytes, a resource footer (22 bytes + 17
    //   bytes per allocated entry, meaning unknown, skipped).
    // - KaM Remake format: i32 0, u16 n + n UTF-16LE chars "r<revision>", u32 mapDataSize, i32 X, i32 Y,
    //   X*Y variable-length records (fields depend on the revision), no footer.
    // - Both: an optional map editor chunk "ADDN" "TILE" i32 size i32 0 + X*Y vertex terrain kinds.
    //
    // The result is a neutral copy of the file contents: nothing is converted to game state (no tile -> kind
    // generation, no tree ages, no generated layer tile lookup).

    enum class MapFormat : std::uint8_t {
        KaM,    // original game; revision 0
        Remake, // KaM Remake; revision > 0
    };

    inline constexpr std::int32_t kMapMaxSize = 256; // vertices per side (KaM Remake MAX_MAP_SIZE)
    inline constexpr std::uint8_t kMapMaxLayers = 3;
    inline constexpr std::uint16_t kMapObjectNone = 255;
    // KaM Remake TERRAIN_DEF_BLENDING_LVL: what tiles get when the file has no blending byte.
    inline constexpr std::uint8_t kMapDefaultBlending = 8;
    // Revision thresholds of the KaM Remake record layout. Up to and including kMapRevisionLegacyLayers a
    // layer stores the id of a generated transition sprite instead of genInfo and there is no blending byte;
    // up to and including kMapRevisionNoOverlay there is no overlay byte.
    inline constexpr std::int32_t kMapRevisionLegacyLayers = 10745;
    inline constexpr std::int32_t kMapRevisionNoOverlay = 10968;

    // Vertex terrain kinds of the ADDN chunk use the numbering of sim::TerrainKind (KaM Remake
    // TKMTerrainKind, 0 = Custom .. 29 = Lava); data sits below sim, so they are raw numbers here.
    inline constexpr std::uint8_t kMapTerrainKindCustom = 0;
    inline constexpr std::uint8_t kMapTerrainKindCount = 30;

    // Overlay values: 0 none, 1..4 dig stages, 5 road.
    inline constexpr std::uint8_t kMapOverlayMax = 5;

    // A transition layer drawn over the base tile.
    struct MapLayer {
        // terKind << 10 | maskSubType << 8 | maskKind << 4 | maskType (legacy files are converted to this).
        std::uint16_t genInfo = 0;
        std::uint8_t rotation = 0; // 0..3 (the file byte is unbounded; only its two low bits are used)
        // Corners this layer owns: bit c set for corner c (0 = NW, 1 = NE, 2 = SE, 3 = SW).
        std::uint8_t corners = 0;

        friend bool operator==(const MapLayer&, const MapLayer&) = default;
    };

    struct MapTile {
        std::uint16_t terrain = 0; // base tile id (KaM format: 0..255)
        std::uint8_t rotation = 0; // 0..3
        // Raw vertex height in KaM Remake units (editor range 0..150), not clamped; scaling by 17 / 10 needs
        // a clamp to 255.
        std::uint8_t height = 0;
        std::uint16_t object = kMapObjectNone;
        bool isCustom = false;
        std::uint8_t overlay = 0; // 0..kMapOverlayMax; 0 when the file has no overlay byte
        std::uint8_t blending = kMapDefaultBlending;
        std::uint8_t layerCount = 0; // 0..kMapMaxLayers; layers[layerCount..] stay default
        std::array<MapLayer, kMapMaxLayers> layers{};

        friend bool operator==(const MapTile&, const MapTile&) = default;
    };

    struct MapFile {
        MapFormat format = MapFormat::KaM;
        std::int32_t revision = 0; // 0 for the KaM format
        std::int32_t verticesX = 0;
        std::int32_t verticesY = 0;
        std::vector<MapTile> tiles; // verticesX * verticesY, row by row
        // verticesX * verticesY kinds from the ADDN chunk, row by row; empty when the file has no chunk.
        // Values outside the known kinds (including the negative ones of the original editor) are Custom.
        std::vector<std::uint8_t> vertexKinds;

        // 0-based vertex coordinates; precondition: inside the map.
        [[nodiscard]] const MapTile& tileAt(std::int32_t x, std::int32_t y) const {
            return tiles[static_cast<std::size_t>(y) * static_cast<std::size_t>(verticesX) +
                         static_cast<std::size_t>(x)];
        }
    };

    enum class MapError : std::uint8_t {
        None,
        CannotReadFile,   // file missing, unreadable or larger than kMapMaxFileBytes
        TruncatedData,    // the file ends inside the header, a tile record, the footer or the ADDN chunk
        InvalidRevision,  // Remake revision string is not "r" followed by a positive decimal number
        InvalidSize,      // map side outside 1..kMapMaxSize
        TooManyLayers,    // tile declares more than kMapMaxLayers layers
        InvalidValue,     // overlay, layer corner owner, legacy layer id or footer count out of range
        DataSizeMismatch, // Remake mapDataSize differs from the bytes the tile records really take
    };

    inline constexpr std::size_t kMapMaxFileBytes = std::size_t{64} << 20;

    [[nodiscard]] std::string_view toString(MapError error) noexcept;

    // No exceptions for format errors: the result carries either a file or the first error found, with a
    // human-readable description (which tile, which value). (Allocation failure still throws std::bad_alloc.)
    struct MapReadResult {
        MapError error = MapError::None;
        std::string message; // empty on success
        MapFile file;        // meaningful only when ok()

        [[nodiscard]] bool ok() const noexcept { return error == MapError::None; }
    };

    // Files written by KaM Remake up to revision kMapRevisionLegacyLayers store a layer as the 0-based id of
    // a generated transition sprite; this maps it to the equivalent canonical genInfo. Valid ids are
    // 4998..5445 (28 terrain kinds without SnowOnGrass x 4 mask kinds without Soft2 x 4 masks); others give
    // nullopt.
    [[nodiscard]] std::optional<std::uint16_t> legacyLayerIdToGenInfo(std::uint16_t legacyId) noexcept;

    // Parses a whole .map file held in memory. Bytes after the ADDN chunk (or after the tiles / footer when
    // there is no chunk) are ignored, as KaM Remake does.
    [[nodiscard]] MapReadResult parseMap(std::span<const std::byte> fileBytes);

    // Reads `path` from disk and parses it.
    [[nodiscard]] MapReadResult readMap(const std::filesystem::path& path);

    // Reads only the header of `path` (never the tiles): on success `file.verticesX` and `file.verticesY`
    // (and format and revision) are set and `tiles` is empty. For listing maps without decoding them.
    [[nodiscard]] MapReadResult readMapSize(const std::filesystem::path& path);

}
