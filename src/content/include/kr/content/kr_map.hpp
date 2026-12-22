#pragma once

#include <kr/content/map_document.hpp>
#include <kr/data/kam_tiles.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The project's own map format: two files in one folder. <name>.krmap is JSON with the format version, the
// size in tiles, the hash of the other file and everything that stands on or rules the map: texts, flags,
// locations, houses, units, fields, player rules and computer player settings. <name>.krlayers holds the
// terrain and the saved look as zlib-compressed byte layers, little-endian.
namespace kr::content {

    // Version of the file pair. Readers accept 1..this; writers write this one.
    inline constexpr std::uint32_t kKrMapFormatVersion = 1;
    // Largest files the reader opens, in bytes.
    inline constexpr std::size_t kKrMapMaxJsonBytes = 16U * 1024U * 1024U;
    inline constexpr std::size_t kKrMapMaxLayerBytes = 64U * 1024U * 1024U;
    inline constexpr std::size_t kKrMapMaxLayers = 64;

    // Game data a map's values are checked against. Not owned: it must outlive the call.
    struct KrMapRules {
        // Indexed by tile id: a saved look may name these tiles only, or 0xFFFF for "no saved look".
        std::span<const data::TileDefinition> tiles;
        const data::HouseTypeTable& houses;
        const data::UnitTypeTable& units;
        const data::WareTable& wares;
        const data::FieldStages& fieldStages;
        // The flag colour of each player number unless the map says otherwise; black past the end.
        std::span<const data::Rgb8> playerColors;
        // Maximum health by house type id (sim::UnitDefinitions::houseMaxHealth): a house's damage must
        // be below it. A type without an entry has no limit.
        std::span<const std::int32_t> houseMaxHealth = {};
    };

    enum class MapError : std::uint8_t {
        Unreadable,         // a file cannot be read or written
        BadJson,            // not JSON, or a key occurs twice
        BadMagic,           // the layer file is not a layer file
        UnsupportedVersion, // version 0 or newer than kKrMapFormatVersion
        UnknownLayer,
        BadSize,       // map edges out of 1..sim::Terrain::kMaxEdge, or a file over its size limit
        MissingLayer,  // a required layer, or one of the pair "look" and "lookKinds"
        LayerCorrupt,  // truncated, repeated or too many layers, a wrong length, bytes after the last one
        LayerMismatch, // the two files do not belong together: size, version or hash differ
        BadValue,
        UnknownKey,
        OutOfMap,
        Overlap,
    };

    struct MapIssue {
        MapError error;
        std::string where; // the file, a path of JSON keys and indices ("houses/3/owner") or "layers/<name>"
        std::string message; // for a person; not stable
    };

    struct KrMapReadResult {
        std::optional<MapDocument> document;
        std::vector<MapIssue> issues; // non-empty exactly when document is empty

        [[nodiscard]] bool ok() const noexcept { return document.has_value(); }
    };

    // Whether `path` names a map of this format: the extension .krmap, in any case.
    [[nodiscard]] bool isKrMapPath(const std::filesystem::path& path);

    // What a map list shows of a map, read from its .krmap file alone.
    struct KrMapSummary {
        std::int32_t width = 0; // tiles
        std::int32_t height = 0;
        MapMeta meta;
        bool fightMode = false;
        std::array<data::Rgb8, kMaxPlayers> playerColors{}; // as readKrMap would give them
        std::vector<MissionAlliance> alliances;
    };

    // Reads the version, size, texts, flags, locations and alliances of `krmapPath`, with `playerColors`
    // for locations that name no colour (as KrMapRules::playerColors). The other content and the .krlayers
    // file are not read, so readKrMap may still refuse the map. Empty when the file cannot be read or what
    // is read of it is invalid; the file is not trusted.
    [[nodiscard]] std::optional<KrMapSummary> readKrMapSummary(const std::filesystem::path& krmapPath,
                                                               std::span<const data::Rgb8> playerColors);

    // The layer file of the map of `krmapPath`, for whoever reads or hashes the pair: <name>.krlayers next to
    // it, or <name>.krlayers.new when a save stopped before that file took the final name, that is when the
    // hash in the .krmap matches it and not <name>.krlayers. The file returned need not exist.
    [[nodiscard]] std::filesystem::path krMapLayerPath(const std::filesystem::path& krmapPath);

    // Reads the map of `krmapPath` and its layer file (krMapLayerPath). The files are not trusted: any
    // content gives a whole document or an issue, and allocations are bounded by the limits above and by the
    // map size.
    [[nodiscard]] KrMapReadResult readKrMap(const std::filesystem::path& krmapPath, const KrMapRules& rules);

    // Empty when the document can be written, read back and played:
    // - no tile locks, events or default goals;
    // - every look value in range, a look covering the whole map or none, terrain kind Custom only with one;
    // - texts, list lengths, keys and values in range; owners of houses, units and groups are locations of
    //   the map, or nature for animals; other player numbers are below kMaxPlayers;
    // - everything on the map; house plans overlap neither each other nor fields, one unit and one field per
    //   tile; a group is warriors of one type and condition, with at most one march order;
    // - group orders listed by group.
    [[nodiscard]] std::vector<MapIssue> validateMap(const MapDocument& document, const KrMapRules& rules);

    // Writes <folder>/<name>.krmap and <folder>/<name>.krlayers, creating `folder` if needed; `name` is a
    // plain UTF-8 file name. Equal documents give equal bytes. Returns the issues, empty on success;
    // validates first and writes nothing when that fails. Over an earlier map, a failure or a crash at any
    // point leaves a map that reads as the whole earlier version or the whole new one; a file left behind
    // is gone after the next successful save.
    [[nodiscard]] std::vector<MapIssue> writeKrMap(const std::filesystem::path& folder, std::string_view name,
                                                   const MapDocument& document, const KrMapRules& rules);

}
