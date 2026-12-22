#pragma once

#include <kr/content/map_document.hpp>
#include <kr/data/kam_tiles.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The project's own map format: two files in one folder. <name>.krmap is JSON with the format version, the
// size in tiles and the hash of the other file; <name>.krlayers holds the terrain and the saved look as
// zlib-compressed byte layers, little-endian.
namespace kr::content {

    // Version of the file pair. Readers accept 1..this; writers write this one.
    inline constexpr std::uint32_t kKrMapFormatVersion = 1;
    // Largest files the reader opens, in bytes.
    inline constexpr std::size_t kKrMapMaxJsonBytes = 16U * 1024U * 1024U;
    inline constexpr std::size_t kKrMapMaxLayerBytes = 64U * 1024U * 1024U;
    inline constexpr std::size_t kKrMapMaxLayers = 64;

    // Game data a map's values are checked against.
    struct KrMapRules {
        // Indexed by tile id: a saved look may name these tiles only, or 0xFFFF for "no saved look".
        std::span<const data::TileDefinition> tiles;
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
        std::string where;   // the file, the JSON key or "layers/<name>"
        std::string message; // for a person; not stable
    };

    struct KrMapReadResult {
        std::optional<MapDocument> document;
        std::vector<MapIssue> issues; // non-empty exactly when document is empty

        [[nodiscard]] bool ok() const noexcept { return document.has_value(); }
    };

    // Reads the map of `krmapPath` and the .krlayers file next to it. The files are not trusted: any content
    // gives a whole document or an issue, and allocations are bounded by the limits above and by the map
    // size.
    [[nodiscard]] KrMapReadResult readKrMap(const std::filesystem::path& krmapPath, const KrMapRules& rules);

    // Empty when the document can be written and read back: no tile locks, nothing besides terrain and look,
    // every look value in range, a look covering the whole map or none, and terrain kind Custom only on a
    // map with a look.
    [[nodiscard]] std::vector<MapIssue> validateMap(const MapDocument& document, const KrMapRules& rules);

    // Writes <folder>/<name>.krlayers, then <folder>/<name>.krmap, each through a temporary file and a
    // rename, creating `folder` if needed; `name` is a plain UTF-8 file name. Equal documents give equal
    // bytes. Returns the issues, empty on success; validates first and writes nothing when that fails. A
    // failure between the two files leaves a pair that reads as LayerMismatch.
    [[nodiscard]] std::vector<MapIssue> writeKrMap(const std::filesystem::path& folder, std::string_view name,
                                                   const MapDocument& document, const KrMapRules& rules);

}
