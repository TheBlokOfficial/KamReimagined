#pragma once

#include <kr/content/kr_map.hpp>
#include <kr/content/map_catalog.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A multiplayer map as the bytes one player sends another, and its installation. A bundle carries no file
// names: every name is built from the receiver's own folder name, so a sender cannot write outside it or add
// a file of another type.
namespace kr::content {

    // Limits of a bundle, in bytes and files; above what the two map formats' readers open.
    inline constexpr std::size_t kMaxMapBundleBytes = 96U * 1024U * 1024U;
    inline constexpr std::size_t kMaxMapBundleFiles = 40;

    // The values are the wire's, so they are only ever appended.
    enum class MapFileKind : std::uint8_t { KrMap, KrLayers, Map, Dat, Txt, Libx };

    struct MapBundleFile {
        MapFileKind kind = MapFileKind::KrMap;
        std::string language; // three lower-case letters for Libx, empty for every other kind
        std::vector<std::byte> bytes;
    };

    using MapBundle = std::vector<MapBundleFile>;

    // The files of `map` that a player needs to play it, uncompressed: those mapContentHash() reads and, for
    // a Remake map, its <name>.<code>.libx texts. None when a required file cannot be read or a limit is
    // passed. Equal files give equal bytes.
    [[nodiscard]] std::optional<std::vector<std::byte>> packMapBundle(const MapEntry& map);

    // The inverse of packMapBundle for untrusted bytes. None unless they are a whole bundle within the
    // limits, holding exactly the files of one map format (.krmap and .krlayers; or .map, .dat, at most one
    // .txt and any .libx), each at most once and within its own size limit.
    [[nodiscard]] std::optional<MapBundle> unpackMapBundle(std::span<const std::byte> raw);

    enum class MapInstallError : std::uint8_t {
        None,
        BadName,      // the key cannot name a folder
        HashMismatch, // the files are not the map that was asked for
        BadMap,       // the map readers refuse the files
        WriteFailed,
    };

    struct MapInstallResult {
        MapInstallError error = MapInstallError::None;
        std::string folder{}; // UTF-8 name of the map's folder under the downloads directory, when None
    };

    // The folder a downloaded map of the lobby key `key` and content hash `hash` lives in: <key>_<HASH8>.
    [[nodiscard]] std::string downloadedMapName(std::string_view key, std::uint32_t hash);

    // Installs `bundle` (from unpackMapBundle) as <downloadsDir>/<key>_<HASH8>/<key>_<HASH8>.*, `key`
    // being UTF-8. The files are written under <downloadsDir>/.incoming, checked there against `hash`
    // (mapContentHash) and by the map readers, and moved into place by one rename, so a map is either whole
    // or absent. A folder of that name that already holds the map is kept as it is; one with other content
    // is renamed to <name>.old (.old2, ...), never deleted. Nothing outside `downloadsDir` is touched.
    // Never throws.
    [[nodiscard]] MapInstallResult installMapBundle(const MapBundle& bundle,
                                                    const std::filesystem::path& downloadsDir,
                                                    std::string_view key, std::uint32_t hash,
                                                    const KrMapRules& rules);

}
