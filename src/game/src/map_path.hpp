#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace kr::game {

    // The folders a save's map path is stored relative to. Callers pass absolute paths (the shell makes
    // them absolute once at start), so the stored form never depends on the current directory.
    struct MapRoots {
        std::filesystem::path maps;
        std::filesystem::path mapsMp;
        std::filesystem::path campaigns;
        std::filesystem::path mapsDl;
    };

    // The map file as a save stores it: `maps:<rel>`, `mapsmp:<rel>`, `campaigns:<rel>` or `mapsdl:<rel>`
    // with `/` separators when it lies under that folder (compared case-insensitively on Windows), so a save
    // survives the game folder moving; any other path, and an empty one, as given. Deterministic, no I/O
    // besides making `mapPath` absolute for the comparison.
    [[nodiscard]] std::string storeMapPath(const std::string& mapPath, const MapRoots& roots);

    // The map file of a stored path, the inverse of storeMapPath. A prefixed path whose remainder is empty,
    // absolute, has a drive or root, or climbs out of its folder gives `nullopt`: a save must not name files
    // outside the game's folders through a prefix. A path without a prefix is returned as stored.
    [[nodiscard]] std::optional<std::string> resolveMapPath(const std::string& stored, const MapRoots& roots);

}
